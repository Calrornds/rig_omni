#include "../main/display/speaker_palette.h"

#include <cstdint>
#include <cstdio>
#include <fstream>
#include <string>
#include <vector>

static uint16_t RgbToPanel(uint8_t r, uint8_t g, uint8_t b) {
    return Rgb888ToPanel565((static_cast<uint32_t>(r) << 16) | (static_cast<uint32_t>(g) << 8) | b);
}

static void PanelToRgb(uint16_t panel, uint8_t* r, uint8_t* g, uint8_t* b) {
    const uint16_t color = static_cast<uint16_t>((panel << 8) | (panel >> 8));
    *r = static_cast<uint8_t>(((color >> 11) & 0x1F) * 255 / 31);
    *g = static_cast<uint8_t>(((color >> 5) & 0x3F) * 255 / 63);
    *b = static_cast<uint8_t>((color & 0x1F) * 255 / 31);
}

int main(int argc, char** argv) {
    if (argc != 6) {
        std::fprintf(stderr, "usage: render_speaker_faces in.rgb speaker emotion out.rgb grok_logo\n");
        return 1;
    }
    SpeakerFace face;
    const char* accent = std::string(argv[2]) == "bot" ? "#9456FF" : nullptr;
    if (!ParseSpeakerMessage(argv[2], accent, &face)) {
        std::fprintf(stderr, "bad speaker\n");
        return 1;
    }
    const char* shown = EmotionForSpeaker(face, argv[3]);
    const FaceMood mood = FaceMoodFromEmotion(shown);
    const bool grok_logo = face.emotions == EmotionScope::Grok && GrokShowsLogoEyes(shown) && std::string(argv[5]) != "0";
    const bool grok_happy = face.emotions == EmotionScope::Grok && GrokShowsHappyEyes(shown);
    const bool grok_wink = face.emotions == EmotionScope::Grok && GrokShowsWinkEyes(shown);
    const bool follow_eaf = face.eyes == EyeStyle::Anime && GeminiFollowsEaf(shown);
    const bool keep_original_gray = !grok_happy && !grok_wink;
    GrokHappyPose grok_pose = GrokHappyPoseFor(shown);
    std::ifstream in(argv[1], std::ios::binary);
    std::vector<uint8_t> rgb(240 * 240 * 3);
    in.read(reinterpret_cast<char*>(rgb.data()), static_cast<std::streamsize>(rgb.size()));
    if (!in) {
        std::fprintf(stderr, "short input\n");
        return 1;
    }
    int left_bright = 0;
    int right_bright = 0;
    std::vector<uint16_t> panel(240 * 240);
    for (int i = 0; i < 240 * 240; ++i) {
        panel[i] = RgbToPanel(rgb[i * 3], rgb[i * 3 + 1], rgb[i * 3 + 2]);
        const int x = i % 240;
        const int y = i / 240;
        if (PanelPixelLuma(panel[i]) >= 280) {
            if (EyeSampleContains(x, y, true)) {
                left_bright += 1;
            }
            if (EyeSampleContains(x, y, false)) {
                right_bright += 1;
            }
        }
    }
    bool left_open = EyeOpenFromBrightCount(left_bright);
    bool right_open = EyeOpenFromBrightCount(right_bright);
    if (mood == FaceMood::Happy || mood == FaceMood::Kiss) {
        left_open = true;
        right_open = true;
    }
    if (FaceIsWinking(shown)) {
        DecideWinkEyes(left_bright, right_bright, &left_open, &right_open);
    }
    if (grok_logo || grok_happy || grok_wink) {
        const FaceEyeGeom geom = MeasureFaceEyes(panel.data(), 240, 240, 0);
        ApplyFaceEyesToGrokPose(&grok_pose, geom, grok_happy ? 69 : 72);
    }
    std::vector<uint16_t> painted(240 * 240);
    if (face.eyes == EyeStyle::Anime || face.eyes == EyeStyle::Starburst) {
        std::vector<uint8_t> keep(240 * 240);
        std::vector<int> stack(240 * 240);
        RecolorGemiFrame(panel.data(), painted.data(), 240, 240, face, mood, left_open, right_open, keep.data(),
                         stack.data(), static_cast<int>(stack.size()), shown);
    } else if (face.eyes == EyeStyle::Standard) {
        std::vector<uint8_t> keep(240 * 240);
        std::vector<int> stack(240 * 240);
        RecolorBotFrame(panel.data(), painted.data(), 240, 240, face, mood, left_open, right_open, shown, keep.data(),
                        stack.data(), static_cast<int>(stack.size()));
    } else if (face.eyes == EyeStyle::GrokLogo) {
        std::vector<uint8_t> keep(240 * 240);
        std::vector<int> stack(240 * 240);
        RecolorGrokFrame(panel.data(), painted.data(), 240, 240, face, left_open, right_open, shown, keep.data(),
                         stack.data(), static_cast<int>(stack.size()));
    } else {
        for (int y = 0; y < 240; ++y) {
            for (int x = 0; x < 240; ++x) {
                const int i = y * 240 + x;
                painted[i] = RecolorFacePixel(panel[i], x, y, 240, face, PixelRect{}, PixelRect{}, mood, left_open,
                                              right_open, grok_logo, follow_eaf, grok_happy, nullptr, false, grok_wink,
                                              keep_original_gray, grok_pose, GemiEyePose{}, FaceEyeGeom{},
                                              FaceIsWinking(shown));
            }
        }
    }
    std::vector<uint8_t> out(240 * 240 * 3);
    for (int i = 0; i < 240 * 240; ++i) {
        PanelToRgb(painted[i], &out[i * 3], &out[i * 3 + 1], &out[i * 3 + 2]);
    }
    std::ofstream dest(argv[4], std::ios::binary);
    dest.write(reinterpret_cast<char*>(out.data()), static_cast<std::streamsize>(out.size()));
    std::printf("%s %s open %d/%d bright %d/%d\n", argv[2], argv[3], left_open ? 1 : 0, right_open ? 1 : 0, left_bright,
                right_bright);
    return dest ? 0 : 1;
}

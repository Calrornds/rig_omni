#include "../main/display/speaker_palette.h"
#include "../main/protocols/listen_detect.h"

#include <cstdio>

static int g_failures = 0;

static void Expect(bool ok, const char* name) {
    if (ok) {
        std::printf("PASS %s\n", name);
        return;
    }
    std::printf("FAIL %s\n", name);
    g_failures += 1;
}

static int MaxChannelGap(uint16_t panel_a, uint16_t panel_b) {
    const uint16_t a = static_cast<uint16_t>((panel_a << 8) | (panel_a >> 8));
    const uint16_t b = static_cast<uint16_t>((panel_b << 8) | (panel_b >> 8));
    const int ar = ((a >> 11) & 0x1F) * 8;
    const int ag = ((a >> 5) & 0x3F) * 4;
    const int ab = (a & 0x1F) * 8;
    const int br = ((b >> 11) & 0x1F) * 8;
    const int bg = ((b >> 5) & 0x3F) * 4;
    const int bb = (b & 0x1F) * 8;
    int dr = ar - br;
    int dg = ag - bg;
    int db = ab - bb;
    if (dr < 0) {
        dr = -dr;
    }
    if (dg < 0) {
        dg = -dg;
    }
    if (db < 0) {
        db = -db;
    }
    int gap = dr;
    if (dg > gap) {
        gap = dg;
    }
    if (db > gap) {
        gap = db;
    }
    return gap;
}

static SpeakerFace KeepPrevious(const SpeakerFace& current, const char* speaker, const char* accent) {
    SpeakerFace next;
    if (!ParseSpeakerMessage(speaker, accent, &next)) {
        return current;
    }
    return next;
}

static bool SameRgb(uint16_t panel, uint32_t rgb) {
    return panel == Rgb888ToPanel565(rgb);
}

int main() {
    Expect(ListenDetectMessage("sess", "Groki") ==
               "{\"session_id\":\"sess\",\"type\":\"listen\",\"state\":\"detect\",\"text\":\"Groki\"}",
           "wake json Groki");
    Expect(ListenDetectMessage("sess", "Yemi") ==
               "{\"session_id\":\"sess\",\"type\":\"listen\",\"state\":\"detect\",\"text\":\"Yemi\"}",
           "wake json Yemi");

    SpeakerFace grok;
    Expect(ParseSpeakerMessage("grok", nullptr, &grok) && grok.active && grok.background == 0x000000 &&
               grok.foreground == 0xFFFFFF && !grok.gradient && grok.eyes == EyeStyle::GrokLogo,
           "grok black face with logo eyes");
    SpeakerFace gemini;
    Expect(ParseSpeakerMessage("gemini", nullptr, &gemini) && gemini.active && gemini.gradient &&
               gemini.background == 0x3B1278 && gemini.background_to == 0xD92B8A &&
               gemini.eyes == EyeStyle::Anime,
           "gemini palette");
    SpeakerFace claude;
    Expect(ParseSpeakerMessage("claude", nullptr, &claude) && claude.background == 0xD97757 &&
               claude.foreground == 0xFFFFFF && claude.eyes == EyeStyle::Starburst,
           "claude palette");
    SpeakerFace nemo;
    Expect(ParseSpeakerMessage("nemo", nullptr, &nemo) && nemo.background == 0x12BFA8 &&
               nemo.foreground == 0xFFFFFF && nemo.eyes == EyeStyle::Standard,
           "nemo palette");
    SpeakerFace chief;
    Expect(ParseSpeakerMessage("chief", nullptr, &chief) && chief.background == 0x2B72F6 &&
               chief.foreground == 0xFFFFFF,
           "chief palette");
    SpeakerFace linxis;
    Expect(ParseSpeakerMessage("linxis-jr", nullptr, &linxis) && linxis.background == 0xF59B1A &&
               linxis.foreground == 0xFFFFFF,
           "linxis-jr palette");
    SpeakerFace junior;
    Expect(ParseSpeakerMessage("junior", nullptr, &junior) && junior.background == 0xF59B1A &&
               junior.foreground == 0xFFFFFF,
           "junior alias palette");
    SpeakerFace bot;
    Expect(ParseSpeakerMessage("bot", "#00ff00", &bot) && bot.background == 0x00FF00 &&
               bot.foreground == 0xFFFFFF,
           "bot lowercase accent");
    Expect(!ParseSpeakerMessage("bot", nullptr, &bot), "bot without accent");
    Expect(!ParseSpeakerMessage("bot", "00FF00", &bot), "bot accent missing hash");
    Expect(!ParseSpeakerMessage("bot", "#", &bot), "bot accent hash only");
    Expect(!ParseSpeakerMessage("bot", "#00FF0", &bot), "bot accent short");
    Expect(!ParseSpeakerMessage("bot", "#00FF00GG", &bot), "bot accent long");
    Expect(!ParseSpeakerMessage("Grok", nullptr, &grok), "speaker case");
    Expect(!ParseSpeakerMessage("Gemi", nullptr, &grok), "Gemi is not a speaker");
    Expect(!ParseSpeakerMessage("gemi", nullptr, &grok), "gemi is not a speaker");

    const SpeakerFace kept = KeepPrevious(nemo, "bot", nullptr);
    Expect(kept.background == nemo.background && kept.foreground == nemo.foreground &&
               kept.gradient == nemo.gradient,
           "invalid bot keeps previous");

    const uint16_t black = 0;
    const uint16_t white = 0xFFFF;
    Expect(RecolorPixel(black, 0, 240, grok) == black && RecolorPixel(white, 0, 240, grok) == white,
           "grok RecolorPixel leaves source pixels");
    const uint16_t claude_bg = RecolorPixel(black, 0, 240, claude);
    const uint16_t nemo_bg = RecolorPixel(black, 0, 240, nemo);
    const uint16_t nemo_fg = RecolorPixel(white, 0, 240, nemo);
    const uint16_t chief_bg = RecolorPixel(black, 0, 240, chief);
    const uint16_t linxis_bg = RecolorPixel(black, 0, 240, linxis);
    const uint16_t bot_bg = RecolorPixel(black, 0, 240, bot);
    const uint16_t bot_fg = RecolorPixel(white, 0, 240, bot);
    const uint16_t gemini_top = RecolorPixel(black, 0, 240, gemini);
    const uint16_t gemini_bottom = RecolorPixel(black, 239, 240, gemini);
    Expect(SameRgb(nemo_bg, 0x12BFA8) && SameRgb(nemo_fg, 0xFFFFFF), "nemo white eyes on turquoise");
    Expect(SameRgb(chief_bg, 0x2B72F6) && SameRgb(RecolorPixel(white, 10, 240, chief), 0xFFFFFF),
           "chief white eyes on blue");
    Expect(SameRgb(linxis_bg, 0xF59B1A) && SameRgb(RecolorPixel(white, 10, 240, linxis), 0xFFFFFF),
           "linxis-jr white eyes on orange");
    Expect(SameRgb(bot_bg, 0x00FF00) && SameRgb(bot_fg, 0xFFFFFF), "bot white eyes on accent");
    Expect(SameRgb(claude_bg, 0xD97757), "claude terracotta background");
    Expect(gemini_top != gemini_bottom, "gemini gradient");
    Expect(SameRgb(gemini_top, 0x3B1278), "gemini top is deep purple");
    Expect(MaxChannelGap(gemini_bottom, Rgb888ToPanel565(0xD92B8A)) <= 8, "gemini bottom is magenta");
    Expect(nemo_bg != chief_bg && chief_bg != linxis_bg && linxis_bg != claude_bg, "backgrounds differ");
    Expect(RecolorPixel(white, 10, 240, SpeakerFace{}) == white, "inactive leaves pixel");

    const PixelRect full = CenteredImageRect(240, 240, 240, 240);
    const PixelRect badge = CameraBadgeRect(240);
    const uint16_t photo_dark = 0x1082;
    const uint16_t photo_mid = Rgb888ToPanel565(0x336699);
    const uint16_t cam_green = Rgb888ToPanel565(0x00C853);
    const uint16_t cam_white = Rgb888ToPanel565(0xFFFFFF);
    Expect(RecolorFacePixel(photo_dark, 20, 120, 240, nemo, full, PixelRect{}) == photo_dark,
           "preview keeps dark photo pixel");
    Expect(RecolorFacePixel(photo_mid, 200, 200, 240, gemini, full, PixelRect{}) == photo_mid,
           "preview keeps mid photo pixel");
    Expect(photo_dark != photo_mid, "photo pixels differ");
    Expect(RecolorPixel(cam_green, 10, 240, nemo) == RecolorPixel(cam_white, 10, 240, nemo),
           "unmasked CAM green collapses into white");
    Expect(PanelPixelLuma(cam_green) >= 280, "CAM green counts as bright");
    Expect(RecolorFacePixel(cam_green, badge.x + 4, badge.y + 4, 240, nemo, PixelRect{}, badge) == cam_green,
           "badge keeps green");
    Expect(RecolorFacePixel(cam_white, badge.x + 20, badge.y + 8, 240, nemo, PixelRect{}, badge) == cam_white,
           "badge keeps CAM text");
    Expect(cam_green != cam_white, "CAM text differs from green");
    Expect(RecolorFacePixel(cam_green, badge.x + 4, badge.y + 4, 240, gemini, PixelRect{}, badge) == cam_green,
           "gemini leaves CAM green");
    Expect(RecolorFacePixel(cam_white, badge.x + 20, badge.y + 8, 240, claude, PixelRect{}, badge) == cam_white,
           "claude leaves CAM text");
    const uint16_t navy_face = Rgb888ToPanel565(0x0C102C);
    Expect(RecolorFacePixel(navy_face, 20, 120, 240, nemo, PixelRect{}, badge) == RecolorPixel(navy_face, 120, 240, nemo),
           "face outside badge still recolors");
    Expect(RecolorFacePixel(photo_mid, 8, 180, 240, nemo, full, badge) == photo_mid,
           "full preview keeps the photo under the palette");

    Expect(kFaceEyeLeftX == 76 && kFaceEyeRightX == 164 && kFaceEyeY == 120, "claude eye centers stay put");
    Expect(kGemiEyeLeftX == 71 && kGemiEyeRightX == 168 && kAnimeEyeRx == 43 && kAnimeEyeRy == 58,
           "gemini anime eyes match the design size");
    const uint16_t gemini_sclera = RecolorFacePixel(black, kGemiEyeLeftX + 41, kGemiEyeY, 240, gemini,
                                                    PixelRect{}, PixelRect{});
    const uint16_t gemini_pupil = RecolorFacePixel(black, kGemiEyeLeftX, kGemiEyeY + 2, 240, gemini,
                                                   PixelRect{}, PixelRect{});
    const uint16_t gemini_ground = RecolorFacePixel(black, 8, 180, 240, gemini, PixelRect{}, PixelRect{});
    const uint16_t gemini_tall = RecolorFacePixel(black, kGemiEyeLeftX, kGemiEyeY + 50, 240, gemini,
                                                  PixelRect{}, PixelRect{});
    const uint16_t gemini_wide = RecolorFacePixel(black, kGemiEyeLeftX + 50, kGemiEyeY, 240, gemini,
                                                  PixelRect{}, PixelRect{});
    Expect(SameRgb(gemini_sclera, 0xFFFFFF), "gemini anime sclera is white");
    Expect(SameRgb(gemini_pupil, 0x12062E), "gemini anime pupil");
    Expect(gemini_ground != gemini_sclera, "gemini eye stands off background");
    Expect(gemini_tall != gemini_ground, "gemini anime eye is a tall oval");
    Expect(gemini_wide == RecolorFacePixel(black, 8, kFaceEyeY, 240, gemini, PixelRect{}, PixelRect{}),
           "gemini anime eye is narrower than it is tall");
    Expect(EyeOpenFromBrightCount(2800) && !EyeOpenFromBrightCount(80), "eaf blink follows sclera area");
    Expect(EyeSampleContains(76, 120, true) && EyeSampleContains(164, 120, false), "blink samples the eaf eye boxes");
    const uint16_t gemini_happy = RecolorFacePixel(black, kGemiEyeLeftX, kGemiEyeY - 62, 240, gemini,
                                                   PixelRect{}, PixelRect{}, FaceMood::Happy);
    Expect(SameRgb(gemini_happy, 0xFFFFFF), "gemini happy arc is white");
    const uint16_t gemini_spark = RecolorFacePixel(black, 22, 50, 240, gemini, PixelRect{}, PixelRect{});
    Expect(gemini_spark == RecolorFacePixel(black, 8, 50, 240, gemini, PixelRect{}, PixelRect{}),
           "gemini neutral has no outer sparkle");

    const uint16_t claude_center = RecolorFacePixel(black, 80, kFaceEyeY, 240, claude, PixelRect{}, PixelRect{});
    const uint16_t claude_ray = RecolorFacePixel(black, 80 + kStarburstRadius - 2, kFaceEyeY, 240, claude, PixelRect{},
                                                 PixelRect{});
    const uint16_t claude_gap = RecolorFacePixel(black, 80 + 16, kFaceEyeY + 16, 240, claude, PixelRect{}, PixelRect{});
    Expect(SameRgb(claude_center, 0xFFFFFF), "claude starburst center");
    Expect(SameRgb(claude_ray, 0xFFFFFF), "claude starburst ray");
    Expect(SameRgb(claude_gap, 0xD97757), "claude gap stays terracotta");
    Expect(claude.emotions == EmotionScope::Full && gemini.emotions == EmotionScope::Full &&
               nemo.emotions == EmotionScope::Full,
           "claude gemini and nemo keep every emotion");
    Expect(chief.emotions == EmotionScope::Full && junior.emotions == EmotionScope::Full &&
               bot.emotions == EmotionScope::Full,
           "chief junior and bot keep every emotion");
    Expect(std::strcmp(EmotionForSpeaker(claude, "happy"), "happy") == 0, "claude keeps happy");
    Expect(std::strcmp(EmotionForSpeaker(claude, "cool"), "cool") == 0, "claude keeps cool");
    Expect(std::strcmp(EmotionForSpeaker(claude, "winking"), "winking") == 0, "claude keeps winking");
    Expect(std::strcmp(EmotionForSpeaker(claude, "sad"), "sad") == 0, "claude keeps sad");
    Expect(std::strcmp(EmotionForSpeaker(chief, "cool"), "cool") == 0, "chief keeps cool");
    Expect(std::strcmp(EmotionForSpeaker(chief, "sleepy"), "sleepy") == 0 &&
               std::strcmp(EmotionForSpeaker(junior, "sleepy"), "sleepy") == 0 &&
               std::strcmp(EmotionForSpeaker(bot, "sleepy"), "sleepy") == 0,
           "chief junior and bot keep sleepy");
    Expect(std::strcmp(EmotionForSpeaker(chief, "winking"), "winking") == 0 &&
               std::strcmp(EmotionForSpeaker(junior, "winking"), "winking") == 0 &&
               std::strcmp(EmotionForSpeaker(bot, "winking"), "winking") == 0,
           "chief junior and bot keep winking");
    Expect(std::strcmp(EmotionForSpeaker(nemo, "winking"), "winking") == 0, "nemo keeps winking");
    const uint16_t wink_lid_nemo = Rgb888ToPanel565(0x505050);
    Expect(RecolorFacePixel(wink_lid_nemo, 164, 120, 240, nemo, PixelRect{}, PixelRect{}, FaceMood::Open, true, false,
                            true, false, false, nullptr, false, false, false, GrokHappyPose{}, GemiEyePose{},
                            FaceEyeGeom{}, true) == Rgb888ToPanel565(0xFFFFFF),
           "nemo wink keeps the full closed lid");
    Expect(SameRgb(RecolorFacePixel(black, 76, 120, 240, nemo, PixelRect{}, PixelRect{}, FaceMood::Open, true, false,
                                    true, false, false, nullptr, false, false, false, GrokHappyPose{}, GemiEyePose{},
                                    FaceEyeGeom{}, true),
                   0xFFFFFF),
           "nemo wink paints the open eye with the white pill");
    Expect(std::strcmp(EmotionForSpeaker(claude, "listen"), "listen") == 0 &&
               std::strcmp(EmotionForSpeaker(claude, "thinking"), "thinking") == 0 &&
               std::strcmp(EmotionForSpeaker(claude, "neutral"), "neutral") == 0,
           "claude keeps listen thinking and neutral");
    Expect(std::strcmp(EmotionForSpeaker(nemo, "sad"), "sad") == 0, "nemo keeps sad");
    Expect(!GeminiFollowsEaf("sad") && !GeminiFollowsEaf("listen") && !GeminiFollowsEaf("thinking") &&
               !GeminiFollowsEaf("neutral") && !GeminiFollowsEaf("happy"),
           "gemini keeps anime eyes on every emotion");
    const uint16_t wave = Rgb888ToPanel565(0xFFFFFF);
    const uint16_t hand = Rgb888ToPanel565(0xF4CCB8);
    const uint16_t glass = Rgb888ToPanel565(0x5197FC);
    Expect(SameRgb(RecolorFacePixel(wave, 24, 120, 240, claude, PixelRect{}, PixelRect{}), 0xFFFFFF),
           "claude listen keeps the waves");
    Expect(RecolorFacePixel(hand, 120, 180, 240, claude, PixelRect{}, PixelRect{}) == hand,
           "claude thinking keeps the hand");
    Expect(SameRgb(RecolorFacePixel(wave, 24, 120, 240, gemini, PixelRect{}, PixelRect{}), 0xFFFFFF),
           "gemini listen keeps the waves");
    Expect(RecolorFacePixel(hand, 120, 180, 240, gemini, PixelRect{}, PixelRect{}) == hand,
           "gemini thinking keeps the hand");
    uint16_t cool_src[240 * 240] = {};
    uint16_t cool_dst[240 * 240] = {};
    uint8_t cool_keep[240 * 240] = {};
    int cool_stack[240 * 240] = {};
    for (int y = 82; y <= 157; ++y) {
        for (int x = 28; x <= 215; ++x) {
            const bool frame = y <= 88 || y >= 151 || x <= 36 || (x >= 106 && x <= 134) || x >= 204;
            if (frame) {
                cool_src[y * 240 + x] = glass;
            }
        }
    }
    RecolorGemiFrame(cool_src, cool_dst, 240, 240, gemini, FaceMood::Open, true, true, cool_keep, cool_stack, 240 * 240);
    bool cool_glass_kept = false;
    for (int i = 0; i < 240 * 240; ++i) {
        if (cool_dst[i] == glass) {
            cool_glass_kept = true;
            break;
        }
    }
    Expect(cool_glass_kept, "gemini cool keeps the glasses");
    Expect(cool_dst[120 * 240 + kGemiEyeLeftX] != Rgb888ToPanel565(0x2A114F) &&
               cool_dst[120 * 240 + kGemiEyeLeftX] != Rgb888ToPanel565(FaceBackgroundRgb(120, 240, gemini)),
           "gemini cool keeps the anime eyes inside the lenses");
    Expect(cool_dst[120 * 240 + 31] == glass &&
               cool_dst[70 * 240 + kGemiEyeLeftX] == Rgb888ToPanel565(FaceBackgroundRgb(70, 240, gemini)),
           "gemini cool draws the design frames and clips the eyes to the lenses");
    for (int y = 90; y <= 149; ++y) {
        for (int x = 36; x <= 103; ++x) {
            cool_src[y * 240 + x] = white;
        }
        for (int x = 140; x <= 207; ++x) {
            cool_src[y * 240 + x] = white;
        }
    }
    RecolorGemiFrame(cool_src, cool_dst, 240, 240, gemini, FaceMood::Open, true, true, cool_keep, cool_stack, 240 * 240);
    Expect(cool_dst[80 * 240 + 20] == Rgb888ToPanel565(FaceBackgroundRgb(80, 240, gemini)) &&
               cool_dst[80 * 240 + 220] == Rgb888ToPanel565(FaceBackgroundRgb(80, 240, gemini)),
           "gemini cool does not leave white rings around the glasses");
    uint16_t listen_src[240 * 240] = {};
    uint16_t listen_dst[240 * 240] = {};
    uint8_t listen_keep[240 * 240] = {};
    int listen_stack[240 * 240] = {};
    for (int y = 78; y <= 160; ++y) {
        for (int x = 21; x <= 96; ++x) {
            listen_src[y * 240 + x] = white;
        }
    }
    for (int y = 71; y <= 84; ++y) {
        for (int x = 216; x <= 226; ++x) {
            listen_src[y * 240 + x] = white;
        }
    }
    RecolorBotFrame(listen_src, listen_dst, 240, 240, bot, FaceMood::Open, true, true, "listen", listen_keep, listen_stack,
                    240 * 240);
    Expect(listen_dst[120 * 240 + 22] == RecolorPixel(black, 120, 240, bot),
           "bot listen hides the original outer ring");
    Expect(SameRgb(listen_dst[78 * 240 + 220], 0xFFFFFF), "bot listen keeps the waves");
    Expect(SameRgb(listen_dst[kFaceEyeY * 240 + kFaceEyeLeftX], 0xFFFFFF), "bot listen keeps the white pill");
    Expect(SameRgb(listen_dst[kFaceEyeY * 240 + 140], 0xFFFFFF), "bot listen makes the right pill larger");
    Expect(FaceAccessoryPixel(wave, 24, 120) && !FaceAccessoryPixel(wave, 40, 120),
           "puppy eye whites stay inside the eye mask");
    Expect(FaceMoodFromEmotion("happy") == FaceMood::Happy, "happy emotion maps");
    Expect(FaceMoodFromEmotion("loving") == FaceMood::Open, "loving keeps open eyes with the hearts");
    Expect(FaceMoodFromEmotion("silly") == FaceMood::Open, "silly keeps open anime eyes");
    Expect(FaceMoodFromEmotion("neutral") == FaceMood::Open, "neutral emotion maps");
    Expect(FaceMoodFromEmotion("sleepy") == FaceMood::Sleepy, "sleepy emotion maps");
    Expect(FaceMoodFromEmotion("relaxed") == FaceMood::Happy, "relaxed uses the happy arcs");
    Expect(FaceMoodFromEmotion("confident") == FaceMood::Happy && FaceMoodFromEmotion("delicious") == FaceMood::Happy,
           "confident and delicious use the happy arcs");
    Expect(FaceMoodFromEmotion("kiss") == FaceMood::Kiss, "kiss uses the happy arcs");
    Expect(FaceMoodFromEmotion("sad") == FaceMood::Sad && FaceMoodFromEmotion("crying") == FaceMood::Sad,
           "sad and crying use the sad lids");
    Expect(FaceMoodFromEmotion("angry") == FaceMood::Angry, "angry uses the angry lids");
    Expect(FaceMoodFromEmotion("embarrassed") == FaceMood::Shy, "embarrassed uses the shy lids");
    Expect(FaceMoodFromEmotion("confused") == FaceMood::Confused, "confused keeps one eye open");
    const uint16_t gemini_sad_top = RecolorFacePixel(black, kGemiEyeLeftX, kGemiEyeY - 28, 240, gemini, PixelRect{},
                                                     PixelRect{}, FaceMood::Sad);
    const uint16_t gemini_sad_low = RecolorFacePixel(black, kGemiEyeLeftX, kGemiEyeY + 28, 240, gemini, PixelRect{},
                                                     PixelRect{}, FaceMood::Sad);
    const uint16_t gemini_shy_top = RecolorFacePixel(black, kGemiEyeLeftX, kGemiEyeY - 24, 240, gemini, PixelRect{},
                                                     PixelRect{}, FaceMood::Shy);
    const uint16_t gemini_shy_low = RecolorFacePixel(black, kGemiEyeLeftX, kGemiEyeY + 16, 240, gemini, PixelRect{},
                                                     PixelRect{}, FaceMood::Shy);
    Expect(gemini_sad_top == RecolorFacePixel(black, 8, kFaceEyeY - 28, 240, gemini, PixelRect{}, PixelRect{}, FaceMood::Sad),
           "gemini sad lid covers the top of the eye");
    Expect(gemini_sad_low != gemini_sad_top, "gemini sad eye stays visible below the lid");
    Expect(gemini_shy_top == RecolorFacePixel(black, 8, kFaceEyeY - 24, 240, gemini, PixelRect{}, PixelRect{}, FaceMood::Shy),
           "gemini embarrassed lid covers the top of the eye");
    Expect(gemini_shy_low != gemini_shy_top, "gemini embarrassed eye stays visible below the lid");
    Expect(SadLidY(kGemiEyeLeftX - 24, kGemiEyeLeftX, true) > SadLidY(kGemiEyeLeftX + 24, kGemiEyeLeftX, true) &&
               SadLidY(kGemiEyeRightX + 24, kGemiEyeRightX, false) > SadLidY(kGemiEyeRightX - 24, kGemiEyeRightX, false),
           "gemini sad lids droop toward the outer corners");
    Expect(AngryLidY(kGemiEyeLeftX + 24, kGemiEyeLeftX, true) > AngryLidY(kGemiEyeLeftX - 24, kGemiEyeLeftX, true) &&
               AngryLidY(kGemiEyeRightX - 24, kGemiEyeRightX, false) > AngryLidY(kGemiEyeRightX + 24, kGemiEyeRightX, false),
           "gemini angry lids drop toward the center");
    const uint16_t gemini_confused_left = RecolorFacePixel(black, kGemiEyeLeftX, kGemiEyeY, 240, gemini, PixelRect{},
                                                           PixelRect{}, FaceMood::Confused);
    const uint16_t gemini_confused_right = RecolorFacePixel(black, kGemiEyeRightX, kGemiEyeY, 240, gemini, PixelRect{},
                                                            PixelRect{}, FaceMood::Confused);
    Expect(gemini_confused_left != gemini_confused_right, "gemini confused keeps the left eye open and the right lid down");
    const GemiEyePose kiss_pose = GemiEyePoseFor("kiss");
    const uint16_t gemini_kiss_left = RecolorFacePixel(black, kGemiEyeLeftX, kGemiEyeY - 35, 240, gemini, PixelRect{},
                                                       PixelRect{}, FaceMood::Kiss, true, true, true, false, false,
                                                       nullptr, false, false, false, GrokHappyPose{}, kiss_pose);
    const uint16_t gemini_kiss_right = RecolorFacePixel(black, kGemiEyeRightX, kGemiEyeY - 35, 240, gemini, PixelRect{},
                                                        PixelRect{}, FaceMood::Kiss, true, true, true, false, false,
                                                        nullptr, false, false, false, GrokHappyPose{}, kiss_pose);
    Expect(SameRgb(gemini_kiss_left, 0xFFFFFF), "gemini kiss keeps the left happy arc");
    Expect(SameRgb(gemini_kiss_right, 0xFFFFFF), "gemini kiss keeps the right happy arc");
    Expect(kiss_pose.arc_drop == 34 && kiss_pose.arc_thick == 10, "gemini kiss uses the lower v4 arc");

    Expect(GrokShowsLogoEyes("neutral") && GrokShowsLogoEyes(nullptr) && GrokShowsLogoEyes(""),
           "grok logo eyes in neutral");
    GrokHappyPose listen_pose;
    ApplyGrokEmotionPose(&listen_pose, "listen");
    Expect(listen_pose.left_scale == 90 && listen_pose.right_scale == 108 && listen_pose.left_x == kGrokEyeGlyphLeftX &&
               listen_pose.right_x == kGrokEyeGlyphRightX && listen_pose.left_y == kGrokEyeGlyphY &&
               listen_pose.right_y == kGrokEyeGlyphY,
           "grok listen keeps the v4 logo scales and centers");
    GrokHappyPose confused_pose;
    ApplyGrokEmotionPose(&confused_pose, "confused");
    Expect(confused_pose.left_rot == -14 && confused_pose.right_rot == 0, "grok confused keeps the v4 logo tilt");
    Expect(GrokShowsLogoEyes("listen") && GrokShowsLogoEyes("thinking") && GrokShowsLogoEyes("sad") &&
               GrokShowsLogoEyes("loving") && !GrokShowsLogoEyes("happy") && !GrokShowsLogoEyes("cool") &&
               !GrokShowsLogoEyes("winking"),
           "grok logo eyes cover the remaining emotions");
    Expect(GrokShowsHappyEyes("happy") && GrokShowsHappyEyes("laughing") && GrokShowsHappyEyes("confident") &&
               GrokShowsHappyEyes("delicious") && GrokShowsHappyEyes("kiss") && GrokShowsHappyEyes("relaxed") &&
               !GrokShowsHappyEyes("neutral") && !GrokShowsHappyEyes("sad") && !GrokShowsHappyEyes("winking"),
           "grok happy glyph covers the happy family");
    Expect(GrokShowsWinkEyes("winking") && !GrokShowsWinkEyes("neutral"), "grok wink uses the logo on the open eye");

    const int left_origin_x = kGrokEyeGlyphLeftX - kGrokEyeGlyphSize / 2;
    const int right_origin_x = kGrokEyeGlyphRightX - kGrokEyeGlyphSize / 2;
    const int glyph_origin_y = kGrokEyeGlyphY - kGrokEyeGlyphSize / 2;
    const int opaque_x = 82;
    const int opaque_y = 9;
    const int hole_x = 41;
    const int hole_y = 21;
    const uint16_t grok_left = RecolorFacePixel(white, left_origin_x + opaque_x, glyph_origin_y + opaque_y, 240, grok,
                                                PixelRect{}, PixelRect{});
    const uint16_t grok_right = RecolorFacePixel(white, right_origin_x + opaque_x, glyph_origin_y + opaque_y, 240, grok,
                                                 PixelRect{}, PixelRect{});
    const uint16_t grok_hole = RecolorFacePixel(white, left_origin_x + hole_x, glyph_origin_y + hole_y, 240, grok,
                                                PixelRect{}, PixelRect{});
    const uint16_t grok_ground = RecolorFacePixel(white, 8, 180, 240, grok, PixelRect{}, PixelRect{});
    Expect(kGrokEyeGlyphAlpha[opaque_y * kGrokEyeGlyphSize + opaque_x] == 255, "glyph opaque sample");
    Expect(kGrokEyeGlyphAlpha[hole_y * kGrokEyeGlyphSize + hole_x] == 0, "glyph transparent sample");
    Expect(SameRgb(grok_left, 0xFFFFFF) && SameRgb(grok_right, 0xFFFFFF), "grok logo eyes are white");
    Expect(SameRgb(grok_hole, 0x000000) && SameRgb(grok_ground, 0x000000), "grok logo face stays black");
    Expect(grok.background != 0x0077FF && grok.background != 0xFF6A00, "grok face is not blue or orange");
    const uint16_t navy = Rgb888ToPanel565(0x0C102C);
    const int happy_opaque_x = 81;
    const int happy_opaque_y = 19;
    const int happy_tip_x = 87;
    const int happy_tip_y = 12;
    const int happy_point_x = 89;
    const int happy_point_y = 10;
    Expect(kGrokEyeHappyGlyphAlpha[happy_opaque_y * kGrokEyeGlyphSize + happy_opaque_x] == 255,
           "happy glyph opaque sample");
    Expect(kGrokEyeHappyGlyphAlpha[happy_point_y * kGrokEyeGlyphSize + happy_point_x] > 0,
           "happy glyph keeps the pointed diagonal tip");
    Expect(kGrokEyeHappyGlyphAlpha[(happy_point_y - 1) * kGrokEyeGlyphSize + happy_point_x] == 0,
           "happy glyph tip is not rounded past its point");
    Expect(kGrokEyeHappyGlyphAlpha[happy_tip_y * kGrokEyeGlyphSize + happy_tip_x] > 40,
           "happy glyph tip stays narrow");
    const GrokHappyPose happy_pose = GrokHappyPoseFor("happy");
    const GrokHappyPose laugh_pose = GrokHappyPoseFor("laughing");
    const int happy_origin_y = happy_pose.left_y - kGrokEyeGlyphSize / 2;
    const int laugh_origin_y = laugh_pose.left_y - kGrokEyeGlyphSize / 2;
    Expect(happy_pose.left_y == kGrokEyeGlyphY - 14 && happy_pose.right_y == kGrokEyeGlyphY - 14,
           "grok happy raises the v7 eyes by 14");
    Expect(laugh_pose.left_y == kGrokEyeGlyphY - 6 && laugh_pose.right_y == kGrokEyeGlyphY - 6,
           "grok laughing raises the v7 eyes by 6");
    Expect(GrokHappyPoseFor("delicious").left_y == kGrokEyeGlyphY - 14 &&
               GrokHappyPoseFor("kiss").left_y == kGrokEyeGlyphY - 14 &&
               GrokHappyPoseFor("relaxed").left_y == kGrokEyeGlyphY - 14,
           "grok delicious kiss and relaxed raise the v7 eyes by 14");
    const uint16_t grok_happy_eye =
        RecolorFacePixel(navy, left_origin_x + happy_opaque_x, happy_origin_y + happy_opaque_y, 240, grok, PixelRect{},
                         PixelRect{}, FaceMood::Happy, true, true, false, false, true, nullptr, false, false, false,
                         happy_pose);
    const uint16_t grok_happy_right =
        RecolorFacePixel(navy, right_origin_x + happy_opaque_x, happy_origin_y + happy_opaque_y, 240, grok, PixelRect{},
                         PixelRect{}, FaceMood::Happy, true, true, false, false, true, nullptr, false, false, false,
                         happy_pose);
    const uint16_t grok_happy_tip =
        RecolorFacePixel(navy, left_origin_x + happy_tip_x, happy_origin_y + happy_tip_y, 240, grok, PixelRect{},
                         PixelRect{}, FaceMood::Happy, true, true, false, false, true, nullptr, false, false, false,
                         happy_pose);
    const uint16_t grok_happy_bg = RecolorFacePixel(navy, 8, 180, 240, grok, PixelRect{}, PixelRect{}, FaceMood::Happy,
                                                    true, true, false, false, true, nullptr, false, false, false,
                                                    happy_pose);
    Expect(SameRgb(grok_happy_eye, 0xFFFFFF) && SameRgb(grok_happy_right, 0xFFFFFF),
           "grok happy eyes are white at both centers");
    Expect(grok_happy_tip != navy && !SameRgb(grok_happy_tip, 0x000000), "grok happy tip stays on the glyph");
    Expect(SameRgb(grok_happy_bg, 0x000000), "grok happy face stays black");
    const uint16_t grok_source_eye = RecolorFacePixel(white, 50, 90, 240, grok, PixelRect{}, PixelRect{}, FaceMood::Happy,
                                                      true, true, false, false, true, nullptr, false, false, false,
                                                      happy_pose);
    Expect(SameRgb(grok_source_eye, 0x000000), "grok happy hides the original puppy eye");
    const uint16_t grok_laugh_eye =
        RecolorFacePixel(navy, left_origin_x + happy_opaque_x, laugh_origin_y + happy_opaque_y, 240, grok, PixelRect{},
                         PixelRect{}, FaceMood::Happy, true, true, false, false, true, nullptr, false, false, false,
                         laugh_pose);
    Expect(SameRgb(grok_laugh_eye, 0xFFFFFF), "grok laughing uses the happy glyph");
    GrokHappyPose confident_pose;
    GrokEyeArc confident_left;
    GrokEyeArc confident_right;
    confident_left.found = true;
    confident_left.top = 73;
    confident_left.w = 64;
    confident_right.found = true;
    confident_right.top = 60;
    confident_right.w = 72;
    ApplyConfidentGrokPose(&confident_pose, confident_left, confident_right);
    Expect(confident_pose.right_y < confident_pose.left_y && confident_pose.right_scale > confident_pose.left_scale,
           "grok confident keeps the right eye higher and larger");
    const uint16_t flower = Rgb888ToPanel565(0xF2C14E);
    Expect(RecolorFacePixel(flower, 120, 190, 240, grok, PixelRect{}, PixelRect{}, FaceMood::Happy, true, true, false,
                            false, true, nullptr, false, false, false, happy_pose) == flower,
           "grok happy keeps the flower");
    const uint16_t mouth = Rgb888ToPanel565(0xFFFFFF);
    Expect(SameRgb(RecolorFacePixel(mouth, 120, 150, 240, grok, PixelRect{}, PixelRect{}, FaceMood::Kiss, true, true,
                                    false, false, true, nullptr, false, false, false, GrokHappyPoseFor("kiss")),
                   0xFFFFFF),
           "grok kiss keeps the mouth");
    const uint16_t heart_kiss = Rgb888ToPanel565(0xF93043);
    Expect(RecolorFacePixel(heart_kiss, 180, 160, 240, grok, PixelRect{}, PixelRect{}, FaceMood::Kiss, true, true, false,
                            false, true, nullptr, false, false, false, GrokHappyPoseFor("kiss")) == heart_kiss,
           "grok kiss keeps the heart");
    const uint16_t chicken = Rgb888ToPanel565(0xE08A3C);
    Expect(RecolorFacePixel(chicken, 120, 180, 240, grok, PixelRect{}, PixelRect{}, FaceMood::Happy, true, true, false,
                            false, true, nullptr, false, false, false, GrokHappyPoseFor("delicious")) == chicken,
           "grok delicious keeps the chicken");
    const uint16_t cup = Rgb888ToPanel565(0xE85A6A);
    Expect(RecolorFacePixel(cup, 120, 180, 240, grok, PixelRect{}, PixelRect{}, FaceMood::Happy, true, true, false, false,
                            true, nullptr, false, false, false, GrokHappyPoseFor("relaxed")) == cup,
           "grok relaxed keeps the cup");
    Expect(RecolorFacePixel(hand, 70, 180, 240, grok, PixelRect{}, PixelRect{}, FaceMood::Happy, true, true, false, false,
                            true, nullptr, false, false, false, laugh_pose) == hand,
           "grok laughing keeps the hands");
    const uint16_t stripe = Rgb888ToPanel565(0xB6B7C0);
    Expect(PanelPixelLuma(stripe) >= 280 && PanelPixelLuma(stripe) < 700 && FacePixelEyeTone(stripe),
           "cool stripe is a mid gray");
    Expect(RecolorFacePixel(stripe, 70, 120, 240, grok, PixelRect{}, PixelRect{}, FaceMood::Open, true, true, false,
                            false, false, nullptr, false, false, true) == stripe,
           "grok cool keeps the gray lens stripes");
    Expect(RecolorFacePixel(stripe, 70, 120, 240, nemo, PixelRect{}, PixelRect{}, FaceMood::Open, true, true, true, false,
                            false, nullptr, false, false, true) == Rgb888ToPanel565(0xFFFFFF),
           "nemo cool fallback still paints the white pill");
    Expect(RecolorFacePixel(glass, 40, 113, 240, nemo, PixelRect{}, PixelRect{}) == glass,
           "nemo cool keeps the glasses color");
    Expect(RecolorFacePixel(stripe, 70, 120, 240, grok, PixelRect{}, PixelRect{}, FaceMood::Open, true, true, true) ==
               Rgb888ToPanel565(0x000000),
           "grok listen drops the original mid-gray eye edge");
    Expect(RecolorFacePixel(stripe, 70, 120, 240, nemo, PixelRect{}, PixelRect{}) == Rgb888ToPanel565(0xFFFFFF),
           "nemo listen draws the white pill over the original eye");
    Expect(RecolorFacePixel(stripe, 40, 120, 240, nemo, PixelRect{}, PixelRect{}) == RecolorPixel(black, 120, 240, nemo) &&
               RecolorFacePixel(stripe, 40, 120, 240, chief, PixelRect{}, PixelRect{}) == RecolorPixel(black, 120, 240, chief) &&
               RecolorFacePixel(stripe, 40, 120, 240, bot, PixelRect{}, PixelRect{}) == RecolorPixel(black, 120, 240, bot),
           "chief and bot hide the original ring eyes");
    Expect(kPillEyeW == 44 && kPillEyeH == 74 && kPillEyeR == 22, "bot pill eyes match the 44x74 capsule");
    Expect(PillEyeAt(kFaceEyeLeftX, kFaceEyeY, kFaceEyeLeftX, kFaceEyeY, 100) &&
               PillEyeAt(kFaceEyeLeftX, kFaceEyeY - 36, kFaceEyeLeftX, kFaceEyeY, 100) &&
               !PillEyeAt(kFaceEyeLeftX + 23, kFaceEyeY, kFaceEyeLeftX, kFaceEyeY, 100) &&
               !PillEyeAt(kFaceEyeLeftX, kFaceEyeY - 38, kFaceEyeLeftX, kFaceEyeY, 100),
           "bot pill is a filled 44 by 74 capsule");
    Expect(SameRgb(RecolorFacePixel(white, kFaceEyeLeftX, kFaceEyeY, 240, nemo, PixelRect{}, PixelRect{}), 0xFFFFFF) &&
               RecolorFacePixel(white, kFaceEyeLeftX + 30, kFaceEyeY, 240, nemo, PixelRect{}, PixelRect{}) ==
                   RecolorPixel(black, kFaceEyeY, 240, nemo),
           "nemo neutral uses the white pill and drops the ring");
    Expect(SameRgb(RecolorFacePixel(black, kFaceEyeLeftX, kFaceEyeY - 42, 240, nemo, PixelRect{}, PixelRect{},
                                    FaceMood::Happy),
                   0xFFFFFF),
           "nemo happy keeps the white arcs");
    const uint16_t wink_logo = RecolorFacePixel(navy, left_origin_x + opaque_x, glyph_origin_y + opaque_y, 240, grok,
                                                PixelRect{}, PixelRect{}, FaceMood::Open, true, false, false, false,
                                                false, nullptr, false, true);
    const uint16_t wink_closed = RecolorFacePixel(white, 164, 120, 240, grok, PixelRect{}, PixelRect{}, FaceMood::Open,
                                                  true, false, false, false, false, nullptr, false, true);
    const uint16_t wink_lid = Rgb888ToPanel565(0x505050);
    Expect(PanelPixelLuma(wink_lid) >= 120 && PanelPixelLuma(wink_lid) < 280 && FacePixelEyeTone(wink_lid),
           "closed wink lid has a mid gray edge");
    const uint16_t wink_edge = RecolorFacePixel(wink_lid, 164, 120, 240, grok, PixelRect{}, PixelRect{}, FaceMood::Open,
                                                true, false, false, false, false, nullptr, false, true);
    Expect(SameRgb(wink_logo, 0xFFFFFF), "grok wink paints the open eye with the logo");
    Expect(SameRgb(wink_closed, 0xFFFFFF), "grok wink keeps the closed eye");
    Expect(SameRgb(wink_edge, 0xFFFFFF), "grok wink keeps the full closed lid");
    Expect(EyeOpenFromBrightCount(3283) && !EyeOpenFromBrightCount(80),
           "grok wink measures the open eye from the bright count");
    bool wink_left = true;
    bool wink_right = true;
    DecideWinkEyes(3283, 80, &wink_left, &wink_right);
    Expect(wink_left && !wink_right, "full wink keeps the open eye and closes the other");
    DecideWinkEyes(3215, 647, &wink_left, &wink_right);
    Expect(wink_left && !wink_right, "half wink keeps the closing eye closed");
    DecideWinkEyes(2835, 2819, &wink_left, &wink_right);
    Expect(wink_left && wink_right, "wink start keeps both eyes open");
    uint16_t wink_src[240 * 240] = {};
    uint16_t wink_dst[240 * 240] = {};
    uint8_t wink_keep[240 * 240] = {};
    int wink_stack[240 * 240] = {};
    for (int y = 80; y <= 150; ++y) {
        for (int x = 40; x <= 100; ++x) {
            wink_src[y * 240 + x] = white;
        }
    }
    for (int y = 140; y <= 144; ++y) {
        for (int x = 140; x <= 196; ++x) {
            wink_src[y * 240 + x] = white;
        }
    }
    RecolorGemiFrame(wink_src, wink_dst, 240, 240, gemini, FaceMood::Open, true, true, wink_keep, wink_stack, 240 * 240,
                     "winking");
    Expect(SameRgb(wink_dst[142 * 240 + 196], 0xFFFFFF), "gemini wink keeps the original closed eye");
    Expect(wink_dst[100 * 240 + 168] == Rgb888ToPanel565(FaceBackgroundRgb(100, 240, gemini)),
           "gemini wink does not paint an anime eye over the closed side");
    Expect(wink_dst[120 * 240 + 71] != Rgb888ToPanel565(FaceBackgroundRgb(120, 240, gemini)),
           "gemini wink paints the open eye with the neutral anime eye");
    Expect(HappyArcAt(kGemiEyeLeftX, kGemiEyeY - 62, kGemiEyeLeftX, kGemiEyeY), "gemini happy arc sits higher");
    Expect(!HappyArcAt(kGemiEyeLeftX, kGemiEyeY + 28, kGemiEyeLeftX, kGemiEyeY),
           "gemini happy arc leaves the previous band");
    Expect(HappyArcAt(kGemiEyeLeftX, kGemiEyeY - 56, kGemiEyeLeftX, kGemiEyeY, kGemiLaughRise),
           "gemini laughing arc sits below the happy arc and above the old band");
    Expect(!HappyArcAt(kGemiEyeLeftX, kGemiEyeY - 74, kGemiEyeLeftX, kGemiEyeY, kGemiLaughRise),
           "gemini laughing arc stays below the happy peak");
    Expect(SleepyArcCentered(kGemiEyeLeftX, kGemiEyeY + 26, kGemiEyeLeftX, kGemiEyeY, 100),
           "gemini sleepy arc sits lower");
    Expect(!SleepyArcCentered(kGemiEyeLeftX, kGemiEyeY - 36, kGemiEyeLeftX, kGemiEyeY, 100),
           "gemini sleepy arc leaves the happy band");
    Expect(PillEyeAt(kFaceEyeLeftX + 20, kFaceEyeY, kFaceEyeLeftX, kFaceEyeY, 100, true) &&
               !PillEyeAt(kFaceEyeLeftX, kFaceEyeY + 20, kFaceEyeLeftX, kFaceEyeY, 100, true),
           "bot sleepy pill is a short horizontal capsule");
    Expect(PillEyeAt(kFaceEyeLeftX, kFaceEyeY, kFaceEyeLeftX, kFaceEyeY, 100, false, true) &&
               PillEyeAt(kFaceEyeLeftX, kFaceEyeY + 20, kFaceEyeLeftX, kFaceEyeY, 100, false, true) &&
               !PillEyeAt(kFaceEyeLeftX, kFaceEyeY + 28, kFaceEyeLeftX, kFaceEyeY, 100, false, true),
           "bot embarrassed pill stays short");
    GemiEyePose confident_gemi;
    GrokEyeArc gemi_left;
    GrokEyeArc gemi_right;
    gemi_left.found = true;
    gemi_left.top = 73;
    gemi_left.w = 64;
    gemi_right.found = true;
    gemi_right.top = 60;
    gemi_right.w = 72;
    ApplyConfidentGemiPose(&confident_gemi, gemi_left, gemi_right);
    Expect(confident_gemi.right_rise > confident_gemi.left_rise &&
               confident_gemi.right_scale > confident_gemi.left_scale,
           "gemini confident keeps the right eye higher and larger");
    uint8_t gemi_keep_eye[240 * 240] = {};
    const uint16_t hidden_arc = RecolorFacePixel(white, 160, 40, 240, gemini, PixelRect{}, PixelRect{}, FaceMood::Happy,
                                                 true, true, true, false, false, gemi_keep_eye);
    Expect(hidden_arc == Rgb888ToPanel565(FaceBackgroundRgb(40, 240, gemini)),
           "gemini hides the original raised arc");
    const uint16_t hidden_claude = RecolorFacePixel(white, 160, 62, 240, claude, PixelRect{}, PixelRect{}, FaceMood::Open,
                                                    true, true, true, false, false, gemi_keep_eye);
    Expect(hidden_claude == Rgb888ToPanel565(FaceBackgroundRgb(62, 240, claude)),
           "claude hides the original raised arc");
    const uint16_t grok_sad_bg = RecolorFacePixel(navy, 8, 180, 240, grok, PixelRect{}, PixelRect{}, FaceMood::Open, true,
                                                  true, true);
    const uint16_t grok_sad_eye = RecolorFacePixel(white, 76, 120, 240, grok, PixelRect{}, PixelRect{}, FaceMood::Open,
                                                   true, true, true);
    Expect(SameRgb(grok_sad_bg, 0x000000), "grok other emotions stay on black");
    Expect(grok_sad_eye != white, "grok other emotions drop the original puppy eye");
    const uint16_t tear = Rgb888ToPanel565(0x3DBFFF);
    const uint16_t heart = Rgb888ToPanel565(0xF93043);
    Expect(RecolorFacePixel(hand, 120, 180, 240, grok, PixelRect{}, PixelRect{}, FaceMood::Open, true, true, false) == hand,
           "grok thinking keeps the hand color");
    Expect(RecolorFacePixel(tear, 46, 150, 240, grok, PixelRect{}, PixelRect{}, FaceMood::Sad, true, true, false) == tear,
           "grok crying keeps the tear color");
    Expect(RecolorFacePixel(heart, 76, 110, 240, grok, PixelRect{}, PixelRect{}, FaceMood::Open, true, true, false) == heart,
           "grok loving keeps the heart color");
    Expect(RecolorFacePixel(glass, 40, 113, 240, grok, PixelRect{}, PixelRect{}, FaceMood::Open, true, true, false) == glass,
           "grok cool keeps the glasses color");
    Expect(RecolorFacePixel(hand, 120, 180, 240, nemo, PixelRect{}, PixelRect{}) == hand &&
               RecolorFacePixel(hand, 120, 180, 240, chief, PixelRect{}, PixelRect{}) == hand &&
               RecolorFacePixel(hand, 120, 180, 240, junior, PixelRect{}, PixelRect{}) == hand &&
               RecolorFacePixel(hand, 120, 180, 240, bot, PixelRect{}, PixelRect{}) == hand,
           "nemo chief junior and bot keep the hand color");
    Expect(RecolorFacePixel(heart, 76, 110, 240, nemo, PixelRect{}, PixelRect{}) == heart,
           "nemo loving keeps the heart color");
    Expect(SameRgb(RecolorFacePixel(white, 76, 120, 240, nemo, PixelRect{}, PixelRect{}), 0xFFFFFF) &&
               SameRgb(RecolorFacePixel(white, 76, 120, 240, chief, PixelRect{}, PixelRect{}), 0xFFFFFF),
           "nemo and chief eyes stay white");
    const uint16_t faint = Rgb888ToPanel565(0x42455B);
    Expect(PanelPixelLuma(faint) >= 120 && PanelPixelLuma(faint) < 280 && FacePixelEyeTone(faint),
           "listen speck is a faint gray");
    Expect(RecolorFacePixel(faint, 103, 1, 240, nemo, PixelRect{}, PixelRect{}) == RecolorPixel(faint, 1, 240, nemo) &&
               RecolorFacePixel(faint, 103, 1, 240, chief, PixelRect{}, PixelRect{}) == RecolorPixel(faint, 1, 240, chief) &&
               RecolorFacePixel(faint, 103, 1, 240, junior, PixelRect{}, PixelRect{}) == RecolorPixel(faint, 1, 240, junior) &&
               RecolorFacePixel(faint, 103, 1, 240, bot, PixelRect{}, PixelRect{}) == RecolorPixel(faint, 1, 240, bot),
           "nemo chief junior and bot leave faint gray specks in the background");
    Expect(SameRgb(RecolorFacePixel(faint, 103, 1, 240, grok, PixelRect{}, PixelRect{}, FaceMood::Open, true, true, false),
                   0x000000),
           "grok leaves faint gray specks on black");
    Expect(SameRgb(RecolorFacePixel(wave, 220, 72, 240, nemo, PixelRect{}, PixelRect{}), 0xFFFFFF),
           "nemo listen keeps the white waves");
    const uint16_t gemini_sad_eye = RecolorFacePixel(white, kGemiEyeLeftX, 120, 240, gemini, PixelRect{}, PixelRect{}, FaceMood::Open,
                                                     true, true, true, false);
    const uint16_t gemini_sad_bg = RecolorFacePixel(navy, 8, 180, 240, gemini, PixelRect{}, PixelRect{}, FaceMood::Open,
                                                    true, true, true, false);
    const uint16_t gemini_sad_rim = RecolorFacePixel(white, kGemiEyeLeftX, 50, 240, gemini, PixelRect{}, PixelRect{});
    const uint16_t gemini_rim_bg = Rgb888ToPanel565(FaceBackgroundRgb(50, 240, gemini));
    Expect(SameRgb(gemini_sad_eye, 0x12062E), "gemini sad keeps anime eyes");
    Expect(gemini_sad_bg != gemini_sad_eye && !SameRgb(gemini_sad_bg, 0x0C102C),
           "gemini sad keeps the gradient behind the anime eyes");
    Expect(gemini_sad_rim == gemini_rim_bg, "gemini hides the puppy eye rim");
    Expect(RecolorFacePixel(faint, 20, 40, 240, gemini, PixelRect{}, PixelRect{}) ==
               Rgb888ToPanel565(FaceBackgroundRgb(40, 240, gemini)),
           "gemini leaves faint gray circles in the background");
    Expect(RecolorFacePixel(faint, 20, 40, 240, claude, PixelRect{}, PixelRect{}) ==
               Rgb888ToPanel565(FaceBackgroundRgb(40, 240, claude)),
           "claude leaves faint gray circles in the background");
    uint16_t mouth_src[240 * 240] = {};
    uint16_t mouth_dst[240 * 240] = {};
    uint8_t mouth_keep[240 * 240] = {};
    int mouth_stack[240 * 240] = {};
    for (int y = 156; y <= 200; ++y) {
        for (int x = 104; x <= 128; ++x) {
            mouth_src[y * 240 + x] = white;
        }
    }
    RecolorGemiFrame(mouth_src, mouth_dst, 240, 240, gemini, FaceMood::Open, true, true, mouth_keep, mouth_stack,
                     240 * 240);
    Expect(SameRgb(mouth_dst[160 * 240 + 110], 0xFFFFFF) && SameRgb(mouth_dst[160 * 240 + 112], 0xFFFFFF),
           "gemini keeps the shocked mouth inside the puppy eye boxes");
    uint16_t halo_src[240 * 240] = {};
    uint16_t halo_dst[240 * 240] = {};
    uint8_t halo_keep[240 * 240] = {};
    int halo_stack[240 * 240] = {};
    halo_src[1 * 240 + 103] = faint;
    halo_src[1 * 240 + 104] = faint;
    halo_src[1 * 240 + 105] = faint;
    RecolorGemiFrame(halo_src, halo_dst, 240, 240, gemini, FaceMood::Open, true, true, halo_keep, halo_stack, 240 * 240);
    Expect(halo_dst[1 * 240 + 104] == Rgb888ToPanel565(FaceBackgroundRgb(1, 240, gemini)),
           "gemini listen drops faint halo dots");
    RecolorGemiFrame(halo_src, halo_dst, 240, 240, claude, FaceMood::Open, true, true, halo_keep, halo_stack, 240 * 240);
    Expect(halo_dst[1 * 240 + 104] == Rgb888ToPanel565(FaceBackgroundRgb(1, 240, claude)),
           "claude listen drops faint halo dots");
    uint16_t confused_src[240 * 240] = {};
    uint16_t confused_dst[240 * 240] = {};
    uint8_t confused_keep[240 * 240] = {};
    int confused_stack[240 * 240] = {};
    const uint16_t mark = Rgb888ToPanel565(0xFFFFFF);
    for (int y = 53; y <= 67; ++y) {
        for (int x = 77; x <= 85; ++x) {
            confused_src[y * 240 + x] = mark;
        }
        for (int x = 153; x <= 163; ++x) {
            confused_src[y * 240 + x] = mark;
        }
    }
    for (int y = 70; y <= 148; ++y) {
        for (int x = 34; x <= 105; ++x) {
            confused_src[y * 240 + x] = mark;
        }
    }
    RecolorGemiFrame(confused_src, confused_dst, 240, 240, gemini, FaceMood::Confused, true, true, confused_keep,
                     confused_stack, 240 * 240);
    Expect(SameRgb(confused_dst[58 * 240 + 80], 0xFFFFFF) && SameRgb(confused_dst[58 * 240 + 158], 0xFFFFFF),
           "gemini confused keeps the small question marks");
    uint16_t tear_src[240 * 240] = {};
    uint16_t tear_dst[240 * 240] = {};
    uint8_t tear_keep[240 * 240] = {};
    int tear_stack[240 * 240] = {};
    for (int y = 100; y <= 155; ++y) {
        for (int x = 40; x <= 52; ++x) {
            tear_src[y * 240 + x] = tear;
        }
        for (int x = 188; x <= 200; ++x) {
            tear_src[y * 240 + x] = tear;
        }
    }
    RecolorGemiFrame(tear_src, tear_dst, 240, 240, gemini, FaceMood::Sad, true, true, tear_keep, tear_stack, 240 * 240);
    Expect(tear_dst[120 * 240 + 46] == tear && tear_dst[120 * 240 + 194] == tear,
           "gemini crying keeps the tears and does not treat them as glasses");
    Expect(RecolorFacePixel(photo_dark, left_origin_x + opaque_x, glyph_origin_y + opaque_y, 240, grok, full,
                            PixelRect{}) == photo_dark,
           "grok preview keeps photo pixel");
    Expect(RecolorFacePixel(cam_green, badge.x + 4, badge.y + 4, 240, grok, PixelRect{}, badge) == cam_green,
           "grok leaves CAM green");

    SpeakerFace held = nemo;
    SpeakerFace closed = FaceWhileSession(false, held);
    Expect(!closed.active, "closed session drops the speaker palette");
    Expect(RecolorPixel(photo_dark, 20, 240, closed) == photo_dark, "closed session keeps the original pixel");
    Expect(FaceWhileSession(true, held).active, "open session keeps the speaker palette");
    Expect(FaceWhileSession(true, grok).active && FaceWhileSession(true, grok).eyes == EyeStyle::GrokLogo,
           "open grok session keeps the logo face");

    uint16_t dirty_src[240 * 240] = {};
    uint16_t dirty_dst[240 * 240] = {};
    uint8_t dirty_keep[240 * 240] = {};
    int dirty_stack[240 * 240] = {};
    const uint16_t puppy_white = Rgb888ToPanel565(0xFFFFFF);
    const uint16_t puppy_navy = Rgb888ToPanel565(0x10284A);
    const uint16_t dirty_red = Rgb888ToPanel565(0x9C3041);
    for (int y = 90; y <= 150; ++y) {
        for (int x = 34; x <= 105; ++x) {
            dirty_src[y * 240 + x] = puppy_white;
        }
        for (int x = 132; x <= 204; ++x) {
            dirty_src[y * 240 + x] = puppy_white;
        }
    }
    dirty_src[100 * 240 + 76] = dirty_red;
    dirty_src[104 * 240 + 164] = dirty_red;
    RecolorBotFrame(dirty_src, dirty_dst, 240, 240, nemo, FaceMood::Open, true, true, "loving", dirty_keep, dirty_stack,
                    240 * 240);
    Expect(dirty_dst[100 * 240 + 76] != dirty_red && dirty_dst[104 * 240 + 164] != dirty_red,
           "nemo loving clears leftover red specks inside the pills");
    Expect(SameRgb(dirty_dst[kFaceEyeY * 240 + kFaceEyeLeftX], 0xF93043) ||
               SameRgb(dirty_dst[(kFaceEyeY + 4) * 240 + kFaceEyeLeftX], 0xF93043),
           "nemo loving still paints the hearts");

    for (int i = 0; i < 240 * 240; ++i) {
        dirty_src[i] = 0;
        dirty_dst[i] = 0;
        dirty_keep[i] = 0;
    }
    for (int y = 90; y <= 140; ++y) {
        for (int x = 34; x <= 105; ++x) {
            dirty_src[y * 240 + x] = puppy_white;
        }
        for (int x = 132; x <= 204; ++x) {
            dirty_src[y * 240 + x] = puppy_white;
        }
    }
    dirty_src[96 * 240 + 40] = puppy_navy;
    dirty_src[170 * 240 + 70] = puppy_navy;
    dirty_src[172 * 240 + 168] = puppy_navy;
    RecolorBotFrame(dirty_src, dirty_dst, 240, 240, nemo, FaceMood::Sad, true, true, "crying", dirty_keep, dirty_stack,
                    240 * 240);
    Expect(dirty_dst[96 * 240 + 40] == Rgb888ToPanel565(FaceBackgroundRgb(96, 240, nemo)),
           "nemo crying clears navy specks above the eyes");
    Expect(dirty_dst[170 * 240 + 70] == Rgb888ToPanel565(FaceBackgroundRgb(170, 240, nemo)) &&
               dirty_dst[172 * 240 + 168] == Rgb888ToPanel565(FaceBackgroundRgb(172, 240, nemo)),
           "nemo crying clears leftover tear triangles");
    const int cry_cy = kFaceEyeY + BotEyeDy(nemo, "crying");
    Expect(SameRgb(dirty_dst[(cry_cy + 16) * 240 + kFaceEyeLeftX], 0x39BEFF),
           "nemo crying still seats the tears on the pills");
    const uint16_t falling_tear = Rgb888ToPanel565(0x206594);
    dirty_dst[180 * 240 + 70] = falling_tear;
    dirty_dst[181 * 240 + 70] = falling_tear;
    dirty_dst[181 * 240 + 71] = falling_tear;
    dirty_dst[220 * 240 + 62] = puppy_navy;
    CleanBotFaceResiduals(dirty_dst, 240, 240, nemo, FaceMood::Sad, true, true, "crying", BotEyeDy(nemo, "crying"), true);
    Expect(dirty_dst[180 * 240 + 70] == falling_tear && dirty_dst[181 * 240 + 71] == falling_tear,
           "nemo crying keeps the falling tear drops");
    Expect(dirty_dst[220 * 240 + 62] == Rgb888ToPanel565(FaceBackgroundRgb(220, 240, nemo)),
           "nemo crying clears the dark triangles under the drops");

    for (int i = 0; i < 240 * 240; ++i) {
        dirty_src[i] = 0;
        dirty_dst[i] = 0;
        dirty_keep[i] = 0;
    }
    for (int y = 120; y <= 154; ++y) {
        for (int x = 34; x <= 102; ++x) {
            dirty_src[y * 240 + x] = puppy_white;
        }
        for (int x = 136; x <= 204; ++x) {
            dirty_src[y * 240 + x] = puppy_white;
        }
    }
    dirty_src[104 * 240 + 30] = puppy_navy;
    dirty_src[103 * 240 + 206] = puppy_navy;
    RecolorBotFrame(dirty_src, dirty_dst, 240, 240, nemo, FaceMood::Sleepy, true, true, "sleepy", dirty_keep, dirty_stack,
                    240 * 240);
    Expect(dirty_dst[104 * 240 + 30] == Rgb888ToPanel565(FaceBackgroundRgb(104, 240, nemo)) &&
               dirty_dst[103 * 240 + 206] == Rgb888ToPanel565(FaceBackgroundRgb(103, 240, nemo)),
           "nemo sleepy clears floating side specks");

    for (int i = 0; i < 240 * 240; ++i) {
        dirty_src[i] = 0;
        dirty_dst[i] = 0;
        dirty_keep[i] = 0;
    }
    for (int y = 90; y <= 151; ++y) {
        for (int x = 34; x <= 105; ++x) {
            dirty_src[y * 240 + x] = puppy_white;
        }
        for (int x = 132; x <= 204; ++x) {
            dirty_src[y * 240 + x] = puppy_white;
        }
    }
    RecolorGrokFrame(dirty_src, dirty_dst, 240, 240, grok, true, true, "sad", dirty_keep, dirty_stack, 240 * 240);
    bool smooth_lid = true;
    for (int x = 40; x < 104; ++x) {
        int left_step = GrokSadLidY(x + 1, 76, true, 120) - GrokSadLidY(x, 76, true, 120);
        int right_step = GrokSadLidY(x + 1 + 88, 164, false, 120) - GrokSadLidY(x + 88, 164, false, 120);
        if (left_step < 0) {
            left_step = -left_step;
        }
        if (right_step < 0) {
            right_step = -right_step;
        }
        if (left_step > 1 || right_step > 1) {
            smooth_lid = false;
        }
    }
    Expect(smooth_lid, "grok sad eyelid cut stays continuous");
    Expect(GrokSadLidY(40, 76, true, 120) > GrokSadLidY(100, 76, true, 120) &&
               GrokSadLidY(200, 164, false, 120) > GrokSadLidY(140, 164, false, 120),
           "grok sad lids droop toward the outer corners");
    Expect(GrokSadLidY(40, 76, true, 120) == BotSadLidY(40, 76, true, 120) &&
               GrokSadLidY(100, 76, true, 120) == BotSadLidY(100, 76, true, 120) &&
               GrokSadLidY(200, 164, false, 120) == BotSadLidY(200, 164, false, 120),
           "grok sad lids use the Original sad angle");
    Expect(GrokAngryLidY(40, 76, true, 120) < GrokAngryLidY(100, 76, true, 120) &&
               GrokAngryLidY(200, 164, false, 120) < GrokAngryLidY(140, 164, false, 120),
           "grok angry lids drop toward the center");
    Expect(GrokAngryLidY(40, 76, true, 120) == BotAngryLidY(40, 76, true, 120) &&
               GrokAngryLidY(100, 76, true, 120) == BotAngryLidY(100, 76, true, 120) &&
               GrokAngryLidY(200, 164, false, 120) == BotAngryLidY(200, 164, false, 120),
           "grok angry lids use the Original angry angle");
    int logo_pixels = 0;
    for (int i = 0; i < 240 * 240; ++i) {
        if (PanelPixelLuma(dirty_dst[i]) >= 280) {
            logo_pixels += 1;
        }
    }
    Expect(logo_pixels > 200, "grok sad still paints the cut logo eyes");

    uint16_t claude_src[240 * 240] = {};
    uint16_t claude_dst[240 * 240] = {};
    uint8_t claude_keep[240 * 240] = {};
    int claude_stack[240 * 240] = {};
    RecolorGemiFrame(claude_src, claude_dst, 240, 240, claude, FaceMood::Open, true, true, claude_keep, claude_stack,
                     240 * 240, "neutral");
    Expect(SameRgb(claude_dst[120 * 240 + 80], 0xFFFFFF) && SameRgb(claude_dst[120 * 240 + 160], 0xFFFFFF),
           "claude neutral paints starburst centers");
    Expect(claude_dst[120 * 240 + 8] == Rgb888ToPanel565(FaceBackgroundRgb(120, 240, claude)),
           "claude neutral keeps terracotta background");
    for (int y = 70; y <= 100; ++y) {
        for (int x = 40; x <= 100; ++x) {
            claude_src[y * 240 + x] = white;
        }
    }
    RecolorGemiFrame(claude_src, claude_dst, 240, 240, claude, FaceMood::Happy, true, true, claude_keep, claude_stack,
                     240 * 240, "happy");
    Expect(SameRgb(claude_dst[80 * 240 + 70], 0xFFFFFF), "claude happy keeps the original white arc");
    Expect(claude_dst[120 * 240 + 80] == Rgb888ToPanel565(FaceBackgroundRgb(120, 240, claude)),
           "claude happy does not paint a starburst");
    RecolorGemiFrame(claude_src, claude_dst, 240, 240, claude, FaceMood::Sad, true, true, claude_keep, claude_stack,
                     240 * 240, "sad");
    Expect(claude_dst[100 * 240 + 80] == Rgb888ToPanel565(FaceBackgroundRgb(100, 240, claude)),
           "claude sad cuts the starburst above the lid");
    Expect(SameRgb(claude_dst[127 * 240 + 80], 0xFFFFFF), "claude sad keeps the starburst below the lid");
    RecolorGemiFrame(claude_src, claude_dst, 240, 240, claude, FaceMood::Open, true, true, claude_keep, claude_stack,
                     240 * 240, "winking");
    Expect(SameRgb(claude_dst[119 * 240 + 168], 0xFFFFFF), "claude winking paints the right closed line");
    Expect(SameRgb(claude_dst[120 * 240 + 80], 0xFFFFFF), "claude winking keeps the left starburst");

    for (int i = 0; i < 240 * 240; ++i) {
        claude_src[i] = 0;
    }
    const uint16_t kiss_heart = Rgb888ToPanel565(0x8B2038);
    for (int y = 156; y <= 164; ++y) {
        for (int x = 166; x <= 174; ++x) {
            claude_src[y * 240 + x] = kiss_heart;
        }
    }
    RecolorGemiFrame(claude_src, claude_dst, 240, 240, claude, FaceMood::Kiss, true, true, claude_keep, claude_stack,
                     240 * 240, "kiss");
    Expect(claude_dst[160 * 240 + 170] == kiss_heart, "claude kiss keeps the red heart");

    for (int i = 0; i < 240 * 240; ++i) {
        claude_src[i] = 0;
    }
    const uint16_t cool_stripe = Rgb888ToPanel565(0xB6B7C0);
    for (int y = 116; y <= 124; ++y) {
        for (int x = 66; x <= 74; ++x) {
            claude_src[y * 240 + x] = cool_stripe;
        }
    }
    RecolorGemiFrame(claude_src, claude_dst, 240, 240, claude, FaceMood::Open, true, true, claude_keep, claude_stack,
                     240 * 240, "cool");
    Expect(claude_dst[120 * 240 + 70] == cool_stripe, "claude cool keeps the gray lens stripes");

    for (int i = 0; i < 240 * 240; ++i) {
        claude_src[i] = 0;
    }
    for (int y = 96; y <= 104; ++y) {
        for (int x = 186; x <= 190; ++x) {
            claude_src[y * 240 + x] = white;
        }
    }
    RecolorGemiFrame(claude_src, claude_dst, 240, 240, claude, FaceMood::Open, true, true, claude_keep, claude_stack,
                     240 * 240, "listen");
    Expect(claude_dst[100 * 240 + 188] == Rgb888ToPanel565(FaceBackgroundRgb(100, 240, claude)),
           "claude listen drops the original eye rim beside the starburst");

    for (int i = 0; i < 240 * 240; ++i) {
        claude_src[i] = 0;
    }
    for (int x = 64; x <= 78; ++x) {
        claude_src[71 * 240 + x] = white;
    }
    claude_src[50 * 240 + 120] = white;
    RecolorGemiFrame(claude_src, claude_dst, 240, 240, claude, FaceMood::Confused, true, true, claude_keep, claude_stack,
                     240 * 240, "confused");
    Expect(claude_dst[71 * 240 + 70] == Rgb888ToPanel565(FaceBackgroundRgb(71, 240, claude)),
           "claude confused drops the original eye-top dashes");

    for (int i = 0; i < 240 * 240; ++i) {
        claude_src[i] = 0;
    }
    const uint16_t sleepy_z = Rgb888ToPanel565(0x1A2F4F);
    for (int y = 76; y <= 84; ++y) {
        for (int x = 10; x <= 18; ++x) {
            claude_src[y * 240 + x] = sleepy_z;
        }
    }
    RecolorGemiFrame(claude_src, claude_dst, 240, 240, claude, FaceMood::Sleepy, true, true, claude_keep, claude_stack,
                     240 * 240, "sleepy");
    Expect(SameRgb(claude_dst[80 * 240 + 14], 0xFFFFFF), "claude sleepy keeps the full left z");

    if (g_failures != 0) {
        std::printf("failures %d\n", g_failures);
        return 1;
    }
    std::printf("speaker palette host test passed\n");
    return 0;
}

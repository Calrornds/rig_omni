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
    const uint16_t gemini_sclera = RecolorFacePixel(black, kGemiEyeLeftX + 36, kGemiEyeY, 240, gemini,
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
    const uint16_t gemini_happy = RecolorFacePixel(black, kGemiEyeLeftX, kGemiEyeY - 16, 240, gemini,
                                                   PixelRect{}, PixelRect{}, FaceMood::Happy);
    Expect(SameRgb(gemini_happy, 0xFFFFFF), "gemini happy arc is white");
    const uint16_t gemini_spark = RecolorFacePixel(black, 22, 50, 240, gemini, PixelRect{}, PixelRect{});
    Expect(SameRgb(gemini_spark, 0xFFFFFF), "gemini sparkle is white");

    const uint16_t claude_center = RecolorFacePixel(black, kFaceEyeLeftX, kFaceEyeY, 240, claude,
                                                    PixelRect{}, PixelRect{});
    const uint16_t claude_ray = RecolorFacePixel(black, kFaceEyeLeftX + kStarburstRadius - 2, kFaceEyeY, 240,
                                                 claude, PixelRect{}, PixelRect{});
    const uint16_t claude_gap = RecolorFacePixel(black, kFaceEyeLeftX + 16, kFaceEyeY + 16, 240, claude,
                                                 PixelRect{}, PixelRect{});
    Expect(SameRgb(claude_center, 0xFFFFFF), "claude starburst center");
    Expect(SameRgb(claude_ray, 0xFFFFFF), "claude starburst ray");
    Expect(SameRgb(claude_gap, 0xD97757), "claude gap stays terracotta");
    Expect(claude.emotions == EmotionScope::Query && chief.emotions == EmotionScope::Query &&
               junior.emotions == EmotionScope::Query && bot.emotions == EmotionScope::Query,
           "claude chief junior and bot stay on query emotions");
    Expect(gemini.emotions == EmotionScope::Full && nemo.emotions == EmotionScope::Full,
           "gemini and nemo keep every emotion");
    Expect(std::strcmp(EmotionForSpeaker(claude, "happy"), "neutral") == 0, "claude maps happy back to neutral");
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
    Expect(cool_dst[120 * 240 + 31] == glass &&
               cool_dst[70 * 240 + kGemiEyeLeftX] == Rgb888ToPanel565(FaceBackgroundRgb(70, 240, gemini)),
           "gemini cool draws the design frames and clips the eyes to the lenses");
    Expect(FaceAccessoryPixel(wave, 24, 120) && !FaceAccessoryPixel(wave, 40, 120),
           "puppy eye whites stay inside the eye mask");
    Expect(FaceMoodFromEmotion("happy") == FaceMood::Happy, "happy emotion maps");
    Expect(FaceMoodFromEmotion("loving") == FaceMood::Open, "loving keeps open anime eyes");
    Expect(FaceMoodFromEmotion("silly") == FaceMood::Open, "silly keeps open anime eyes");
    Expect(FaceMoodFromEmotion("neutral") == FaceMood::Open, "neutral emotion maps");
    Expect(FaceMoodFromEmotion("sleepy") == FaceMood::Sleepy, "sleepy emotion maps");
    Expect(FaceMoodFromEmotion("relaxed") == FaceMood::Happy, "relaxed uses the happy arcs");
    Expect(FaceMoodFromEmotion("confident") == FaceMood::Happy && FaceMoodFromEmotion("delicious") == FaceMood::Happy,
           "confident and delicious use the happy arcs");
    Expect(FaceMoodFromEmotion("kiss") == FaceMood::Kiss, "kiss keeps one happy arc and one closed eye");
    Expect(FaceMoodFromEmotion("sad") == FaceMood::Sad && FaceMoodFromEmotion("crying") == FaceMood::Sad,
           "sad and crying use the sad lids");
    Expect(FaceMoodFromEmotion("angry") == FaceMood::Angry, "angry uses the angry lids");
    Expect(FaceMoodFromEmotion("embarrassed") == FaceMood::Shy, "embarrassed uses the shy lids");
    Expect(FaceMoodFromEmotion("confused") == FaceMood::Confused, "confused keeps one eye open");
    const uint16_t gemini_sad_top = RecolorFacePixel(black, kGemiEyeLeftX, kGemiEyeY - 28, 240, gemini, PixelRect{},
                                                     PixelRect{}, FaceMood::Sad);
    const uint16_t gemini_sad_low = RecolorFacePixel(black, kGemiEyeLeftX, kGemiEyeY + 20, 240, gemini, PixelRect{},
                                                     PixelRect{}, FaceMood::Sad);
    const uint16_t gemini_shy_top = RecolorFacePixel(black, kGemiEyeLeftX, kGemiEyeY, 240, gemini, PixelRect{},
                                                     PixelRect{}, FaceMood::Shy);
    Expect(gemini_sad_top == RecolorFacePixel(black, 8, kFaceEyeY - 28, 240, gemini, PixelRect{}, PixelRect{}, FaceMood::Sad),
           "gemini sad lid covers the top of the eye");
    Expect(gemini_sad_low != gemini_sad_top, "gemini sad eye stays visible below the lid");
    Expect(gemini_shy_top == RecolorFacePixel(black, 8, kFaceEyeY, 240, gemini, PixelRect{}, PixelRect{}, FaceMood::Shy),
           "gemini embarrassed eyes stay almost closed");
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
    const uint16_t gemini_kiss_left = RecolorFacePixel(black, kGemiEyeLeftX, kGemiEyeY - 16, 240, gemini, PixelRect{},
                                                       PixelRect{}, FaceMood::Kiss);
    const uint16_t gemini_kiss_right_arc = RecolorFacePixel(black, kGemiEyeRightX, kGemiEyeY - 40, 240, gemini, PixelRect{},
                                                            PixelRect{}, FaceMood::Kiss);
    const uint16_t gemini_kiss_right_lid = RecolorFacePixel(black, kGemiEyeRightX, kGemiEyeY - 16, 240, gemini, PixelRect{},
                                                            PixelRect{}, FaceMood::Kiss);
    Expect(SameRgb(gemini_kiss_left, 0xFFFFFF), "gemini kiss keeps the left happy arc");
    Expect(gemini_kiss_right_arc == RecolorFacePixel(black, 8, kFaceEyeY - 40, 240, gemini, PixelRect{}, PixelRect{},
                                                     FaceMood::Kiss),
           "gemini kiss closes the right eye");
    Expect(SameRgb(gemini_kiss_right_lid, 0xFFFFFF), "gemini kiss draws the right closed lid");

    Expect(GrokShowsLogoEyes("neutral") && GrokShowsLogoEyes(nullptr) && GrokShowsLogoEyes(""),
           "grok logo eyes only in neutral");
    Expect(!GrokShowsLogoEyes("listen") && !GrokShowsLogoEyes("thinking") && !GrokShowsLogoEyes("happy") &&
               !GrokShowsLogoEyes("sad"),
           "grok leaves non-neutral emotions off the logo");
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
    const uint16_t grok_happy_eye =
        RecolorFacePixel(navy, left_origin_x + happy_opaque_x, glyph_origin_y + happy_opaque_y, 240, grok, PixelRect{},
                         PixelRect{}, FaceMood::Happy, true, true, false, false, true);
    const uint16_t grok_happy_right =
        RecolorFacePixel(navy, right_origin_x + happy_opaque_x, glyph_origin_y + happy_opaque_y, 240, grok, PixelRect{},
                         PixelRect{}, FaceMood::Happy, true, true, false, false, true);
    const uint16_t grok_happy_tip =
        RecolorFacePixel(navy, left_origin_x + happy_tip_x, glyph_origin_y + happy_tip_y, 240, grok, PixelRect{},
                         PixelRect{}, FaceMood::Happy, true, true, false, false, true);
    const uint16_t grok_happy_bg = RecolorFacePixel(navy, 8, 180, 240, grok, PixelRect{}, PixelRect{}, FaceMood::Happy,
                                                    true, true, false, false, true);
    Expect(SameRgb(grok_happy_eye, 0xFFFFFF) && SameRgb(grok_happy_right, 0xFFFFFF),
           "grok happy eyes are white at both centers");
    Expect(grok_happy_tip != navy && !SameRgb(grok_happy_tip, 0x000000), "grok happy tip stays on the glyph");
    Expect(SameRgb(grok_happy_bg, 0x000000), "grok happy face stays black");
    const uint16_t grok_laugh_eye = RecolorFacePixel(navy, left_origin_x + happy_opaque_x, glyph_origin_y + happy_opaque_y,
                                                     240, grok, PixelRect{}, PixelRect{}, FaceMood::Happy, true, true,
                                                     false, false, true);
    Expect(SameRgb(grok_laugh_eye, 0xFFFFFF), "grok laughing uses the happy glyph");
    const uint16_t flower = Rgb888ToPanel565(0xF2C14E);
    Expect(RecolorFacePixel(flower, 120, 190, 240, grok, PixelRect{}, PixelRect{}, FaceMood::Happy, true, true, false,
                            false, true) == flower,
           "grok happy keeps the flower");
    const uint16_t stripe = Rgb888ToPanel565(0xB6B7C0);
    Expect(PanelPixelLuma(stripe) >= 280 && PanelPixelLuma(stripe) < 700 && FacePixelEyeTone(stripe),
           "cool stripe is a mid gray");
    Expect(RecolorFacePixel(stripe, 70, 120, 240, grok, PixelRect{}, PixelRect{}, FaceMood::Open, true, true, false) ==
               stripe,
           "grok cool keeps the gray lens stripes");
    Expect(RecolorFacePixel(stripe, 70, 120, 240, nemo, PixelRect{}, PixelRect{}) == stripe,
           "nemo cool keeps the gray lens stripes");
    const uint16_t wink_logo = RecolorFacePixel(navy, left_origin_x + opaque_x, glyph_origin_y + opaque_y, 240, grok,
                                                PixelRect{}, PixelRect{}, FaceMood::Open, true, false, false, false,
                                                false, nullptr, false, true);
    const uint16_t wink_closed = RecolorFacePixel(white, 164, 120, 240, grok, PixelRect{}, PixelRect{}, FaceMood::Open,
                                                  true, false, false, false, false, nullptr, false, true);
    Expect(SameRgb(wink_logo, 0xFFFFFF), "grok wink paints the open eye with the logo");
    Expect(SameRgb(wink_closed, 0xFFFFFF), "grok wink keeps the closed eye");
    Expect(HappyArcAt(kGemiEyeLeftX, kGemiEyeY - 20, kGemiEyeLeftX, kGemiEyeY), "gemini happy arc sits higher");
    Expect(!HappyArcAt(kGemiEyeLeftX, kGemiEyeY + 40, kGemiEyeLeftX, kGemiEyeY), "gemini happy arc leaves the old low band");
    Expect(SleepyLidAt(kGemiEyeLeftX, kGemiEyeY + 9, kGemiEyeLeftX, kGemiEyeY), "gemini sleepy lid sits lower");
    Expect(!SleepyLidAt(kGemiEyeLeftX, kGemiEyeY - 20, kGemiEyeLeftX, kGemiEyeY), "gemini sleepy lid leaves the old high band");
    const uint16_t grok_sad_bg = RecolorFacePixel(navy, 8, 180, 240, grok, PixelRect{}, PixelRect{}, FaceMood::Open, true,
                                                  true, false);
    const uint16_t grok_sad_eye = RecolorFacePixel(white, 76, 120, 240, grok, PixelRect{}, PixelRect{}, FaceMood::Open,
                                                   true, true, false);
    Expect(SameRgb(grok_sad_bg, 0x000000) && SameRgb(grok_sad_eye, 0xFFFFFF),
           "grok other emotions keep puppy shapes on black");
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

    if (g_failures != 0) {
        std::printf("failures %d\n", g_failures);
        return 1;
    }
    std::printf("speaker palette host test passed\n");
    return 0;
}

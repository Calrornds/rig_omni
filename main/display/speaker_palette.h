#pragma once

#include <cstdint>
#include <cstring>

#include "grok_eye_glyph.h"
#include "grok_eye_happy_glyph.h"

enum class EyeStyle : uint8_t {
    Standard = 0,
    Anime = 1,
    Starburst = 2,
    GrokLogo = 3,
};

enum class FaceMood : uint8_t {
    Open = 0,
    Happy = 1,
    Sleepy = 2,
    Sad = 3,
    Angry = 4,
    Shy = 5,
    Confused = 6,
    Kiss = 7,
};

enum class EmotionScope : uint8_t {
    Full = 0,
    Query = 1,
    Grok = 2,
};

struct SpeakerFace {
    uint32_t background = 0;
    uint32_t foreground = 0;
    uint32_t background_to = 0;
    bool gradient = false;
    bool active = false;
    EyeStyle eyes = EyeStyle::Standard;
    EmotionScope emotions = EmotionScope::Full;
};

inline SpeakerFace FaceWhileSession(bool open, const SpeakerFace& current) {
    if (!open) {
        return SpeakerFace{};
    }
    return current;
}

inline bool ParseAccentColor(const char* accent, uint32_t* out) {
    if (accent == nullptr || std::strlen(accent) != 7 || accent[0] != '#') {
        return false;
    }
    uint32_t value = 0;
    for (int i = 1; i < 7; ++i) {
        const char c = accent[i];
        int digit = -1;
        if (c >= '0' && c <= '9') {
            digit = c - '0';
        } else if (c >= 'a' && c <= 'f') {
            digit = c - 'a' + 10;
        } else if (c >= 'A' && c <= 'F') {
            digit = c - 'A' + 10;
        }
        if (digit < 0) {
            return false;
        }
        value = (value << 4) | static_cast<uint32_t>(digit);
    }
    *out = value;
    return true;
}

inline bool ParseSpeakerMessage(const char* speaker, const char* accent, SpeakerFace* out) {
    if (speaker == nullptr || out == nullptr) {
        return false;
    }
    SpeakerFace face;
    face.active = true;
    face.foreground = 0xFFFFFF;
    face.eyes = EyeStyle::Standard;
    if (std::strcmp(speaker, "grok") == 0) {
        face.background = 0x000000;
        face.foreground = 0xFFFFFF;
        face.eyes = EyeStyle::GrokLogo;
        face.emotions = EmotionScope::Grok;
    } else if (std::strcmp(speaker, "gemini") == 0) {
        face.background = 0x3B1278;
        face.background_to = 0xD92B8A;
        face.foreground = 0xFFFFFF;
        face.gradient = true;
        face.eyes = EyeStyle::Anime;
    } else if (std::strcmp(speaker, "claude") == 0) {
        face.background = 0xD97757;
        face.eyes = EyeStyle::Starburst;
        face.emotions = EmotionScope::Query;
    } else if (std::strcmp(speaker, "nemo") == 0) {
        face.background = 0x12BFA8;
    } else if (std::strcmp(speaker, "chief") == 0) {
        face.background = 0x2B72F6;
        face.emotions = EmotionScope::Query;
    } else if (std::strcmp(speaker, "linxis-jr") == 0 || std::strcmp(speaker, "junior") == 0) {
        face.background = 0xF59B1A;
        face.emotions = EmotionScope::Query;
    } else if (std::strcmp(speaker, "bot") == 0) {
        uint32_t color = 0;
        if (!ParseAccentColor(accent, &color)) {
            return false;
        }
        face.background = color;
        face.foreground = 0xFFFFFF;
        face.emotions = EmotionScope::Query;
    } else {
        return false;
    }
    *out = face;
    return true;
}

inline bool EmotionIsQuery(const char* emotion) {
    if (emotion == nullptr || emotion[0] == '\0') {
        return true;
    }
    return std::strcmp(emotion, "neutral") == 0 || std::strcmp(emotion, "listen") == 0 ||
           std::strcmp(emotion, "thinking") == 0 || std::strcmp(emotion, "speaking") == 0;
}

inline const char* EmotionForSpeaker(const SpeakerFace& face, const char* emotion) {
    if (face.emotions == EmotionScope::Query && !EmotionIsQuery(emotion)) {
        return "neutral";
    }
    return emotion == nullptr || emotion[0] == '\0' ? "neutral" : emotion;
}

inline bool GrokShowsLogoEyes(const char* emotion) {
    if (emotion == nullptr || emotion[0] == '\0') {
        return true;
    }
    return std::strcmp(emotion, "neutral") == 0;
}

inline bool GrokShowsHappyEyes(const char* emotion) {
    if (emotion == nullptr) {
        return false;
    }
    return std::strcmp(emotion, "happy") == 0 || std::strcmp(emotion, "laughing") == 0 ||
           std::strcmp(emotion, "confident") == 0 || std::strcmp(emotion, "delicious") == 0 ||
           std::strcmp(emotion, "kiss") == 0 || std::strcmp(emotion, "relaxed") == 0;
}

inline bool GrokShowsWinkEyes(const char* emotion) {
    return emotion != nullptr && std::strcmp(emotion, "winking") == 0;
}

inline FaceMood FaceMoodFromEmotion(const char* emotion) {
    if (emotion == nullptr) {
        return FaceMood::Open;
    }
    if (std::strcmp(emotion, "happy") == 0 || std::strcmp(emotion, "laughing") == 0 ||
        std::strcmp(emotion, "relaxed") == 0 || std::strcmp(emotion, "confident") == 0 ||
        std::strcmp(emotion, "delicious") == 0) {
        return FaceMood::Happy;
    }
    if (std::strcmp(emotion, "kiss") == 0) {
        return FaceMood::Kiss;
    }
    if (std::strcmp(emotion, "sleepy") == 0) {
        return FaceMood::Sleepy;
    }
    if (std::strcmp(emotion, "sad") == 0 || std::strcmp(emotion, "crying") == 0) {
        return FaceMood::Sad;
    }
    if (std::strcmp(emotion, "angry") == 0) {
        return FaceMood::Angry;
    }
    if (std::strcmp(emotion, "embarrassed") == 0) {
        return FaceMood::Shy;
    }
    if (std::strcmp(emotion, "confused") == 0) {
        return FaceMood::Confused;
    }
    return FaceMood::Open;
}

inline bool GeminiFollowsEaf(const char* emotion) {
    (void)emotion;
    return false;
}

inline int MixChannel(int from, int to, int t, int denom) {
    return from + (to - from) * t / denom;
}

inline uint32_t MixRgb(uint32_t from, uint32_t to, int t, int denom) {
    if (denom <= 0) {
        return from;
    }
    if (t < 0) {
        t = 0;
    }
    if (t > denom) {
        t = denom;
    }
    const int r = MixChannel((from >> 16) & 0xFF, (to >> 16) & 0xFF, t, denom);
    const int g = MixChannel((from >> 8) & 0xFF, (to >> 8) & 0xFF, t, denom);
    const int b = MixChannel(from & 0xFF, to & 0xFF, t, denom);
    return (static_cast<uint32_t>(r) << 16) | (static_cast<uint32_t>(g) << 8) | static_cast<uint32_t>(b);
}

inline uint16_t Rgb888ToPanel565(uint32_t rgb) {
    const uint16_t r = static_cast<uint16_t>((rgb >> 19) & 0x1F);
    const uint16_t g = static_cast<uint16_t>((rgb >> 10) & 0x3F);
    const uint16_t b = static_cast<uint16_t>((rgb >> 3) & 0x1F);
    const uint16_t color = static_cast<uint16_t>((r << 11) | (g << 5) | b);
    return static_cast<uint16_t>((color << 8) | (color >> 8));
}

inline int PanelPixelLuma(uint16_t panel) {
    const uint16_t color = static_cast<uint16_t>((panel << 8) | (panel >> 8));
    const int r = (color >> 11) & 0x1F;
    const int g = (color >> 5) & 0x3F;
    const int b = color & 0x1F;
    return r * 8 + g * 4 + b * 8;
}

struct PixelRect {
    int x = 0;
    int y = 0;
    int w = 0;
    int h = 0;
};

inline bool RectContains(const PixelRect& rect, int x, int y) {
    if (rect.w <= 0 || rect.h <= 0) {
        return false;
    }
    return x >= rect.x && y >= rect.y && x < rect.x + rect.w && y < rect.y + rect.h;
}

inline PixelRect CenteredImageRect(int panel_width, int panel_height, int image_width, int image_height) {
    PixelRect rect;
    rect.w = image_width;
    rect.h = image_height;
    rect.x = (panel_width - image_width) / 2;
    rect.y = (panel_height - image_height) / 2;
    return rect;
}

inline PixelRect CameraBadgeRect(int panel_width) {
    PixelRect rect;
    rect.w = 80;
    rect.h = 32;
    rect.y = 4;
    rect.x = panel_width > rect.w ? (panel_width - rect.w) / 2 : 0;
    return rect;
}

inline uint32_t FaceBackgroundRgb(int y, int height, const SpeakerFace& face) {
    if (!face.gradient) {
        return face.background;
    }
    const int denom = height > 1 ? height - 1 : 1;
    const uint32_t to = face.background_to != 0 ? face.background_to : face.foreground;
    return MixRgb(face.background, to, y, denom);
}

inline uint16_t RecolorPixel(uint16_t src, int y, int height, const SpeakerFace& face) {
    if (!face.active) {
        return src;
    }
    const uint32_t ground = FaceBackgroundRgb(y, height, face);
    if (face.eyes == EyeStyle::GrokLogo) {
        return src;
    }
    if (face.eyes != EyeStyle::Standard) {
        return Rgb888ToPanel565(ground);
    }
    const bool bright = PanelPixelLuma(src) >= 280;
    return Rgb888ToPanel565(bright ? face.foreground : ground);
}

constexpr int kFaceEyeLeftX = 76;
constexpr int kFaceEyeRightX = 164;
constexpr int kFaceEyeY = 120;
constexpr int kGemiEyeLeftX = 71;
constexpr int kGemiEyeRightX = 168;
constexpr int kGemiEyeY = 120;
constexpr int kAnimeEyeRx = 43;
constexpr int kAnimeEyeRy = 58;
constexpr int kGemiHoldY0 = 28;
constexpr int kGemiHoldY1 = 190;
constexpr int kGemiGlassX0 = 28;
constexpr int kGemiGlassY0 = 82;
constexpr int kGemiGlassX1 = 215;
constexpr int kGemiGlassY1 = 157;
constexpr int kStarburstRadius = 34;
constexpr int kEyeSampleLeftX0 = 28;
constexpr int kEyeSampleLeftX1 = 112;
constexpr int kEyeSampleRightX0 = 128;
constexpr int kEyeSampleRightX1 = 212;
constexpr int kEyeSampleY0 = 58;
constexpr int kEyeSampleY1 = 168;
constexpr int kEyeOpenBrightMin = 200;
constexpr int kPuppyEyeLeftX0 = 30;
constexpr int kPuppyEyeLeftX1 = 112;
constexpr int kPuppyEyeRightX0 = 128;
constexpr int kPuppyEyeRightX1 = 210;
constexpr int kPuppyEyeY0 = 50;
constexpr int kPuppyEyeY1 = 166;
constexpr int kFaceDrawnLumaMin = 120;
constexpr int kFaceEyeToneSpanMax = 40;

inline bool EyeSampleContains(int x, int y, bool left) {
    if (y < kEyeSampleY0 || y > kEyeSampleY1) {
        return false;
    }
    if (left) {
        return x >= kEyeSampleLeftX0 && x <= kEyeSampleLeftX1;
    }
    return x >= kEyeSampleRightX0 && x <= kEyeSampleRightX1;
}

inline bool EyeOpenFromBrightCount(int bright_count) {
    return bright_count >= kEyeOpenBrightMin;
}

inline void PanelPixelRgb(uint16_t panel, int* r, int* g, int* b) {
    const uint16_t color = static_cast<uint16_t>((panel << 8) | (panel >> 8));
    *r = ((color >> 11) & 0x1F) * 8;
    *g = ((color >> 5) & 0x3F) * 4;
    *b = (color & 0x1F) * 8;
}

inline bool FacePixelDrawn(uint16_t src) {
    return PanelPixelLuma(src) >= kFaceDrawnLumaMin;
}

inline bool FacePixelEyeTone(uint16_t src) {
    int r = 0;
    int g = 0;
    int b = 0;
    PanelPixelRgb(src, &r, &g, &b);
    int hi = r;
    if (g > hi) {
        hi = g;
    }
    if (b > hi) {
        hi = b;
    }
    int lo = r;
    if (g < lo) {
        lo = g;
    }
    if (b < lo) {
        lo = b;
    }
    return hi - lo <= kFaceEyeToneSpanMax;
}

inline bool PuppyEyeRegionContains(int x, int y) {
    if (y < kPuppyEyeY0 || y > kPuppyEyeY1) {
        return false;
    }
    return (x >= kPuppyEyeLeftX0 && x <= kPuppyEyeLeftX1) || (x >= kPuppyEyeRightX0 && x <= kPuppyEyeRightX1);
}

inline bool FaceAccessoryPixel(uint16_t src, int x, int y) {
    if (!FacePixelDrawn(src)) {
        return false;
    }
    if (!FacePixelEyeTone(src)) {
        return true;
    }
    return !PuppyEyeRegionContains(x, y);
}

inline bool FaceColorOrWhiteAccessory(uint16_t src, int x, int y) {
    if (!FaceAccessoryPixel(src, x, y)) {
        return false;
    }
    return !FacePixelEyeTone(src) || PanelPixelLuma(src) >= 280;
}

inline uint16_t RecolorAccessoryPixel(uint16_t src, const SpeakerFace& face) {
    if (FacePixelEyeTone(src)) {
        return Rgb888ToPanel565(face.foreground);
    }
    return src;
}

inline bool GemiGlassPixel(uint16_t src) {
    int r = 0;
    int g = 0;
    int b = 0;
    PanelPixelRgb(src, &r, &g, &b);
    return b > 150 && g > 140 && r < 140 && g > r + 30;
}

inline bool GemiGrayPixel(uint16_t src) {
    return FacePixelDrawn(src) && FacePixelEyeTone(src);
}

inline void MarkGemiWhiteAccessories(const uint16_t* frame, int width, int height, uint8_t* keep, int* stack,
                                    int stack_cap) {
    if (frame == nullptr || keep == nullptr || stack == nullptr || width <= 0 || height <= 0 || stack_cap <= 0) {
        return;
    }
    const int count = width * height;
    for (int i = 0; i < count; ++i) {
        keep[i] = 0;
    }
    for (int y = 0; y < height; ++y) {
        for (int x = 0; x < width; ++x) {
            const int start = y * width + x;
            if (keep[start] != 0 || !GemiGrayPixel(frame[start])) {
                continue;
            }
            int stack_n = 0;
            int pixels = 0;
            int bright = 0;
            int outside = 0;
            int min_x = x;
            int max_x = x;
            int min_y = y;
            int max_y = y;
            bool overflow = false;
            stack[stack_n++] = start;
            keep[start] = 2;
            while (stack_n > 0) {
                const int at = stack[--stack_n];
                const int cx = at % width;
                const int cy = at / width;
                pixels += 1;
                if (PanelPixelLuma(frame[at]) >= 650) {
                    bright += 1;
                }
                if (!PuppyEyeRegionContains(cx, cy)) {
                    outside += 1;
                }
                if (cx < min_x) {
                    min_x = cx;
                }
                if (cx > max_x) {
                    max_x = cx;
                }
                if (cy < min_y) {
                    min_y = cy;
                }
                if (cy > max_y) {
                    max_y = cy;
                }
                const int next[4] = {at - 1, at + 1, at - width, at + width};
                const bool ok[4] = {cx > 0, cx + 1 < width, cy > 0, cy + 1 < height};
                for (int n = 0; n < 4; ++n) {
                    if (!ok[n] || keep[next[n]] != 0 || !GemiGrayPixel(frame[next[n]])) {
                        continue;
                    }
                    if (stack_n >= stack_cap) {
                        overflow = true;
                        continue;
                    }
                    keep[next[n]] = 2;
                    stack[stack_n++] = next[n];
                }
            }
            const int box_w = max_x - min_x + 1;
            const int box_h = max_y - min_y + 1;
            const bool small_mark = pixels <= 400 && box_w <= 40 && box_h <= 42 && min_y < 72;
            const bool eye_body = box_w >= 50 && box_h >= 50;
            const bool mouth = max_y > kPuppyEyeY1 && pixels >= 24 && !eye_body;
            const bool tiny = pixels < 8;
            const bool faint = bright == 0;
            const bool pupil = outside == 0 && !mouth;
            const bool accessory = !overflow && !eye_body && !tiny && !faint && (small_mark || mouth || !pupil);
            for (int i = 0; i < count; ++i) {
                if (keep[i] == 2) {
                    keep[i] = accessory ? 1 : 3;
                }
            }
        }
    }
    for (int i = 0; i < count; ++i) {
        if (keep[i] != 1) {
            keep[i] = 0;
        }
    }
}

inline bool FrameHasGemiGlasses(const uint16_t* frame, int width, int height) {
    if (frame == nullptr || width <= 0 || height <= 0) {
        return false;
    }
    int found = 0;
    int min_x = width;
    int min_y = height;
    int max_x = 0;
    int max_y = 0;
    for (int y = 0; y < height; ++y) {
        for (int x = 0; x < width; ++x) {
            if (!GemiGlassPixel(frame[y * width + x])) {
                continue;
            }
            found += 1;
            if (x < min_x) {
                min_x = x;
            }
            if (x > max_x) {
                max_x = x;
            }
            if (y < min_y) {
                min_y = y;
            }
            if (y > max_y) {
                max_y = y;
            }
        }
    }
    return found >= 400 && (max_x - min_x) >= 150 && (max_y - min_y) >= 70 && min_y <= 90;
}

inline bool CustomEyeRgb(int x, int y, const SpeakerFace& face, FaceMood mood, bool left_open, bool right_open,
                         uint32_t* rgb);

inline bool InOval(int x, int y, int cx, int cy, int rx, int ry);

inline bool InRoundRect(int x, int y, int x0, int y0, int x1, int y1, int radius) {
    if (x < x0 || x > x1 || y < y0 || y > y1) {
        return false;
    }
    int cx = x;
    int cy = y;
    if (x < x0 + radius) {
        cx = x0 + radius;
    } else if (x > x1 - radius) {
        cx = x1 - radius;
    }
    if (y < y0 + radius) {
        cy = y0 + radius;
    } else if (y > y1 - radius) {
        cy = y1 - radius;
    }
    const int dx = x - cx;
    const int dy = y - cy;
    return dx * dx + dy * dy <= radius * radius;
}

inline bool GemiLensContains(int x, int y) {
    return InRoundRect(x, y, 36, 90, 103, 149, 10) || InRoundRect(x, y, 140, 90, 207, 149, 10);
}

inline bool GemiGlassFrameAt(int x, int y) {
    const bool left = InRoundRect(x, y, 28, 82, 111, 157, 16) && !InRoundRect(x, y, 36, 90, 103, 149, 10);
    const bool right = InRoundRect(x, y, 132, 82, 215, 157, 16) && !InRoundRect(x, y, 140, 90, 207, 149, 10);
    const bool bridge = x >= 104 && x <= 139 && y >= 102 && y <= 112;
    return left || right || bridge;
}

inline bool GemiTempleAt(int x, int y) {
    const bool left = x >= 4 && x <= 27 && y >= 105 && y <= 111;
    const bool right = x >= 216 && x <= 236 && y >= 105 && y <= 111;
    return left || right;
}

inline uint16_t DarkenGemiLens(uint16_t src) {
    int r = 0;
    int g = 0;
    int b = 0;
    PanelPixelRgb(src, &r, &g, &b);
    r = r * 3 / 5;
    g = g * 3 / 5;
    b = b * 3 / 5 + 16;
    if (b > 255) {
        b = 255;
    }
    return Rgb888ToPanel565((static_cast<uint32_t>(r) << 16) | (static_cast<uint32_t>(g) << 8) | static_cast<uint32_t>(b));
}

inline void ScaleGemiGlasses(const uint16_t* src, uint16_t* dst, int width, int height, const SpeakerFace& face,
                            uint8_t* scratch) {
    (void)scratch;
    if (src == nullptr || dst == nullptr || !FrameHasGemiGlasses(src, width, height)) {
        return;
    }
    uint16_t glass = 0;
    bool have_glass = false;
    for (int i = 0; i < width * height; ++i) {
        if (GemiGlassPixel(src[i])) {
            glass = src[i];
            have_glass = true;
            break;
        }
    }
    if (!have_glass) {
        return;
    }
    const uint16_t temple = Rgb888ToPanel565(face.foreground);
    for (int y = 0; y < height; ++y) {
        for (int x = 0; x < width; ++x) {
            const int i = y * width + x;
            const uint16_t ground = Rgb888ToPanel565(FaceBackgroundRgb(y, height, face));
            const bool eye = InOval(x, y, kGemiEyeLeftX, kGemiEyeY, kAnimeEyeRx, kAnimeEyeRy) ||
                             InOval(x, y, kGemiEyeRightX, kGemiEyeY, kAnimeEyeRx, kAnimeEyeRy);
            if (eye && !GemiLensContains(x, y)) {
                dst[i] = ground;
            } else if (GemiLensContains(x, y)) {
                dst[i] = dst[i] == ground ? Rgb888ToPanel565(0x2A114F) : DarkenGemiLens(dst[i]);
            }
            if (GemiGlassFrameAt(x, y)) {
                dst[i] = glass;
            } else if (GemiTempleAt(x, y)) {
                dst[i] = temple;
            }
        }
    }
}

inline int Dist2(int x0, int y0, int x1, int y1) {
    const int dx = x0 - x1;
    const int dy = y0 - y1;
    return dx * dx + dy * dy;
}

inline bool InCircle(int x, int y, int cx, int cy, int radius) {
    return Dist2(x, y, cx, cy) <= radius * radius;
}

inline bool InOval(int x, int y, int cx, int cy, int rx, int ry) {
    if (rx <= 0 || ry <= 0) {
        return false;
    }
    const int dx = x - cx;
    const int dy = y - cy;
    return dx * dx * ry * ry + dy * dy * rx * rx <= rx * rx * ry * ry;
}

inline int AbsInt(int value) {
    return value < 0 ? -value : value;
}

inline bool NearSegment(int px, int py, int x0, int y0, int x1, int y1, int radius) {
    const int vx = x1 - x0;
    const int vy = y1 - y0;
    const int wx = px - x0;
    const int wy = py - y0;
    const int len2 = vx * vx + vy * vy;
    int t_num = wx * vx + wy * vy;
    int t_den = len2 > 0 ? len2 : 1;
    if (t_num < 0) {
        t_num = 0;
    }
    if (t_num > t_den) {
        t_num = t_den;
    }
    const int qx = x0 + vx * t_num / t_den;
    const int qy = y0 + vy * t_num / t_den;
    return Dist2(px, py, qx, qy) <= radius * radius;
}

inline bool SparkleAt(int x, int y, int cx, int cy) {
    const int dx = AbsInt(x - cx);
    const int dy = AbsInt(y - cy);
    if (dx <= 1 && dy <= 5) {
        return true;
    }
    if (dy <= 1 && dx <= 5) {
        return true;
    }
    return dx <= 2 && dy <= 2;
}

inline bool HappyArcAt(int x, int y, int cx, int cy) {
    const int dx = x - cx;
    const int dy = y - (cy + 17);
    const int outer = dx * dx * 46 * 46 + dy * dy * 52 * 52;
    const int inner = dx * dx * 26 * 26 + dy * dy * 32 * 32;
    if (outer > 52 * 52 * 46 * 46 || inner < 32 * 32 * 26 * 26) {
        return false;
    }
    return dy <= 18;
}

inline bool ClosedLidAt(int x, int y, int cx, int cy) {
    return NearSegment(x, y, cx - 40, cy - 16, cx + 40, cy - 16, 6);
}

inline bool SleepyLidAt(int x, int y, int cx, int cy) {
    const int dx = x - cx;
    const int dy = y - (cy - 26);
    const int r2 = dx * dx + dy * dy;
    if (r2 < 28 * 28 || r2 > 42 * 42) {
        return false;
    }
    return dy >= -2;
}

inline int SadLidY(int x, int cx, bool left) {
    const int outward = left ? (cx - x) : (x - cx);
    return kGemiEyeY + 4 + outward / 2;
}

inline int AngryLidY(int x, int cx, bool left) {
    const int inward = left ? (x - cx) : (cx - x);
    return kGemiEyeY - 10 + inward / 2;
}

inline bool AnimeOpenEyeRgb(int x, int y, int cx, int cy, bool sleepy, uint32_t* rgb) {
    const int rx = kAnimeEyeRx;
    const int ry = sleepy ? 38 : kAnimeEyeRy;
    const int eye_cy = sleepy ? cy + 8 : cy;
    if (!InOval(x, y, cx, eye_cy, rx, ry)) {
        return false;
    }
    *rgb = 0xFFFFFF;
    const int iris_rx = sleepy ? 24 : 30;
    const int iris_ry = sleepy ? 25 : 38;
    const int iris_cy = eye_cy + 2;
    if (!InOval(x, y, cx, iris_cy, iris_rx, iris_ry)) {
        return true;
    }
    const int iris_top = iris_cy - iris_ry;
    const int iris_span = iris_ry * 2 > 0 ? iris_ry * 2 : 1;
    *rgb = MixRgb(0x1E0B4B, 0xC084FC, y - iris_top, iris_span);
    if (y >= iris_cy + iris_ry / 4) {
        *rgb = 0xF472B6;
    }
    if (InOval(x, y, cx, iris_cy + 3, sleepy ? 11 : 15, sleepy ? 13 : 20)) {
        *rgb = 0x12062E;
    }
    if (InCircle(x, y, cx - 13, iris_cy - 15, 9) || InCircle(x, y, cx + 12, iris_cy - 8, 5) ||
        InCircle(x, y, cx - 5, iris_cy + 13, 4) || InCircle(x, y, cx + 8, iris_cy + 10, 3) ||
        InCircle(x, y, cx - 16, iris_cy + 3, 3)) {
        *rgb = 0xFFFFFF;
    }
    return true;
}

inline bool AnimeLidEyeRgb(int x, int y, int cx, int cy, int lid_y, uint32_t* rgb) {
    if (y < lid_y - 3) {
        return false;
    }
    if (y <= lid_y + 3 && InOval(x, y, cx, cy, kAnimeEyeRx, kAnimeEyeRy)) {
        *rgb = 0x12081F;
        return true;
    }
    return AnimeOpenEyeRgb(x, y, cx, cy, false, rgb);
}

inline bool StarburstOpenEyeRgb(int x, int y, int cx, int cy, bool sleepy, uint32_t* rgb) {
    static constexpr int kCos[11] = {256, 215, 105, -39, -170, -247, -247, -170, -39, 105, 215};
    static constexpr int kSin[11] = {0, 139, 233, 253, 191, 68, -68, -191, -253, -233, -139};
    const int reach = sleepy ? 18 : kStarburstRadius;
    if (InCircle(x, y, cx, cy, sleepy ? 7 : 10)) {
        *rgb = 0xFFFFFF;
        return true;
    }
    for (int i = 0; i < 11; ++i) {
        const int x1 = cx + kCos[i] * reach / 256;
        const int y1 = cy + kSin[i] * reach / 256;
        if (NearSegment(x, y, cx, cy, x1, y1, sleepy ? 3 : 4)) {
            *rgb = 0xFFFFFF;
            return true;
        }
        if (InCircle(x, y, x1, y1, sleepy ? 3 : 4)) {
            *rgb = 0xFFFFFF;
            return true;
        }
    }
    return false;
}

inline bool CustomEyeRgb(int x, int y, const SpeakerFace& face, FaceMood mood, bool left_open,
                         bool right_open, uint32_t* rgb) {
    const bool anime = face.eyes == EyeStyle::Anime;
    const int centers[2] = {anime ? kGemiEyeLeftX : kFaceEyeLeftX, anime ? kGemiEyeRightX : kFaceEyeRightX};
    const bool open[2] = {left_open, right_open};
    for (int i = 0; i < 2; ++i) {
        const int cx = centers[i];
        const int cy = anime ? kGemiEyeY : kFaceEyeY;
        if (mood == FaceMood::Happy && face.eyes != EyeStyle::Starburst) {
            if (HappyArcAt(x, y, cx, cy)) {
                *rgb = 0xFFFFFF;
                return true;
            }
            continue;
        }
        if (mood == FaceMood::Kiss && face.eyes == EyeStyle::Anime) {
            if (i == 0) {
                if (HappyArcAt(x, y, cx, cy)) {
                    *rgb = 0xFFFFFF;
                    return true;
                }
            } else if (ClosedLidAt(x, y, cx, cy)) {
                *rgb = 0xFFFFFF;
                return true;
            }
            continue;
        }
        if (!open[i]) {
            if (ClosedLidAt(x, y, cx, cy)) {
                *rgb = 0xFFFFFF;
                return true;
            }
            continue;
        }
        if (face.eyes == EyeStyle::Anime) {
            if (mood == FaceMood::Sleepy) {
                if (SleepyLidAt(x, y, cx, cy)) {
                    *rgb = 0xFFFFFF;
                    return true;
                }
                continue;
            }
            if (mood == FaceMood::Sad) {
                if (AnimeLidEyeRgb(x, y, cx, cy, SadLidY(x, cx, i == 0), rgb)) {
                    return true;
                }
                continue;
            }
            if (mood == FaceMood::Angry) {
                if (AnimeLidEyeRgb(x, y, cx, cy, AngryLidY(x, cx, i == 0), rgb)) {
                    return true;
                }
                continue;
            }
            if (mood == FaceMood::Shy) {
                if (AnimeLidEyeRgb(x, y, cx, cy, cy + 24, rgb)) {
                    return true;
                }
                continue;
            }
            if (mood == FaceMood::Confused && i == 1) {
                if (AnimeLidEyeRgb(x, y, cx, cy, cy + 12, rgb)) {
                    return true;
                }
                continue;
            }
            if (AnimeOpenEyeRgb(x, y, cx, cy, false, rgb)) {
                return true;
            }
        } else if (face.eyes == EyeStyle::Starburst) {
            if (StarburstOpenEyeRgb(x, y, cx, cy, false, rgb)) {
                return true;
            }
        }
    }
    if (mood == FaceMood::Happy) {
        if (face.eyes == EyeStyle::Anime) {
            if (SparkleAt(x, y, 24, 52) || SparkleAt(x, y, 216, 52) || SparkleAt(x, y, 120, 48) ||
                SparkleAt(x, y, 22, 168) || SparkleAt(x, y, 218, 168)) {
                *rgb = 0xFFFFFF;
                return true;
            }
        } else if (face.eyes == EyeStyle::Starburst) {
            if (SparkleAt(x, y, 38, 80) || SparkleAt(x, y, 202, 80)) {
                *rgb = 0xFFFFFF;
                return true;
            }
        }
    } else if (face.eyes == EyeStyle::Anime && mood != FaceMood::Sleepy && mood != FaceMood::Kiss && left_open &&
               right_open) {
        if (SparkleAt(x, y, 22, 50) || SparkleAt(x, y, 218, 50)) {
            *rgb = 0xFFFFFF;
            return true;
        }
    }
    return false;
}

inline uint8_t GrokGlyphAlphaAt(int x, int y, int cx, int cy, const uint8_t* alpha) {
    const int gx = x - (cx - kGrokEyeGlyphSize / 2);
    const int gy = y - (cy - kGrokEyeGlyphSize / 2);
    if (gx < 0 || gy < 0 || gx >= kGrokEyeGlyphSize || gy >= kGrokEyeGlyphSize) {
        return 0;
    }
    return alpha[gy * kGrokEyeGlyphSize + gx];
}

inline uint16_t PaintGrokGlyphPixel(int x, int y, const uint8_t* alpha) {
    uint8_t level = GrokGlyphAlphaAt(x, y, kGrokEyeGlyphLeftX, kGrokEyeGlyphY, alpha);
    const uint8_t right = GrokGlyphAlphaAt(x, y, kGrokEyeGlyphRightX, kGrokEyeGlyphY, alpha);
    if (right > level) {
        level = right;
    }
    if (level == 0) {
        return Rgb888ToPanel565(0x000000);
    }
    const uint32_t gray = level;
    return Rgb888ToPanel565((gray << 16) | (gray << 8) | gray);
}

inline uint16_t PaintGrokLogoPixel(int x, int y) {
    return PaintGrokGlyphPixel(x, y, kGrokEyeGlyphAlpha);
}

inline uint8_t GrokGlyphAlphaSide(int x, int y, bool left, const uint8_t* alpha) {
    const int cx = left ? kGrokEyeGlyphLeftX : kGrokEyeGlyphRightX;
    return GrokGlyphAlphaAt(x, y, cx, kGrokEyeGlyphY, alpha);
}

inline uint16_t PaintGrokGlyphSide(int x, int y, bool left, const uint8_t* alpha) {
    const uint8_t level = GrokGlyphAlphaSide(x, y, left, alpha);
    if (level == 0) {
        return Rgb888ToPanel565(0x000000);
    }
    const uint32_t gray = level;
    return Rgb888ToPanel565((gray << 16) | (gray << 8) | gray);
}

inline bool GrokHappyGlyphCovers(int x, int y) {
    return GrokGlyphAlphaAt(x, y, kGrokEyeGlyphLeftX, kGrokEyeGlyphY, kGrokEyeHappyGlyphAlpha) != 0 ||
           GrokGlyphAlphaAt(x, y, kGrokEyeGlyphRightX, kGrokEyeGlyphY, kGrokEyeHappyGlyphAlpha) != 0;
}

inline bool CoolLensStripe(uint16_t src) {
    return FacePixelEyeTone(src) && PanelPixelLuma(src) >= 280 && PanelPixelLuma(src) < 700;
}

inline uint16_t GrokPuppyPixel(uint16_t src, int x, int y, const SpeakerFace& face) {
    if (FaceColorOrWhiteAccessory(src, x, y)) {
        return RecolorAccessoryPixel(src, face);
    }
    if (CoolLensStripe(src)) {
        return src;
    }
    const bool bright = PanelPixelLuma(src) >= 280;
    return Rgb888ToPanel565(bright ? 0xFFFFFF : 0x000000);
}

inline uint16_t PaintGrokHappyPixel(int x, int y) {
    return PaintGrokGlyphPixel(x, y, kGrokEyeHappyGlyphAlpha);
}

inline uint16_t RecolorFacePixel(uint16_t src, int x, int y, int height, const SpeakerFace& face,
                                 const PixelRect& preview, const PixelRect& camera,
                                 FaceMood mood = FaceMood::Open, bool left_open = true,
                                 bool right_open = true, bool grok_logo = true, bool follow_eaf = false,
                                 bool grok_happy = false, const uint8_t* gemi_keep = nullptr,
                                 bool hide_gemi_glass = false, bool grok_wink = false) {
    if (RectContains(preview, x, y) || RectContains(camera, x, y)) {
        return src;
    }
    if (!face.active) {
        return src;
    }
    if (face.eyes == EyeStyle::GrokLogo) {
        if (grok_logo) {
            return PaintGrokLogoPixel(x, y);
        }
        if (grok_happy) {
            if (GrokHappyGlyphCovers(x, y)) {
                return PaintGrokHappyPixel(x, y);
            }
            return GrokPuppyPixel(src, x, y, face);
        }
        if (grok_wink) {
            if (left_open && GrokGlyphAlphaSide(x, y, true, kGrokEyeGlyphAlpha) != 0) {
                return PaintGrokGlyphSide(x, y, true, kGrokEyeGlyphAlpha);
            }
            if (right_open && GrokGlyphAlphaSide(x, y, false, kGrokEyeGlyphAlpha) != 0) {
                return PaintGrokGlyphSide(x, y, false, kGrokEyeGlyphAlpha);
            }
            if (left_open && x < 120) {
                return Rgb888ToPanel565(0x000000);
            }
            if (right_open && x >= 120) {
                return Rgb888ToPanel565(0x000000);
            }
            return GrokPuppyPixel(src, x, y, face);
        }
        return GrokPuppyPixel(src, x, y, face);
    }
    if (face.eyes == EyeStyle::Standard || follow_eaf) {
        if (FaceColorOrWhiteAccessory(src, x, y)) {
            return RecolorAccessoryPixel(src, face);
        }
        if (CoolLensStripe(src)) {
            return src;
        }
        SpeakerFace shaped = face;
        shaped.eyes = EyeStyle::Standard;
        return RecolorPixel(src, y, height, shaped);
    }
    if (gemi_keep != nullptr && (face.eyes == EyeStyle::Anime || face.eyes == EyeStyle::Starburst) &&
        gemi_keep[y * 240 + x] != 0) {
        return RecolorAccessoryPixel(src, face);
    }
    if (FaceAccessoryPixel(src, x, y)) {
        if (hide_gemi_glass && face.eyes == EyeStyle::Anime && GemiGlassPixel(src)) {
            return Rgb888ToPanel565(FaceBackgroundRgb(y, height, face));
        }
        if (FacePixelEyeTone(src) && gemi_keep != nullptr) {
            return Rgb888ToPanel565(FaceBackgroundRgb(y, height, face));
        }
        if (FacePixelEyeTone(src) && PanelPixelLuma(src) < 280) {
            return Rgb888ToPanel565(FaceBackgroundRgb(y, height, face));
        }
        return RecolorAccessoryPixel(src, face);
    }
    uint32_t eye = 0;
    if (CustomEyeRgb(x, y, face, mood, left_open, right_open, &eye)) {
        return Rgb888ToPanel565(eye);
    }
    return Rgb888ToPanel565(FaceBackgroundRgb(y, height, face));
}

inline void RecolorGemiFrame(const uint16_t* src, uint16_t* dst, int width, int height, const SpeakerFace& face,
                            FaceMood mood, bool left_open, bool right_open, uint8_t* keep, int* stack, int stack_cap) {
    if (src == nullptr || dst == nullptr || width <= 0 || height <= 0) {
        return;
    }
    MarkGemiWhiteAccessories(src, width, height, keep, stack, stack_cap);
    const bool hide_glass = face.eyes == EyeStyle::Anime && FrameHasGemiGlasses(src, width, height);
    for (int y = 0; y < height; ++y) {
        for (int x = 0; x < width; ++x) {
            const int i = y * width + x;
            dst[i] = RecolorFacePixel(src[i], x, y, height, face, PixelRect{}, PixelRect{}, mood, left_open, right_open,
                                      true, false, false, keep, hide_glass);
        }
    }
    ScaleGemiGlasses(src, dst, width, height, face, keep);
}

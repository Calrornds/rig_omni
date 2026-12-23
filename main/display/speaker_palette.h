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
    return emotion != nullptr && std::strcmp(emotion, "happy") == 0;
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
constexpr int kAnimeEyeRx = 32;
constexpr int kAnimeEyeRy = 46;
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

inline uint16_t RecolorAccessoryPixel(uint16_t src, const SpeakerFace& face) {
    if (FacePixelEyeTone(src)) {
        return Rgb888ToPanel565(face.foreground);
    }
    return src;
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
    const int dy = y - (cy - 6);
    const int r2 = dx * dx + dy * dy;
    if (r2 < 18 * 18 || r2 > 28 * 28) {
        return false;
    }
    return dy <= 4;
}

inline bool ClosedLidAt(int x, int y, int cx, int cy) {
    return NearSegment(x, y, cx - 26, cy + 2, cx + 26, cy + 2, 4);
}

inline bool SleepyLidAt(int x, int y, int cx, int cy) {
    const int dx = x - cx;
    const int dy = y - (cy + 2);
    const int r2 = dx * dx + dy * dy;
    if (r2 < 16 * 16 || r2 > 28 * 28) {
        return false;
    }
    return dy >= -2;
}

inline int SadLidY(int x, int cx, bool left) {
    const int outward = left ? (cx - x) : (x - cx);
    return kFaceEyeY + 2 + outward / 2;
}

inline int AngryLidY(int x, int cx, bool left) {
    const int inward = left ? (x - cx) : (cx - x);
    return kFaceEyeY - 8 + inward / 2;
}

inline bool AnimeOpenEyeRgb(int x, int y, int cx, int cy, bool sleepy, uint32_t* rgb) {
    const int rx = kAnimeEyeRx;
    const int ry = sleepy ? 30 : kAnimeEyeRy;
    const int eye_cy = sleepy ? cy + 8 : cy;
    if (!InOval(x, y, cx, eye_cy, rx, ry)) {
        return false;
    }
    *rgb = 0xFFFFFF;
    const int iris_rx = sleepy ? 18 : 22;
    const int iris_ry = sleepy ? 20 : 30;
    const int iris_cy = eye_cy + (sleepy ? 2 : 2);
    if (!InOval(x, y, cx, iris_cy, iris_rx, iris_ry)) {
        return true;
    }
    const int iris_top = iris_cy - iris_ry;
    const int iris_span = iris_ry * 2 > 0 ? iris_ry * 2 : 1;
    *rgb = MixRgb(0x1E0B4B, 0xC084FC, y - iris_top, iris_span);
    if (y >= iris_cy + iris_ry / 4) {
        *rgb = 0xF472B6;
    }
    if (InOval(x, y, cx, iris_cy + 2, sleepy ? 8 : 11, sleepy ? 10 : 16)) {
        *rgb = 0x12062E;
    }
    if (InCircle(x, y, cx - 10, iris_cy - 12, 7) || InCircle(x, y, cx + 9, iris_cy - 6, 4) ||
        InCircle(x, y, cx - 4, iris_cy + 10, 3) || InCircle(x, y, cx + 6, iris_cy + 8, 2) ||
        InCircle(x, y, cx - 12, iris_cy + 2, 2)) {
        *rgb = 0xFFFFFF;
    }
    return true;
}

inline bool AnimeLidEyeRgb(int x, int y, int cx, int cy, int lid_y, uint32_t* rgb) {
    if (y < lid_y - 3) {
        return false;
    }
    if (y <= lid_y + 3 && InOval(x, y, cx, cy, kAnimeEyeRx + 3, kAnimeEyeRy + 2)) {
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
    const int centers[2] = {kFaceEyeLeftX, kFaceEyeRightX};
    const bool open[2] = {left_open, right_open};
    for (int i = 0; i < 2; ++i) {
        const int cx = centers[i];
        const int cy = kFaceEyeY;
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
                if (AnimeLidEyeRgb(x, y, cx, cy, cy + 16, rgb)) {
                    return true;
                }
                continue;
            }
            if (mood == FaceMood::Confused && i == 1) {
                if (AnimeLidEyeRgb(x, y, cx, cy, cy + 8, rgb)) {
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
            if (SparkleAt(x, y, 36, 78) || SparkleAt(x, y, 204, 78) || SparkleAt(x, y, 120, 64) ||
                SparkleAt(x, y, 48, 148) || SparkleAt(x, y, 192, 148)) {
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
        if (SparkleAt(x, y, 34, 76) || SparkleAt(x, y, 206, 76)) {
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

inline uint16_t PaintGrokHappyPixel(int x, int y) {
    return PaintGrokGlyphPixel(x, y, kGrokEyeHappyGlyphAlpha);
}

inline uint16_t RecolorFacePixel(uint16_t src, int x, int y, int height, const SpeakerFace& face,
                                 const PixelRect& preview, const PixelRect& camera,
                                 FaceMood mood = FaceMood::Open, bool left_open = true,
                                 bool right_open = true, bool grok_logo = true, bool follow_eaf = false,
                                 bool grok_happy = false) {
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
            return PaintGrokHappyPixel(x, y);
        }
        const bool bright = PanelPixelLuma(src) >= 280;
        return Rgb888ToPanel565(bright ? 0xFFFFFF : 0x000000);
    }
    if (face.eyes == EyeStyle::Standard || follow_eaf) {
        SpeakerFace shaped = face;
        shaped.eyes = EyeStyle::Standard;
        return RecolorPixel(src, y, height, shaped);
    }
    if (FaceAccessoryPixel(src, x, y)) {
        return RecolorAccessoryPixel(src, face);
    }
    uint32_t eye = 0;
    if (CustomEyeRgb(x, y, face, mood, left_open, right_open, &eye)) {
        return Rgb888ToPanel565(eye);
    }
    return Rgb888ToPanel565(FaceBackgroundRgb(y, height, face));
}

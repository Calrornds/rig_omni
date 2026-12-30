#pragma once

#include <cstdint>
#include <cstring>

#if defined(__has_include)
#if __has_include("sdkconfig.h")
#include "sdkconfig.h"
#endif
#endif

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
    } else if (std::strcmp(speaker, "nemo") == 0) {
        face.background = 0x12BFA8;
    } else if (std::strcmp(speaker, "chief") == 0) {
        face.background = 0x2B72F6;
#if !defined(CONFIG_BOARD_TYPE_PUPPY)
        face.emotions = EmotionScope::Query;
#endif
    } else if (std::strcmp(speaker, "linxis-jr") == 0 || std::strcmp(speaker, "junior") == 0) {
        face.background = 0xF59B1A;
#if !defined(CONFIG_BOARD_TYPE_PUPPY)
        face.emotions = EmotionScope::Query;
#endif
    } else if (std::strcmp(speaker, "bot") == 0) {
        uint32_t color = 0;
        if (!ParseAccentColor(accent, &color)) {
            return false;
        }
        face.background = color;
        face.foreground = 0xFFFFFF;
#if !defined(CONFIG_BOARD_TYPE_PUPPY)
        face.emotions = EmotionScope::Query;
#endif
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

inline bool GrokShowsCoolEyes(const char* emotion) {
    return emotion != nullptr && std::strcmp(emotion, "cool") == 0;
}

inline bool GrokShowsWinkEyes(const char* emotion);

inline bool GrokShowsHappyEyes(const char* emotion);

inline bool GrokShowsLogoEyes(const char* emotion) {
    if (emotion == nullptr || emotion[0] == '\0') {
        return true;
    }
    return !GrokShowsHappyEyes(emotion) && !GrokShowsWinkEyes(emotion) && !GrokShowsCoolEyes(emotion);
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
constexpr int kGrokHoldY0 = 20;
constexpr int kGrokHoldY1 = 190;
constexpr int kGrokHappyRaiseLaughing = 6;
constexpr int kGrokHappyRaiseHigh = 14;
constexpr int kGrokHappyEraseY1 = 124;
constexpr int kEyeOpenBrightMin = 200;
constexpr int kPuppyEyeLeftX0 = 30;
constexpr int kPuppyEyeLeftX1 = 112;
constexpr int kPuppyEyeRightX0 = 128;
constexpr int kPuppyEyeRightX1 = 210;
constexpr int kPuppyEyeY0 = 50;
constexpr int kPuppyEyeY1 = 166;
constexpr int kFaceEyeHideLeftX0 = 16;
constexpr int kFaceEyeHideLeftX1 = 116;
constexpr int kFaceEyeHideRightX0 = 114;
constexpr int kFaceEyeHideRightX1 = 214;
constexpr int kGemiEyeHideY0 = 24;
constexpr int kFaceEyeColumnMin = 8;
constexpr int kGemiHappyRise = 14;
constexpr int kGemiLaughRise = 8;
constexpr int kFaceEyeRaise = 8;
constexpr int kFaceEyeLaughRaise = 4;
constexpr int kFaceEyeSleepyDrop = 10;
constexpr int kFaceDrawnLumaMin = 120;
constexpr int kFaceEyeToneSpanMax = 40;
constexpr int kPillEyeW = 44;
constexpr int kPillEyeH = 74;
constexpr int kPillEyeR = 22;
constexpr int kPillEyeBaseW = 72;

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

inline bool FaceIsWinking(const char* emotion) {
    return emotion != nullptr && std::strcmp(emotion, "winking") == 0;
}

inline bool EyeClosesForWink(int self_bright, int other_bright) {
    if (other_bright <= 0) {
        return false;
    }
    return self_bright + 200 < other_bright && self_bright * 100 < other_bright * 85;
}

inline void DecideWinkEyes(int left_bright, int right_bright, bool* left_open, bool* right_open) {
    if (left_open == nullptr || right_open == nullptr) {
        return;
    }
    *left_open = !EyeClosesForWink(left_bright, right_bright);
    *right_open = !EyeClosesForWink(right_bright, left_bright);
}

inline void CountFaceEyeBright(const uint16_t* frame, int width, int height, int* left_bright, int* right_bright) {
    if (left_bright != nullptr) {
        *left_bright = 0;
    }
    if (right_bright != nullptr) {
        *right_bright = 0;
    }
    if (frame == nullptr || width <= 0 || height <= 0) {
        return;
    }
    for (int y = 0; y < height; ++y) {
        for (int x = 0; x < width; ++x) {
            if (PanelPixelLuma(frame[y * width + x]) < 280) {
                continue;
            }
            if (left_bright != nullptr && EyeSampleContains(x, y, true)) {
                *left_bright += 1;
            }
            if (right_bright != nullptr && EyeSampleContains(x, y, false)) {
                *right_bright += 1;
            }
        }
    }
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

inline bool GemiEyeHideContains(int x, int y) {
    if (y < kGemiEyeHideY0 || y > kPuppyEyeY1) {
        return false;
    }
    return (x >= kPuppyEyeLeftX0 && x <= kPuppyEyeLeftX1) || (x >= kPuppyEyeRightX0 && x <= kPuppyEyeRightX1);
}

inline bool BotEyeHideContains(int x, int y) {
    if (y < kGemiEyeHideY0 || y > kPuppyEyeY1) {
        return false;
    }
    return (x >= kFaceEyeHideLeftX0 && x <= kFaceEyeHideLeftX1) ||
           (x >= kFaceEyeHideRightX0 && x <= kFaceEyeHideRightX1);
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
                if (!GemiEyeHideContains(cx, cy)) {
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
            const bool eye_body = (box_w >= 50 && box_h >= 50) || (box_w >= 36 && box_h >= 16 && min_y < 120);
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

struct FaceEyeSide {
    bool found = false;
    int cx = 0;
    int cy = 0;
    int w = 0;
    int h = 0;
    int top = 0;
};

struct FaceEyeGeom {
    FaceEyeSide left;
    FaceEyeSide right;
};

inline bool FaceEyeSideContains(const FaceEyeSide& side, int x, int y, int pad) {
    if (!side.found || side.w <= 0 || side.h <= 0) {
        return false;
    }
    const int left = side.cx - side.w / 2 - pad;
    const int right = side.cx + (side.w - 1) / 2 + pad;
    const int top = side.top - pad;
    const int bottom = side.top + side.h - 1 + pad;
    return x >= left && x <= right && y >= top && y <= bottom;
}

inline bool OriginalEyeBoxContains(const FaceEyeGeom& geom, int x, int y, int pad) {
    return FaceEyeSideContains(geom.left, x, y, pad) || FaceEyeSideContains(geom.right, x, y, pad);
}

inline int FaceEyeScale(const FaceEyeSide& side, int base_w);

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

inline bool PillEyeAt(int x, int y, int cx, int cy, int scale, bool sleepy = false, bool shy = false,
                     bool crying = false) {
    if (scale <= 0) {
        scale = 100;
    }
    const int w = (shy ? 44 : (sleepy ? 52 : kPillEyeW)) * scale / 100;
    const int h = (crying ? 38 : (shy ? 54 : (sleepy ? 26 : kPillEyeH))) * scale / 100;
    int radius = kPillEyeR * scale / 100;
    if (radius * 2 > w) {
        radius = w / 2;
    }
    if (radius * 2 > h) {
        radius = h / 2;
    }
    if (w <= 0 || h <= 0) {
        return false;
    }
    const int x0 = cx - w / 2;
    const int y0 = cy - h / 2;
    return InRoundRect(x, y, x0, y0, x0 + w - 1, y0 + h - 1, radius);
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

inline bool LaughBlushAt(int x, int y) {
    return InOval(x, y, 42, 152, 16, 8) || InOval(x, y, 198, 152, 16, 8);
}

struct GemiEyePose {
    int left_rise = kGemiHappyRise;
    int right_rise = kGemiHappyRise;
    int left_scale = 100;
    int right_scale = 100;
    int arc_drop = 0;
    int arc_thick = 10;
    int eye_dy = 0;
    int pill_bottom = 0;
    bool crying_pill = false;
};

inline bool GemiUsesLowHappyArc(const char* emotion) {
    return emotion != nullptr && (std::strcmp(emotion, "confident") == 0 || std::strcmp(emotion, "delicious") == 0 ||
                                  std::strcmp(emotion, "kiss") == 0 || std::strcmp(emotion, "relaxed") == 0);
}

inline GemiEyePose GemiEyePoseFor(const char* emotion) {
    GemiEyePose pose;
    if (emotion == nullptr) {
        return pose;
    }
    if (std::strcmp(emotion, "laughing") == 0) {
        pose.left_rise = kGemiLaughRise;
        pose.right_rise = kGemiLaughRise;
        pose.eye_dy = 27;
    } else if (std::strcmp(emotion, "happy") == 0) {
        pose.eye_dy = 18;
    }
    if (GemiUsesLowHappyArc(emotion)) {
        pose.arc_drop = 34;
        pose.arc_thick = 10;
    }
    if (std::strcmp(emotion, "thinking") == 0) {
        pose.eye_dy = -21;
    } else if (std::strcmp(emotion, "shocked") == 0) {
        pose.eye_dy = -14;
    } else if (std::strcmp(emotion, "loving") == 0) {
        pose.eye_dy = -20;
    } else if (std::strcmp(emotion, "sad") == 0) {
        pose.eye_dy = -21;
    } else if (std::strcmp(emotion, "crying") == 0) {
        pose.eye_dy = -27;
    } else if (std::strcmp(emotion, "embarrassed") == 0) {
        pose.eye_dy = 0;
    } else if (std::strcmp(emotion, "angry") == 0) {
        pose.eye_dy = -7;
    } else if (std::strcmp(emotion, "sleepy") == 0) {
        pose.eye_dy = -4;
    }
    return pose;
}

inline int BotEyeDy(const SpeakerFace& face, const char* emotion) {
    if (emotion == nullptr) {
        return 0;
    }
    const bool nemo = face.background == 0x12BFA8 && face.eyes == EyeStyle::Standard;
    if (std::strcmp(emotion, "thinking") == 0) {
        return -20;
    }
    if (nemo && std::strcmp(emotion, "shocked") == 0) {
        return -16;
    }
    if (nemo && std::strcmp(emotion, "angry") == 0) {
        return 15;
    }
    if (nemo && std::strcmp(emotion, "sad") == 0) {
        return 13;
    }
    if (nemo && std::strcmp(emotion, "crying") == 0) {
        return 6;
    }
    if (nemo && std::strcmp(emotion, "sleepy") == 0) {
        return 23;
    }
    if (nemo && std::strcmp(emotion, "embarrassed") == 0) {
        return 10;
    }
    return 0;
}

inline bool NearCubicStroke(int x, int y, int x0, int y0, int x1, int y1, int x2, int y2, int x3, int y3,
                            int radius) {
    int prev_x = x0;
    int prev_y = y0;
    const int steps = 24;
    const int den = steps * steps * steps;
    for (int i = 1; i <= steps; ++i) {
        const int t = i;
        const int u = steps - i;
        const int px = (u * u * u * x0 + 3 * u * u * t * x1 + 3 * u * t * t * x2 + t * t * t * x3) / den;
        const int py = (u * u * u * y0 + 3 * u * u * t * y1 + 3 * u * t * t * y2 + t * t * t * y3) / den;
        if (NearSegment(x, y, prev_x, prev_y, px, py, radius)) {
            return true;
        }
        prev_x = px;
        prev_y = py;
    }
    return false;
}

inline bool NearQuadStroke(int x, int y, int x0, int y0, int x1, int y1, int x2, int y2, int radius) {
    int prev_x = x0;
    int prev_y = y0;
    const int steps = 20;
    const int den = steps * steps;
    for (int i = 1; i <= steps; ++i) {
        const int t = i;
        const int u = steps - i;
        const int px = (u * u * x0 + 2 * u * t * x1 + t * t * x2) / den;
        const int py = (u * u * y0 + 2 * u * t * y1 + t * t * y2) / den;
        if (NearSegment(x, y, prev_x, prev_y, px, py, radius)) {
            return true;
        }
        prev_x = px;
        prev_y = py;
    }
    return false;
}

inline bool HappyArcAt(int x, int y, int cx, int cy, int rise = kGemiHappyRise, int scale = 100, int arc_drop = 0,
                      int arc_thick = 10) {
    if (scale <= 0) {
        scale = 100;
    }
    const int drop = kGemiHappyRise - rise + arc_drop;
    const int half = (arc_drop > 0 ? 38 : 48) * scale / 100;
    const int top = cy - 86 * scale / 100 + drop + (arc_drop > 0 ? 0 : 8 * scale / 100);
    const int bot = arc_drop > 0 ? cy + 10 * scale / 100 : cy - 15 * scale / 100 + drop;
    const int thick = arc_thick * scale / 100;
    return NearCubicStroke(x, y, cx - half, bot, cx - half, top, cx + half, top, cx + half, bot, thick > 0 ? thick : 1);
}

inline bool BotHappyArc(int x, int y, int cx, int cy, int scale = 100) {
    if (scale <= 0) {
        scale = 100;
    }
    const int half = 36 * scale / 100;
    const int end_y = cy - 20 * scale / 100;
    const int ctrl_y = cy - 64 * scale / 100;
    const int thick = 5 * scale / 100;
    return NearQuadStroke(x, y, cx - half, end_y, cx, ctrl_y, cx + half, end_y, thick > 0 ? thick : 1);
}

inline bool SleepyArcCentered(int x, int y, int cx, int arc_cy, int scale) {
    if (scale <= 0) {
        scale = 100;
    }
    const int dx = (x - cx) * 100 / scale;
    const int dy = (y - arc_cy) * 100 / scale;
    if (dx < -46 || dx > 46) {
        return false;
    }
    const int curve = 18 - dx * dx * 26 / 1296;
    const int adx = dx < 0 ? -dx : dx;
    const int thick = 10;
    if (adx <= 30 && dy >= curve - thick && dy <= curve + thick) {
        return true;
    }
    const int end_dx = dx < 0 ? -36 : 36;
    const int end_curve = 18 - 26;
    const int ex = dx - end_dx;
    const int ey = dy - end_curve;
    const int cap = 5;
    return ex * ex + ey * ey <= cap * cap;
}

inline bool ClosedLidAt(int x, int y, int cx, int cy) {
    return NearSegment(x, y, cx - 40, cy - 16, cx + 40, cy - 16, 6);
}

inline bool GemiSourceEyePixel(uint16_t src, int x, int y) {
    return GemiEyeHideContains(x, y) && FacePixelDrawn(src) && FacePixelEyeTone(src);
}

inline bool FaceShiftsEyes(const char* emotion) {
    if (emotion == nullptr) {
        return false;
    }
    return std::strcmp(emotion, "happy") == 0 || std::strcmp(emotion, "laughing") == 0 ||
           std::strcmp(emotion, "confident") == 0 || std::strcmp(emotion, "delicious") == 0 ||
           std::strcmp(emotion, "kiss") == 0 || std::strcmp(emotion, "relaxed") == 0 ||
           std::strcmp(emotion, "loving") == 0 || std::strcmp(emotion, "sleepy") == 0;
}

inline int FaceEyeShiftY(const char* emotion) {
    if (emotion == nullptr) {
        return 0;
    }
    if (std::strcmp(emotion, "sleepy") == 0) {
        return kFaceEyeSleepyDrop;
    }
    if (std::strcmp(emotion, "laughing") == 0) {
        return -kFaceEyeLaughRaise;
    }
    if (FaceShiftsEyes(emotion)) {
        return -kFaceEyeRaise;
    }
    return 0;
}

inline void ShiftFaceEyes(uint16_t* frame, int width, int height, int dy, uint16_t* scratch) {
    if (frame == nullptr || scratch == nullptr || width <= 0 || height <= 0 || dy == 0) {
        return;
    }
    const int count = width * height;
    for (int i = 0; i < count; ++i) {
        scratch[i] = frame[i];
    }
    const uint16_t ground = scratch[8 * width + 8];
    for (int y = 0; y < height; ++y) {
        for (int x = 0; x < width; ++x) {
            const int i = y * width + x;
            if (GemiEyeHideContains(x, y) && FacePixelDrawn(scratch[i]) && FacePixelEyeTone(scratch[i])) {
                frame[i] = ground;
            }
        }
    }
    for (int y = 0; y < height; ++y) {
        for (int x = 0; x < width; ++x) {
            const int i = y * width + x;
            if (!GemiEyeHideContains(x, y) || !FacePixelDrawn(scratch[i]) || !FacePixelEyeTone(scratch[i])) {
                continue;
            }
            const int dest_y = y + dy;
            if (dest_y < 0 || dest_y >= height) {
                continue;
            }
            const int dest = dest_y * width + x;
            if (!FacePixelEyeTone(scratch[dest]) && FacePixelDrawn(scratch[dest])) {
                continue;
            }
            frame[dest] = scratch[i];
        }
    }
}

inline int SadLidY(int x, int cx, bool left, int cy = kGemiEyeY) {
    const int outward = left ? (cx - x) : (x - cx);
    return cy - 8 + outward / 2;
}

inline int AngryLidY(int x, int cx, bool left, int cy = kGemiEyeY) {
    const int inward = left ? (x - cx) : (cx - x);
    return cy - 18 + inward / 2;
}

inline int BotSadLidY(int x, int cx, bool left, int cy) {
    const int outward = left ? (cx - x) : (x - cx);
    return cy - 20 + outward / 3;
}

inline int GrokSadLidY(int x, int cx, bool left, int cy) {
    const int outward = left ? (cx - x) : (x - cx);
    return cy - 20 + outward / 3;
}

inline int GrokAngryLidY(int x, int cx, bool left, int cy) {
    const int inward = left ? (x - cx) : (cx - x);
    return cy - 24 + inward / 3;
}

inline int BotAngryLidY(int x, int cx, bool left, int cy) {
    const int inward = left ? (x - cx) : (cx - x);
    return cy - 24 + inward / 3;
}

inline bool AnimeOpenEyeRgb(int x, int y, int cx, int cy, bool sleepy, uint32_t* rgb, int scale = 100) {
    if (scale <= 0) {
        scale = 100;
    }
    const int rx = kAnimeEyeRx * scale / 100;
    const int ry = (sleepy ? 38 : kAnimeEyeRy) * scale / 100;
    const int eye_cy = sleepy ? cy + 8 : cy;
    if (!InOval(x, y, cx, eye_cy, rx, ry)) {
        return false;
    }
    *rgb = 0xFFFFFF;
    const int iris_rx = (sleepy ? 30 : 41) * scale / 100;
    const int iris_ry = (sleepy ? 32 : 56) * scale / 100;
    const int iris_cy = eye_cy + 1;
    if (!InOval(x, y, cx, iris_cy, iris_rx, iris_ry)) {
        return true;
    }
    const int iris_top = iris_cy - iris_ry;
    const int iris_span = iris_ry * 2 > 0 ? iris_ry * 2 : 1;
    *rgb = MixRgb(0x2A0E62, 0x4A22A8, y - iris_top, iris_span);
    const int pink_from = sleepy ? iris_cy + 8 * scale / 100 : cy + 22 * scale / 100;
    if (y >= pink_from) {
        const int pink_span = 3 * scale / 100;
        const int pink_t = y - pink_from;
        *rgb = MixRgb(*rgb, 0xD178DF, pink_t > pink_span ? pink_span : pink_t, pink_span > 0 ? pink_span : 1);
    }
    const int pupil_cy = sleepy ? iris_cy + 2 : cy - 7 * scale / 100;
    const int pupil_rx = (sleepy ? 13 : 17) * scale / 100;
    const int pupil_ry = (sleepy ? 15 : 28) * scale / 100;
    if (InOval(x, y, cx, pupil_cy, pupil_rx, pupil_ry)) {
        *rgb = 0x12062E;
    }
    if (sleepy) {
        if (InCircle(x, y, cx - 12 * scale / 100, iris_cy - 10 * scale / 100, 8 * scale / 100) ||
            InCircle(x, y, cx + 10 * scale / 100, iris_cy - 4 * scale / 100, 4 * scale / 100)) {
            *rgb = 0xFFFFFF;
        }
    } else if (InCircle(x, y, cx - 14 * scale / 100, cy - 26 * scale / 100, 13 * scale / 100) ||
               InCircle(x, y, cx + 20 * scale / 100, cy - 36 * scale / 100, 5 * scale / 100) ||
               InCircle(x, y, cx + 14 * scale / 100, cy + 18 * scale / 100, 7 * scale / 100) ||
               InCircle(x, y, cx - 4 * scale / 100, cy + 40 * scale / 100, 4 * scale / 100)) {
        *rgb = 0xFFFFFF;
    }
    return true;
}

inline bool AnimeShyEyeRgb(int x, int y, int cx, int cy, uint32_t* rgb, int scale = 100) {
    if (scale <= 0) {
        scale = 100;
    }
    const int lid_y = cy - 16 * scale / 100;
    if (y < lid_y - 3 * scale / 100) {
        return false;
    }
    if (y <= lid_y + 6 * scale / 100) {
        *rgb = 0x12081F;
        return true;
    }
    *rgb = 0xFFFFFF;
    const int iris_rx = 40 * scale / 100;
    const int iris_top = lid_y + 4 * scale / 100;
    if (!InOval(x, y, cx, cy + 2 * scale / 100, iris_rx, 36 * scale / 100) && y > iris_top) {
        return true;
    }
    *rgb = y >= lid_y + 18 * scale / 100 ? 0xD178DF : 0x6A32D0;
    if (InOval(x, y, cx, lid_y + 12 * scale / 100, 11 * scale / 100, 7 * scale / 100)) {
        *rgb = 0x12062E;
    }
    if (InCircle(x, y, cx - 14 * scale / 100, lid_y + 10 * scale / 100, 8 * scale / 100) ||
        InCircle(x, y, cx + 12 * scale / 100, lid_y + 16 * scale / 100, 5 * scale / 100) ||
        InCircle(x, y, cx - 6 * scale / 100, cy + 16 * scale / 100, 4 * scale / 100)) {
        *rgb = 0xFFFFFF;
    }
    return true;
}

inline bool AnimeLidEyeRgb(int x, int y, int cx, int cy, int lid_y, uint32_t* rgb, int scale = 100) {
    if (scale <= 0) {
        scale = 100;
    }
    if (y < lid_y - 3) {
        return false;
    }
    if (y <= lid_y + 3 && InOval(x, y, cx, cy, kAnimeEyeRx * scale / 100, kAnimeEyeRy * scale / 100)) {
        *rgb = 0x12081F;
        return true;
    }
    return AnimeOpenEyeRgb(x, y, cx, cy, false, rgb, scale);
}

inline bool StarburstOpenEyeRgb(int x, int y, int cx, int cy, bool sleepy, uint32_t* rgb, int scale = 100) {
    static constexpr int kCos[11] = {256, 215, 105, -39, -170, -247, -247, -170, -39, 105, 215};
    static constexpr int kSin[11] = {0, 139, 233, 253, 191, 68, -68, -191, -253, -233, -139};
    if (scale <= 0) {
        scale = 100;
    }
    const int reach = (sleepy ? 18 : kStarburstRadius) * scale / 100;
    if (InCircle(x, y, cx, cy, (sleepy ? 7 : 10) * scale / 100)) {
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
                         bool right_open, uint32_t* rgb, GemiEyePose gemi_pose = GemiEyePose{},
                         FaceEyeGeom geom = FaceEyeGeom{}, bool face_wink = false) {
    const bool anime = face.eyes == EyeStyle::Anime;
    const bool starburst = face.eyes == EyeStyle::Starburst;
    const int centers[2] = {anime ? kGemiEyeLeftX : (starburst ? 80 : kFaceEyeLeftX),
                            anime ? kGemiEyeRightX : (starburst ? 160 : kFaceEyeRightX)};
    const int rises[2] = {gemi_pose.left_rise, gemi_pose.right_rise};
    const int scales[2] = {gemi_pose.left_scale, gemi_pose.right_scale};
    const bool open[2] = {left_open, right_open};
    for (int i = 0; i < 2; ++i) {
        const int cx = centers[i];
        const int cy = (anime ? kGemiEyeY : kFaceEyeY) + gemi_pose.eye_dy;
        int scale = scales[i];
        if (mood == FaceMood::Happy && face.eyes != EyeStyle::Starburst) {
            if (HappyArcAt(x, y, cx, cy, rises[i], scale, gemi_pose.arc_drop, gemi_pose.arc_thick)) {
                *rgb = 0xFFFFFF;
                return true;
            }
            continue;
        }
        if (mood == FaceMood::Kiss && face.eyes == EyeStyle::Anime) {
            if (HappyArcAt(x, y, cx, cy, rises[i], scale, gemi_pose.arc_drop, gemi_pose.arc_thick)) {
                *rgb = 0xFFFFFF;
                return true;
            }
            continue;
        }
        if (!open[i]) {
            if (face_wink) {
                continue;
            }
            if (ClosedLidAt(x, y, cx, cy)) {
                *rgb = 0xFFFFFF;
                return true;
            }
            continue;
        }
        if (face.eyes == EyeStyle::Anime) {
            if (mood == FaceMood::Sleepy) {
                if (SleepyArcCentered(x, y, cx, cy, scale)) {
                    *rgb = 0xFFFFFF;
                    return true;
                }
                continue;
            }
            if (mood == FaceMood::Sad) {
                if (AnimeLidEyeRgb(x, y, cx, cy, SadLidY(x, cx, i == 0, cy), rgb, scale)) {
                    return true;
                }
                continue;
            }
            if (mood == FaceMood::Angry) {
                if (AnimeLidEyeRgb(x, y, cx, cy, AngryLidY(x, cx, i == 0, cy), rgb, scale)) {
                    return true;
                }
                continue;
            }
            if (mood == FaceMood::Shy) {
                const int shy_cy = cy - 4;
                if (y > shy_cy + 30 * scale / 100 ||
                    !InOval(x, y, cx, shy_cy, 46 * scale / 100, 40 * scale / 100)) {
                    continue;
                }
                if (AnimeShyEyeRgb(x, y, cx, shy_cy, rgb, scale)) {
                    return true;
                }
                continue;
            }
            if (mood == FaceMood::Confused && i == 1) {
                if (AnimeLidEyeRgb(x, y, cx, cy, cy + 12, rgb, scale)) {
                    return true;
                }
                continue;
            }
            if (AnimeOpenEyeRgb(x, y, cx, cy, false, rgb, scale)) {
                return true;
            }
        } else if (face.eyes == EyeStyle::Starburst) {
            if (StarburstOpenEyeRgb(x, y, cx, cy, false, rgb, scale)) {
                return true;
            }
        }
    }
    return false;
}

struct GrokHappyPose {
    int left_x = kGrokEyeGlyphLeftX;
    int right_x = kGrokEyeGlyphRightX;
    int left_y = kGrokEyeGlyphY;
    int right_y = kGrokEyeGlyphY;
    int left_scale = 100;
    int right_scale = 100;
    int left_scale_y = 100;
    int right_scale_y = 100;
    int left_rot = 0;
    int right_rot = 0;
};

struct GrokEyeArc {
    bool found = false;
    int top = 0;
    int bottom = 0;
    int left = 0;
    int right = 0;
    int cx = 0;
    int cy = 0;
    int w = 0;
    int h = 0;
};

inline int GrokSinDeg(int deg) {
    static const int kSin[91] = {
        0,    17,   35,   52,   70,   87,   105,  122,  139,  156,  174,  191,  208,  225,  242,  259,
        276,  292,  309,  326,  342,  358,  375,  391,  407,  423,  438,  454,  469,  485,  500,  515,
        530,  545,  559,  574,  588,  602,  616,  629,  643,  656,  669,  682,  695,  707,  719,  731,
        743,  755,  766,  777,  788,  799,  809,  819,  829,  839,  848,  857,  866,  875,  883,  891,
        899,  906,  914,  921,  927,  934,  940,  946,  951,  956,  961,  966,  970,  974,  978,  982,
        985,  988,  990,  993,  995,  996,  998,  999,  999,  1000, 1000};
    int turn = deg % 360;
    if (turn < 0) {
        turn += 360;
    }
    if (turn <= 90) {
        return kSin[turn];
    }
    if (turn <= 180) {
        return kSin[180 - turn];
    }
    if (turn <= 270) {
        return -kSin[turn - 180];
    }
    return -kSin[360 - turn];
}

inline int GrokCosDeg(int deg) {
    return GrokSinDeg(deg + 90);
}

inline uint8_t GrokGlyphAlphaAt(int x, int y, int cx, int cy, const uint8_t* alpha, int scale = 100, int scale_y = 0,
                               int rot = 0) {
    if (scale <= 0) {
        scale = 100;
    }
    if (scale_y <= 0) {
        scale_y = scale;
    }
    int dx = x - cx;
    int dy = y - cy;
    if (rot != 0) {
        const int sine = GrokSinDeg(rot);
        const int cosine = GrokCosDeg(rot);
        const int rx = (dx * cosine + dy * sine) / 1000;
        const int ry = (-dx * sine + dy * cosine) / 1000;
        dx = rx;
        dy = ry;
    }
    const int half = kGrokEyeGlyphSize / 2;
    const int gx = dx * 100 / scale + half;
    const int gy = dy * 100 / scale_y + half;
    if (gx < 0 || gy < 0 || gx >= kGrokEyeGlyphSize || gy >= kGrokEyeGlyphSize) {
        return 0;
    }
    return alpha[gy * kGrokEyeGlyphSize + gx];
}

inline bool GrokShowsCutEyes(const char* emotion) {
    if (emotion == nullptr) {
        return false;
    }
    return std::strcmp(emotion, "sad") == 0 || std::strcmp(emotion, "crying") == 0 ||
           std::strcmp(emotion, "angry") == 0 || std::strcmp(emotion, "embarrassed") == 0;
}

inline void ApplyGrokEmotionPose(GrokHappyPose* pose, const char* emotion) {
    if (pose == nullptr || emotion == nullptr) {
        return;
    }
    if (std::strcmp(emotion, "thinking") == 0) {
        pose->left_rot = -28;
        pose->right_rot = -28;
        return;
    }
    if (std::strcmp(emotion, "listen") == 0) {
        pose->left_x = kGrokEyeGlyphLeftX;
        pose->right_x = kGrokEyeGlyphRightX;
        pose->left_y = kGrokEyeGlyphY;
        pose->right_y = kGrokEyeGlyphY;
        pose->left_scale = 90;
        pose->right_scale = 108;
        pose->left_scale_y = 90;
        pose->right_scale_y = 108;
        pose->left_rot = 0;
        pose->right_rot = 0;
        return;
    }
    if (std::strcmp(emotion, "confused") == 0) {
        pose->left_rot = -14;
        pose->right_rot = 0;
        pose->right_x = kGrokEyeGlyphRightX;
        pose->right_y = kGrokEyeGlyphY;
        return;
    }
    if (std::strcmp(emotion, "sleepy") == 0) {
        pose->left_scale_y = pose->left_scale / 2;
        pose->right_scale_y = pose->right_scale / 2;
        if (pose->left_scale_y < 40) {
            pose->left_scale_y = 40;
        }
        if (pose->right_scale_y < 40) {
            pose->right_scale_y = 40;
        }
    }
}

inline GrokHappyPose GrokHappyPoseFor(const char* emotion) {
    GrokHappyPose pose;
    if (emotion == nullptr) {
        return pose;
    }
    if (std::strcmp(emotion, "laughing") == 0) {
        pose.left_y = kGrokEyeGlyphY - kGrokHappyRaiseLaughing;
        pose.right_y = pose.left_y;
        return pose;
    }
    if (std::strcmp(emotion, "happy") == 0 || std::strcmp(emotion, "delicious") == 0 ||
        std::strcmp(emotion, "kiss") == 0 || std::strcmp(emotion, "relaxed") == 0) {
        pose.left_y = kGrokEyeGlyphY - kGrokHappyRaiseHigh;
        pose.right_y = pose.left_y;
        return pose;
    }
    return pose;
}

inline bool MeasureGrokEyeArc(const uint16_t* pixels, int width, int rows, int y0, bool left, GrokEyeArc* out) {
    if (pixels == nullptr || out == nullptr || width <= 0 || rows <= 0) {
        return false;
    }
    *out = GrokEyeArc{};
    const int x0 = left ? kPuppyEyeLeftX0 : kPuppyEyeRightX0;
    const int x1 = left ? kPuppyEyeLeftX1 : kPuppyEyeRightX1;
    int top = -1;
    for (int row = 0; row < rows && top < 0; ++row) {
        const int y = y0 + row;
        if (y < 40 || y > 130) {
            continue;
        }
        const uint16_t* line = pixels + row * width;
        for (int x = x0; x <= x1 && x < width; ++x) {
            if (x < 0) {
                continue;
            }
            if (FacePixelEyeTone(line[x]) && PanelPixelLuma(line[x]) >= 500) {
                top = y;
                break;
            }
        }
    }
    if (top < 0) {
        return false;
    }
    int min_x = width;
    int max_x = 0;
    int min_y = top;
    int max_y = top;
    int count = 0;
    for (int row = 0; row < rows; ++row) {
        const int y = y0 + row;
        if (y < top || y > top + 40) {
            continue;
        }
        const uint16_t* line = pixels + row * width;
        for (int x = x0; x <= x1 && x < width; ++x) {
            if (x < 0) {
                continue;
            }
            if (!FacePixelEyeTone(line[x]) || PanelPixelLuma(line[x]) < 500) {
                continue;
            }
            count += 1;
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
    if (count < 40 || max_x < min_x) {
        return false;
    }
    out->found = true;
    out->top = min_y;
    out->bottom = max_y;
    out->left = min_x;
    out->right = max_x;
    out->w = max_x - min_x + 1;
    out->h = max_y - min_y + 1;
    out->cx = (min_x + max_x) / 2;
    out->cy = (min_y + max_y) / 2;
    return true;
}

inline void ApplyConfidentGrokPose(GrokHappyPose* pose, const GrokEyeArc& left, const GrokEyeArc& right) {
    if (pose == nullptr) {
        return;
    }
    pose->left_y = kGrokEyeGlyphY;
    pose->right_y = kGrokEyeGlyphY;
    pose->left_scale = 100;
    pose->right_scale = 100;
    if (!left.found || !right.found || left.w <= 0) {
        pose->right_y = kGrokEyeGlyphY - 12;
        pose->right_scale = 120;
        return;
    }
    const int rise = left.top - right.top;
    if (rise > 0) {
        pose->right_y = kGrokEyeGlyphY - rise;
    }
    int scale = 100 * right.w / left.w;
    if (scale < 100) {
        scale = 100;
    }
    if (scale > 140) {
        scale = 140;
    }
    pose->right_scale = scale;
}

inline bool MeasureFaceEyeSide(const uint16_t* pixels, int width, int rows, int y0, bool left, FaceEyeSide* out,
                              const uint8_t* skip = nullptr) {
    if (pixels == nullptr || out == nullptr || width <= 0 || rows <= 0) {
        return false;
    }
    *out = FaceEyeSide{};
    const int x0 = left ? 16 : 114;
    const int x1 = left ? 119 : 223;
    int column_hits[240] = {};
    for (int row = 0; row < rows; ++row) {
        const int y = y0 + row;
        if (y < 20 || y > 168) {
            continue;
        }
        const uint16_t* line = pixels + row * width;
        for (int x = x0; x <= x1 && x < width; ++x) {
            if (x < 0) {
                continue;
            }
            if (skip != nullptr && skip[y * width + x] != 0) {
                continue;
            }
            if (!FacePixelDrawn(line[x]) || !FacePixelEyeTone(line[x]) || PanelPixelLuma(line[x]) < 200) {
                continue;
            }
            column_hits[x] += 1;
        }
    }
    int run_x0 = x0;
    int run_x1 = x1;
    int best_len = 0;
    int run_start = -1;
    int dilated_hits[240] = {};
    for (int x = x0; x <= x1 && x < width; ++x) {
        int best = 0;
        for (int dx = -12; dx <= 12; ++dx) {
            const int nx = x + dx;
            if (nx < x0 || nx > x1 || nx >= width) {
                continue;
            }
            if (column_hits[nx] > best) {
                best = column_hits[nx];
            }
        }
        dilated_hits[x] = best;
    }
    for (int x = x0; x <= x1 + 1; ++x) {
        const bool dense = x <= x1 && x < width && dilated_hits[x] >= kFaceEyeColumnMin;
        if (dense) {
            if (run_start < 0) {
                run_start = x;
            }
            continue;
        }
        if (run_start >= 0) {
            const int run_len = x - run_start;
            if (run_len > best_len) {
                best_len = run_len;
                run_x0 = run_start;
                run_x1 = x - 1;
            }
            run_start = -1;
        }
    }
    const int scan_x0 = best_len > 0 ? run_x0 : x0;
    const int scan_x1 = best_len > 0 ? run_x1 : x1;
    int top = -1;
    for (int row = 0; row < rows && top < 0; ++row) {
        const int y = y0 + row;
        if (y < 20 || y > 160) {
            continue;
        }
        const uint16_t* line = pixels + row * width;
        for (int x = scan_x0; x <= scan_x1 && x < width; ++x) {
            if (x < 0) {
                continue;
            }
            if (skip != nullptr && skip[y * width + x] != 0) {
                continue;
            }
            if (FacePixelDrawn(line[x]) && FacePixelEyeTone(line[x]) && PanelPixelLuma(line[x]) >= 280) {
                top = y;
                break;
            }
        }
    }
    if (top < 0) {
        return false;
    }
    int min_x = width;
    int max_x = 0;
    int min_y = top;
    int max_y = top;
    int empty = 0;
    int count = 0;
    for (int row = 0; row < rows; ++row) {
        const int y = y0 + row;
        if (y < top || y > 168) {
            continue;
        }
        const uint16_t* line = pixels + row * width;
        int row_hits = 0;
        for (int x = scan_x0; x <= scan_x1 && x < width; ++x) {
            if (x < 0) {
                continue;
            }
            if (skip != nullptr && skip[y * width + x] != 0) {
                continue;
            }
            if (!FacePixelDrawn(line[x]) || !FacePixelEyeTone(line[x]) || PanelPixelLuma(line[x]) < 200) {
                continue;
            }
            row_hits += 1;
            count += 1;
            if (x < min_x) {
                min_x = x;
            }
            if (x > max_x) {
                max_x = x;
            }
            if (y > max_y) {
                max_y = y;
            }
        }
        if (row_hits == 0) {
            empty += 1;
            if (empty >= 5 && count >= 8) {
                break;
            }
        } else {
            empty = 0;
        }
    }
    if (count < 8 || max_x < min_x) {
        return false;
    }
    out->found = true;
    out->top = min_y;
    out->w = max_x - min_x + 1;
    out->h = max_y - min_y + 1;
    out->cx = (min_x + max_x) / 2;
    out->cy = (min_y + max_y) / 2;
    return true;
}

inline FaceEyeGeom MeasureFaceEyes(const uint16_t* pixels, int width, int rows, int y0, const uint8_t* skip = nullptr) {
    FaceEyeGeom geom;
    MeasureFaceEyeSide(pixels, width, rows, y0, true, &geom.left, skip);
    MeasureFaceEyeSide(pixels, width, rows, y0, false, &geom.right, skip);
    return geom;
}

inline int FaceEyeScale(const FaceEyeSide& side, int base_w) {
    if (!side.found || base_w <= 0 || side.w <= 0) {
        return 100;
    }
    int scale = 100 * side.w / base_w;
    if (scale < 80) {
        scale = 80;
    }
    if (scale > 150) {
        scale = 150;
    }
    return scale;
}

inline void ApplyConfidentGemiPose(GemiEyePose* pose, const GrokEyeArc& left, const GrokEyeArc& right) {
    if (pose == nullptr) {
        return;
    }
    pose->left_rise = kGemiHappyRise;
    pose->right_rise = kGemiHappyRise;
    pose->left_scale = 100;
    pose->right_scale = 100;
    if (!left.found || !right.found || left.w <= 0) {
        pose->right_rise = kGemiHappyRise + 8;
        pose->right_scale = 112;
        return;
    }
    const int extra = left.top - right.top;
    if (extra > 0) {
        pose->right_rise = kGemiHappyRise + (extra > 8 ? 8 : extra);
    }
    int scale = 100 * right.w / left.w;
    if (scale < 100) {
        scale = 100;
    }
    if (scale > 112) {
        scale = 112;
    }
    pose->right_scale = scale;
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

inline uint16_t PaintGrokLogoPixel(int x, int y, const GrokHappyPose& pose = GrokHappyPose{}) {
    uint8_t level = GrokGlyphAlphaAt(x, y, pose.left_x, pose.left_y, kGrokEyeGlyphAlpha, pose.left_scale,
                                    pose.left_scale_y, pose.left_rot);
    const uint8_t right = GrokGlyphAlphaAt(x, y, pose.right_x, pose.right_y, kGrokEyeGlyphAlpha, pose.right_scale,
                                          pose.right_scale_y, pose.right_rot);
    if (right > level) {
        level = right;
    }
    if (level == 0) {
        return Rgb888ToPanel565(0x000000);
    }
    const uint32_t gray = level;
    return Rgb888ToPanel565((gray << 16) | (gray << 8) | gray);
}

inline bool HeartInPillAt(int x, int y, int cx, int cy, int scale) {
    if (scale <= 0) {
        scale = 100;
    }
    const int dx = (x - cx) * 100 / scale;
    const int dy = (y - cy) * 100 / scale;
    const int hy = dy + 1;
    const int left = (dx + 5) * (dx + 5) + (hy + 3) * (hy + 3);
    const int right = (dx - 5) * (dx - 5) + (hy + 3) * (hy + 3);
    if ((left <= 30 || right <= 30) && hy <= 3) {
        return true;
    }
    if (hy >= -1 && hy <= 11) {
        const int half = 11 - hy;
        return dx >= -half && dx <= half;
    }
    return false;
}

inline void ApplyFaceEyesToGrokPose(GrokHappyPose* pose, const FaceEyeGeom& geom, int base_w) {
    if (pose == nullptr) {
        return;
    }
    if (geom.left.found) {
        pose->left_x = geom.left.cx;
        pose->left_y = geom.left.cy;
        pose->left_scale = FaceEyeScale(geom.left, base_w);
    }
    if (geom.right.found) {
        pose->right_x = geom.right.cx;
        pose->right_y = geom.right.cy;
        pose->right_scale = FaceEyeScale(geom.right, base_w);
    }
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

inline bool GrokHappyGlyphCovers(int x, int y, const GrokHappyPose& pose) {
    return GrokGlyphAlphaAt(x, y, pose.left_x, pose.left_y, kGrokEyeHappyGlyphAlpha, pose.left_scale) != 0 ||
           GrokGlyphAlphaAt(x, y, pose.right_x, pose.right_y, kGrokEyeHappyGlyphAlpha, pose.right_scale) != 0;
}

inline bool CoolLensStripe(uint16_t src) {
    return FacePixelEyeTone(src) && PanelPixelLuma(src) >= 280 && PanelPixelLuma(src) < 700;
}

inline uint16_t GrokPuppyPixel(uint16_t src, int x, int y, const SpeakerFace& face, bool keep_original_gray) {
    if (FaceColorOrWhiteAccessory(src, x, y)) {
        return RecolorAccessoryPixel(src, face);
    }
    if (keep_original_gray && CoolLensStripe(src)) {
        return src;
    }
    const bool bright = PanelPixelLuma(src) >= 280;
    return Rgb888ToPanel565(bright ? 0xFFFFFF : 0x000000);
}

inline uint16_t PaintGrokHappyPixel(int x, int y, const GrokHappyPose& pose) {
    uint8_t level = GrokGlyphAlphaAt(x, y, pose.left_x, pose.left_y, kGrokEyeHappyGlyphAlpha, pose.left_scale);
    const uint8_t right =
        GrokGlyphAlphaAt(x, y, pose.right_x, pose.right_y, kGrokEyeHappyGlyphAlpha, pose.right_scale);
    if (right > level) {
        level = right;
    }
    if (level == 0) {
        return Rgb888ToPanel565(0x000000);
    }
    const uint32_t gray = level;
    return Rgb888ToPanel565((gray << 16) | (gray << 8) | gray);
}

inline uint16_t PaintGrokClosedWinkPixel(uint16_t src, int x, int y, const SpeakerFace& face) {
    if (FaceColorOrWhiteAccessory(src, x, y)) {
        return RecolorAccessoryPixel(src, face);
    }
    if (FacePixelDrawn(src) && FacePixelEyeTone(src)) {
        return Rgb888ToPanel565(0xFFFFFF);
    }
    return Rgb888ToPanel565(0x000000);
}

inline bool GrokHappySourceEye(uint16_t src, int x, int y) {
    return GemiEyeHideContains(x, y) && FacePixelDrawn(src) && FacePixelEyeTone(src);
}

inline uint16_t RecolorFacePixel(uint16_t src, int x, int y, int height, const SpeakerFace& face,
                                 const PixelRect& preview, const PixelRect& camera,
                                 FaceMood mood = FaceMood::Open, bool left_open = true,
                                 bool right_open = true, bool grok_logo = true, bool follow_eaf = false,
                                 bool grok_happy = false, const uint8_t* gemi_keep = nullptr,
                                 bool hide_gemi_glass = false, bool grok_wink = false,
                                 bool keep_cool_stripes = false, GrokHappyPose grok_pose = GrokHappyPose{},
                                 GemiEyePose gemi_pose = GemiEyePose{}, FaceEyeGeom geom = FaceEyeGeom{},
                                 bool face_wink = false) {
    if (RectContains(preview, x, y) || RectContains(camera, x, y)) {
        return src;
    }
    if (!face.active) {
        return src;
    }
    if (face.eyes == EyeStyle::GrokLogo) {
        if (grok_logo) {
            if (gemi_keep != nullptr && gemi_keep[y * 240 + x] != 0) {
                return RecolorAccessoryPixel(src, face);
            }
            if (!FacePixelEyeTone(src) && FacePixelDrawn(src)) {
                return src;
            }
            return PaintGrokLogoPixel(x, y, grok_pose);
        }
        if (grok_happy) {
            if (!FacePixelEyeTone(src) && FacePixelDrawn(src)) {
                return src;
            }
            if (GrokHappyGlyphCovers(x, y, grok_pose)) {
                return PaintGrokHappyPixel(x, y, grok_pose);
            }
            if (GrokHappySourceEye(src, x, y)) {
                return Rgb888ToPanel565(0x000000);
            }
            return GrokPuppyPixel(src, x, y, face, false);
        }
        if (grok_wink) {
            if (left_open && GrokGlyphAlphaAt(x, y, grok_pose.left_x, grok_pose.left_y, kGrokEyeGlyphAlpha,
                                              grok_pose.left_scale, grok_pose.left_scale_y, grok_pose.left_rot) != 0) {
                const uint8_t level = GrokGlyphAlphaAt(x, y, grok_pose.left_x, grok_pose.left_y, kGrokEyeGlyphAlpha,
                                                       grok_pose.left_scale, grok_pose.left_scale_y, grok_pose.left_rot);
                const uint32_t gray = level;
                return Rgb888ToPanel565((gray << 16) | (gray << 8) | gray);
            }
            if (right_open && GrokGlyphAlphaAt(x, y, grok_pose.right_x, grok_pose.right_y, kGrokEyeGlyphAlpha,
                                               grok_pose.right_scale, grok_pose.right_scale_y, grok_pose.right_rot) != 0) {
                const uint8_t level = GrokGlyphAlphaAt(x, y, grok_pose.right_x, grok_pose.right_y, kGrokEyeGlyphAlpha,
                                                       grok_pose.right_scale, grok_pose.right_scale_y, grok_pose.right_rot);
                const uint32_t gray = level;
                return Rgb888ToPanel565((gray << 16) | (gray << 8) | gray);
            }
            if (left_open && x < 120) {
                return Rgb888ToPanel565(0x000000);
            }
            if (right_open && x >= 120) {
                return Rgb888ToPanel565(0x000000);
            }
            if (!left_open && x < 120) {
                return PaintGrokClosedWinkPixel(src, x, y, face);
            }
            if (!right_open && x >= 120) {
                return PaintGrokClosedWinkPixel(src, x, y, face);
            }
            return GrokPuppyPixel(src, x, y, face, false);
        }
        return GrokPuppyPixel(src, x, y, face, true);
    }
    if (face.eyes == EyeStyle::Standard || follow_eaf) {
        if (gemi_keep != nullptr && y * 240 + x >= 0 && gemi_keep[y * 240 + x] != 0) {
            return RecolorAccessoryPixel(src, face);
        }
        const bool source_eye = BotEyeHideContains(x, y) && FacePixelDrawn(src) && FacePixelEyeTone(src);
        const bool orig_eye_box =
            face.eyes == EyeStyle::Standard && OriginalEyeBoxContains(geom, x, y, 6);
        if (!source_eye && !orig_eye_box && FaceColorOrWhiteAccessory(src, x, y)) {
            return RecolorAccessoryPixel(src, face);
        }
        const bool left_side = x < 120;
        const bool side_open = left_side ? left_open : right_open;
        if (face_wink && source_eye && !side_open) {
            return Rgb888ToPanel565(face.foreground);
        }
        const int cx = left_side ? kFaceEyeLeftX : kFaceEyeRightX;
        const int cy = kFaceEyeY + gemi_pose.eye_dy;
        const int scale = 100;
        if (mood == FaceMood::Happy || mood == FaceMood::Kiss) {
            if (BotHappyArc(x, y, cx, cy, scale)) {
                return Rgb888ToPanel565(face.foreground);
            }
        } else if (mood == FaceMood::Sleepy) {
            if (side_open && PillEyeAt(x, y, cx, cy, scale, true)) {
                return Rgb888ToPanel565(face.foreground);
            }
        } else if (mood == FaceMood::Shy) {
            if (side_open && PillEyeAt(x, y, cx, cy, scale, false, true)) {
                return Rgb888ToPanel565(face.foreground);
            }
        } else if (side_open && PillEyeAt(x, y, cx, cy, scale, false, false, gemi_pose.crying_pill)) {
            const bool cut = mood == FaceMood::Sad || mood == FaceMood::Angry;
            int lid = cy - 40;
            if (mood == FaceMood::Sad) {
                lid = BotSadLidY(x, cx, left_side, cy);
            } else if (mood == FaceMood::Angry) {
                lid = BotAngryLidY(x, cx, left_side, cy);
            }
            const bool short_eye = mood == FaceMood::Sad || mood == FaceMood::Angry;
            const int bottom = gemi_pose.pill_bottom > 0 ? gemi_pose.pill_bottom : cy + 22;
            if ((!cut || y >= lid) && (!short_eye || y <= bottom)) {
                return Rgb888ToPanel565(face.foreground);
            }
        }
        return Rgb888ToPanel565(FaceBackgroundRgb(y, height, face));
    }
    if (face.eyes == EyeStyle::Starburst &&
        (mood == FaceMood::Happy || mood == FaceMood::Kiss || mood == FaceMood::Sleepy)) {
        if (GemiGlassPixel(src) || CoolLensStripe(src)) {
            return src;
        }
        if (FacePixelDrawn(src) && !FacePixelEyeTone(src)) {
            return src;
        }
        if (FacePixelDrawn(src) && FacePixelEyeTone(src) && PanelPixelLuma(src) >= 280) {
            return Rgb888ToPanel565(0xFFFFFF);
        }
        return Rgb888ToPanel565(FaceBackgroundRgb(y, height, face));
    }
    if (gemi_keep != nullptr && (face.eyes == EyeStyle::Anime || face.eyes == EyeStyle::Starburst) &&
        gemi_keep[y * 240 + x] != 0) {
        return RecolorAccessoryPixel(src, face);
    }
    const bool source_eye = (face.eyes == EyeStyle::Anime || face.eyes == EyeStyle::Starburst) &&
                            GemiSourceEyePixel(src, x, y);
    if (face_wink && source_eye && ((x < 120 && !left_open) || (x >= 120 && !right_open))) {
        return Rgb888ToPanel565(face.foreground);
    }
    if (!source_eye && FaceAccessoryPixel(src, x, y)) {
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
    if (CustomEyeRgb(x, y, face, mood, left_open, right_open, &eye, gemi_pose, geom, face_wink)) {
        return Rgb888ToPanel565(eye);
    }
    return Rgb888ToPanel565(FaceBackgroundRgb(y, height, face));
}

inline bool OrangeStarPixel(uint16_t pixel) {
    int r = 0;
    int g = 0;
    int b = 0;
    PanelPixelRgb(pixel, &r, &g, &b);
    return r >= 180 && g >= 70 && g <= 190 && b <= 90 && r > g;
}

inline bool TearPixel(uint16_t pixel) {
    int r = 0;
    int g = 0;
    int b = 0;
    PanelPixelRgb(pixel, &r, &g, &b);
    return b >= 140 && b > r + 30 && g >= 80;
}

inline void EnlargeGemiSurpriseStars(const uint16_t* src, uint16_t* dst, int width, int height, const SpeakerFace& face,
                                    FaceMood mood, const GemiEyePose& pose) {
    if (src == nullptr || dst == nullptr || face.eyes != EyeStyle::Anime || width <= 0 || height <= 0) {
        return;
    }
    int count[2] = {0, 0};
    int sum_x[2] = {0, 0};
    int sum_y[2] = {0, 0};
    for (int y = 0; y < height; ++y) {
        for (int x = 0; x < width; ++x) {
            if (!OrangeStarPixel(src[y * width + x])) {
                continue;
            }
            const int side = x < 120 ? 0 : 1;
            count[side] += 1;
            sum_x[side] += x;
            sum_y[side] += y;
        }
    }
    if (count[0] < 20 && count[1] < 20) {
        return;
    }
    for (int y = 0; y < height; ++y) {
        for (int x = 0; x < width; ++x) {
            if (OrangeStarPixel(dst[y * width + x])) {
                uint32_t eye = 0;
                if (CustomEyeRgb(x, y, face, mood, true, true, &eye, pose)) {
                    dst[y * width + x] = Rgb888ToPanel565(eye);
                } else {
                    dst[y * width + x] = Rgb888ToPanel565(FaceBackgroundRgb(y, height, face));
                }
            }
        }
    }
    const uint16_t orange = Rgb888ToPanel565(0xFF7A1A);
    for (int side = 0; side < 2; ++side) {
        if (count[side] < 20) {
            continue;
        }
        const int cx = sum_x[side] / count[side];
        const int cy = sum_y[side] / count[side];
        for (int y = cy - 36; y <= cy + 36; ++y) {
            for (int x = cx - 28; x <= cx + 28; ++x) {
                if (x < 0 || y < 0 || x >= width || y >= height) {
                    continue;
                }
                const int dx = x - cx;
                const int dy = y - cy;
                const int adx = dx < 0 ? -dx : dx;
                const int ady = dy < 0 ? -dy : dy;
                const bool vertical = adx * 3 + ady <= 26;
                const bool horizontal = adx + ady * 3 <= 32;
                if (vertical || horizontal) {
                    dst[y * width + x] = orange;
                }
            }
        }
    }
}

inline void SeatGemiCryingTears(uint16_t* dst, int width, int height, const SpeakerFace& face, const GemiEyePose& pose) {
    if (dst == nullptr || face.eyes != EyeStyle::Anime) {
        return;
    }
    const int centers[2] = {kGemiEyeLeftX, kGemiEyeRightX};
    const int cy = kGemiEyeY + pose.eye_dy;
    for (int y = 0; y < height; ++y) {
        for (int x = 0; x < width; ++x) {
            if (!TearPixel(dst[y * width + x])) {
                continue;
            }
            for (int side = 0; side < 2; ++side) {
                if (!InOval(x, y, centers[side], cy, kAnimeEyeRx, kAnimeEyeRy)) {
                    continue;
                }
                if (y >= cy + 42) {
                    continue;
                }
                uint32_t eye = 0;
                if (AnimeLidEyeRgb(x, y, centers[side], cy, SadLidY(x, centers[side], side == 0, cy), &eye)) {
                    dst[y * width + x] = Rgb888ToPanel565(eye);
                }
            }
        }
    }
}

inline void SeatNemoCryingTears(uint16_t* dst, int width, int height, const SpeakerFace& face, int eye_dy) {
    if (dst == nullptr || face.eyes != EyeStyle::Standard) {
        return;
    }
    const int centers[2] = {kFaceEyeLeftX, kFaceEyeRightX};
    const int cy = kFaceEyeY + eye_dy;
    const uint16_t white = Rgb888ToPanel565(face.foreground);
    const uint16_t tear = Rgb888ToPanel565(0x39BEFF);
    for (int y = 0; y < height; ++y) {
        for (int x = 0; x < width; ++x) {
            for (int side = 0; side < 2; ++side) {
                if (!PillEyeAt(x, y, centers[side], cy, 100, false, false, true)) {
                    continue;
                }
                int bottom = y;
                while (bottom + 1 < height && PillEyeAt(x, bottom + 1, centers[side], cy, 100, false, false, true)) {
                    bottom += 1;
                }
                dst[y * width + x] = y >= bottom - 2 ? tear : white;
            }
        }
    }
}

inline void PaintNemoConfusedMark(uint16_t* dst, int width, int height) {
    if (dst == nullptr) {
        return;
    }
    const uint16_t white = Rgb888ToPanel565(0xFFFFFF);
    const uint16_t teal = Rgb888ToPanel565(0x12BFA8);
    for (int y = 18; y <= 78 && y < height; ++y) {
        for (int x = 52; x <= 108 && x < width; ++x) {
            int r = 0;
            int g = 0;
            int b = 0;
            PanelPixelRgb(dst[y * width + x], &r, &g, &b);
            if (r > 180 && g > 180 && b > 180) {
                dst[y * width + x] = teal;
            }
        }
    }
    for (int y = 18; y <= 78 && y < height; ++y) {
        for (int x = 52; x <= 108 && x < width; ++x) {
            const bool hook = NearSegment(x, y, 66, 38, 76, 28, 4) || NearSegment(x, y, 76, 28, 92, 32, 4) ||
                              NearSegment(x, y, 92, 32, 88, 46, 4) || NearSegment(x, y, 88, 46, 76, 54, 4);
            const bool stem = NearSegment(x, y, 76, 54, 76, 62, 4);
            const bool dot = InCircle(x, y, 76, 72, 4);
            if (hook || stem || dot) {
                dst[y * width + x] = white;
            }
        }
    }
}

inline void PaintNemoSleepyZ(uint16_t* dst, int width, int height) {
    if (dst == nullptr) {
        return;
    }
    const uint16_t ink = Rgb888ToPanel565(0xFFFFFF);
    // v4 sleepy z, rows 73..85, columns 206..224.
    static const char* const kRows[] = {
        "............##.....",
        "...........####....",
        "..........#####....",
        "........#######....",
        ".......####.###....",
        ".......###..###....",
        "............###....",
        "............###..##",
        "............##.####",
        "............######.",
        "............#####..",
        "............###....",
        ".............#.....",
    };
    for (int row = 0; row < 13; ++row) {
        const int y = 73 + row;
        if (y >= height) {
            break;
        }
        for (int col = 0; col < 19; ++col) {
            const int x = 206 + col;
            if (x < width && kRows[row][col] == '#') {
                dst[y * width + x] = ink;
            }
        }
    }
}

inline void PaintNemoThinBlush(uint16_t* dst, int width, int height, const SpeakerFace& face) {
    if (dst == nullptr) {
        return;
    }
    const uint16_t blush = Rgb888ToPanel565(0x841C29);
    for (int y = 140; y <= 168 && y < height; ++y) {
        for (int x = 36; x <= 204 && x < width; ++x) {
            int r = 0;
            int g = 0;
            int b = 0;
            PanelPixelRgb(dst[y * width + x], &r, &g, &b);
            if (r >= 112 && r > g + 30 && r > b + 20) {
                dst[y * width + x] = Rgb888ToPanel565(FaceBackgroundRgb(y, height, face));
            }
        }
    }
    for (int y = 150; y <= 158 && y < height; ++y) {
        for (int x = 46; x <= 72 && x < width; ++x) {
            if (NearSegment(x, y, 50, 154, 68, 155, 1)) {
                dst[y * width + x] = blush;
            }
        }
        for (int x = 164; x <= 194 && x < width; ++x) {
            if (NearSegment(x, y, 168, 155, 190, 154, 1)) {
                dst[y * width + x] = blush;
            }
        }
    }
}

inline void CleanGrokLooseWhite(uint16_t* dst, int width, int height, const GrokHappyPose& pose, const char* emotion) {
    if (dst == nullptr || emotion == nullptr) {
        return;
    }
    const bool listen = std::strcmp(emotion, "listen") == 0;
    const bool sad = std::strcmp(emotion, "sad") == 0 || std::strcmp(emotion, "crying") == 0;
    if (!listen && !sad) {
        return;
    }
    const uint16_t black = Rgb888ToPanel565(0x000000);
    for (int y = 0; y < height; ++y) {
        for (int x = 0; x < width; ++x) {
            if (listen && x >= 180) {
                continue;
            }
            if (sad && std::strcmp(emotion, "crying") == 0 && y >= 148) {
                continue;
            }
            const bool shelf = sad && x >= 60 && x <= 96 && y >= 84 && y <= 104;
            if (sad && !shelf && (x < 60 || x > 110 || y < 70 || y > 112)) {
                continue;
            }
            if (PanelPixelLuma(dst[y * width + x]) < 280) {
                continue;
            }
            if (PaintGrokLogoPixel(x, y, pose) != black) {
                continue;
            }
            dst[y * width + x] = black;
        }
    }
}

inline void LockGrokHappyV4(GrokHappyPose* pose, const char* emotion) {
    if (pose == nullptr || emotion == nullptr || !GrokShowsHappyEyes(emotion) ||
        std::strcmp(emotion, "confident") == 0) {
        return;
    }
    const int y = std::strcmp(emotion, "laughing") == 0 ? kGrokEyeGlyphY - 5 : kGrokEyeGlyphY - 13;
    pose->left_y = y;
    pose->right_y = y;
}

inline void PaintListenRightEye(uint16_t* dst, int width, int height, const SpeakerFace& face);
inline void RaiseConfusedLeftMarks(const uint16_t* src, uint16_t* dst, int width, int height, const SpeakerFace& face,
                                  const char* emotion, const uint8_t* keep, const FaceEyeGeom& geom);
inline void CleanTintedFaceResiduals(uint16_t* dst, int width, int height, const SpeakerFace& face, bool keep_tears);

inline bool ClaudeKeepsOriginalEyes(const char* emotion) {
    if (emotion == nullptr) {
        return false;
    }
    return std::strcmp(emotion, "happy") == 0 || std::strcmp(emotion, "laughing") == 0 ||
           std::strcmp(emotion, "confident") == 0 || std::strcmp(emotion, "delicious") == 0 ||
           std::strcmp(emotion, "kiss") == 0 || std::strcmp(emotion, "relaxed") == 0 ||
           std::strcmp(emotion, "sleepy") == 0 || std::strcmp(emotion, "cool") == 0;
}

struct ClaudeEyePose {
    int left_cx10 = 800;
    int left_cy10 = 1200;
    int left_scale = 1000;
    int right_cx10 = 1600;
    int right_cy10 = 1200;
    int right_scale = 1000;
    int left_m = 0;
    int left_c = 0;
    int right_m = 0;
    int right_c = 0;
    int left_cut_y10 = 0;
    int right_cut_y10 = 0;
};

inline ClaudeEyePose ClaudeEyePoseFor(const char* emotion) {
    ClaudeEyePose pose;
    if (emotion == nullptr) {
        return pose;
    }
    if (std::strcmp(emotion, "sad") == 0) {
        pose.left_cy10 = 1270;
        pose.left_scale = 886;
        pose.left_m = -2435;
        pose.left_c = 125800;
        pose.right_cy10 = 1265;
        pose.right_scale = 892;
        pose.right_m = 2871;
        pose.right_c = 60290;
    } else if (std::strcmp(emotion, "angry") == 0) {
        pose.left_cy10 = 1290;
        pose.left_scale = 927;
        pose.left_m = 2434;
        pose.left_c = 87560;
        pose.right_cx10 = 1620;
        pose.right_cy10 = 1285;
        pose.right_scale = 933;
        pose.right_m = -2460;
        pose.right_c = 146040;
    } else if (std::strcmp(emotion, "surprised") == 0) {
        pose.left_cx10 = 795;
        pose.left_cy10 = 1185;
        pose.left_scale = 1013;
        pose.right_cy10 = 1195;
        pose.right_scale = 1006;
    } else if (std::strcmp(emotion, "thinking") == 0) {
        pose.left_cy10 = 1010;
        pose.right_cy10 = 1010;
    } else if (std::strcmp(emotion, "loving") == 0) {
        pose.left_cx10 = 805;
        pose.left_cy10 = 1190;
        pose.left_scale = 1033;
        pose.right_cx10 = 1610;
        pose.right_cy10 = 1185;
        pose.right_scale = 1033;
    } else if (std::strcmp(emotion, "crying") == 0) {
        pose.left_cy10 = 1225;
        pose.left_scale = 829;
        pose.left_m = -2571;
        pose.left_c = 128030;
        pose.right_cy10 = 1210;
        pose.right_scale = 848;
        pose.right_m = 3009;
        pose.right_c = 56510;
    } else if (std::strcmp(emotion, "listen") == 0) {
        pose.left_cx10 = 690;
        pose.left_cy10 = 1275;
        pose.left_scale = 1033;
        pose.right_cx10 = 1505;
        pose.right_scale = 1165;
    } else if (std::strcmp(emotion, "confused") == 0) {
        pose.left_cx10 = 935;
        pose.left_cy10 = 1065;
        pose.left_scale = 1265;
        pose.right_cy10 = 1170;
    } else if (std::strcmp(emotion, "embarrassed") == 0) {
        pose.left_cy10 = 1325;
        pose.left_scale = 867;
        pose.left_cut_y10 = 1097;
        pose.right_cy10 = 1360;
        pose.right_scale = 823;
        pose.right_cut_y10 = 1121;
    } else if (std::strcmp(emotion, "shocked") == 0) {
        pose.left_cx10 = 765;
        pose.left_cy10 = 1075;
        pose.left_scale = 1093;
        pose.right_cx10 = 1655;
        pose.right_cy10 = 1070;
        pose.right_scale = 1099;
    } else if (std::strcmp(emotion, "silly") == 0) {
        pose.left_cx10 = 785;
        pose.left_cy10 = 1215;
        pose.left_scale = 948;
        pose.right_cx10 = 1620;
        pose.right_cy10 = 1175;
        pose.right_scale = 1059;
    }
    return pose;
}

inline bool ClaudeLidKeeps(int x, int y, int m, int c, int cut_y10) {
    if (cut_y10 > 0) {
        return y * 10 >= cut_y10;
    }
    if (m == 0 && c == 0) {
        return true;
    }
    return y * 1000 >= (m * x) / 10 + c;
}

inline bool NearSegment10(int px, int py, int x0, int y0, int x1, int y1, int radius) {
    return NearSegment(px, py, x0, y0, x1, y1, radius);
}

inline bool ClaudeStarburstAt(int x, int y, int cx10, int cy10, int scale1000, uint32_t* rgb) {
    static constexpr int kCos[11] = {256, 215, 105, -39, -170, -247, -247, -170, -39, 105, 215};
    static constexpr int kSin[11] = {0, 139, 233, 253, 191, 68, -68, -191, -253, -233, -139};
    if (scale1000 <= 0) {
        scale1000 = 1000;
    }
    const int px = x * 10 + 5;
    const int py = y * 10 + 5;
    const int reach10 = 34 * 10 * scale1000 / 1000;
    const int core10 = 10 * 10 * scale1000 / 1000;
    const int dx = px - cx10;
    const int dy = py - cy10;
    if (dx * dx + dy * dy <= core10 * core10) {
        *rgb = 0xFFFFFF;
        return true;
    }
    int thick10 = 4 * 10 * scale1000 / 1000;
    if (thick10 < 30) {
        thick10 = 30;
    }
    const int cap10 = thick10;
    for (int i = 0; i < 11; ++i) {
        const int x1 = cx10 + kCos[i] * reach10 / 256;
        const int y1 = cy10 + kSin[i] * reach10 / 256;
        if (NearSegment10(px, py, cx10, cy10, x1, y1, thick10)) {
            *rgb = 0xFFFFFF;
            return true;
        }
        const int ddx = px - x1;
        const int ddy = py - y1;
        if (ddx * ddx + ddy * ddy <= cap10 * cap10) {
            *rgb = 0xFFFFFF;
            return true;
        }
    }
    return false;
}

inline bool ClaudeHeartPixel(uint16_t pixel) {
    int r = 0;
    int g = 0;
    int b = 0;
    PanelPixelRgb(pixel, &r, &g, &b);
    return r >= 180 && g <= 100 && b <= 120 && r > g + 40;
}

inline bool ClaudeKissHeartPixel(uint16_t pixel) {
    int r = 0;
    int g = 0;
    int b = 0;
    PanelPixelRgb(pixel, &r, &g, &b);
    return r >= 60 && g < 90 && b < 100 && r > g + 20 && r > b + 15;
}

inline bool ClaudeTearPixel(uint16_t pixel) {
    int r = 0;
    int g = 0;
    int b = 0;
    PanelPixelRgb(pixel, &r, &g, &b);
    return b >= 100 && b > r + 20 && b > g;
}

inline bool ClaudeDarkMouthPixel(uint16_t pixel) {
    int r = 0;
    int g = 0;
    int b = 0;
    PanelPixelRgb(pixel, &r, &g, &b);
    return r >= 40 && r > g + 16 && r > b + 8 && g < 90 && b < 90;
}

inline uint16_t ClaudeOriginalPixel(uint16_t src, int y, int height, const SpeakerFace& face) {
    if (GemiGlassPixel(src) || CoolLensStripe(src)) {
        return src;
    }
    if (FacePixelDrawn(src) && !FacePixelEyeTone(src)) {
        return src;
    }
    if (FacePixelDrawn(src) && FacePixelEyeTone(src) && PanelPixelLuma(src) >= 280) {
        return Rgb888ToPanel565(0xFFFFFF);
    }
    return Rgb888ToPanel565(FaceBackgroundRgb(y, height, face));
}

inline void RecolorClaudeFrame(const uint16_t* src, uint16_t* dst, int width, int height, const SpeakerFace& face,
                               bool left_open, bool right_open, const char* emotion, uint8_t* keep, int* stack,
                               int stack_cap) {
    if (src == nullptr || dst == nullptr || width <= 0 || height <= 0) {
        return;
    }
    if (keep != nullptr && stack != nullptr && stack_cap > 0) {
        MarkGemiWhiteAccessories(src, width, height, keep, stack, stack_cap);
    }
    if (ClaudeKeepsOriginalEyes(emotion)) {
        for (int y = 0; y < height; ++y) {
            for (int x = 0; x < width; ++x) {
                dst[y * width + x] = ClaudeOriginalPixel(src[y * width + x], y, height, face);
            }
        }
        if (emotion != nullptr && std::strcmp(emotion, "kiss") == 0) {
            for (int y = 0; y < height; ++y) {
                for (int x = 0; x < width; ++x) {
                    const int i = y * width + x;
                    if (ClaudeKissHeartPixel(src[i])) {
                        dst[i] = src[i];
                    }
                }
            }
        }
        if (emotion != nullptr && std::strcmp(emotion, "sleepy") == 0) {
            for (int y = 0; y < 92 && y < height; ++y) {
                for (int x = 0; x < width; ++x) {
                    if (x > 36 && x < 200) {
                        continue;
                    }
                    if (PanelPixelLuma(src[y * width + x]) >= 80) {
                        dst[y * width + x] = Rgb888ToPanel565(0xFFFFFF);
                    }
                }
            }
        }
        CleanTintedFaceResiduals(dst, width, height, face, false);
        return;
    }

    const ClaudeEyePose pose = ClaudeEyePoseFor(emotion);
    const bool wink = FaceIsWinking(emotion);
    for (int y = 0; y < height; ++y) {
        for (int x = 0; x < width; ++x) {
            const int i = y * width + x;
            const uint16_t pixel = src[i];
            if (emotion != nullptr && std::strcmp(emotion, "crying") == 0 && ClaudeTearPixel(pixel)) {
                dst[i] = Rgb888ToPanel565(FaceBackgroundRgb(y, height, face));
                continue;
            }
            if (keep != nullptr && keep[i] != 0) {
                dst[i] = RecolorAccessoryPixel(pixel, face);
                continue;
            }
            if (FacePixelDrawn(pixel) && !FacePixelEyeTone(pixel)) {
                dst[i] = pixel;
                continue;
            }
            dst[i] = Rgb888ToPanel565(FaceBackgroundRgb(y, height, face));
        }
    }

    for (int y = 0; y < height; ++y) {
        for (int x = 0; x < width; ++x) {
            uint32_t eye = 0;
            bool hit = false;
            if (x < 120) {
                if ((left_open || wink) &&
                    ClaudeStarburstAt(x, y, pose.left_cx10, pose.left_cy10, pose.left_scale, &eye) &&
                    ClaudeLidKeeps(x, y, pose.left_m, pose.left_c, pose.left_cut_y10)) {
                    hit = true;
                }
            } else if (!wink && right_open &&
                       ClaudeStarburstAt(x, y, pose.right_cx10, pose.right_cy10, pose.right_scale, &eye) &&
                       ClaudeLidKeeps(x, y, pose.right_m, pose.right_c, pose.right_cut_y10)) {
                hit = true;
            }
            if (hit) {
                dst[y * width + x] = Rgb888ToPanel565(eye);
            }
        }
    }

    if (emotion != nullptr && (std::strcmp(emotion, "surprised") == 0 || std::strcmp(emotion, "loving") == 0)) {
        const bool stars = std::strcmp(emotion, "surprised") == 0;
        for (int side = 0; side < 2; ++side) {
            int count = 0;
            int sum_x = 0;
            int sum_y = 0;
            for (int y = 0; y < height; ++y) {
                for (int x = side == 0 ? 0 : 120; x < (side == 0 ? 120 : width); ++x) {
                    const uint16_t pixel = src[y * width + x];
                    if (stars ? OrangeStarPixel(pixel) : ClaudeHeartPixel(pixel)) {
                        count += 1;
                        sum_x += x;
                        sum_y += y;
                    }
                }
            }
            if (count < 8) {
                continue;
            }
            const int src_cx = sum_x / count;
            const int src_cy = sum_y / count;
            const int dst_cx = (side == 0 ? pose.left_cx10 : pose.right_cx10) / 10;
            const int dst_cy = (side == 0 ? pose.left_cy10 : pose.right_cy10) / 10;
            for (int y = 0; y < height; ++y) {
                for (int x = side == 0 ? 0 : 120; x < (side == 0 ? 120 : width); ++x) {
                    const uint16_t pixel = src[y * width + x];
                    if (!(stars ? OrangeStarPixel(pixel) : ClaudeHeartPixel(pixel))) {
                        continue;
                    }
                    const int nx = x - src_cx + dst_cx;
                    const int ny = y - src_cy + dst_cy;
                    if (nx < 0 || ny < 0 || nx >= width || ny >= height) {
                        continue;
                    }
                    dst[ny * width + nx] = pixel;
                }
            }
        }
    }

    if (emotion != nullptr && std::strcmp(emotion, "confused") == 0) {
        int mark_bottom = -1;
        int mark_top = height;
        for (int y = 0; y < 96 && y < height; ++y) {
            for (int x = 0; x < width; ++x) {
                const bool mark = (keep != nullptr && keep[y * width + x] != 0) ||
                                  (y <= 69 && FacePixelDrawn(src[y * width + x]) && FacePixelEyeTone(src[y * width + x]) &&
                                   PanelPixelLuma(src[y * width + x]) >= 280);
                if (!mark) {
                    continue;
                }
                if (y > mark_bottom) {
                    mark_bottom = y;
                }
                if (y < mark_top) {
                    mark_top = y;
                }
            }
        }
        int star_top = height;
        for (int y = 0; y < height; ++y) {
            for (int x = 0; x < width; ++x) {
                uint32_t eye = 0;
                if (ClaudeStarburstAt(x, y, pose.left_cx10, pose.left_cy10, pose.left_scale, &eye) ||
                    ClaudeStarburstAt(x, y, pose.right_cx10, pose.right_cy10, pose.right_scale, &eye)) {
                    if (y < star_top) {
                        star_top = y;
                    }
                }
            }
        }
        int shift = 0;
        if (mark_bottom >= 0 && mark_bottom + 8 >= star_top) {
            shift = mark_bottom + 8 - star_top;
        }
        if (mark_top - shift < 2) {
            shift = mark_top - 2;
        }
        if (shift < 0) {
            shift = 0;
        }
        for (int y = 0; y < 96 && y < height; ++y) {
            for (int x = 0; x < width; ++x) {
                const int i = y * width + x;
                const bool mark = (keep != nullptr && keep[i] != 0) ||
                                  (y <= 69 && FacePixelDrawn(src[i]) && FacePixelEyeTone(src[i]) &&
                                   PanelPixelLuma(src[i]) >= 280);
                if (!mark) {
                    continue;
                }
                dst[i] = Rgb888ToPanel565(FaceBackgroundRgb(y, height, face));
            }
        }
        for (int y = 0; y < 96 && y < height; ++y) {
            for (int x = 0; x < width; ++x) {
                const int i = y * width + x;
                const bool mark = (keep != nullptr && keep[i] != 0) ||
                                  (y <= 69 && FacePixelDrawn(src[i]) && FacePixelEyeTone(src[i]) &&
                                   PanelPixelLuma(src[i]) >= 280);
                if (!mark) {
                    continue;
                }
                const int ny = y - shift;
                if (ny < 0) {
                    continue;
                }
                dst[ny * width + x] = Rgb888ToPanel565(0xFFFFFF);
            }
        }
    }

    if (emotion != nullptr && std::strcmp(emotion, "listen") == 0 && keep != nullptr && stack != nullptr &&
        stack_cap > 0) {
        for (int i = 0; i < width * height; ++i) {
            keep[i] = 0;
        }
        int stack_n = 0;
        for (int y = 0; y < 100 && y < height; ++y) {
            for (int x = 205; x < width; ++x) {
                if (PanelPixelLuma(src[y * width + x]) < 180 || keep[y * width + x] != 0) {
                    continue;
                }
                keep[y * width + x] = 1;
                if (stack_n < stack_cap) {
                    stack[stack_n++] = y * width + x;
                }
            }
        }
        while (stack_n > 0) {
            const int i = stack[--stack_n];
            const int x = i % width;
            const int y = i / width;
            for (int dy = -1; dy <= 1; ++dy) {
                for (int dx = -1; dx <= 1; ++dx) {
                    const int nx = x + dx;
                    const int ny = y + dy;
                    if (nx < 190 || ny < 0 || nx >= width || ny >= height) {
                        continue;
                    }
                    const int ni = ny * width + nx;
                    if (keep[ni] != 0 || PanelPixelLuma(src[ni]) < 180) {
                        continue;
                    }
                    keep[ni] = 1;
                    if (stack_n < stack_cap) {
                        stack[stack_n++] = ni;
                    }
                }
            }
        }
        for (int y = 0; y < height; ++y) {
            for (int x = 186; x < width; ++x) {
                bool near_ear = keep[y * width + x] != 0;
                for (int dy = -2; dy <= 2 && !near_ear; ++dy) {
                    for (int dx = -2; dx <= 2 && !near_ear; ++dx) {
                        const int nx = x + dx;
                        const int ny = y + dy;
                        if (nx < 0 || ny < 0 || nx >= width || ny >= height) {
                            continue;
                        }
                        if (keep[ny * width + nx] != 0) {
                            near_ear = true;
                        }
                    }
                }
                if (near_ear) {
                    dst[y * width + x] = Rgb888ToPanel565(FaceBackgroundRgb(y, height, face));
                }
            }
        }
        for (int y = 0; y < height; ++y) {
            for (int x = 0; x < width; ++x) {
                if (keep[y * width + x] != 0) {
                    dst[y * width + x] = Rgb888ToPanel565(0xFFFFFF);
                }
            }
        }
        for (int y = 0; y < height; ++y) {
            for (int x = 0; x < width; ++x) {
                const int i = y * width + x;
                if (keep[i] != 0) {
                    continue;
                }
                uint32_t eye = 0;
                const bool star =
                    ((left_open || wink) &&
                     ClaudeStarburstAt(x, y, pose.left_cx10, pose.left_cy10, pose.left_scale, &eye)) ||
                    (right_open && ClaudeStarburstAt(x, y, pose.right_cx10, pose.right_cy10, pose.right_scale, &eye));
                if (star) {
                    continue;
                }
                const uint16_t pixel = src[i];
                if (FacePixelDrawn(pixel) && FacePixelEyeTone(pixel) && PanelPixelLuma(pixel) >= 280) {
                    dst[i] = Rgb888ToPanel565(FaceBackgroundRgb(y, height, face));
                }
            }
        }
    }

    if (emotion != nullptr && std::strcmp(emotion, "angry") == 0) {
        for (int y = 140; y < 170 && y < height; ++y) {
            for (int x = 78; x < 162 && x < width; ++x) {
                if (ClaudeDarkMouthPixel(src[y * width + x])) {
                    dst[y * width + x] = src[y * width + x];
                }
            }
        }
    }

    if (emotion != nullptr && std::strcmp(emotion, "crying") == 0) {
        const int pool_top[2] = {151, 150};
        for (int side = 0; side < 2; ++side) {
            int min_y = height;
            for (int y = 0; y <= 155 && y < height; ++y) {
                int count = 0;
                for (int x = side == 0 ? 0 : 120; x < (side == 0 ? 120 : width); ++x) {
                    if (ClaudeTearPixel(src[y * width + x])) {
                        count += 1;
                    }
                }
                if (count >= 12) {
                    min_y = y;
                    break;
                }
            }
            int star_bottom = 0;
            for (int y = 0; y < height; ++y) {
                for (int x = side == 0 ? 0 : 120; x < (side == 0 ? 120 : width); ++x) {
                    uint32_t eye = 0;
                    const int cx10 = side == 0 ? pose.left_cx10 : pose.right_cx10;
                    const int cy10 = side == 0 ? pose.left_cy10 : pose.right_cy10;
                    const int scale = side == 0 ? pose.left_scale : pose.right_scale;
                    if (ClaudeStarburstAt(x, y, cx10, cy10, scale, &eye) &&
                        ClaudeLidKeeps(x, y, side == 0 ? pose.left_m : pose.right_m,
                                       side == 0 ? pose.left_c : pose.right_c,
                                       side == 0 ? pose.left_cut_y10 : pose.right_cut_y10) &&
                        y > star_bottom) {
                        star_bottom = y;
                    }
                }
            }
            int seat = pool_top[side];
            if (star_bottom + 1 > seat) {
                seat = star_bottom + 1;
            }
            const int shift = min_y < height ? seat - min_y : 0;
            for (int y = 0; y < height; ++y) {
                for (int x = side == 0 ? 0 : 120; x < (side == 0 ? 120 : width); ++x) {
                    if (!ClaudeTearPixel(src[y * width + x])) {
                        continue;
                    }
                    int ny = y;
                    if (y <= 155) {
                        ny = y + shift;
                    }
                    if (ny < seat || ny >= height) {
                        continue;
                    }
                    uint32_t eye = 0;
                    const int cx10 = side == 0 ? pose.left_cx10 : pose.right_cx10;
                    const int cy10 = side == 0 ? pose.left_cy10 : pose.right_cy10;
                    const int scale = side == 0 ? pose.left_scale : pose.right_scale;
                    if (y <= 155 && ClaudeStarburstAt(x, ny, cx10, cy10, scale, &eye) &&
                        ClaudeLidKeeps(x, ny, side == 0 ? pose.left_m : pose.right_m,
                                       side == 0 ? pose.left_c : pose.right_c,
                                       side == 0 ? pose.left_cut_y10 : pose.right_cut_y10)) {
                        continue;
                    }
                    dst[ny * width + x] = src[y * width + x];
                }
            }
        }
    }

    if (wink) {
        const uint16_t white = Rgb888ToPanel565(0xFFFFFF);
        for (int y = 112; y <= 126 && y < height; ++y) {
            for (int x = 128; x < 210 && x < width; ++x) {
                if (NearSegment(x, y, 134, 119, 203, 119, 3) || InCircle(x, y, 134, 119, 3) ||
                    InCircle(x, y, 203, 119, 3)) {
                    dst[y * width + x] = white;
                }
            }
        }
    }

    CleanTintedFaceResiduals(dst, width, height, face, emotion != nullptr && std::strcmp(emotion, "crying") == 0);
}

inline void RecolorGemiFrame(const uint16_t* src, uint16_t* dst, int width, int height, const SpeakerFace& face,
                            FaceMood mood, bool left_open, bool right_open, uint8_t* keep, int* stack, int stack_cap,
                            const char* emotion = nullptr) {
    if (src == nullptr || dst == nullptr || width <= 0 || height <= 0) {
        return;
    }
    if (face.eyes == EyeStyle::Starburst) {
        RecolorClaudeFrame(src, dst, width, height, face, left_open, right_open, emotion, keep, stack, stack_cap);
        return;
    }
    MarkGemiWhiteAccessories(src, width, height, keep, stack, stack_cap);
    const bool hide_glass = face.eyes == EyeStyle::Anime && FrameHasGemiGlasses(src, width, height);
    GemiEyePose gemi_pose = GemiEyePoseFor(emotion);
    const FaceEyeGeom geom = hide_glass ? FaceEyeGeom{} : MeasureFaceEyes(src, width, height, 0, keep);
    const bool face_wink = FaceIsWinking(emotion);
    if (face_wink) {
        int left_bright = 0;
        int right_bright = 0;
        CountFaceEyeBright(src, width, height, &left_bright, &right_bright);
        DecideWinkEyes(left_bright, right_bright, &left_open, &right_open);
    }
    if (emotion != nullptr && std::strcmp(emotion, "confident") == 0 && face.eyes == EyeStyle::Anime) {
        GrokEyeArc left_arc;
        GrokEyeArc right_arc;
        MeasureGrokEyeArc(src, width, height, 0, true, &left_arc);
        MeasureGrokEyeArc(src, width, height, 0, false, &right_arc);
        ApplyConfidentGemiPose(&gemi_pose, left_arc, right_arc);
    }
    if (hide_glass && face.eyes == EyeStyle::Anime) {
        gemi_pose.left_scale = 55;
        gemi_pose.right_scale = 55;
    }
    for (int y = 0; y < height; ++y) {
        for (int x = 0; x < width; ++x) {
            const int i = y * width + x;
            dst[i] = RecolorFacePixel(src[i], x, y, height, face, PixelRect{}, PixelRect{}, mood, left_open, right_open,
                                      true, false, false, keep, hide_glass, false, false, GrokHappyPose{}, gemi_pose,
                                      geom, face_wink);
        }
    }
    ScaleGemiGlasses(src, dst, width, height, face, keep);
    if (emotion != nullptr && std::strcmp(emotion, "loving") == 0 && face.eyes == EyeStyle::Anime) {
        for (int side = 0; side < 2; ++side) {
            const int cx = side == 0 ? kGemiEyeLeftX : kGemiEyeRightX;
            const int cy = kGemiEyeY + gemi_pose.eye_dy;
            for (int y = 0; y < height; ++y) {
                for (int x = 0; x < width; ++x) {
                    if (!InOval(x, y, cx, cy, kAnimeEyeRx, kAnimeEyeRy)) {
                        continue;
                    }
                    if (HeartInPillAt(x, y, cx, cy, 140)) {
                        dst[y * width + x] = Rgb888ToPanel565(0xF93043);
                    }
                }
            }
        }
    }
    if (emotion != nullptr && face.eyes == EyeStyle::Anime &&
        (std::strcmp(emotion, "laughing") == 0 || std::strcmp(emotion, "delicious") == 0 ||
         std::strcmp(emotion, "relaxed") == 0 || std::strcmp(emotion, "kiss") == 0 ||
         std::strcmp(emotion, "silly") == 0 || std::strcmp(emotion, "embarrassed") == 0)) {
        const uint16_t blush = Rgb888ToPanel565(0xF0A0C0);
        for (int y = 0; y < height; ++y) {
            for (int x = 0; x < width; ++x) {
                if (LaughBlushAt(x, y)) {
                    dst[y * width + x] = blush;
                }
            }
        }
    }
    RaiseConfusedLeftMarks(src, dst, width, height, face, emotion, keep, geom);
    if (emotion != nullptr && std::strcmp(emotion, "surprised") == 0) {
        EnlargeGemiSurpriseStars(src, dst, width, height, face, mood, gemi_pose);
    }
    if (emotion != nullptr && std::strcmp(emotion, "crying") == 0) {
        SeatGemiCryingTears(dst, width, height, face, gemi_pose);
    }
    if (emotion != nullptr && std::strcmp(emotion, "listen") == 0) {
        PaintListenRightEye(dst, width, height, face);
    }
    CleanTintedFaceResiduals(dst, width, height, face, emotion != nullptr && std::strcmp(emotion, "crying") == 0);
}

inline void PaintListenRightEye(uint16_t* dst, int width, int height, const SpeakerFace& face) {
    if (dst == nullptr || width <= 0 || height <= 0) {
        return;
    }
    const int scale = face.eyes == EyeStyle::Starburst ? 118 : 116;
    for (int y = 0; y < height; ++y) {
        for (int x = 120; x < width; ++x) {
            uint32_t eye = 0;
            bool hit = false;
            if (face.eyes == EyeStyle::Starburst) {
                hit = StarburstOpenEyeRgb(x, y, kFaceEyeRightX, kFaceEyeY, false, &eye, scale);
            } else if (face.eyes == EyeStyle::Standard) {
                hit = PillEyeAt(x, y, kFaceEyeRightX, kFaceEyeY, scale);
                eye = face.foreground;
            }
            if (hit) {
                dst[y * width + x] = Rgb888ToPanel565(eye);
            }
        }
    }
}

inline void RaiseConfusedLeftMarks(const uint16_t* src, uint16_t* dst, int width, int height, const SpeakerFace& face,
                                  const char* emotion, const uint8_t* keep, const FaceEyeGeom& geom) {
    if (src == nullptr || dst == nullptr || keep == nullptr || emotion == nullptr ||
        std::strcmp(emotion, "confused") != 0 || width <= 0 || height <= 0) {
        return;
    }
    const int eye_top = geom.left.found ? geom.left.top : 70;
    int min_x = width;
    int max_x = 0;
    int min_y = height;
    int max_y = 0;
    int count = 0;
    for (int y = 0; y < height; ++y) {
        for (int x = 0; x < 120 && x < width; ++x) {
            if (keep[y * width + x] == 0) {
                continue;
            }
            count += 1;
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
    if (count >= 8 && max_y >= eye_top - 2) {
        int shift = max_y - (eye_top - 4);
        if (shift < 8) {
            shift = 8;
        }
        if (shift > 24) {
            shift = 24;
        }
        if (min_y - shift < 8) {
            shift = min_y - 8;
        }
        if (shift > 0) {
            for (int y = min_y; y <= max_y; ++y) {
                for (int x = min_x; x <= max_x; ++x) {
                    if (keep[y * width + x] == 0) {
                        continue;
                    }
                    dst[y * width + x] = Rgb888ToPanel565(FaceBackgroundRgb(y, height, face));
                }
            }
            for (int y = min_y; y <= max_y; ++y) {
                for (int x = min_x; x <= max_x; ++x) {
                    if (keep[y * width + x] == 0) {
                        continue;
                    }
                    const int ny = y - shift;
                    if (ny < 0) {
                        continue;
                    }
                    dst[ny * width + x] = RecolorAccessoryPixel(src[y * width + x], face);
                }
            }
        }
    }
    if (face.eyes != EyeStyle::Standard) {
        return;
    }
    const uint16_t white = Rgb888ToPanel565(0xFFFFFF);
    for (int y = 0; y < eye_top && y < height; ++y) {
        for (int x = 0; x < 100 && x < width; ++x) {
            if (!FacePixelDrawn(src[y * width + x]) || PanelPixelLuma(src[y * width + x]) < 280) {
                continue;
            }
            dst[y * width + x] = Rgb888ToPanel565(FaceBackgroundRgb(y, height, face));
            const int ny = y - 25;
            if (ny >= 0) {
                dst[ny * width + x] = white;
            }
        }
    }
}

inline void RecolorBotCoolFrame(const uint16_t* src, uint16_t* dst, int width, int height, const SpeakerFace& face,
                               const uint8_t* keep) {
    for (int y = 0; y < height; ++y) {
        for (int x = 0; x < width; ++x) {
            const int i = y * width + x;
            const uint16_t pixel = src[i];
            if (GemiGlassPixel(pixel)) {
                dst[i] = pixel;
                continue;
            }
            if (CoolLensStripe(pixel)) {
                dst[i] = pixel;
                continue;
            }
            if (keep != nullptr && keep[i] != 0) {
                dst[i] = RecolorAccessoryPixel(pixel, face);
                continue;
            }
            if (FaceColorOrWhiteAccessory(pixel, x, y) && !BotEyeHideContains(x, y)) {
                dst[i] = RecolorAccessoryPixel(pixel, face);
                continue;
            }
            if (FacePixelDrawn(pixel) && FacePixelEyeTone(pixel) && PanelPixelLuma(pixel) >= 500 &&
                x >= kGemiGlassX0 && x <= kGemiGlassX1 && y >= kGemiGlassY0 && y <= kGemiGlassY1) {
                dst[i] = Rgb888ToPanel565(face.foreground);
                continue;
            }
            dst[i] = Rgb888ToPanel565(FaceBackgroundRgb(y, height, face));
        }
    }
}

inline bool FaceBackgroundPixel(uint16_t pixel, int y, int height, const SpeakerFace& face) {
    return pixel == Rgb888ToPanel565(FaceBackgroundRgb(y, height, face));
}

inline bool OriginalFringePixel(uint16_t pixel) {
    int r = 0;
    int g = 0;
    int b = 0;
    PanelPixelRgb(pixel, &r, &g, &b);
    const int luma = r + g + b;
    return luma < 430 && r < 140 && g < 170 && b > r + 8 && b >= g - 8;
}

inline bool IsolatedFaceSpeck(const uint16_t* dst, int width, int height, int x, int y, const SpeakerFace& face) {
    if (FaceBackgroundPixel(dst[y * width + x], y, height, face)) {
        return false;
    }
    for (int dy = -1; dy <= 1; ++dy) {
        for (int dx = -1; dx <= 1; ++dx) {
            if (dx == 0 && dy == 0) {
                continue;
            }
            const int nx = x + dx;
            const int ny = y + dy;
            if (nx < 0 || ny < 0 || nx >= width || ny >= height) {
                continue;
            }
            if (!FaceBackgroundPixel(dst[ny * width + nx], ny, height, face)) {
                return false;
            }
        }
    }
    return true;
}

inline bool BotDesignedEyeAt(int x, int y, FaceMood mood, bool left_open, bool right_open, int eye_dy, bool crying_pill) {
    const bool left_side = x < 120;
    const bool side_open = left_side ? left_open : right_open;
    const int cx = left_side ? kFaceEyeLeftX : kFaceEyeRightX;
    const int cy = kFaceEyeY + eye_dy;
    if (mood == FaceMood::Happy || mood == FaceMood::Kiss) {
        return BotHappyArc(x, y, cx, cy, 100);
    }
    if (!side_open) {
        return false;
    }
    if (mood == FaceMood::Sleepy) {
        return PillEyeAt(x, y, cx, cy, 100, true);
    }
    if (mood == FaceMood::Shy) {
        return PillEyeAt(x, y, cx, cy, 100, false, true);
    }
    if (!PillEyeAt(x, y, cx, cy, 100, false, false, crying_pill)) {
        return false;
    }
    const bool cut = mood == FaceMood::Sad || mood == FaceMood::Angry;
    int lid = cy - 40;
    if (mood == FaceMood::Sad) {
        lid = BotSadLidY(x, cx, left_side, cy);
    } else if (mood == FaceMood::Angry) {
        lid = BotAngryLidY(x, cx, left_side, cy);
    }
    const bool short_eye = mood == FaceMood::Sad || mood == FaceMood::Angry;
    const int bottom = cy + 22;
    return (!cut || y >= lid) && (!short_eye || y <= bottom);
}

inline void CleanBotFaceResiduals(uint16_t* dst, int width, int height, const SpeakerFace& face, FaceMood mood,
                                 bool left_open, bool right_open, const char* emotion, int eye_dy, bool crying_pill) {
    if (dst == nullptr || width <= 0 || height <= 0 || face.eyes != EyeStyle::Standard) {
        return;
    }
    const bool loving = emotion != nullptr && std::strcmp(emotion, "loving") == 0;
    const bool crying = emotion != nullptr && std::strcmp(emotion, "crying") == 0;
    const bool nemo = face.background == 0x12BFA8;
    const uint16_t white = Rgb888ToPanel565(face.foreground);
    const uint16_t heart = Rgb888ToPanel565(0xF93043);
    const uint16_t tear = Rgb888ToPanel565(0x39BEFF);
    for (int y = 0; y < height; ++y) {
        for (int x = 0; x < width; ++x) {
            const int i = y * width + x;
            const bool crying_eye = crying && nemo && (left_open || right_open) &&
                                    (PillEyeAt(x, y, kFaceEyeLeftX, kFaceEyeY + eye_dy, 100, false, false, true) ||
                                     PillEyeAt(x, y, kFaceEyeRightX, kFaceEyeY + eye_dy, 100, false, false, true));
            if (crying_eye || BotDesignedEyeAt(x, y, mood, left_open, right_open, eye_dy, crying_pill)) {
                if (loving) {
                    const int cx = x < 120 ? kFaceEyeLeftX : kFaceEyeRightX;
                    const int cy = kFaceEyeY + eye_dy;
                    dst[i] = HeartInPillAt(x, y, cx, cy, 125) ? heart : white;
                } else if (crying && nemo) {
                    const int cx = x < 120 ? kFaceEyeLeftX : kFaceEyeRightX;
                    const int cy = kFaceEyeY + eye_dy;
                    int bottom = y;
                    while (bottom + 1 < height &&
                           PillEyeAt(x, bottom + 1, cx, cy, 100, false, false, true)) {
                        bottom += 1;
                    }
                    dst[i] = y >= bottom - 2 ? tear : white;
                } else {
                    dst[i] = white;
                }
                continue;
            }
            if (FaceBackgroundPixel(dst[i], y, height, face)) {
                continue;
            }
            if (crying && nemo && TearPixel(dst[i]) && !IsolatedFaceSpeck(dst, width, height, x, y, face)) {
                continue;
            }
            if (OriginalFringePixel(dst[i])) {
                dst[i] = Rgb888ToPanel565(FaceBackgroundRgb(y, height, face));
            }
        }
    }
    for (int pass = 0; pass < 2; ++pass) {
        for (int y = 0; y < height; ++y) {
            for (int x = 0; x < width; ++x) {
                if (IsolatedFaceSpeck(dst, width, height, x, y, face)) {
                    dst[y * width + x] = Rgb888ToPanel565(FaceBackgroundRgb(y, height, face));
                }
            }
        }
    }
}

inline void CleanTintedFaceResiduals(uint16_t* dst, int width, int height, const SpeakerFace& face, bool keep_tears) {
    if (dst == nullptr || width <= 0 || height <= 0) {
        return;
    }
    for (int y = 0; y < height; ++y) {
        for (int x = 0; x < width; ++x) {
            const int i = y * width + x;
            if (FaceBackgroundPixel(dst[i], y, height, face)) {
                continue;
            }
            if (keep_tears && TearPixel(dst[i])) {
                continue;
            }
            const bool protect_eye = face.eyes == EyeStyle::Anime && GemiEyeHideContains(x, y);
            if (!protect_eye && OriginalFringePixel(dst[i])) {
                dst[i] = Rgb888ToPanel565(FaceBackgroundRgb(y, height, face));
            }
        }
    }
    for (int pass = 0; pass < 2; ++pass) {
        for (int y = 0; y < height; ++y) {
            for (int x = 0; x < width; ++x) {
                if (keep_tears && TearPixel(dst[y * width + x])) {
                    continue;
                }
                if (IsolatedFaceSpeck(dst, width, height, x, y, face)) {
                    dst[y * width + x] = Rgb888ToPanel565(FaceBackgroundRgb(y, height, face));
                }
            }
        }
    }
}

inline void RecolorBotFrame(const uint16_t* src, uint16_t* dst, int width, int height, const SpeakerFace& face,
                           FaceMood mood, bool left_open, bool right_open, const char* emotion = nullptr,
                           uint8_t* keep = nullptr, int* stack = nullptr, int stack_cap = 0) {
    if (src == nullptr || dst == nullptr || width <= 0 || height <= 0) {
        return;
    }
    if (keep != nullptr && stack != nullptr && stack_cap > 0) {
        MarkGemiWhiteAccessories(src, width, height, keep, stack, stack_cap);
    }
    if (emotion != nullptr && std::strcmp(emotion, "cool") == 0 && FrameHasGemiGlasses(src, width, height)) {
        RecolorBotCoolFrame(src, dst, width, height, face, keep);
        CleanTintedFaceResiduals(dst, width, height, face, false);
        return;
    }
    const FaceEyeGeom geom = MeasureFaceEyes(src, width, height, 0, keep);
    const bool face_wink = FaceIsWinking(emotion);
    if (face_wink) {
        int left_bright = 0;
        int right_bright = 0;
        CountFaceEyeBright(src, width, height, &left_bright, &right_bright);
        DecideWinkEyes(left_bright, right_bright, &left_open, &right_open);
    }
    GemiEyePose bot_pose;
    bot_pose.eye_dy = BotEyeDy(face, emotion);
    if (emotion != nullptr && std::strcmp(emotion, "crying") == 0 && face.background == 0x12BFA8) {
        bot_pose.crying_pill = true;
    }
    for (int y = 0; y < height; ++y) {
        for (int x = 0; x < width; ++x) {
            const int i = y * width + x;
            dst[i] = RecolorFacePixel(src[i], x, y, height, face, PixelRect{}, PixelRect{}, mood, left_open, right_open,
                                      true, false, false, keep, false, false, false, GrokHappyPose{}, bot_pose, geom,
                                      face_wink);
        }
    }
    if (emotion != nullptr && std::strcmp(emotion, "loving") == 0) {
        const uint16_t white = Rgb888ToPanel565(face.foreground);
        const uint16_t heart = Rgb888ToPanel565(0xF93043);
        for (int y = 0; y < height; ++y) {
            for (int x = 0; x < width; ++x) {
                int r = 0;
                int g = 0;
                int b = 0;
                PanelPixelRgb(dst[y * width + x], &r, &g, &b);
                if (r < 160 || r < g + 40 || r < b + 40) {
                    continue;
                }
                bool in_pill = false;
                for (int side = 0; side < 2; ++side) {
                    const int cx = side == 0 ? kFaceEyeLeftX : kFaceEyeRightX;
                    const int cy = kFaceEyeY + bot_pose.eye_dy;
                    if (PillEyeAt(x, y, cx, cy, 100)) {
                        in_pill = true;
                    }
                }
                dst[y * width + x] = in_pill ? white : Rgb888ToPanel565(FaceBackgroundRgb(y, height, face));
            }
        }
        for (int side = 0; side < 2; ++side) {
            const int cx = side == 0 ? kFaceEyeLeftX : kFaceEyeRightX;
            const int cy = kFaceEyeY + bot_pose.eye_dy;
            for (int y = 0; y < height; ++y) {
                for (int x = 0; x < width; ++x) {
                    if (PillEyeAt(x, y, cx, cy, 100) && HeartInPillAt(x, y, cx, cy, 125)) {
                        dst[y * width + x] = heart;
                    }
                }
            }
        }
    }
    if (emotion != nullptr && std::strcmp(emotion, "laughing") == 0 && face.eyes == EyeStyle::Standard) {
        const uint16_t blush = Rgb888ToPanel565(0xF4B4C8);
        for (int y = 0; y < height; ++y) {
            for (int x = 0; x < width; ++x) {
                if (LaughBlushAt(x, y)) {
                    dst[y * width + x] = blush;
                }
            }
        }
    }
    RaiseConfusedLeftMarks(src, dst, width, height, face, emotion, keep, geom);
    const bool nemo = face.background == 0x12BFA8 && face.eyes == EyeStyle::Standard;
    if (nemo && emotion != nullptr && std::strcmp(emotion, "confused") == 0) {
        PaintNemoConfusedMark(dst, width, height);
    }
    if (nemo && emotion != nullptr && std::strcmp(emotion, "sleepy") == 0) {
        PaintNemoSleepyZ(dst, width, height);
    }
    if (nemo && emotion != nullptr &&
        (std::strcmp(emotion, "embarrassed") == 0 || std::strcmp(emotion, "silly") == 0)) {
        PaintNemoThinBlush(dst, width, height, face);
    }
    if (nemo && emotion != nullptr && std::strcmp(emotion, "crying") == 0) {
        SeatNemoCryingTears(dst, width, height, face, bot_pose.eye_dy);
    }
    if (emotion != nullptr && std::strcmp(emotion, "listen") == 0) {
        PaintListenRightEye(dst, width, height, face);
    }
    CleanBotFaceResiduals(dst, width, height, face, mood, left_open, right_open, emotion, bot_pose.eye_dy,
                          bot_pose.crying_pill);
}

inline void MeasureGrokCutLid(const uint16_t* src, int width, int height, int* lid) {
    if (src == nullptr || lid == nullptr) {
        return;
    }
    for (int x = 0; x < width; ++x) {
        lid[x] = -1;
    }
    for (int x = 0; x < width; ++x) {
        for (int y = 20; y <= 118 && y < height; ++y) {
            const uint16_t pixel = src[y * width + x];
            if (TearPixel(pixel) || !FacePixelDrawn(pixel) || !FacePixelEyeTone(pixel) || PanelPixelLuma(pixel) < 280) {
                continue;
            }
            int run = 0;
            for (int yy = y; yy < y + 4 && yy < height; ++yy) {
                const uint16_t below = src[yy * width + x];
                if (FacePixelDrawn(below) && FacePixelEyeTone(below) && PanelPixelLuma(below) >= 280) {
                    run += 1;
                }
            }
            if (run >= 3) {
                lid[x] = y;
                break;
            }
        }
    }
}

inline void SmoothGrokCutLid(int* lid, int width) {
    if (lid == nullptr || width <= 0) {
        return;
    }
    int raw[240];
    const int n = width < 240 ? width : 240;
    for (int x = 0; x < n; ++x) {
        raw[x] = lid[x];
    }
    for (int x = 0; x < n; ++x) {
        int top = -1;
        for (int dx = -10; dx <= 10; ++dx) {
            const int nx = x + dx;
            if (nx < 0 || nx >= n || raw[nx] < 0) {
                continue;
            }
            if (top < 0 || raw[nx] < top) {
                top = raw[nx];
            }
        }
        if (top < 0) {
            continue;
        }
        if (raw[x] < 0 || raw[x] > top + 10) {
            lid[x] = top;
        }
    }
}

inline void FillGrokSadLid(int* lid, int width, const GrokHappyPose& pose) {
    if (lid == nullptr || width <= 0) {
        return;
    }
    const int n = width < 240 ? width : 240;
    for (int x = 0; x < n; ++x) {
        const bool left = x < 120;
        const int cx = left ? pose.left_x : pose.right_x;
        const int cy = left ? pose.left_y : pose.right_y;
        lid[x] = GrokSadLidY(x, cx, left, cy);
    }
}

inline void FillGrokAngryLid(int* lid, int width, const GrokHappyPose& pose) {
    if (lid == nullptr || width <= 0) {
        return;
    }
    const int n = width < 240 ? width : 240;
    for (int x = 0; x < n; ++x) {
        const bool left = x < 120;
        const int cx = left ? pose.left_x : pose.right_x;
        const int cy = left ? pose.left_y : pose.right_y;
        lid[x] = GrokAngryLidY(x, cx, left, cy);
    }
}

inline int GrokCutLidAt(const int* lid, int width, int x);

inline void DropGrokDetachedCut(uint16_t* dst, int width, int height, const int* lid, int* stack, int stack_cap) {
    if (dst == nullptr || lid == nullptr || stack == nullptr || width <= 0 || height <= 0) {
        return;
    }
    const int n = width * height;
    if (stack_cap < n) {
        return;
    }
    const uint16_t black = Rgb888ToPanel565(0x000000);
    for (int i = 0; i < n; ++i) {
        stack[i] = 0;
    }
    for (int y = 0; y < height; ++y) {
        for (int x = 0; x < width; ++x) {
            if (y < 118) {
                continue;
            }
            const int i = y * width + x;
            if (PanelPixelLuma(dst[i]) < 80 || TearPixel(dst[i]) || !FacePixelEyeTone(dst[i])) {
                continue;
            }
            stack[i] = 1;
        }
    }
    bool grew = true;
    while (grew) {
        grew = false;
        for (int y = 0; y < height; ++y) {
            for (int x = 0; x < width; ++x) {
                const int i = y * width + x;
                if (stack[i] != 0 || PanelPixelLuma(dst[i]) < 80 || TearPixel(dst[i]) || !FacePixelEyeTone(dst[i])) {
                    continue;
                }
                const bool linked = (x > 0 && stack[i - 1] != 0) || (x + 1 < width && stack[i + 1] != 0) ||
                                    (y > 0 && stack[i - width] != 0) || (y + 1 < height && stack[i + width] != 0);
                if (linked) {
                    stack[i] = 1;
                    grew = true;
                }
            }
        }
    }
    for (int i = 0; i < n; ++i) {
        if (PanelPixelLuma(dst[i]) < 80 || TearPixel(dst[i]) || !FacePixelEyeTone(dst[i]) || stack[i] != 0) {
            continue;
        }
        dst[i] = black;
    }
}

inline int GrokCutLidAt(const int* lid, int width, int x) {
    if (lid == nullptr || x < 0 || x >= width) {
        return -1;
    }
    if (lid[x] >= 0) {
        return lid[x];
    }
    for (int delta = 1; delta <= 16; ++delta) {
        if (x - delta >= 0 && lid[x - delta] >= 0) {
            return lid[x - delta];
        }
        if (x + delta < width && lid[x + delta] >= 0) {
            return lid[x + delta];
        }
    }
    return -1;
}

inline void RestoreGrokCryingTears(const uint16_t* src, uint16_t* dst, int width, int height, const GrokHappyPose& pose) {
    if (src == nullptr || dst == nullptr) {
        return;
    }
    const uint16_t black = Rgb888ToPanel565(0x000000);
    const uint16_t white = Rgb888ToPanel565(0xFFFFFF);
    for (int y = 0; y < height; ++y) {
        for (int x = 0; x < width; ++x) {
            const uint16_t pixel = src[y * width + x];
            if (!TearPixel(pixel)) {
                continue;
            }
            const bool on_logo = dst[y * width + x] != black && PaintGrokLogoPixel(x, y, pose) != black;
            if (on_logo) {
                int bottom = y;
                while (bottom + 1 < height && PaintGrokLogoPixel(x, bottom + 1, pose) != black) {
                    bottom += 1;
                }
                if (y < bottom) {
                    dst[y * width + x] = white;
                    continue;
                }
            }
            dst[y * width + x] = pixel;
        }
    }
    for (int y = 0; y < height; ++y) {
        for (int x = 0; x < width; ++x) {
            if (dst[y * width + x] == black || PaintGrokLogoPixel(x, y, pose) == black ||
                TearPixel(dst[y * width + x])) {
                continue;
            }
            dst[y * width + x] = white;
        }
    }
}

inline void RecolorGrokFrame(const uint16_t* src, uint16_t* dst, int width, int height, const SpeakerFace& face,
                            bool left_open, bool right_open, const char* emotion, uint8_t* keep, int* stack,
                            int stack_cap) {
    if (src == nullptr || dst == nullptr || width <= 0 || height <= 0) {
        return;
    }
    if (keep != nullptr && stack != nullptr && stack_cap > 0) {
        MarkGemiWhiteAccessories(src, width, height, keep, stack, stack_cap);
    }
    const bool cool = GrokShowsCoolEyes(emotion);
    const bool happy = GrokShowsHappyEyes(emotion);
    const bool wink = GrokShowsWinkEyes(emotion);
    const bool logo = GrokShowsLogoEyes(emotion);
    if (wink) {
        int left_bright = 0;
        int right_bright = 0;
        CountFaceEyeBright(src, width, height, &left_bright, &right_bright);
        DecideWinkEyes(left_bright, right_bright, &left_open, &right_open);
    }
    GrokHappyPose pose = GrokHappyPoseFor(emotion);
    const FaceEyeGeom geom = MeasureFaceEyes(src, width, height, 0, keep);
    ApplyFaceEyesToGrokPose(&pose, geom, happy ? 69 : 72);
    pose.left_scale_y = pose.left_scale;
    pose.right_scale_y = pose.right_scale;
    if (happy && emotion != nullptr && std::strcmp(emotion, "confident") == 0) {
        GrokEyeArc left_arc;
        GrokEyeArc right_arc;
        MeasureGrokEyeArc(src, width, height, 0, true, &left_arc);
        MeasureGrokEyeArc(src, width, height, 0, false, &right_arc);
        ApplyConfidentGrokPose(&pose, left_arc, right_arc);
        pose.left_scale_y = pose.left_scale;
        pose.right_scale_y = pose.right_scale;
    }
    ApplyGrokEmotionPose(&pose, emotion);
    LockGrokHappyV4(&pose, emotion);
    int lid[240];
    if (width <= 240) {
        const bool sad_lid = emotion != nullptr &&
                             (std::strcmp(emotion, "sad") == 0 || std::strcmp(emotion, "crying") == 0);
        const bool angry_lid = emotion != nullptr && std::strcmp(emotion, "angry") == 0;
        if (sad_lid) {
            FillGrokSadLid(lid, width, pose);
        } else if (angry_lid) {
            FillGrokAngryLid(lid, width, pose);
        } else {
            MeasureGrokCutLid(src, width, height, lid);
            SmoothGrokCutLid(lid, width);
        }
    }
    const bool cut = GrokShowsCutEyes(emotion) && width <= 240;
    for (int y = 0; y < height; ++y) {
        for (int x = 0; x < width; ++x) {
            const int i = y * width + x;
            const uint16_t pixel = src[i];
            if (cool) {
                dst[i] = RecolorFacePixel(pixel, x, y, height, face, PixelRect{}, PixelRect{}, FaceMood::Open, true, true,
                                          false, false, false, keep, false, false, true);
                continue;
            }
            if (happy) {
                dst[i] = RecolorFacePixel(pixel, x, y, height, face, PixelRect{}, PixelRect{}, FaceMood::Happy, true, true,
                                          false, false, true, keep, false, false, false, pose);
                continue;
            }
            if (wink) {
                dst[i] = RecolorFacePixel(pixel, x, y, height, face, PixelRect{}, PixelRect{}, FaceMood::Open, left_open,
                                          right_open, false, false, false, keep, false, true, false, pose, GemiEyePose{},
                                          geom, true);
                continue;
            }
            if (keep != nullptr && keep[i] != 0) {
                dst[i] = RecolorAccessoryPixel(pixel, face);
                continue;
            }
            if (!FacePixelEyeTone(pixel) && FacePixelDrawn(pixel)) {
                if (emotion != nullptr && std::strcmp(emotion, "crying") == 0 && GemiEyeHideContains(x, y) && y < 152) {
                    uint16_t painted = PaintGrokLogoPixel(x, y, pose);
                    const int cut_y = cut ? GrokCutLidAt(lid, width, x) : -1;
                    if (cut && painted != Rgb888ToPanel565(0x000000) && cut_y >= 0 && y < cut_y) {
                        painted = Rgb888ToPanel565(0x000000);
                    }
                    dst[i] = painted;
                } else {
                    dst[i] = pixel;
                }
                continue;
            }
            if (FaceColorOrWhiteAccessory(pixel, x, y) && !GemiEyeHideContains(x, y)) {
                dst[i] = RecolorAccessoryPixel(pixel, face);
                continue;
            }
            if (!logo) {
                dst[i] = Rgb888ToPanel565(0x000000);
                continue;
            }
            uint16_t painted = PaintGrokLogoPixel(x, y, pose);
            const int cut_y = cut ? GrokCutLidAt(lid, width, x) : -1;
            if (cut && painted != Rgb888ToPanel565(0x000000) && cut_y >= 0 && y < cut_y) {
                painted = Rgb888ToPanel565(0x000000);
            }
            dst[i] = painted;
        }
    }
    if (cool) {
        CleanTintedFaceResiduals(dst, width, height, face, false);
        return;
    }
    for (int y = 0; y < height; ++y) {
        for (int x = 0; x < width; ++x) {
            const int i = y * width + x;
            const uint16_t pixel = src[i];
            if (keep != nullptr && keep[i] != 0) {
                dst[i] = RecolorAccessoryPixel(pixel, face);
                continue;
            }
            if (!FacePixelEyeTone(pixel) && FacePixelDrawn(pixel)) {
                if (emotion != nullptr && std::strcmp(emotion, "crying") == 0 && GemiEyeHideContains(x, y) && y < 152) {
                    uint16_t painted = PaintGrokLogoPixel(x, y, pose);
                    const int cut_y = cut ? GrokCutLidAt(lid, width, x) : -1;
                    if (cut && painted != Rgb888ToPanel565(0x000000) && cut_y >= 0 && y < cut_y) {
                        painted = Rgb888ToPanel565(0x000000);
                    }
                    dst[i] = painted;
                } else {
                    dst[i] = pixel;
                }
                if (emotion != nullptr && std::strcmp(emotion, "sleepy") == 0 && y < 100) {
                    dst[i] = Rgb888ToPanel565(0xFFFFFF);
                }
            }
        }
    }
    CleanGrokLooseWhite(dst, width, height, pose, emotion);
    if (emotion != nullptr && (std::strcmp(emotion, "sad") == 0 || std::strcmp(emotion, "crying") == 0 ||
                               std::strcmp(emotion, "angry") == 0)) {
        DropGrokDetachedCut(dst, width, height, lid, stack, stack_cap);
    }
    if (emotion != nullptr && std::strcmp(emotion, "crying") == 0) {
        RestoreGrokCryingTears(src, dst, width, height, pose);
    }
    CleanTintedFaceResiduals(dst, width, height, face, emotion != nullptr && std::strcmp(emotion, "crying") == 0);
}

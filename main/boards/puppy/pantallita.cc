#include "pantallita.h"

#include <cmath>
#include <cstdio>
#include <cstdlib>
#include <cstring>

#ifdef ESP_PLATFORM
#include <esp_heap_caps.h>
#include <mutex>
namespace {
std::mutex g_pantallita_mu;
}
#define PANTALLITA_LOCK() std::lock_guard<std::mutex> pantallita_lock(g_pantallita_mu)
#else
#define PANTALLITA_LOCK()
#endif

namespace {

constexpr int kPixelCount = kPantallitaWidth * kPantallitaHeight;
constexpr int kPlayerW = 18;
constexpr int kPlayerH = 12;
constexpr int kPlayerGroundY = 214;
constexpr int kObstacleW = 22;
constexpr int kObstacleH = 14;
constexpr int kBridgeStepPx = 16;
constexpr float kGravity = 520.0f;
constexpr float kJumpVelocity = -240.0f;
constexpr float kMaxMoveSpeed = 110.0f;
constexpr int kHitInvulnMs = 700;
constexpr uint16_t kGameBg = 0x0000;
constexpr uint16_t kPlayerColor = 0x07E0;
constexpr uint16_t kObstacleColor = 0xF800;
constexpr uint16_t kHudColor = 0xFFFF;

uint16_t* g_pixels = nullptr;
uint16_t* g_source = nullptr;
PantallitaMode g_mode = PantallitaMode::Cara;
bool g_dirty = false;
int64_t g_last_cmd_ms = 0;
int64_t g_last_tick_ms = 0;
int g_score = 0;
int g_lives = 0;
bool g_paused = false;
const char* g_ultimo = "ninguno";
bool g_game_over = false;
int64_t g_game_over_ms = 0;
float g_player_x = 111.0f;
float g_player_y = static_cast<float>(kPlayerGroundY);
float g_player_vy = 0.0f;
float g_imu_vx = 0.0f;
float g_obstacle_x = 40.0f;
float g_obstacle_y = -20.0f;
float g_fall_speed = 55.0f;
int64_t g_invuln_until_ms = 0;
int64_t g_last_tap_ms = -100000;
uint32_t g_rng = 1;
bool g_obstacle_live = false;
bool g_has_source = false;
bool g_source_copied = false;
int g_tiles_n = 0;
bool g_session = false;
int g_hz = 0;
int g_seq = 0;
float g_last_roll = 0.0f;
float g_last_pitch = 0.0f;
int g_pending_golpes = 0;
int64_t g_last_session_tap_ms = -100000;
int64_t g_last_session_cmd_ms = 0;

uint16_t* AllocFrame() {
    const size_t bytes = static_cast<size_t>(kPixelCount) * sizeof(uint16_t);
#ifdef ESP_PLATFORM
    return static_cast<uint16_t*>(heap_caps_malloc(bytes, MALLOC_CAP_SPIRAM | MALLOC_CAP_8BIT));
#else
    return static_cast<uint16_t*>(std::malloc(bytes));
#endif
}

void FreeFrame(uint16_t*& ptr) {
    if (ptr == nullptr) {
        return;
    }
#ifdef ESP_PLATFORM
    heap_caps_free(ptr);
#else
    std::free(ptr);
#endif
    ptr = nullptr;
}

void FreeBuffers() {
    FreeFrame(g_pixels);
    FreeFrame(g_source);
    g_has_source = false;
    g_source_copied = false;
    g_tiles_n = 0;
}

bool EnsureCanvas() {
    if (g_pixels == nullptr) {
        g_pixels = AllocFrame();
    }
    return g_pixels != nullptr;
}

bool EnsureSource() {
    if (g_source == nullptr) {
        g_source = AllocFrame();
    }
    return g_source != nullptr;
}

void CloseSession() {
    g_session = false;
    g_hz = 0;
    g_seq = 0;
    g_pending_golpes = 0;
    g_last_roll = 0.0f;
    g_last_pitch = 0.0f;
    g_last_session_tap_ms = -100000;
    g_last_session_cmd_ms = 0;
}

uint16_t Rgb565(uint8_t r, uint8_t g, uint8_t b) {
    return static_cast<uint16_t>(((r & 0xF8) << 8) | ((g & 0xFC) << 3) | (b >> 3));
}

void Plot(int x, int y, uint16_t color) {
    if (g_pixels == nullptr || x < 0 || y < 0 || x >= kPantallitaWidth || y >= kPantallitaHeight) {
        return;
    }
    g_pixels[y * kPantallitaWidth + x] = color;
}

void FillRectRaw(int x, int y, int w, int h, uint16_t color) {
    if (g_pixels == nullptr) {
        return;
    }
    const int x0 = x < 0 ? 0 : x;
    const int y0 = y < 0 ? 0 : y;
    const int x1 = x + w > kPantallitaWidth ? kPantallitaWidth : x + w;
    const int y1 = y + h > kPantallitaHeight ? kPantallitaHeight : y + h;
    for (int py = y0; py < y1; ++py) {
        for (int px = x0; px < x1; ++px) {
            g_pixels[py * kPantallitaWidth + px] = color;
        }
    }
}

void ClearAll(uint16_t color) {
    if (g_pixels == nullptr) {
        return;
    }
    for (int i = 0; i < kPixelCount; ++i) {
        g_pixels[i] = color;
    }
}

void DrawLineRaw(int x1, int y1, int x2, int y2, uint16_t color) {
    int dx = std::abs(x2 - x1);
    int sx = x1 < x2 ? 1 : -1;
    int dy = -std::abs(y2 - y1);
    int sy = y1 < y2 ? 1 : -1;
    int err = dx + dy;
    while (true) {
        Plot(x1, y1, color);
        if (x1 == x2 && y1 == y2) {
            break;
        }
        const int e2 = 2 * err;
        if (e2 >= dy) {
            err += dy;
            x1 += sx;
        }
        if (e2 <= dx) {
            err += dx;
            y1 += sy;
        }
    }
}

void DrawCircleRaw(int cx, int cy, int r, uint16_t color) {
    const int r2 = r * r;
    for (int y = cy - r; y <= cy + r; ++y) {
        for (int x = cx - r; x <= cx + r; ++x) {
            const int dx = x - cx;
            const int dy = y - cy;
            if (dx * dx + dy * dy <= r2) {
                Plot(x, y, color);
            }
        }
    }
}

// 5x7 glyphs for ASCII 0x20..0x7E, column-major bits.
const uint8_t kFont5x7[95][5] = {
    {0x00, 0x00, 0x00, 0x00, 0x00}, {0x00, 0x00, 0x5F, 0x00, 0x00}, {0x00, 0x07, 0x00, 0x07, 0x00},
    {0x14, 0x7F, 0x14, 0x7F, 0x14}, {0x24, 0x2A, 0x7F, 0x2A, 0x12}, {0x23, 0x13, 0x08, 0x64, 0x62},
    {0x36, 0x49, 0x55, 0x22, 0x50}, {0x00, 0x05, 0x03, 0x00, 0x00}, {0x00, 0x1C, 0x22, 0x41, 0x00},
    {0x00, 0x41, 0x22, 0x1C, 0x00}, {0x08, 0x2A, 0x1C, 0x2A, 0x08}, {0x08, 0x08, 0x3E, 0x08, 0x08},
    {0x00, 0x50, 0x30, 0x00, 0x00}, {0x08, 0x08, 0x08, 0x08, 0x08}, {0x00, 0x60, 0x60, 0x00, 0x00},
    {0x20, 0x10, 0x08, 0x04, 0x02}, {0x3E, 0x51, 0x49, 0x45, 0x3E}, {0x00, 0x42, 0x7F, 0x40, 0x00},
    {0x42, 0x61, 0x51, 0x49, 0x46}, {0x21, 0x41, 0x45, 0x4B, 0x31}, {0x18, 0x14, 0x12, 0x7F, 0x10},
    {0x27, 0x45, 0x45, 0x45, 0x39}, {0x3C, 0x4A, 0x49, 0x49, 0x30}, {0x01, 0x71, 0x09, 0x05, 0x03},
    {0x36, 0x49, 0x49, 0x49, 0x36}, {0x06, 0x49, 0x49, 0x29, 0x1E}, {0x00, 0x36, 0x36, 0x00, 0x00},
    {0x00, 0x56, 0x36, 0x00, 0x00}, {0x00, 0x08, 0x14, 0x22, 0x41}, {0x14, 0x14, 0x14, 0x14, 0x14},
    {0x41, 0x22, 0x14, 0x08, 0x00}, {0x02, 0x01, 0x51, 0x09, 0x06}, {0x32, 0x49, 0x79, 0x41, 0x3E},
    {0x7E, 0x11, 0x11, 0x11, 0x7E}, {0x7F, 0x49, 0x49, 0x49, 0x36}, {0x3E, 0x41, 0x41, 0x41, 0x22},
    {0x7F, 0x41, 0x41, 0x22, 0x1C}, {0x7F, 0x49, 0x49, 0x49, 0x41}, {0x7F, 0x09, 0x09, 0x01, 0x01},
    {0x3E, 0x41, 0x41, 0x51, 0x32}, {0x7F, 0x08, 0x08, 0x08, 0x7F}, {0x00, 0x41, 0x7F, 0x41, 0x00},
    {0x20, 0x40, 0x41, 0x3F, 0x01}, {0x7F, 0x08, 0x14, 0x22, 0x41}, {0x7F, 0x40, 0x40, 0x40, 0x40},
    {0x7F, 0x02, 0x04, 0x02, 0x7F}, {0x7F, 0x04, 0x08, 0x10, 0x7F}, {0x3E, 0x41, 0x41, 0x41, 0x3E},
    {0x7F, 0x09, 0x09, 0x09, 0x06}, {0x3E, 0x41, 0x51, 0x21, 0x5E}, {0x7F, 0x09, 0x19, 0x29, 0x46},
    {0x46, 0x49, 0x49, 0x49, 0x31}, {0x01, 0x01, 0x7F, 0x01, 0x01}, {0x3F, 0x40, 0x40, 0x40, 0x3F},
    {0x1F, 0x20, 0x40, 0x20, 0x1F}, {0x7F, 0x20, 0x18, 0x20, 0x7F}, {0x63, 0x14, 0x08, 0x14, 0x63},
    {0x03, 0x04, 0x78, 0x04, 0x03}, {0x61, 0x51, 0x49, 0x45, 0x43}, {0x00, 0x00, 0x7F, 0x41, 0x41},
    {0x02, 0x04, 0x08, 0x10, 0x20}, {0x41, 0x41, 0x7F, 0x00, 0x00}, {0x04, 0x02, 0x01, 0x02, 0x04},
    {0x40, 0x40, 0x40, 0x40, 0x40}, {0x00, 0x01, 0x02, 0x04, 0x00}, {0x20, 0x54, 0x54, 0x54, 0x78},
    {0x7F, 0x48, 0x44, 0x44, 0x38}, {0x38, 0x44, 0x44, 0x44, 0x20}, {0x38, 0x44, 0x44, 0x48, 0x7F},
    {0x38, 0x54, 0x54, 0x54, 0x18}, {0x08, 0x7E, 0x09, 0x01, 0x02}, {0x08, 0x14, 0x54, 0x54, 0x3C},
    {0x7F, 0x08, 0x04, 0x04, 0x78}, {0x00, 0x44, 0x7D, 0x40, 0x00}, {0x20, 0x40, 0x44, 0x3D, 0x00},
    {0x00, 0x7F, 0x10, 0x28, 0x44}, {0x00, 0x41, 0x7F, 0x40, 0x00}, {0x7C, 0x04, 0x18, 0x04, 0x78},
    {0x7C, 0x08, 0x04, 0x04, 0x78}, {0x38, 0x44, 0x44, 0x44, 0x38}, {0x7C, 0x14, 0x14, 0x14, 0x08},
    {0x08, 0x14, 0x14, 0x18, 0x7C}, {0x7C, 0x08, 0x04, 0x04, 0x08}, {0x48, 0x54, 0x54, 0x54, 0x20},
    {0x04, 0x3F, 0x44, 0x40, 0x20}, {0x3C, 0x40, 0x40, 0x20, 0x7C}, {0x1C, 0x20, 0x40, 0x20, 0x1C},
    {0x3C, 0x40, 0x30, 0x40, 0x3C}, {0x44, 0x28, 0x10, 0x28, 0x44}, {0x0C, 0x50, 0x50, 0x50, 0x3C},
    {0x44, 0x64, 0x54, 0x4C, 0x44}, {0x00, 0x08, 0x36, 0x41, 0x00}, {0x00, 0x00, 0x7F, 0x00, 0x00},
    {0x00, 0x41, 0x36, 0x08, 0x00}, {0x08, 0x08, 0x2A, 0x1C, 0x08},
};

void DrawTextRaw(int x, int y, uint16_t color, const char* text) {
    int cursor = x;
    for (const char* p = text; *p != '\0'; ++p) {
        const unsigned char ch = static_cast<unsigned char>(*p);
        if (ch < 0x20 || ch > 0x7E) {
            continue;
        }
        const uint8_t* glyph = kFont5x7[ch - 0x20];
        for (int col = 0; col < 5; ++col) {
            uint8_t bits = glyph[col];
            for (int row = 0; row < 7; ++row) {
                if (bits & (1u << row)) {
                    Plot(cursor + col, y + row, color);
                }
            }
        }
        cursor += 6;
    }
}

bool ParseHexColor(const char* text, uint16_t* out) {
    if (text == nullptr || text[0] != '#' || std::strlen(text) != 7) {
        return false;
    }
    unsigned value = 0;
    for (int i = 1; i < 7; ++i) {
        const char c = text[i];
        unsigned nibble = 0;
        if (c >= '0' && c <= '9') {
            nibble = static_cast<unsigned>(c - '0');
        } else if (c >= 'a' && c <= 'f') {
            nibble = static_cast<unsigned>(c - 'a' + 10);
        } else if (c >= 'A' && c <= 'F') {
            nibble = static_cast<unsigned>(c - 'A' + 10);
        } else {
            return false;
        }
        value = (value << 4) | nibble;
    }
    *out = Rgb565(static_cast<uint8_t>((value >> 16) & 0xFF), static_cast<uint8_t>((value >> 8) & 0xFF),
                  static_cast<uint8_t>(value & 0xFF));
    return true;
}

bool ParseIntField(const char* text, int* out) {
    if (text == nullptr || text[0] == '\0') {
        return false;
    }
    char* end = nullptr;
    const long value = std::strtol(text, &end, 10);
    if (end == text || *end != '\0') {
        return false;
    }
    if (value < -10000 || value > 10000) {
        return false;
    }
    *out = static_cast<int>(value);
    return true;
}

bool CoordOk(int v) { return v >= 0 && v <= 239; }
bool SizeOk(int v) { return v >= 1 && v <= 240; }

void TrimInPlace(char* text) {
    if (text == nullptr) {
        return;
    }
    char* start = text;
    while (*start == ' ' || *start == '\t') {
        ++start;
    }
    if (start != text) {
        std::memmove(text, start, std::strlen(start) + 1);
    }
    size_t n = std::strlen(text);
    while (n > 0 && (text[n - 1] == ' ' || text[n - 1] == '\t')) {
        text[--n] = '\0';
    }
}

int SplitFields(char* command, char* fields[], int max_fields) {
    int count = 0;
    char* cursor = command;
    while (count < max_fields) {
        fields[count++] = cursor;
        char* comma = std::strchr(cursor, ',');
        if (comma == nullptr) {
            break;
        }
        *comma = '\0';
        cursor = comma + 1;
    }
    if (std::strchr(cursor, ',') != nullptr) {
        return -1;
    }
    for (int i = 0; i < count; ++i) {
        TrimInPlace(fields[i]);
    }
    return count;
}

bool TextOk(const char* text) {
    if (text == nullptr) {
        return false;
    }
    const size_t n = std::strlen(text);
    if (n == 0 || n > static_cast<size_t>(kPantallitaTextMaxChars)) {
        return false;
    }
    for (size_t i = 0; i < n; ++i) {
        const unsigned char ch = static_cast<unsigned char>(text[i]);
        if (ch < 0x20 || ch > 0x7E || ch == ',' || ch == ';') {
            return false;
        }
    }
    return true;
}

enum class OpKind { Clear, Pixel, Line, Rect, Circle, Text };

struct ParsedOp {
    OpKind kind;
    int a, b, c, d, e;
    uint16_t color;
    char text[kPantallitaTextMaxChars + 1];
};

bool ParseOne(char* command, ParsedOp* out) {
    char* fields[8] = {};
    const int n = SplitFields(command, fields, 8);
    if (n <= 0) {
        return false;
    }
    if (std::strcmp(fields[0], "clear") == 0) {
        if (n != 2 || !ParseHexColor(fields[1], &out->color)) {
            return false;
        }
        out->kind = OpKind::Clear;
        return true;
    }
    if (std::strcmp(fields[0], "pixel") == 0) {
        if (n != 4 || !ParseIntField(fields[1], &out->a) || !ParseIntField(fields[2], &out->b) ||
            !ParseHexColor(fields[3], &out->color) || !CoordOk(out->a) || !CoordOk(out->b)) {
            return false;
        }
        out->kind = OpKind::Pixel;
        return true;
    }
    if (std::strcmp(fields[0], "line") == 0) {
        if (n != 6 || !ParseIntField(fields[1], &out->a) || !ParseIntField(fields[2], &out->b) ||
            !ParseIntField(fields[3], &out->c) || !ParseIntField(fields[4], &out->d) ||
            !ParseHexColor(fields[5], &out->color) || !CoordOk(out->a) || !CoordOk(out->b) || !CoordOk(out->c) ||
            !CoordOk(out->d)) {
            return false;
        }
        out->kind = OpKind::Line;
        return true;
    }
    if (std::strcmp(fields[0], "rect") == 0) {
        if (n != 6 || !ParseIntField(fields[1], &out->a) || !ParseIntField(fields[2], &out->b) ||
            !ParseIntField(fields[3], &out->c) || !ParseIntField(fields[4], &out->d) ||
            !ParseHexColor(fields[5], &out->color) || !CoordOk(out->a) || !CoordOk(out->b) || !SizeOk(out->c) ||
            !SizeOk(out->d)) {
            return false;
        }
        out->kind = OpKind::Rect;
        return true;
    }
    if (std::strcmp(fields[0], "circle") == 0) {
        if (n != 5 || !ParseIntField(fields[1], &out->a) || !ParseIntField(fields[2], &out->b) ||
            !ParseIntField(fields[3], &out->c) || !ParseHexColor(fields[4], &out->color) || !CoordOk(out->a) ||
            !CoordOk(out->b) || !SizeOk(out->c)) {
            return false;
        }
        out->kind = OpKind::Circle;
        return true;
    }
    if (std::strcmp(fields[0], "text") == 0) {
        if (n != 5 || !ParseIntField(fields[1], &out->a) || !ParseIntField(fields[2], &out->b) ||
            !ParseHexColor(fields[3], &out->color) || !CoordOk(out->a) || !CoordOk(out->b) || !TextOk(fields[4])) {
            return false;
        }
        out->kind = OpKind::Text;
        std::strncpy(out->text, fields[4], kPantallitaTextMaxChars);
        out->text[kPantallitaTextMaxChars] = '\0';
        return true;
    }
    return false;
}

void ApplyOp(const ParsedOp& op) {
    switch (op.kind) {
        case OpKind::Clear:
            ClearAll(op.color);
            break;
        case OpKind::Pixel:
            Plot(op.a, op.b, op.color);
            break;
        case OpKind::Line:
            DrawLineRaw(op.a, op.b, op.c, op.d, op.color);
            break;
        case OpKind::Rect:
            FillRectRaw(op.a, op.b, op.c, op.d, op.color);
            break;
        case OpKind::Circle:
            DrawCircleRaw(op.a, op.b, op.c, op.color);
            break;
        case OpKind::Text:
            DrawTextRaw(op.a, op.b, op.color, op.text);
            break;
    }
}

uint32_t NextRand() {
    g_rng = g_rng * 1664525u + 1013904223u;
    return g_rng;
}

void SpawnObstacle() {
    g_obstacle_x = static_cast<float>(8 + (NextRand() % 210));
    g_obstacle_y = -static_cast<float>(kObstacleH);
    g_obstacle_live = true;
}

void ResetGame(int64_t now_ms) {
    g_score = 0;
    g_lives = kPantallitaGameLives;
    g_paused = false;
    g_ultimo = "ninguno";
    g_game_over = false;
    g_game_over_ms = 0;
    g_player_x = 111.0f;
    g_player_y = static_cast<float>(kPlayerGroundY);
    g_player_vy = 0.0f;
    g_imu_vx = 0.0f;
    g_fall_speed = 55.0f;
    g_invuln_until_ms = 0;
    g_last_tap_ms = -100000;
    g_rng = static_cast<uint32_t>(now_ms) | 1u;
    SpawnObstacle();
    g_last_tick_ms = now_ms;
}

void DrawGame() {
    ClearAll(kGameBg);
    FillRectRaw(0, 228, 240, 12, 0x2104);
    FillRectRaw(static_cast<int>(g_player_x), static_cast<int>(g_player_y), kPlayerW, kPlayerH, kPlayerColor);
    if (g_obstacle_live) {
        FillRectRaw(static_cast<int>(g_obstacle_x), static_cast<int>(g_obstacle_y), kObstacleW, kObstacleH,
                    kObstacleColor);
    }
    char hud[24];
    std::snprintf(hud, sizeof(hud), "P%d V%d", g_score, g_lives);
    DrawTextRaw(8, 8, kHudColor, hud);
    if (g_paused) {
        DrawTextRaw(90, 110, kHudColor, "PAUSA");
    }
    if (g_game_over) {
        char over[24];
        std::snprintf(over, sizeof(over), "FIN %d", g_score);
        DrawTextRaw(90, 110, kHudColor, over);
    }
}

bool Overlaps(float ax, float ay, int aw, int ah, float bx, float by, int bw, int bh) {
    return ax < bx + bw && ax + aw > bx && ay < by + bh && ay + ah > by;
}

void Jump() {
    if (g_game_over || g_paused) {
        return;
    }
    if (g_player_y >= static_cast<float>(kPlayerGroundY) - 0.5f) {
        g_player_vy = kJumpVelocity;
        g_ultimo = "salto";
    }
}

void EnterCara() {
    g_mode = PantallitaMode::Cara;
    g_paused = false;
    g_game_over = false;
    g_score = 0;
    g_lives = 0;
    g_ultimo = "ninguno";
    g_obstacle_live = false;
    g_imu_vx = 0.0f;
    g_dirty = true;
    FreeBuffers();
}

void TouchCommand(int64_t now_ms) {
    g_last_cmd_ms = now_ms;
    if (g_session) {
        g_last_session_cmd_ms = now_ms;
    }
}

void InvalidateSource() {
    FreeFrame(g_source);
    g_has_source = false;
    g_source_copied = false;
    g_tiles_n = 0;
}

void MarkSourceFromCanvas() {
    FreeFrame(g_source);
    g_has_source = g_pixels != nullptr;
    g_source_copied = false;
    g_tiles_n = 0;
}

void CopyTile(const uint16_t* src, uint16_t* dst, int n, int src_k, int dst_cell, bool hole) {
    const int tile = kPantallitaWidth / n;
    const int src_row = src_k / n;
    const int src_col = src_k % n;
    const int dst_row = dst_cell / n;
    const int dst_col = dst_cell % n;
    for (int y = 0; y < tile; ++y) {
        for (int x = 0; x < tile; ++x) {
            const int dx = dst_col * tile + x;
            const int dy = dst_row * tile + y;
            if (hole) {
                dst[dy * kPantallitaWidth + dx] = 0;
            } else {
                const int sx = src_col * tile + x;
                const int sy = src_row * tile + y;
                dst[dy * kPantallitaWidth + dx] = src[sy * kPantallitaWidth + sx];
            }
        }
    }
}

}  // namespace

void PantallitaReset() {
    PANTALLITA_LOCK();
    CloseSession();
    EnterCara();
    g_dirty = false;
    g_last_cmd_ms = 0;
    g_last_tick_ms = 0;
}

const char* PantallitaMissingArgument() { return "Missing argument"; }

bool PantallitaToolsCallTooBig(size_t call_bytes) {
    return call_bytes > static_cast<size_t>(kPantallitaToolsCallMaxBytes);
}

const char* PantallitaCanvasShow(const char* ops, int64_t now_ms, int* commands_out) {
    PANTALLITA_LOCK();
    if (ops == nullptr) {
        return PantallitaMissingArgument();
    }
    const size_t len = std::strlen(ops);
    if (len > static_cast<size_t>(kPantallitaOpsMaxChars)) {
        return "Invalid ops";
    }

    char buffer[kPantallitaOpsMaxChars + 1];
    std::memcpy(buffer, ops, len + 1);

    ParsedOp parsed[kPantallitaMaxCommands];
    int count = 0;
    char* cursor = buffer;
    while (true) {
        char* semi = std::strchr(cursor, ';');
        if (semi != nullptr) {
            *semi = '\0';
        }
        TrimInPlace(cursor);
        if (cursor[0] != '\0') {
            if (count >= kPantallitaMaxCommands) {
                return "Invalid ops";
            }
            if (!ParseOne(cursor, &parsed[count])) {
                return "Invalid ops";
            }
            ++count;
        }
        if (semi == nullptr) {
            break;
        }
        cursor = semi + 1;
        if (cursor[0] == '\0') {
            break;
        }
    }

    // Reject empty commands in the middle: "clear,#000000;;pixel,..."
    {
        const char* p = ops;
        bool seen_sep = false;
        bool seen_cmd = false;
        while (*p != '\0') {
            if (*p == ';') {
                if (seen_sep && seen_cmd) {
                    return "Invalid ops";
                }
                seen_sep = true;
            } else if (*p != ' ' && *p != '\t') {
                seen_cmd = true;
                seen_sep = false;
            }
            ++p;
        }
    }

    if (!EnsureCanvas()) {
        return "No memory";
    }
    ClearAll(Rgb565(0, 0, 0));
    for (int i = 0; i < count; ++i) {
        ApplyOp(parsed[i]);
    }
    g_mode = PantallitaMode::Lienzo;
    g_paused = false;
    g_game_over = false;
    g_lives = 0;
    g_score = 0;
    g_ultimo = "ninguno";
    g_obstacle_live = false;
    MarkSourceFromCanvas();
    g_dirty = true;
    TouchCommand(now_ms);
    if (commands_out != nullptr) {
        *commands_out = count;
    }
    return nullptr;
}

const char* PantallitaCanvasClose() {
    PANTALLITA_LOCK();
    EnterCara();
    return nullptr;
}

const char* PantallitaGameStart(const char* juego, int64_t now_ms) {
    PANTALLITA_LOCK();
    if (juego == nullptr) {
        return PantallitaMissingArgument();
    }
    if (std::strcmp(juego, "esquivar") != 0) {
        return "Invalid juego";
    }
    if (!EnsureCanvas()) {
        return "No memory";
    }
    ResetGame(now_ms);
    InvalidateSource();
    g_mode = PantallitaMode::Juego;
    DrawGame();
    g_dirty = true;
    TouchCommand(now_ms);
    return nullptr;
}

const char* PantallitaGameControl(const char* accion, int64_t now_ms) {
    PANTALLITA_LOCK();
    if (accion == nullptr) {
        return PantallitaMissingArgument();
    }
    if (g_mode != PantallitaMode::Juego) {
        return "No game";
    }
    if (std::strcmp(accion, "izquierda") == 0) {
        if (!g_paused && !g_game_over) {
            g_player_x -= static_cast<float>(kBridgeStepPx);
        }
    } else if (std::strcmp(accion, "derecha") == 0) {
        if (!g_paused && !g_game_over) {
            g_player_x += static_cast<float>(kBridgeStepPx);
        }
    } else if (std::strcmp(accion, "saltar") == 0) {
        Jump();
    } else if (std::strcmp(accion, "pausa") == 0) {
        if (!g_game_over) {
            g_paused = true;
        }
    } else if (std::strcmp(accion, "seguir") == 0) {
        g_paused = false;
        g_last_tick_ms = now_ms;
    } else {
        return "Invalid accion";
    }
    if (g_player_x < 0) {
        g_player_x = 0;
    }
    if (g_player_x > static_cast<float>(kPantallitaWidth - kPlayerW)) {
        g_player_x = static_cast<float>(kPantallitaWidth - kPlayerW);
    }
    DrawGame();
    g_dirty = true;
    TouchCommand(now_ms);
    return nullptr;
}

const char* PantallitaGameStop() {
    PANTALLITA_LOCK();
    EnterCara();
    return nullptr;
}

void PantallitaGetStatus(PantallitaStatus* out) {
    PANTALLITA_LOCK();
    if (out == nullptr) {
        return;
    }
    out->mode = g_mode;
    out->has_game = g_mode == PantallitaMode::Juego;
    out->score = g_mode == PantallitaMode::Juego ? g_score : 0;
    out->lives = g_mode == PantallitaMode::Juego ? g_lives : 0;
    out->paused = g_mode == PantallitaMode::Juego && g_paused;
    out->ultimo = g_mode == PantallitaMode::Juego ? g_ultimo : "ninguno";
    out->sesion = g_session;
    out->hz = g_session ? g_hz : 0;
    out->has_n = g_mode == PantallitaMode::Piezas;
    out->n = out->has_n ? g_tiles_n : 0;
}

int PantallitaFormatStatus(char* out, size_t out_size) {
    PANTALLITA_LOCK();
    if (out == nullptr || out_size == 0) {
        return 0;
    }
    const char* modo = "cara";
    if (g_mode == PantallitaMode::Lienzo) {
        modo = "lienzo";
    } else if (g_mode == PantallitaMode::Juego) {
        modo = "juego";
    } else if (g_mode == PantallitaMode::Piezas) {
        modo = "piezas";
    }
    const bool has_game = g_mode == PantallitaMode::Juego;
    const char* juego = has_game ? "\"esquivar\"" : "null";
    const int score = has_game ? g_score : 0;
    const int lives = has_game ? g_lives : 0;
    const bool paused = has_game && g_paused;
    const char* ultimo = has_game ? g_ultimo : "ninguno";
    char n_field[16];
    if (g_mode == PantallitaMode::Piezas) {
        std::snprintf(n_field, sizeof(n_field), "%d", g_tiles_n);
    } else {
        std::snprintf(n_field, sizeof(n_field), "null");
    }
    return std::snprintf(
        out, out_size,
        "{\"modo\":\"%s\",\"juego\":%s,\"puntaje\":%d,\"vidas\":%d,\"pausado\":%s,\"ultimo\":\"%s\","
        "\"sesion\":%s,\"hz\":%d,\"n\":%s}",
        modo, juego, score, lives, paused ? "true" : "false", ultimo, g_session ? "true" : "false",
        g_session ? g_hz : 0, n_field);
}

void PantallitaNoteContractCommand(int64_t now_ms) {
    PANTALLITA_LOCK();
    if (g_session) {
        g_last_session_cmd_ms = now_ms;
    }
}

void PantallitaTick(int64_t now_ms) {
    PANTALLITA_LOCK();
    if (g_session && g_last_session_cmd_ms > 0 && now_ms - g_last_session_cmd_ms >= kPantallitaCanvasIdleMs) {
        CloseSession();
        EnterCara();
        return;
    }
    if (g_mode == PantallitaMode::Lienzo || g_mode == PantallitaMode::Piezas) {
        if (g_last_cmd_ms > 0 && now_ms - g_last_cmd_ms >= kPantallitaCanvasIdleMs) {
            EnterCara();
        }
        return;
    }
    if (g_mode != PantallitaMode::Juego) {
        return;
    }
    if (g_game_over) {
        if (now_ms - g_game_over_ms >= kPantallitaGameOverHoldMs) {
            EnterCara();
        }
        return;
    }
    if (g_paused) {
        g_last_tick_ms = now_ms;
        return;
    }
    float dt = 0.033f;
    if (g_last_tick_ms > 0 && now_ms > g_last_tick_ms) {
        dt = static_cast<float>(now_ms - g_last_tick_ms) / 1000.0f;
        if (dt > 0.1f) {
            dt = 0.1f;
        }
    }
    g_last_tick_ms = now_ms;

    g_player_x += g_imu_vx * dt;
    if (g_player_x < 0) {
        g_player_x = 0;
    }
    if (g_player_x > static_cast<float>(kPantallitaWidth - kPlayerW)) {
        g_player_x = static_cast<float>(kPantallitaWidth - kPlayerW);
    }

    g_player_vy += kGravity * dt;
    g_player_y += g_player_vy * dt;
    if (g_player_y >= static_cast<float>(kPlayerGroundY)) {
        g_player_y = static_cast<float>(kPlayerGroundY);
        g_player_vy = 0.0f;
    }

    if (g_obstacle_live) {
        g_obstacle_y += g_fall_speed * dt;
        if (now_ms >= g_invuln_until_ms &&
            Overlaps(g_player_x, g_player_y, kPlayerW, kPlayerH, g_obstacle_x, g_obstacle_y, kObstacleW, kObstacleH)) {
            g_lives -= 1;
            g_ultimo = "choque";
            g_invuln_until_ms = now_ms + kHitInvulnMs;
            g_obstacle_live = false;
            if (g_lives <= 0) {
                g_lives = 0;
                g_game_over = true;
                g_game_over_ms = now_ms;
                g_ultimo = "fin";
            } else {
                SpawnObstacle();
            }
        } else if (g_obstacle_y > static_cast<float>(kPantallitaHeight)) {
            g_score += 1;
            g_fall_speed += 8.0f;
            SpawnObstacle();
        }
    }

    DrawGame();
    g_dirty = true;
}

void PantallitaApplyImu(float roll_deg, float pitch_deg, float accel_x, float accel_y, float accel_z,
                        int64_t now_ms) {
    PANTALLITA_LOCK();
    const float mag = std::sqrt(accel_x * accel_x + accel_y * accel_y + accel_z * accel_z);
    if (g_session) {
        g_last_roll = roll_deg;
        g_last_pitch = pitch_deg;
        if (mag > kPantallitaTapAccelThreshold &&
            now_ms - g_last_session_tap_ms >= kPantallitaTapDebounceMs) {
            g_last_session_tap_ms = now_ms;
            g_pending_golpes += 1;
        }
    }
    if (g_mode != PantallitaMode::Juego || g_paused || g_game_over) {
        g_imu_vx = 0.0f;
        return;
    }
    const float mag_roll = std::fabs(roll_deg);
    if (mag_roll <= kPantallitaRollDeadzoneDeg) {
        g_imu_vx = 0.0f;
    } else {
        float t = (mag_roll - kPantallitaRollDeadzoneDeg) / (kPantallitaRollMaxDeg - kPantallitaRollDeadzoneDeg);
        if (t > 1.0f) {
            t = 1.0f;
        }
        g_imu_vx = (roll_deg < 0.0f ? -1.0f : 1.0f) * kMaxMoveSpeed * t;
    }

    if (mag >= kPantallitaTapAccelThreshold && now_ms - g_last_tap_ms >= kPantallitaTapDebounceMs) {
        g_last_tap_ms = now_ms;
        Jump();
        DrawGame();
        g_dirty = true;
    }
}

void PantallitaBridgeLost() {
    PANTALLITA_LOCK();
    CloseSession();
    EnterCara();
}

bool PantallitaWantsDisplay() {
    PANTALLITA_LOCK();
    return g_mode != PantallitaMode::Cara;
}

bool PantallitaDirty() {
    PANTALLITA_LOCK();
    return g_dirty;
}

void PantallitaClearDirty() {
    PANTALLITA_LOCK();
    g_dirty = false;
}

const uint16_t* PantallitaPixels() { return g_pixels; }

void PantallitaCopyPixels(uint16_t* dst) {
    PANTALLITA_LOCK();
    if (dst == nullptr || g_pixels == nullptr) {
        return;
    }
    std::memcpy(dst, g_pixels, static_cast<size_t>(kPixelCount) * sizeof(uint16_t));
}

uint16_t PantallitaRgb565(uint8_t r, uint8_t g, uint8_t b) { return Rgb565(r, g, b); }

uint16_t PantallitaPixelAt(int x, int y) {
    PANTALLITA_LOCK();
    if (g_pixels == nullptr || x < 0 || y < 0 || x >= kPantallitaWidth || y >= kPantallitaHeight) {
        return 0;
    }
    return g_pixels[y * kPantallitaWidth + x];
}

bool PantallitaBuffersHeld() {
    PANTALLITA_LOCK();
    return g_pixels != nullptr || g_source != nullptr;
}

int PantallitaPlayerX() {
    PANTALLITA_LOCK();
    return static_cast<int>(g_player_x);
}
int PantallitaPlayerY() {
    PANTALLITA_LOCK();
    return static_cast<int>(g_player_y);
}
int PantallitaObstacleX() {
    PANTALLITA_LOCK();
    return static_cast<int>(g_obstacle_x);
}
int PantallitaObstacleY() {
    PANTALLITA_LOCK();
    return static_cast<int>(g_obstacle_y);
}
bool PantallitaPlayerJumping() {
    PANTALLITA_LOCK();
    return g_player_y < static_cast<float>(kPlayerGroundY) - 0.5f;
}

bool PantallitaParseOrden(const char* orden, int n, int* out_order) {
    if (orden == nullptr || out_order == nullptr || n < kPantallitaTilesMin || n > kPantallitaTilesMax) {
        return false;
    }
    const int count = n * n;
    bool seen[kPantallitaTilesMax * kPantallitaTilesMax] = {};
    const char* p = orden;
    for (int i = 0; i < count; ++i) {
        if (*p < '0' || *p > '9') {
            return false;
        }
        int value = 0;
        while (*p >= '0' && *p <= '9') {
            value = value * 10 + (*p - '0');
            ++p;
            if (value >= count) {
                return false;
            }
        }
        if (seen[value]) {
            return false;
        }
        seen[value] = true;
        out_order[i] = value;
        if (i + 1 < count) {
            if (*p != ',') {
                return false;
            }
            ++p;
        }
    }
    return *p == '\0';
}

const char* PantallitaDirFromTilt(float roll_deg, float pitch_deg) {
    const float abs_roll = std::fabs(roll_deg);
    const float abs_pitch = std::fabs(pitch_deg);
    if (abs_roll <= kPantallitaRollDeadzoneDeg && abs_pitch <= kPantallitaRollDeadzoneDeg) {
        return "ninguna";
    }
    if (abs_roll >= abs_pitch) {
        return roll_deg < 0.0f ? "izquierda" : "derecha";
    }
    return pitch_deg > 0.0f ? "adelante" : "atras";
}

const char* PantallitaCanvasPhoto(const uint16_t* rgb565, int width, int height, int64_t now_ms) {
    PANTALLITA_LOCK();
    if (rgb565 == nullptr) {
        return "Capture failed";
    }
    if (width != kPantallitaWidth || height != kPantallitaHeight) {
        return "Capture failed";
    }
    uint16_t* next = AllocFrame();
    if (next == nullptr) {
        return "No memory";
    }
    std::memcpy(next, rgb565, static_cast<size_t>(kPixelCount) * sizeof(uint16_t));
    FreeFrame(g_pixels);
    g_pixels = next;
    g_mode = PantallitaMode::Lienzo;
    g_paused = false;
    g_game_over = false;
    g_lives = 0;
    g_score = 0;
    g_ultimo = "ninguno";
    g_obstacle_live = false;
    MarkSourceFromCanvas();
    g_dirty = true;
    TouchCommand(now_ms);
    return nullptr;
}

const char* PantallitaTilesShow(int n, const char* orden, int64_t now_ms) {
    PANTALLITA_LOCK();
    if (orden == nullptr) {
        return PantallitaMissingArgument();
    }
    if (n < kPantallitaTilesMin || n > kPantallitaTilesMax) {
        return "Invalid n";
    }
    int order[kPantallitaTilesMax * kPantallitaTilesMax];
    if (!PantallitaParseOrden(orden, n, order)) {
        return "Invalid orden";
    }
    if (!g_has_source) {
        return "No source";
    }
    if (!g_source_copied) {
        if (g_pixels == nullptr) {
            return "No source";
        }
        if (!EnsureSource()) {
            return "No memory";
        }
        std::memcpy(g_source, g_pixels, static_cast<size_t>(kPixelCount) * sizeof(uint16_t));
        g_source_copied = true;
    }
    if (!EnsureCanvas()) {
        return "No memory";
    }
    const int hole = n * n - 1;
    for (int cell = 0; cell < n * n; ++cell) {
        CopyTile(g_source, g_pixels, n, order[cell], cell, order[cell] == hole);
    }
    g_mode = PantallitaMode::Piezas;
    g_tiles_n = n;
    g_paused = false;
    g_game_over = false;
    g_lives = 0;
    g_score = 0;
    g_ultimo = "ninguno";
    g_obstacle_live = false;
    g_dirty = true;
    TouchCommand(now_ms);
    return nullptr;
}

const char* PantallitaSessionStart(int hz, int64_t now_ms) {
    PANTALLITA_LOCK();
    if (hz < kPantallitaSessionHzMin || hz > kPantallitaSessionHzMax) {
        return "Invalid hz";
    }
    g_session = true;
    g_hz = hz;
    g_seq = 0;
    g_pending_golpes = 0;
    g_last_session_tap_ms = -100000;
    g_last_session_cmd_ms = now_ms;
    return nullptr;
}

const char* PantallitaSessionStop() {
    PANTALLITA_LOCK();
    CloseSession();
    EnterCara();
    return nullptr;
}

const char* PantallitaImuRead(int64_t now_ms, char* out, size_t out_size) {
    PANTALLITA_LOCK();
    if (!g_session) {
        return "No session";
    }
    if (out == nullptr || out_size == 0) {
        return "No session";
    }
    const int seq = g_seq;
    g_seq += 1;
    const int golpes = g_pending_golpes;
    g_pending_golpes = 0;
    const char* dir = PantallitaDirFromTilt(g_last_roll, g_last_pitch);
    const char* modo = "cara";
    if (g_mode == PantallitaMode::Lienzo) {
        modo = "lienzo";
    } else if (g_mode == PantallitaMode::Piezas) {
        modo = "piezas";
    } else if (g_mode == PantallitaMode::Juego) {
        modo = "juego";
    }
    std::snprintf(out, out_size,
                  "{\"ok\":true,\"seq\":%d,\"roll\":%.1f,\"pitch\":%.1f,\"golpe\":%s,\"golpes\":%d,"
                  "\"dir\":\"%s\",\"modo\":\"%s\"}",
                  seq, static_cast<double>(g_last_roll), static_cast<double>(g_last_pitch),
                  golpes > 0 ? "true" : "false", golpes, dir, modo);
    g_last_session_cmd_ms = now_ms;
    return nullptr;
}

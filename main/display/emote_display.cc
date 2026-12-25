        #include "emote_display.h"

// Standard C++ headers
#include <cstring>
#include <memory>
#include <unordered_map>
#include <tuple>
#include <algorithm>
#include <atomic>
#include <cinttypes>

// Standard C headers
#include <sys/time.h>
#include <time.h>

// ESP-IDF headers
#include <esp_log.h>
#include <esp_lcd_panel_io.h>
#include <esp_timer.h>
#include <esp_heap_caps.h>
#include <lvgl.h>

// FreeRTOS headers
#include <freertos/FreeRTOS.h>
#include <freertos/semphr.h>
#include <freertos/task.h>

// Project headers
#include "assets/lang_config.h"
#include "assets.h"
#include "board.h"
#include "gfx.h"
#include "expression_emote.h"
#include "speaker_palette.h"


namespace emote {

// ============================================================================
// Constants and Type Definitions
// ============================================================================

static const char* TAG = "EmoteDisplay";

// ============================================================================
// Forward Declarations
// ============================================================================

class EmoteDisplay;

// ============================================================================
// Helper Functions
// ============================================================================

static std::atomic<int> s_suppress_flush_notify{0};
static SemaphoreHandle_t s_held_draw_done = nullptr;

static bool OnFlushIoReady(const esp_lcd_panel_io_handle_t panel_io,
    esp_lcd_panel_io_event_data_t* const edata, void* user_ctx)
{
    (void)panel_io;
    (void)edata;
    if (s_suppress_flush_notify.load(std::memory_order_acquire) != 0) {
        if (s_held_draw_done != nullptr) {
            BaseType_t woken = pdFALSE;
            xSemaphoreGiveFromISR(s_held_draw_done, &woken);
            if (woken == pdTRUE) {
                portYIELD_FROM_ISR();
            }
        }
        return true;
    }
    emote_handle_t handle = static_cast<emote_handle_t>(user_ctx);
    if (handle) {
        emote_notify_flush_finished(handle);
    }
    return true;
}

// Flush callback for emote
//
// IDF 的 esp_lcd panel_io 不设置 SPI_TRANS_DMA_USE_PSRAM，PSRAM 条带缓冲每次
// flush 都会临时 malloc 一块内部 DMA 副本（spi_master setup_dma_priv_buffer），
// 内存紧张时刷屏失败。这里改为两块持久内部 bounce 缓冲（对应 SPI trans queue
// depth 2，轮转使用），每帧只做 memcpy，不再有临时分配。
static uint16_t* s_flush_bounce[2] = {};
static uint8_t s_flush_bounce_idx = 0;
static size_t s_flush_bounce_size = 0;
static int s_panel_width = 0;
static int s_panel_height = 0;
static SpeakerFace s_speaker_faces[2] = {};
static std::atomic<int> s_speaker_face_published{0};
static std::atomic<int> s_face_mood{static_cast<int>(FaceMood::Open)};
static std::atomic<int> s_grok_logo{1};
static std::atomic<int> s_grok_happy{0};
static std::atomic<int> s_grok_wink{0};
static std::atomic<int> s_keep_cool_stripes{0};
static std::atomic<int> s_grok_pose_left_x{kGrokEyeGlyphLeftX};
static std::atomic<int> s_grok_pose_right_x{kGrokEyeGlyphRightX};
static std::atomic<int> s_grok_pose_left_y{kGrokEyeGlyphY};
static std::atomic<int> s_grok_pose_right_y{kGrokEyeGlyphY};
static std::atomic<int> s_grok_pose_left_scale{100};
static std::atomic<int> s_grok_pose_right_scale{100};
static std::atomic<int> s_follow_eaf{0};
static char s_requested_emotion[24] = "neutral";
static char s_shown_emotion[24] = "neutral";
static std::atomic<int> s_left_eye_open{1};
static std::atomic<int> s_right_eye_open{1};
static int s_left_eye_bright = 0;
static int s_right_eye_bright = 0;
static uint16_t* s_eye_hold = nullptr;
static uint16_t* s_gemi_frame = nullptr;
static uint16_t* s_gemi_painted = nullptr;
static uint8_t* s_gemi_keep = nullptr;
static int* s_gemi_stack = nullptr;
static size_t s_eye_hold_pixels = 0;
static int s_eye_hold_y = 0;
static int s_eye_hold_rows = 0;
static int s_eye_hold_width = 0;
static bool s_eye_frame = false;
static std::atomic<uint64_t> s_keep_preview{0};
static std::atomic<uint64_t> s_keep_camera{0};

static void PublishSpeakerFace(const SpeakerFace& face) {
    const int next = s_speaker_face_published.load(std::memory_order_relaxed) ^ 1;
    s_speaker_faces[next] = face;
    s_speaker_face_published.store(next, std::memory_order_release);
    s_left_eye_open.store(1, std::memory_order_release);
    s_right_eye_open.store(1, std::memory_order_release);
    s_left_eye_bright = 0;
    s_right_eye_bright = 0;
}

static SpeakerFace LoadSpeakerFace() {
    const int current = s_speaker_face_published.load(std::memory_order_acquire);
    return s_speaker_faces[current];
}

static uint64_t PackRect(const PixelRect& rect) {
    const auto field = [](int value) {
        return static_cast<uint64_t>(static_cast<uint16_t>(static_cast<int16_t>(value)));
    };
    return field(rect.x) | (field(rect.y) << 16) | (field(rect.w) << 32) | (field(rect.h) << 48);
}

static PixelRect UnpackRect(uint64_t bits) {
    PixelRect rect;
    rect.x = static_cast<int16_t>(bits & 0xFFFF);
    rect.y = static_cast<int16_t>((bits >> 16) & 0xFFFF);
    rect.w = static_cast<int16_t>((bits >> 32) & 0xFFFF);
    rect.h = static_cast<int16_t>((bits >> 48) & 0xFFFF);
    return rect;
}

static void PublishKeep(bool preview, const PixelRect& rect) {
    const uint64_t bits = PackRect(rect);
    if (preview) {
        s_keep_preview.store(bits, std::memory_order_release);
    } else {
        s_keep_camera.store(bits, std::memory_order_release);
    }
}

static FaceMood LoadFaceMood() {
    return static_cast<FaceMood>(s_face_mood.load(std::memory_order_acquire));
}

static void PublishFaceMood(FaceMood mood) {
    s_face_mood.store(static_cast<int>(mood), std::memory_order_release);
}

static bool LoadGrokLogo() {
    return s_grok_logo.load(std::memory_order_acquire) != 0;
}

static void PublishGrokLogo(bool show) {
    s_grok_logo.store(show ? 1 : 0, std::memory_order_release);
}

static bool LoadGrokHappy() {
    return s_grok_happy.load(std::memory_order_acquire) != 0;
}

static void PublishGrokHappy(bool show) {
    s_grok_happy.store(show ? 1 : 0, std::memory_order_release);
}

static bool LoadGrokWink() {
    return s_grok_wink.load(std::memory_order_acquire) != 0;
}

static void PublishGrokWink(bool show) {
    s_grok_wink.store(show ? 1 : 0, std::memory_order_release);
}

static bool LoadKeepCoolStripes() {
    return s_keep_cool_stripes.load(std::memory_order_acquire) != 0;
}

static void PublishKeepCoolStripes(bool keep) {
    s_keep_cool_stripes.store(keep ? 1 : 0, std::memory_order_release);
}

static void PublishGrokPose(const GrokHappyPose& pose) {
    s_grok_pose_left_x.store(pose.left_x, std::memory_order_release);
    s_grok_pose_right_x.store(pose.right_x, std::memory_order_release);
    s_grok_pose_left_y.store(pose.left_y, std::memory_order_release);
    s_grok_pose_right_y.store(pose.right_y, std::memory_order_release);
    s_grok_pose_left_scale.store(pose.left_scale, std::memory_order_release);
    s_grok_pose_right_scale.store(pose.right_scale, std::memory_order_release);
}

static GrokHappyPose LoadGrokPose() {
    GrokHappyPose pose;
    pose.left_x = s_grok_pose_left_x.load(std::memory_order_acquire);
    pose.right_x = s_grok_pose_right_x.load(std::memory_order_acquire);
    pose.left_y = s_grok_pose_left_y.load(std::memory_order_acquire);
    pose.right_y = s_grok_pose_right_y.load(std::memory_order_acquire);
    pose.left_scale = s_grok_pose_left_scale.load(std::memory_order_acquire);
    pose.right_scale = s_grok_pose_right_scale.load(std::memory_order_acquire);
    return pose;
}

static bool LoadFollowEaf() {
    return s_follow_eaf.load(std::memory_order_acquire) != 0;
}

static void PublishFollowEaf(bool follow) {
    s_follow_eaf.store(follow ? 1 : 0, std::memory_order_release);
}

static void SampleEyeOpenness(uint16_t src, int x, int y) {
    if (PanelPixelLuma(src) < 280) {
        return;
    }
    if (EyeSampleContains(x, y, true)) {
        s_left_eye_bright += 1;
    }
    if (EyeSampleContains(x, y, false)) {
        s_right_eye_bright += 1;
    }
}

static void RecolorFlush(uint16_t* pixels, int width, int rows, int x_start, int y_start) {
    const SpeakerFace face = LoadSpeakerFace();
    if (!face.active || s_panel_height <= 0 || width <= 0 || rows <= 0) {
        return;
    }
    const FaceMood mood = LoadFaceMood();
    const PixelRect preview = UnpackRect(s_keep_preview.load(std::memory_order_acquire));
    const PixelRect camera = UnpackRect(s_keep_camera.load(std::memory_order_acquire));
    const bool left_open = s_left_eye_open.load(std::memory_order_acquire) != 0;
    const bool right_open = s_right_eye_open.load(std::memory_order_acquire) != 0;
    const bool grok_logo = LoadGrokLogo();
    const bool grok_happy = LoadGrokHappy();
    const bool grok_wink = LoadGrokWink();
    const bool follow_eaf = LoadFollowEaf();
    const bool keep_cool_stripes = LoadKeepCoolStripes();
    const GrokHappyPose grok_pose = LoadGrokPose();
    const bool face_wink = FaceIsWinking(s_shown_emotion);
    for (int row = 0; row < rows; ++row) {
        uint16_t* line = pixels + static_cast<size_t>(row) * static_cast<size_t>(width);
        const int y = y_start + row;
        for (int col = 0; col < width; ++col) {
            const uint16_t src = line[col];
            line[col] = RecolorFacePixel(src, x_start + col, y, s_panel_height, face, preview, camera, mood,
                                         left_open, right_open, grok_logo, follow_eaf, grok_happy, nullptr, false,
                                         grok_wink, keep_cool_stripes, grok_pose, GemiEyePose{}, FaceEyeGeom{},
                                         face_wink);
        }
    }
}

static bool FaceHoldsEyeStrips(const SpeakerFace& face) {
    if (!face.active) {
        return false;
    }
    if (face.eyes == EyeStyle::Anime || face.eyes == EyeStyle::Starburst) {
        return true;
    }
    if (face.eyes == EyeStyle::GrokLogo || face.eyes == EyeStyle::Standard) {
        return true;
    }
    return false;
}

static void BeginEyeFrame() {
    s_left_eye_bright = 0;
    s_right_eye_bright = 0;
    s_left_eye_open.store(1, std::memory_order_release);
    s_right_eye_open.store(1, std::memory_order_release);
    if (s_gemi_keep != nullptr && s_panel_width > 0 && s_panel_height > 0) {
        memset(s_gemi_keep, 0, static_cast<size_t>(s_panel_width) * static_cast<size_t>(s_panel_height));
    }
}

static void DecideEyeOpenness() {
    if (LoadFaceMood() == FaceMood::Happy || LoadFaceMood() == FaceMood::Kiss) {
        s_left_eye_open.store(1, std::memory_order_release);
        s_right_eye_open.store(1, std::memory_order_release);
        return;
    }
    if (FaceIsWinking(s_shown_emotion)) {
        bool left_open = true;
        bool right_open = true;
        DecideWinkEyes(s_left_eye_bright, s_right_eye_bright, &left_open, &right_open);
        s_left_eye_open.store(left_open ? 1 : 0, std::memory_order_release);
        s_right_eye_open.store(right_open ? 1 : 0, std::memory_order_release);
        return;
    }
    s_left_eye_open.store(EyeOpenFromBrightCount(s_left_eye_bright) ? 1 : 0, std::memory_order_release);
    s_right_eye_open.store(EyeOpenFromBrightCount(s_right_eye_bright) ? 1 : 0, std::memory_order_release);
}

static void SampleStripEyes(const uint16_t* pixels, int width, int rows, int x_start, int y_start) {
    for (int row = 0; row < rows; ++row) {
        const uint16_t* line = pixels + static_cast<size_t>(row) * static_cast<size_t>(width);
        const int y = y_start + row;
        for (int col = 0; col < width; ++col) {
            SampleEyeOpenness(line[col], x_start + col, y);
        }
    }
}

static bool AppendEyeHold(const uint16_t* pixels, int width, int rows, int y_start) {
    if (s_eye_hold == nullptr || pixels == nullptr || width <= 0 || rows <= 0) {
        return false;
    }
    if (s_eye_hold_rows == 0) {
        s_eye_hold_y = y_start;
        s_eye_hold_width = width;
    }
    if (width != s_eye_hold_width || y_start != s_eye_hold_y + s_eye_hold_rows) {
        return false;
    }
    const size_t next_rows = static_cast<size_t>(s_eye_hold_rows + rows);
    if (next_rows * static_cast<size_t>(width) > s_eye_hold_pixels) {
        return false;
    }
    memcpy(s_eye_hold + static_cast<size_t>(s_eye_hold_rows) * static_cast<size_t>(width), pixels,
           static_cast<size_t>(rows) * static_cast<size_t>(width) * sizeof(uint16_t));
    s_eye_hold_rows += rows;
    return true;
}

static void DrawEyeHold(esp_lcd_panel_handle_t panel) {
    if (s_eye_hold_rows <= 0 || panel == nullptr || s_eye_hold == nullptr) {
        s_eye_hold_rows = 0;
        return;
    }
    DecideEyeOpenness();
    const SpeakerFace held_face = LoadSpeakerFace();
    if (held_face.eyes == EyeStyle::GrokLogo && (LoadGrokLogo() || LoadGrokHappy() || LoadGrokWink()) &&
        s_eye_hold_width > 0) {
        const FaceEyeGeom geom = MeasureFaceEyes(s_eye_hold, s_eye_hold_width, s_eye_hold_rows, s_eye_hold_y);
        GrokHappyPose pose = LoadGrokPose();
        ApplyFaceEyesToGrokPose(&pose, geom, LoadGrokHappy() ? 69 : 72);
        PublishGrokPose(pose);
    }
    if ((held_face.eyes == EyeStyle::Anime || held_face.eyes == EyeStyle::Starburst ||
         held_face.eyes == EyeStyle::Standard || held_face.eyes == EyeStyle::GrokLogo) &&
        s_gemi_frame != nullptr && s_gemi_painted != nullptr && s_gemi_keep != nullptr && s_gemi_stack != nullptr &&
        s_panel_width == 240 && s_eye_hold_width == 240) {
        const int height = s_panel_height;
        for (int i = 0; i < 240 * height; ++i) {
            s_gemi_frame[i] = 0;
        }
        for (int row = 0; row < s_eye_hold_rows; ++row) {
            const int y = s_eye_hold_y + row;
            if (y < 0 || y >= height) {
                continue;
            }
            memcpy(s_gemi_frame + static_cast<size_t>(y) * 240,
                   s_eye_hold + static_cast<size_t>(row) * 240, 240 * sizeof(uint16_t));
        }
        if (held_face.eyes == EyeStyle::Standard) {
            RecolorBotFrame(s_gemi_frame, s_gemi_painted, 240, height, held_face, LoadFaceMood(),
                            s_left_eye_open.load(std::memory_order_acquire) != 0,
                            s_right_eye_open.load(std::memory_order_acquire) != 0, s_shown_emotion, s_gemi_keep,
                            s_gemi_stack, 240 * height);
        } else if (held_face.eyes == EyeStyle::GrokLogo) {
            RecolorGrokFrame(s_gemi_frame, s_gemi_painted, 240, height, held_face,
                             s_left_eye_open.load(std::memory_order_acquire) != 0,
                             s_right_eye_open.load(std::memory_order_acquire) != 0, s_shown_emotion, s_gemi_keep,
                             s_gemi_stack, 240 * height);
        } else {
            RecolorGemiFrame(s_gemi_frame, s_gemi_painted, 240, height, held_face, LoadFaceMood(),
                             s_left_eye_open.load(std::memory_order_acquire) != 0,
                             s_right_eye_open.load(std::memory_order_acquire) != 0, s_gemi_keep, s_gemi_stack,
                             240 * height, s_shown_emotion);
        }
        const PixelRect preview = UnpackRect(s_keep_preview.load(std::memory_order_acquire));
        const PixelRect camera = UnpackRect(s_keep_camera.load(std::memory_order_acquire));
        for (int y = 0; y < height; ++y) {
            for (int x = 0; x < 240; ++x) {
                if (RectContains(preview, x, y) || RectContains(camera, x, y)) {
                    s_gemi_painted[y * 240 + x] = s_gemi_frame[y * 240 + x];
                }
            }
        }
        const int width = s_eye_hold_width;
        const int bounce_rows =
            (width > 0 && s_flush_bounce_size > 0) ? static_cast<int>(s_flush_bounce_size / (sizeof(uint16_t) * static_cast<size_t>(width)))
                                                  : 0;
        if (bounce_rows <= 0 || s_flush_bounce[0] == nullptr || s_flush_bounce[1] == nullptr || s_held_draw_done == nullptr) {
            s_eye_hold_rows = 0;
            return;
        }
        s_suppress_flush_notify.store(1, std::memory_order_release);
        int drawn = 0;
        while (drawn < s_eye_hold_rows) {
            int rows = s_eye_hold_rows - drawn;
            if (rows > bounce_rows) {
                rows = bounce_rows;
            }
            uint16_t* pixels = s_flush_bounce[s_flush_bounce_idx];
            const int y = s_eye_hold_y + drawn;
            memcpy(pixels, s_gemi_painted + static_cast<size_t>(y) * 240,
                   static_cast<size_t>(rows) * 240 * sizeof(uint16_t));
            while (xSemaphoreTake(s_held_draw_done, 0) == pdTRUE) {
            }
            const esp_err_t err = esp_lcd_panel_draw_bitmap(panel, 0, y, width, y + rows, pixels);
            if (err == ESP_OK) {
                if (xSemaphoreTake(s_held_draw_done, pdMS_TO_TICKS(80)) != pdTRUE) {
                    ESP_LOGW(TAG, "held eye strip timed out");
                }
            } else {
                ESP_LOGW(TAG, "held eye strip failed: %s", esp_err_to_name(err));
            }
            s_flush_bounce_idx ^= 1;
            drawn += rows;
        }
        s_suppress_flush_notify.store(0, std::memory_order_release);
        s_eye_hold_rows = 0;
        return;
    }
    const int width = s_eye_hold_width;
    const int bounce_rows =
        (width > 0 && s_flush_bounce_size > 0) ? static_cast<int>(s_flush_bounce_size / (sizeof(uint16_t) * static_cast<size_t>(width)))
                                              : 0;
    if (bounce_rows <= 0 || s_flush_bounce[0] == nullptr || s_flush_bounce[1] == nullptr || s_held_draw_done == nullptr) {
        s_eye_hold_rows = 0;
        return;
    }
    s_suppress_flush_notify.store(1, std::memory_order_release);
    int drawn = 0;
    while (drawn < s_eye_hold_rows) {
        int rows = s_eye_hold_rows - drawn;
        if (rows > bounce_rows) {
            rows = bounce_rows;
        }
        uint16_t* pixels = s_flush_bounce[s_flush_bounce_idx];
        memcpy(pixels, s_eye_hold + static_cast<size_t>(drawn) * static_cast<size_t>(width),
               static_cast<size_t>(rows) * static_cast<size_t>(width) * sizeof(uint16_t));
        const int y = s_eye_hold_y + drawn;
        RecolorFlush(pixels, width, rows, 0, y);
        while (xSemaphoreTake(s_held_draw_done, 0) == pdTRUE) {
        }
        const esp_err_t err = esp_lcd_panel_draw_bitmap(panel, 0, y, width, y + rows, pixels);
        if (err == ESP_OK) {
            if (xSemaphoreTake(s_held_draw_done, pdMS_TO_TICKS(80)) != pdTRUE) {
                ESP_LOGW(TAG, "held eye strip timed out");
            }
        } else {
            ESP_LOGW(TAG, "held eye strip failed: %s", esp_err_to_name(err));
        }
        s_flush_bounce_idx ^= 1;
        drawn += rows;
    }
    s_suppress_flush_notify.store(0, std::memory_order_release);
    s_eye_hold_rows = 0;
}

static void OnFlushCallback(int x_start, int y_start, int x_end, int y_end, const void* data, emote_handle_t handle)
{
    esp_lcd_panel_handle_t panel = (esp_lcd_panel_handle_t)emote_get_user_data(handle);
    if (panel != nullptr) {
        const int rows = y_end - y_start;
        const int width = x_end - x_start;
        const SpeakerFace face = LoadSpeakerFace();
        if (y_start == 0 && s_eye_hold_rows > 0) {
            DrawEyeHold(panel);
        }
        if (y_start == 0) {
            s_eye_frame = FaceHoldsEyeStrips(face) && x_start == 0 && width == s_panel_width && s_eye_hold != nullptr;
            BeginEyeFrame();
        }
        int hold_y0 = kEyeSampleY0;
        int hold_y1 = kEyeSampleY1;
        if (FaceHoldsEyeStrips(face) && s_panel_height > 0) {
            hold_y0 = 0;
            hold_y1 = s_panel_height - 1;
        }
        const bool hold_strip = s_eye_frame && FaceHoldsEyeStrips(face) && y_start <= hold_y1 && y_end > hold_y0;
        if (hold_strip && AppendEyeHold(static_cast<const uint16_t*>(data), width, rows, y_start)) {
            SampleStripEyes(static_cast<const uint16_t*>(data), width, rows, x_start, y_start);
            if (y_end > hold_y1 || y_end >= s_panel_height) {
                DrawEyeHold(panel);
            }
            emote_notify_flush_finished(handle);
            return;
        }
        if (hold_strip) {
            if (s_eye_hold_rows > 0) {
                DrawEyeHold(panel);
            }
            s_eye_frame = false;
        }
        const size_t len = static_cast<size_t>(width) * static_cast<size_t>(rows) * sizeof(uint16_t);
        const void* src = data;
        if (len <= s_flush_bounce_size && s_flush_bounce[0] != nullptr && s_flush_bounce[1] != nullptr) {
            uint16_t* pixels = s_flush_bounce[s_flush_bounce_idx];
            memcpy(pixels, data, len);
            RecolorFlush(pixels, width, rows, x_start, y_start);
            src = pixels;
            s_flush_bounce_idx ^= 1;
        }
        // 刷屏失败（多为内部内存紧张导致 DMA 副本分配失败）不中断渲染流程：
        // GFX 引擎下一帧会重新触发刷屏，此处仅记录并跳过，避免单次失败影响整体。
        esp_err_t err = esp_lcd_panel_draw_bitmap(panel, x_start, y_start, x_end, y_end, src);
        if (err != ESP_OK) {
            ESP_LOGW(TAG, "draw_bitmap failed: %s, frame skipped (will redraw next flush)", esp_err_to_name(err));
        }
    }
}

static void AllocateFlushBounce(size_t buf_pixels)
{
    s_flush_bounce_size = buf_pixels * sizeof(uint16_t);
    for (auto& buf : s_flush_bounce) {
        buf = static_cast<uint16_t*>(heap_caps_malloc(s_flush_bounce_size, MALLOC_CAP_DMA | MALLOC_CAP_INTERNAL));
    }
    if (s_flush_bounce[0] != nullptr && s_flush_bounce[1] != nullptr) {
        ESP_LOGI(TAG, "Flush bounce buffers: 2 x %u bytes (internal DMA)", s_flush_bounce_size);
    } else {
        ESP_LOGW(TAG, "Flush bounce allocation failed, falling back to per-transfer bounce");
        for (auto& buf : s_flush_bounce) {
            heap_caps_free(buf);
            buf = nullptr;
        }
        s_flush_bounce_size = 0;
    }
}

static void FreeFlushBounce()
{
    for (auto& buf : s_flush_bounce) {
        heap_caps_free(buf);
        buf = nullptr;
    }
    s_flush_bounce_size = 0;
    heap_caps_free(s_eye_hold);
    s_eye_hold = nullptr;
    heap_caps_free(s_gemi_frame);
    s_gemi_frame = nullptr;
    heap_caps_free(s_gemi_painted);
    s_gemi_painted = nullptr;
    heap_caps_free(s_gemi_keep);
    s_gemi_keep = nullptr;
    heap_caps_free(s_gemi_stack);
    s_gemi_stack = nullptr;
    s_eye_hold_pixels = 0;
    s_eye_hold_rows = 0;
    if (s_held_draw_done != nullptr) {
        vSemaphoreDelete(s_held_draw_done);
        s_held_draw_done = nullptr;
    }
}

// ============================================================================
// Graphics Initialization Functions
// ============================================================================

static emote_handle_t InitializeEmote(const esp_lcd_panel_handle_t panel, const int width, const int height)
{
    if (!panel) {
        ESP_LOGE(TAG, "Invalid panel");
        return nullptr;
    }

    emote_config_t emote_cfg = {
        .flags = {
            .swap = true,
            .double_buffer = true,
            .buff_dma = false,
            // GFX 条带渲染缓冲放到 PSRAM，降低内部 RAM 压力。
            // 注意不能与 buff_dma 同时开启；flush bounce 仍留在内部 DMA 内存（SPI3 不支持 PSRAM DMA）。
            .buff_spiram = true,
        },
        .gfx_emote = {
            .h_res = width,
            .v_res = height,
            .fps = 30,
        },
        .buffers = {
            .buf_pixels = static_cast<size_t>(width * 16),
        },
        .task = {
            .task_priority = 5,
            .task_stack = 6 * 1024,
            .task_affinity = 0,
            // 渲染任务栈迁到 PSRAM，进一步释放内部 RAM
            .task_stack_in_ext = true,
        },
        .flush_cb = OnFlushCallback,
        .user_data = (void*)panel,
    };

    s_panel_width = width;
    s_panel_height = height;
    emote_handle_t emote_handle = emote_init(&emote_cfg);
    if (!emote_handle) {
        ESP_LOGE(TAG, "Failed to initialize emote");
        return nullptr;
    }

    // 条带缓冲确定后分配持久 SPI bounce（在首次 flush 前完成）
    AllocateFlushBounce(emote_cfg.buffers.buf_pixels);
    s_eye_hold_pixels = static_cast<size_t>(width) * static_cast<size_t>(height);
    s_eye_hold = static_cast<uint16_t*>(heap_caps_malloc(s_eye_hold_pixels * sizeof(uint16_t), MALLOC_CAP_SPIRAM | MALLOC_CAP_8BIT));
    if (s_eye_hold == nullptr) {
        s_eye_hold_pixels = 0;
        ESP_LOGW(TAG, "Eye hold buffer allocation failed");
    }
    const size_t frame_pixels = static_cast<size_t>(width) * static_cast<size_t>(height);
    s_gemi_frame = static_cast<uint16_t*>(heap_caps_malloc(frame_pixels * sizeof(uint16_t), MALLOC_CAP_SPIRAM | MALLOC_CAP_8BIT));
    s_gemi_painted = static_cast<uint16_t*>(heap_caps_malloc(frame_pixels * sizeof(uint16_t), MALLOC_CAP_SPIRAM | MALLOC_CAP_8BIT));
    s_gemi_keep = static_cast<uint8_t*>(heap_caps_malloc(frame_pixels, MALLOC_CAP_SPIRAM | MALLOC_CAP_8BIT));
    s_gemi_stack = static_cast<int*>(heap_caps_malloc(frame_pixels * sizeof(int), MALLOC_CAP_SPIRAM | MALLOC_CAP_8BIT));
    if (s_gemi_frame == nullptr || s_gemi_painted == nullptr || s_gemi_keep == nullptr || s_gemi_stack == nullptr) {
        ESP_LOGW(TAG, "Gemi accessory buffer allocation failed");
    }
    if (s_held_draw_done == nullptr) {
        s_held_draw_done = xSemaphoreCreateBinary();
    }

    return emote_handle;
}

// ============================================================================
// EmoteDisplay Class Implementation
// ============================================================================

EmoteDisplay::EmoteDisplay(const esp_lcd_panel_handle_t panel, const esp_lcd_panel_io_handle_t panel_io,
                           const int width, const int height)
{
    emote_handle_ = InitializeEmote(panel, width, height);

    const esp_lcd_panel_io_callbacks_t cbs = {
        .on_color_trans_done = OnFlushIoReady,
    };
    esp_lcd_panel_io_register_event_callbacks(panel_io, &cbs, emote_handle_);
}

EmoteDisplay::~EmoteDisplay()
{
    // 释放预览定时器
    if (preview_timer_) {
        esp_timer_stop(preview_timer_);
        esp_timer_delete(preview_timer_);
        preview_timer_ = nullptr;
    }
    // 释放预览数据缓冲区
    if (preview_data_) {
        heap_caps_free(preview_data_);
        preview_data_ = nullptr;
        preview_data_size_ = 0;
    }
#if defined(CONFIG_BOARD_TYPE_PUPPY)
    if (canvas_data_) {
        heap_caps_free(canvas_data_);
        canvas_data_ = nullptr;
    }
    canvas_visible_ = false;
#endif
    // 释放 emote 句柄
    if (emote_handle_) {
        FreeFlushBounce();
        emote_deinit(emote_handle_);
        emote_handle_ = nullptr;
    }
    PublishKeep(true, PixelRect{});
    PublishKeep(false, PixelRect{});
}

void EmoteDisplay::SetEmotion(const char* const emotion)
{
    ESP_LOGI(TAG, "SetEmotion: %s", emotion);
    if (emotion && emotion[0] != '\0') {
        std::strncpy(s_requested_emotion, emotion, sizeof(s_requested_emotion) - 1);
        s_requested_emotion[sizeof(s_requested_emotion) - 1] = '\0';
    }
    const SpeakerFace face = LoadSpeakerFace();
    const char* shown = EmotionForSpeaker(face, s_requested_emotion);
    std::strncpy(s_shown_emotion, shown, sizeof(s_shown_emotion) - 1);
    s_shown_emotion[sizeof(s_shown_emotion) - 1] = '\0';
    PublishFaceMood(FaceMoodFromEmotion(shown));
    PublishGrokLogo(face.emotions == EmotionScope::Grok && GrokShowsLogoEyes(shown));
    PublishGrokHappy(face.emotions == EmotionScope::Grok && GrokShowsHappyEyes(shown));
    PublishGrokWink(face.emotions == EmotionScope::Grok && GrokShowsWinkEyes(shown));
    PublishKeepCoolStripes(std::strcmp(shown, "cool") == 0);
    PublishGrokPose(GrokHappyPoseFor(shown));
    PublishFollowEaf(face.eyes == EyeStyle::Anime && GeminiFollowsEaf(shown));
    if (emote_handle_ && shown && strlen(shown) > 0) {
        emote_set_anim_emoji(emote_handle_, shown);
    }
}

void EmoteDisplay::SetChatMessage(const char* const role, const char* const content)
{
    // 不显示对话内容，直接返回
    (void)role;
    (void)content;
}

void EmoteDisplay::SetStatus(const char* const status)
{
    ESP_LOGI(TAG, "SetStatus: %s", status);
    if (emote_handle_ && status && strlen(status) > 0) {
        // 统一使用 EMOTE_MGR_EVT_IDLE，避免设置 icon (没有 icon 资源)
        // LISTENING 原本用 EMOTE_MGR_EVT_LISTEN (设置 icon_mic)
        // SPEAKING 原本用 EMOTE_MGR_EVT_SPEAK (设置 icon_speaker)
        emote_set_event_msg(emote_handle_, EMOTE_MGR_EVT_IDLE, NULL);
    }
}

void EmoteDisplay::ShowNotification(const char* notification, int duration_ms)
{
    ESP_LOGI(TAG, "ShowNotification: %s", notification);
    if (emote_handle_ && notification && strlen(notification) > 0) {
        // 使用 EMOTE_MGR_EVT_IDLE 避免设置 icon_tips (没有 icon 资源)
        emote_set_event_msg(emote_handle_, EMOTE_MGR_EVT_IDLE, notification);
    }
}

void EmoteDisplay::UpdateStatusBar(bool update_all)
{
    ESP_LOGD(TAG, "UpdateStatusBar: %s", update_all ? "true" : "false");
    if (!emote_handle_) {
        return;
    }
}

void EmoteDisplay::SetPowerSaveMode(bool on)
{
    ESP_LOGI(TAG, "SetPowerSaveMode: %s", on ? "ON" : "OFF");
    if (!emote_handle_) {
        return;
    }
}

void EmoteDisplay::SetPreviewImage(const void* image)
{
    if (image) {
        ESP_LOGI(TAG, "SetPreviewImage: Preview image not supported, using default icon");
    }
}

void EmoteDisplay::SetPreviewRgb565(const void* data, int width, int height, int stride)
{
    if (!emote_handle_) {
        return;
    }

    // 如果 data 为空，隐藏预览图像
    if (data == nullptr) {
        if (preview_obj_) {
            emote_lock(emote_handle_);
            gfx_obj_set_visible(preview_obj_, false);
            emote_unlock(emote_handle_);
        }
        if (preview_timer_) {
            esp_timer_stop(preview_timer_);
        }
        PublishKeep(true, PixelRect{});
        ESP_LOGI(TAG, "SetPreviewRgb565: Hide preview");
        return;
    }

    // 先隐藏旧预览，再更新数据后显示，强制 GFX 引擎重新渲染以避免显示旧图像
    emote_lock(emote_handle_);
    if (preview_obj_) {
        gfx_obj_set_visible(preview_obj_, false);
    }
    emote_unlock(emote_handle_);

    // 创建预览图像对象（如果不存在）
    if (!preview_obj_) {
        preview_obj_ = emote_create_obj_by_type(emote_handle_, EMOTE_OBJ_TYPE_IMAGE, "camera_preview");
        if (!preview_obj_) {
            ESP_LOGE(TAG, "Failed to create preview image object");
            return;
        }

        // 创建预览隐藏定时器
        esp_timer_create_args_t timer_args = {
            .callback = [](void* arg) {
                auto display = static_cast<EmoteDisplay*>(arg);
                if (display && display->preview_obj_ && display->emote_handle_) {
                    emote_lock(display->emote_handle_);
                    gfx_obj_set_visible(display->preview_obj_, false);
                    emote_unlock(display->emote_handle_);
                }
                PublishKeep(true, PixelRect{});
            },
            .arg = this,
            .dispatch_method = ESP_TIMER_TASK,
            .name = "preview_timer",
            .skip_unhandled_events = true,
        };
        esp_timer_create(&timer_args, &preview_timer_);
    }

    // 计算数据大小并复制数据（需要字节交换 RGB565 LE -> BE，LCD 需要大端序）
    size_t data_size = height * stride;
    if (preview_data_size_ < data_size) {
        // 重新分配缓冲区
        if (preview_data_) {
            heap_caps_free(preview_data_);
        }
        preview_data_ = (uint8_t*)heap_caps_malloc(data_size, MALLOC_CAP_SPIRAM | MALLOC_CAP_8BIT);
        if (!preview_data_) {
            ESP_LOGE(TAG, "Failed to allocate preview data buffer");
            preview_data_size_ = 0;
            PublishKeep(true, PixelRect{});
            return;
        }
        preview_data_size_ = data_size;
    }
    
    // RGB565 字节交换: 高低字节交换 (LCD 需要大端序)
    const uint16_t* src = reinterpret_cast<const uint16_t*>(data);
    uint16_t* dst = reinterpret_cast<uint16_t*>(preview_data_);
    size_t pixel_count = width * height;
    for (size_t i = 0; i < pixel_count; i++) {
        dst[i] = __builtin_bswap16(src[i]);
    }

    // 设置图像描述符
    preview_img_dsc_.header.magic = 0x19;  // C_ARRAY_HEADER_MAGIC
    preview_img_dsc_.header.cf = GFX_COLOR_FORMAT_RGB565;
    preview_img_dsc_.header.w = width;
    preview_img_dsc_.header.h = height;
    preview_img_dsc_.header.stride = stride;
    preview_img_dsc_.data = preview_data_;
    preview_img_dsc_.data_size = data_size;

    emote_lock(emote_handle_);
    gfx_img_set_src(preview_obj_, &preview_img_dsc_);
    gfx_obj_align(preview_obj_, GFX_ALIGN_CENTER, 0, 0);
    PublishKeep(true, CenteredImageRect(s_panel_width, s_panel_height, width, height));
    gfx_obj_set_visible(preview_obj_, true);
    emote_unlock(emote_handle_);

    // 启动定时器，5秒后自动隐藏
    esp_timer_stop(preview_timer_);
    esp_timer_start_once(preview_timer_, 5000000);  // 5秒

    ESP_LOGI(TAG, "SetPreviewRgb565: %dx%d, stride=%d", width, height, stride);
}

#if defined(CONFIG_BOARD_TYPE_PUPPY)
bool EmoteDisplay::ShowCanvasRgb565(const uint16_t* data)
{
    if (!emote_handle_ || data == nullptr) {
        return false;
    }

    constexpr int kCanvasW = 240;
    constexpr int kCanvasH = 240;
    constexpr int kCanvasStride = kCanvasW * 2;
    const size_t data_size = static_cast<size_t>(kCanvasH) * static_cast<size_t>(kCanvasStride);

    if (!canvas_obj_) {
        canvas_obj_ = emote_create_obj_by_type(emote_handle_, EMOTE_OBJ_TYPE_IMAGE, "pantallita_canvas");
        if (!canvas_obj_) {
            ESP_LOGE(TAG, "Failed to create pantallita canvas object");
            return false;
        }
    }

    if (!canvas_data_) {
        canvas_data_ = static_cast<uint8_t*>(heap_caps_malloc(data_size, MALLOC_CAP_SPIRAM | MALLOC_CAP_8BIT));
        if (!canvas_data_) {
            ESP_LOGE(TAG, "Failed to allocate pantallita canvas buffer");
            return false;
        }
    }

    uint16_t* dst = reinterpret_cast<uint16_t*>(canvas_data_);
    for (int i = 0; i < kCanvasW * kCanvasH; ++i) {
        dst[i] = __builtin_bswap16(data[i]);
    }

    canvas_img_dsc_.header.magic = 0x19;
    canvas_img_dsc_.header.cf = GFX_COLOR_FORMAT_RGB565;
    canvas_img_dsc_.header.w = kCanvasW;
    canvas_img_dsc_.header.h = kCanvasH;
    canvas_img_dsc_.header.stride = kCanvasStride;
    canvas_img_dsc_.data = canvas_data_;
    canvas_img_dsc_.data_size = data_size;

    emote_lock(emote_handle_);
    gfx_obj_set_visible(canvas_obj_, false);
    gfx_img_set_src(canvas_obj_, &canvas_img_dsc_);
    gfx_obj_align(canvas_obj_, GFX_ALIGN_CENTER, 0, 0);
    gfx_obj_set_visible(canvas_obj_, true);
    emote_unlock(emote_handle_);

    PixelRect full;
    full.x = 0;
    full.y = 0;
    full.w = kCanvasW;
    full.h = kCanvasH;
    PublishKeep(true, full);
    canvas_visible_ = true;
    emote_notify_all_refresh(emote_handle_);
    return true;
}

void EmoteDisplay::HideCanvas()
{
    if (canvas_obj_ && emote_handle_) {
        emote_lock(emote_handle_);
        gfx_obj_set_visible(canvas_obj_, false);
        emote_unlock(emote_handle_);
    }
    if (canvas_data_) {
        heap_caps_free(canvas_data_);
        canvas_data_ = nullptr;
    }
    canvas_visible_ = false;
    PublishKeep(true, PixelRect{});
    if (emote_handle_) {
        emote_notify_all_refresh(emote_handle_);
    }
}
#endif

void EmoteDisplay::SetTheme(Theme* const theme)
{
    ESP_LOGI(TAG, "SetTheme: %p", theme);
}

void EmoteDisplay::SetSpeakerFace(const SpeakerFace& face)
{
#if CONFIG_BOARD_TYPE_PUPPY
    PublishSpeakerFace(face);
    SetEmotion(s_requested_emotion);
    RefreshAll();
#else
    (void)face;
#endif
}

bool EmoteDisplay::Lock(const int timeout_ms)
{
    (void)timeout_ms;
    return true;
}

void EmoteDisplay::Unlock()
{
}

bool EmoteDisplay::StopAnimDialog()
{
    ESP_LOGI(TAG, "StopAnimDialog");
    if (emote_handle_) {
        return emote_stop_anim_dialog(emote_handle_);
    }
    return false;
}

bool EmoteDisplay::InsertAnimDialog(const char* emoji_name, uint32_t duration_ms)
{
    ESP_LOGI(TAG, "InsertAnimDialog: %s, %" PRIu32, emoji_name, duration_ms);
    if (emote_handle_ && emoji_name) {
        return emote_insert_anim_dialog(emote_handle_, emoji_name, duration_ms);
    }
    return false;
}

void EmoteDisplay::SetCameraIndicator(bool visible)
{
    camera_indicator_on_ = visible;
    if (!emote_handle_) {
        return;
    }

    emote_lock(emote_handle_);
    if (!camera_indicator_) {
        camera_indicator_ = emote_create_obj_by_type(emote_handle_, EMOTE_OBJ_TYPE_LABEL, "camera_on");
        if (!camera_indicator_) {
            emote_unlock(emote_handle_);
            ESP_LOGE(TAG, "Failed to create camera indicator");
            return;
        }
        const PixelRect badge = CameraBadgeRect(s_panel_width);
        gfx_label_set_text(camera_indicator_, "CAM");
        gfx_label_set_color(camera_indicator_, GFX_COLOR_HEX(0xFFFFFF));
        gfx_label_set_bg_enable(camera_indicator_, true);
        gfx_label_set_bg_color(camera_indicator_, GFX_COLOR_HEX(0x00C853));
        gfx_label_set_text_align(camera_indicator_, GFX_TEXT_ALIGN_CENTER);
        gfx_obj_set_size(camera_indicator_, badge.w, badge.h);
        gfx_obj_align(camera_indicator_, GFX_ALIGN_TOP_MID, 0, badge.y);
    }
    gfx_obj_set_visible(camera_indicator_, camera_indicator_on_);
    emote_unlock(emote_handle_);
    if (camera_indicator_on_ && camera_indicator_ != nullptr) {
        PublishKeep(false, CameraBadgeRect(s_panel_width));
    } else {
        PublishKeep(false, PixelRect{});
    }
}

void EmoteDisplay::RefreshAll()
{
    if (emote_handle_) {
        emote_notify_all_refresh(emote_handle_);
        return;
    }
}

} // namespace emote
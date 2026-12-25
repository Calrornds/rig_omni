#pragma once

#include <stddef.h>
#include <stdint.h>

constexpr int kPantallitaWidth = 240;
constexpr int kPantallitaHeight = 240;
constexpr int kPantallitaOpsMaxChars = 2048;
constexpr int kPantallitaMaxCommands = 48;
constexpr int kPantallitaToolsCallMaxBytes = 4096;
constexpr int kPantallitaTextMaxChars = 24;
constexpr int kPantallitaCanvasIdleMs = 120000;
constexpr int kPantallitaGameOverHoldMs = 3000;
constexpr int kPantallitaTapDebounceMs = 300;
constexpr float kPantallitaTapAccelThreshold = 18.0f;
constexpr float kPantallitaRollDeadzoneDeg = 8.0f;
constexpr float kPantallitaRollMaxDeg = 30.0f;
constexpr int kPantallitaGameLives = 3;
constexpr int kPantallitaSessionHzDefault = 5;
constexpr int kPantallitaSessionHzMin = 5;
constexpr int kPantallitaSessionHzMax = 10;
constexpr int kPantallitaTilesMin = 2;
constexpr int kPantallitaTilesMax = 4;
constexpr int kPantallitaOrdenMaxChars = 64;

enum class PantallitaMode : int {
    Cara = 0,
    Lienzo = 1,
    Juego = 2,
    Piezas = 3,
};

struct PantallitaStatus {
    PantallitaMode mode;
    bool has_game;
    int score;
    int lives;
    bool paused;
    const char* ultimo;
    bool sesion;
    int hz;
    int n;
    bool has_n;
};

void PantallitaReset();
const char* PantallitaMissingArgument();
bool PantallitaToolsCallTooBig(size_t call_bytes);

const char* PantallitaCanvasShow(const char* ops, int64_t now_ms, int* commands_out);
const char* PantallitaCanvasClose();
const char* PantallitaCanvasPhoto(const uint16_t* rgb565, int width, int height, int64_t now_ms);
const char* PantallitaTilesShow(int n, const char* orden, int64_t now_ms);
const char* PantallitaGameStart(const char* juego, int64_t now_ms);
const char* PantallitaGameControl(const char* accion, int64_t now_ms);
const char* PantallitaGameStop();
const char* PantallitaSessionStart(int hz, int64_t now_ms);
const char* PantallitaSessionStop();
const char* PantallitaImuRead(int64_t now_ms, char* out, size_t out_size);
void PantallitaGetStatus(PantallitaStatus* out);
int PantallitaFormatStatus(char* out, size_t out_size);
void PantallitaNoteContractCommand(int64_t now_ms);

void PantallitaTick(int64_t now_ms);
void PantallitaApplyImu(float roll_deg, float pitch_deg, float accel_x, float accel_y, float accel_z,
                        int64_t now_ms);
void PantallitaBridgeLost();

bool PantallitaWantsDisplay();
bool PantallitaDirty();
void PantallitaClearDirty();
const uint16_t* PantallitaPixels();
void PantallitaCopyPixels(uint16_t* dst);
uint16_t PantallitaRgb565(uint8_t r, uint8_t g, uint8_t b);
uint16_t PantallitaPixelAt(int x, int y);
bool PantallitaBuffersHeld();

int PantallitaPlayerX();
int PantallitaPlayerY();
int PantallitaObstacleX();
int PantallitaObstacleY();
bool PantallitaPlayerJumping();

bool PantallitaParseOrden(const char* orden, int n, int* out_order);
const char* PantallitaDirFromTilt(float roll_deg, float pitch_deg);

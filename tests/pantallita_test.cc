#include "pantallita.h"

#include <cstring>
#include <iostream>
#include <string>

namespace {

int failures = 0;

void Expect(bool condition, const char* name) {
    if (condition) {
        std::cout << "ok " << name << "\n";
        return;
    }
    std::cout << "FAIL " << name << "\n";
    failures++;
}

bool StatusHas(const char* json, const char* fragment) {
    return std::strstr(json, fragment) != nullptr;
}

}  // namespace

int main() {
    std::cout << std::unitbuf;
    PantallitaReset();

    int commands = -1;
    Expect(PantallitaCanvasShow("clear,#102030;pixel,10,20,#FF0000;line,0,0,10,0,#00FF00;"
                                "rect,30,40,8,6,#0000FF;circle,80,80,5,#FFFFFF;"
                                "text,4,4,#FFFF00,Hola",
                                1000, &commands) == nullptr &&
               commands == 6,
           "canvas_show grammar");
    Expect(PantallitaCanvasShow("clear,#102030", 1001, &commands) == nullptr, "clear only");
    Expect(PantallitaPixelAt(0, 0) == PantallitaRgb565(0x10, 0x20, 0x30), "clear fills");
    Expect(PantallitaCanvasShow("clear,#102030;pixel,10,20,#FF0000;line,0,0,10,0,#00FF00;"
                                "rect,30,40,8,6,#0000FF;circle,80,80,5,#FFFFFF;"
                                "text,4,4,#FFFF00,Hola",
                                1002, &commands) == nullptr,
           "redraw grammar");
    Expect(PantallitaPixelAt(10, 20) == PantallitaRgb565(0xFF, 0x00, 0x00), "pixel");
    Expect(PantallitaPixelAt(5, 0) == PantallitaRgb565(0x00, 0xFF, 0x00), "line");
    Expect(PantallitaPixelAt(31, 41) == PantallitaRgb565(0x00, 0x00, 0xFF), "rect fill");
    Expect(PantallitaPixelAt(80, 80) == PantallitaRgb565(0xFF, 0xFF, 0xFF), "circle fill");
    Expect(PantallitaPixelAt(4, 4) != PantallitaRgb565(0x10, 0x20, 0x30), "text paints");
    Expect(PantallitaWantsDisplay(), "canvas stays visible");

    const uint16_t before = PantallitaPixelAt(10, 20);
    Expect(PantallitaCanvasShow("pixel,10,20", 1100, &commands) != nullptr, "missing color");
    Expect(PantallitaPixelAt(10, 20) == before, "invalid ops keeps screen");
    Expect(PantallitaCanvasShow("nope,1,2,#FFFFFF", 1100, &commands) != nullptr, "unknown command");
    Expect(PantallitaCanvasShow("pixel,240,0,#FFFFFF", 1100, &commands) != nullptr, "coord 240");
    Expect(PantallitaCanvasShow("pixel,-1,0,#FFFFFF", 1100, &commands) != nullptr, "coord neg");
    Expect(PantallitaCanvasShow("rect,0,0,0,4,#FFFFFF", 1100, &commands) != nullptr, "w 0");
    Expect(PantallitaCanvasShow("circle,10,10,241,#FFFFFF", 1100, &commands) != nullptr, "r 241");
    Expect(PantallitaCanvasShow("pixel,1,1,#GG0000", 1100, &commands) != nullptr, "bad color");
    Expect(PantallitaCanvasShow("text,0,0,#FFFFFF,abcdefghijklmnopqrstuvwxy", 1100, &commands) != nullptr,
           "text 25");
    Expect(PantallitaCanvasShow(nullptr, 1100, &commands) != nullptr, "ops missing");

    std::string too_long(kPantallitaOpsMaxChars + 1, 'a');
    Expect(PantallitaCanvasShow(too_long.c_str(), 1100, &commands) != nullptr, "ops 2049");

    std::string many = "clear,#000000";
    for (int i = 0; i < 48; ++i) {
        many += ";pixel,1,1,#FFFFFF";
    }
    Expect(PantallitaCanvasShow(many.c_str(), 1100, &commands) != nullptr, "49 commands");
    Expect(PantallitaToolsCallTooBig(4097), "tools/call 4097");
    Expect(!PantallitaToolsCallTooBig(4096), "tools/call 4096");

    Expect(PantallitaCanvasShow("rect,230,230,20,20,#FF00FF", 1200, &commands) == nullptr, "clip rect");
    Expect(PantallitaPixelAt(239, 239) == PantallitaRgb565(0xFF, 0x00, 0xFF), "clip draws edge");

    char status[256];
    PantallitaFormatStatus(status, sizeof(status));
    Expect(StatusHas(status, "\"modo\":\"lienzo\""), "status lienzo");
    Expect(StatusHas(status, "\"juego\":null"), "status juego null");

    PantallitaTick(1200 + kPantallitaCanvasIdleMs - 1);
    Expect(PantallitaWantsDisplay(), "canvas before 120s");
    PantallitaTick(1200 + kPantallitaCanvasIdleMs);
    PantallitaFormatStatus(status, sizeof(status));
    Expect(StatusHas(status, "\"modo\":\"cara\""), "canvas idle 120s");
    Expect(!PantallitaWantsDisplay(), "idle hides canvas");

    Expect(PantallitaCanvasShow("clear,#000000", 2000, &commands) == nullptr, "show again");
    Expect(PantallitaCanvasClose() == nullptr, "canvas_close");
    PantallitaFormatStatus(status, sizeof(status));
    Expect(StatusHas(status, "\"modo\":\"cara\""), "close to cara");

    Expect(PantallitaGameStart("otro", 3000) != nullptr, "juego invalid");
    Expect(PantallitaGameStart("esquivar", 3000) == nullptr, "game_start");
    PantallitaFormatStatus(status, sizeof(status));
    Expect(StatusHas(status, "\"modo\":\"juego\""), "status juego");
    Expect(StatusHas(status, "\"juego\":\"esquivar\""), "status esquivar");
    Expect(StatusHas(status, "\"vidas\":3"), "3 vidas");
    Expect(StatusHas(status, "\"puntaje\":0"), "puntaje 0");
    Expect(StatusHas(status, "\"pausado\":false"), "no pausa");
    Expect(StatusHas(status, "\"ultimo\":\"ninguno\""), "ultimo ninguno");

    Expect(PantallitaGameControl("arriba", 3100) != nullptr, "accion invalid");
    const int x0 = PantallitaPlayerX();
    Expect(PantallitaGameControl("derecha", 3100) == nullptr, "derecha");
    Expect(PantallitaPlayerX() > x0, "moved right");
    Expect(PantallitaGameControl("izquierda", 3200) == nullptr, "izquierda");
    Expect(PantallitaGameControl("saltar", 3300) == nullptr, "saltar");
    PantallitaFormatStatus(status, sizeof(status));
    Expect(StatusHas(status, "\"ultimo\":\"salto\""), "ultimo salto");
    PantallitaTick(3400);
    Expect(PantallitaPlayerJumping(), "jump lifts player");

    Expect(PantallitaGameControl("pausa", 3500) == nullptr, "pausa");
    const int y_paused = PantallitaPlayerY();
    PantallitaTick(4000);
    Expect(PantallitaPlayerY() == y_paused, "pause freezes");
    PantallitaFormatStatus(status, sizeof(status));
    Expect(StatusHas(status, "\"pausado\":true"), "status pausado");
    Expect(PantallitaGameControl("seguir", 4100) == nullptr, "seguir");

    PantallitaReset();
    PantallitaGameStart("esquivar", 5000);
    const int x_imu = PantallitaPlayerX();
    PantallitaApplyImu(0.0f, 0.0f, 0.0f, 0.0f, 9.8f, 5010);
    PantallitaTick(5100);
    Expect(PantallitaPlayerX() == x_imu, "roll deadzone");
    PantallitaApplyImu(30.0f, 0.0f, 0.0f, 0.0f, 9.8f, 5200);
    PantallitaTick(5300);
    Expect(PantallitaPlayerX() > x_imu, "roll moves");
    PantallitaApplyImu(0.0f, 0.0f, 0.0f, 0.0f, 20.0f, 5400);
    PantallitaFormatStatus(status, sizeof(status));
    Expect(StatusHas(status, "\"ultimo\":\"salto\""), "tap jump");
    const int y_jump = PantallitaPlayerY();
    PantallitaApplyImu(0.0f, 0.0f, 0.0f, 0.0f, 20.0f, 5500);
    Expect(PantallitaPlayerY() == y_jump, "tap debounce 300ms");

    PantallitaReset();
    PantallitaGameStart("esquivar", 6000);
    // Force a collision by parking the player under a falling obstacle.
    for (int i = 0; i < 400 && PantallitaWantsDisplay(); ++i) {
        const int ox = PantallitaObstacleX();
        while (PantallitaPlayerX() + 4 < ox) {
            PantallitaGameControl("derecha", 6000 + i);
        }
        while (PantallitaPlayerX() > ox + 4) {
            PantallitaGameControl("izquierda", 6000 + i);
        }
        PantallitaTick(6100 + i * 40);
        PantallitaFormatStatus(status, sizeof(status));
        if (StatusHas(status, "\"ultimo\":\"choque\"") || StatusHas(status, "\"ultimo\":\"fin\"")) {
            break;
        }
    }
    PantallitaFormatStatus(status, sizeof(status));
    Expect(StatusHas(status, "\"ultimo\":\"choque\"") || StatusHas(status, "\"vidas\":2"),
           "collision costs life");

    PantallitaReset();
    PantallitaGameStart("esquivar", 7000);
    int guard = 0;
    while (PantallitaWantsDisplay() && guard < 2000) {
        const int ox = PantallitaObstacleX();
        while (PantallitaPlayerX() + 4 < ox) {
            PantallitaGameControl("derecha", 7000);
        }
        while (PantallitaPlayerX() > ox + 4) {
            PantallitaGameControl("izquierda", 7000);
        }
        PantallitaTick(7100 + guard * 40);
        ++guard;
        PantallitaFormatStatus(status, sizeof(status));
        if (StatusHas(status, "\"ultimo\":\"fin\"")) {
            break;
        }
    }
    Expect(StatusHas(status, "\"ultimo\":\"fin\""), "game over");
    Expect(StatusHas(status, "\"vidas\":0"), "zero lives");
    Expect(PantallitaWantsDisplay(), "score held 3s");
    PantallitaTick(7100 + guard * 40 + kPantallitaGameOverHoldMs);
    PantallitaFormatStatus(status, sizeof(status));
    Expect(StatusHas(status, "\"modo\":\"cara\""), "game over returns cara");

    PantallitaReset();
    PantallitaGameStart("esquivar", 8000);
    // Dodge: stay far from obstacle and wait for score.
    guard = 0;
    int scored = 0;
    while (guard < 400) {
        const int ox = PantallitaObstacleX();
        if (ox < 120) {
            while (PantallitaPlayerX() < 200) {
                PantallitaGameControl("derecha", 8000);
            }
        } else {
            while (PantallitaPlayerX() > 10) {
                PantallitaGameControl("izquierda", 8000);
            }
        }
        PantallitaTick(8100 + guard * 40);
        PantallitaFormatStatus(status, sizeof(status));
        if (StatusHas(status, "\"puntaje\":1") || StatusHas(status, "\"puntaje\":2")) {
            scored = 1;
            break;
        }
        ++guard;
    }
    Expect(scored == 1, "score on dodge");

    PantallitaGameStart("esquivar", 9000);
    Expect(PantallitaGameControl("saltar", 9000) == nullptr, "control during game");
    PantallitaGameStop();
    Expect(PantallitaGameControl("saltar", 9100) != nullptr, "control without game");
    PantallitaFormatStatus(status, sizeof(status));
    Expect(StatusHas(status, "\"modo\":\"cara\""), "game_stop cara");

    PantallitaGameStart("esquivar", 9200);
    PantallitaCanvasShow("clear,#010101", 9300, &commands);
    PantallitaFormatStatus(status, sizeof(status));
    Expect(StatusHas(status, "\"modo\":\"lienzo\""), "canvas_show ends game");

    PantallitaGameStart("esquivar", 9400);
    PantallitaBridgeLost();
    PantallitaFormatStatus(status, sizeof(status));
    Expect(StatusHas(status, "\"modo\":\"cara\""), "bridge lost");

    PantallitaCanvasShow("clear,#000000", 9500, &commands);
    PantallitaBridgeLost();
    Expect(!PantallitaWantsDisplay(), "bridge lost closes canvas");

    PantallitaReset();
    Expect(PantallitaSessionStart(4, 10000) != nullptr, "hz 4");
    Expect(PantallitaSessionStart(11, 10000) != nullptr, "hz 11");
    Expect(PantallitaSessionStart(kPantallitaSessionHzDefault, 10000) == nullptr, "session default hz");
    PantallitaFormatStatus(status, sizeof(status));
    Expect(StatusHas(status, "\"sesion\":true"), "status sesion");
    Expect(StatusHas(status, "\"hz\":5"), "status hz 5");
    Expect(StatusHas(status, "\"n\":null"), "status n null");
    Expect(StatusHas(status, "\"modo\":\"cara\""), "session keeps cara");
    Expect(!PantallitaWantsDisplay(), "session does not change screen");

    char imu[192];
    Expect(PantallitaImuRead(10010, imu, sizeof(imu)) == nullptr, "imu_read first");
    Expect(StatusHas(imu, "\"seq\":0"), "seq starts 0");
    Expect(StatusHas(imu, "\"golpe\":false"), "no golpe yet");
    Expect(StatusHas(imu, "\"dir\":\"ninguna\""), "dir deadzone");
    Expect(PantallitaImuRead(10020, imu, sizeof(imu)) == nullptr, "imu_read second");
    Expect(StatusHas(imu, "\"seq\":1"), "seq increments");

    PantallitaApplyImu(-12.34f, 1.2f, 0.0f, 0.0f, 9.8f, 10030);
    Expect(PantallitaImuRead(10040, imu, sizeof(imu)) == nullptr, "imu_read tilt");
    Expect(StatusHas(imu, "\"roll\":-12.3"), "roll 1 decimal");
    Expect(StatusHas(imu, "\"pitch\":1.2"), "pitch 1 decimal");
    Expect(StatusHas(imu, "\"dir\":\"izquierda\""), "dir izquierda");

    PantallitaApplyImu(12.0f, 0.0f, 0.0f, 0.0f, 9.8f, 10050);
    Expect(PantallitaImuRead(10060, imu, sizeof(imu)) == nullptr, "imu derecha");
    Expect(StatusHas(imu, "\"dir\":\"derecha\""), "dir derecha");
    PantallitaApplyImu(1.0f, 11.0f, 0.0f, 0.0f, 9.8f, 10070);
    Expect(PantallitaImuRead(10080, imu, sizeof(imu)) == nullptr, "imu adelante");
    Expect(StatusHas(imu, "\"dir\":\"adelante\""), "dir adelante");
    PantallitaApplyImu(1.0f, -11.0f, 0.0f, 0.0f, 9.8f, 10090);
    Expect(PantallitaImuRead(10100, imu, sizeof(imu)) == nullptr, "imu atras");
    Expect(StatusHas(imu, "\"dir\":\"atras\""), "dir atras");
    PantallitaApplyImu(8.0f, -8.0f, 0.0f, 0.0f, 9.8f, 10110);
    Expect(PantallitaImuRead(10120, imu, sizeof(imu)) == nullptr, "imu deadzone edge");
    Expect(StatusHas(imu, "\"dir\":\"ninguna\""), "8 deg still deadzone");

    Expect(std::strcmp(PantallitaDirFromTilt(-9.0f, 3.0f), "izquierda") == 0, "dir helper izquierda");
    Expect(std::strcmp(PantallitaDirFromTilt(9.0f, 20.0f), "adelante") == 0, "dir helper mayor pitch");

    PantallitaApplyImu(0.0f, 0.0f, 0.0f, 0.0f, 18.0f, 10200);
    Expect(PantallitaImuRead(10210, imu, sizeof(imu)) == nullptr, "tap equal threshold");
    Expect(StatusHas(imu, "\"golpes\":0"), "threshold is exclusive");
    PantallitaApplyImu(0.0f, 0.0f, 0.0f, 0.0f, 18.1f, 10220);
    PantallitaApplyImu(0.0f, 0.0f, 0.0f, 0.0f, 19.0f, 10300);
    Expect(PantallitaImuRead(10310, imu, sizeof(imu)) == nullptr, "tap debounce read");
    Expect(StatusHas(imu, "\"golpe\":true"), "golpe true");
    Expect(StatusHas(imu, "\"golpes\":1"), "debounce counts once");
    Expect(PantallitaImuRead(10320, imu, sizeof(imu)) == nullptr, "golpes consumed");
    Expect(StatusHas(imu, "\"golpes\":0"), "consumed golpes");
    PantallitaApplyImu(0.0f, 0.0f, 0.0f, 0.0f, 19.0f, 10530);
    Expect(PantallitaImuRead(10540, imu, sizeof(imu)) == nullptr, "second tap after 300ms");
    Expect(StatusHas(imu, "\"golpes\":1"), "second tap counted");

    Expect(PantallitaSessionStart(8, 10600) == nullptr, "session restart hz");
    PantallitaFormatStatus(status, sizeof(status));
    Expect(StatusHas(status, "\"hz\":8"), "hz updated");
    Expect(PantallitaImuRead(10610, imu, sizeof(imu)) == nullptr, "seq reset");
    Expect(StatusHas(imu, "\"seq\":0"), "seq back to 0");

    Expect(PantallitaSessionStop() == nullptr, "session_stop");
    PantallitaFormatStatus(status, sizeof(status));
    Expect(StatusHas(status, "\"sesion\":false"), "session closed");
    Expect(StatusHas(status, "\"hz\":0"), "hz 0");
    Expect(StatusHas(status, "\"modo\":\"cara\""), "session_stop cara");
    Expect(PantallitaImuRead(10700, imu, sizeof(imu)) != nullptr, "imu_read without session");
    Expect(PantallitaSessionStop() == nullptr, "session_stop idempotent");

    PantallitaReset();
    PantallitaApplyImu(20.0f, 0.0f, 0.0f, 0.0f, 9.8f, 11000);
    Expect(PantallitaImuRead(11010, imu, sizeof(imu)) != nullptr, "no session no record");
    PantallitaGameStart("esquivar", 11100);
    const int x_out = PantallitaPlayerX();
    PantallitaApplyImu(0.0f, 15.0f, 0.0f, 0.0f, 9.8f, 11110);
    PantallitaTick(11200);
    Expect(PantallitaPlayerX() == x_out, "pitch ignored outside session game");
    PantallitaReset();

    uint16_t photo[kPantallitaWidth * kPantallitaHeight];
    for (int y = 0; y < kPantallitaHeight; ++y) {
        for (int x = 0; x < kPantallitaWidth; ++x) {
            photo[y * kPantallitaWidth + x] = static_cast<uint16_t>((x << 8) | y);
        }
    }
    Expect(PantallitaCanvasPhoto(nullptr, 240, 240, 12000) != nullptr, "photo null");
    Expect(!PantallitaWantsDisplay(), "failed photo keeps cara");
    Expect(PantallitaCanvasPhoto(photo, 239, 240, 12000) != nullptr, "photo bad size");
    Expect(PantallitaCanvasPhoto(photo, 240, 240, 12010) == nullptr, "canvas_photo");
    Expect(PantallitaPixelAt(3, 7) == static_cast<uint16_t>((3 << 8) | 7), "photo copied");
    PantallitaFormatStatus(status, sizeof(status));
    Expect(StatusHas(status, "\"modo\":\"lienzo\""), "photo lienzo");
    Expect(PantallitaBuffersHeld(), "photo holds buffer");

    Expect(PantallitaTilesShow(1, "0", 12100) != nullptr, "n 1");
    Expect(PantallitaTilesShow(5, "0,1,2,3,4,5,6,7,8,9,10,11,12,13,14,15,16,17,18,19,20,21,22,23,24", 12100) !=
               nullptr,
           "n 5");
    Expect(PantallitaTilesShow(3, "0,1,2,3,4,5,6,7", 12100) != nullptr, "orden short");
    Expect(PantallitaTilesShow(3, "0,1,2,3,4,5,6,7,7", 12100) != nullptr, "orden repeat");
    Expect(PantallitaTilesShow(3, "0, 1,2,3,4,5,6,7,8", 12100) != nullptr, "orden spaces");
    Expect(PantallitaTilesShow(3, "0,1,2,3,4,5,6,7,9", 12100) != nullptr, "orden range");
    Expect(PantallitaPixelAt(3, 7) == static_cast<uint16_t>((3 << 8) | 7), "invalid tiles keep photo");

    Expect(PantallitaTilesShow(2, "1,0,3,2", 12200) == nullptr, "tiles 2x2");
    PantallitaFormatStatus(status, sizeof(status));
    Expect(StatusHas(status, "\"modo\":\"piezas\""), "status piezas");
    Expect(StatusHas(status, "\"n\":2"), "status n 2");
    Expect(PantallitaPixelAt(0, 0) == photo[0 * kPantallitaWidth + 120], "tile 1 moved to 0");
    Expect(PantallitaPixelAt(120, 0) == photo[0], "tile 0 moved to 1");
    Expect(PantallitaPixelAt(0, 120) == 0, "hole is black");
    Expect(PantallitaTilesShow(2, "0,1,2,3", 12300) == nullptr, "tiles from source");
    Expect(PantallitaPixelAt(0, 0) == photo[0], "source restored order");
    Expect(PantallitaPixelAt(120, 120) == 0, "hole still black");
    Expect(PantallitaTilesShow(3, "0,1,2,3,4,5,6,7,8", 12310) == nullptr, "tiles 3x3");
    Expect(PantallitaPixelAt(0, 0) == photo[0], "3x3 identity");
    Expect(PantallitaPixelAt(160, 160) == 0, "3x3 hole");
    Expect(PantallitaTilesShow(4, "0,1,2,3,4,5,6,7,8,9,10,11,12,13,14,15", 12320) == nullptr, "tiles 4x4");
    Expect(PantallitaPixelAt(180, 180) == 0, "4x4 hole");
    Expect(PantallitaCanvasPhoto(photo, 240, 240, 12330) == nullptr, "photo restores source");

    Expect(PantallitaCanvasShow("clear,#112233", 12400, &commands) == nullptr, "canvas_show replaces tiles");
    PantallitaFormatStatus(status, sizeof(status));
    Expect(StatusHas(status, "\"modo\":\"lienzo\""), "show after tiles");
    Expect(PantallitaTilesShow(2, "0,1,2,3", 12500) == nullptr, "tiles from canvas_show");
    Expect(PantallitaPixelAt(10, 10) == PantallitaRgb565(0x11, 0x22, 0x33), "tiles use show source");

    PantallitaGameStart("esquivar", 12600);
    Expect(PantallitaTilesShow(2, "0,1,2,3", 12610) != nullptr, "tiles without source after game");
    PantallitaCanvasPhoto(photo, 240, 240, 12700);
    PantallitaGameStart("esquivar", 12800);
    PantallitaFormatStatus(status, sizeof(status));
    Expect(StatusHas(status, "\"modo\":\"juego\""), "game replaces photo");

    PantallitaCanvasPhoto(photo, 240, 240, 12900);
    Expect(PantallitaCanvasClose() == nullptr, "close tiles source");
    Expect(!PantallitaBuffersHeld(), "close frees buffers");
    Expect(PantallitaTilesShow(2, "0,1,2,3", 12910) != nullptr, "tiles after close");

    PantallitaSessionStart(5, 13000);
    PantallitaCanvasPhoto(photo, 240, 240, 13010);
    PantallitaTilesShow(2, "0,1,3,2", 13020);
    Expect(PantallitaCanvasClose() == nullptr, "canvas_close keeps session");
    PantallitaFormatStatus(status, sizeof(status));
    Expect(StatusHas(status, "\"sesion\":true"), "close keeps sesion");
    Expect(StatusHas(status, "\"modo\":\"cara\""), "close tiles to cara");
    Expect(!PantallitaBuffersHeld(), "close tiles frees buffers");

    PantallitaCanvasPhoto(photo, 240, 240, 13100);
    PantallitaTick(13100 + kPantallitaCanvasIdleMs);
    Expect(!PantallitaWantsDisplay(), "piezas/lienzo idle");
    Expect(!PantallitaBuffersHeld(), "idle frees buffers");

    PantallitaSessionStart(5, 14000);
    PantallitaCanvasPhoto(photo, 240, 240, 14010);
    PantallitaTick(14010 + kPantallitaCanvasIdleMs - 1);
    Expect(PantallitaWantsDisplay(), "session before 120s");
    PantallitaTick(14010 + kPantallitaCanvasIdleMs);
    PantallitaFormatStatus(status, sizeof(status));
    Expect(StatusHas(status, "\"sesion\":false"), "session idle closes");
    Expect(StatusHas(status, "\"modo\":\"cara\""), "session idle cara");
    Expect(!PantallitaBuffersHeld(), "session idle frees");

    PantallitaSessionStart(5, 15000);
    PantallitaCanvasPhoto(photo, 240, 240, 15010);
    PantallitaBridgeLost();
    PantallitaFormatStatus(status, sizeof(status));
    Expect(StatusHas(status, "\"sesion\":false"), "bridge closes session");
    Expect(!PantallitaBuffersHeld(), "bridge frees buffers");

    PantallitaReset();
    Expect(PantallitaTilesShow(2, "0,1,2,3", 16000) != nullptr, "tiles without source");

    int order[4];
    Expect(PantallitaParseOrden("0,1,2,3", 2, order) && order[0] == 0 && order[3] == 3, "parse orden");
    Expect(!PantallitaParseOrden("0,1,2,2", 2, order), "parse repeat");

    if (failures != 0) {
        std::cout << failures << " failed\n";
        return 1;
    }
    std::cout << "all passed\n";
    return 0;
}

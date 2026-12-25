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
    PantallitaApplyImu(0.0f, 0.0f, 0.0f, 9.8f, 5010);
    PantallitaTick(5100);
    Expect(PantallitaPlayerX() == x_imu, "roll deadzone");
    PantallitaApplyImu(30.0f, 0.0f, 0.0f, 9.8f, 5200);
    PantallitaTick(5300);
    Expect(PantallitaPlayerX() > x_imu, "roll moves");
    PantallitaApplyImu(0.0f, 0.0f, 0.0f, 20.0f, 5400);
    PantallitaFormatStatus(status, sizeof(status));
    Expect(StatusHas(status, "\"ultimo\":\"salto\""), "tap jump");
    const int y_jump = PantallitaPlayerY();
    PantallitaApplyImu(0.0f, 0.0f, 0.0f, 20.0f, 5500);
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

    if (failures != 0) {
        std::cout << failures << " failed\n";
        return 1;
    }
    std::cout << "all passed\n";
    return 0;
}

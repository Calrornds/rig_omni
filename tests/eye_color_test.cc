#include "eye_color.h"

#include <cstring>
#include <fstream>
#include <iostream>
#include <iterator>
#include <string>

#ifdef _WIN32
#include <windows.h>
#endif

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

bool SameFace(const SpeakerFace& a, const SpeakerFace& b) {
    return a.background == b.background && a.foreground == b.foreground && a.background_to == b.background_to &&
           a.gradient == b.gradient && a.active == b.active && a.eyes == b.eyes && a.emotions == b.emotions;
}

SpeakerFace Sentinel() {
    SpeakerFace face;
    face.background = 0x111111;
    face.foreground = 0x222222;
    face.gradient = true;
    face.active = false;
    return face;
}

void ExpectUnchanged(const char* color, const char* name) {
    SpeakerFace face = Sentinel();
    const SpeakerFace before = face;
    Expect(!ParseEyeColor(color, &face) && SameFace(face, before), name);
}

std::string ReadOpened(std::ifstream& in) {
    return std::string(std::istreambuf_iterator<char>(in), std::istreambuf_iterator<char>());
}

std::string ReadRepoFile(const char* path) {
    std::ifstream direct(path);
    if (direct) {
        return ReadOpened(direct);
    }
#ifdef _WIN32
    char exe[MAX_PATH];
    DWORD n = GetModuleFileNameA(nullptr, exe, MAX_PATH);
    if (n == 0 || n >= MAX_PATH) {
        return {};
    }
    std::string dir(exe, n);
    const auto slash = dir.find_last_of("\\/");
    if (slash == std::string::npos) {
        return {};
    }
    dir.resize(slash);
    std::ifstream from_exe(dir + "\\..\\..\\" + path);
    if (!from_exe) {
        return {};
    }
    return ReadOpened(from_exe);
#else
    std::ifstream from_build(std::string("../") + path);
    if (from_build) {
        return ReadOpened(from_build);
    }
    return {};
#endif
}

void ExpectBot(const char* color, uint32_t foreground, const char* name) {
    SpeakerFace face = Sentinel();
    SpeakerFace bot;
    const bool parsed = ParseEyeColor(color, &face) && ParseSpeakerMessage("bot", color, &bot);
    Expect(parsed && SameFace(face, bot) && face.background == foreground && face.foreground == 0xFFFFFF &&
               !face.gradient && face.active && face.eyes == EyeStyle::Standard,
           name);
}

}  // namespace

int main() {
    ExpectBot("#00FF88", 0x00FF88, "#00FF88 paints bot green background");
    ExpectBot("#00ff88", 0x00FF88, "#00ff88 paints the same green background");
    ExpectBot("#AaBbCc", 0xAABBCC, "#AaBbCc paints bot 0xAABBCC background");

    SpeakerFace green;
    Expect(ParseEyeColor("#00FF88", &green), "green face for pixels");
    Expect(RecolorPixel(0xFFFF, 0, 240, green) == Rgb888ToPanel565(0xFFFFFF), "bright eye pixel is white");
    Expect(RecolorPixel(0x0000, 0, 240, green) == Rgb888ToPanel565(0x00FF88), "dark face pixel is #00FF88");

    ExpectUnchanged("00FF88", "00FF88 is rejected");
    ExpectUnchanged("#00FF8", "#00FF8 is rejected");
    ExpectUnchanged("#GG0000", "#GG0000 is rejected");
    ExpectUnchanged(nullptr, "missing color is rejected");
    ExpectUnchanged("", "empty color is rejected");
    ExpectUnchanged("#00FF88 ", "trailing space is rejected");
    ExpectUnchanged("#00FF880", "seven hex digits are rejected");
    ExpectUnchanged("0x00FF88", "0x prefix is rejected");
    ExpectUnchanged("#00FF8G", "non-hex digit is rejected");

    SpeakerFace face;
    Expect(ParseEyeColor("#00FF88", &face), "green before speaker");
    Expect(ParseSpeakerMessage("grok", nullptr, &face), "grok speaker applies");
    Expect(face.background == 0x000000, "grok background stays black");
    Expect(face.foreground == 0xFFFFFF, "grok foreground stays white");
    Expect(!face.gradient, "grok is not a gradient");
    Expect(face.active && face.eyes == EyeStyle::GrokLogo, "grok uses logo eyes on the black face");

    SpeakerFace held;
    Expect(ParseEyeColor("#00FF88", &held), "green held before an unknown speaker");
    SpeakerFace proposed = held;
    Expect(!ParseSpeakerMessage("nope", nullptr, &proposed) && SameFace(proposed, held),
           "unknown speaker does not replace the eye color");
    Expect(ParseSpeakerMessage("gemini", nullptr, &held), "gemini speaker applies");
    Expect(held.background == 0x3B1278 && held.background_to == 0xD92B8A && held.gradient && held.active &&
               held.eyes == EyeStyle::Anime,
           "gemini palette returns");

    Expect(std::strcmp(EyeColorMissingArgument(), "Invalid color") == 0,
           "set_eye_color missing color says Invalid color");
    const std::string board = ReadRepoFile("main/boards/puppy/puppy_board.cc");
    const std::string header = ReadRepoFile("main/display/eye_color.h");
    Expect(!header.empty() && header.find("EyeColorMissingArgumentMessage") == std::string::npos,
           "EyeColorMissingArgumentMessage is not part of the firmware API");
    const auto tool = board.find("self.screen.set_eye_color");
    const auto next = board.find("mcp_server.AddTool", tool == std::string::npos ? 0 : tool + 1);
    const std::string slice = tool == std::string::npos ? std::string() : board.substr(tool, next - tool);
    Expect(slice.find("MissingArgument{EyeColorMissingArgument()}") != std::string::npos,
           "set_eye_color registers MissingArgument for color");

    if (failures != 0) {
        std::cout << failures << " failed\n";
        return 1;
    }
    std::cout << "eye_color_test passed\n";
    return 0;
}

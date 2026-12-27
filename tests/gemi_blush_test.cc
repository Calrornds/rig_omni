#include "../main/display/speaker_palette.h"

#include <iostream>
#include <vector>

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

bool HasBlush(const char* emotion) {
    SpeakerFace gemini;
    if (!ParseSpeakerMessage("gemini", nullptr, &gemini)) {
        return false;
    }
    const int width = 240;
    const int height = 240;
    std::vector<uint16_t> src(width * height, 0);
    std::vector<uint16_t> dst(width * height, 0);
    std::vector<uint8_t> keep(width * height, 0);
    std::vector<int> stack(width * height, 0);
    RecolorGemiFrame(src.data(), dst.data(), width, height, gemini, FaceMoodFromEmotion(emotion), true, true,
                     keep.data(), stack.data(), width * height, emotion);
    const uint16_t blush = Rgb888ToPanel565(0xF0A0C0);
    return dst[152 * width + 42] == blush && dst[152 * width + 198] == blush;
}

}  // namespace

int main() {
    Expect(HasBlush("laughing"), "gemini laughing paints cheek blush");
    Expect(HasBlush("kiss"), "gemini kiss paints cheek blush");
    Expect(HasBlush("silly"), "gemini silly paints cheek blush");
    Expect(HasBlush("embarrassed"), "gemini embarrassed paints cheek blush");
    Expect(!HasBlush("happy"), "gemini happy leaves cheeks without blush");

    if (failures != 0) {
        std::cout << failures << " failed\n";
        return 1;
    }
    std::cout << "gemi_blush_test passed\n";
    return 0;
}

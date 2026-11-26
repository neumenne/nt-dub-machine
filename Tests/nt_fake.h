// Host-side stand-ins for the firmware symbols the plug-in imports (they do not exist on the
// Mac): NT_globals, NT_drawText, NT_intToString. Include this BEFORE ../Source/Plugin.cpp, in
// exactly one translation unit per program. The drawn text is recorded so tests can read it.
// (Build b9 also needed the parameter setter and the preset JSON classes here; they went away
// with the user slots in b10.)
#pragma once
#include <cstdio>
#include <distingnt/api.h>
#include <string>
#include <vector>

namespace fake {
// What the plug-in drew last, by line (y coordinate).
struct Text {
    int x, y;
    std::string s;
    int colour; // recorded since b11 (the EVOLVE marker changes its brightness)
};
static std::vector<Text> drawn;
static inline std::string lineAt(int y) {
    std::string s;
    for (const Text &t : drawn)
        if (t.y == y && t.x == 4)
            s = t.s;
    return s;
}
} // namespace fake

extern "C" {
extern const _NT_globals NT_globals = {48000, 64, nullptr, 0, 0, 0};
void NT_drawText(int x, int y, const char *s, int colour, _NT_textAlignment, _NT_textSize) {
    fake::drawn.push_back({x, y, s ? s : "", colour});
}
int NT_intToString(char *b, int32_t n) {
    return std::snprintf(b, 24, "%d", n);
}
}

// Host-side stand-ins for the firmware symbols the plug-in imports (they do not exist on the
// Mac): NT_globals, NT_drawText, NT_intToString and, since b14 (built-in sounds), the parameter
// setter NT_setParameterFromAudio with its helpers NT_algorithmIndex / NT_parameterOffset.
// Include this BEFORE ../Source/Plugin.cpp, in exactly one translation unit per program. The
// drawn text is recorded so tests can read it.
//
// What is modelled, and what is only assumed about the real firmware 1.19.0 (as in the b9 fake,
// commit 9c33c07):
//  * NT_setParameterFromAudio: recorded per registered instance (fake::attach). When a written
//    value shows up in v[] is not documented, so it is a setting: Instance::delay = 0 writes v[]
//    inside the call (visible to the rest of the same step()), delay = k makes it visible at the
//    start of the k-th following block (Instance::beginBlock, called by the test before step()).
//    The fake neither clamps nor rejects values; out-of-range values, unknown algorithm indices
//    and unknown parameter numbers are counted as faults of the plug-in.
//  * NT_parameterOffset returns 1 (not 0), so a call that forgets the offset hits the wrong
//    parameter and is caught.
//  * NT_algorithmIndex returns the index the test gave the instance, or -1 for an instance that
//    was never attached. The older suites (b10..b13) attach nothing, so for them SOUND never
//    recalls (the plug-in gives up on index -1) and stays as inert as it was in b10..b13.
//
// Since b16 (step 7, own controls and full-screen display):
//  * NT_setParameterFromUi: recorded in Instance::uiCalls (not in calls, so the recall counts of
//    the b14 suites stay as they were), with the same offset / range / index fault checks as the
//    audio setter. When the value lands is again not documented; the firmware runs customUi()
//    on the UI side, between two step() calls, so the default is Instance::uiDelay = 0: v[] is
//    written inside the call. uiDelay = k defers it to the k-th following beginBlock().
//  * NT_requestSetupUi: only counted (fake::setupUiRequests); the test calls setupUi() itself.
//  * NT_drawShapeI: recorded in fake::shapes; NT_drawText now also records the text size.
//    Nothing is rasterised; tests check coordinates against the 256 x 64 screen.
#pragma once
#include <cstdio>
#include <distingnt/api.h>
#include <string>
#include <vector>

namespace fake {
enum { kParameterOffset = 1 };
// What the plug-in drew last, by line (y coordinate).
struct Text {
    int x, y;
    std::string s;
    int colour; // recorded since b11 (the EVOLVE marker changes its brightness)
    int align;  // recorded since b14 (the build number is right-aligned)
    int size;   // recorded since b16 (tiny build number and tags)
};
static std::vector<Text> drawn;
// Shapes drawn with NT_drawShapeI (b16). drawn and shapes are cleared by fake::clearScreen().
struct Shape {
    int shape, x0, y0, x1, y1, colour;
};
static std::vector<Shape> shapes;
static long setupUiRequests = 0; // NT_requestSetupUi calls
static inline void clearScreen() {
    drawn.clear();
    shapes.clear();
}
// The text drawn at (x, y): pointer to it, or null; more than one at the same place is a fault
// the caller can see in *count.
static inline const Text *textAt(int x, int y, int *count = nullptr) {
    const Text *f = nullptr;
    int n = 0;
    for (const Text &t : drawn)
        if (t.x == x && t.y == y)
            f = &t, ++n;
    if (count)
        *count = n;
    return f;
}
static inline std::string lineAt(int y) {
    std::string s;
    for (const Text &t : drawn)
        if (t.y == y && t.x == 4)
            s = t.s;
    return s;
}

struct Call {
    long block;         // block during which the plug-in made the call
    uint32_t algorithm; // algorithm index as passed
    int parameter;      // parameter number with the offset removed
    int16_t value;
};
struct Instance {
    const _NT_algorithm *algorithm = nullptr;
    int16_t *v = nullptr;
    const _NT_parameter *table = nullptr;
    int numParameters = 0;
    int32_t index = 5; // what NT_algorithmIndex reports; -1 = "not found"
    int delay = 0;     // blocks until a written value is visible in v[] (0 = inside the call)
    long block = 0;
    std::vector<Call> calls;
    std::vector<Call> uiCalls; // NT_setParameterFromUi (b16)
    int uiDelay = 0;           // blocks until a UI write is visible in v[] (0 = inside the call)
    struct Pending {
        long due;
        int parameter;
        int16_t value;
    };
    std::vector<Pending> pending;
    long faults = 0; // calls a correct plug-in never makes
    // Call at the start of every block, before step(): lands the writes that are due.
    void beginBlock() {
        ++block;
        size_t kept = 0;
        for (size_t k = 0; k < pending.size(); ++k) {
            if (pending[k].due <= block)
                v[pending[k].parameter] = pending[k].value;
            else
                pending[kept++] = pending[k];
        }
        pending.resize(kept);
    }
    int callsInBlock(long b) const {
        int n = 0;
        for (size_t k = calls.size(); k-- > 0 && calls[k].block >= b;)
            n += calls[k].block == b;
        return n;
    }
};
static std::vector<Instance *> instances;
static long strayCalls = 0; // parameter writes that hit no registered instance
static long totalCalls = 0; // every call, registered or not
static inline void attach(Instance *i) {
    instances.push_back(i);
}
static inline void detach(Instance *i) {
    for (size_t k = 0; k < instances.size(); ++k)
        if (instances[k] == i) {
            instances.erase(instances.begin() + (long)k);
            return;
        }
}
} // namespace fake

namespace fake {
// Shared by both setters: find the instance, record, check, land now or later.
static inline void setParameter(uint32_t algorithmIndex, uint32_t parameter, int16_t value,
                                bool ui) {
    ++totalCalls;
    Instance *target = nullptr;
    for (Instance *i : instances)
        if (i->index >= 0 && (uint32_t)i->index == algorithmIndex)
            target = i;
    if (!target) {
        ++strayCalls;
        return;
    }
    int p = (int)parameter - kParameterOffset;
    (ui ? target->uiCalls : target->calls).push_back({target->block, algorithmIndex, p, value});
    if (p < 0 || p >= target->numParameters) {
        ++target->faults;
        return;
    }
    if (target->table && (value < target->table[p].min || value > target->table[p].max))
        ++target->faults;
    const int delay = ui ? target->uiDelay : target->delay;
    if (delay <= 0)
        target->v[p] = value;
    else
        target->pending.push_back({target->block + delay, p, value});
}
} // namespace fake

extern "C" {
extern const _NT_globals NT_globals = {48000, 64, nullptr, 0, 0, 0};
void NT_drawText(int x, int y, const char *s, int colour, _NT_textAlignment align,
                 _NT_textSize size) {
    fake::drawn.push_back({x, y, s ? s : "", colour, (int)align, (int)size});
}
void NT_drawShapeI(_NT_shape shape, int x0, int y0, int x1, int y1, int colour) {
    fake::shapes.push_back({(int)shape, x0, y0, x1, y1, colour});
}
void NT_requestSetupUi(void) {
    ++fake::setupUiRequests;
}
void NT_setParameterFromUi(uint32_t algorithmIndex, uint32_t parameter, int16_t value) {
    fake::setParameter(algorithmIndex, parameter, value, true);
}
int NT_intToString(char *b, int32_t n) {
    return std::snprintf(b, 24, "%d", n);
}
int32_t NT_algorithmIndex(const _NT_algorithm *algorithm) {
    for (fake::Instance *i : fake::instances)
        if (i->algorithm == algorithm)
            return i->index;
    return -1;
}
uint32_t NT_parameterOffset(void) {
    return fake::kParameterOffset;
}
void NT_setParameterFromAudio(uint32_t algorithmIndex, uint32_t parameter, int16_t value) {
    fake::setParameter(algorithmIndex, parameter, value, false);
}
}

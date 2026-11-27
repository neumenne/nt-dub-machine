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
};
static std::vector<Text> drawn;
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

extern "C" {
extern const _NT_globals NT_globals = {48000, 64, nullptr, 0, 0, 0};
void NT_drawText(int x, int y, const char *s, int colour, _NT_textAlignment align, _NT_textSize) {
    fake::drawn.push_back({x, y, s ? s : "", colour, (int)align});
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
    ++fake::totalCalls;
    fake::Instance *target = nullptr;
    for (fake::Instance *i : fake::instances)
        if (i->index >= 0 && (uint32_t)i->index == algorithmIndex)
            target = i;
    if (!target) {
        ++fake::strayCalls;
        return;
    }
    int p = (int)parameter - fake::kParameterOffset;
    target->calls.push_back({target->block, algorithmIndex, p, value});
    if (p < 0 || p >= target->numParameters) {
        ++target->faults;
        return;
    }
    if (target->table && (value < target->table[p].min || value > target->table[p].max))
        ++target->faults;
    if (target->delay <= 0)
        target->v[p] = value;
    else
        target->pending.push_back({target->block + target->delay, p, value});
}
}

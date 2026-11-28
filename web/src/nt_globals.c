/* NT_globals for the browser build.
 *
 * The official header declares `extern const _NT_globals NT_globals;` (the firmware fills it in
 * before any plug-in code runs). On the web the sample rate is only known when the page has
 * created its AudioContext, so the object is defined here, in a C translation unit, without
 * `const`, and set once by nt_web_set_globals() before the factory is used. The layout matches
 * _NT_globals in Vendor/distingnt/api.h (six 32-bit fields on wasm32). It is never changed after
 * the algorithm is constructed.
 */
#include <stdint.h>

struct nt_web_globals {
    uint32_t sampleRate;
    uint32_t maxFramesPerStep;
    float *workBuffer;
    uint32_t workBufferSizeBytes;
    uint32_t streamSizeBytes;
    uint32_t streamBufferSizeBytes;
};

_Static_assert(sizeof(struct nt_web_globals) == 24, "matches _NT_globals on wasm32");

struct nt_web_globals NT_globals = {48000, 32, 0, 0, 0, 0};

void nt_web_set_globals(uint32_t sampleRate, uint32_t maxFramesPerStep, float *work,
                        uint32_t workBytes) {
    NT_globals.sampleRate = sampleRate;
    NT_globals.maxFramesPerStep = maxFramesPerStep;
    NT_globals.workBuffer = work;
    NT_globals.workBufferSizeBytes = workBytes;
}

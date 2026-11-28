// NT Dub Machine Lab: a small browser "host" for the unchanged plug-in.
//
// This file stands in for the disting NT firmware. It implements the firmware functions the
// plug-in imports (the list checked by Build/audit_object.py), includes the plug-in's own unity
// build Source/Plugin.cpp (no copy of the DSP), and exports a few C functions to JavaScript.
//
// What the web host does the way the NT does it (as far as the public API says):
//  * Parameters: one int16_t v[] per algorithm, starting at the plug-in's first parameter,
//    filled with the table defaults. NT_setParameterFromAudio / NT_setParameterFromUi write the
//    clamped value into v[] at once (the firmware's timing is not documented; the host tests in
//    Tests/nt_fake.h default to the same). NT_parameterOffset() is 0.
//  * Buses: 64 buses of n frames each, bus b at buses[(b - 1) * n]. The page's input goes to
//    buses 1/2 (the default Input L/R), the output is read from buses 13/14 (Output L/R). The
//    buses are cleared before every step(), so Output mode "add" equals "replace".
//  * step() is called with n = 32 frames (by4 = 8); NT_globals.maxFramesPerStep is 32.
//  * Screen: 256 x 64 pixels, 16 grey levels, cleared to 0 before every draw(). Shapes and
//    text overwrite pixels (no blending). Text y is the baseline. Fonts are imitations.
#include <distingnt/api.h>
#include <emscripten/emscripten.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "nt_web_font.h"

extern "C" void nt_web_set_globals(uint32_t sampleRate, uint32_t maxFramesPerStep, float *work,
                                   uint32_t workBytes);

namespace web {
enum { kWidth = 256, kHeight = 64, kFrames = 32, kBuses = kNT_lastBus, kIoFrames = 4096 };
static uint8_t screen[kHeight][kWidth]; // one byte per pixel, 0..15
static inline void pixel(int x, int y, int colour) {
    if (x >= 0 && x < kWidth && y >= 0 && y < kHeight)
        screen[y][x] = (uint8_t)(colour < 0 ? 0 : (colour > 15 ? 15 : colour));
}
static _NT_algorithm *algorithm = nullptr;
static const _NT_factory *factory = nullptr;
static int16_t *values = nullptr;
static int numParameters = 0;
static void setValue(uint32_t parameter, int16_t value) {
    if (!algorithm || (int)parameter < 0 || (int)parameter >= numParameters)
        return;
    const _NT_parameter &q = algorithm->parameters[parameter];
    values[parameter] = value < q.min ? q.min : (value > q.max ? q.max : value);
}
static void line(int x0, int y0, int x1, int y1, int colour) {
    int dx = abs(x1 - x0), sx = x0 < x1 ? 1 : -1;
    int dy = -abs(y1 - y0), sy = y0 < y1 ? 1 : -1;
    int err = dx + dy;
    for (;;) {
        pixel(x0, y0, colour);
        if (x0 == x1 && y0 == y1)
            break;
        int e2 = 2 * err;
        if (e2 >= dy)
            err += dy, x0 += sx;
        if (e2 <= dx)
            err += dx, y0 += sy;
    }
}
} // namespace web

extern "C" {
void NT_drawText(int x, int y, const char *s, int colour, _NT_textAlignment align,
                 _NT_textSize size) {
    if (!s)
        return;
    const int n = (int)strlen(s);
    const int scale = size == kNT_textLarge ? 2 : 1;
    const int advance = size == kNT_textTiny ? 4 : 6 * scale;
    const int width = n ? n * advance - scale : 0;
    if (align == kNT_textCentre)
        x -= width / 2;
    else if (align == kNT_textRight)
        x -= width;
    for (int k = 0; k < n; ++k, x += advance) {
        const unsigned char c = (unsigned char)s[k];
        if (size == kNT_textTiny) {
            const uint8_t *g = tinyGlyph((char)c);
            for (int row = 0; row < 5; ++row)
                for (int col = 0; col < 3; ++col)
                    if (g[row] & (4 >> col))
                        web::pixel(x + col, y - 4 + row, colour);
        } else {
            const uint8_t *g = font5x7[(c >= 32 && c <= 126) ? c - 32 : 0];
            for (int col = 0; col < 5; ++col)
                for (int row = 0; row < 7; ++row)
                    if (g[col] & (1 << row))
                        for (int sy = 0; sy < scale; ++sy)
                            for (int sx = 0; sx < scale; ++sx)
                                web::pixel(x + col * scale + sx, y - 7 * scale + 1 + row * scale + sy,
                                           colour);
        }
    }
}
void NT_drawShapeI(_NT_shape shape, int x0, int y0, int x1, int y1, int colour) {
    if (x0 > x1) { int t = x0; x0 = x1; x1 = t; }
    if (y0 > y1 && shape != kNT_line) { int t = y0; y0 = y1; y1 = t; }
    switch (shape) {
    case kNT_point:
        web::pixel(x0, y0, colour);
        break;
    case kNT_line:
        web::line(x0, y0, x1, y1, colour);
        break;
    case kNT_box:
        web::line(x0, y0, x1, y0, colour);
        web::line(x0, y1, x1, y1, colour);
        web::line(x0, y0, x0, y1, colour);
        web::line(x1, y0, x1, y1, colour);
        break;
    case kNT_rectangle:
        for (int y = y0; y <= y1; ++y)
            for (int x = x0; x <= x1; ++x)
                web::pixel(x, y, colour);
        break;
    default: // kNT_circle: not used by the plug-in
        break;
    }
}
void NT_requestSetupUi(void) {} // the page has no physical pots to re-sync
void NT_setParameterFromUi(uint32_t algorithmIndex, uint32_t parameter, int16_t value) {
    if (algorithmIndex == 0)
        web::setValue(parameter, value);
}
void NT_setParameterFromAudio(uint32_t algorithmIndex, uint32_t parameter, int16_t value) {
    if (algorithmIndex == 0)
        web::setValue(parameter, value);
}
int NT_intToString(char *b, int32_t n) {
    return snprintf(b, 12, "%d", (int)n);
}
int32_t NT_algorithmIndex(const _NT_algorithm *a) {
    return a && a == web::algorithm ? 0 : -1;
}
uint32_t NT_parameterOffset(void) {
    return 0;
}
}

// The unchanged plug-in (DSP and NT adapter), as built for the device.
#include "../../Source/Plugin.cpp"

namespace web {
static float buses[kBuses * kFrames];
static float work[kNT_minimumStepsInWorkBuffer * kFrames];
static float io[4][kIoFrames]; // inL, inR, outL, outR, written and read by JavaScript
static char text[kNT_parameterStringSize];
} // namespace web

extern "C" {
// Create the algorithm. loopSeconds is the NT specification "Loop seconds" (8..32).
// Returns the number of parameters, or a negative error.
EMSCRIPTEN_KEEPALIVE int dm_init(int sampleRate, int loopSeconds) {
    if (web::algorithm)
        return -1; // one algorithm per module instance
    nt_web_set_globals((uint32_t)sampleRate, web::kFrames, web::work, sizeof web::work);
    if (pluginEntry(kNT_selector_version, 0) != kNT_apiVersionCurrent)
        return -2;
    web::factory = (const _NT_factory *)pluginEntry(kNT_selector_factoryInfo, 0);
    if (!web::factory)
        return -3;
    int32_t spec[1] = {loopSeconds};
    _NT_algorithmRequirements r;
    memset(&r, 0, sizeof r);
    web::factory->calculateRequirements(r, spec);
    _NT_algorithmMemoryPtrs m;
    m.sram = (uint8_t *)calloc(1, r.sram ? r.sram : 1);
    m.dram = (uint8_t *)calloc(1, r.dram ? r.dram : 1);
    m.dtc = (uint8_t *)calloc(1, r.dtc ? r.dtc : 1);
    m.itc = (uint8_t *)calloc(1, r.itc ? r.itc : 1);
    if (!m.sram || !m.dram || !m.dtc || !m.itc)
        return -4;
    web::numParameters = r.numParameters;
    web::values = (int16_t *)calloc((size_t)r.numParameters, sizeof(int16_t));
    _NT_algorithm *a = web::factory->construct(m, r, spec);
    if (!a || !web::values)
        return -5;
    for (int p = 0; p < r.numParameters; ++p)
        web::values[p] = a->parameters[p].def;
    a->v = a->vIncludingCommon = web::values;
    web::algorithm = a;
    if (web::factory->setupUi) {
        _NT_float3 pots = {0, 0, 0};
        web::factory->setupUi(a, pots);
    }
    return r.numParameters;
}
// Requirements of the last dm_init (for the page's info line): SRAM and DRAM bytes.
EMSCRIPTEN_KEEPALIVE uint32_t dm_dram_bytes(int loopSeconds) {
    _NT_algorithmRequirements r;
    memset(&r, 0, sizeof r);
    int32_t spec[1] = {loopSeconds};
    const _NT_factory *f = (const _NT_factory *)pluginEntry(kNT_selector_factoryInfo, 0);
    f->calculateRequirements(r, spec);
    return r.dram;
}
// Pointers to the I/O buffers (kIoFrames floats each): 0 in L, 1 in R, 2 out L, 3 out R.
EMSCRIPTEN_KEEPALIVE float *dm_io(int channel) {
    return channel >= 0 && channel < 4 ? web::io[channel] : nullptr;
}
EMSCRIPTEN_KEEPALIVE int dm_io_frames(void) {
    return web::kIoFrames;
}
// Process `frames` frames (a multiple of 4, at most dm_io_frames()) from the I/O buffers, in
// steps of 32 frames like a host with a 32-frame block. Values are volts (the page uses
// 1.0 full scale = 5 V).
EMSCRIPTEN_KEEPALIVE int dm_process(int frames) {
    if (!web::algorithm || frames < 0 || frames > web::kIoFrames || (frames & 3))
        return -1;
    for (int at = 0; at < frames; at += web::kFrames) {
        const int n = frames - at < web::kFrames ? frames - at : web::kFrames;
        memset(web::buses, 0, sizeof(float) * web::kBuses * n);
        memcpy(web::buses + 0 * n, web::io[0] + at, sizeof(float) * n); // bus 1
        memcpy(web::buses + 1 * n, web::io[1] + at, sizeof(float) * n); // bus 2
        web::factory->step(web::algorithm, web::buses, n / 4);
        memcpy(web::io[2] + at, web::buses + 12 * n, sizeof(float) * n); // bus 13
        memcpy(web::io[3] + at, web::buses + 13 * n, sizeof(float) * n); // bus 14
    }
    return frames;
}
// The display: clear, let the plug-in draw, return the 256 x 64 bytes (0..15 per pixel).
EMSCRIPTEN_KEEPALIVE uint8_t *dm_draw(void) {
    memset(web::screen, 0, sizeof web::screen);
    if (web::algorithm && web::factory->draw)
        web::factory->draw(web::algorithm);
    return &web::screen[0][0];
}
EMSCRIPTEN_KEEPALIVE int dm_param_count(void) {
    return web::numParameters;
}
EMSCRIPTEN_KEEPALIVE const char *dm_param_name(int p) {
    return web::algorithm && p >= 0 && p < web::numParameters ? web::algorithm->parameters[p].name
                                                              : "";
}
EMSCRIPTEN_KEEPALIVE int dm_param_min(int p) {
    return web::algorithm && p >= 0 && p < web::numParameters ? web::algorithm->parameters[p].min : 0;
}
EMSCRIPTEN_KEEPALIVE int dm_param_max(int p) {
    return web::algorithm && p >= 0 && p < web::numParameters ? web::algorithm->parameters[p].max : 0;
}
EMSCRIPTEN_KEEPALIVE int dm_param_def(int p) {
    return web::algorithm && p >= 0 && p < web::numParameters ? web::algorithm->parameters[p].def : 0;
}
EMSCRIPTEN_KEEPALIVE int dm_param_unit(int p) {
    return web::algorithm && p >= 0 && p < web::numParameters ? web::algorithm->parameters[p].unit : 0;
}
// The text the NT would show for value `value` of parameter p: an enum string, the plug-in's
// parameterString() (SOUND names), or "" (the page shows the number).
EMSCRIPTEN_KEEPALIVE const char *dm_param_text(int p, int value) {
    web::text[0] = 0;
    if (!web::algorithm || p < 0 || p >= web::numParameters)
        return web::text;
    const _NT_parameter &q = web::algorithm->parameters[p];
    if (q.unit == kNT_unitEnum && q.enumStrings && value >= q.min && value <= q.max)
        return q.enumStrings[value - q.min];
    if (q.unit == kNT_unitHasStrings && web::factory->parameterString)
        web::factory->parameterString(web::algorithm, p, value, web::text);
    return web::text;
}
EMSCRIPTEN_KEEPALIVE int dm_get(int p) {
    return web::algorithm && p >= 0 && p < web::numParameters ? web::values[p] : 0;
}
EMSCRIPTEN_KEEPALIVE void dm_set(int p, int value) {
    web::setValue((uint32_t)p, (int16_t)(value < -32768 ? -32768 : (value > 32767 ? 32767 : value)));
}
// The plug-in's own controls (customUi), as the NT would call it while the plug-in's screen is
// shown: controls / lastButtons are _NT_controls bit masks, enc0/enc1 the encoder steps (-1, 0,
// +1), pot0..2 the pot positions 0..1 (only used for pots flagged in controls).
EMSCRIPTEN_KEEPALIVE void dm_ui(int controls, int lastButtons, int enc0, int enc1, float pot0,
                                float pot1, float pot2) {
    if (!web::algorithm || !web::factory->customUi)
        return;
    _NT_uiData d;
    memset(&d, 0, sizeof d);
    d.pots[0] = pot0, d.pots[1] = pot1, d.pots[2] = pot2;
    d.controls = (uint16_t)controls;
    d.lastButtons = (uint16_t)lastButtons;
    d.encoders[0] = (int8_t)enc0;
    d.encoders[1] = (int8_t)enc1;
    web::factory->customUi(web::algorithm, d);
}
EMSCRIPTEN_KEEPALIVE int dm_sample_rate(void) {
    return (int)NT_globals.sampleRate;
}
}

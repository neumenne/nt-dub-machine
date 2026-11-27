#include "TapeLooper.h"
namespace dub {
void TapeLooper::init(float *m, uint32_t n, float sr) {
    data = m;
    capacity = n;
    fadeSize = (uint32_t)(sr * .003f);
    clear();
}
void TapeLooper::clear() {
    length = write = 0;
    pos = 0;
    recording = armed = revEvent = false;
    fadeLeft = 0;
    previous = {};
}
void TapeLooper::onGrid(bool frozen) {
    if (armed && !frozen) {
        length = 0;
        write = 0;
        recording = true;
        armed = false;
        revEvent = false;
        transition = previous;
        fadeLeft = fadeSize;
    }
}
Stereo TapeLooper::at(double x) const {
    while (x < 0)
        x += length;
    while (x >= length)
        x -= length;
    uint32_t i = (uint32_t)x, j = (i + 1 == length) ? 0 : i + 1;
    float t = x - i;
    return mix(loadFrame(data + 2 * i), loadFrame(data + 2 * j), t); // b20: 64-bit frame reads
}
Stereo TapeLooper::seam(double x) const {
    // Two read heads overlap the end and beginning; rescale to retain logical duration.
    float cross = clamp((float)fadeSize, 1.f, length * .125f);
    double q = cross + x * (length - cross) / length;
    Stereo a = at(q);
    if (q >= length - cross)
        a = mix(a, at(q - (length - cross)), (q - (length - cross)) / cross);
    return a;
}
void TapeLooper::event(float start, float fraction, bool reverse) {
    if (!length || recording)
        return;
    transition = previous;
    fadeLeft = fadeSize;
    regionStart = clamp(start, 0.f, .999f) * length;
    regionLength = clamp(fraction, .015625f, 1.f) * length;
    if (regionStart + regionLength > length)
        regionStart = length - regionLength;
    pos = regionStart;
    revEvent = reverse;
}
Stereo TapeLooper::process(Stereo in, bool frozen, bool overdub, bool reverse, float speed) {
    if (recording) {
        if (frozen) {
            recording = false;
            length = write >= 8 ? write : 0;
            regionStart = 0;
            regionLength = length;
            pos = 0;
            // Cross-fade from the live input into the loop, as at the end of a full recording.
            transition = previous;
            fadeLeft = fadeSize;
        } else {
            storeFrame(data + write * 2, safe(in.l), safe(in.r));
            ++write;
            if (write >= wanted) {
                length = write;
                recording = false;
                regionStart = 0;
                regionLength = length;
                pos = 0;
                transition = previous;
                fadeLeft = fadeSize;
            }
            Stereo y = in;
            if (fadeLeft) {
                y = mix(transition, in, 1.f - (float)fadeLeft / fadeSize);
                --fadeLeft;
            }
            previous = y;
            return y;
        }
    }
    if (!length) {
        previous = in;
        return in;
    }
    Stereo y = seam(pos);
    if (overdub && !frozen) {
        uint32_t i = (uint32_t)pos;
        const Stereo old = loadFrame(data + i * 2);
        storeFrame(data + i * 2, 5.f * sat((old.l * .995f + in.l * .25f) / 5.f),
                   5.f * sat((old.r * .995f + in.r * .25f) / 5.f));
    }
    if (fadeLeft) {
        y = mix(transition, y, 1.f - (float)fadeLeft / fadeSize);
        --fadeLeft;
    }
    previous = y;
    float step = clamp(speed, .125f, 4.f) * ((reverse != revEvent) ? -1.f : 1.f);
    pos += step;
    if (pos >= regionStart + regionLength || pos < regionStart) {
        while (pos >= regionStart + regionLength)
            pos -= regionLength;
        while (pos < regionStart)
            pos += regionLength;
        if (regionLength < length) {
            transition = previous;
            fadeLeft = fadeSize;
        }
    }
    return y;
}
} // namespace dub

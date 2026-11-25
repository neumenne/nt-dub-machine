#pragma once
#include "Common.h"
namespace ref011 {
class TapeLooper {
    float *data = nullptr;
    uint32_t capacity = 0, length = 0, write = 0, wanted = 0;
    double pos = 0, regionStart = 0, regionLength = 0;
    Stereo previous, transition;
    uint32_t fadeLeft = 0, fadeSize = 128;
    bool recording = false, armed = false, revEvent = false;
    Stereo at(double x) const;
    Stereo seam(double x) const;

  public:
    void init(float *memory, uint32_t frames, float sr);
    void arm(uint32_t frames) {
        wanted = frames < capacity ? frames : capacity;
        if (wanted < 8)
            wanted = 8;
        armed = true;
    }
    void clear();
    void onGrid(bool frozen);
    void event(float start, float fraction, bool reverse);
    Stereo process(Stereo input, bool frozen, bool overdub, bool reverse, float speed);
    uint32_t size() const {
        return length;
    }
    bool isRecording() const {
        return recording;
    }
    bool isArmed() const {
        return armed;
    }
    bool eventReverse() const {
        return revEvent;
    }
};
} // namespace ref011

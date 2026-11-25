#pragma once
#include "Common.h"
namespace ref011 {
class TapeCharacter {
    float wow = 0, flutter = 0;
    Stereo tone;

  public:
    float modulation(float sr, float amount);
    Stereo process(Stereo in, float amount, float sr);
    void clear() {
        wow = flutter = 0;
        tone = {};
    }
};
} // namespace ref011

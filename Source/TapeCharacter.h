#pragma once
#include "Common.h"
namespace dub {
class TapeCharacter {
    float wow = 0, flutter = 0;
    Stereo tone;

  public:
    float modulation(float sr, float amount);
    Stereo process(Stereo in, float amount, float sr);
    // Once per block: a decaying colour filter state would otherwise sit in the denormal range.
    void hygiene() {
        tone = {tidy(tone.l), tidy(tone.r)};
    }
    void clear() {
        wow = flutter = 0;
        tone = {};
    }
};
} // namespace dub

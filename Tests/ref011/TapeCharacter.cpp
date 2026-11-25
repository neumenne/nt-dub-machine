#include "TapeCharacter.h"
namespace ref011 {
float TapeCharacter::modulation(float sr, float amount) {
    wow += .37f / sr;
    flutter += 6.7f / sr;
    if (wow >= 1)
        wow -= 1;
    if (flutter >= 1)
        flutter -= 1;
    return amount * (.006f * triangle(wow) + .0015f * triangle(flutter));
}
Stereo TapeCharacter::process(Stereo in, float amount, float sr) {
    float a = clamp(15000.f / sr, .01f, .8f);
    tone = tone + (in + tone * (-1.f)) * a;
    Stereo colored = mix(in, tone, amount * .65f);
    float drive = 1 + amount * 1.8f;
    Stereo s = {5.f * sat(colored.l * drive / 5.f) / drive,
                5.f * sat(colored.r * drive / 5.f) / drive};
    return mix(in, s, amount);
}
} // namespace ref011

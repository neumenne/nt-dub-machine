#include "RhythmEngine.h"
namespace ref011 {
RhythmEvent RhythmEngine::tick(float repeat, float chaos, int density, int complexity) {
    RhythmEvent e;
    uint32_t n = step++;
    int stride = density == 0 ? 4 : (density == 1 ? 2 : 1);
    if (n % stride)
        return e;
    if (random() >= clamp(repeat, 0.f, 1.f))
        return e;
    e.active = true;
    e.fraction = 1.f / (1u << (1 + (next() % (1 + complexity))));
    // Complexity sets subdivisions; chaos adds slice displacement and reversal.
    if (random() < chaos) {
        e.start = (next() % 16) / 16.f;
        e.reverse = random() < chaos * .65f;
    }
    return e;
}
} // namespace ref011

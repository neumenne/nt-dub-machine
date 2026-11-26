Frozen copy of the engine of build b8 (commit 274f3c7, `Source/Engine.h` and
`Source/Engine.cpp`), with the namespace renamed from `dub` to `refb8`. Used by
`Tests/test_b10.cpp`:

- as the reference for "Ping pong constant is bit-identical to before" (Ping pong is smoothed since b9),
- as the control with the old hard Ping pong switch in the click test,
- as the base for the CPU estimate of the new smoother.

Only the two engine files are frozen. Every other DSP class (`DubDelay`, `TapeLooper`,
`PlateReverb`, ...) is the current one from `Source/` (b8 and b10 do not differ there), so the
comparison isolates changes made in `Engine.*`. Made with:

    git show 274f3c7:Source/Engine.h | sed -e 's|#include "\([A-Za-z]*\.h\)"|#include "../../Source/\1"|' \
        -e 's|^namespace dub {|namespace refb8 {\nusing namespace dub;|' \
        -e 's|} // namespace dub|} // namespace refb8|' > Tests/refb8/Engine.h
    git show 274f3c7:Source/Engine.cpp | sed -e 's|^namespace dub {|namespace refb8 {|' \
        -e 's|} // namespace dub|} // namespace refb8|' > Tests/refb8/Engine.cpp

Do not edit otherwise.

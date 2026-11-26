Frozen copy of the engine of build b10 (commit 57d91cd, `Source/Engine.h` and
`Source/Engine.cpp`, the state before EVOLVE), with the namespace renamed from `dub` to
`refb10`. Used by `Tests/test_step4.cpp` as the reference for "EVOLVE 0 is bit-identical to
b10" and as the base of the CPU estimate.

Only the two engine files are frozen. Every other DSP class is the current one from `Source/`
(b10 and b11 differ only in `Engine.*`, the new `Evolve.*` and the adapter). Made with:

    git show 57d91cd:Source/Engine.h | sed -e 's|#include "\([A-Za-z]*\.h\)"|#include "../../Source/\1"|' \
        -e 's|^namespace dub {|namespace refb10 {\nusing namespace dub;|' \
        -e 's|} // namespace dub|} // namespace refb10|' > Tests/refb10/Engine.h
    git show 57d91cd:Source/Engine.cpp | sed -e 's|^namespace dub {|namespace refb10 {|' \
        -e 's|} // namespace dub|} // namespace refb10|' > Tests/refb10/Engine.cpp

Do not edit otherwise.

Frozen copy of the engine AND the delay of build b13 (commit 2f4a969 = HEAD before step 6,
`Source/Engine.h`, `Source/Engine.cpp`, `Source/DubDelay.h`, `Source/DubDelay.cpp`: no head
switch, no `Controls::divisionJump`), with the namespace renamed from `dub` to `refb13`
(`using namespace dub;` for the shared helpers). Used by `Tests/test_step6.cpp` as the reference
for "SOUND 7 / no division change is bit-identical to b13" and as the base of the CPU estimate.

Every other DSP class (reverb, EVOLVE, limiter, looper, ...) is the current one from `Source/`
(b13 and b14 differ only in `Engine.*`, `DubDelay.*`, the adapter and `Version.h`). Made with:

    git show 2f4a969:Source/Engine.h | sed -e 's|#include "\([A-Z][A-Za-z]*\.h\)"$|#include "../../Source/\1"|' \
        (DubDelay.h kept local) -e 's|^namespace dub {|namespace refb13 {\nusing namespace dub;|' \
        -e 's|} // namespace dub|} // namespace refb13|' > Tests/refb13/Engine.h
    git show 2f4a969:Source/Engine.cpp | sed -e 's|^namespace dub {|namespace refb13 {|' \
        -e 's|} // namespace dub|} // namespace refb13|' > Tests/refb13/Engine.cpp
    (DubDelay.h / DubDelay.cpp the same way; DubDelay.h includes ../../Source/Common.h)

Do not edit otherwise.

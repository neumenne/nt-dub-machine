Frozen copy of the engine of build b11 (commit 3c1fc50, `Source/Engine.h` and
`Source/Engine.cpp`, the state before step 5: no THROW, no ducker, no CV inputs), with the
namespace renamed from `dub` to `refb11`. Used by `Tests/test_step5.cpp` as the reference for
"no THROW, no CV is bit-identical to b11" and as the base of the CPU estimate.

Only the two engine files are frozen. Every other DSP class is the current one from `Source/`
(b11 and b12 differ only in `Engine.*`, the adapter and `Version.h`). Made with:

    git show 3c1fc50:Source/Engine.h | sed -e 's|#include "\([A-Za-z]*\.h\)"|#include "../../Source/\1"|' \
        -e 's|^namespace dub {|namespace refb11 {\nusing namespace dub;|' \
        -e 's|} // namespace dub|} // namespace refb11|' > Tests/refb11/Engine.h
    git show 3c1fc50:Source/Engine.cpp | sed -e 's|^namespace dub {|namespace refb11 {|' \
        -e 's|} // namespace dub|} // namespace refb11|' > Tests/refb11/Engine.cpp

Do not edit otherwise.

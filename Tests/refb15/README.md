Frozen copy of the engine AND the delay of build b15 (commit a7b1319 = HEAD before step 7,
`Source/Engine.h`, `Source/Engine.cpp`, `Source/DubDelay.h`, `Source/DubDelay.cpp`: no display
meters, Clear leaves the head at 1 sample), with the namespace renamed from `dub` to `refb15`
(`using namespace dub;` for the shared helpers). Used by `Tests/test_step7.cpp` as the reference
for "the meters only observe" (bit-identical audio) and "with crossfadeAllDivisionChanges false
Clear is the b15 glide".

Every other DSP class is the current one from `Source/`. Made with the same sed lines as
`Tests/refb13/README.md`, from `git show a7b1319:...`. Do not edit otherwise.

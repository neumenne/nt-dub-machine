Frozen copy of build b16 (commit 898df1d = HEAD before Beta 0.3): the engine, the delay AND the
adapter (`Source/Engine.h`, `Source/Engine.cpp`, `Source/DubDelay.h`, `Source/DubDelay.cpp`,
`Source/main.cpp`), with the namespace renamed from `dub` to `refb16` (`using namespace dub;` for
the shared helpers). Used by `Tests/test_grains.cpp` as the reference for "GRAIN 0 is
bit-identical to b16", at the engine and through the whole adapter (55 parameters).

Every other source file (Common.h, Evolve.*, Limiter.h, PlateReverb.*, RhythmEngine.*,
TapeCharacter.*, TapeLooper.*, ApiCompatibility.h) is byte-identical at 898df1d and in b17
(`git diff --stat 898df1d -- Source` lists only DubDelay.h, Engine.*, Plugin.cpp, Version.h and
main.cpp), so the current ones from `Source/` are used. Version.h is not frozen: its only content
is the display label (a macro, it cannot exist twice); the frozen adapter shows the current one.

Made from `git show 898df1d:...` with the sed lines of `Tests/refb13/README.md`; for main.cpp in
addition: ApiCompatibility.h and Version.h are included from `../../Source/`, the file body after
the includes is wrapped in `namespace refb16 { ... }` and `pluginEntry` is renamed to
`refPluginEntry` (so both adapters can live in one test program). Do not edit otherwise.

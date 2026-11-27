#pragma once
// Build label shown in the first display line. Increase the number after "b" for EVERY
// build that goes to the device, so the display tells which build is running
// (the NT keeps running the old code until it is power-cycled).
// ASCII only; keep the whole line at 22 characters or fewer.
// History: b1 step 1 (API 14, 16 s), b2 step 2, b3 hold above 100 % (all three showed
// "0.2 dev"), b4 first build with this label, b5 clock-loss fallback ("EXT LOST"),
// b6 plate reverb with Wash (step 3), b7 darker reverb (ceiling), defaults decay 40 / damping 30,
// b8 default damping 60 (owner: 30 still too bright, 60 fits),
// b9 user slots (SOUND, Save to), stored in the NT preset; Ping pong smoothed,
// b10 user slots removed again (owner: no presets stored by the plug-in); SOUND stays, inert,
// b11 EVOLVE (step 4), b12 THROW, ducker, CV inputs (step 5),
// b13 ducker defaults depth 100 / release 80 ms (owner's choice on the device),
// b14 built-in sounds (step 6),
// b15 head switch also for Delay division changes by hand (owner's choice),
// b16 own controls and display (step 7), no zip after Clear,
// b17 grains (Beta 0.3): GrainCloud, nine parameters, Grain page,
// b18 sounds Shimmer / Cloud / Stutter with grains, grain display (tag and sparkles),
// b19 THROW stronger, Stutter GRAIN 85 / density 90, grains at half rate (CPU),
// b20 64-bit frame reads/writes in the delay line and the looper (no saving, reverted in b21),
// b21 grains rendered in 16-sample chunks (CPU), full rate for every pitch,
// 1.0 = b21 with the release label (owner: MIT license, NT Gallery; 2026-11-27).
// From b14 the display shows only the part after
// "NT DUB MACHINE " (e.g. "0.2 b14"), dim at the right of the first line.
#define DUB_BUILD_LABEL "NT DUB MACHINE 1.0"

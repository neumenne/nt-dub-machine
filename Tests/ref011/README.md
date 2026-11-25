Frozen copy of the Beta 0.1.1 DSP (commit a646c29, Source/), with the namespace renamed
from `dub` to `ref011`. Used by Tests/test_step2.cpp as the regression reference.

One deliberate deviation, in DubDelay.cpp: `if (q >= capacity) q -= capacity;` after the
read-position wrap. Beta 0.1.1 read up to four floats past the end of the delay buffer when the
read position rounded up to exactly `capacity` (a few times in 30 minutes). That read is
undefined, so there is nothing to compare against; with the same fix in both engines the
comparison stays exact everywhere else. Do not edit otherwise.

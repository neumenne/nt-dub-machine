#!/bin/sh
set -eu
cd "$(dirname "$0")"
mkdir -p ../Build/host
${HOST_CXX:-clang++} -std=c++11 -O1 -g -fsanitize=address,undefined -fno-omit-frame-pointer -Wno-c99-designator -Wno-reorder-init-list -I../Vendor test.cpp -o ../Build/host/test_sanitized
../Build/host/test_sanitized
${HOST_CXX:-clang++} -std=c++11 -O2 -Wno-c99-designator -Wno-reorder-init-list -I../Vendor test.cpp -o ../Build/host/test_soak
../Build/host/test_soak --soak
# Step 2 tests: exact comparison with the frozen 0.1.1 DSP, so no FMA contraction.
${HOST_CXX:-clang++} -std=c++11 -O1 -g -ffp-contract=off -fsanitize=address,undefined -fno-omit-frame-pointer test_step2.cpp -o ../Build/host/test_step2
../Build/host/test_step2
${HOST_CXX:-clang++} -std=c++11 -O2 -ffp-contract=off test_step2.cpp -o ../Build/host/test_step2_soak
../Build/host/test_step2_soak --soak
# Step 3 tests (plate reverb with Wash): the same two flavours. Each of the two programs runs
# all of its tests and reports every failure itself, so both are run before the script gives
# its verdict (about 1 minute and about 4 minutes).
status=0
${HOST_CXX:-clang++} -std=c++11 -O1 -g -ffp-contract=off -fsanitize=address,undefined -fno-omit-frame-pointer test_step3.cpp -o ../Build/host/test_step3
../Build/host/test_step3 || status=1
${HOST_CXX:-clang++} -std=c++11 -O2 -ffp-contract=off test_step3.cpp -o ../Build/host/test_step3_soak
../Build/host/test_step3_soak --soak || status=1
if [ "$status" -ne 0 ]; then
    echo "FAILED: step 3 tests (see the FAIL lines above)"
fi
# User slots (build b9: SOUND, Save to, slots in the preset JSON, smoothed Ping pong): the same
# two flavours, through the real adapter with the firmware faked (nt_fake.h). The long form
# writes listening files to Tests/out/b9_*.wav (about 1 minute and about 1 minute).
slots=0
mkdir -p out
${HOST_CXX:-clang++} -std=c++11 -O1 -g -ffp-contract=off -fsanitize=address,undefined -fno-omit-frame-pointer -Wno-c99-designator -Wno-reorder-init-list -I../Vendor test_slots.cpp -o ../Build/host/test_slots
../Build/host/test_slots || slots=1
${HOST_CXX:-clang++} -std=c++11 -O2 -ffp-contract=off -Wno-c99-designator -Wno-reorder-init-list -I../Vendor test_slots.cpp -o ../Build/host/test_slots_soak
../Build/host/test_slots_soak --soak || slots=1
if [ "$slots" -ne 0 ]; then
    echo "FAILED: user slot tests (see the FAIL lines above)"
    status=1
fi
exit "$status"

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
# Build b10 (inert SOUND parameter, smoothed Ping pong): the same two flavours, through the real
# adapter with the firmware faked (nt_fake.h) and against the frozen b8 engine (refb8). The long
# form writes listening files to Tests/out/b10_*.wav (about 1 minute each).
b10=0
mkdir -p out
${HOST_CXX:-clang++} -std=c++11 -O1 -g -ffp-contract=off -fsanitize=address,undefined -fno-omit-frame-pointer -Wno-c99-designator -Wno-reorder-init-list -I../Vendor test_b10.cpp -o ../Build/host/test_b10
../Build/host/test_b10 || b10=1
${HOST_CXX:-clang++} -std=c++11 -O2 -ffp-contract=off -Wno-c99-designator -Wno-reorder-init-list -I../Vendor test_b10.cpp -o ../Build/host/test_b10_soak
../Build/host/test_b10_soak --soak || b10=1
if [ "$b10" -ne 0 ]; then
    echo "FAILED: b10 tests (see the FAIL lines above)"
    status=1
fi
# Build b11 (step 4, EVOLVE): the same two flavours, through the adapter and against the frozen
# b10 engine (refb10). The long form also writes listening files to Tests/out/step4_*.wav.
s4=0
${HOST_CXX:-clang++} -std=c++11 -O1 -g -ffp-contract=off -fsanitize=address,undefined -fno-omit-frame-pointer -Wno-c99-designator -Wno-reorder-init-list -I../Vendor test_step4.cpp -o ../Build/host/test_step4
../Build/host/test_step4 || s4=1
${HOST_CXX:-clang++} -std=c++11 -O2 -ffp-contract=off -Wno-c99-designator -Wno-reorder-init-list -I../Vendor test_step4.cpp -o ../Build/host/test_step4_soak
../Build/host/test_step4_soak --soak || s4=1
if [ "$s4" -ne 0 ]; then
    echo "FAILED: step 4 tests (see the FAIL lines above)"
    status=1
fi
# Build b12 (step 5: THROW, ducker, CV inputs): the same two flavours, through the adapter and
# against the frozen b11 engine (refb11). The long form also writes listening files to
# Tests/out/step5_*.wav and prints the CPU estimate.
s5=0
${HOST_CXX:-clang++} -std=c++11 -O1 -g -ffp-contract=off -fsanitize=address,undefined -fno-omit-frame-pointer -Wno-c99-designator -Wno-reorder-init-list -I../Vendor test_step5.cpp -o ../Build/host/test_step5
../Build/host/test_step5 || s5=1
${HOST_CXX:-clang++} -std=c++11 -O2 -ffp-contract=off -Wno-c99-designator -Wno-reorder-init-list -I../Vendor test_step5.cpp -o ../Build/host/test_step5_soak
../Build/host/test_step5_soak --soak || s5=1
if [ "$s5" -ne 0 ]; then
    echo "FAILED: step 5 tests (see the FAIL lines above)"
    status=1
fi
# Build b14 (step 6: built-in sounds on SOUND, head switch of the delay): the same two
# flavours, through the adapter with the fake parameter setter and against the frozen b13
# engine and delay (refb13). The long form also writes Tests/out/sound_*.wav and
# Tests/out/step6_*.wav and prints the CPU estimate.
s6=0
${HOST_CXX:-clang++} -std=c++11 -O1 -g -ffp-contract=off -fsanitize=address,undefined -fno-omit-frame-pointer -Wno-c99-designator -Wno-reorder-init-list -I../Vendor test_step6.cpp -o ../Build/host/test_step6
../Build/host/test_step6 || s6=1
${HOST_CXX:-clang++} -std=c++11 -O2 -ffp-contract=off -Wno-c99-designator -Wno-reorder-init-list -I../Vendor test_step6.cpp -o ../Build/host/test_step6_soak
../Build/host/test_step6_soak --soak || s6=1
if [ "$s6" -ne 0 ]; then
    echo "FAILED: step 6 tests (see the FAIL lines above)"
    status=1
fi
# Build b16 (step 7: own controls, full-screen display, Clear places the head): the same two
# flavours, through the adapter with the fake UI setter, NT_requestSetupUi and NT_drawShapeI,
# and against the frozen b15 engine and delay (refb15). The long form runs the 5-minute FEEDBACK
# 110 soak, prints the CPU estimate and writes Tests/out/step7_*.wav.
s7=0
${HOST_CXX:-clang++} -std=c++11 -O1 -g -ffp-contract=off -fsanitize=address,undefined -fno-omit-frame-pointer -Wno-c99-designator -Wno-reorder-init-list -I../Vendor test_step7.cpp -o ../Build/host/test_step7
../Build/host/test_step7 || s7=1
${HOST_CXX:-clang++} -std=c++11 -O2 -ffp-contract=off -Wno-c99-designator -Wno-reorder-init-list -I../Vendor test_step7.cpp -o ../Build/host/test_step7_soak
../Build/host/test_step7_soak --soak || s7=1
if [ "$s7" -ne 0 ]; then
    echo "FAILED: step 7 tests (see the FAIL lines above)"
    status=1
fi
# Build b17 (Beta 0.3 grains: GrainCloud, DubDelay::readBack, nine parameters): the same two
# flavours, through the adapter and at the engine, against the frozen b16 engine, delay and
# adapter (refb16). The long form also prints the CPU estimate and writes Tests/out/grain_*.wav.
gr=0
${HOST_CXX:-clang++} -std=c++11 -O1 -g -ffp-contract=off -fsanitize=address,undefined -fno-omit-frame-pointer -Wno-c99-designator -Wno-reorder-init-list -I../Vendor test_grains.cpp -o ../Build/host/test_grains
../Build/host/test_grains || gr=1
${HOST_CXX:-clang++} -std=c++11 -O2 -ffp-contract=off -Wno-c99-designator -Wno-reorder-init-list -I../Vendor test_grains.cpp -o ../Build/host/test_grains_soak
../Build/host/test_grains_soak --soak || gr=1
if [ "$gr" -ne 0 ]; then
    echo "FAILED: grain tests (see the FAIL lines above)"
    status=1
fi
exit "$status"

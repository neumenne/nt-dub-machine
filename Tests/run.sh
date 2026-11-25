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

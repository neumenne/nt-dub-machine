#!/bin/sh
set -eu
cd "$(dirname "$0")"
mkdir -p ../Build/host
${HOST_CXX:-clang++} -std=c++11 -O1 -g -fsanitize=address,undefined -fno-omit-frame-pointer -Wno-c99-designator -Wno-reorder-init-list -I../Vendor test.cpp -o ../Build/host/test_sanitized
../Build/host/test_sanitized
${HOST_CXX:-clang++} -std=c++11 -O2 -Wno-c99-designator -Wno-reorder-init-list -I../Vendor test.cpp -o ../Build/host/test_soak
../Build/host/test_soak --soak

#!/bin/sh
# Renders listening examples into Tests/out/ (ignored by git).
set -eu
cd "$(dirname "$0")"
mkdir -p ../Build/host out
${HOST_CXX:-clang++} -std=c++11 -O2 render_listening.cpp -o ../Build/host/render_listening
../Build/host/render_listening

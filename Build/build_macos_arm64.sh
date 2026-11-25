#!/bin/sh
# Downloads only to a project-local cache; installs nothing system-wide.
set -eu
cd "$(dirname "$0")"
if [ "$(uname -s)" != Darwin ] || [ "$(uname -m)" != arm64 ]; then
  echo 'This helper is for macOS arm64. On other hosts use make CROSS=/path/to/arm-none-eabi-.' >&2
  exit 1
fi
version=14.3.rel1
archive="arm-gnu-toolchain-${version}-darwin-arm64-arm-none-eabi.tar.xz"
sha=30f4d08b219190a37cded6aa796f4549504902c53cfc3c7e044a8490b6eba1f7
mkdir -p .toolchain
if [ ! -f ".toolchain/$archive" ]; then
 curl -fL "https://developer.arm.com/-/media/Files/downloads/gnu/${version}/binrel/${archive}" -o ".toolchain/$archive"
fi
printf '%s  %s\n' "$sha" ".toolchain/$archive" | shasum -a 256 -c -
if [ ! -x ".toolchain/${archive%.tar.xz}/bin/arm-none-eabi-g++" ]; then
 tar -xJf ".toolchain/$archive" -C .toolchain
fi
make CROSS="$PWD/.toolchain/${archive%.tar.xz}/bin/arm-none-eabi-" all
make CROSS="$PWD/.toolchain/${archive%.tar.xz}/bin/arm-none-eabi-" inspect

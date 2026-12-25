#!/bin/sh
# Builds the program for readers with RK3566 into build-rk3566 and checks it. Runs in a container with Ubuntu 22.04:
# a program built on a newer one would need a newer glibc than 2.34.
#   docker run --rm -v "$PWD:$PWD" -v "$SDK:$SDK:ro" -w "$PWD" ubuntu:22.04 tools/build_rk3566.sh <version> <SDK-B288>
set -eu
version="$1" sdk="$2" program=build-rk3566/market
apt-get update -q
apt-get install -qy --no-install-recommends cmake make g++-arm-linux-gnueabihf qemu-user-static
cmake -B build-rk3566 -DMK_DEVICE=ON -DMK_VERSION="$version" -DCMAKE_BUILD_TYPE=Release \
  -DCMAKE_TOOLCHAIN_FILE="$PWD/cmake/rk3566.cmake" -DPB_SDK="$sdk"
cmake --build build-rk3566 -j --verbose

# nobody has tried it on a reader yet: at least the loading of the program is checked here
glibc=$(arm-linux-gnueabihf-readelf -V "$program" | grep -oE 'GLIBC_[0-9.]+' | sort -Vu | tail -1)
[ "$(printf '%s\nGLIBC_2.34\n' "$glibc" | sort -V | tail -1)" = GLIBC_2.34 ] || { echo "error: needs $glibc" >&2; exit 1; }
start() { qemu-arm-static -L /usr/arm-linux-gnueabihf "$@" "$program" --check; }
start -E LD_LIBRARY_PATH=build-rk3566/stubs || { echo "error: the program does not start" >&2; exit 1; }
# without the libraries of the reader it must fail, the launcher relies on it
if start; then echo "error: --check passes without libinkview.so" >&2; exit 1; fi
echo "RK3566: OK, needs $glibc"

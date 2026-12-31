#!/bin/bash
# The market on a PC: real screens, downloads and installations, with the folder STORAGE in the place of the
# storage of the reader. Needs FreeType, libcurl and inkview.h of the PocketBook SDK.
#   PBSDK=~/sdk/SDK-B288 STORAGE=/tmp/reader tools/simulator/build.sh
#   NACHBAU_FONTS=<folder with Roboto-Regular.ttf, Roboto-Bold.ttf> NACHBAU_LANG=sk NACHBAU_SKRIPT=<script> build/market-sim
#   SIM_FLAGS=-DSIM_OLD_FIRMWARE: firmware before 6.8, without its own dark mode
set -eu
cd "$(dirname "$0")/../.."
INC=(-isystem "$PBSDK/usr/arm-obreey-linux-gnueabi/sysroot/usr/local/include" $(pkg-config --cflags freetype2))
cmake -S . -B build >/dev/null
cmake --build build -j4 --target core
gcc -w -O1 -g "${INC[@]}" -c tools/simulator/inkview_nachbau.c -o build/nachbau.o
g++ -std=c++14 ${SIM_FLAGS:-} -O1 -g -Wall "${INC[@]}" -Isrc/core -Isrc/net -Isrc/ui -Ithird_party/cjson \
    -DMK_VERSION="\"${SIM_VERSION:-sim}\"" -DMK_PLATFORM="\"${SIM_PLATFORM:-allwinner}\"" -DMK_STORAGE="\"$STORAGE\"" -DMK_CARD="\"$STORAGE-card\"" -DMK_ROOT="\"$PWD\"" \
    src/ui/*.cpp src/net/http.cpp tools/simulator/extras.cpp build/nachbau.o build/libcore.a \
    -o build/market-sim $(pkg-config --libs freetype2) -rdynamic -ldl -lcurl -lpthread -lm

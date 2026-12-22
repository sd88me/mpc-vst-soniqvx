#!/usr/bin/env bash
# ./build.sh [x86|a64|arm32]  offline engine test program in build/<arch>/boot
set -euo pipefail
cd "$(dirname "$0")"; arch="${1:-x86}"; b="build/$arch"; M=third_party/Musashi
mkdir -p "$b" build/gen
[ -f build/gen/m68kops.c ] || { cc -O1 -w -o build/gen/m68kmake $M/m68kmake.c; build/gen/m68kmake build/gen $M/m68k_in.c >/dev/null; }
case "$arch" in
  x86) CC=gcc CXX=g++ F="-O2 -g" ;;
  arm32) CC=arm-linux-gnueabihf-gcc CXX=arm-linux-gnueabihf-g++ F="-O2 -mcpu=cortex-a17 -mtp=cp15 -mfpu=neon-vfpv4 -static" ;;
  a64) R="docker run --rm -u $(id -u):$(id -g) -v $PWD:/b -w /b xenia-a64-builder"; CC="$R aarch64-linux-gnu-gcc"; CXX="$R aarch64-linux-gnu-g++"; F="-O2 -mcpu=cortex-a55 -static" ;;
esac
I="-I$M -Ibuild/gen -Isrc/engine -DMUSASHI_CNF=\"m68kconf_sd1.h\""
for s in $M/m68kcpu.c build/gen/m68kops.c $M/softfloat/softfloat.c; do $CC $F -w $I -c $s -o $b/$(basename $s .c).o; done
$CXX $F -std=c++17 -Wall -Wextra $I src/engine/machine.cpp tests/boot.cpp $b/m68kcpu.o $b/m68kops.o $b/softfloat.o -o $b/boot -lm
$CXX $F -std=c++17 -Wall -Wextra $I src/engine/machine.cpp tests/multi.cpp $b/m68kcpu.o $b/m68kops.o $b/softfloat.o -o $b/multi -lm -pthread

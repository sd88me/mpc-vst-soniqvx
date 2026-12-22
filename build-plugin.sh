#!/usr/bin/env bash
# VFX Beta for both MPC generations -> build/"sd88me - VST - VFX Beta"/ (no ROMs inside).  ./build-plugin.sh [x86 only for tests: test]
set -euo pipefail
cd "$(dirname "$0")"
SDK="${MPC_SDK:-$HOME/mpc-plugin-builder-sdk-next}"; IMG=jade-builder    # Debian gcc cross compilers (scripts/Dockerfile in mpc-vst-jade)
M=third_party/Musashi; OUT="build/sd88me - VST - VFX Beta"
mkdir -p build/gen
[ -f build/gen/m68kops.c ] || { cc -O1 -w -o build/gen/m68kmake $M/m68kmake.c; build/gen/m68kmake build/gen $M/m68k_in.c >/dev/null; }
one() { # name, tool prefix, flags, runner...
  local n=$1 t=$2 f=$3; shift 3; mkdir -p "build/so-$n"
  "$@" bash -euc "cd '${WD:-$PWD}'; o=build/so-$n; F='-O2 $f -fPIC -fvisibility=hidden -DNDEBUG'; I='-I$M -Ibuild/gen -Isrc/engine -I${SDKIN:-$SDK}/framework'
    for s in $M/m68kcpu.c build/gen/m68kops.c $M/softfloat/softfloat.c src/engine/m68kstate.c; do ${t}gcc \$F -w \$I '-DMUSASHI_CNF=\"m68kconf_sd1.h\"' -c \$s -o \$o/\$(basename \$s .c).o; done
    ${t}g++ \$F -std=c++17 -Wall -Wextra \$I '-DMUSASHI_CNF=\"m68kconf_sd1.h\"' -shared -static-libstdc++ -static-libgcc -Wl,--version-script=${SDKIN:-$SDK}/tools/exports.map -Wl,-z,defs -s src/VfxPlugin.cpp src/engine/machine.cpp \$o/*.o -o \$o/vfx.so -lm -ldl -pthread"
}
D="docker run --rm -u $(id -u):$(id -g) -v $PWD:/b -v $SDK:/sdk:ro $IMG"
rm -f build/so-*/vfx.so
one x86 "" "-g" env & P="$!"
if [ "${1:-}" != test ]; then
  WD=/b SDKIN=/sdk one a64 aarch64-linux-gnu- "-mcpu=cortex-a55" $D & P="$P $!"
  WD=/b SDKIN=/sdk one arm32 arm-linux-gnueabihf- "-mcpu=cortex-a17 -mtp=cp15 -mfpu=neon-vfpv4 -mfloat-abi=hard" $D & P="$P $!"
fi
for p in $P; do wait "$p"; done
[ "${1:-}" = test ] && exit
python3 tools/make_skin.py --preview
rm -rf "$OUT"; mkdir -p "$OUT/VST" "$OUT/Plugin Skins" "$OUT/vfx-roms"
cp build/so-a64/vfx.so "$OUT/VST/vfxbeta-arm64.so"; cp build/so-arm32/vfx.so "$OUT/VST/vfxbeta-arm32.so"
cp -r skins/. "$OUT/Plugin Skins/"; cp -r browser_images "$OUT/Plugin Skins/"; cp plugin.json "$OUT/"; cp "$SDK/LICENSE" "$OUT/LICENSE-MPC-SDK.txt"
echo "Put your own VFX ROM dumps here (any file names): VFX OS 2.30 low and high, u14, u15, u16." > "$OUT/vfx-roms/README.txt"
printf '<?xml version="1.0" encoding="utf-8"?>\n<plugincontent version="1.0">\n    <version>0.3.0.0</version>\n    <uiversion>0.1.0.0</uiversion>\n</plugincontent>\n' > "$OUT/version.xml"
python3 "$SDK/tools/validate.py" "$OUT"

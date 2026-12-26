#!/usr/bin/env bash
# The release zips (arm64 for Gen2, arm32 for Gen1 and Force) into dist/release/. No ROMs go in.
# MPC_VST: a current checkout of open-mpc/mpc-vst-plugins. MPC_SDK: the plugin builder.
set -euo pipefail
cd "$(dirname "$0")/.."
VST="${MPC_VST:-$HOME/mpc-vst-plugins}"
VER="$(python3 -c 'import json; print(json.load(open("plugin.json"))["version"])')"
[ -z "$(git status --porcelain --untracked-files=no)" ] || { echo "commit first" >&2; exit 1; }
./build-plugin.sh
mkdir -p build/release dist/release
W="$(mktemp -d build/release/XXXXXX)"; F="$W/sd88me - VST - SoniqVX"; O="$(mktemp -d dist/release/XXXXXX)"
mkdir -p "$F/VST"
cp -r "build/sd88me - VST - SoniqVX/Plugin Skins" "build/sd88me - VST - SoniqVX/version.xml" "build/sd88me - VST - SoniqVX/LICENSE-MPC-SDK.txt" LICENSE.md LICENCES.txt "$F/"
cp "build/sd88me - VST - SoniqVX/VST/vfxbeta-arm64.so" "build/sd88me - VST - SoniqVX/VST/vfxbeta-arm32.so" "$F/VST/"
cp plugin.json "$F/"
if find "$F" -type f \( -iname '*.bin' -o -iname '*.syx' -o -iname '*.rom' \) | grep -q .; then echo "ROM in the package" >&2; exit 1; fi
python3 "$VST/tools/sdk_release.py" "$F" --version "$VER" --id soniqvx --repo sd88me/mpc-vst-soniqvx --license GPL-3.0-or-later -o "$O" \
  --requires "Your own VFX ROMs (OS 2.30 and wave ROMs u14, u15, u16). On Gen1 MPCs and the Force it is heavy: about two thirds of one CPU core." \
  --user-data vfx-roms --user-files release/user-files.json
python3 "$VST/tools/sdk_zip.py" "$O/SoniqVX-$VER-mpc-sdk.zip" "$O"/*-mpc-armv7.zip "$O"/*-mpc-aarch64.zip
for z in "$O"/*-mpc-armv7.zip "$O"/*-mpc-aarch64.zip; do python3 "$VST/tools/catalog_check.py" "$z" --catalog; done
(cd "$O" && sha256sum *.zip); echo "zips in $O"

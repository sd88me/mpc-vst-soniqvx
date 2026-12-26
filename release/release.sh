#!/usr/bin/env bash
# The release zips (arm64: Gen2 only, the 32-bit build is untested) into dist/release/. No ROMs go in.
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
cp "build/sd88me - VST - SoniqVX/VST/vfxbeta-arm64.so" "$F/VST/"
python3 - "$F/plugin.json" <<'PY'
import json, sys
m = json.load(open("plugin.json")); m.pop("file32"); json.dump(m, open(sys.argv[1], "w"), indent=2)
PY
if find "$F" -type f \( -iname '*.bin' -o -iname '*.syx' -o -iname '*.rom' \) | grep -q .; then echo "ROM in the package" >&2; exit 1; fi
python3 "$VST/tools/sdk_release.py" "$F" --version "$VER" --id soniqvx --repo sd88me/mpc-vst-soniqvx --license GPL-3.0-or-later -o "$O" \
  --requires "Your own VFX ROMs (OS 2.30 and wave ROMs u14, u15, u16). Gen2 (aarch64) MPCs only." \
  --user-data vfx-roms --user-files release/user-files.json
python3 "$VST/tools/sdk_zip.py" "$O/SoniqVX-$VER-mpc-sdk.zip" "$O"/*-mpc-aarch64.zip
python3 "$VST/tools/catalog_check.py" "$O"/*-mpc-aarch64.zip --catalog
(cd "$O" && sha256sum *.zip); echo "zips in $O"

#!/bin/sh
# Builds and runs the offline checks side by side. Needs private/roms and build/so-x86/vfx.so (./build-plugin.sh test).
cd "$(dirname "$0")/.." || exit 1
export VFX_ROMS="$PWD/private/roms"; SO=build/so-x86/vfx.so; SDK="${MPC_SDK:-$HOME/mpc-plugin-builder-sdk-next}"; L=build/test-logs; mkdir -p build/x86 build/empty $L; rm -f $L/*.txt
for t in edit_test plugin_test; do g++ -O1 -std=c++17 -w -I"$SDK/framework" tests/$t.cpp -o build/x86/$t -ldl -pthread || exit 1; done
for t in snapshot multi resample_test; do    # the engine by itself
	g++ -O2 -flto=auto -std=c++20 -w -Isrc/engine -Ithird_party/tus -Ithird_party/tus/ensoniqCommon -Ithird_party/tus/ensoniqCommon/es5510 tests/$t.cpp src/engine/machine.cpp build/so-x86/third_party_tus_*.o -o build/x86/$t -pthread || exit 1
done
[ -x build/x86/host_sim ] || g++ -O1 -std=c++17 -w -I"$SDK/framework" "$SDK/tools/host-sim/host_sim.cpp" -o build/x86/host_sim -ldl -pthread || exit 1
run() { n=$1; shift; { timeout 120 "$@" > $L/$n.txt 2>&1; echo $? > $L/$n.code; } & }
rm -f $L/*.code
for w in voices effects sounds favourites full; do run $w build/x86/edit_test $SO $w; done
export VFX_FAVS="$PWD/build/favs-other.dat"    # never the user's own
run plugin build/x86/plugin_test $SO build/empty
run snapshot build/x86/snapshot "$VFX_ROMS"
run multi build/x86/multi "$VFX_ROMS"
run resample build/x86/resample_test
run host_sim build/x86/host_sim $SO test
run skin python3 tests/skin_check.py ../mpc-vst-jade/skins/TUI.json ../mpc-vst-weasel208/skins/TUI.json ../mpc-vst-euclid/skins/TUI.json
wait
bad=0; for f in $L/*.code; do n=$(basename $f .code); if [ "$(cat $f)" = 0 ] && ! grep -q "FAILED" $L/$n.txt; then echo "ok    $n"; else echo "FAIL  $n (see $L/$n.txt)"; bad=1; fi; done; exit $bad

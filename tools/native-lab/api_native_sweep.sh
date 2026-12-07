#!/usr/bin/env bash
# for: task API-49 (7 Dec 2026)
# Builds and runs task API's native device checks of 7 Dec in one go (Linux or macOS; cmake, a C++17 compiler, cargo, node
# with Playwright). From the repository's root:   tools/native-lab/api_native_sweep.sh [--reports] [WORKDIR]
#   gates (exit 1 when one fails): api_presets_cost, api_bh_presets_cost, api_fx_idle_cost, api_inst_idle_cost,
#     api_fx_extremes, api_inst_extremes, api_rates_check (ASan), api_blocks_check (ASan), api_fx_presets_check,
#     api_inst_presets_check, api_twins_check, api_fx_dead_knobs (task API-62/63), api_fx_tailsleep_cut (task API-70; also at an export's window and call size); on x86 also api_fx_denormal_check, api_inst_denormal_check (task API-61; timing: run it alone)
#   --reports also runs the knob-jump click reports (api_fx_knob_clicks, api_inst_knob_clicks; they never fail)
# Each tool's own header says what it checks. Output: WORKDIR/<tool>.txt (WORKDIR defaults to /tmp/api-sweep).
set -u
REP=0; [ "${1:-}" = "--reports" ] && { REP=1; shift; }
W=${1:-/tmp/api-sweep}; mkdir -p "$W"
X=""; case "$(uname -m)" in x86_64) X="-mno-sse4.2";; esac   # the runner's CPU (docs/lanes/api-next.md tips)
LIBC="-DLIBC_NAMESPACE=__llvm_libc_al -Inative/third_party/llvm-libc -Inative/third_party/llvm-libc/include"
say() { printf '%s\n' "$*"; }
set -e
say "== build: instruments (plain and ASan), the engine's libraries (fdlibm, rustfft through albus)"
cmake -S native/instruments -B "$W/binst" -DCMAKE_BUILD_TYPE=Release "-DCMAKE_CXX_FLAGS=$X" >/dev/null
cmake --build "$W/binst" -j4 --target al_instruments >/dev/null 2>>"$W/build.log"
cmake -S native/instruments -B "$W/binst_asan" -DCMAKE_BUILD_TYPE=RelWithDebInfo "-DCMAKE_CXX_FLAGS=$X -fsanitize=address -fno-omit-frame-pointer" >/dev/null
cmake --build "$W/binst_asan" -j4 --target al_instruments >/dev/null 2>>"$W/build.log"
cmake -S native -B "$W/nbuild" "-DCMAKE_CXX_FLAGS=$X" >/dev/null
cmake --build "$W/nbuild" -j4 --target albus >/dev/null 2>>"$W/build.log"
IO="$W/binst/CMakeFiles/al_instruments.dir/*.o"; IA="$W/binst_asan/CMakeFiles/al_instruments.dir/*.o"
ENG="native/engine/core/devices.cpp $W/nbuild/libal_fdlibm.a $W/nbuild/cargo/release/librustfft_ffi.a -lpthread -ldl"
say "== dump: FXDEF ranges, effect and instrument presets from the page"
node tools/native-lab/api_fx_ranges.js "$W/ranges.json"
node tools/native-lab/api_fx_presets_dump.js "$W/fxpre.json"
node tools/native-lab/api_inst_presets_dump.js "$W/instpre.json"
say "== compile"
g++ -O2 -std=c++17 $X -c native/third_party/fdlibm/ieee754.cc -o "$W/fdlibm.o"
g++ -O2 -std=c++17 $X $LIBC tools/native-lab/api_presets_cost.cpp $IO -o "$W/api_presets_cost"
g++ -O2 -std=c++17 $X $LIBC tools/native-lab/api_inst_idle_cost.cpp $IO -o "$W/api_inst_idle_cost"
g++ -O2 -std=c++17 $X $LIBC tools/native-lab/api_inst_extremes.cpp $IO -o "$W/api_inst_extremes"
g++ -O2 -std=c++17 $X $LIBC -Inative/engine/core tools/native-lab/api_inst_presets_check.cpp $IO -o "$W/api_inst_presets_check"
g++ -O2 -std=c++17 $X -Inative/engine/core -Inative/third_party/llvm-libc -Inative/third_party/llvm-libc/include tools/native-lab/api_bh_presets_cost.cpp "$W/fdlibm.o" -o "$W/api_bh_presets_cost"
for t in api_fx_idle_cost api_fx_extremes api_fx_presets_check; do
  g++ -O2 -std=c++17 $X -ffp-contract=off -Inative/engine/core -Inative/third_party/llvm-libc -Inative/third_party/llvm-libc/include tools/native-lab/$t.cpp $ENG -o "$W/$t"
done
for t in api_rates_check api_blocks_check; do
  g++ -O1 -g -std=c++17 $X -fsanitize=address -ffp-contract=off $LIBC -Inative/engine/core tools/native-lab/$t.cpp $IA ${ENG} -o "$W/$t"
done
g++ -O2 -std=c++17 $X -ffp-contract=off $LIBC -Inative/engine/core tools/native-lab/api_twins_check.cpp $IO $ENG -o "$W/api_twins_check"
g++ -O2 -std=c++17 $X -ffp-contract=off -Inative/engine/core -Inative/third_party/llvm-libc -Inative/third_party/llvm-libc/include tools/native-lab/api_fx_dead_knobs.cpp $ENG -o "$W/api_fx_dead_knobs"
g++ -O2 -std=c++17 $X -ffp-contract=off -Inative/engine/core -Inative/third_party/llvm-libc -Inative/third_party/llvm-libc/include tools/native-lab/api_fx_tailsleep_cut.cpp $ENG -o "$W/api_fx_tailsleep_cut"
cp "$W/api_fx_tailsleep_cut" "$W/api_fx_tailsleep_cut_export"   # the same check on an export's window (4096) and call size (512)
DN=0; [ "$(uname -m)" = x86_64 ] && DN=1
if [ $DN = 1 ]; then
  g++ -O2 -std=c++17 $X -ffp-contract=off -Inative/engine/core -Inative/third_party/llvm-libc -Inative/third_party/llvm-libc/include tools/native-lab/api_fx_denormal_check.cpp $ENG -o "$W/api_fx_denormal_check"
  g++ -O2 -std=c++17 $X $LIBC tools/native-lab/api_inst_denormal_check.cpp $IO -o "$W/api_inst_denormal_check"
fi
if [ $REP = 1 ]; then
  g++ -O2 -std=c++17 $X -ffp-contract=off -Inative/engine/core -Inative/third_party/llvm-libc -Inative/third_party/llvm-libc/include tools/native-lab/api_fx_knob_clicks.cpp $ENG -o "$W/api_fx_knob_clicks"
  g++ -O2 -std=c++17 $X $LIBC tools/native-lab/api_inst_knob_clicks.cpp $IO -o "$W/api_inst_knob_clicks"
fi
set +e
fails=0
run() { local n=$1; shift; "$W/$n" "$@" > "$W/$n.txt" 2>&1; local r=$?; say "$( [ $r = 0 ] && echo 'ok  ' || echo 'FAIL') $n: $(/usr/bin/tail -n 1 "$W/$n.txt" 2>/dev/null || tail -n 1 "$W/$n.txt")"; [ $r = 0 ] || fails=$((fails + 1)); }
say "== run"
run api_presets_cost; run api_bh_presets_cost; run api_fx_idle_cost; run api_inst_idle_cost
run api_fx_extremes "$W/ranges.json"; run api_inst_extremes
run api_rates_check "$W/ranges.json"; run api_blocks_check "$W/ranges.json"
run api_fx_presets_check "$W/fxpre.json"; run api_inst_presets_check "$W/instpre.json"
run api_twins_check; run api_fx_dead_knobs "$W/ranges.json" "$W/fxpre.json"; run api_fx_tailsleep_cut "$W/ranges.json"; run api_fx_tailsleep_cut_export "$W/ranges.json" --q 4096 --b 512
if [ $DN = 1 ]; then run api_fx_denormal_check; run api_inst_denormal_check; fi
if [ $REP = 1 ]; then run api_fx_knob_clicks "$W/ranges.json"; run api_inst_knob_clicks; fi
say "api_native_sweep: $( [ $fails = 0 ] && echo PASS || echo "FAIL $fails" ) (outputs in $W)"
exit $(( fails > 0 ))

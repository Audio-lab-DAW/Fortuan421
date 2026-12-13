# for: task WSE (+ WSH: Complex High, wse_high.h). Rebuilds the stretch core (tools/edits/wse/wse.js) from wse.cpp with Emscripten 7.0.5.
# Needs: emsdk (source emsdk_env.sh), Signalsmith-Audio/signalsmith-stretch (MIT) at $SS/signalsmith-stretch and
# Signalsmith-Audio/linear (MIT) at $SS/signalsmith-linear. The result is pasted into index.html by wse_edit.py.
set -e; SS=${SS:-/tmp/st/src}; cd "$(dirname "$0")"
em++ wse.cpp -o wse.js -I"$SS" -I"$SS/signalsmith-stretch/repo/include" -std=c++17 -O3 -msimd128 -fno-exceptions -fno-rtti \
 -sEXPORT_NAME=WSEMod -sSINGLE_FILE=1 -sMODULARIZE -sENVIRONMENT=worker,node -sNO_EXIT_RUNTIME=1 -sFILESYSTEM=0 \
 -sEXPORTED_FUNCTIONS=_wseAlloc,_wseFree,_wseRender,_wseRenderHigh -sEXPORTED_RUNTIME_METHODS=HEAPF32,HEAPF64 \
 -sINITIAL_MEMORY=16mb -sALLOW_MEMORY_GROWTH=1 -sMAXIMUM_MEMORY=4gb -sDYNAMIC_EXECUTION=0

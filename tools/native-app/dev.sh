#!/usr/bin/env bash
# task NUI stage 3: the fast local loop for Fortuan Native (Ilja's Mac mini, or any Mac / Linux machine).
#
#   tools/native-app/dev.sh            native app: build, start it, and on every saved change under native/app/
#                                       rebuild (incremental, Ninja) and restart it. A failed build keeps the old app running.
#   tools/native-app/dev.sh web        the same C++ app in the browser (WebAssembly): http://localhost:8766/
#                                       rebuilds on change and the open page reloads by itself.
#   tools/native-app/dev.sh preview    no compiler needed: downloads the newest browser preview that CI built
#                                       (release 'fortuan-native-preview') and serves it on http://localhost:8766/
#   add --once to build (and start) one time without watching.
#
# Everything it downloads (prebuilt Skia, fonts, the Emscripten SDK for 'web') goes to ~/.cache/fortuan-native, never into the
# repository. Needs: Xcode command line tools, cmake (brew install cmake ninja). Ninja is used when installed.
set -euo pipefail
MODE="${1:-native}"; ONCE=0
for a in "$@"; do [ "$a" = --once ] && ONCE=1; done
[ "$MODE" = --once ] && MODE=native
ROOT="$(cd "$(dirname "$0")/../.." && pwd)"
CACHE="${FN_CACHE:-$HOME/.cache/fortuan-native}"
PORT="${FN_PORT:-8766}"
EMSDK_VERSION=4.0.10   # skia-pack's WASM Skia links with this one (checked in CI)
mkdir -p "$CACHE"
say() { printf '\033[1;36m[fortuan-native]\033[0m %s\n' "$*"; }
GEN=(); command -v ninja > /dev/null && GEN=(-G Ninja)
OS=$(uname -s); ARCH=$(uname -m)

skia_for() {  # platform name for fetch_skia.sh
  case "$1" in
    web) echo wasm-Release-wasm ;;
    *) if [ "$OS" = Darwin ]; then [ "$ARCH" = arm64 ] && echo macos-Release-arm64 || echo macos-Release-x64; else echo linux-Release-x64; fi ;;
  esac
}

stamp() {  # a fingerprint of every source file's time and size
  if [ "$OS" = Darwin ]; then find "$ROOT/native/app" -type f -exec stat -f '%m %z %N' {} +
  else find "$ROOT/native/app" -type f -printf '%T@ %s %p\n'; fi
}

wait_change() {  # blocks until a file under native/app changes
  if command -v fswatch > /dev/null; then fswatch -1 -r -l 0.3 "$ROOT/native/app" > /dev/null; return; fi
  local a b; a=$(stamp | sort | shasum | cut -c1-40)
  while :; do sleep 0.5; b=$(stamp | sort | shasum | cut -c1-40); [ "$a" != "$b" ] && return; done
}

# ---- preview: CI's browser build, no toolchain -------------------------------------------------------------------------
if [ "$MODE" = preview ]; then
  D="$CACHE/web-preview"; rm -rf "$D"; mkdir -p "$D"
  say "downloading the newest browser preview…"
  curl -fsSL -o "$D/web.zip" "https://github.com/Audio-lab-DAW/Fortuan421/releases/download/fortuan-native-preview/Fortuan-Native-web.zip"
  (cd "$D" && unzip -q web.zip && rm web.zip)
  W=$(dirname "$(find "$D" -name index.html | head -1)")
  say "open http://localhost:$PORT/  (Ctrl+C stops)"
  (sleep 1; [ "$OS" = Darwin ] && open "http://localhost:$PORT/") &
  exec python3 "$ROOT/tools/native-app/serve_web.py" "$W" "$PORT"
fi

SK=$("$ROOT/tools/native-app/fetch_skia.sh" "$(skia_for "$MODE")" "$CACHE/skia")

# ---- web: Emscripten build + local server + auto reload --------------------------------------------------------------
if [ "$MODE" = web ]; then
  E="$CACHE/emsdk"
  if [ ! -x "$E/upstream/emscripten/emcc" ]; then
    say "installing the Emscripten SDK $EMSDK_VERSION (once, ~400 MB)…"
    [ -d "$E/.git" ] || git clone -q --depth 1 https://github.com/emscripten-core/emsdk.git "$E"
    (cd "$E" && ./emsdk install "$EMSDK_VERSION" > /dev/null && ./emsdk activate "$EMSDK_VERSION" > /dev/null)
  fi
  # shellcheck disable=SC1091
  source "$E/emsdk_env.sh" > /dev/null 2>&1
  FONTS=$("$ROOT/tools/native-app/fetch_fonts.sh" "$CACHE/fonts")
  B="$ROOT/build-web"
  [ -f "$B/CMakeCache.txt" ] || emcmake cmake -S "$ROOT/native/app" -B "$B" "${GEN[@]}" -DSKIA_DIR="$SK" -DFN_FONT_DIR="$FONTS" -DCMAKE_BUILD_TYPE=Release > /dev/null
  say "building for the browser…"
  cmake --build "$B" --target fortuan_native > "$B/last-build.txt" 2>&1 || { grep -E 'error' "$B/last-build.txt" | head -30; exit 1; }
  date +%s > "$B/dev-version.txt"
  [ "$ONCE" = 1 ] && { say "built: $B/index.html"; exit 0; }
  python3 "$ROOT/tools/native-app/serve_web.py" "$B" "$PORT" &
  SRV=$!; trap 'kill $SRV 2>/dev/null' EXIT
  (sleep 1; [ "$OS" = Darwin ] && open "http://localhost:$PORT/") &
  say "watching native/app/ (Ctrl+C stops)"
  while :; do
    wait_change
    say "change seen: rebuilding…"
    T0=$(date +%s)
    if cmake --build "$B" --target fortuan_native > "$B/last-build.txt" 2>&1; then
      date +%s > "$B/dev-version.txt"; say "built in $(( $(date +%s) - T0 )) s, the page reloads"
    else
      grep -E 'error' "$B/last-build.txt" | head -20; say "build failed: the page keeps the last good build"
    fi
  done
fi

# ---- native: incremental build + restart ---------------------------------------------------------------------------
B="$ROOT/build-native"
[ -f "$B/CMakeCache.txt" ] || cmake -S "$ROOT/native/app" -B "$B" "${GEN[@]}" -DSKIA_DIR="$SK" -DCMAKE_BUILD_TYPE=Release > /dev/null
if [ "$OS" = Darwin ]; then APP="$B/Fortuan Native.app/Contents/MacOS/Fortuan Native"; TARGET=fortuan_native; else APP="$B/fortuan_native_headless"; TARGET=fortuan_native_headless; fi
PID=""
start() {
  if [ "$OS" = Darwin ]; then "$APP" > "$B/app.log" 2>&1 & PID=$!; else "$APP" --out "$B/headless-out" | tail -3; fi
}
stop() { [ -n "$PID" ] && kill "$PID" 2>/dev/null && wait "$PID" 2>/dev/null; PID=""; }
trap stop EXIT
say "building…"; T0=$(date +%s)
cmake --build "$B" --target "$TARGET" > "$B/last-build.txt" 2>&1 || { grep -E 'error' "$B/last-build.txt" | head -30; exit 1; }
say "built in $(( $(date +%s) - T0 )) s"; start
[ "$ONCE" = 1 ] && { trap - EXIT; exit 0; }
say "watching native/app/ (Ctrl+C stops)"
while :; do
  wait_change
  say "change seen: rebuilding…"; T0=$(date +%s)
  if cmake --build "$B" --target "$TARGET" > "$B/last-build.txt" 2>&1; then
    say "built in $(( $(date +%s) - T0 )) s: restarting"; stop; start
  else
    grep -E 'error' "$B/last-build.txt" | head -20; say "build failed: the running app stays as it was"
  fi
done

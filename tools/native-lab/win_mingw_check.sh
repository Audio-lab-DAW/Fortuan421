#!/bin/bash
# task NB win-mingw (5 Dec): a quick local check that 421Brain still builds and links for Windows, without a
# Windows machine. GitHub's 'windows' job (clang-cl) decides; this catches most breaks an hour earlier.
# Needs: apt g++-mingw-w64-x86-64-posix, cmake, ninja, cargo with 'rustup target add x86_64-pc-windows-gnu'.
# Usage: tools/native-lab/win_mingw_check.sh [build dir]   (default: a folder under $TMPDIR, kept for reuse)
# Prints 'win-mingw: PASS <n> programs' or 'win-mingw: FAIL' with the failing lines; exit code 0 / 1.
set -u
ROOT="$(cd "$(dirname "$0")/../.." && pwd)"
B="${1:-${TMPDIR:-/tmp}/al-win-mingw}"
mkdir -p "$B"
CARGO_REAL="$(command -v cargo || echo "$HOME/.cargo/bin/cargo")"
for t in x86_64-w64-mingw32-g++-posix cmake ninja; do
  command -v "$t" >/dev/null || { echo "win-mingw: SKIP ($t missing)"; exit 0; }
done
"$CARGO_REAL" --version >/dev/null 2>&1 || { echo "win-mingw: SKIP (cargo missing)"; exit 0; }

cat > "$B/mingw.cmake" <<EOF
set(CMAKE_SYSTEM_NAME Windows)
set(CMAKE_C_COMPILER x86_64-w64-mingw32-gcc-posix)
set(CMAKE_CXX_COMPILER x86_64-w64-mingw32-g++-posix)
set(CMAKE_RC_COMPILER x86_64-w64-mingw32-windres)
set(CMAKE_FIND_ROOT_PATH_MODE_PROGRAM NEVER)
set(CMAKE_C_FLAGS_INIT "-D_USE_MATH_DEFINES -DNOMINMAX")
set(CMAKE_CXX_FLAGS_INIT "-D_USE_MATH_DEFINES -DNOMINMAX -include $ROOT/native/common/win_mathfix.h")
EOF
# CMake calls cargo with --target-dir D and expects D/release/librustfft_ffi.a: build the Windows crate and put it there.
cat > "$B/cargo_win.sh" <<EOF
#!/bin/bash
D=""; prev=""; for a in "\$@"; do [ "\$prev" = "--target-dir" ] && D="\$a"; prev="\$a"; done
"$CARGO_REAL" "\$@" --target x86_64-pc-windows-gnu || exit 1
mkdir -p "\$D/release" && cp "\$D/x86_64-pc-windows-gnu/release/librustfft_ffi.a" "\$D/release/"
EOF
chmod +x "$B/cargo_win.sh"

cmake -S "$ROOT/native" -B "$B/build" -G Ninja -DCMAKE_TOOLCHAIN_FILE="$B/mingw.cmake" \
  -DCMAKE_BUILD_TYPE=Release -DAL_CARGO="$B/cargo_win.sh" > "$B/configure.log" 2>&1 \
  || { echo "win-mingw: FAIL (configure)"; tail -20 "$B/configure.log"; exit 1; }
J=$(( $(nproc) > 2 ? $(nproc) - 1 : 1 ))
if nice ninja -C "$B/build" -j "$J" -k 0 > "$B/build.log" 2>&1; then
  echo "win-mingw: PASS $(ls "$B/build"/*.exe 2>/dev/null | wc -l) programs (alengine, alengine_null, aldoc and the checks)"
  exit 0
fi
echo "win-mingw: FAIL"
grep -E 'FAILED|error' "$B/build.log" | sort -u | head -30
exit 1

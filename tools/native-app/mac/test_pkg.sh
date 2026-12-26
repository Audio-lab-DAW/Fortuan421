#!/bin/bash
# Installs Fortuan-Mac.pkg the way `installer` does, looks at what it left, runs the installed app's own check, removes it.
#   tools/native-app/mac/test_pkg.sh <Fortuan-Mac.pkg> <out dir>
set -uo pipefail
PKG=$1; OUT=$2; mkdir -p "$OUT"
APP="/Applications/Fortuan Native.app"; BIN="$APP/Contents/MacOS/Fortuan Native"
fails=0
check() { if eval "$2" > /dev/null 2>&1; then echo "ok    $1"; else echo "FAIL  $1"; fails=$((fails + 1)); fi; }
[ -e "$APP" ] && { echo "an installed Fortuan is on this machine: not touching it"; exit 1; }
echo "--- the package"
check "it holds one app and its script" "pkgutil --payload-files '$PKG' | grep -q 'Fortuan Native.app/Contents/MacOS/Fortuan Native' && pkgutil --expand '$PKG' '$OUT/expanded' && test -x '$OUT/expanded/app.pkg/Scripts/postinstall'"
check "the picture and the two pages are in it" "test -f '$OUT/expanded/Resources/background.png' -a -f '$OUT/expanded/Resources/welcome.html' -a -f '$OUT/expanded/Resources/conclusion.html'"
echo "--- install"
check "installer ends with 0" "sudo installer -pkg '$PKG' -target / > '$OUT/install.txt' 2>&1"
check "the app is in Applications" "test -x '$BIN'"
echo "      owner: $(stat -f %Su "$APP" 2>/dev/null), me: $(id -un)"
check "the app belongs to the person who installed it, not to root" "test \"\$(stat -f %Su '$APP')\" = \"\$(id -un)\" && test \"\$(stat -f %Su '$BIN')\" = \"\$(id -un)\""
check "its own folder can be written without a password (the updater needs that)" "touch '$APP/Contents/.w' && rm '$APP/Contents/.w'"
check "the seal is whole" "codesign --verify --deep --strict '$APP'"
check "no download mark on it" "! xattr -r '$APP' | grep -q com.apple.quarantine"
check "macOS knows the package" "pkgutil --pkg-info com.fortuan.421.native"
echo "--- the installed app runs"
"$BIN" --selftest "$OUT/gpu" > "$OUT/selftest.txt" 2>&1; code=$?
if grep -q 'no GPU context' "$OUT/gpu/summary.json" 2>/dev/null; then echo "skip  this machine has no Metal device"; else check "its own check passes (ended with $code)" "test $code -eq 0 -a -f '$OUT/gpu/summary.json'"; fi
echo "--- install again over it"
check "installer ends with 0" "sudo installer -pkg '$PKG' -target /"
check "still belongs to me" "test \"\$(stat -f %Su '$BIN')\" = \"\$(id -un)\""
echo "--- remove"
rm -rf "$APP"; sudo pkgutil --forget com.fortuan.421.native > /dev/null 2>&1
check "gone" "! test -e '$APP'"
echo "$fails failed"
exit $((fails > 0))

#!/bin/bash
# mac.sh OLD_ZIP: the published old app finds, downloads and installs the newest release, in a home folder of its own
set -euo pipefail
D=$(mktemp -d "$RUNNER_TEMP/live.XXXX"); mkdir -p "$D/home/Library/Application Support" "$D/Apps"
trap 'rm -rf "$D"' EXIT
clang++ -fobjc-arc -dynamiclib -arch arm64 -framework Cocoa "$(dirname "$0")/enter.mm" -o "$D/enter.dylib"
ditto -x -k "$1" "$D/Apps"
APP="$D/Apps/Fortuan Native.app"; BIN="$APP/Contents/MacOS/Fortuan Native"; SET="$D/home/Library/Application Support/Fortuan Native"
ver() { "$BIN" --update-probe "$D/v.txt" >/dev/null 2>&1; cat "$D/v.txt"; }
OLD=$(ver)
curl -fsSL "https://github.com/$GITHUB_REPOSITORY/releases/latest/download/fortuan-native-manifest.json" -o "$D/m.json"
NEW=$(python3 -c "import json,sys;m=json.load(open(sys.argv[1]));print(m['version'],m['build'])" "$D/m.json")
echo "installed: $OLD   published: $NEW"
[ "$OLD" != "$NEW" ] || { echo "nothing newer is published"; exit 1; }
export HOME="$D/home" CFFIXED_USER_HOME="$D/home"   # the key helper goes to the app alone, not to system tools
FN_LIVE_PRESS=1 FN_UPDATE_NO_START=1 DYLD_INSERT_LIBRARIES="$D/enter.dylib" "$BIN" > "$D/app.log" 2>&1 & P=$!
rc=running
for i in $(seq 150); do kill -0 $P 2>/dev/null || { rc=0; wait $P || rc=$?; break; }; sleep 2; [ $((i % 5)) = 0 ] && ls "$SET/updates" 2>/dev/null | tr '\n' ' ' || true; done
echo; head -8 "$D/app.log"; echo "the old app closed: exit $rc"
cat "$SET/update-log.txt" 2>/dev/null || true
[ "$rc" != running ] || { kill $P; echo "FAIL it never closed"; exit 1; }
for i in $(seq 60); do [ -f "$SET/updates/result.json" ] && break; sleep 1; done
cat "$SET/updates/result.json"; echo
unset FN_LIVE_PRESS
NOW=$("$BIN" --update-probe "$D/v2.txt" >/dev/null 2>&1; cat "$D/v2.txt")
echo "installed now: $NOW"
codesign --verify --deep --strict "$APP" && echo "signature valid"
DYLD_INSERT_LIBRARIES="$D/enter.dylib" "$BIN" > "$D/app2.log" 2>&1 & P=$!
sleep 15
if kill -0 $P 2>/dev/null; then echo "the new version opens and stays open"; UP=1; kill $P; wait $P 2>/dev/null || true; else echo "the new version closed by itself"; UP=0; fi
if [ ! -f "$SET/updates/result.json" ]; then echo "the new version read the result"; fi
[ "$NOW" = "$NEW" ] && [ "$UP" = 1 ] && echo PASS

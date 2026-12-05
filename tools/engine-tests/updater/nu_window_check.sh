#!/bin/sh
# for: task NB
# task NB H25 step 4: the Native Test app's update window and full update in the real desktop app (Linux, xvfb). Needs ELECTRON.
#   node desktop/scripts/sync-app.js   (once: the app copy the shell loads; then git checkout desktop/app-version-dev.json desktop/package.json)
#   ELECTRON=<path to electron> sh tools/engine-tests/updater/nu_window_check.sh
set -u
D=$(cd "$(dirname "$0")" && pwd); T=$(mktemp -d); A="$T/Applications/AudioLab Pro Native Test.app"; fails=0
mk() { mkdir -p "$1/Contents/Resources/bin"; printf '{"engineVersion":"%s","protocol":1}' "$2" > "$1/Contents/Resources/bin/alengine-version.json"; echo "$2" > "$1/Contents/marker"; }
mk "$A" 0.21; Z="$T/z"; mk "$Z/AudioLab Pro Native Test.app" 0.22; (cd "$Z" && zip -qr "$T/full.zip" "AudioLab Pro Native Test.app")
ok() { if eval "$2"; then echo "ok   $1"; else echo "FAIL $1"; fails=$((fails+1)); fi; }
run() { NU_T="$T" NU_OUT="$T/out-$1.json" MODE=$1 AL_NU_SELF="$A" AL_NU_DIR="$T/work-$1" AL_NU_NOLAUNCH=1 AL_NU_QUIT_MS=1 \
  timeout 120 xvfb-run -a "$ELECTRON" --no-sandbox "$D/nu_window_rig.js" > "$T/log-$1.txt" 2>&1; }
run page
ok 'page: label says PAGE UPDATE' "grep -q 'PAGE UPDATE: only the page changes' '$T/out-page.json'"
ok 'page: three lines Page / Engine / App shell' "grep -q 'Page (index.html)' '$T/out-page.json' && grep -q 'Engine (421Thalamus) 0.21, protocol 1' '$T/out-page.json' && grep -q 'App shell' '$T/out-page.json'"
ok 'page: no full update button' "! grep -q 'Full update' '$T/out-page.json'"
ok 'page: About shows the three versions' "grep -q '\"about\": \"Page .*Engine 421Thalamus 0.21.*App shell' '$T/out-page.json'"
ok 'page: the window says Fortuan Pro Native Test (H31 b)' "grep -q '\"head\": \"Updates: Fortuan Pro Native Test ' '$T/out-page.json'"
run full
ok 'full: label says FULL UPDATE with engine 0.22' "grep -q 'FULL UPDATE: new 421Thalamus engine 0.22' '$T/out-full.json'"
ok 'full: buttons Later / Full update (restarts)' "grep -q 'Full update (restarts)' '$T/out-full.json'"
ok 'full: after the click: Ready, the app quits' "grep -q 'Ready. The app now quits' '$T/out-full.json'"
for i in $(seq 1 40); do [ -f "$T/work-full/swap.log" ] && break; sleep 0.5; done
ok 'full: swapped after the app ended' "[ \"\$(cat '$T/work-full/swap.log' 2>/dev/null)\" = ok ] && [ \"\$(cat '$A/Contents/marker')\" = 0.22 ]"
ok 'full: previous app kept' "[ \"\$(cat '$T/Applications/AudioLab Pro Native Test (previous).app/Contents/marker' 2>/dev/null)\" = 0.21 ]"
[ $fails -eq 0 ] || { echo "logs in $T"; tail -20 "$T/log-full.txt"; }
echo "nu_window_check: $fails failed"; [ $fails -eq 0 ] && rm -rf "$T"; exit $fails

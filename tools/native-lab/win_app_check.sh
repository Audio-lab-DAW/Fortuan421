#!/usr/bin/env bash
# task NB N3 W6 part 2 (4 Dec): the Windows Native Test installer, checked the way the user's friend will use it, on
# GitHub's Windows machine (never on anyone's own PC): a silent per-user install into a folder of this run, the installed
# app's headless self-check (AL_NATIVE_SELFCHECK, a temporary settings folder AL_TEST_APPDATA, no window), 421Brain's
# selftest from the installed copy, then the silent uninstall. Every problem is a FAIL line; exit 1 when any.
#   bash tools/native-lab/win_app_check.sh desktop/dist/<name>-Setup-<version>.exe out/winapp
# Runs in Git Bash on windows-2025 (native-ci.yml 'windows', native-app.yml 'windows').
set -u
S="$1"; O="${2:-out/winapp}"
mkdir -p "$O"; O=$(cd "$O" && pwd)
R="${RUNNER_TEMP:-${TEMP:-/tmp}}"
I="$R/al-install"; A="$R/al-appdata"
rm -rf "$I" "$A"; mkdir -p "$A"
w() { cygpath -w "$1" 2>/dev/null || echo "$1"; }
IW=$(w "$I"); AW=$(w "$A")
bad=0
fail() { echo "FAIL $*"; bad=1; }
ok() { echo "ok $*"; }
# Git Bash would turn /S and /D=... into paths: hand the arguments to the installer as they are
export MSYS2_ARG_CONV_EXCL='*'

test -f "$S" || { fail "no installer at $S"; exit 1; }
ok "installer $(basename "$S") ($(($(stat -c %s "$S") / 1048576)) MB)"

# 1. silent install (NSIS: /S silent; /D= the folder, last and unquoted; per user, no administrator)
# The runner's Git Bash (msys) sometimes segfaults while it starts the installer (exit 139 after a few seconds, no app
# written; seen in builds 465, 468, 472, 474, 479 with no change to the installer). The installer never ran, so try again:
# attempts 1-2 start it from bash without `timeout`, attempt 3 starts it through PowerShell.
X=""; r=0
for attempt in 1 2 3; do
  rm -rf "$I"
  if [ "$attempt" -lt 3 ]; then
    "$S" /S "/D=$IW" & ipid=$!
    ( sleep 300; kill "$ipid" 2>/dev/null ) & wd=$!
    wait "$ipid"; r=$?
    kill "$wd" 2>/dev/null; wait "$wd" 2>/dev/null
  else
    powershell.exe -NoProfile -Command "\$p = Start-Process -FilePath '$(w "$S")' -ArgumentList '/S','/D=$IW' -PassThru; if (-not \$p.WaitForExit(300000)) { \$p.Kill() }; exit \$p.ExitCode"; r=$?
  fi
  for i in $(seq 1 60); do
    X=$(ls "$I"/*.exe 2>/dev/null | grep -vi 'uninstall' | head -1)
    [ -n "$X" ] && [ -f "$I/resources/bin/alengine.exe" ] && break
    # a crashed start writes nothing: do not wait the full two minutes for it
    [ "$r" -ge 128 ] && [ "$i" -ge 5 ] && break
    sleep 2
  done
  [ -n "$X" ] && [ -f "$I/resources/bin/alengine.exe" ] && break
  echo "installer attempt $attempt gave exit $r and no app: trying again"
  X=""
done
[ -n "$X" ] && ok "installed (exit $r): $(basename "$X")" || { fail "the installer (exit $r) put no app into $IW"; ls -la "$I" 2>&1 | head -20; exit 1; }
[ -f "$I/resources/bin/alengine.exe" ] && ok "421Brain is installed with the app" || fail "resources/bin/alengine.exe missing in the installed app"
ls "$I"/resources/bin/ > "$O/installed-bin.txt" 2>&1

# 2. 421Brain from the installed copy answers its selftest
"$I/resources/bin/alengine.exe" selftest > "$O/alengine-selftest.json" 2>&1
node -e 'const j=JSON.parse(require("fs").readFileSync(process.argv[1],"utf8"));process.exit(j.ok?0:1)' "$(w "$O/alengine-selftest.json")" \
  && ok "installed alengine.exe selftest" || fail "installed alengine.exe selftest: $(head -c 250 "$O/alengine-selftest.json")"

# 3. the installed app's headless self-check (writes what it can load and quits; temporary settings folder)
SC="$O/selfcheck.json"; rm -f "$SC"
AL_NATIVE_SELFCHECK="$(w "$SC")" AL_TEST_APPDATA="$AW" timeout 120 "$X" > "$O/app-stdout.txt" 2>&1; r=$?
for i in $(seq 1 10); do [ -s "$SC" ] && break; sleep 1; done
if [ -s "$SC" ]; then
  node "$(w "$(dirname "$0")/selfcheck_verify.js")" "$(w "$SC")" > "$O/selfcheck-verify.txt" 2>&1 \
    && ok "the installed app loads 421Brain, the bridge and the feeder (exit $r)" || fail "self-check: $(tail -1 "$O/selfcheck-verify.txt")"
  node -e 'const a=JSON.parse(require("fs").readFileSync(process.argv[1],"utf8"));const t=process.argv[2].toLowerCase();process.exit(String(a.userData||"").toLowerCase().startsWith(t)?0:1)' "$(w "$SC")" "$AW" \
    && ok "the self-check used its temporary settings folder" || fail "the self-check did not use its temporary settings folder ($AW)"
else
  fail "the installed app wrote no self-check (exit $r): $(tail -c 300 "$O/app-stdout.txt")"
fi
# nothing of the self-check stays running
taskkill /F /IM "$(basename "$X")" > /dev/null 2>&1 || true
taskkill /F /IM alengine.exe > /dev/null 2>&1 || true

# 4. silent uninstall (the uninstaller copies itself away and returns at once: wait for the app to go)
U=$(ls "$I"/Uninstall*.exe 2>/dev/null | head -1)
if [ -z "$U" ]; then
  fail "no uninstaller in the installed folder"
else
  timeout 120 "$U" /S > /dev/null 2>&1
  for i in $(seq 1 60); do [ -f "$X" ] || break; sleep 2; done
  [ -f "$X" ] && fail "the silent uninstall left the app in place" || ok "uninstalled"
fi
rm -rf "$I" "$A"

[ "$bad" = 0 ] && echo "win_app_check: PASS" || echo "win_app_check: FAIL"
exit "$bad"

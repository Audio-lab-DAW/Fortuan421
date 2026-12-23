#!/usr/bin/env bash
# Fortuan Preview: a live preview of the newest work on Ilja's Mac mini. A real app window ("Fortuan Preview.app"), beside the installed
# Fortuan and never mixed with it: own name, bundle id, settings folder and key store (FN_PREVIEW in native/app/CMakeLists.txt).
#
#   tools/native-app/preview_mac.sh setup     once: own checkout, first build, ~/Applications/Fortuan Preview.app
#   tools/native-app/preview_mac.sh follow N  started by the app itself (N = its process id), never by hand
#
# Open the app = it follows the newest work: the joint branch of the next update (joint-1835, ...) while that is ahead of main,
# else main. A new commit is built in the background and the preview closes and opens again with it.
# Close the app = the following stops too. Nothing runs at login. A build that fails, or a new version that does not start,
# leaves the last working preview as it was. It waits for the release builds (GitHub runner) on this Mac, builds on the
# small cores while a music app is at work, and does not close the preview while it plays or records, or within two minutes of
# the last touch.
# Everything is in ~/.cache/fortuan-native/preview (log: preview.log). To remove it all, delete that folder and the app, and
# ~/Library/Application Support/Fortuan Preview.
set -uo pipefail
REV=4   # raise it with every change here: the app runs its own copy of this script, and only a newer one replaces it

main() {
  MAIN_AT=""; MAIN_V=""; NEW=""
  HOME_DIR="${FN_PREVIEW_DIR:-$HOME/.cache/fortuan-native/preview}"
  SRC="$HOME_DIR/src"; B="$HOME_DIR/build"; STAGE="$HOME_DIR/next"; OLD="$HOME_DIR/last-good"
  APP="${FN_PREVIEW_APP:-$HOME/Applications/Fortuan Preview.app}"
  BIN="Contents/MacOS/Fortuan Preview"
  SET="$HOME/Library/Application Support/Fortuan Preview"
  REPO="${FN_PREVIEW_REPO:-https://github.com/Audio-lab-DAW/Fortuan421.git}"
  BRANCH="${FN_PREVIEW_BRANCH:-}"; FIXED="$BRANCH"   # empty = pick() finds the newest work
  SELF="$HOME_DIR/preview_mac.sh"   # the copy the app starts: a branch without this script, or with an older one, cannot take it away
  POLL="${FN_PREVIEW_POLL:-30}"
  LOG="$HOME_DIR/preview.log"; PIDFILE="$HOME_DIR/app.pid"; LOCK="$HOME_DIR/follower.pid"
  export GIT_TERMINAL_PROMPT=0
  export PATH="/opt/homebrew/bin:/usr/local/bin:$PATH"
  # rustup's toolchain before Homebrew's rust, as in native-ui.yml
  local tc="$HOME/.rustup/toolchains/stable-$(uname -m | sed s/arm64/aarch64/)-apple-darwin/bin"
  [ -x "$tc/cargo" ] && export PATH="$tc:$PATH"
  mkdir -p "$HOME_DIR"
  case "${1:-}" in
    setup) setup ;;
    follow) follow "${2:-0}" ;;
    *) sed -n '2,15p' "$0"; return 2 ;;
  esac
}

log() { printf '%s %s\n' "$(date '+%d %b %H:%M:%S')" "$*" >> "$LOG"; [ -t 1 ] && echo "$*"; return 0; }
alive() { [ -n "${1:-}" ] && [ "$1" -gt 1 ] 2>/dev/null && kill -0 "$1" 2>/dev/null; }
room() { [ "$(df -m "$HOME_DIR" | awk 'NR==2{print $4}')" -ge "${FN_PREVIEW_ROOM:-1500}" ]; }   # MB really free: never fill the disk, the Mac's memory swaps to it
rev_of() { sed -nE 's/^REV=([0-9]+).*/\1/p' "$1" 2>/dev/null; }
releasing() { pgrep -x Runner.Worker > /dev/null; }   # a release build (or another job) runs on this Mac
trees_of() { git -C "$SRC" rev-parse HEAD:native HEAD:themes HEAD:tools/native-app 2>/dev/null; }   # what the app is made from
head_of() { git -C "$SRC" rev-parse HEAD 2>/dev/null; }

pick() {  # -> BRANCH and NEW (its commit): joint-N while N is ahead of the version main shows, else main
  local refs j m
  if [ -n "$FIXED" ]; then NEW=$(git ls-remote "$REPO" "refs/heads/$FIXED" 2>/dev/null | cut -f1); [ -n "$NEW" ]; return; fi
  refs=$(git ls-remote "$REPO" refs/heads/main 'refs/heads/joint-*' 2>/dev/null) || return 1
  m=$(awk '$2=="refs/heads/main"{print $1}' <<< "$refs"); [ -n "$m" ] || return 1
  if [ "$m" != "$MAIN_AT" ]; then
    git -C "$SRC" fetch -q --depth 1 origin main 2>/dev/null || return 1
    MAIN_V=$(git -C "$SRC" show FETCH_HEAD:native/app/res/daw-version.txt 2>/dev/null | tr -cd 0-9); MAIN_AT="$m"
  fi
  j=$(sed -nE 's#.*refs/heads/joint-([0-9]+)$#\1#p' <<< "$refs" | sort -n | tail -1)
  BRANCH=main; NEW="$m"
  if [ -n "$j" ] && [ "$j" -gt "${MAIN_V:-0}" ]; then
    BRANCH="joint-$j"; NEW=$(awk -v b="refs/heads/$BRANCH" '$2==b{print $1}' <<< "$refs")
  fi
}

need() {  # the folders of tools/ the build files name, so a new one needs no change here
  { echo native-app; grep -rhoE 'tools/[A-Za-z0-9_-]+' "$SRC/native" --include=CMakeLists.txt --include='*.cmake' | cut -d/ -f2; } | sort -u | sed 's#^#tools/#'
}

fetch() {  # the checkout is only ours: it takes over whatever the branch holds
  local r
  if [ ! -d "$SRC/.git" ]; then
    git clone -q --depth 1 --filter=blob:none --sparse --branch "$BRANCH" "$REPO" "$SRC" || return 1
  fi
  git -C "$SRC" fetch -q --depth 1 origin "$BRANCH" && git -C "$SRC" reset -q --hard FETCH_HEAD || return 1
  git -C "$SRC" sparse-checkout set native themes .github tools/native-app && git -C "$SRC" sparse-checkout add $(need) || return 1
  r=$(rev_of "$SRC/tools/native-app/preview_mac.sh")
  if [ ! -f "$SELF" ] || [ "${r:-0}" -gt "$(rev_of "$SELF")" ]; then
    [ -n "$r" ] && cp "$SRC/tools/native-app/preview_mac.sh" "$SELF.new" && mv "$SELF.new" "$SELF"
  fi
  return 0
}

sdk() {  # Steinberg's VST 3 SDK, the version the release builds use, so plug-ins work in the preview too
  local v; v=$(grep -oE 'v3\.[0-9.]+_build_[0-9]+' "$SRC/.github/workflows/native-ui.yml" 2>/dev/null | head -1); v="${v:-v3.8.1_build_84}"
  VST="$HOME_DIR/vst3sdk-$v"
  [ -f "$VST/.ok" ] && return 0
  rm -rf "$HOME_DIR"/vst3sdk-*
  git clone -q --depth 1 --branch "$v" --recursive --shallow-submodules https://github.com/steinbergmedia/vst3sdk.git "$VST" && rm -rf "$VST/doc" "$VST/.git" && touch "$VST/.ok"
}

build() {  # -> STAGE holds the new app, signed and checked
  local sk rev out="$HOME_DIR/last-build.txt"
  : > "$out"
  grep -q FN_PREVIEW "$SRC/native/app/CMakeLists.txt" || { echo "error: $BRANCH cannot be built as the preview" >> "$out"; return 1; }
  sk=$("$SRC/tools/native-app/fetch_skia.sh" "macos-Release-$(uname -m | sed s/x86_64/x64/)" "$HOME_DIR/skia" 2>> "$out") || return 1
  sdk >> "$out" 2>&1 || return 1
  rev=$(git -C "$SRC" log -1 --format='(%h, %cd)' --date=format-local:'%d %b %H:%M')
  cmake -S "$SRC/native/app" -B "$B" -DSKIA_DIR="$sk" -DCMAKE_BUILD_TYPE=Release -DVST3_SDK_ROOT="$VST" -DAL_SDK_EXAMPLES=OFF \
    -DFN_PREVIEW=ON -DFN_PREVIEW_LABEL="$rev" -DFN_PREVIEW_SCRIPT="$SELF" >> "$out" 2>&1 || return 1
  cmake --build "$B" --target fortuan_native -j "$(sysctl -n hw.ncpu)" >> "$out" 2>&1 || return 1
  rm -rf "$STAGE"; mkdir -p "$STAGE"
  cp -cR "$B/Fortuan Preview.app" "$STAGE/" >> "$out" 2>&1 || return 1
  codesign --force --deep --sign - "$STAGE/Fortuan Preview.app" >> "$out" 2>&1 || return 1
  # it starts and draws (offscreen, no window) before it may replace the last one
  "$STAGE/Fortuan Preview.app/$BIN" --selftest "$HOME_DIR/selftest" >> "$out" 2>&1 || return 1
  trees_of > "$STAGE/trees"; head_of > "$STAGE/commit"
}

swap() {  # the new app takes the place of the old one, which stays as last-good
  mkdir -p "$(dirname "$APP")"; rm -rf "$OLD"
  [ -d "$APP" ] && mv "$APP" "$OLD"
  mv "$STAGE/Fortuan Preview.app" "$APP" && mv "$STAGE/commit" "$HOME_DIR/installed-commit" && mv "$STAGE/trees" "$HOME_DIR/installed-trees"; rm -rf "$STAGE"
}

setup() {
  local t0; t0=$(date +%s)
  [ -n "$BRANCH" ] || BRANCH=main
  echo $$ > "$LOCK"; trap 'rm -f "$LOCK"' EXIT   # a preview opened meanwhile does not build in the same folder
  cp "$0" "$SELF.new" && mv "$SELF.new" "$SELF"
  [ -d "$SRC/.git" ] || fetch || { log "setup: could not get the code"; return 1; }
  pick || { log "setup: could not reach GitHub"; return 1; }
  log "setup: getting $BRANCH"
  fetch || { log "setup: could not get the code"; return 1; }
  room || { log "setup: less than ${FN_PREVIEW_ROOM:-1500} MB free on the disk, not building"; return 1; }
  log "setup: building $(head_of | cut -c1-8)"
  build || { log "setup: the build failed, see $HOME_DIR/last-build.txt"; grep -E 'error|Undefined|ld:' "$HOME_DIR/last-build.txt" | head -20; return 1; }
  swap
  log "setup: ready in $(( $(date +%s) - t0 )) s: $APP"
}

music() {  # a music app is at work (its processor use, not only open)
  ps axo pcpu=,command= | awk '$1 > 12 && /\/MacOS\/(Fortuan|Bitwig|Cubase|REAPER|AudioLab)/ && !/--selftest/ {f=1} END {exit !f}'
}
tree() { local c; echo "$1"; for c in $(pgrep -P "$1"); do tree "$c"; done; }
pace() {  # while music or a release build runs, the build keeps to the small cores with slow disk use; else it may use what is free
  local want=-B p; { music || releasing; } && want=-b
  for p in $(tree "$1"); do taskpolicy $want -p "$p" 2>/dev/null; done
  [ "$want" = "$PACE" ] || log "building $([ $want = -b ] && echo 'slowly: a music app or a release build is at work' || echo 'at normal speed')"
  PACE=$want
}

update() {  # 0 = STAGE is ready or nothing to do, 1 = this commit does not build, 2 = try again (no network)
  fetch || return 2
  if [ "$(trees_of)" = "$(cat "$HOME_DIR/installed-trees" 2>/dev/null)" ]; then rm -rf "$STAGE"; head_of > "$HOME_DIR/installed-commit"; return 0; fi
  build
}

is_front() { [ "$(lsappinfo info -only pid "$(lsappinfo front)" 2>/dev/null | grep -oE 'pid"? ?= ?[0-9]+' | grep -oE '[0-9]+$' | head -1)" = "$1" ]; }
untouched() { ioreg -r -d1 -c IOHIDSystem | awk '/"HIDIdleTime"/{print int($NF/1e9); exit}'; }   # seconds since the last key, click or move
in_use() {  # the preview was in front and touched in the last two minutes: the user works in it (USED = the last touch)
  local now t; now=$(date +%s)
  if is_front "$1"; then t=$(untouched); t=$((now - ${t:-0})); [ "$t" -gt "$USED" ] && USED=$t; fi
  [ $((now - USED)) -lt "${FN_PREVIEW_QUIET:-120}" ]
}

follow() {
  echo "$1" > "$PIDFILE"
  alive "$(cat "$LOCK" 2>/dev/null)" && return 0   # the follower of the last window goes on
  echo $$ > "$LOCK"
  renice -n 15 -p $$ > /dev/null 2>&1
  local job="" want="" bad="" asked="" front="" full="" held="" tick=0 gone=0 last=0 t0=0 pid new code said="" busy=""
  USED=$(date +%s)
  log "following ${FIXED:-the newest work}"
  while :; do
    pid=$(cat "$PIDFILE" 2>/dev/null)
    if ! alive "$pid"; then
      if [ -n "$asked" ] && [ -f "$SET/restart-ok" ]; then   # closed for the new version, not by the user
        rm -f "$SET/restart-ok"; asked=""
        reopen "$front"; gone=0; continue
      fi
      gone=$((gone + 1))   # Restart Fortuan inside the app takes a few seconds
      if [ "$gone" -ge 6 ]; then
        [ -n "$job" ] && kill $(tree "$job") 2>/dev/null
        rm -f "$LOCK"; log "the preview was closed: stopped following"; return 0
      fi
      sleep 1; continue
    fi
    gone=0; tick=$(( (tick + 1) % 4 ))
    [ -n "$job" ] && [ "$tick" = 0 ] && kill -0 "$job" 2>/dev/null && pace "$job"
    if [ -n "$job" ] && ! kill -0 "$job" 2>/dev/null; then
      wait "$job"; code=$?
      if [ $code = 0 ]; then
        [ -f "$STAGE/commit" ] && log "built $(cut -c1-8 "$STAGE/commit") in $(( $(date +%s) - t0 )) s" || log "${want:0:8} changes nothing in the app"
      elif [ $code = 2 ]; then
        log "could not get ${want:0:8}, trying again"
      else
        bad="$want"; log "the build of ${want:0:8} failed: the preview stays as it is (last-build.txt)"
      fi
      job=""
    fi
    # out of memory, macOS freezes apps and does not always wake them: a frozen preview cannot close for the new version
    [ -n "$asked" ] && [ "$tick" = 0 ] && kill -CONT "$pid" 2>/dev/null
    if [ -z "$job" ] && [ -z "$asked" ] && [ "$(rev_of "$SELF")" -gt "$REV" ] 2>/dev/null; then   # a newer script goes on from here
      log "going on with script $(rev_of "$SELF")"; rm -f "$LOCK"; exec /bin/bash "$SELF" follow "$pid"
    fi
    busy=""   # looked at only while a new version is on its way
    if [ -z "$asked" ] && { [ -n "$job" ] || [ -f "$STAGE/commit" ]; }; then in_use "$pid" && busy=1; fi
    if [ -z "$job" ] && [ -n "$busy" ] && [ -f "$STAGE/commit" ] && [ "$said" != "$(cat "$STAGE/commit")" ]; then
      said=$(cat "$STAGE/commit"); log "${said:0:8} waits until the preview is not touched for ${FN_PREVIEW_QUIET:-120} s"
    fi
    if [ -z "$job" ] && [ -z "$asked" ] && [ -z "$busy" ] && [ -f "$STAGE/commit" ]; then
      is_front "$pid" && front=1 || front=""
      rm -f "$SET/restart-ok"; asked=1; kill -TERM "$pid"   # it closes once it does not play or record
    fi
    if [ -z "$job" ] && [ -z "$asked" ] && [ $(( $(date +%s) - last )) -ge "$POLL" ]; then
      last=$(date +%s)
      pick && new="$NEW" || new=""
      if [ -n "$new" ] && [ "$new" != "$(cat "$HOME_DIR/installed-commit" 2>/dev/null)" ] && [ "$new" != "$bad" ] &&
         [ "$new" != "$(cat "$STAGE/commit" 2>/dev/null)" ]; then
        if releasing; then
          [ "$held" = "$new" ] || log "new: ${new:0:8}, waiting for the release build on this Mac"
          held="$new"; sleep 1; continue
        fi
        if ! room; then
          [ -z "$full" ] && log "less than ${FN_PREVIEW_ROOM:-1500} MB free on the disk: waiting with ${new:0:8}"
          full=1; continue
        fi
        full=""; want="$new"; t0=$(date +%s); USED=$t0; log "new: ${new:0:8} on $BRANCH, building"
        update &
        job=$!; PACE=""
      fi
    fi
    sleep 1
  done
}

reopen() {
  local pid i args=(-g "$APP" --args --behind)
  [ -n "$1" ] && args=("$APP")
  swap; rm -f "$PIDFILE"
  open "${args[@]}"
  for i in $(seq 1 20); do sleep 1; pid=$(cat "$PIDFILE" 2>/dev/null); alive "$pid" && break; done
  sleep 6
  if alive "$pid"; then log "the preview runs $(cut -c1-8 "$HOME_DIR/installed-commit")"; rm -rf "$OLD"; return 0; fi
  log "the new version did not stay open: the last good one is back"
  bad=$(cat "$HOME_DIR/installed-commit")
  [ -d "$OLD" ] || return 1
  rm -rf "$APP"; mv "$OLD" "$APP"; rm -f "$PIDFILE"
  open "${args[@]}"
  for i in $(seq 1 20); do sleep 1; alive "$(cat "$PIDFILE" 2>/dev/null)" && break; done
}

main "$@"
exit

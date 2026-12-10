#!/usr/bin/env bash
# Release gate on GitHub's runners (task RG2): everything gate.py needs, on ubuntu-latest or macos-latest.
# Python 3 (actions/setup-python) with Playwright and the test libraries, Chromium, Node's Playwright and acorn (tools/release-gate/.deps, found through NODE_PATH),
# Electron (desktop/node_modules, from the lock file), and on Linux xvfb and unprivileged user namespaces for Chromium and Electron.
set -euo pipefail
PW=1.63.0
if [ "$(uname)" = "Linux" ]; then
  # The runner's mirror sometimes serves no package index (10 Dec 23:00: "Unable to locate package"), so update + install is retried as one unit.
  ok=0
  for i in 1 2 3 4; do
    if sudo apt-get update -qq && sudo apt-get install -y -qq xvfb libsndfile1 ffmpeg fonts-dejavu-core > /dev/null; then ok=1; break; fi
    echo "apt attempt $i failed, again in $((i*15)) s"; sleep $((i*15))
  done
  test "$ok" = 1
  sudo sysctl -w kernel.apparmor_restrict_unprivileged_userns=0 > /dev/null 2>&1 || true
fi
python3 -m pip install -q --disable-pip-version-check "playwright==$PW" numpy scipy soundfile soxr librosa pillow matplotlib pyloudnorm lxml
if [ "$(uname)" = "Linux" ]; then python3 -m playwright install --with-deps chromium > /dev/null; else python3 -m playwright install chromium > /dev/null; fi
npm install --silent --no-audit --no-fund --prefix tools/release-gate/.deps "playwright@$PW" acorn@8.14.0 acorn-walk@8.3.4
( cd desktop && npm ci --silent --no-audit --no-fund )
E=$(cd desktop && node -e "process.stdout.write(require('electron'))" | tail -1)
test -x "$E" || { echo "no Electron binary: $E"; exit 1; }
echo "ELECTRON=$E" >> "${GITHUB_ENV:-/dev/null}"
echo "NODE_PATH=$PWD/tools/release-gate/.deps/node_modules" >> "${GITHUB_ENV:-/dev/null}"
echo "set up: python $(python3 -V 2>&1), node $(node -v), electron $E"

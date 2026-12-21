#!/usr/bin/env bash
# task NUI stage 3: download the pinned prebuilt Skia (native/app/skia.lock) for one platform, check its sha256, unpack it.
#   tools/native-app/fetch_skia.sh <platform> <dest>     platform: linux-Release-x64 | macos-Release-arm64 | macos-Release-x64 | windows-Release-x64
# Prints the unpacked folder (pass it to CMake as -DSKIA_DIR=...). A folder that already holds the same tag is reused (CI cache).
set -euo pipefail
P="$1"; D="$2"
HERE="$(cd "$(dirname "$0")/../.." && pwd)"
LOCK="$HERE/native/app/skia.lock"
TAG=$(awk '$1=="tag"{print $2}' "$LOCK")
SUM=$(awk -v p="$P" '$1==p{print $2}' "$LOCK")
[ -n "$SUM" ] || { echo "fetch_skia: no pin for '$P' in skia.lock" >&2; exit 2; }
OUT="$D/skia-$TAG-$P"
if [ -f "$OUT/.ok" ]; then echo "$OUT"; exit 0; fi
mkdir -p "$D"; rm -rf "$OUT"
Z="$D/skia-$TAG-$P.zip"
URL="https://github.com/JetBrains/skia-pack/releases/download/$TAG/Skia-$TAG-$P.zip"
for i in 1 2 3; do
  if curl -fsSL --retry 2 -o "$Z" "$URL"; then break; fi
  echo "fetch_skia: download try $i failed" >&2; sleep $((i * 10))
done
GOT=$( (sha256sum "$Z" 2>/dev/null || shasum -a 256 "$Z") | awk '{print $1}')
[ "$GOT" = "$SUM" ] || { echo "fetch_skia: sha256 mismatch for $P: got $GOT, want $SUM" >&2; exit 3; }
mkdir -p "$OUT"
if command -v unzip > /dev/null; then unzip -q "$Z" -d "$OUT"; else 7z x -bd -y -o"$OUT" "$Z" > /dev/null; fi   # Windows runners: no unzip
rm -f "$Z"
touch "$OUT/.ok"; echo "$OUT"

#!/usr/bin/env bash
# task NUI stage 3/4: the fonts every build bundles (stage 4 embeds them in the app: the same text on Mac, Windows, web, tests).
# Inter (the page's UI font) and JetBrains Mono, both SIL Open Font License 1.1, pinned by sha256.
#   tools/native-app/fetch_fonts.sh <dest>     -> <dest>/Inter-Regular.ttf, Inter-SemiBold.ttf, Inter-Bold.ttf, JetBrainsMono-Regular.ttf, OFL texts
set -euo pipefail
D="$1"; mkdir -p "$D"
[ -f "$D/.ok" ] && { echo "$D"; exit 0; }
T=$(mktemp -d)
get() {  # url sha256 file
  for i in 1 2 3; do curl -fsSL -o "$T/$3" "$1" && break; sleep $((i * 5)); done
  GOT=$( (sha256sum "$T/$3" 2>/dev/null || shasum -a 256 "$T/$3") | awk '{print $1}')
  [ "$GOT" = "$2" ] || { echo "fetch_fonts: sha256 mismatch for $3" >&2; exit 3; }
}
get https://github.com/rsms/inter/releases/download/v4.1/Inter-4.1.zip 9883fdd4a49d4fb66bd8177ba6625ef9a64aa45899767dde3d36aa425756b11e inter.zip
get https://github.com/JetBrains/JetBrainsMono/releases/download/v2.304/JetBrainsMono-2.304.zip 6f6376c6ed2960ea8a963cd7387ec9d76e3f629125bc33d1fdcd7eb7012f7bbf jbm.zip
x() { if command -v unzip > /dev/null; then unzip -q -o -j "$1" "$2" -d "$3"; else 7z e -bd -y -o"$3" "$1" "$2" > /dev/null; fi; }
x "$T/inter.zip" extras/ttf/Inter-Regular.ttf "$D"
x "$T/inter.zip" extras/ttf/Inter-SemiBold.ttf "$D"
x "$T/inter.zip" extras/ttf/Inter-Bold.ttf "$D"
x "$T/inter.zip" LICENSE.txt "$T"; mv "$T/LICENSE.txt" "$D/Inter-OFL.txt"
x "$T/jbm.zip" fonts/ttf/JetBrainsMono-Regular.ttf "$D"
x "$T/jbm.zip" OFL.txt "$T"; mv "$T/OFL.txt" "$D/JetBrainsMono-OFL.txt"
rm -rf "$T"; touch "$D/.ok"; echo "$D"

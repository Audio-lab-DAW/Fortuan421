#!/bin/bash
# task PF P7 (H37, lane O): builds the two Quick Look extensions for .421 songs into native/pf-thumb/bin/ (FortuanThumb.appex: the
# Finder thumbnail, FortuanPreview.appex: the space-bar preview). They read preview/icon.png and preview/wide.png, which Fortuan
# Native writes into every saved song (task NUI16). Needs only swiftc (Xcode command line tools).
# usage: bash native/pf-thumb/build-mac-thumb.sh [arch: arm64] [version: 1.0]
set -euo pipefail
cd "$(dirname "$0")"
ARCH="${1:-arm64}"; SRC=mac; V="${2:-1.0}"
mkdir -p bin
build() {   # name, plist, sources..., frameworks
  local N="$1" P="$2"; shift 2
  local A="bin/$N.appex"; rm -rf "$A"; mkdir -p "$A/Contents/MacOS"
  sed "s/@VERSION@/$V/g" "$SRC/$P" > "$A/Contents/Info.plist"
  swiftc -O -target "$ARCH-apple-macos12" -application-extension -parse-as-library -module-name "$N" "$@" \
    -Xlinker -e -Xlinker _NSExtensionMain -lz -o "$A/Contents/MacOS/$N"
  plutil -lint "$A/Contents/Info.plist"
  codesign --force --sign - --entitlements "$SRC/ext.entitlements" "$A"
  file "$A/Contents/MacOS/$N"
}
build FortuanThumb thumb.plist "$SRC/PFZip.swift" "$SRC/ThumbnailProvider.swift" -framework QuickLookThumbnailing -framework AppKit
build FortuanPreview preview.plist "$SRC/PFZip.swift" "$SRC/PreviewProvider.swift" -framework QuickLookUI -framework UniformTypeIdentifiers
echo "pf-thumb: bin/FortuanThumb.appex and bin/FortuanPreview.appex ($ARCH, $V)"

#!/bin/bash
# Makes Fortuan-Mac.pkg, Apple's own installer, from the Mac update zip (Fortuan-Native-mac-universal.zip).
#   tools/native-app/mac/make_pkg.sh <zip> <out dir> [shown name]
# The app inside is the same as in the zip, seal included, so the app's own updater works on an installed copy.
set -euo pipefail
ZIP=$1; OUT=$2; NAME=${3:-Fortuan}
HERE=$(cd "$(dirname "$0")" && pwd)
W=$(mktemp -d)
trap 'rm -rf "$W"' EXIT
mkdir -p "$W/root" "$W/res" "$OUT"
ditto -x -k "$ZIP" "$W/root"
APP="$W/root/Fortuan Native.app"
[ -d "$APP" ] || { echo "no 'Fortuan Native.app' in $ZIP" >&2; exit 1; }
codesign --verify --deep --strict "$APP"
VERSION=$(/usr/libexec/PlistBuddy -c 'Print :CFBundleShortVersionString' "$APP/Contents/Info.plist")
MIN=$(/usr/libexec/PlistBuddy -c 'Print :LSMinimumSystemVersion' "$APP/Contents/Info.plist")
ID=$(/usr/libexec/PlistBuddy -c 'Print :CFBundleIdentifier' "$APP/Contents/Info.plist")
fill() { sed -e "s/@NAME@/$NAME/g" -e "s/@VERSION@/$VERSION/g" -e "s/@MIN@/$MIN/g" "$1" > "$2"; }
fill "$HERE/pkg/distribution.xml" "$W/distribution.xml"
for f in welcome.html conclusion.html; do fill "$HERE/pkg/resources/$f" "$W/res/$f"; done
cp "$HERE/pkg/resources/background.png" "$W/res/"
pkgbuild --quiet --root "$W/root" --install-location /Applications --identifier "$ID" --version "$VERSION" \
  --component-plist "$HERE/pkg/component.plist" --scripts "$HERE/pkg/scripts" "$W/app.pkg"
productbuild --quiet --distribution "$W/distribution.xml" --resources "$W/res" --package-path "$W" "$OUT/Fortuan-Mac.pkg"
echo "Fortuan-Mac.pkg: $NAME $VERSION, macOS $MIN or newer, $(du -h "$OUT/Fortuan-Mac.pkg" | cut -f1)"

#!/usr/bin/env bash
# Fortuan's Linux packages out of a finished build (cmake -DFN_LINUX_APP=ON):
#   package.sh <build folder> <out folder>
# Writes Fortuan-Native-linux-x64.AppImage, .deb and .rpm, and the tree they hold (<out>/tree), which flatpak.sh and
# snap/snapcraft.yaml take too. Needs dpkg-deb, rpmbuild, mksquashfs (4.5 or newer), curl, python3, strip.
set -euo pipefail
B=$(realpath "$1"); mkdir -p "$2"; OUT=$(realpath "$2")
HERE=$(cd "$(dirname "$0")" && pwd); ROOT=$(cd "$HERE/../../.." && pwd)
ID=com.fortuan.Fortuan
V=$(head -n1 "$ROOT/native/app/res/daw-version.txt" | tr -d '[:space:]')
T="$OUT/tree"
rm -rf "$T"

install -Dm755 "$B/fortuan" "$T/usr/lib/fortuan/fortuan"
strip "$T/usr/lib/fortuan/fortuan"
cp -r "$B/bench" "$T/usr/lib/fortuan/"   # the benchmark's songs
install -m644 "$B"/*-OFL.txt "$ROOT/LICENSE" "$ROOT/NOTICE.md" "$T/usr/lib/fortuan/"
mkdir -p "$T/usr/bin" && ln -s ../lib/fortuan/fortuan "$T/usr/bin/fortuan"
install -Dm644 "$HERE/$ID.desktop" "$T/usr/share/applications/$ID.desktop"
install -Dm644 "$HERE/$ID.mime.xml" "$T/usr/share/mime/packages/$ID.xml"
mkdir -p "$T/usr/share/metainfo"
sed -e "s/@VERSION@/$V/" -e "s/@DATE@/$(date -u +%F)/" "$HERE/$ID.metainfo.xml.in" > "$T/usr/share/metainfo/$ID.metainfo.xml"
python3 "$HERE/icons.py" "$T/usr/share"
chmod -R u=rwX,go=rX "$T"

# ---- .deb (Debian, Ubuntu, Mint)
D="$OUT/deb"; rm -rf "$D"; mkdir -p "$D/DEBIAN"; cp -a "$T/usr" "$D/"
mkdir -p "$D/usr/share/doc/fortuan" && cp "$ROOT/NOTICE.md" "$D/usr/share/doc/fortuan/copyright"
cat > "$D/DEBIAN/control" <<CONTROL
Package: fortuan
Version: $V
Architecture: amd64
Maintainer: Fortuan-Audio <360039460+Fortuan-Audio@users.noreply.github.com>
Installed-Size: $(du -sk "$D/usr" | cut -f1)
Depends: libc6 (>= 2.35), libstdc++6 (>= 12), libasound2 | libasound2t64, libfontconfig1, libx11-6, libxext6, libgl1
Recommends: libcurl4 | libcurl4t64 | libcurl3-gnutls | libcurl3t64-gnutls, libdbus-1-3, libxcursor1, libxfixes3, libxi6, libxrandr2, libxss1, xdg-desktop-portal | zenity, xdg-utils
Section: sound
Priority: optional
Homepage: https://github.com/Fortuan-Audio/Fortuan
Description: Music studio: record, make beats and melodies, mix and play live
 Fortuan is an open source music studio, now in alpha.
CONTROL
dpkg-deb --root-owner-group -Zxz --build "$D" "$OUT/Fortuan-Native-linux-x64.deb" > /dev/null
rm -rf "$D"

# ---- .rpm (Fedora, openSUSE)
rpmbuild -bb --quiet --target x86_64 --define "_topdir $OUT/rpm" --define "fn_version $V" --define "fn_tree $T" "$HERE/fortuan.spec"
mv "$OUT"/rpm/RPMS/x86_64/*.rpm "$OUT/Fortuan-Native-linux-x64.rpm"; rm -rf "$OUT/rpm"

# ---- AppImage (any distribution): AppImage's own starter program with the tree behind it as a compressed disk
A="$OUT/AppDir"; rm -rf "$A"; mkdir "$A"; cp -a "$T/usr" "$HERE/AppRun" "$A/"
cp "$HERE/$ID.desktop" "$A/"; cp "$T/usr/share/icons/hicolor/256x256/apps/$ID.png" "$A/"; ln -s "$ID.png" "$A/.DirIcon"
curl -fsSL --retry 4 -o "$OUT/runtime" https://github.com/AppImage/type2-runtime/releases/download/20251108/runtime-x86_64
echo "2fca8b443c92510f1483a883f60061ad09b46b978b2631c807cd873a47ec260d  $OUT/runtime" | sha256sum -c --quiet
mksquashfs "$A" "$OUT/disk" -root-owned -noappend -quiet -no-progress -comp zstd -Xcompression-level 19 -b 1M
cat "$OUT/runtime" "$OUT/disk" > "$OUT/Fortuan-Native-linux-x64.AppImage"; chmod +x "$OUT/Fortuan-Native-linux-x64.AppImage"
rm -rf "$A" "$OUT/disk" "$OUT/runtime"
ls -la "$OUT"

#!/bin/bash
# Makes the MacBook's drivers for the kernel in ../versions.env: sudo tools/own-system/drivers/make.sh <out folder>
# Writes drivers.tar.zst, which build.sh takes with DRIVERS=. They come from outside makers (see versions.env), pinned to
# one commit each, and are compiled in a small system of their own that is thrown away afterwards.
# Needs: mmdebstrap ubuntu-keyring git zstd, and cargo (1.88 or newer) to fetch what the Touch Bar programs are made of.
set -euo pipefail
HERE=$(cd "$(dirname "$0")" && pwd)
mkdir -p "${1:?where to}"; OUT=$(realpath "$1")
. "$HERE/../versions.env"
W=$(mktemp -d "$OUT/drivers.XXXX"); trap 'rm -rf "$W"' EXIT
mkdir -p "$W/src" "$W/tree"
get() {  # <folder> <address> <commit>
  git init -q "$W/src/$1"; git -C "$W/src/$1" fetch -q --depth 1 "$2" "$3"; git -C "$W/src/$1" checkout -q FETCH_HEAD
}
get sound "$SOUND_REPO" "$SOUND_COMMIT"
get t1bridge "$T1_REPO" "$T1_COMMIT"
(cd "$W/src/t1bridge" && mkdir -p .cargo && cargo vendor --locked vendor > .cargo/config.toml 2> /dev/null)
cp "$HERE/build.sh" "$W/src/"
for s in "$SUITE" "$SUITE-updates" "$SUITE-security"; do
  echo "deb [signed-by=/usr/share/keyrings/ubuntu-archive-keyring.gpg check-valid-until=no] https://snapshot.ubuntu.com/ubuntu/$SNAPSHOT $s main restricted universe"
done > "$W/sources.list"
mmdebstrap --mode=root --variant=apt --aptopt='APT::Install-Recommends "false"' --format=null \
  --include="gcc,make,libc6-dev,patch,bzip2,kmod,bc,rustc,cargo,pkg-config,libudev-dev,liblzma-dev,libsystemd-dev,linux-headers-$KVER,linux-source-${KVER%%-*}=$KSOURCE" \
  --customize-hook="copy-in $W/src /" --customize-hook="chroot \"\$1\" env HOME=/root /src/build.sh $KVER" \
  --customize-hook="copy-out /out/usr $W/tree" "$SUITE" - "$W/sources.list" > "$W/log" 2>&1 || { tail -40 "$W/log"; exit 1; }
sed -n '/^== /,$p' "$W/log" | grep -E '^(==|-rw|/out)' || true

# the Touch Bar's services, as the maker's own package installs them
T=$W/src/t1bridge; L=$W/tree/usr/lib
install -Dm644 -t "$L/systemd/system" "$T"/systemd/t1-touchbar-hw.{service,socket}
install -Dm644 -t "$L/systemd/user" "$T/systemd/user/t1-touchbar.service"
install -Dm644 "$T/systemd/t1bridge.sysusers" "$L/sysusers.d/t1bridge.conf"
install -Dm644 "$T/systemd/t1bridge.conf" "$L/tmpfiles.d/t1bridge.conf"
install -Dm644 -t "$L/udev/rules.d" "$T/systemd/99-zz-t1bridge-touchbar.rules"
install -Dm644 "$T/packaging/arch/t1bridge-dkms/t1bridge.modprobe.conf" "$L/modprobe.d/t1bridge.conf"
install -Dm644 "$T/packaging/arch/t1bridge-dkms/t1bridge.modules-load.conf" "$L/modules-load.d/t1bridge.conf"
install -Dm644 "$T/LICENSE" "$W/tree/usr/share/doc/t1bridge/copyright"; cat "$T/THIRD_PARTY_NOTICES.md" >> "$W/tree/usr/share/doc/t1bridge/copyright"
install -Dm644 "$W/src/sound/LICENSE" "$W/tree/usr/share/doc/snd-hda-macbookpro/copyright"
printf 'Sources: %s at %s\n%s at %s\n' "$SOUND_REPO" "$SOUND_COMMIT" "$T1_REPO" "$T1_COMMIT" > "$W/tree/usr/share/doc/snd-hda-macbookpro/SOURCES"
tar -C "$W/tree" --owner=0 --group=0 --sort=name --mtime="@$(git -C "$T" log -1 --format=%ct)" -cf - usr | zstd -q -f -o "$OUT/drivers.tar.zst"
ls -la "$OUT/drivers.tar.zst"

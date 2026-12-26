#!/bin/bash
# Makes the Fortuan system: a disk image that starts straight into Fortuan, from a USB stick or in a virtual machine.
#   sudo [DRIVERS=drivers.tar.zst] tools/own-system/build.sh <out folder> [Fortuan's .deb]
# DRIVERS: what drivers/make.sh made (the MacBook's sound and Touch Bar); without it those two stay silent and dark.
# Without the .deb a stand-in program takes Fortuan's place. Writes fortuan-system.img. Never writes to a disk.
# Needs (Ubuntu 24.04 or newer): mmdebstrap ubuntu-keyring squashfs-tools dosfstools mtools gdisk e2fsprogs gcc librsvg2-bin
#   libx11-dev libxext-dev libxss-dev libasound2-dev libcairo2-dev
set -euo pipefail
HERE=$(cd "$(dirname "$0")" && pwd); REPO=$(cd "$HERE/../.." && pwd)
mkdir -p "${1:?where to}"; OUT=$(realpath "$1"); DEB=${2:+$(realpath "$2")}; DRIVERS=${DRIVERS:+$(realpath "$DRIVERS")}
. "$HERE/versions.env"
STAMP="$(date -u +%Y-%m-%d) $(git -C "$REPO" rev-parse --short HEAD 2>/dev/null || echo -)"
[ "$(id -u)" = 0 ] || { echo "needs root, to make the system's files belong to root"; exit 1; }
W=$(mktemp -d "$OUT/work.XXXX"); trap 'rm -rf "$W"' EXIT
R=$W/root

echo "== our own programs"
P=$W/programs; mkdir -p "$P"
gcc -O2 -Wall -o "$P/fortuan-awake" "$HERE/programs/fortuan-awake.c" -I/usr/include/cairo -lX11 -lXext -lasound -lcairo -lm
gcc -O2 -Wall -o "$P/fortuan-stagecheck" "$HERE/programs/fortuan-stagecheck.c" -lpthread
gcc -O2 -Wall -o "$P/fortuan-standin" "$HERE/programs/fortuan-standin.c" -lX11 -lXss -lasound -lm
strip "$P"/*

echo "== the packages ($SUITE as of $SNAPSHOT)"
for s in "$SUITE" "$SUITE-updates" "$SUITE-security"; do
  echo "deb [signed-by=/usr/share/keyrings/ubuntu-archive-keyring.gpg check-valid-until=no] https://snapshot.ubuntu.com/ubuntu/$SNAPSHOT $s main restricted universe"
done > "$W/sources.list"
LIST=$(sed -e 's/#.*//' -e "s/@KVER@/$KVER/" "$HERE/packages.txt" | xargs | tr ' ' ,)
cat > "$W/finish" <<'F'
#!/bin/bash
# mmdebstrap runs this with the new system's folder, while /proc, /sys and /dev are there
set -euo pipefail
R=$1
cp -r --no-preserve=ownership "$HERE/system/." "$R/"
install -m755 "$P"/* "$R/usr/lib/fortuan-system/"
chmod 0440 "$R/etc/sudoers.d/fortuan-install"; chown 0:0 "$R/etc/sudoers.d/fortuan-install"
echo "$STAMP" > "$R/etc/fortuan-system/version"
echo "${APP_FROM:-}" > "$R/etc/fortuan-system/app"   # which build of Fortuan is inside: branch and commit
rsvg-convert -w 512 -h 512 "$REPO/docs/brand/fortuan-logo.svg" -o "$R/usr/share/plymouth/themes/fortuan/logo.png"
mkdir -p "$R/usr/lib/dracut/modules.d"; cp -r --no-preserve=ownership "$HERE/dracut/90fortuan" "$R/usr/lib/dracut/modules.d/"
if [ -n "$DEB" ]; then cp "$DEB" "$R/tmp/fortuan.deb"; chroot "$R" apt-get install -y --no-install-recommends /tmp/fortuan.deb; rm "$R/tmp/fortuan.deb"; fi
early=
if [ -n "$DRIVERS" ]; then
  zstd -dc "$DRIVERS" | tar -C "$R" --keep-directory-symlink -xf -
  # Ubuntu's initrd tool is not Arch's: say here what has to be loaded before the T1 chip appears
  sed -i '/^MODULES+=/d; s,/usr/bin/true,/bin/true,' "$R/usr/lib/modprobe.d/t1bridge.conf"
  chroot "$R" depmod "$KVER"; chroot "$R" systemd-sysusers
  early=t1_cfgsel
fi
chroot "$R" useradd -u 1000 -M -d /home/fortuan -s /bin/bash -G audio,video,input,render fortuan
[ -z "$DRIVERS" ] || chroot "$R" usermod -aG t1bridge fortuan
echo fortuan > "$R/etc/hostname"; echo "127.0.0.1 localhost fortuan" > "$R/etc/hosts"
echo LANG=C.UTF-8 > "$R/etc/default/locale"
: > "$R/etc/fstab"; : > "$R/etc/machine-id"
# no sleep, whoever asks for it; nothing that wakes up by itself during a concert
chroot "$R" systemctl mask -q sleep.target suspend.target hibernate.target hybrid-sleep.target suspend-then-hibernate.target \
  systemd-suspend.service systemd-hibernate.service systemd-hybrid-sleep.service systemd-suspend-then-hibernate.service \
  apt-daily.timer apt-daily-upgrade.timer dpkg-db-backup.timer man-db.timer motd-news.timer e2scrub_all.timer fstrim.timer \
  systemd-boot-random-seed.service systemd-pstore.service getty@tty1.service NetworkManager-wait-online.service systemd-networkd-wait-online.service 2>/dev/null
chroot "$R" systemctl enable -q fortuan-session.service fortuan-prepare.service fortuan-report.service fortuan-check.service fortuan-wifi.service NetworkManager.service systemd-timesyncd.service
chroot "$R" systemctl set-default -q multi-user.target
chroot "$R" dracut --quiet --force --no-hostonly --no-hostonly-cmdline --kver "$KVER" --zstd --add "fortuan plymouth" ${early:+--force-drivers "$early"} \
  --omit "network network-manager nfs iscsi nbd fcoe multipath mdraid dmraid dm lvm crypt btrfs lunmask nvdimm resume tpm2-tss systemd-cryptsetup systemd-hibernate-resume kernel-network-modules qemu-net ssh-client cifs biosdevname memstrack" \
  /boot/initrd.fortuan
F
chmod +x "$W/finish"
export HERE REPO P DEB DRIVERS KVER STAMP INITRD=No
mmdebstrap --mode=root --variant=apt --aptopt='APT::Install-Recommends "false"' \
  --dpkgopt='path-exclude=/usr/share/man/*' --dpkgopt='path-exclude=/usr/share/doc/*' --dpkgopt='path-include=/usr/share/doc/*/copyright' \
  --dpkgopt='path-exclude=/usr/share/locale/*' --include="$LIST" --customize-hook="$W/finish" "$SUITE" "$R" "$W/sources.list"

echo "== the locked system file"
D=$W/disk; E=$W/efi; mkdir -p "$D/system" "$D/data" "$E/EFI/BOOT" "$E/loader/entries" "$E/fortuan/a"
cp "$R/boot/vmlinuz-$KVER" "$E/fortuan/a/linux"; mv "$R/boot/initrd.fortuan" "$E/fortuan/a/initrd"
cp "$R/usr/lib/systemd/boot/efi/systemd-bootx64.efi" "$E/EFI/BOOT/BOOTX64.EFI"
mksquashfs "$R" "$D/system/a.squashfs" -noappend -quiet -no-progress -comp zstd -Xcompression-level 12 -b 256K \
  -wildcards -e 'boot/*' 'proc/*' 'sys/*' 'dev/*' 'run/*' 'tmp/*' 'var/cache/apt/*' 'var/lib/apt/lists/*'
# the stick's picture where a Mac asks what to start from (the Option key), and the Wi-Fi helper for macOS
cp "$REPO/native/app/res/icon/icon.icns" "$E/.VolumeIcon.icns"
sed -e "s|@URL@|$WIFI_URL|" -e "s|@SHA@|$WIFI_SHA|" "$HERE/stick/wifi.command" > "$E/Get the Wi-Fi file.command"
touch "$D/data/grow"   # a stick of any size: the last part grows once, at the first start

echo "== the start menu"
ID=$(cat /proc/sys/kernel/random/uuid)
# hidden; the space bar held while starting shows it
printf 'default fortuan-a.conf\ntimeout 0\neditor no\nconsole-mode keep\n' > "$E/loader/loader.conf"
entry() {  # <file> <name> <more>
  printf 'title %s\nlinux /fortuan/a/linux\ninitrd /fortuan/a/initrd\noptions fortuan.disk=%s fortuan.system=a systemd.gpt_auto=no nohibernate usbcore.autosuspend=-1 nowatchdog consoleblank=0 efi_pstore.pstore_disable=1 firmware_class.path=/run/fortuan/disk/data/firmware %s\n' "$2" "$ID" "$3" > "$E/loader/entries/$1.conf"
}
entry fortuan-a "Fortuan" "quiet splash loglevel=3 rd.udev.log_level=3 vt.global_cursor_default=0"
entry fortuan-text "Fortuan, showing what happens while it starts" "loglevel=6 systemd.show_status=1 vt.global_cursor_default=0"
entry fortuan-simple "Fortuan, simple picture (if the screen stays dark)" "nomodeset loglevel=6 systemd.show_status=1 vt.global_cursor_default=0"
entry fortuan-repair "Repair (a terminal)" "systemd.mask=fortuan-session.service systemd.wants=fortuan-repair.service"

echo "== the image"
IMG=$OUT/fortuan-system.img; rm -f "$IMG"
efi=384; part=$(( $(du -sm "$D" | cut -f1) * 11 / 10 + 512 ))
truncate -s $(( efi + part + 2 ))M "$IMG"
sgdisk -n "1:1M:+${efi}M" -t 1:ef00 -c 1:FORTUAN-START -n 2:0:0 -t 2:8300 -c 2:Fortuan -u "2:$ID" "$IMG" > /dev/null
truncate -s ${efi}M "$W/efi.img"; mkfs.vfat -F32 -n FORTUAN "$W/efi.img" > /dev/null
mcopy -s -i "$W/efi.img" "$E"/* ::; mcopy -i "$W/efi.img" "$E/.VolumeIcon.icns" ::   # the star leaves out names with a dot in front
dd if="$W/efi.img" of="$IMG" bs=1M seek=1 conv=notrunc,sparse status=none
read -r from size < <(sgdisk -i 2 "$IMG" | awk '/First sector/{f=$3} /Partition size/{s=$3} END{print f, s}')
mkfs.ext4 -q -L Fortuan -m 0 -d "$D" -E "offset=$((from * 512)),root_owner=0:0" "$IMG" "$((size / 2))k"
chmod 644 "$IMG"
ls -la "$E/fortuan/a" "$D/system"; ls -las "$IMG"

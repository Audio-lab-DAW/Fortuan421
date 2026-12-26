#!/bin/sh
# /run/fortuan/disk    Fortuan's part of the disk (ext4): system/a.squashfs, system/b.squashfs, data/
# /run/fortuan/system  the locked system
# /run/fortuan/top     what programs change in it; gone after switching off
# Kept for good: data/ only (songs, settings, Wi-Fi, logs).
id=$(getarg fortuan.disk=); [ -n "$id" ] || return 0
slot=$(getarg fortuan.system=); case "$slot" in a|b) ;; *) slot=a ;; esac
F=/run/fortuan; D=$F/disk; dev=/dev/disk/by-partuuid/$id
mkdir -p $D $F/system $F/top
e2fsck -p "$dev" >/dev/null 2>&1
mount -t ext4 -o noatime "$dev" $D || die "Fortuan's part of the disk does not open"
mount -t squashfs -o loop,ro "$D/system/$slot.squashfs" $F/system || die "The system file $slot does not open"
mount -t tmpfs -o mode=0755,size=25% fortuan-top $F/top
mkdir -p $F/top/upper $F/top/work
chmod 0755 $F/top/upper
mount -t overlay -o lowerdir=$F/system,upperdir=$F/top/upper,workdir=$F/top/work fortuan "$NEWROOT" || die "The system does not open"
keep() {  # <name in data/> <place in the system> <mode>
  if [ ! -d "$D/data/$1" ]; then mkdir -p "$D/data/$1"; chmod "$3" "$D/data/$1"; fi
  mkdir -p "$NEWROOT$2"; mount --bind "$D/data/$1" "$NEWROOT$2"
}
keep home /home 0755
[ -d "$D/data/home/fortuan" ] || { mkdir -p "$D/data/home/fortuan"; chown 1000:1000 "$D/data/home/fortuan"; chmod 0750 "$D/data/home/fortuan"; }
keep wifi /etc/NetworkManager/system-connections 0700
keep network /var/lib/NetworkManager 0755
keep state /var/lib/systemd 0755
keep log /var/log/journal 0755
[ -s "$D/data/machine-id" ] || tr -d - < /proc/sys/kernel/random/uuid > "$D/data/machine-id"
cat "$D/data/machine-id" > "$NEWROOT/etc/machine-id"

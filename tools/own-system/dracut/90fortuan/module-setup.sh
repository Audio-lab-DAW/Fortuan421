#!/bin/bash
# The first moments: find Fortuan's part of the disk, lay the locked system out of its file, put a throw-away layer on top.
check() { return 255; }
depends() { echo base udev-rules rootfs-block fs-lib initqueue dracut-systemd; }
installkernel() { hostonly='' instmods squashfs loop overlay ext4 nls_iso8859-1; }
install() {
  inst_multiple mount losetup e2fsck mkdir cat tr chown chmod
  inst_hook cmdline 30 "$moddir/find.sh"
  inst_hook mount 50 "$moddir/mount.sh"
}

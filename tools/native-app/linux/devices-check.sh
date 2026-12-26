#!/usr/bin/env bash
# Runs fortuan_linux_devices_test (native/app/tests/linux_devices_test.cpp) in a small virtual machine with Ubuntu's ordinary
# kernel, because the kernel of GitHub's machines has no sound at all:   devices-check.sh <the program> <text file for the result>
set -euo pipefail
T=$(realpath "$1"); OUT=$(realpath -m "$2"); W=$(dirname "$T")   # (/tmp is another one inside the machine)
sudo apt-get install -y -q --no-install-recommends virtme-ng qemu-system-x86 busybox-static libasound2-plugins > /dev/null
IMAGE=$(apt-cache depends linux-image-virtual | grep -oE 'linux-image-[0-9][^ ]*-generic' | head -1); V=${IMAGE#linux-image-}
sudo apt-get install -y -q --no-install-recommends "linux-image-$V" "linux-modules-$V" "linux-modules-extra-$V" > /dev/null
printf 'modprobe snd-seq && modprobe snd-aloop enable=1,1 id=Loopback,Second && timeout 120 "%s" > "%s" 2>&1\n' "$T" "$OUT" > "$W/devices-in.sh"
KVM=; [ -e /dev/kvm ] || KVM=--disable-kvm
sudo timeout 300 script -qec "vng $KVM --run $V --cpus 4 --memory 3G --rw -- bash '$W/devices-in.sh'" /dev/null > "$W/devices-vm.log" 2>&1 || true
cat "$OUT" 2>/dev/null || tail -40 "$W/devices-vm.log"
grep -qx '0 failed' "$OUT"

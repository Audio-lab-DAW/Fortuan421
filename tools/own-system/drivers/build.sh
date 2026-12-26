#!/bin/bash
# Runs inside the build system: makes the drivers and the Touch Bar programs in /src into /out.
set -euo pipefail
KVER=$1; KDIR=/lib/modules/$KVER/build; BASE=${KVER%%-*}
MODS=/out/usr/lib/modules/$KVER/updates
mkdir -p "$MODS" /out/usr/lib/t1bridge
J=-j$(nproc)

echo "== MacBook sound (CS8409)"
# As in its own install script, without the parts that ask the running computer: the kernel's sound/hda with Apple's part added
cd /src/sound
rm -rf build; mkdir build
tar --strip-components=2 -xjf "/usr/src/linux-source-$BASE.tar.bz2" -C build "linux-source-$BASE/sound/hda"
cp makefiles/Makefile build/hda/Makefile
cp makefiles/Makefile_common build/hda/common/Makefile
cp makefiles/Makefile_codecs build/hda/codecs/Makefile
cp makefiles/Makefile_cirrus build/hda/codecs/cirrus/Makefile
for h in cirrus_apple patch_cirrus_boot84 patch_cirrus_new84 patch_cirrus_real84 patch_cirrus_hda_generic_copy patch_cirrus_real84_i2c; do
  cp patch_cirrus/$h.h build/hda/codecs/cirrus/
done
(cd build/hda && patch -s -p1 < ../../patch_cs8409.c.diff && patch -s -p1 < ../../patch_cs8409.h.diff)
make -s "$J" KERNELRELEASE="$KVER"
cp build/hda/codecs/cirrus/snd-hda-codec-cs8409.ko "$MODS/"

echo "== T1 chip (Touch Bar)"   # without its camera and fingerprint parts: Fortuan needs neither
cd /src/t1bridge
for m in t1-cfgsel appletbdrm-t1; do make -s "$J" -C kernel/$m KDIR="$KDIR"; done
cp kernel/t1-cfgsel/t1_cfgsel.ko kernel/appletbdrm-t1/appletbdrm.ko "$MODS/"
cargo build -q --locked --offline --release -p t1-touchbar-hw --bin t1-touchbar-hw --features service
cargo build -q --locked --offline --release -p t1-touchbar --bin t1-touchbar
install -s target/release/t1-touchbar-hw target/release/t1-touchbar /out/usr/lib/t1bridge/

for m in "$MODS"/*.ko; do
  strip --strip-debug "$m"
  v=$(modinfo -F vermagic "$m"); [ "${v%% *}" = "$KVER" ] || { echo "$m is made for $v"; exit 1; }
done
ls -la "$MODS" /out/usr/lib/t1bridge

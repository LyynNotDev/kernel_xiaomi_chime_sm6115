#!/bin/bash
# Build the chime 5.15 first-boot test package on the build VPS.
# Inputs (previous milestones, not in git):
#   /root/kernel-chime-515/out/arch/arm64/boot/Image
#   /root/kernel-chime-515/out-dts/{bengal.dtb,citrus,lime...dtbo}
# Output: /root/kernel-chime-515/pkg/out/ boot.img, dtbo-{citrus,lime}.img,
#         chime-5.15-display-test-v2.zip, SHA256SUMS.txt
# Binaries are never committed; this script + ramdisk/init are.
set -euo pipefail
ROOT=/root/kernel-chime-515
PKG=$ROOT/pkg
HERE=$(cd "$(dirname "$0")" && pwd)
OUT=$PKG/out
mkdir -p "$OUT" "$PKG/ramdisk-root/bin" "$PKG/ramdisk-root/dev" \
         "$PKG/ramdisk-root/proc" "$PKG/ramdisk-root/sys" \
         "$PKG/ramdisk-root/tmp" "$PKG/ramdisk-root/lib/firmware"

# --- busybox arm64 static, built from official source ---
BB_VER=1.36.1
if [ ! -x "$PKG/busybox-arm64" ]; then
  cd "$PKG"
  [ -f busybox-$BB_VER.tar.bz2 ] || \
    curl -fsSL -o busybox-$BB_VER.tar.bz2 \
      https://busybox.net/downloads/busybox-$BB_VER.tar.bz2
  sha256sum busybox-$BB_VER.tar.bz2
  rm -rf busybox-$BB_VER
  tar xf busybox-$BB_VER.tar.bz2
  cd busybox-$BB_VER
  make ARCH=arm64 CROSS_COMPILE=aarch64-linux-gnu- defconfig >/dev/null
  sed -i 's/# CONFIG_STATIC is not set/CONFIG_STATIC=y/' .config
  # glibc static + NSS applets warn/fail; drop the ones we do not need.
  sed -i 's/CONFIG_FEATURE_NSLOOKUP_BIG=.*/CONFIG_FEATURE_NSLOOKUP_BIG=n/' .config || true
  # tc applet does not build against current kernel headers (CBQ removed).
  sed -i 's/^CONFIG_TC=y/# CONFIG_TC is not set/' .config
  set +o pipefail
  yes "" | make ARCH=arm64 CROSS_COMPILE=aarch64-linux-gnu- oldconfig >/dev/null
  set -o pipefail
  make ARCH=arm64 CROSS_COMPILE=aarch64-linux-gnu- -j4
  cp busybox "$PKG/busybox-arm64"
fi
file "$PKG/busybox-arm64"
sha256sum "$PKG/busybox-arm64"

# --- ramdisk: busybox + init, gzip (CONFIG_RD_GZIP=y) ---
cp "$PKG/busybox-arm64" "$PKG/ramdisk-root/bin/busybox"
cp "$HERE/ramdisk/init" "$PKG/ramdisk-root/init"
chmod 755 "$PKG/ramdisk-root/bin/busybox" "$PKG/ramdisk-root/init"
# Static /dev/console + /dev/null nodes so init has a console before
# devtmpfs mounts. Needs root on the build box; we are root on the VPS.
[ -e "$PKG/ramdisk-root/dev/console" ] || \
  mknod -m 600 "$PKG/ramdisk-root/dev/console" c 5 1
[ -e "$PKG/ramdisk-root/dev/null" ] || \
  mknod -m 666 "$PKG/ramdisk-root/dev/null" c 1 3
(cd "$PKG/ramdisk-root" && find . | cpio -o -H newc --quiet) \
  | gzip -9 > "$OUT/ramdisk.cpio.gz"
ls -l "$OUT/ramdisk.cpio.gz"

# --- kernel: Image.gz, the format chime ABL + Valeryn already use ---
gzip -9 -c "$ROOT/out/arch/arm64/boot/Image" > "$OUT/Image.gz"
ls -l "$OUT/Image.gz"

# --- boot.img header v2, chime offsets from device tree BoardConfig ---
# base 0x0, pagesize 4096, kernel 0x8000, ramdisk 0x01000000,
# second 0xf00000, tags 0x100, dtb 0x01f00000, header v2.
# Boot partition 134217728 (128 MiB), dtbo 16777216 (16 MiB):
# crdroidandroid/android_device_xiaomi_chime BoardConfig.mk.
CMDLINE="console=ttyMSM0,115200n8 console=tty0 earlycon=qcom_geni,0x4a90000 qcom_geni_serial.con_enabled=1 androidboot.hardware=qcom androidboot.console=ttyMSM0 androidboot.usbcontroller=4e00000.dwc3 lpm_levels.sleep_disabled=1 msm_rtb.filter=0x237 service_locator.enable=1 swiotlb=2048 androidboot.selinux=permissive"
python3 "$HERE/mkbootimg.py" \
  --kernel "$OUT/Image.gz" --ramdisk "$OUT/ramdisk.cpio.gz" \
  --dtb "$ROOT/out-dts/bengal.dtb" --cmdline "$CMDLINE" \
  --output "$OUT/boot.img"

python3 "$HERE/mkdtboimg.py" "$ROOT/out-dts/citrus-bengal-idp-overlay.dtbo" \
  --output "$OUT/dtbo-citrus.img"
python3 "$HERE/mkdtboimg.py" "$ROOT/out-dts/lime-bengal-idp-overlay.dtbo" \
  --output "$OUT/dtbo-lime.img"

# --- sizes vs partitions, fail loud if over ---
python3 - "$OUT" <<'EOF'
import os, sys
out = sys.argv[1]
for name, part in [("boot.img", 134217728),
                   ("dtbo-citrus.img", 16777216),
                   ("dtbo-lime.img", 16777216)]:
    size = os.path.getsize(os.path.join(out, name))
    print(f"{name}: {size} / {part} bytes ({size/part:.1%} of partition)")
    assert size <= part, f"{name} does not fit its partition"
EOF

# --- OrangeFox zip ---
cd "$OUT"
cp "$HERE/README-TEST.md" README-TEST.md
sha256sum boot.img dtbo-citrus.img dtbo-lime.img Image.gz \
          ramdisk.cpio.gz > SHA256SUMS.txt
cat SHA256SUMS.txt
rm -f chime-5.15-display-test-v2.zip
python3 - "$HERE" <<'EOF'
import os, sys, zipfile
here = sys.argv[1]
files = ["boot.img", "dtbo-citrus.img", "dtbo-lime.img",
         "SHA256SUMS.txt", "README-TEST.md"]
with zipfile.ZipFile("chime-5.15-display-test-v2.zip", "w",
                     zipfile.ZIP_DEFLATED) as z:
    for name in files:
        z.write(name)
    for root, _dirs, names in os.walk(os.path.join(here, "orangefox")):
        for name in names:
            path = os.path.join(root, name)
            arc = os.path.relpath(path, os.path.join(here, "orangefox"))
            info = zipfile.ZipInfo(arc)
            info.external_attr = 0o755 << 16
            z.writestr(info, open(path, "rb").read())
print("zip written")
EOF
ls -l "$OUT"
sha256sum "$OUT/chime-5.15-display-test-v2.zip"
echo PACKAGE_OK

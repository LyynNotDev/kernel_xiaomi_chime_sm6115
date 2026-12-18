#!/bin/bash
# chime 5.15 build helper (VPS). Usage: build-chime515.sh [config|dirs|image]
set -o pipefail
cd /root/kernel-chime-515/src
export ARCH=arm64 LLVM=1 PATH=/usr/lib/llvm-18/bin:$PATH
MODE=${1:-image}
if [ "$MODE" = config ] || [ "$MODE" = dirs ] || [ "$MODE" = image ]; then
  echo "== config =="
  make O=../out gki_defconfig || exit 1
  ./scripts/kconfig/merge_config.sh -m -O ../out ../out/.config \
    arch/arm64/configs/vendor/bengal_GKI.config \
    arch/arm64/configs/vendor/chime_GKI.config > ../merge.log 2>&1
  make O=../out olddefconfig || exit 1
  python3 ../check_config.py
  grep -E "CONFIG_(DRM_MSM|VT|FB|DRM_FBDEV_EMULATION|FRAMEBUFFER_CONSOLE|LEDS_QTI_TRI_LED|PWM_QTI_LPG|LEDS_LM3692X|LEDS_QPNP_VIBRATOR_LDO|TOUCHSCREEN_FT8719|TOUCHSCREEN_NT36672A)=" ../out/.config
fi
if [ "$MODE" = dirs ]; then
  echo "== compile display+touch dirs =="
  make O=../out -j4 techpack/display/ drivers/input/touchscreen/FT8719/ drivers/input/touchscreen/NT36672A/ drivers/leds/leds-qti-tri-led.o drivers/leds/leds-lm3692x.o drivers/leds/leds-qpnp-vibrator-ldo.o drivers/pwm/pwm-qti-lpg.o 2>&1 | tee ../build-dirs.log
  echo "DIRS_EXIT=${PIPESTATUS[0]}"
fi
if [ "$MODE" = image ]; then
  echo "== build Image =="
  make O=../out -j4 Image 2>&1 | tee ../build-image.log
  ec=${PIPESTATUS[0]}
  echo "BUILD_EXIT=$ec"
  if [ $ec -eq 0 ]; then
    ls -l ../out/arch/arm64/boot/Image
    sha256sum ../out/arch/arm64/boot/Image
    strings ../out/arch/arm64/boot/Image | grep -m1 "Linux version"
  fi
  exit $ec
fi

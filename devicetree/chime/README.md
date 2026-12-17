# chime devicetree overlay (5.15)

Skeleton overlay DTS for citrus/lime on top of `bengal.dtb`. First-boot
scope only: serial, eMMC, microSD, USB, watchdog, PMI632 charging.
No panel/touch/fingerprint/camera yet, no boot claim.

## Why it lives here, not in arch/arm64/boot/dts

This repo is the OPPO msm-kernel tree; it carries no vendor devicetree
(`arch/arm64/boot/dts/vendor/` is empty). The bengal 5.15 devicetree lives
in the matching vendor repo:

- `oppo-source/android_kernel_modules_and_devicetree_oppo_sm6115`
- branch `oppo/sm6115_v_15.0.0_a5_pro` @ `667936b7`
- path `kernel_platform/qcom/proprietary/devicetree/{qcom,oplus}`

So these files are kept in-repo for review/versioning and copied into that
vendor tree to build. Pretending they build in-tree here would be fake
integration.

## Integration

1. Copy `citrus-bengal-idp-overlay.dts`, `lime-bengal-idp-overlay.dts`
   and `chime-common.dtsi` into
   `kernel_platform/qcom/proprietary/devicetree/qcom/` in the vendor repo,
   next to `bengal-idp.dtsi`.
2. Add the two overlays to `BENGAL_BOARDS` in that folder's `Makefile`
   (same `add-overlays` mechanism as `bengal-idp-overlay.dtbo`, base
   `bengal.dtb`). One dtbo per board; do not use one DTBO for both boards.
3. Build dtb/dtbo with the vendor devicetree build against this kernel's
   dt-bindings. Packaging for chime stays header v2 + dtbo partition;
   OPPO header v4 packaging does not apply.

## Decisions

- Base overlay: `bengal-idp` + `bengal-idp-pmi632`, not OPPO
  `qrd-nopmi`. chime charging is PMI632 SMB5/SMBLite/QG + SMB1355;
  nopmi drops the PMI632 nodes.
- `qcom,msm-id = <444 0x10000>`, `qcom,board-id = <34 0>` from the
  Valeryn citrus/lime overlays; `qcom,pmic-id` from the 5.15
  bengal-idp overlay.
- UFS nodes disabled: citrus/lime are eMMC, bengal-idp enables UFS.
- Battery data still points at QCOM `mtp_batterydata`. Replace with the
  Valeryn 6000 mAh profiles (NVT/XWD) before trusting fuel gauge.

## Not yet done

- dtc compile against the vendor tree + this kernel's dt-bindings
  (needs the vendor tree build setup; see PORTING.md status).
- Panel/touch/backlight nodes, fingerprint, NFC ST21, camera, audio.
- Reserved-memory/carveout check against chime firmware.

# Porting audit: chime (citrus/lime, SM6115) ke kernel 5.15 basis OPPO

Status: audit source, belum build, belum tes boot. Jangan anggap bisa boot sebelum ada bukti di device.

## Sumber yang dicek

| Tree | Branch | HEAD | Versi |
|---|---|---|---|
| oppo-source/android_kernel_oppo_sm6115 (fork: LyynNotDev/kernel_xiaomi_chime_sm6115, branch kerja `chime-5.15`) | `oppo/sm6115_v_15.0.0_a5_pro` | `3f7fd9b56a081b2fd36a25aa94acd07ea63ea948` | Linux 5.15.149, GKI bengal, CPH2711_15.0.0.406 |
| MiCode/Xiaomi_Kernel_OpenSource | `lime-q-oss` | `02ca1a919564a9b176a79cce09c40977f833e9ac` | Linux 4.19.95, Redmi Note 9 4G + POCO M3, Android Q |

Valeryn (LyynNotDev/valeryn_xiaomi_sm6115) adalah turunan 4.19 yang lebih baru dari MiCode ini. Buat referensi driver chime yang sudah terawat, Valeryn lebih enak dibaca daripada lime-q mentah, tapi basis port tetap OPPO 5.15.

## 1. Inventaris MiCode lime-q (4.19)

### Defconfig

- `arch/arm64/configs/vendor/citrus-perf_defconfig` dan `lime-perf_defconfig`: bedanya tipis (CPU_FREQ_STAT, VITURALSAR, urutan blok debug). Praktis satu config buat dua device.
- Basisnya `bengal-perf_defconfig` + delta Xiaomi: touchscreen NT36672A + FT8719 + xiaomi_touchfeature, IR SPI, pstore, SIMTRAY_STATUS, VITURALSAR, DPDT_STATUS, BOOT_INFO, HQ_SYSFS_SUPPORT, MI_FS, SERIAL_NUM, exFAT/NTFS.
- Semua built-in (`=y`), gaya non-GKI lama. Tidak ada vendor module split.

### DTS / board

- Tidak ada DTS bernama citrus/lime/chime. Board Xiaomi numpang nama reference board QCOM: `bengal-idp` (dan overlay-nya) di `arch/arm64/boot/dts/vendor/qcom/`. Di situlah node Xiaomi diselipkan: fingerprint, touch, NFC, speaker amp, backlight, battery data 6000mAh.
- `arch/arm64/boot/dts/vendor/qcom/Makefile`: dtbo bengal-*-overlay.dtbo di atas base bengal.dtb/bengalp.dtb, plus dtb bengal-idp/qrd/dll. Ini pola dtb di boot + dtbo partition.
- Chime-specific murni cuma: `camera/citrus-camera*.dtsi`, `camera/lime-camera*.dtsi` (lime punya sensor macro/ultra ekstra dibanding citrus), dua defconfig di atas, dan node-node Xiaomi di dalam bengal-idp.dtsi. Sisanya bengal generic QCOM.
- Battery: `qg-batterydata-NVT-6000mah.dtsi` + `qg-batterydata-XWD-6000mah.dtsi`, PMIC PM6125 + PMI632 (`pmi632_qg`, `pmi632_charger`, `smb1355_charger`).

### Hardware dari DTS + defconfig

- Panel: `bengal-sde-display.dtsi` include banyak panel, yang relevan chime: td4330-truly-v2 FHD (cmd+vid), nt36672a-tianma FHD, ft8719-truly FHD, nt36525-truly HD+, r66451 HD+ 90Hz. Panel persis per unit tergantung varian produksi, bootloader yang milih lewat dtbo/panel detection.
- Touchscreen: tiga jalur sekaligus di bengal-idp.dtsi: Synaptics TCM I2C (`synaptics,tcm-i2c`), Novatek NT36672A (`novatek,NVT-ts` I2C + `novatek,NVT-ts-spi`), FocalTech FT8719 (`focaltech,fts_ts` + `focaltech,fts` SPI). Driver: `drivers/input/touchscreen/{NT36672A,FT8719,synaptics_tcm,focaltech_touch,xiaomi}`. Config: TOUCHSCREEN_NT36672A, TOUCHSCREEN_FT8719, TOUCHSCREEN_XIAOMI_TOUCHFEATURE.
- Fingerprint: empat node sekaligus (multi-source): `fpc,fpc1020`, `goodix,fingerprint` (gf3208), `focaltech,fingerprint`, `cdfinger,fingerprint`, GPIO reset 34 / irq 97. Driver: `drivers/misc/{fpr_FingerprintCard,goodix,cdfingerfp}`. Config cuma CONFIG_FPR_FPC=y yang kelihatan di defconfig; sisanya perlu dicek di Valeryn.
- Charging: QPNP_SMB5 + QPNP_SMBLITE + SMB1355_SLAVE_CHARGER + QPNP_QG, semua built-in.
- Camera: techpack/camera (454 file), sensor DTS citrus/lime di atas, 4 slot sensor (cell-index 0-3), actuator + eeprom + flash PMI632. Nama sensor tidak tertulis di DTS (sensor-id dibaca runtime), jadi jangan ngarang tipe sensor dari tree ini.
- Audio: `bengal-audio-overlay.dtsi`, Bolero + WCD937x codec + WSA881x amp, plus speaker amp eksternal Awinic AW87359/AW87519 di bengal-idp.dtsi. Driver audio QCOM di tree 4.19 ini nempel di sound/ + techpack stub, bukan repo terpisah.
- NFC: `qcom,nq-nci` di bengal-idp.dtsi, CONFIG_NFC_NQ=y.
- Sensors: virtual sensor QTI (QTI_VIRTUAL_SENSOR, QTI_QMI_SENSOR), SAR virtual (`virtualsar,sar`, driver vituralsar_driver.c). Sensor fisik lewat SSC/SLPI, bukan driver kernel langsung.
- Display/GPU: techpack/display (276 file, SDE/DSI), KGSL/Adreno di drivers/gpu. CONFIG_DRM=y tapi DRM_MSM mati, display lewat techpack.
- WLAN: tidak ada qcacld di tree ini. CONFIG_CLD_LL_CORE=y nunjuk driver WLAN ada di repo vendor terpisah (vendor/qcom/opensource/wlan), sama kayak pola QCOM umumnya.
- Storage/USB: UFS QCOM + ICE, MMC SDHCI MSM + ICE (microSD), DWC3 MSM, IPA3 + RMNET buat LTE data.
- Xiaomi-specific: `drivers/input/touchscreen/xiaomi/xiaomi_touch.c`, `drivers/misc/xiaomi_fs/mi_fs.c`, plus config HQ_SYSFS_SUPPORT/SIMTRAY_STATUS/DPDT_STATUS/BOOT_INFO/SERIAL_NUM yang drivernya tersebar.

## 2. Lawan OPPO 5.15 tree

Yang sudah ada dan kepakai:

- Platform bengal/sm6115/khaje: `arch/arm64/configs/vendor/bengal_GKI.config` (ARCH_BENGAL, ARCH_KHAJE), `build.config.msm.bengal`, clk/pinctrl/interconnect sm6115+bengal, `modules.list.msm.bengal` (urutan load vendor module: smem, glink, rpm, clk, pinctrl, ufs, sdhci, dst).
- Power: drivers/power/supply/qcom (smb5, smblite, qpnp-qg ada), tapi di bengal_GKI.config QPNP_SMB5/QPNP_QG/SMB1355 justru di-comment mati, diganti OPLUS charger (OPLUS_SM6115R_CHARGER). Buat chime harus dihidupkan lagi versi QCOM-nya.
- Storage/USB/IPA: UFS QCOM, SDHCI MSM, DWC3 MSM, IPA3 sebagai module (`=m`), pola GKI vendor_dlkm.
- Touch/fingerprint/NFC versi OPLUS: oplus_touchscreen_v2, UFF_FINGERPRINT, oplus_nfc (PN553). Chip-nya beda dari chime, tidak bisa dipakai langsung, cuma contoh pola integrasi GKI-nya.
- ABI/KMI: android/abi_gki_aarch64_qcom + abi_gki_aarch64_oplus, KMI_ENFORCED=1 di build.config.msm.gki.

Yang hilang karena tree ini cuma msm-kernel:

- Devicetree vendor: `arch/arm64/boot/dts/vendor/` kosong total (0 file, MiCode 3907 file). Tidak ada bengal.dts, tidak ada panel dtsi, tidak ada board DTS OPPO sekalipun. DTS hidup di repo terpisah: vendor/qcom/opensource/devicetree (MiCode: kernel_devicetree).
- techpack: tidak ada. Display (SDE/DSI), camera (Spectra), video ada di repo vendor terpisah: vendor/qcom/opensource/{display-drivers,camera-kernel} (MiCode: vendor_qcom_opensource_camera-kernel, dan display sekelasnya). Di tree OPPO cuma ada drivers/gpu/drm/msm upstream-style dan drivers/media/platform/msm/npu, itu bukan stack display/camera QCOM yang dipakai Android vendor.
- Audio: tidak ada Bolero/WCD937x/Awinic. sound/soc/qcom isinya driver upstream lama. Audio QCOM ada di vendor/qcom/opensource/audio-kernel.
- WLAN: tidak ada qcacld-3.0, sama kayak MiCode. Perlu vendor/qcom/opensource/wlan (MiCode: vendor_qcom_opensource_wlan).
- Driver chime: NT36672A ada sisa 1 file, FT8719/Synaptics TCM/FPC1020/CDfinger/NQ-NCI/AW87359/AW87519/xitouch tidak ada. Semua harus diport dari 4.19 (MiCode/Valeryn) ke 5.15, API kernel sudah berubah banyak (input, power supply, regulator, DRM panel notifier).
- KGSL: tidak ada (0 file), GPU di 5.15 QCOM lewat vendor module kgsl dari repo graphics terpisah atau drm/msm. Ini keputusan besar buat display milestone.

Repo yang perlu dicari, urutan prioritas:

1. vendor/qcom/opensource/devicetree versi bengal 5.15 (atau MiCode kernel_devicetree branch sekelas) buat basis DTS bengal 5.15, lalu node chime dari bengal-idp.dtsi 4.19 diport ke situ.
2. vendor/qcom/opensource/display-drivers bengal 5.15.
3. vendor/qcom/opensource/camera-kernel bengal 5.15.
4. vendor/qcom/opensource/audio-kernel bengal 5.15.
5. vendor/qcom/opensource/wlan (qcacld-3.0) bengal 5.15.
6. Graphics/KGSL vendor module bengal 5.15 kalau display stack-nya butuh.

Catatan: OPPO A5 Pro itu SM6115 juga tapi board-nya beda total. Nilai tree ini bukan di driver board-nya, tapi di platform bengal 5.15 + pola GKI vendor module yang sudah jalan di SoC yang sama.

## 3. Boot path chime

- Chime launch Android 10, layout A-only, ada recovery partition sendiri, dtbo partition ada, tidak ada vendor_boot dan tidak ada init_boot (itu header v3/v4, Android 11+). Boot image header v2: kernel + ramdisk + dtb di dalam boot.img, overlay dari dtbo.img.
- OPPO build config pakai BOOT_IMAGE_HEADER_VERSION=4, BUILD_INIT_BOOT_IMG=1, BUILD_VENDOR_DLKM=1, DT_OVERLAY_SUPPORT=1. Format itu tidak bisa ditempel ke bootloader chime. Yang diambil dari OPPO cuma kernel + module-nya, packaging tetap gaya chime: header v2, dtb nempel, dtbo terpisah.
- Module loading: vendor Android chime (MIUI 14 / custom ROM 4.19) tidak punya vendor_dlkm berisi module 5.15, dan module 4.19 tidak akan load di kernel 5.15 (vermagic/KMI beda). Jadi GKI murni (Image generic + vendor_dlkm) tidak realistis buat first boot tanpa bikin vendor image sendiri.
- Yang masuk akal buat first boot: monolithic-ish 5.15. Platform bengal + storage + USB + display dasar dibuild built-in (`=y`) semaksimal mungkin, ramdisk sendiri (bukan ramdisk ROM), target masuk shell/ramdisk dulu. Setelah kernel terbukti hidup, baru pikirin split module dan integrasi ROM.
- Risiko yang belum terjawab: bootloader ABL chime mau tidaknya load kernel 5.15 dengan dtb hasil port, reserved memory/carveout bengal 5.15 vs firmware chime (modem, ADSP, IPA, GPU zap), dan vbmeta/AVB harus dimatikan seperti kernel custom biasa. Semua ini cuma terjawab lewat tes device, bukan audit.

## 4. Roadmap milestone

1. First boot headless/ramdisk: DTS bengal 5.15 minimal + node chime dasar (pinctrl, clk, regulator PM6125/PMI632, UFS, microSD, USB gadget serial), config monolithic, boot header v2, ramdisk busybox. Sukses = kernel log jalan sampai shell, storage kebaca. Belum peduli display.
2. Display + touch: display-drivers bengal 5.15 + panel dtsi chime (td4330/nt36672a/ft8719 sesuai unit tes), backlight SGM37603A/LM36923, port satu touchscreen dulu sesuai panel unit tes, bukan tiga-tiganya.
3. Storage/USB penuh: UFS + ICE, microSD, USB OTG/host, charging dasar SMB5/SMBLite/QG hidup lagi (tanpa ini device tes cepat mati).
4. WiFi/LTE: qcacld-3.0 bengal 5.15 + ICNSS, IPA3/RMNET, modem remoteproc + firmware chime. Ini titik di mana vendor firmware lama mulai melawan.
5. Audio/camera/fingerprint: audio-kernel + WCD937x + Awinic, camera-kernel + sensor DTS citrus/lime, fingerprint sesuai varian unit (FPC/Goodix/Focal/CD), NFC NQ. Urutan bebas, yang paling tidak menghalangi pemakaian harian terakhir.

Di luar milestone: integrasi ROM (vendor HAL 4.19 vs kernel 5.15), SELinux policy, KernelSU/SUSFS. Itu setelah kernel hidup, bukan sebelumnya.

## 5. Milestone first-boot config + DTS skeleton (2026-12-18)

Santiago memberi izin eksplisit memproses clone tree kernel
(sparse-checkout, make defconfig/olddefconfig, edit, commit, push ke
`chime-5.15`), dan build/config test dijalankan di VPS rendering
(tmux `lyyncode-build` window `chime515`, direktori `/root/kernel-chime-515`,
terpisah dari `/root/kernel` Valeryn).

Yang masuk repo milestone ini:

- `arch/arm64/configs/vendor/chime_GKI.config` — fragment first-boot,
  apply setelah `gki_defconfig` + `vendor/bengal_GKI.config`.
  Monolithic-ish: serial GENI, eMMC/microSD, USB DWC3 gadget,
  pstore/ramoops, watchdog, SMB5/SMBLite/QG/SMB1355 built-in;
  khaje dan OPLUS-specific mati.
- `devicetree/chime/` — skeleton overlay citrus/lime di atas
  `bengal.dtb` (lihat README di folder itu). Basis overlay
  `bengal-idp` + `bengal-idp-pmi632`, bukan OPPO `qrd-nopmi`, karena
  charging chime lewat PMI632. UFS dimatikan (citrus/lime eMMC).

Hasil verifikasi di VPS:

- `make ARCH=arm64 O=../out gki_defconfig`, merge
  `bengal_GKI.config` + `chime_GKI.config` via `merge_config.sh -m`,
  lalu `make ARCH=arm64 O=../out olddefconfig`: exit 0, tanpa warning.
- Semua simbol `=y` di fragment bertahan di `.config` akhir
  (107 simbol dicek). Simbol yang dibuang/diganti dari draft awal
  karena tidak ada di Kconfig 5.15 atau dependency-nya `=m`:
  `SERIAL_MSM_GENI_CONSOLE`, `EARLY_PRINTK` (arm64),
  `PINCTRL_QCOM` (jadi `PINCTRL_MSM`), `QCOM_RPM_SMD`
  (jadi `MSM_RPM_SMD` + `RPMSG_QCOM_GLINK_SMEM`),
  `REGULATOR_QCOM_RPMH` (bengal pakai RPM SMD, bukan RPMh),
  `QCOM_HWSPINLOCK` (duplikat `HWSPINLOCK_QCOM`),
  `QCOM_IOMMU_SUPPORT` (jadi `ARM_SMMU_QCOM`),
  `USB_POWER_DELIVERY` (butuh `TCPC_CLASS`, belum ada jalurnya).
  Ditambah `MFD_I2C_PMIC=y` + `QTI_PMIC_GLINK=y` supaya
  SMB1355/QTI_BATTERY_CHARGER tidak tertahan di `=m`.
- Catatan standalone: tree ini tidak bisa konfigurasi sendiri tanpa
  vendor tree OPLUS — banyak `source` Kconfig menunjuk symlink
  `vendor/oplus/...` yang putus di repo ini. Config test di VPS
  memakai stub Kconfig kosong untuk path OPLUS yang hilang
  (simbol OPLUS `=n` di fragment jadi absent, sesuai niat).
  Membersihkan hook OPLUS dari Kconfig/Makefile adalah kerja
  tersendiri, belum dilakukan di milestone ini.
- Skeleton DTS: `chime-common.dtsi` lolos compile dtc 1.7.0 sebagai
  overlay dengan node stub (warning cuma dari node stub test).
  Compile overlay penuh terhadap vendor devicetree bengal 5.15
  belum dilakukan.

Blocker tersisa:

- Display/touch/backlight, fingerprint, NFC ST21, camera, audio
  belum diport.
- Battery data masih `mtp_batterydata`, ganti profil 6000 mAh Valeryn.
- Reserved-memory/carveout vs firmware chime belum dicek.
- Hook OPLUS di Kconfig/Makefile belum dibersihkan dari tree.
- Belum build Image, belum tes boot. Jangan klaim bisa boot.

Langkah berikutnya: build dtb/dtbo dari vendor tree, ramdisk busybox,
packaging header v2, tes boot headless di unit citrus.

## 6. Milestone dtb/dtbo + Image pertama (2026-12-18)

Santiago memberi izin eksplisit memproses clone modules OPPO dan
cleanup disk VPS ("hapus aja semua, kalau yang build an kernel asal
di push di repo gw mah hapus aja aman"). Yang dihapus cuma 14
direktori artefak build lama `/root/kernel/out-*` (citrus/lime
vanilla/bakasu/sukisu/35308/35309 dst, ~64 GB). Repo Valeryn,
commit lokalnya yang belum ke-push, release-3variant, dan service
non-kernel tidak disentuh. Disk VPS 97% (sisa 3,8 GB) jadi 29%
(bebas 68 GB), setelah build Image 32% (bebas 65 GB).

### dtb/dtbo

Overlay citrus/lime dicompile lawan vendor devicetree bengal asli
dari `android_kernel_modules_and_devicetree_oppo_sm6115`
@667936b7, dtc dibangun dari `scripts/dtc` tree ini (host gcc,
NO_YAML). Hasil di VPS `/root/kernel-chime-515/out-dts/`:

- `bengal.dtb` 192.664 byte,
  sha256 f0b2eec8311a739a4fa4902e371b724ed56831b35f7d66c868eb5fa2fb6bfe6b
- `citrus-bengal-idp-overlay.dtbo` 65.393 byte,
  sha256 a11018e0aa822b18e3e99d709aff1f4f873ff7d246143ec0191e07b4fc3f0598
- `lime-bengal-idp-overlay.dtbo` 65.409 byte,
  sha256 7b8d333a34af48d5e756aeeb332a57511409f5130c3c54d9777d7065081153fb
- `fdtoverlay` merge ke bengal.dtb: citrus OK, lime OK
  (merged 242.342 byte dua-duanya).

Fix skeleton: alias `serial0` dobel dengan bengal.dtsi dihapus,
`chosen` dialamatkan lewat root fragment karena tidak ada label
`chosen` di base (itu penyebab fdtoverlay FDT_ERR_NOTFOUND).
Warning dtc 283 baris, semuanya dari DTS vendor QCOM
(graph_port, reg_format, unit_address_vs_reg, dst), nol dari
file chime.

### Image

`make ARCH=arm64 LLVM=1 -j4 Image` di VPS (clang/LLD 18.1.3),
config gki_defconfig + bengal_GKI + chime_GKI. BUILD_EXIT=0.
`out/arch/arm64/boot/Image` 50.387.456 byte, sha256
519b5b2fafc402ce7f3a06e2501d9cf1a8e84664aa3b1cbb2adab88e061c023c,
string `Linux version 5.15.149-chime-5.15`. Belum packaging
boot.img, belum tes boot, jangan klaim bisa boot. Image 49 MB
itu besar buat partisi boot chime, urusan packaging/kompresi
belum dikerjakan.

Error yang dilewati, urut:

1. `io_uring` frame 2464 dan `rfcomm_run` frame 5696 lawan
   FRAME_WARN=2048 + WERROR (clang 18 vs toolchain snapshot).
   Fix fragment: FRAME_WARN=4096, WERROR mati.
2. `drivers/soc/oplus/boot/Makefile` tidak ada: obj-y tanpa
   syarat ke direktori symlink vendor yang putus. Fix:
   guard 5 baris obj-y oplus di drivers/soc/Makefile dengan
   CONFIG_OPLUS_SYSTEM_KERNEL, dan matikan 16 simbol OPLUS
   yang masih nyala di fragment.
3. `uvc_video.c` buf_done tidak terdeklarasi. Fix: deklarasi
   `bool buf_done;` yang hilang.
4. `qpnp-power-on.c` struct qpnp_pon incomplete: definisinya
   digate IS_MODULE(CONFIG_OPLUS_FEATURE_QCOM_PMICWD).
   Fix header: gate ke CONFIG_INPUT_QPNP_POWER_ON.
5. `i2c-msm-geni.c` include soc/oplus/system/boot_mode.h
   redirect ke header vendor yang tidak ada. Fix: stub enum
   MSM_BOOT_MODE__* di header itu kalau OPLUS mati; include
   vendor lain (device_info, last_boot_reason,
   oplus_mm_kevent_fb) diguard di sdhci-msm/qcom_q6v5/
   fsa4480-i2c, panggilan register_device_proc_for_emmc
   diguard juga.
6. Duplicate EXPORT_TRACEPOINT_SYMBOL_GPL binder vendor hook
   (alloc_oem_binder_struct, binder_transaction_received,
   free_oem_binder_struct, binder_special_task,
   binder_free_buf, binder_buffer_release) di vendor_hooks.c.
   Fix: hapus 6 baris export dobel, sisakan yang pertama.
7. BTF gagal, pahole tidak ada di VPS. Fix fragment:
   DEBUG_INFO_BTF mati.
8. Link vmlinux undefined symbol 3 lapis, consumer built-in
   lawan provider =m dari bengal_GKI: ipc_log_*, msm_mpm,
   qcom_smd_*, crypto_qti_*, seb_*_slate,
   panel_event_notifier_*, msm_minidump_enabled, usbpd_*,
   devm_regmap_qti_debugfs, qcom_dma_iommu_is_ready, lalu
   crypto_qti_*_platform, regulator debug/proxy, gdsc,
   hyp_assign_phys, iommu_logger, glink_spss, seb_rpmsg.
   Fix fragment: 18 provider diset =y (IPC_LOGGING,
   QCOM_MPM, RPMSG_QCOM_SMD, QTI_CRYPTO_COMMON, MSM_SEB,
   QCOM_PANEL_EVENT_NOTIFIER, QCOM_MINIDUMP, USB_PD_POLICY,
   REGMAP_QTI_DEBUGFS, QCOM_IOMMU_UTIL, QTI_CRYPTO_TZ,
   REGULATOR_DEBUG_CONTROL, QCOM_GDSC_REGULATOR,
   QCOM_SECURE_BUFFER, QTI_IOMMU_SUPPORT,
   RPMSG_QCOM_GLINK_SPSS, MSM_SEB_RPMSG,
   REGULATOR_PROXY_CONSUMER).
9. `minidump_log.c:119` static md_align_offset tanpa tipe.
   Fix: static int.

### Jalur tes device

JANGAN fastboot boot di chime ini. Santiago pernah coba boot
TWRP begitu: ngedip di logo, tidak mau balik fastboot/recovery,
bootloop. Jalur tesnya OrangeFox: backup penuh boot + dtbo
yang jalan sekarang, flash image tes, kalau gagal restore
backup dari OrangeFox. Tidak ada jalur tes sementara.

### Audit diff vs base OPPO 3f7fd9b5

Semua perubahan kita di branch ini, tidak ada blob/binary asing
yang ikut ke-commit (Image/dtb/dtbo hasil build tidak masuk
repo, cuma source + dokumen):

- Baru: PORTING.md, devicetree/chime/{citrus,lime}-overlay.dts,
  chime-common.dtsi, README, arch/arm64/configs/vendor/
  chime_GKI.config.
- Diubah dari base: drivers/soc/Makefile (guard OPLUS),
  drivers/android/vendor_hooks.c (hapus export dobel),
  drivers/usb/gadget/function/uvc_video.c (deklarasi buf_done),
  drivers/input/misc/qpnp-power-on.h lewat
  include/linux/input/qpnp-power-on.h (gate struct),
  include/soc/oplus/system/boot_mode.h (stub enum),
  drivers/mmc/host/sdhci-msm.c, drivers/remoteproc/
  qcom_q6v5.c, drivers/soc/qcom/fsa4480-i2c.c (guard include
  vendor), drivers/soc/qcom/minidump_log.c (tipe int).
- Config: fragment chime_GKI.config satu-satunya tempat simbol
  diubah/dimatikan, termasuk daftar OPLUS mati, WERROR mati,
  DEBUG_INFO_BTF mati, FRAME_WARN=4096, dan 18 provider =y
  di atas. Tidak ada defconfig vendor yang diedit.

## 7. Milestone ramdisk + packaging (2026-12-18)

Santiago: "Gas ndor, lanjut ramdisk + packaging". Packaging saja,
tidak flash ke device, belum tes boot, jangan klaim bisa boot.

### Ukuran partisi + format, terverifikasi

- Partisi boot chime 134217728 (128 MiB), dtbo 16777216 (16 MiB),
  header v2, pagesize 4096, base 0x0, kernel offset 0x8000,
  ramdisk 0x01000000, second 0xf00000, tags 0x100,
  dtb 0x01f00000, Image.gz, ramdisk LZ4 di ROM:
  `crdroidandroid/android_device_xiaomi_chime` BoardConfig.mk.
  TWRP tree `frstprjkt/device_xiaomi_chime-recovery` sepakat
  (boot/recovery 128 MiB, header v2, offset sama).
- Kernel compression gzip terbukti di chime: Valeryn release zip
  isinya Image.gz 18608493 byte (decompressed 40378384), dan
  BOARD_KERNEL_IMAGE_NAME := Image.gz di device tree. Jadi Image
  5.15 50387456 byte di-gzip jadi 21391046, tidak perlu trim
  config: boot.img total 22773760, cuma 17,0% partisi boot.
  Tidak ada simbol config yang dimatikan milestone ini.
- dtbo format Valeryn (diparse dari boards/{citrus,lime}/dtbo.img
  di zip vanilla): dt_table 1 entry, id=0, rev=0, custom nol,
  page 4096, version 0, per-device (bukan gabungan). Paket ini
  meniru persis: dtbo-citrus.img 65457, dtbo-lime.img 65473,
  0,4% partisi dtbo. dtb di boot.img bengal.dtb polos 192664,
  sama pola dengan dtb.img Valeryn (satu FDT).

### Ramdisk shell

- busybox 1.36.1 arm64 static dibangun dari source resmi
  busybox.net di VPS (tarball sha256
  b8cc24c9574d809e7279c3be349795c5d5ceb6fdf19ca709f80cde50e47de314,
  binary sha256
  e4a1bea463582b71aeedf8ebe511f9bf195f3f832df7255e6462c2e89f9849db,
  defconfig + CONFIG_STATIC=y, CONFIG_TC mati karena applet tc
  tidak build lawan header kernel sekarang). Bukan binary unduhan.
- init di `packaging/ramdisk/init`: mount proc/sys/devtmpfs/
  devpts/tmpfs/pstore/configfs, USB gadget ACM serial
  (shell di /dev/ttyGS0) + shell console, banner uname/cmdline/
  block device/battery read-only, dmesg tail. TIDAK mount block
  device apa pun, userdata termasuk. Charging/thermal default
  kernel, tidak ada sysfs power yang disentuh.
- Ramdisk cpio newc + gzip 1178194 byte (CONFIG_RD_GZIP=y;
  LZ4 juga didukung config tapi gzip cukup dan tanpa tool extra).
- Log: console ttyMSM0 + earlycon qcom_geni 0x4a90000, USB ACM,
  pstore/ramoops (CONFIG_PSTORE_RAM=y) dimount di /sys/fs/pstore.

### Paket tes OrangeFox

`packaging/build-test-package.sh` di VPS (tmux lyyncode-build
window chime515) menghasilkan di /root/kernel-chime-515/pkg/out/:

- boot.img 22773760, sha256
  d9d292af88f2a13bd004cda7f71f75a33e3c6ee695ada691659da9ade8eaa619
- dtbo-citrus.img 65457, sha256
  ea9a85614ddcfea2e3bd75b32eae8c56a150d6a6a6fe4b65c9933164d001d28c
- dtbo-lime.img 65473, sha256
  4b9cf2256f3ac628cde50c78fee0e39e488233322a5405a5c2673be20c6b3eb9
- chime-5.15-firstboot-test.zip 22546731, sha256
  634a363bba7bce028cee86535f001120d113eac601b4a61312591d1cb78c56a7

Header boot.img diparse balik: magic ANDROID!, header v2,
header_size 1660, kernel/ramdisk/dtb size + alamat sesuai offset
di atas, os_version 12.0.0 patch 2023-05. Zip flashable
OrangeFox: update-binary shell script cek device citrus/lime,
verifikasi sha256 payload, cek ukuran vs partisi, dd boot +
dtbo yang cocok, tidak sentuh partisi lain, tidak flash vbmeta
(prasyarat vbmeta verification mati seperti setup Valeryn).
Instruksi lengkap di packaging/README-TEST.md: backup penuh
boot + dtbo dulu, flash, restore kalau bootloop. JANGAN
fastboot boot (pengalaman Santiago, lihat section 6).

Binary hasil build tidak masuk repo; yang ke-commit cuma
packaging/ (mkbootimg.py, mkdtboimg.py, ramdisk/init,
orangefox/, build-test-package.sh, README-TEST.md) + dokumen ini.

Risiko tersisa: ABL mau tidaknya load 5.15 + dtb port ini belum
terbukti, reserved-memory vs firmware belum dicek di hardware,
battery data masih MTP, display/touch/camera/audio/WiFi/LTE
belum diport. Keputusan tes di Santiago.

## 8. Milestone display + touch + backlight (2026-12-18)

Santiago menahan tes device: HP satu-satunya, phone-only, takut
brick. Milestone ini build + packaging saja, TIDAK flash, display/
touch/backlight BELUM terbukti jalan di hardware. Jangan klaim
sebaliknya.

### Display driver (techpack)

- `vendor/qcom/opensource/display-drivers` dari modules OPPO
  @667936b7129dad552ec9b081d146c34b1f0e926d (377 file) dicopy utuh
  ke `techpack/display/`, source-nya ikut ke-commit supaya build
  reproducible dari repo ini (binary hasil build tetap tidak).
  Tambahan kita: `techpack/Makefile`, `techpack/display/Kconfig`
  (DRM_MSM tristate), dan `msm/msm_fbdev.c` port upstream buat
  fbcon (adaptasi msm_gem_new + msm_framebuffer_init +
  msm_gem_get_iova(bo, priv->kms->aspace)).
- Tabrakan upstream diselesaikan: drivers/gpu/drm/Kconfig source
  msm/Kconfig diganti techpack/display/Kconfig, baris obj msm/ di
  drivers/gpu/drm/Makefile dihapus. Makefile root: drivers-y
  tambah techpack/, blok -DOPLUS_FEATURE_DISPLAY dan
  -DOPLUS_BUG_STABILITY dihapus (CHG_BASIC + OEM_BOOT_MODE tetap).
- msm/Kbuild: obj-m jadi obj-$(CONFIG_DRM_MSM), KBUILD_EXTRA_SYMBOLS
  dan -Werror dihapus, include clk qcom ke $(srctree),
  DISPLAY_ROOT diexport + default. config/gki_bengaldisp.conf:
  DRM_OPLUS=n, DRM_OPLUS_NOTIFY=n, export OPLUS_FEATURE_DISPLAY_*
  dan PXLW_IRIS dihapus.
- Fix compile tanpa OPLUS: sde_hw_ctl.h fallback include
  sde_fence.h, guard blok OPLUS ungated di sde_encoder.c dan
  dsi_panel.c, stub lcd_bias di msm_drv.c, hapus include
  linux/ion.h (msm_gem.c, msm_gem_prime.c), definisi lokal
  shutdown_flag + tp_gesture_enable_notifier di dsi_panel.c
  (provider-nya kode OPlus yang mati).
- Fragment chime_GKI.config tambah DRM_MSM/VT/VT_CONSOLE/FB/
  DRM_FBDEV_EMULATION/FRAMEBUFFER_CONSOLE =y, plus provider yang
  harus ikut built-in karena display built-in: QCOM_LAZY_MAPPING,
  QCOM_DMABUF_HEAPS, QCOM_MEM_BUF(_DEV), QCOM_VA_MINIDUMP =y
  (sebelumnya =m, link vmlinux gagal undefined symbol).
- Full LTO link OOM-killed ld.lld di VPS build 8 GB setelah
  objek display/touch masuk (anon-rss 5,6 GB). Fragment pindah ke
  CONFIG_LTO_CLANG_THIN=y. Itu sebab Image menyusut dari
  50387456 ke 41744896 byte.

### Panel + backlight DTS

- 6 panel aktif chime urutan persis default list Valeryn:
  td4330-truly-v2-vid, ft8719-truly-vid, ft8720m-xinli-v2,
  nt36672d-tianma-v2, nt36672a-truly-v2, nt36672d-xinli-v2,
  semua 1080x2340@60. td4330 OPPO 1080x2280 bukan panel chime,
  tidak dipakai. td4330-cmd/nt36672a-tianma/nt36525/r66451 dibuang.
- Normalisasi nt36672*: reset-sequence <1 10>,<0 10>,<1 20>,
  select-clocks pll_byte_clk0/pll_dsi_clk0 semua panel,
  phy-timings nt36672d byte-array, status-command cell ditulis
  ulang byte-array [06 01 00 00 00 00 01 0A] (panel td4330/ft8719
  mempertahankan bentuk Valeryn [06 01 00 01 ...]), dyn-clk-enable.
- sde_dsi: TE gpio81, reset gpio85 per panel, bklight-en gpio99,
  vddio L9A + lab lcdb_ldo_vreg + ibb lcdb_ncp_vreg, supply
  lab/ibb min 4600000, bl_ctrl_pwm pwms pm6125_pwm period 100us,
  bl 1..4095 (ft8720m brightness-max 255). Pinctrl
  sde_dsi_active/suspend gpio82 diganti 85, lcm_power_enable
  gpio99, pmi632_gpios disp_pins gpio6 output-low. Connectors
  <&sde_dsi &smmu_sde_sec &smmu_sde_unsec>. Node oplus_display_dev
  dibuang (DRM_OPLUS=n); daftar panel konsisten di
  qcom,dsi-default-panel dan msm_notifier.
- DTS di devicetree/chime/: bengal-sde-common.dtsi + bengal-sde.dtsi
  verbatim OPPO @667936b7, 6 file panel, chime-display.dtsi
  gabungan adaptasi chime (termasuk MP criteria Novatek dari donor
  Valeryn), di-include overlay citrus/lime. Satu dtbo per device,
  panel nempel &mdss_mdp, fdtoverlay merge OK, bootargs merged
  terverifikasi console=tty0 (bug lama: chosen di root overlay
  plugin diabaikan fdtoverlay, diperbaiki lewat &{/chosen}).
  Warning dtc yang tersisa kelas reg_format/unit_address/graph_port
  dari DTS vendor QCOM + fragment overlay, bukan error.
- Backlight: sgm37603a_bl@36 (qcom,sgm37603a_bl) + lm36923@36
  (ti,lm36923), dua-duanya &qupv3_se1_i2c reg 0x36, satu terpasang
  per varian. Driver lm36923 ada (LEDS_LM3692X=y). BLOCKER:
  SGM37603A tidak punya driver di tree ini, di lime-q, maupun di
  Valeryn (cuma node DTS di ketiganya). Node tetap masuk DTS;
  brightness utama lewat bl_ctrl_pwm. Varian ber-SGM37603A mungkin
  backlight-nya tidak nyala sampai driver diport/ditulis.

### Touch

- Jalur hidup SPI &qupv3_se2_spi, bukan Synaptics TCM (node I2C-nya
  commented out di donor, tidak diport). FT8719 CS0 6MHz
  focaltech,fts irq93 reset103 (panel ft8719+ft8720m), NT36672A
  CS1 9.6MHz novatek,NVT-ts-spi irq93 reset103 (panel
  td4330+nt36672d-tianma+nt36672a-truly+nt36672d-xinli). Supplies
  touch_vddio L9A, touch_lab lcdb_ldo, touch_ibb lcdb_ncp.
  Pinctrl donor pin 80/71 salah, diganti label baru gpio93/103.
- Source dari lime-q Xiaomi_Kernel_OpenSource
  drivers/input/touchscreen/{FT8719,NT36672A} (31 file), built-in
  bool =y. Driver Valeryn tidak ter-checkout lokal jadi beda
  ukuran file Valeryn vs lime-q dan tp_common.c Valeryn tidak bisa
  dibandingkan; itu unknown yang dicatat, bukan ditebak.
- API 4.19 ke 5.15: proc_ops, set_fs/get_fs ke kernel_read/write,
  do_gettimeofday ke ktime, fb notifier/early_suspend diganti
  panel_event_notifier_register(PANEL_EVENT_NOTIFICATION_PRIMARY,
  PANEL_EVENT_NOTIFIER_CLIENT_PRIMARY_TOUCH) event BLANK/UNBLANK
  early_trigger, guard NT CONFIG_FB ke CONFIG_DRM,
  FTS_AUTO_UPGRADE_EN=0. Stub header baru include/linux/hqsysfs.h
  dan include/linux/spi/spi-geni-qcom.h. Probe yang panel-nya tidak
  cocok return -EPROBE_DEFER (built-in order: touch bisa probe
  sebelum display; varian salah tetap deferred, itu gate-nya).
- BLOCKER firmware: NT butuh novatek_ts_fw.bin di /lib/firmware
  ramdisk (host download, delay 14s). Blob tidak ditemukan di
  donor/vendor lokal maupun VPS, dan tidak diunduh acak dari
  internet. Path disiapkan di ramdisk init (mkdir /lib/firmware);
  tanpa blob, varian Novatek touch-nya kemungkinan tidak jalan.
  FT8719 tidak butuh blob. xiaomi_touchfeature defer.

### Sinyal fisik ramdisk (LED RGB, bukan vibrator)

Vibrator HP Santiago rusak, jadi sinyal fisik TIDAK mengandalkan
vibrator. Driver LEDS_QTI_TRI_LED + PWM_QTI_LPG =y, node
pmi632_rgb (qcom,tri-led red/green/blue) terverifikasi ada di dtbo
hasil merge. Pola init: biru kedip selama init jalan, hijau solid
shell siap, merah solid init gagal; trigger timer dimatikan dulu,
semua best-effort tidak menggagalkan boot. Fallback kalau RGB
absent: torch LED flash (LEDS_QPNP_FLASH_V2=y) kedip. Vibrator
tetap built-in (LEDS_QPNP_VIBRATOR_LDO=y) tapi bukan sinyal.
Console tty0 ditambah, shell respawn di ttyGS0 + tty0 + console.
Sinyal fisik tidak menggantikan backup boot+dtbo.

Feasible di atas kertas (driver + DTS + config nyambung), belum
ada bukti hardware karena tes ditahan.

### ABL citrus (analisis, binary tidak di-commit)

Provenance: abl.elf dari paket firmware 14.0.2 latest, versi sama
dengan MIUI di HP Santiago, bukan dump partisi yang sedang
booting. File tidak sensitif, tapi binary tetap tidak masuk repo;
di sini cuma kesimpulannya.

abl.elf 208896 byte, sha256 fed5735b..., ELF32 ARM signed QCOM,
3 program header, LOAD 0x30000 @0x9fa00000, hash/cert segment
Xiaomi Attestation/Root CA. Payload UEFI FV LZMA di offset
0x3078, decompress 897224 byte, LinuxLoader AARCH64 DEBUG_CLANG35,
build path product/citrus, string citrus + pcba J19s/c. Ini abl
partition utuh gaya signed ELF, bukan potongan acak.

String terdekompresi membuktikan: parsing header ANDROID! +
VNDRBOOT, print header version, recovery dtbo, decompress kernel
gzip, appended DTB handling, seleksi dtbo match qcom,msm-id +
qcom,board-id major/minor + pmic-id, cmdline
androidboot.dtbo_idx/dtb_idx, AVB2 vbmeta + unlocked continue
boot, fastboot app.

Tidak membuktikan: header v2 spesifik diterima (perlu disassembly
LoadBootImageHeader), nilai board-id persis unit Santiago, cmdline
default console. Batas itu jujur dicatat; jangan dibaca sebagai
jaminan boot.img kita diterima ABL.

### Referensi metode: Akedore-NEO

https://github.com/umrsrn1318/akedore-neo kernel 5.4 beryllium
base Sony sdm845, driver port 4.19, non-GKI built-in, flash zip
recovery backup boot, fix freeze-after-sleep black screen + hang
logo first boot. Referensi metode saja; driver SDM845 tidak
ditempel ke SM6115.

### Build + paket display-test

Build VPS tmux lyyncode-build window chime515
(packaging/build-chime515.sh), BUILD_EXIT=0:

- Image 41744896, sha256
  cdb2ba07bbe9b267d85c72054cf4d692d9bf27e6fd3287bd5a8691c696120171
- Linux version 5.15.149-chime-5.15 (root@lyyncode)
  (Ubuntu clang version 18.1.3) #10 SMP PREEMPT
- bengal.dtb 192664, sha256
  f0b2eec8311a739a4fa4902e371b724ed56831b35f7d66c868eb5fa2fb6bfe6b
- boot.img 20942848 (15,6% partisi), sha256
  68e4e7ffe3aa548780c35a4c60db43530f3a177647f0e72be388e4af869f8711
- dtbo-citrus.img 204263 (1,2%), sha256
  9bebafeccd212f6bdda650a17928e66d7a81dfb6527501e3b0cfd0575a8386f1
- dtbo-lime.img 204279 (1,2%), sha256
  80dbd3371f3cb12660ff436b3cb90f76095c6816e548a3f3709ca035f5e8e1e5
- chime-5.15-display-test.zip 20761034, sha256
  630ee779a6fdf55af6fda27619cd8e5a4d40a7e21474e3c3e11ff0945473b62d

Zip test bersih (testzip None), isi boot.img + dtbo citrus/lime +
SHA256SUMS + README-TEST + META-INF OrangeFox. Artefak di VPS
/root/kernel-chime-515/pkg/out/, copy zip di
~/workspace/kernel-chime-oppo/chime-5.15-display-test.zip.
Header boot.img v2 page 4096 kernel 19559204 ramdisk 1179518
dtb 192664. Jalur tes tetap OrangeFox backup boot+dtbo lalu
flash/restore, JANGAN fastboot boot, vbmeta verification harus
mati, paket tidak flash vbmeta.

### Audit diff vs base OPPO 3f7fd9b5 (milestone ini)

- Baru: techpack/ (380 file: 377 vendor display-drivers +
  techpack/Makefile + display/Kconfig + msm/msm_fbdev.c),
  drivers/input/touchscreen/{FT8719,NT36672A}/ (31 file lime-q),
  include/linux/hqsysfs.h, include/linux/spi/spi-geni-qcom.h,
  devicetree/chime/{chime-display,bengal-sde-common,bengal-sde}.dtsi
  + 6 dsi-panel-*.dtsi, packaging/build-chime515.sh.
- Diubah dari base: Makefile (drivers-y techpack/, hapus
  OPLUS_FEATURE_DISPLAY + OPLUS_BUG_STABILITY),
  drivers/gpu/drm/Kconfig (source techpack), drivers/gpu/drm/Makefile
  (hapus obj msm/), drivers/input/touchscreen/{Kconfig,Makefile}
  (FT8719/NT36672A), arch/arm64/configs/vendor/chime_GKI.config,
  devicetree/chime/{chime-common.dtsi,citrus,lime overlay},
  packaging/{ramdisk/init,README-TEST.md,build-test-package.sh}.
- Tidak ada binary/blob asing ke-commit: Image/boot/dtbo/zip,
  abl.elf, dan novatek_ts_fw.bin (tidak ada) semua di luar repo.

### Risiko tersisa

ABL menerima header v2 + Image.gz + dtb/dtbo kita belum terbukti
(lihat batas analisis ABL), deteksi panel dari 6 kandidat belum
terbukti, reserved-memory splash/rdump vs firmware belum dicek di
hardware, battery data masih MTP, SGM37603A tanpa driver,
novatek_ts_fw.bin tidak ada, touch varian salah akan deferred
selamanya (by design), LED RGB belum bukti nyala di unit Santiago.
Keputusan tes tetap di Santiago.

## 9. Paket display-test v2: pstore fix (2026-12-18)

Koreksi atas klaim log pstore paket v1: node ramoops bengal.dtb
warisan OPPO itu dinamis (alloc-ranges seluruh memori, size 2 MiB,
pmsg saja, tanpa console/record), dan removed_region OPPO
0x60000000+0x6800000 menutupi alamat ramoops fixed Valeryn
0x64000000. Log v1 tidak akan ketemu sesudah restore backup.

Fix di overlay chime-common.dtsi (referensi by path, node base
tanpa label): removed_region disusutkan ke 0x60000000+0x3900000,
ramoops_region reg fixed 0x64000000+0x400000, console-size
0x100000, record-size 0x100000, pmsg-size 0x200000, persis donor
Valeryn. /delete-property/ alloc-ranges/size/mem-type dibuang dtc
di plugin overlay, jadi alloc-ranges dipersempit ke
0x64000000+0x400000 dan size ke 0x400000: jalur fixed maupun
dinamis sama-sama mendarat di region Valeryn. Init ramdisk menulis
banner + dmesg tail -100 ke /dev/pmsg0 (best-effort).

Verifikasi statis (VPS tmux chime515, build-dts.sh DTS_EXIT=0,
fdtoverlay citrus/lime merge OK): fdtdump citrus/lime-merged.dtb
ramoops_region reg <0x00 0x64000000 0x00 0x400000>,
alloc-ranges sama, size 0x400000, console/record 0x100000,
pmsg 0x200000; removed_region reg 0x60000000+0x3900000. Cek
overlap reserved-memory merged: 18 region, 1 overlap lama
audio_cma_region vs splash_region@5c000000 (warisan base, bukan
ramoops). Kernel Image tidak di-rebuild.

Artefak v2 (PACKAGE_OK, PKG_EXIT=0):
- boot.img 20946944, sha256
  7fa4328ca9eada9bbfaf91a81bc7262258a3b41570b2b6a4ca09d8fc70d0a427
- dtbo-citrus.img 204648, sha256
  6506657fccc5430e618d892271ada7e9d24fccd65224adcb10424c47c440e7bf
- dtbo-lime.img 204664, sha256
  9ef0bd5ee33f182db66700555cfcd9f8165354e847b770558651c0951e159464
- ramdisk.cpio.gz 1180308, sha256
  921d760bb3251932d44686dabeaa6a46902d67396f6f9124564d6167a28c9019
- Image.gz sama v1, sha256
  26dadcd124102e10ea7addd45dcc1bed5e9f403f0179d1eb5720197671f46a8f
- chime-5.15-display-test-v2.zip 20762544, sha256
  a1b90faa056fa374984d8eebcb0851ed89a7ea020315fdf07f071f1b390420f8
  zip test bersih, copy di
  ~/workspace/kernel-chime-oppo/chime-5.15-display-test-v2.zip

Baca log sesudah restore backup boot+dtbo dan MIUI balik:
su -c 'ls -la /sys/fs/pstore',
su -c 'cat /sys/fs/pstore/console-ramoops*',
su -c 'cat /sys/fs/pstore/pmsg-ramoops*'.
Tetap bukan bukti boot/display; tes device ditahan Santiago,
jalur OrangeFox backup boot+dtbo, jangan fastboot boot.

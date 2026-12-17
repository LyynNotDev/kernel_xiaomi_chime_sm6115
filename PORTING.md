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

# chime 5.15 first-boot test package

Kernel `5.15.149-chime-5.15` (OPPO SM6115 base, Valeryn donor DTS
decisions) packaged for citrus/lime. This is a bring-up test, not a
daily kernel: no display, no touch, no ROM. Success = ramdisk shell
over USB serial / UART console. It has NOT been tested on a device
yet; compile/package success is not boot proof.

## Isi paket

- `boot.img` — header v2, Image.gz + busybox ramdisk + bengal.dtb.
  Boot partition chime 128 MiB, image jauh di bawah itu.
- `dtbo-citrus.img` / `dtbo-lime.img` — dt_table, 1 entry, id=0 rev=0
  (format sama dengan dtbo Valeryn). Partisi dtbo 16 MiB.
- Zip ini flashable di OrangeFox: script-nya cek device
  (citrus/lime), verifikasi sha256, cek ukuran vs partisi, lalu dd
  boot + dtbo yang cocok. Tidak menyentuh partisi lain.

## Langkah tes (OrangeFox, BUKAN fastboot boot)

`fastboot boot` di chime ini tidak aman — pernah dicoba boot TWRP
begitu: ngedip di logo, tidak mau balik fastboot/recovery, bootloop.
Jangan pakai jalur itu.

1. Masuk OrangeFox. Backup penuh partisi **boot** dan **dtbo**
   (Backup menu, centang Boot + Dtbo). Simpan backup-nya, itu jalan
   pulang satu-satunya.
2. Pastikan vbmeta verification sudah mati seperti setup Valeryn
   sekarang. Paket ini tidak flash vbmeta.
3. Install zip ini di OrangeFox. Baca outputnya: device, sha256 ok,
   ukuran payload vs partisi.
4. Reboot system. Yang diharapkan: layar kemungkinan tetap di logo
   / hitam (display belum diport), tapi kernel hidup. Colok USB ke
   PC/HP lain, shell muncul sebagai USB serial ACM
   (`/dev/ttyACM*` di Linux, COM port di Windows).
5. Di shell: `uname -a`, `dmesg | tail -100`, `cat /proc/partitions`,
   `ls /sys/class/power_supply`. Userdata sengaja TIDAK dimount;
   jangan mount rw.
6. Selesai / bootloop: tahan tombol masuk OrangeFox, restore backup
   boot + dtbo, reboot. MIUI balik seperti semula.

Log kalau panic: pstore/ramoops aktif di config
(`CONFIG_PSTORE_RAM=y`), setelah reboot ke recovery/Android cek
`/sys/fs/pstore`. Di shell ramdisk juga sudah dimount di situ.

## Risiko yang masih terbuka

- ABL chime mau tidaknya load kernel 5.15 + dtb hasil port ini
  belum terbukti. Reserved-memory/carveout bengal 5.15 vs firmware
  chime belum dicek lawan hardware.
- Battery data masih profil MTP QCOM, bukan 6000 mAh chime; angka
  fuel gauge jangan dipercaya, charging di default kernel saja.
- Panel/touch/fingerprint/camera/audio/WiFi/LTE belum diport.
- Kalau layar hitam sampai OrangeFox tidak kelihatan, jalur pulang
  terakhir fastboot flash boot + dtbo dari backup/stock. Bootloader
  tidak disentuh paket ini.

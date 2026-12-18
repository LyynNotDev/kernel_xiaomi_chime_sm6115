# chime 5.15 display-test package v2 (pstore fix)

Kernel `5.15.149-chime-5.15` (OPPO SM6115 base, Valeryn donor
panel/touch) packaged for citrus/lime. Display milestone: vendor
SDE/DSI driver built-in, 6 chime panels (1080x2340@60), FT8719 +
NT36672A SPI touch, LM36923 backlight IC driver, fbcon. This is a
bring-up test, not a daily kernel: no ROM, no camera/audio/WiFi.
It has NOT been tested on a device yet; Santiago is holding the
device test (only phone, no PC/second phone). Compile/package
success is not boot proof, and display/touch working is NOT claimed.

Known blockers going in:

- Novatek touch needs `novatek_ts_fw.bin` (host download) at
  `/lib/firmware/` in the ramdisk. No blob was found in any donor
  tree, so none is shipped; NT36672A units will fail touch firmware
  download until a real blob from a chime vendor image is added.
  FT8719 units need no blob.
- SGM37603A backlight IC has no driver in any donor tree; its DTS
  node is present but nothing binds. Brightness is via
  `bl_ctrl_pwm` (pm6125_pwm). LM36923 units have a driver
  (LEDS_LM3692X).

## Sinyal fisik (LED RGB, bukan vibrator)

Vibrator di unit Santiago rusak, jadi sinyal utama LED RGB PMI632:

- **Biru kedip** — init hidup, lagi setup.
- **Hijau solid** — shell siap (USB ACM / tty0 / console).
- **Merah solid** — init gagal.

Kalau LED RGB tidak muncul, init fallback kedip flash/torch LED
brightness rendah. Sinyal fisik ini TIDAK menggantikan backup
boot+dtbo; backup tetap jalan pulang satu-satunya.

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
4. Reboot system. Perhatikan LED: biru kedip lalu hijau solid =
   kernel sampai shell. Layar mungkin menampilkan fbcon shell di
   tty0 kalau panel/backlight naik; kalau tetap hitam tapi LED
   hijau, kernel hidup dan display yang belum naik.
5. Di shell (tty0 / USB serial ACM): `uname -a`, `dmesg | tail -100`,
   `ls /dev/dri /dev/fb*`, `ls /sys/class/backlight`,
   `cat /proc/bus/input/devices`. Userdata sengaja TIDAK dimount;
   jangan mount rw.
6. Selesai / bootloop: tahan tombol masuk OrangeFox, restore backup
   boot + dtbo, reboot. MIUI balik seperti semula.

Log kalau panic (v2): reserved-memory ramoops diselaraskan ke
layout Valeryn (fixed 0x64000000+4 MiB, console 1 MiB / record
1 MiB / pmsg 2 MiB), init menulis banner + dmesg ke /dev/pmsg0.
Setelah restore backup boot+dtbo dan MIUI balik, baca log boot
5.15 dari `/sys/fs/pstore` pakai root:
`su -c 'ls -la /sys/fs/pstore'`,
`su -c 'cat /sys/fs/pstore/console-ramoops*'`,
`su -c 'cat /sys/fs/pstore/pmsg-ramoops*'`. Di shell ramdisk
pstore juga sudah dimount di situ. Paket v1 lognya TIDAK awet
(ramoops dinamis warisan OPPO), jangan pakai v1 buat tes.

## Risiko yang masih terbuka

- ABL chime mau tidaknya load kernel 5.15 + dtb hasil port ini
  belum terbukti. Reserved-memory/carveout bengal 5.15 vs firmware
  chime belum dicek lawan hardware.
- Panel detection: 6 panel di default list, bootloader/driver yang
  milih; panel salah = layar hitam walau kernel hidup (LED hijau).
- Battery data masih profil MTP QCOM, bukan 6000 mAh chime; angka
  fuel gauge jangan dipercaya, charging di default kernel saja.
- Fingerprint/camera/audio/WiFi/LTE belum diport.
- Kalau layar hitam sampai OrangeFox tidak kelihatan, jalur pulang
  terakhir fastboot flash boot + dtbo dari backup/stock. Bootloader
  tidak disentuh paket ini.

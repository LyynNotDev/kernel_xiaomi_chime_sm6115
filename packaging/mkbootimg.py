#!/usr/bin/env python3
"""Minimal Android boot image packer, header version 2 only.

Written for the chime 5.15 first-boot test package so the packaging
step is auditable in-repo instead of depending on an AOSP checkout.
Layout follows AOSP bootimg.h: one page header, then kernel, ramdisk,
second, recovery_dtbo, dtb, each page aligned.
"""
import argparse
import hashlib
import struct
import sys

MAGIC = b"ANDROID!"
# struct boot_img_hdr_v2, all little-endian u32 unless noted.
# magic[8], kernel_size, kernel_addr, ramdisk_size, ramdisk_addr,
# second_size, second_addr, tags_addr, page_size, header_version,
# os_version, name[16], cmdline[512], id[32], extra_cmdline[1024],
# recovery_dtbo_size, recovery_dtbo_offset (u64), header_size,
# dtb_size, dtb_addr (u64)
HEADER_FMT = "<8s10I16s512s32s1024sIQIIQ"
HEADER_SIZE = struct.calcsize(HEADER_FMT)  # 1660


def align(value, page):
    return (value + page - 1) // page * page


def pack_os_version(version, patch):
    # version "12.0.0", patch "2023-05" -> AOSP os_version field
    a, b, c = (int(x) for x in version.split("."))
    year, month = (int(x) for x in patch.split("-"))
    return ((a << 25) | (b << 18) | (c << 11)
            | ((year - 2000) << 4) | month)


def main():
    p = argparse.ArgumentParser()
    p.add_argument("--kernel", required=True)
    p.add_argument("--ramdisk", required=True)
    p.add_argument("--dtb", required=True)
    p.add_argument("--cmdline", required=True)
    p.add_argument("--base", type=lambda x: int(x, 0), default=0x0)
    p.add_argument("--pagesize", type=int, default=4096)
    p.add_argument("--kernel-offset", type=lambda x: int(x, 0),
                   default=0x00008000)
    p.add_argument("--ramdisk-offset", type=lambda x: int(x, 0),
                   default=0x01000000)
    p.add_argument("--second-offset", type=lambda x: int(x, 0),
                   default=0x00f00000)
    p.add_argument("--tags-offset", type=lambda x: int(x, 0),
                   default=0x00000100)
    p.add_argument("--dtb-offset", type=lambda x: int(x, 0),
                   default=0x01f00000)
    p.add_argument("--os-version", default="12.0.0")
    p.add_argument("--os-patch-level", default="2023-05")
    p.add_argument("--output", required=True)
    args = p.parse_args()

    kernel = open(args.kernel, "rb").read()
    ramdisk = open(args.ramdisk, "rb").read()
    dtb = open(args.dtb, "rb").read()
    page = args.pagesize
    cmdline = args.cmdline.encode()
    if len(cmdline) >= 512:
        sys.exit("cmdline too long for boot header v2")

    # id field: SHA-1 over kernel+size, ramdisk+size, second+size,
    # recovery_dtbo+size, dtb+size (AOSP convention).
    sha = hashlib.sha1()
    for blob in (kernel, ramdisk, b"", b"", dtb):
        sha.update(blob)
        sha.update(struct.pack("<I", len(blob)))
    img_id = sha.digest() + b"\x00" * 12

    header = struct.pack(
        HEADER_FMT,
        MAGIC,
        len(kernel), args.base + args.kernel_offset,
        len(ramdisk), args.base + args.ramdisk_offset,
        0, args.base + args.second_offset,
        args.base + args.tags_offset,
        page, 2,
        pack_os_version(args.os_version, args.os_patch_level),
        b"", cmdline.ljust(512, b"\x00"), img_id,
        b"\x00" * 1024,
        0, 0, HEADER_SIZE,
        len(dtb), args.base + args.dtb_offset,
    )
    assert len(header) == HEADER_SIZE == 1660

    with open(args.output, "wb") as out:
        out.write(header.ljust(page, b"\x00"))
        for blob in (kernel, ramdisk, dtb):
            out.write(blob)
            out.write(b"\x00" * (align(len(blob), page) - len(blob)))
    print(f"{args.output}: kernel={len(kernel)} ramdisk={len(ramdisk)} "
          f"dtb={len(dtb)} page={page} header=v2")


if __name__ == "__main__":
    main()

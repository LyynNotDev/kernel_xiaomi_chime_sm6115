#!/usr/bin/env python3
"""Minimal Android DTBO table image packer (dt_table_header).

Matches the format Valeryn ships for chime: one entry, id=0, rev=0,
custom all zero, page_size 4096, version 0. Verified by parsing
boards/{citrus,lime}/dtbo.img from the Valeryn release zip.
"""
import argparse
import struct

MAGIC = 0xD7B7AB1E
HEADER_SIZE = 32
ENTRY_SIZE = 32


def main():
    p = argparse.ArgumentParser()
    p.add_argument("dtbo", help="overlay .dtbo blob")
    p.add_argument("--page-size", type=int, default=4096)
    p.add_argument("--output", required=True)
    args = p.parse_args()

    blob = open(args.dtbo, "rb").read()
    if blob[:4] != b"\xd0\x0d\xfe\xed":
        raise SystemExit(f"{args.dtbo}: not an FDT blob")
    offset = HEADER_SIZE + ENTRY_SIZE
    total = offset + len(blob)
    header = struct.pack(">8I", MAGIC, total, HEADER_SIZE, ENTRY_SIZE,
                         1, HEADER_SIZE, args.page_size, 0)
    entry = struct.pack(">8I", len(blob), offset, 0, 0, 0, 0, 0, 0)
    with open(args.output, "wb") as out:
        out.write(header)
        out.write(entry)
        out.write(blob)
    print(f"{args.output}: total={total} dtbo={len(blob)} "
          f"id=0 rev=0 page={args.page_size}")


if __name__ == "__main__":
    main()

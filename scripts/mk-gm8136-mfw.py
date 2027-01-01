#!/usr/bin/env python3
"""
Pack and verify Grain Media GM8136S MyBoot MEF and OTA MFW firmware images.

MEF container (flashed at SPI-NOR offset 0x020000):
  64-byte header (magic "MEF\\x7f", entry 0x8000, mach_id 0x1fc8, CRC32 @ 0x3c)
  3 x 16-byte section descriptors @ 0x40:
    0: ATAGS         -> 0x00000100
    1: zImage-dtb    -> 0x00008000
    2: rootfs image  -> 0x02000000

MFW container (OTA wrapper consumed by mtdfirmware / upgradeFirmware):
  64-byte header (magic "MFW\\x7f", board IDs, loader compat 0x00020001, CRC32 @ 0x3c)
  1 x 32-byte flash section descriptor @ 0x40 ("firmware" -> 0x00020000)
  MEF payload @ 0x60
"""

import argparse
import struct
import sys
import zlib

MEF_MAGIC = b"MEF\x7f"
MFW_MAGIC = b"MFW\x7f"

FLASH_FW_OFFSET = 0x00020000
FLASH_FW_MAX_SIZE = 0x00FC0000  # 0x020000..0xfe0000 (keeps param/config intact)
FLASH_ERASE_SIZE = 0x00010000   # 64 KiB SPI-NOR sector

DEFAULT_CMDLINE = "console=ttyS0,115200n8 root=/dev/ram0 rootfstype=squashfs rw init=/init"


def crc32_zero_field(data: bytearray, crc_off: int = 0x3C) -> int:
    saved = bytes(data[crc_off:crc_off + 4])
    data[crc_off:crc_off + 4] = b"\x00\x00\x00\x00"
    crc = zlib.crc32(data) & 0xFFFFFFFF
    data[crc_off:crc_off + 4] = saved
    return crc


def build_atags(ram_size: int, initrd_addr: int, initrd_size: int, cmdline: str) -> bytes:
    tags = bytearray()
    # ATAG_CORE (5 words = 20 bytes)
    tags += struct.pack("<5I", 5, 0x54410001, 0, 0, 0)
    # ATAG_MEM (4 words = 16 bytes)
    tags += struct.pack("<4I", 4, 0x54410002, ram_size, 0)
    # ATAG_INITRD2 (4 words = 16 bytes)
    if initrd_size > 0:
        tags += struct.pack("<4I", 4, 0x54420005, initrd_addr, initrd_size)
    # ATAG_CMDLINE
    if cmdline:
        raw = cmdline.encode("ascii") + b"\x00"
        pad = (-len(raw)) & 3
        raw += b"\x00" * pad
        words = 2 + len(raw) // 4
        tags += struct.pack("<2I", words, 0x54410009) + raw
    # ATAG_NONE (2 words = 8 bytes)
    tags += struct.pack("<2I", 0, 0)
    return bytes(tags)


def build_mef(kernel: bytes, rootfs: bytes, cmdline: str,
              ram_size: int = 0x08000000,
              kernel_addr: int = 0x00008000,
              rootfs_addr: int = 0x02000000,
              mach_id: int = 0x1FC8) -> bytes:
    atags = build_atags(ram_size, rootfs_addr, len(rootfs), cmdline)

    num_secs = 3 if rootfs else 2
    sec_tbl_off = 0x40
    sec_entry_sz = 0x10

    atags_off = sec_tbl_off + num_secs * sec_entry_sz
    kernel_off = atags_off + len(atags)
    rootfs_off = kernel_off + len(kernel)
    total_size = rootfs_off + len(rootfs)

    if total_size > FLASH_FW_MAX_SIZE:
        raise ValueError(
            f"MEF size {total_size} exceeds 15.75 MiB firmware partition ({FLASH_FW_MAX_SIZE})"
        )

    hdr = bytearray(0x40)
    hdr[0x00:0x04] = MEF_MAGIC
    struct.pack_into("<I", hdr, 0x10, 0x00400000)
    struct.pack_into("<I", hdr, 0x14, 0x00010000)
    struct.pack_into("<I", hdr, 0x18, 1)
    struct.pack_into("<I", hdr, 0x1C, kernel_addr)
    struct.pack_into("<I", hdr, 0x24, mach_id)
    struct.pack_into("<I", hdr, 0x28, 0x00000100)
    struct.pack_into("<I", hdr, 0x30, sec_tbl_off)
    struct.pack_into("<HH", hdr, 0x34, sec_entry_sz, num_secs)
    struct.pack_into("<I", hdr, 0x38, total_size)

    secs = bytearray()
    secs += struct.pack("<4I", 1, 0x00000100, atags_off, len(atags))
    secs += struct.pack("<4I", 1, kernel_addr, kernel_off, len(kernel))
    if rootfs:
        secs += struct.pack("<4I", 1, rootfs_addr, rootfs_off, len(rootfs))

    out = bytearray(hdr) + secs + atags + kernel + rootfs
    assert len(out) == total_size
    crc = crc32_zero_field(out, 0x3C)
    struct.pack_into("<I", out, 0x3C, crc)
    return bytes(out)


def build_mfw(mef: bytes,
              vendor_id: int = 0x55AA, device_id: int = 0x8136,
              sub_vendor_id: int = 0x55AA, sub_device_id: int = 0x8136,
              loader_compat: int = 0x00020001,
              flash_off: int = FLASH_FW_OFFSET) -> bytes:
    if mef[:4] != MEF_MAGIC:
        raise ValueError("Payload is not a valid MEF image")

    erase_len = (len(mef) + FLASH_ERASE_SIZE - 1) & ~(FLASH_ERASE_SIZE - 1)
    if flash_off + erase_len > 0x00FE0000:
        raise ValueError(f"Erase end 0x{flash_off + erase_len:x} overlaps param partition 0xfe0000")

    sec_tbl_off = 0x40
    sec_entry_sz = 0x20
    num_secs = 1
    payload_off = sec_tbl_off + num_secs * sec_entry_sz
    total_size = payload_off + len(mef)

    hdr = bytearray(0x40)
    hdr[0x00:0x04] = MFW_MAGIC
    struct.pack_into("<4H", hdr, 0x04, vendor_id, device_id, sub_vendor_id, sub_device_id)
    struct.pack_into("<I", hdr, 0x28, 0)  # flags
    struct.pack_into("<I", hdr, 0x2C, loader_compat)
    struct.pack_into("<I", hdr, 0x30, sec_tbl_off)
    struct.pack_into("<HH", hdr, 0x34, sec_entry_sz, num_secs)
    struct.pack_into("<I", hdr, 0x38, total_size)

    name = b"firmware".ljust(16, b"\x00")
    sec = name + struct.pack("<4I", flash_off, payload_off, len(mef), erase_len)

    out = bytearray(hdr) + sec + mef
    assert len(out) == total_size
    crc = crc32_zero_field(out, 0x3C)
    struct.pack_into("<I", out, 0x3C, crc)
    return bytes(out)


def verify_image(data: bytes, label: str = "image") -> None:
    if len(data) < 0x40:
        raise ValueError(f"{label}: too small ({len(data)} bytes)")
    magic = data[:4]
    if magic == MEF_MAGIC:
        total_size, stored_crc = struct.unpack_from("<2I", data, 0x38)
        sec_off, entry_sz, num_secs = struct.unpack_from("<IHH", data, 0x30)
        if total_size != len(data):
            raise ValueError(f"{label}: MEF size mismatch header={total_size} actual={len(data)}")
        calc_crc = crc32_zero_field(bytearray(data), 0x3C)
        if calc_crc != stored_crc:
            raise ValueError(f"{label}: MEF CRC32 mismatch stored=0x{stored_crc:08x} calc=0x{calc_crc:08x}")
        print(f"OK MEF {label}: {total_size} bytes, {num_secs} sections, crc32=0x{calc_crc:08x}")
        for i in range(num_secs):
            t, addr, foff, sz = struct.unpack_from("<4I", data, sec_off + i * entry_sz)
            print(f"  sec[{i}]: type={t} load=0x{addr:08x} off=0x{foff:08x} size={sz}")
    elif magic == MFW_MAGIC:
        vid, did, svid, sdid = struct.unpack_from("<4H", data, 0x04)
        lcompat, sec_off, entry_sz, num_secs, total_size, stored_crc = struct.unpack_from(
            "<IIHHII", data, 0x2C
        )
        if total_size != len(data):
            raise ValueError(f"{label}: MFW size mismatch header={total_size} actual={len(data)}")
        calc_crc = crc32_zero_field(bytearray(data), 0x3C)
        if calc_crc != stored_crc:
            raise ValueError(f"{label}: MFW CRC32 mismatch stored=0x{stored_crc:08x} calc=0x{calc_crc:08x}")
        print(
            f"OK MFW {label}: {total_size} bytes, ids={vid:04x}:{did:04x}/{svid:04x}:{sdid:04x}, "
            f"loader=0x{lcompat:08x}, crc32=0x{calc_crc:08x}"
        )
        for i in range(num_secs):
            base = sec_off + i * entry_sz
            name = data[base:base + 16].split(b"\x00", 1)[0].decode("ascii", "replace")
            flash_off, file_off, wlen, elen = struct.unpack_from("<4I", data, base + 16)
            print(f"  sec[{i}] '{name}': flash=0x{flash_off:08x} off=0x{file_off:08x} write={wlen} erase={elen}")
            verify_image(data[file_off:file_off + wlen], f"{label}:{name}")
    else:
        raise ValueError(f"{label}: unknown magic {magic!r}")


def main() -> int:
    ap = argparse.ArgumentParser(description="Build/verify GM8136S MEF and MFW firmware images")
    ap.add_argument("--kernel", help="Input zImage-dtb path")
    ap.add_argument("--rootfs", help="Optional input rootfs (squashfs-xz or cpio.gz) path")
    ap.add_argument("--cmdline", default=DEFAULT_CMDLINE, help="Kernel cmdline in ATAG_CMDLINE")
    ap.add_argument("--mef-in", help="Existing MEF file (for MFW wrapping only)")
    ap.add_argument("--mef-out", help="Output MEF file path")
    ap.add_argument("--mfw-out", help="Output MFW file path")
    ap.add_argument("--verify", help="Verify an existing MEF or MFW file")
    args = ap.parse_args()

    if args.verify:
        verify_image(open(args.verify, "rb").read(), args.verify)
        return 0

    if args.mef_in:
        mef = open(args.mef_in, "rb").read()
    elif args.kernel:
        kernel = open(args.kernel, "rb").read()
        rootfs = open(args.rootfs, "rb").read() if args.rootfs else b""
        mef = build_mef(kernel, rootfs, args.cmdline)
    else:
        ap.error("Provide --kernel, --mef-in, or --verify")

    if args.mef_out:
        with open(args.mef_out, "wb") as f:
            f.write(mef)
        verify_image(mef, args.mef_out)

    if args.mfw_out:
        mfw = build_mfw(mef)
        with open(args.mfw_out, "wb") as f:
            f.write(mfw)
        verify_image(mfw, args.mfw_out)

    return 0


if __name__ == "__main__":
    sys.exit(main())

#!/usr/bin/env python3
"""Pad+checksum the RP2040 boot2 block and wrap boot2+app into a UF2.

Usage:
    python tools/make_uf2.py <boot2.bin> <app.bin> <out.uf2> [<flash.bin>]

The boot2 checksum replicates pico-sdk's pad_checksum exactly:
bit-reverse every byte, CRC-32 with seed 0 (inverted in/out per the
script), bit-reverse the 32-bit result, append little-endian.
UF2 family ID for RP2040 is 0xE48BFF56; base address 0x10000000.
"""
import binascii
import struct
import sys


def bitrev(x, width):
    return int("{:0{w}b}".format(x, w=width)[::-1], 2)


def boot2_padded_checksum(data: bytes) -> bytes:
    if len(data) > 252:
        sys.exit(f"boot2 too large: {len(data)} bytes (max 252 before checksum)")
    padded = data + bytes(252 - len(data))
    transformed = bytes(bitrev(b, 8) for b in padded)
    crc = binascii.crc32(transformed, 0xFFFFFFFF) ^ 0xFFFFFFFF
    checksum = bitrev(crc & 0xFFFFFFFF, 32)
    return padded + struct.pack("<L", checksum)


def make_uf2(image: bytes, base_addr: int) -> bytes:
    payload = 256
    num_blocks = (len(image) + payload - 1) // payload
    out = bytearray()
    for block_no in range(num_blocks):
        chunk = image[block_no * payload:(block_no + 1) * payload]
        block = bytearray(512)
        struct.pack_into(
            "<8I", block, 0,
            0x0A324655,          # magic start 0 "UF2\n"
            0x9E5D5157,          # magic start 1
            0x00002000,          # flags: family ID present
            base_addr + block_no * payload,
            len(chunk),
            block_no,
            num_blocks,
            0xE48BFF56,          # family ID: RP2040
        )
        block[32:32 + len(chunk)] = chunk
        struct.pack_into("<I", block, 508, 0x0AB16F30)  # magic end
        out += block
    return bytes(out)


def main():
    if len(sys.argv) < 4:
        sys.exit(__doc__)
    boot2_bin, app_bin, out_uf2 = sys.argv[1], sys.argv[2], sys.argv[3]
    flash_bin = sys.argv[4] if len(sys.argv) > 4 else None

    with open(boot2_bin, "rb") as f:
        boot2 = f.read()
    with open(app_bin, "rb") as f:
        app = f.read()

    image = boot2_padded_checksum(boot2) + app
    with open(out_uf2, "wb") as f:
        f.write(make_uf2(image, 0x10000000))
    if flash_bin:
        with open(flash_bin, "wb") as f:
            f.write(image)
    print(f"[uf2] {out_uf2}: boot2 {len(boot2)}B (+checksum) + app {len(app)}B "
          f"-> {len(image)}B flash image")


if __name__ == "__main__":
    main()

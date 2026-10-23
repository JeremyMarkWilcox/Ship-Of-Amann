#!/usr/bin/env python3
"""check_rom.py <rom file> [<destination>]

Check that a ROM file is Aidyn Chronicles: The First Mage, USA, Rev 1 (v1.1), the only version this
project rebuilds, and with a destination write it there in .z64 (big-endian) byte order.
Checked, in this order, each with its own message: file size, byte order (.z64, .v64 and .n64 files
are all accepted; the copy is always .z64), the game code and country in the header, the revision
byte, the header's CRC words, and the SHA-1 and MD5 of the whole file. Exit code 1 if anything is off.
"""
import hashlib, os, sys

SIZE = 32 * 1024 * 1024
CODE = b"NAYE"            # N = cartridge, AY = Aidyn Chronicles, E = USA
REVISION = 1              # Rev 1 (v1.1)
CRC = bytes.fromhex("112051d268bef8ac")
SHA1 = "f80e135e7e962308f51bb9f7600b25213549c688"
MD5 = "e8cddf0c52b72453d52da385322dfe15"
TITLE = b"AIDYN_CHRONICLES"

def fail(msg):
    print("ROM check failed:", msg)
    sys.exit(1)

def main():
    if len(sys.argv) not in (2, 3):
        print(__doc__); sys.exit(2)
    path = sys.argv[1]
    try:
        data = open(path, "rb").read()
    except OSError as e:
        fail(f"cannot read {path}: {e}")
    if len(data) != SIZE:
        fail(f"{path} is {len(data)} bytes; the cartridge is exactly {SIZE} bytes (32 MiB). "
             "Is this a complete dump, or a different game?")
    magic = data[:4]
    if magic == b"\x80\x37\x12\x40":
        order = "z64"
    elif magic == b"\x37\x80\x40\x12":
        order = "v64 (byte-swapped)"
        data = bytes(b for i in range(0, len(data), 2) for b in (data[i + 1], data[i]))
    elif magic == b"\x40\x12\x37\x80":
        order = "n64 (little-endian)"
        data = bytes(b for i in range(0, len(data), 4) for b in (data[i + 3], data[i + 2], data[i + 1], data[i]))
    else:
        fail(f"{path} does not start with an N64 ROM header (first bytes {magic.hex()}); not a .z64/.v64/.n64 file")
    code = data[0x3B:0x3F]
    title = data[0x20:0x34].rstrip(b" ")
    if code[:3] != CODE[:3] and title != TITLE:
        fail(f"not Aidyn Chronicles: game code {code!r}, title {title!r}")
    if code[3:4] != b"E":
        region = {b"P": "Europe", b"J": "Japan", b"D": "Germany", b"F": "France", b"E": "USA"}.get(code[3:4], repr(code[3:4]))
        fail(f"this is the {region} version (game code {code.decode('latin-1')}); only the USA Rev 1 ROM (code NAYE) is supported")
    rev = data[0x3F]
    if rev != REVISION:
        fail(f"this is USA revision {rev} (v1.{rev}); only Rev 1 (v1.1, header version byte 1) is supported")
    if data[0x10:0x18] != CRC:
        fail(f"header CRC words are {data[0x10:0x18].hex()}, expected {CRC.hex()}: a modified or bad dump")
    sha1 = hashlib.sha1(data).hexdigest()
    md5 = hashlib.md5(data).hexdigest()
    if sha1 != SHA1 or md5 != MD5:
        fail(f"checksums differ: SHA-1 {sha1} (expected {SHA1}), MD5 {md5} (expected {MD5}): a modified or bad dump")
    print(f"   ok: Aidyn Chronicles USA Rev 1, {order}, SHA-1 {sha1}")
    if len(sys.argv) == 3:
        dest = sys.argv[2]
        if os.path.exists(dest) and open(dest, "rb").read() == data:
            print(f"   {dest} already in place")
        else:
            os.makedirs(os.path.dirname(os.path.abspath(dest)), exist_ok=True)
            with open(dest, "wb") as f:
                f.write(data)
            print(f"   written to {dest}" + (" (converted to .z64 byte order)" if order != "z64" else ""))

main()

"""Write the CRC-32 (zlib) of a firmware image into its last word, which the linker reserves
(.crc section, 0xFFFFFFFF). The safety MCU recomputes it at boot with its CRC unit and latches
FAULT on mismatch."""
import struct, sys, zlib

path = sys.argv[1]
img = bytearray(open(path, "rb").read())
if len(img) % 4 or img[-4:] != b"\xff\xff\xff\xff":
    sys.exit("patch_crc: image does not end with the reserved CRC word")
crc = zlib.crc32(bytes(img[:-4])) & 0xFFFFFFFF
img[-4:] = struct.pack("<I", crc)
open(path, "wb").write(img)
print(f"patch_crc: {path} {len(img)} bytes, crc32 0x{crc:08x}")

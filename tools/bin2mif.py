#!/usr/bin/env python3
"""Convert bare-metal RV32I firmware.bin into 32KB firmware.mif + 16KB firmware_hi.mif (48 KB total)."""
import sys, struct, os

if len(sys.argv) != 3:
    sys.exit("usage: bin2mif.py <in.bin> <out_lo.mif>")

data = open(sys.argv[1], "rb").read()
if len(data) > 49152:
    sys.exit(f"ERROR: firmware.bin is {len(data)} bytes (exceeds 49152-byte 48KB BRAM!)")

if len(data) % 4:
    data += b"\x00" * (4 - (len(data) % 4))

def write_mif(path, chunk, depth):
    words = struct.unpack(f"<{len(chunk)//4}I", chunk) if chunk else ()
    with open(path, "w") as f:
        f.write(f"-- openfpga-PowderToy RV32I Firmware MIF ({depth} x 32-bit)\n")
        f.write(f"DEPTH = {depth};\nWIDTH = 32;\nADDRESS_RADIX = HEX;\nDATA_RADIX = HEX;\n\nCONTENT\nBEGIN\n")
        for i, w in enumerate(words):
            f.write(f"  {i:04X} : {w:08X};\n")
        if len(words) < depth:
            f.write(f"  [{len(words):04X}..{depth-1:04X}] : 00000000;\n")
        f.write("END;\n")

lo_path = sys.argv[2]
hi_path = os.path.join(os.path.dirname(lo_path), "firmware_hi.mif")
write_mif(lo_path, data[:32768], 8192)
write_mif(hi_path, data[32768:], 4096)
print(f"Wrote {lo_path} + {hi_path} ({len(data)} / 49152 bytes, {len(data)*100//49152}% full)")

"""disk.py boot.bin program.bin out.adf: puts the boot block and the program on an 880 KB Amiga disk."""
import struct, sys
boot, prog = (open(f, "rb").read() for f in sys.argv[1:3])
assert len(boot) <= 1024
boot = bytearray(boot.ljust(1024, b"\0")); s = 0
for w in struct.unpack(">256I", boot):
    s += w
    if s > 0xFFFFFFFF: s -= 0xFFFFFFFF
struct.pack_into(">I", boot, 4, s ^ 0xFFFFFFFF)
open(sys.argv[3], "wb").write((bytes(boot) + prog).ljust(901120, b"\0"))

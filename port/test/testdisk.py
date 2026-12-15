"""Writes a tiny disk of our own (no Vyper code) that exercises the player: processor, drawing, text, keys and sound.

It draws colour bars, a computed noise strip and a line of text, plays a 440 Hz-ish tone, waits for a key, then draws a box."""
import struct, sys
code = bytearray(); fix = []
def b(*v): code.extend(v)
def w(v): code.extend(struct.pack("<H", v & 0xFFFF))
def addr(op, name): b(op); fix.append((len(code), name)); w(0)          # mov r16, offset name
def rects(name, n): b(0xB4, 9, 0xB9); w(n); b(0x31, 0xF6, 0x31, 0xFF); addr(0xBB, name); b(0xCD, 0xEF)
b(0x8C, 0xC8, 0x8E, 0xD8, 0x8E, 0xC0)                                    # ds = es = cs
b(0xB8); w(0x0002); b(0xCD, 0xEF)                                        # 320x200, 16 colours
b(0xB8); w(0x0A01); b(0xB9); w(16); b(0x31, 0xD2); addr(0xBB, "palette"); b(0xCD, 0xEF)
rects("bars", 16)
# noise: 4,000 bytes from x = x * 25173 + 13849, written straight to the screen
b(0x06, 0xB8); w(0xB800); b(0x8E, 0xC0, 0xBF); w(160 * 150); b(0xB9); w(4000); b(0xB8); w(1984)
top = len(code)
b(0xBB); w(25173); b(0xF7, 0xE3, 0x05); w(13849); b(0x26, 0x88, 0x25, 0x47, 0xE2); b((top - len(code) - 1) & 255); b(0x07)
b(0xB4, 2, 0xB7, 0, 0xBA); w(0x0A0C); b(0xCD, 0x10)                      # cursor: row 10, column 12
addr(0xBE, "text"); t = len(code)
b(0xAC, 0x08, 0xC0, 0x74, 0x08, 0xB4, 0x0E, 0xBB); w(15); b(0xCD, 0x10, 0xEB); b((t - len(code) - 1) & 255)
b(0xB4, 0x24, 0xBB); w(1); b(0xCD, 0xEE)                                 # sound mode 1
b(0xB4, 0x25, 0xBB); w(0xFFFF); addr(0xBE, "tone"); b(0xCD, 0xEE)
b(0xB4, 0, 0xCD, 0x16)                                                   # wait for a key
rects("box", 1)
b(0xEB, 0xFE)
data = {}
def put(name, v): data[name] = len(code); code.extend(v)
put("palette", b"".join(struct.pack("<H", (i << 12) | ((i * 37) & 0x1FF)) for i in range(16)))
put("bars", b"".join(struct.pack("<5h", i * 0x1111 - (0x10000 if i > 7 else 0), i * 20, 0, 20, 140) for i in range(16)))
put("text", b"PLAYER TEST 123\0")
tone = bytearray(26); tone[2:4] = struct.pack("<H", 2932); tone[10] = 200   # voice 1: 2932 / (1620/243.1) Hz, volume 200
put("tone", tone)
put("box", struct.pack("<5h", -1, 100, 40, 120, 30))
for at, name in fix: code[at:at + 2] = struct.pack("<H", data[name])
assert len(code) <= 512
open(sys.argv[1], "wb").write(bytes(code).ljust(166400, b"\0"))

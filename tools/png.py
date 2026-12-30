"""Tiny dependency-free PNG writer + Mindset palette helper."""
import zlib, struct


def rgb(w):
    """Mindset palette word -> (r,g,b) of the 9-bit TV colour."""
    x = lambda c: (c << 5) | (c << 2) | (c >> 1)
    return x(w & 7), x(w >> 3 & 7), x(w >> 6 & 7)


def rgbi(w):
    """Mindset palette word -> colour seen on a TTL RGBI monitor."""
    i, r, g, b = w >> 15 & 1, w >> 14 & 1, w >> 13 & 1, w >> 12 & 1
    f = lambda c: 170 * c + 85 * i
    return f(r), f(g), f(b)


def write(path, w, h, rows, pal, scale=1, trans=None):
    """rows: list of h lists of w palette indices."""
    def ch(t, d):
        return struct.pack(">I", len(d)) + t + d + struct.pack(">I", zlib.crc32(t + d))
    raw = bytearray()
    for r in rows:
        line = bytearray()
        for p in r: line += bytes([p]) * scale
        for _ in range(scale): raw += b"\0" + line
    out = b"\x89PNG\r\n\x1a\n" + ch(b"IHDR", struct.pack(">IIBBBBB", w * scale, h * scale, 8, 3, 0, 0, 0))
    out += ch(b"PLTE", b"".join(bytes(c) for c in pal))
    if trans is not None:
        out += ch(b"tRNS", bytes(0 if i == trans else 255 for i in range(len(pal))))
    out += ch(b"IDAT", zlib.compress(bytes(raw), 9)) + ch(b"IEND", b"")
    open(path, "wb").write(out)


def write_rgb(path, w, rows, tall=1):
    """rows: bytes of r, g, b; each row is written `tall` times."""
    ch = lambda t, d: struct.pack(">I", len(d)) + t + d + struct.pack(">I", zlib.crc32(t + d))
    raw = b"".join((b"\0" + r) * tall for r in rows)
    open(path, "wb").write(b"\x89PNG\r\n\x1a\n" + ch(b"IHDR", struct.pack(">IIBBBBB", w, len(rows) * tall, 8, 2, 0, 0, 0)) + ch(b"IDAT", zlib.compress(raw, 9)) + ch(b"IEND", b""))


def unpack(data, ofs, stride, w, h, bpp):
    n = 8 // bpp; m = (1 << bpp) - 1
    return [[data[ofs + y * stride + x // n] >> (8 - bpp - (x % n) * bpp) & m
             for x in range(w)] for y in range(h)]

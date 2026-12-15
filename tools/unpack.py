"""Split vyper.img into its load modules and undo the sector-12 XOR protection."""
import sys, os, struct
ROOT = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))
SEC = 512


def lba(t, s):
    """Track 0 holds sectors 1-9 plus the odd 'sector 12' (stored 10th)."""
    if t == 0:
        return 9 if s == 12 else s - 1
    return t * 9 + s


def span(d, t0, s0, t1, s1):
    return d[lba(t0, s0) * SEC:(lba(t1, s1) + 1) * SEC]


def crypt(game, key):
    """XOR is its own inverse. 20 passes of 128 words at 0110:31F0."""
    g = bytearray(game)
    k = struct.unpack("<128H", key[:256])
    for p in range(20):
        for i in range(128):
            o = 0x31F0 + p * 256 + i * 2
            v = struct.unpack_from("<H", g, o)[0] ^ k[0] ^ k[i]
            struct.pack_into("<H", g, o, v)
    return bytes(g)


def modules(d):
    key = span(d, 0, 12, 0, 12)
    raw = span(d, 8, 1, 34, 9)
    return dict(boot=d[:512], title=span(d, 0, 2, 0, 9), key=key,
                picture=span(d, 1, 1, 7, 2), loader=span(d, 7, 3, 7, 5),
                game_raw=raw, game=crypt(raw, key))


if __name__ == "__main__":
    d = open(os.path.join(ROOT, "vyper.img"), "rb").read()
    for n, b in modules(d).items():
        open(os.path.join(ROOT, "build", n + ".bin"), "wb").write(b)
        print("%-9s %6d bytes" % (n, len(b)))

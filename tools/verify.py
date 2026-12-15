"""Assemble src/*.s, rebuild the disk image and compare it with vyper.img."""
import os, sys
sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
from asm import assemble
import unpack
ROOT = unpack.ROOT; L = unpack.lba


def build():
    b = {n: assemble("src/%s.s" % n, ROOT) for n in ("boot", "title", "loader", "game")}
    key = open(os.path.join(ROOT, "src/key_sector.bin"), "rb").read()
    pic = open(os.path.join(ROOT, "src/title_picture.rle"), "rb").read()
    img = bytearray(b"\xF6" * 166400)
    def put(t, s, d): img[L(t, s) * 512:L(t, s) * 512 + len(d)] = d
    put(0, 1, b["boot"]); put(0, 2, b["title"]); put(0, 12, key)
    put(1, 1, pic); put(7, 3, b["loader"]); put(8, 1, unpack.crypt(b["game"], key))
    put(35, 1, open(os.path.join(ROOT, "src/unused_track35.bin"), "rb").read())
    return bytes(img), b


if __name__ == "__main__":
    img, b = build(); ref = open(os.path.join(ROOT, "vyper.img"), "rb").read()
    open(os.path.join(ROOT, "build/vyper_rebuilt.img"), "wb").write(img)
    mods = unpack.modules(ref)
    for n, x in b.items():
        print("%-7s %6d bytes  %s" % (n, len(x), "identical" if x == mods[n] else "DIFFERENT at 0x%x" % next(
            (i for i in range(min(len(x), len(mods[n]))) if x[i] != mods[n][i]), min(len(x), len(mods[n])))))
    if img == ref: print("vyper_rebuilt.img is byte-identical to vyper.img")
    else:
        bad = sorted({i // 512 for i in range(len(ref)) if img[i] != ref[i]})
        print("image differs in sectors", bad); sys.exit(1)

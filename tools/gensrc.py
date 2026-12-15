"""Generate src/*.s (reassemblable, named, commented) from the disk modules."""
import os, re, struct, sys
sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
from dis186 import decode, fmt, Bad
from asm import assemble
import symbols, unpack
ROOT = unpack.ROOT
DB, XB = 0x9180, 0x17E30               # image offsets of the two data segments
DSEG, XSEG = 0x0A28, 0x18F3

INTS = {
 0xEF: {0: "SET SCREEN MODE", 1: "GET SCREEN MODE", 2: "SET TRANSFER MODE (bh: 1 transparent, bl: 0 copy 3 xor)",
        4: "SET DESTINATION BUFFER es:bx, cx bytes x dx lines", 8: "BLT COPY (sprites)",
        9: "BLT COPY WORD (filled rectangles)", 0x0A: "SET PALETTE", 0x0D: "BLT POLYLINE",
        0x0E: "GET BUFFER INFO", 0x0F: "SET DISPLAY INTERRUPT", 0x11: "SWITCH ACTIVE BUFFER",
        0x14: "SET CLIP RECTANGLE x si..di, y cx..dx", 0x15: "GET CLIP RECTANGLE",
        0x16: "SET COLLISION/CLIP/DONE", 0x19: "BLT POLYGON", 0x1A: "BLT FILLED ELLIPSES", 0x1E: "FILL BUFFER"},
 0xEE: {2: "SET DISPLAY DEVICE", 3: "SET SCREEN POSITION", 6: "SET SYNC FEATURES", 7: "SET DISPLAY INT LINE",
        0x1F: "READ JOYSTICK", 0x24: "SET SOUND MODE", 0x25: "SET SOUND REGISTERS"},
 0x10: {2: "set cursor", 0x0A: "write character", 0x0E: "write teletype"},
 0x13: {0: "disk reset", 2: "disk read", 3: "disk write"},
 0x16: {0: "read key", 1: "key ready?"}, 0x21: {9: "DOS print string", 0x4C: "DOS exit"}}


def trace(d, entries, limit):
    code, xr, todo = {}, {}, list(entries)
    while todo:
        o = todo.pop()
        while o not in code and o < limit:
            i = decode(d, o); code[o] = i
            if i.target is not None:
                xr.setdefault(i.target, set()).add(i.flow); todo.append(i.target)
            if i.flow in ("jmp", "jmpf", "ret", "jmpi"): break
            o += i.len
    return code, xr


def check(pairs):
    """Which (text, bytes) pairs does clang encode exactly as given?"""
    t = ".intel_syntax noprefix\n.code16\n.include \"src/masm.inc\"\n.text\n"
    t += "".join(".org %d,0xf1\n%s\n" % (n * 16, x) for n, (x, _) in enumerate(pairs))
    t += ".org %d,0xf1\n" % (len(pairs) * 16)
    p = os.path.join(ROOT, "build", "t.s"); open(p, "w").write(t)
    b = assemble(p, ROOT)
    return [b[n * 16:n * 16 + 16] == r + b"\xf1" * (16 - len(r)) for n, (_, r) in enumerate(pairs)]


def respell(i, t):
    """Spelling (from masm.inc) that keeps MASM's encoding."""
    a, _, b = t.partition(" ")
    if i.rev: return a + ".r " + b
    if t == "ret": return "retn"
    if t == "retf": return "retfar"
    if a == "xchg": return "xchg " + ", ".join(reversed(b.split(", ")))
    m = re.match(r"word ptr \[(0x[0-9a-f]{4}|[a-z_]\w+)\], (.*)", b)
    if a not in "add or adc sbb and sub xor cmp".split() or "[" in b and not m:
        # no readable spelling keeps the encoding: give the bytes
        return ".byte " + ",".join("0x%02x" % x for x in i.raw) + "   # " + t
    if m: return a + ".mw %s, %s" % m.groups()
    return a + ".w " + b


class Module:
    def __init__(s, data, entries, limit, names=None, dmap=None):
        s.d = data; s.code, s.xr = trace(data, entries, limit)
        s.names = names or {}
        s.dmap = dmap or (lambda i, k: None)
        P = {}
        for i in s.code.values():
            if i.target is None and not i.far: P.setdefault((fmt(i), i.raw), i)
        L = list(P); ok = check(L)
        s.how = {}
        for (t, r), o in zip(L, ok): s.how[r] = o
        bad = [(respell(P[p], p[0]), p[1]) for p, o in zip(L, ok) if not o]
        assert all(check(bad)), "unencodable instruction"

    def label(s, a):
        n = s.names.get(a)
        return n[0] if n else "L%04x" % a

    def lines(s, lo, hi, dead="unreached"):
        out = []; o = lo; ks = sorted(s.code); ah = None
        pos = {k: n for n, k in enumerate(ks)}
        while o < hi:
            n = s.names.get(o)
            if n:
                if n[1] or o in s.xr and "call" in s.xr[o] or len(out) == 0:
                    out += ["", "# " + "-" * 70]
                    for l in (n[1] or "").splitlines(): out.append("# " + l)
                else: out.append("")
            if n or o in s.xr: out.append(s.label(o) + ":")
            if o in s.xr and "call" in s.xr[o] or o in s.xr and len(s.xr[o]) > 0: ah = ah if not n else None
            if o not in s.code:
                e = o
                while e < hi and e not in s.code and (e == o or e not in s.names): e += 1
                b = s.d[o:e]
                if not any(b): out.append("        .zero   %d" % len(b))
                else:
                    for k in range(0, len(b), 16):
                        out.append("        .byte   " + ", ".join("0x%02x" % x for x in b[k:k + 16]))
                o = e; continue
            i = s.code[o]
            if i.far: t = "ljmp16  0x%04x, 0x%04x" % i.far; assert i.mn == "ljmp"
            elif i.target is not None:
                t = i.mn.replace("call", "calln") + " " + s.label(i.target)
                if i.mn == "jmp" and i.raw[0] == 0xE9 and -128 <= i.target - (o + 2) <= 128:
                    t = "jmp.n " + s.label(i.target)
            else:
                f = fmt(i)
                if not s.how[i.raw]: f = respell(i, f)
                m = s.dmap(i, o)
                if m: f = f.replace("0x%04x" % i.mem, m)
                t = f
            c = ""
            mm = re.match(r"mov ah, (\w+)$", t) or re.match(r"mov ax, 0x(\w+)\w\w$", t)
            if t.startswith("mov ah, "):
                try: ah = int(t[8:], 0)
                except ValueError: ah = None
            elif re.match(r"mov ax, 0x[0-9a-f]{3,4}$", t): ah = int(t[8:], 16) >> 8
            elif t.startswith(("mov ax", "call", "add ax")): ah = None
            if i.mn == "int":
                v = int(i.ops[0], 16)
                c = INTS.get(v, {}).get(ah, "") if ah is not None else ""
                if v == 0x10 or v == 0x16 or v == 0xEE or v == 0xEF: pass
            a, _, b = t.partition(" ")
            l = "        %-7s %s" % (a, b.strip())
            if c: l = "%-47s # %s" % (l, c)
            out.append(l.rstrip())
            if i.flow in ("jmp", "jmpf", "ret") and o + i.len not in s.names: out.append("")
            o += i.len
        return out


def hexrows(b, w=16):
    return ["        .byte   " + ",".join("0x%02x" % x for x in b[k:k + w]) for k in range(0, len(b), w)]


def data_lines(d, base, end, syms, seg, ptr):
    """Data segment as labelled words/bytes; BLT blocks get symbolic pointers."""
    out = []; tag = {DSEG: "DSEG", XSEG: "XSEG"}[seg]
    ad = sorted(a for a in syms if base + a < end) + [end - base]
    if ad[0] != 0: ad.insert(0, 0)
    for a, b in zip(ad, ad[1:]):
        if a in syms:
            n, c = syms[a]
            out.append("%-23s = . - %s%s" % (n, tag, ("         # %04x  %s" % (a, c)).rstrip()))
        o = a
        while o < b:
            q = d[base + o:base + b]
            z = len(q) - len(q.lstrip(b"\0"))
            if z >= 12 or z == len(q):
                w = struct.unpack("<10H", q[:20]) if len(q) >= 20 else None
                out.append("        .zero   %d" % z); o += z; continue
            if len(q) >= 20:
                w = struct.unpack("<10H", q[:20])
                if w[1] in (DSEG, XSEG) and 0 < w[2] <= 160 and w[2] % 2 == 0 and w[7] < 640 and w[8] < 200:
                    sn = ptr(w[1], w[0])
                    out.append("        .word   %s, %s, %d, %d,%d, %d,%d, %d,%d, 0x%04x" %
                               ((sn, "DATA_SEG" if w[1] == DSEG else "AUX_SEG") + w[2:]))
                    o += 20; continue
            n = min(16, b - o)
            # stop the row where a long zero run starts
            k = q[:n].find(b"\0" * 12)
            if k > 0: n = k
            out += hexrows(q[:n]); o += n
    return out


HEAD = """# %s
#
# VYPER for the Mindset (Synapse Software, 1984; Daniel Browning, Kelly Jones).
# Reconstructed from the disk image by tools/gensrc.py; names and comments are
# not original.  Rebuild with "make"; the result is byte-identical.
        .intel_syntax noprefix
        .code16
        .include "src/masm.inc"
        .text
"""


def aux_lea(k, a):
    """Does the lea at code offset k address the second data segment?"""
    if a == 0x3938: return 0x1FCD <= k < 0x2065
    if a == 0x293C or 0x4428 <= a < 0x4640 and a != 0x44BE: return False
    if a in (0, 0x60): return 0x3A00 < k < 0x3B00 or 0x6F00 < k < 0x7200
    return a in symbols.X or a in AUX_EXTRA


AUX_EXTRA = {0x3110, 0x3200, 0x32C8, 0x3368, 0x33F0, 0x3454, 0x3490, 0x34CC, 0x34E8,
             0x4690, 0x46D0, 0x4710, 0x4750, 0x4790, 0x47CE, 0x47DE, 0x481E, 0x485E, 0x486E, 0x487E,
             0x488E, 0x489E, 0x48AE, 0x48BE, 0x48CE, 0x48DE, 0x48EE, 0x48FE, 0x490E, 0x491E,
             0x4B0E, 0x4CA6, 0x4DD2, 0x4E9A, 0x4F0A, 0x4F5A, 0x4F7E, 0x4FAE, 0x4FDE, 0x4FF6, 0x4FFE, 0x5002, 0x5008}


def gen_game(g):
    D, X = dict(symbols.D), dict(symbols.X)
    for a in AUX_EXTRA: X.setdefault(a, ("x_%04x" % a, ""))
    # every directly addressed location gets a name
    def ref(i, k):
        if i.mem is None: return None
        a = i.mem; t = fmt(i)
        if i.raw[0] == 0x8D:
            if a == 0x448E and 0x31E0 < k < 0x31F0: return "divide_error_ofs"
            if a == 0x294D: return "display_isr_ofs"
            if aux_lea(k, a): return X[a][0]
        elif "[0x" not in t and a not in (0x326, 0x3F0, 0x3F4, 0x3F8): return None
        elif i.memseg != "ds": return None
        if a not in D: D[a] = ("d_%04x" % a, "")
        return D[a][0]
    m = Module(g, [4, 0x294D, 0x448E], 0x9180, symbols.C, ref)
    for k in sorted(m.code): ref(m.code[k], k)

    def ptr(seg, a):
        T = D if seg == DSEG else X
        if a in T: return T[a][0]
        return "0x%04x" % a
    import textwrap
    out = [HEAD % "game.s - the main program, loaded at 0110:0000 by loader.s",
           "DATA_SEG = 0x0a28           # = 0110h + (DSEG - CODE) / 16",
           "AUX_SEG  = 0x18f3           # = 0110h + (XSEG - CODE) / 16", "divide_error_ofs = divide_error_isr - CODE", "display_isr_ofs  = display_isr - CODE", "", "CODE:"]
    body = m.lines(0, 0x9037)
    out += body
    out += ["", "        .include \"src/game_data.inc\""]
    open(os.path.join(ROOT, "src/game.s"), "w").write("\n".join(out) + "\n")
    dl = ["# game_data.inc - data segments of game.s",
          "# 'name = . - DSEG' defines name as an offset in the data segment.", ""]
    dl += ["        .byte   " + ",".join("0x%02x" % x for x in g[0x9037:0x9040]) if any(g[0x9037:0x9040]) else "        .zero   %d" % (0x9040 - 0x9037)]
    k = 0x9040
    z = g[k:DB]
    dl += ["        .zero   %d" % len(z)] if not any(z) else hexrows(z)
    dl += ["", "DSEG:"] + data_lines(g, DB, XB, D, DSEG, ptr)
    dl += ["", "XSEG:"] + data_lines(g, XB, len(g), X, XSEG, ptr)
    open(os.path.join(ROOT, "src/game_data.inc"), "w").write("\n".join(dl) + "\n")
    return m, D, X


def gen_small(name, data, entries, limit, names, notes, dbase, dnames):
    def ref(i, k):
        if i.mem is None or "[0x" not in fmt(i) or i.memseg != "ds": return None
        a = i.mem
        if not 0 <= dbase + a < len(data): return None
        if a not in dnames: dnames[a] = ("v_%04x" % a, "")
        return dnames[a][0]
    m = Module(data, entries, limit, names, ref)
    for k in sorted(m.code): ref(m.code[k], k)
    out = [HEAD % notes]
    out += m.lines(0, limit)
    out += ["", "# data (ds:0000 = file offset 0x%x)" % dbase, "VARS = . %s 0x%x" % ("-" if limit >= dbase else "+", abs(limit - dbase))]
    ad = sorted(a for a in dnames if dbase + a >= limit); cur = limit
    for a in ad + [None]:
        e = dbase + a if a is not None else len(data)
        q = data[cur:e]
        while q:
            z = len(q) - len(q.lstrip(b"\0"))
            if z >= 8 or z == len(q): out.append("        .zero   %d" % z); q = q[z:]; continue
            k = q[:16].find(b"\0" * 8); n = k if k > 0 else 16
            out += hexrows(q[:n]); q = q[n:]
        cur = e
        if a is not None:
            out.append("%-23s = . - VARS%s" % (dnames[a][0], ("         # " + dnames[a][1]) if dnames[a][1] else ""))
    # names that point back into code (overlapping the table) need plain values
    for a in sorted(dnames):
        if dbase + a < limit: out.append("%-23s = 0x%x" % (dnames[a][0], a))
    open(os.path.join(ROOT, "src/%s.s" % name), "w").write("\n".join(out) + "\n")


if __name__ == "__main__":
    mods = unpack.modules(open(os.path.join(ROOT, "vyper.img"), "rb").read())
    os.makedirs(os.path.join(ROOT, "src"), exist_ok=True)
    gen_small("boot", mods["boot"], [4], 0x8F, {0: ("boot", "Read track 0 sectors 2-8 to 0054:0000, print a 5-letter banner, jump there."),
              0xC: ("read_next", None), 0x14: ("retry", None), 0x64: ("print_banner", None)},
              "boot.s - boot sector (track 0, sector 1), runs at 07C0:0000",
              0xF0, {2: ("banner", "only the first 5 letters are shown"), 0x15: ("dest_ofs", ""), 0x17: ("cur_track", ""), 0x18: ("cur_sector", ""),
                     0x19: ("last_track", ""), 0x1A: ("last_sector", "")})
    gen_small("title", mods["title"], [4, 0x5CE, 0x717], 0x7AD,
              {0: ("title", "Title screen: credits, picture (320x200, 16 colours), theme music."),
               0x5A: ("print_credits", None), 0x8A: ("read_picture", "Read track 1 sector 1 .. track 7 sector 2 to 0400:0000."),
               0xDE: ("unpack_picture", "Run-length coded: pairs of (value, count), 32000 bytes in all."),
               0x5CE: ("music_tick", "Three voices; each pattern is 96 bytes: 3 voices x 8 notes x {pitch, ticks}."),
               0x6F0: ("music_start", None), 0x717: ("music_wait", "The tempo is this delay loop, which also polls the keyboard."),
               0x73D: ("key_pressed", "Silence, load the game loader over 0054:0000 and run it."),
               0x7A8: ("run_loader", None)},
              "title.s - second stage (track 0, sectors 2-9), runs at 0054:0000", 0x850,
              {2: ("title_palette", "16 colours + border"), 0x24: ("credits", "{col,row,text,C7h}... FFh"), 0x87: ("is_monitor", ""),
               0x8E: ("screen_seg", ""), 0x90: ("bytes_out", ""), 0x9A: ("pic_track", ""), 0x9B: ("pic_sector", ""), 0x9C: ("pic_last_track", ""),
               0x9D: ("pic_last_sector", ""), 0x9E: ("pic_dest", ""), 0xA0: ("ldr_track", ""), 0xA1: ("ldr_last_track", ""), 0xA2: ("ldr_sector", ""),
               0xA3: ("ldr_last_sector", ""), 0xA4: ("ldr_dest", ""), 0xAE: ("voice1_ofs", ""), 0xB0: ("voice1_left", ""), 0xB2: ("voice2_ofs", ""),
               0xB4: ("voice2_left", ""), 0xB6: ("voice3_ofs", ""), 0xB8: ("voice3_left", ""), 0xBA: ("pattern_ofs", "")})
    gen_small("loader", mods["loader"], [4], 0x152,
              {0: ("loader", "Read track 8 sector 1 .. track 34 sector 9 to 0110:0000 and decrypt."),
               0x1C: ("read_sector", None), 0x46: ("disk_error", None), 0xCE: ("load_key", """Copy protection: read the odd sector 12 of track 0, which a normal disk copy
would miss, into the buffer named by the first 4 bytes of the game."""),
               0xF8: ("decrypt", "5 KB at 0110:31F0 is XORed with key[0] ^ key[n], 128 words x 20."),
               0x13C: ("run_game", None)},
              "loader.s - third stage (track 7, sectors 3-5), runs at 0054:0000", 0x1B0,
              {2: ("new_segment", ""), 4: ("key_seg", ""), 6: ("key_word0", ""), 8: ("retries", ""), 0xA: ("cur_track", ""), 0xB: ("last_track", ""),
               0xC: ("cur_sector", ""), 0xD: ("last_sector", ""), 0xE: ("dest_seg", ""), 0x10: ("dest_ofs", "")})
    gen_game(mods["game"])
    print("ok")


def binaries():
    """The parts of the disk that are data, not assembly: key sector, packed title picture, unused track."""
    d = open(os.path.join(unpack.ROOT, "vyper.img"), "rb").read(); L = unpack.lba
    for name, t, s, n in (("key_sector.bin", 0, 12, 512), ("title_picture.rle", 1, 1, None), ("unused_track35.bin", 35, 1, 512)):
        a = L(t, s) * 512; b = L(7, 3) * 512 if n is None else a + n
        open(os.path.join(unpack.ROOT, "src", name), "wb").write(d[a:b])


if __name__ == "__main__": binaries()

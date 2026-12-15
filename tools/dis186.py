"""Minimal 80186 real-mode decoder producing clang/GAS Intel-syntax text."""
R16 = "ax cx dx bx sp bp si di".split()
R8 = "al cl dl bl ah ch dh bh".split()
SR = "es cs ss ds".split()
EA = ["bx+si", "bx+di", "bp+si", "bp+di", "si", "di", "bp", "bx"]
ALU = "add or adc sbb and sub xor cmp".split()
SH = "rol ror rcl rcr shl shr sal sar".split()
CC = "jo jno jb jae je jne jbe ja js jns jp jnp jl jge jle jg".split()


class Bad(Exception):
    pass


class Insn:
    __slots__ = ("ofs", "len", "mn", "ops", "flow", "target", "far", "mem",
                 "memseg", "rev", "imm", "raw")

    def __init__(self):
        self.mn = ""; self.ops = []; self.flow = None; self.target = None
        self.far = None; self.mem = None; self.memseg = None
        self.rev = False; self.imm = None


def hx(v):
    return str(v) if v < 10 else "0x%x" % v


def decode(b, o):
    """Decode one instruction of bytes b at offset o."""
    i = Insn(); i.ofs = o; p = o; seg = None; rep = None; lock = ""

    def u8():
        nonlocal p
        if p >= len(b): raise Bad
        p += 1
        return b[p - 1]

    def u16():
        l = u8(); return l | u8() << 8

    def s8():
        v = u8(); return v - 256 if v > 127 else v

    while True:
        c = u8()
        if c in (0x26, 0x2E, 0x36, 0x3E):
            if seg: raise Bad
            seg = SR[(c >> 3) & 3]
        elif c in (0xF2, 0xF3):
            if rep: raise Bad
            rep = "repne" if c == 0xF2 else "rep"
        elif c == 0xF0:
            lock = "lock "
        else:
            break
    used = False

    def modrm(w, far=False, size=True):
        nonlocal used
        m = u8(); mod, reg, rm = m >> 6, (m >> 3) & 7, m & 7
        if mod == 3:
            return (R16 if w else R8)[rm], reg, False
        if mod == 0 and rm == 6:
            d = u16(); i.mem = d; i.memseg = seg or "ds"; e = "{M}"
        else:
            d = 0 if mod == 0 else s8() if mod == 1 else u16()
            if mod == 2:
                i.mem = d; i.memseg = seg or ("ss" if rm in (2, 3, 6) else "ds")
                e = EA[rm] + "+{M}"
            else:
                e = EA[rm] + ("" if mod == 0 else
                              "+%s" % hx(d) if d >= 0 else "-%s" % hx(-d))
        used = True
        t = ("dword ptr " if far else "word ptr " if w else "byte ptr ") if size else ""
        return t + (seg + ":" if seg else "") + "[" + e + "]", reg, True

    w = c & 1
    if c < 0x40 and (c & 7) < 6:
        i.mn = ALU[c >> 3]; k = c & 7
        if k < 4:
            rmv, r, ismem = modrm(w)
            rv = (R16 if w else R8)[r]
            i.ops = [rv, rmv] if k & 2 else [rmv, rv]
            i.rev = bool(k & 2) and not ismem
        else:
            v = u16() if w else u8(); i.imm = v if w else None
            i.ops = ["ax" if w else "al", "{I}" if w else hx(v)]
    elif c < 0x20 and (c & 7) in (6, 7):
        if c == 0x0F: raise Bad
        i.mn = "pop" if c & 1 else "push"; i.ops = [SR[c >> 3]]
    elif c in (0x27, 0x2F, 0x37, 0x3F):
        i.mn = {0x27: "daa", 0x2F: "das", 0x37: "aaa", 0x3F: "aas"}[c]
    elif c < 0x60:
        i.mn = ["inc", "dec", "push", "pop"][(c - 0x40) >> 3]; i.ops = [R16[c & 7]]
    elif c == 0x60: i.mn = "pusha"
    elif c == 0x61: i.mn = "popa"
    elif c == 0x62:
        m, r, ismem = modrm(1, size=False)
        if not ismem: raise Bad
        i.mn = "bound"; i.ops = [R16[r], m]
    elif c == 0x68: i.mn = "push"; i.imm = u16(); i.ops = ["{I}"]
    elif c == 0x6A: i.mn = "push"; i.ops = [str(s8())]
    elif c in (0x69, 0x6B):
        m, r, _ = modrm(1); i.mn = "imul"
        if c == 0x69: i.ops = [R16[r], m, hx(u16())]
        else: i.ops = [R16[r], m, str(s8())]
    elif 0x6C <= c <= 0x6F:
        i.mn = ["insb", "insw", "outsb", "outsw"][c - 0x6C]
    elif 0x70 <= c < 0x80:
        d = s8(); i.mn = CC[c & 15]; i.target = (p + d) & 0xFFFF; i.flow = "cond"
    elif c in (0x80, 0x81, 0x82, 0x83):
        if c == 0x82: raise Bad
        m, r, _ = modrm(w); i.mn = ALU[r]
        if c == 0x81: i.imm = u16(); i.ops = [m, "{I}"]
        elif c == 0x80: i.ops = [m, hx(u8())]
        else: i.ops = [m, str(s8())]
    elif c in (0x84, 0x85, 0x86, 0x87):
        m, r, _ = modrm(w); i.mn = "test" if c < 0x86 else "xchg"
        i.ops = [m, (R16 if w else R8)[r]]
    elif 0x88 <= c <= 0x8B:
        m, r, ismem = modrm(w); rv = (R16 if w else R8)[r]; i.mn = "mov"
        i.ops = [rv, m] if c & 2 else [m, rv]; i.rev = bool(c & 2) and not ismem
    elif c in (0x8C, 0x8E):
        m, r, _ = modrm(1)
        if r > 3: raise Bad
        i.mn = "mov"; i.ops = [m, SR[r]] if c == 0x8C else [SR[r], m]
    elif c == 0x8D:
        m, r, ismem = modrm(1, size=False)
        if not ismem: raise Bad
        i.mn = "lea"; i.ops = [R16[r], m]
    elif c == 0x8F:
        m, r, _ = modrm(1)
        if r: raise Bad
        i.mn = "pop"; i.ops = [m]
    elif c == 0x90: i.mn = "nop"
    elif c < 0x98: i.mn = "xchg"; i.ops = [R16[c & 7], "ax"]
    elif c == 0x98: i.mn = "cbw"
    elif c == 0x99: i.mn = "cwd"
    elif c in (0x9A, 0xEA):
        a = u16(); s = u16(); i.far = (s, a)
        i.mn = "lcall" if c == 0x9A else "ljmp"
        i.flow = "callf" if c == 0x9A else "jmpf"
    elif c == 0x9B: i.mn = "wait"
    elif c in (0x9C, 0x9D, 0x9E, 0x9F):
        i.mn = ["pushf", "popf", "sahf", "lahf"][c - 0x9C]
    elif 0xA0 <= c <= 0xA3:
        i.mem = u16(); i.memseg = seg or "ds"; used = True; i.mn = "mov"
        m = ("word" if w else "byte") + " ptr " + (seg + ":" if seg else "") + "[{M}]"
        a = "ax" if w else "al"; i.ops = [a, m] if c < 0xA2 else [m, a]
    elif 0xA4 <= c <= 0xA7 or 0xAA <= c <= 0xAF:
        n = {0xA4: "movs", 0xA6: "cmps", 0xAA: "stos", 0xAC: "lods", 0xAE: "scas"}[c & 0xFE]
        i.mn = n + "bw"[w]
        if rep:
            i.mn = ("repe" if rep == "rep" and n in ("cmps", "scas") else rep) + " " + i.mn
            rep = None
        if seg:
            i.mn = "%s:%s" % (seg, i.mn); used = True
    elif c in (0xA8, 0xA9):
        i.mn = "test"; i.ops = ["ax", hx(u16())] if w else ["al", hx(u8())]
    elif c < 0xB8: i.mn = "mov"; i.ops = [R8[c & 7], hx(u8())]
    elif c < 0xC0: i.mn = "mov"; i.imm = u16(); i.ops = [R16[c & 7], "{I}"]
    elif c in (0xC0, 0xC1, 0xD0, 0xD1, 0xD2, 0xD3):
        m, r, _ = modrm(w)
        if r == 6: raise Bad
        i.mn = SH[r]; i.ops = [m, "1" if c in (0xD0, 0xD1) else "cl" if c > 0xD1 else hx(u8())]
    elif c in (0xC2, 0xCA):
        i.mn = "ret" if c == 0xC2 else "retf"; i.ops = [hx(u16())]; i.flow = "ret"
    elif c == 0xC3: i.mn = "ret"; i.flow = "ret"
    elif c == 0xCB: i.mn = "retf"; i.flow = "ret"
    elif c in (0xC4, 0xC5):
        m, r, ismem = modrm(1, far=True)
        if not ismem: raise Bad
        i.mn = "les" if c == 0xC4 else "lds"; i.ops = [R16[r], m]
    elif c in (0xC6, 0xC7):
        m, r, _ = modrm(w)
        if r: raise Bad
        if w: i.imm = u16(); i.ops = [m, "{I}"]
        else: i.ops = [m, hx(u8())]
        i.mn = "mov"
    elif c == 0xC8: a = u16(); i.mn = "enter"; i.ops = [hx(a), hx(u8())]
    elif c == 0xC9: i.mn = "leave"
    elif c == 0xCC: i.mn = "int3"
    elif c == 0xCD: i.mn = "int"; i.ops = ["0x%02x" % u8()]
    elif c == 0xCE: i.mn = "into"
    elif c == 0xCF: i.mn = "iret"; i.flow = "ret"
    elif c in (0xD4, 0xD5):
        i.mn = "aam" if c == 0xD4 else "aad"
        v = u8()
        i.ops = [] if v == 10 else [hx(v)]
    elif c == 0xD7:
        i.mn = "xlatb"
        if seg: i.mn = seg + ":xlatb"; used = True
    elif 0xE0 <= c <= 0xE3:
        d = s8(); i.mn = ["loopne", "loope", "loop", "jcxz"][c & 3]
        i.target = (p + d) & 0xFFFF; i.flow = "cond"
    elif 0xE4 <= c <= 0xE7:
        v = hx(u8()); a = "ax" if w else "al"
        i.mn = "in" if c < 0xE6 else "out"; i.ops = [a, v] if c < 0xE6 else [v, a]
    elif c in (0xE8, 0xE9):
        d = u16(); i.target = (p + d) & 0xFFFF
        i.mn = "call" if c == 0xE8 else "jmp"; i.flow = "call" if c == 0xE8 else "jmp"
    elif c == 0xEB:
        d = s8(); i.mn = "jmp"; i.target = (p + d) & 0xFFFF; i.flow = "jmp"
    elif 0xEC <= c <= 0xEF:
        a = "ax" if w else "al"; i.mn = "in" if c < 0xEE else "out"
        i.ops = [a, "dx"] if c < 0xEE else ["dx", a]
    elif c in (0xF4, 0xF5, 0xF8, 0xF9, 0xFA, 0xFB, 0xFC, 0xFD):
        i.mn = {0xF4: "hlt", 0xF5: "cmc", 0xF8: "clc", 0xF9: "stc", 0xFA: "cli",
                0xFB: "sti", 0xFC: "cld", 0xFD: "std"}[c]
    elif c in (0xF6, 0xF7):
        m, r, _ = modrm(w)
        if r == 1: raise Bad
        i.mn = ["test", "", "not", "neg", "mul", "imul", "div", "idiv"][r]; i.ops = [m]
        if r == 0: i.ops.append(hx(u16() if w else u8()))
    elif c == 0xFE:
        m, r, _ = modrm(0)
        if r > 1: raise Bad
        i.mn = ["inc", "dec"][r]; i.ops = [m]
    elif c == 0xFF:
        m, r, ismem = modrm(1)
        if r == 7 or (r in (3, 5) and not ismem): raise Bad
        i.mn = ["inc", "dec", "call", "call", "jmp", "jmp", "push"][r]
        if r in (3, 5):
            m = m.replace("word ptr", "dword ptr")
        i.ops = [m]
        i.flow = {2: "calli", 3: "calli", 4: "jmpi", 5: "jmpi"}.get(r)
    else:
        raise Bad
    if rep or (seg and not used): raise Bad
    i.mn = lock + i.mn
    i.len = p - o; i.raw = bytes(b[o:p])
    return i


def fmt(i, sym=lambda a: "0x%04x" % a):
    ops = [x.replace("{M}", "0x%04x" % (i.mem or 0)).replace("{I}", hx(i.imm or 0)) for x in i.ops]
    if i.target is not None: ops = [sym(i.target)]
    if i.far: ops = ["0x%04x:0x%04x" % i.far]
    return (i.mn + " " + ", ".join(ops)).strip()


if __name__ == "__main__":
    import sys
    # usage: dis186.py file fileoffset orgoffset length
    f, fo, org, n = sys.argv[1], *[int(x, 0) for x in sys.argv[2:5]]
    d = bytes(org) + open(f, "rb").read()[fo:fo + n]
    o = org
    while o < len(d):
        try:
            i = decode(d, o); print("%04x  %-16s %s" % (o, i.raw.hex(), fmt(i))); o += i.len
        except Bad:
            print("%04x  %02x               db" % (o, d[o])); o += 1

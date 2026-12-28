"""translate.py src/game.s src/game_data.inc out.s: turns the game's flight code (80186) into 68000 code.

It reads the source that "make sources" makes from your own disk; the result is game code too, so keep it to yourself.

  ax cx dx bx si di bp -> d0-d6      a4 = data segment, a5 = a4 + 8000h, a1 = segment ES, a6 = custom chips, d7 = scratch
  The high halves of d3-d6 are always 0, so bx, si, di and bp can index memory directly.
  The game's memory is kept with every byte pair swapped: words are native, a byte is at its address xor 1.

Registers and flags are followed through the code, so that loads nobody reads disappear and the flags are kept where the
game needs them across a move.  Anything the translator cannot do correctly stops it."""
import re, subprocess, struct, sys, os, tempfile
sys.path.insert(0, os.path.join(os.path.dirname(os.path.abspath(__file__)), "../../tools"))

D = dict(ax="d0", cx="d1", dx="d2", bx="d3", si="d4", di="d5", bp="d6")
LOW = dict(al="ax", cl="cx", dl="dx", bl="bx"); HIGH = dict(ah="ax", ch="cx", dh="dx", bh="bx")
REGS = list(D)
DSEG, AUX = 0x0A28, 0x18F3
# first instruction that is wanted, first that is not
PARTS = [("main_loop", "display_isr"), ("sound_tick", "L3113"), ("draw_dashboard", "L3790"), ("new_sector", "sine"), ("update_objects", None)]
# words at odd addresses (found by running the game)
ODD = {0x4e4f, 0x4e58, 0x4e64, 0x4e71, 0x4e84, 0x4e8d, 0x4e99, 0x4ea6, 0x4ec1, 0x4eca, 0x4ed6, 0x4ee3, 0x4f2e, 0x4f37, 0x4f43, 0x4f50,
       0x3f99, 0x3f9b, 0x3fc8, 0x3fe8, 0x402e, 0x40ab, 0x40c0, 0x40f3, 0x4121, 0x4299, 0x429b}
JCC = dict(je="eq", jne="ne", jl="lt", jge="ge", jg="gt", jle="le", jb="cs", jae="cc", jbe="ls", ja="hi")
GFX_USES = {2: "bx", 4: "bx cx dx", 8: "bx cx dx si di", 9: "bx cx si di", 0xA: "ax bx cx dx", 0xD: "bx cx dx si di", 0x11: "",
            0x14: "si di cx dx", 0x15: "", 0x1A: "bx cx dx si di", 0x1E: "bx"}


def fail(i, why): raise SystemExit("line %d: %s: %s" % (i.line, i.text, why))


def logic_x(op, live): return op in ("and", "or", "xor") and "X" in live


class Ins:
    def __init__(s, line, text):
        s.line, s.text = line, text
        p = text.split(None, 1); s.op = p[0]; a = p[1] if len(p) > 1 else ""
        s.args = [x.strip() for x in re.split(r",(?![^\[]*\])", a)] if a else []
        if s.op.endswith(".mw"): s.op = s.op[:-3]; s.args[0] = "word ptr [%s]" % s.args[0]
        s.op = re.sub(r"\.[rwn]$", "", s.op)
        s.labels = []; s.addr = 0


def addresses(path):
    """Address of every source line's instruction, by assembling a copy with a label on each."""
    out = []
    for n, l in enumerate(open(path).read().split("\n"), 1):
        c = l.split("#")[0].strip()
        out.append(("zq%d: " % n if l.startswith("        ") and c and not c.startswith(".") else "") + l)
    root = os.path.join(os.path.dirname(os.path.abspath(path)), "..")
    with tempfile.TemporaryDirectory() as t:
        open(t + "/a.s", "w").write("\n".join(out))
        subprocess.run(["clang", "-target", "i386-none-elf", "-c", "-x", "assembler", t + "/a.s", "-o", t + "/a.o"], check=True, cwd=root)
        e = open(t + "/a.o", "rb").read()
    sh, = struct.unpack_from("<I", e, 32); n, = struct.unpack_from("<H", e, 48)
    S = [struct.unpack_from("<10I", e, sh + 40 * i) for i in range(n)]
    st = next(s for s in S if s[1] == 2); names = S[st[6]][4]; r = {}
    for o in range(st[4], st[4] + st[5], 16):
        nm, v = struct.unpack_from("<II", e, o); q = e[names + nm:e.index(b"\0", names + nm)].decode()
        r[q] = v
    return r


def load(src, data):
    sym = {}; aux = set()
    for f in (data, src):
        for m in re.finditer(r"^(\w+)\s*=\s*\. - ([DX])SEG\s*#\s*([0-9a-f]+)", open(f).read(), re.M): sym[m[1]] = int(m[3], 16); m[2] == "X" and aux.add(m[1])
    adr = addresses(src); prog = []; labels = {}; pending = []
    for n, l in enumerate(open(src).read().split("\n"), 1):
        l = l.split("#")[0].rstrip()
        m = re.match(r"^(\w+):$", l)
        if m: pending.append(m[1]); continue
        t = l.strip()
        if not l.startswith("        ") or not t or t.startswith("."): continue
        i = Ins(n, t); i.addr = adr["zq%d" % n]; i.labels = pending
        for p in pending: labels[p] = len(prog)
        pending = []; prog.append(i)
    base = adr.get("CODE", 0)
    for i in prog: i.addr -= base
    return prog, labels, sym, aux


class Mem:
    """word ptr es:[bx+si+0x10]"""
    def __init__(s, t, sym):
        m = re.match(r"(?:(byte|word) ptr )?(?:([a-z]s):)?\[(.*)\]$", t)
        s.size = {"byte": 1, "word": 2, None: 0}[m[1]]; s.es = m[2] == "es"; s.regs = []; d = 0
        for sg, x in re.findall(r"([+-]?)([^+-]+)", m[3]):
            if x in D: s.regs.append(x)
            else: v = sym[x] if x in sym else int(x, 0); d += -v if sg == "-" else v
        s.disp = d


class Translator:
    def __init__(s, prog, labels, sym, cuts, hooks):
        s.prog, s.labels, s.sym, s.cuts, s.hooks = prog, labels, sym, cuts, hooks
        s.n = len(prog); s.want = [False] * s.n; s.kept = 0
        for a, b in PARTS:
            for k in range(labels[a], labels[b] if b else s.n): s.want[k] = True
        s.cut = {}
        for a, b, text in cuts:
            for k in range(a, b): s.want[k] = False
            s.cut[a] = (b, text)
        s.out = []; s.stubs = {}

    # ---- what an instruction reads and writes ----
    def opnd(s, a):
        if a in D: return "reg"
        if a in LOW or a in HIGH: return "half"
        if "[" in a: return "mem"
        if a in ("ds", "es"): return "seg"
        return "imm"

    def imm(s, a):
        if a in s.sym: return s.sym[a]
        return int(a, 0)

    def effects(s, k):
        """registers and flags read and written.  Flags: X carry for adc and rotates, C carry for jumps, O the others"""
        i = s.prog[k]; u, d = set(), set(); op = i.op
        def rd(a):
            t = s.opnd(a)
            if t == "reg": u.add(a)
            elif t == "half": u.add(LOW.get(a) or HIGH.get(a))
            elif t == "mem": u.update(Mem(a, s.sym).regs)
        def wr(a):
            t = s.opnd(a)
            if t == "reg": d.add(a)
            elif t == "half": r = LOW.get(a) or HIGH.get(a); u.add(r); d.add(r)
            elif t == "mem": u.update(Mem(a, s.sym).regs)
        A = i.args
        if op == "mov": rd(A[1]); wr(A[0])
        elif op == "lea": wr(A[0]); rd(A[1])
        elif op in ("add", "sub", "and", "or", "xor", "cmp", "adc", "sbb"):
            if op in ("xor", "sub") and A[0] == A[1]: d.add(A[0]) if A[0] in D else wr(A[0])
            else:
                rd(A[0]); rd(A[1])
                if op != "cmp": wr(A[0])
            if op in ("adc", "sbb"): u.add("X")
            d.update("XCO")
        elif op in ("inc", "dec"): rd(A[0]); wr(A[0]); d.add("O")
        elif op == "neg": rd(A[0]); wr(A[0]); d.update("XCO")
        elif op == "not": rd(A[0]); wr(A[0])
        elif op in ("shl", "shr", "sar", "rol", "ror", "rcl", "rcr"):
            rd(A[0]); wr(A[0]); d.update("XC")
            if op[0] == "s": d.add("O")
            if A[1] == "cl": u.add("cx")
            if op in ("rcl", "rcr"): u.add("X")
        elif op in ("mul", "imul"): rd(A[0]); u.add("ax"); d.update(("ax", "dx", "X", "C", "O"))
        elif op in ("div", "idiv"): rd(A[0]); u.update(("ax", "dx")); d.update(("ax", "dx", "X", "C", "O"))
        elif op == "cwd": u.add("ax"); d.add("dx")
        elif op == "loop": u.add("cx"); d.add("cx")
        elif op in JCC: u.add("C" if op in ("jb", "jae") else "O"); u.update("C" if op in ("jbe", "ja") else "")
        elif op == "stc": d.update("XC")
        elif op == "xchg":
            for a in A: rd(a); wr(a)
        elif op == "push": rd(A[0])
        elif op == "pop": wr(A[0])
        elif op in ("calln", "retn", "retfar", "iret"): u.update(REGS)
        elif op == "int":
            v = s.imm(A[0]); ah = s.ah[k]
            if v == 0xEF:
                if ah not in GFX_USES: fail(i, "graphics call %s" % ah)
                u.update(GFX_USES[ah].split())
                if ah == 0x15: d.update(("si", "di", "cx", "dx"))
            elif v == 0xEE:
                if ah == 0x1F: d.update(("ax", "bx", "cx", "dx", "si"))
                if ah == 0x25: u.update(("bx", "si"))
                if ah == 3: u.add("ax")
            elif v == 0x16: d.update(("ax", "X", "C", "O"))
            elif v == 0x10: u.update(("ax", "bx", "dx"))
            else: fail(i, "interrupt")
        elif op in ("jmp", "cli", "sti", "nop"): pass
        else: fail(i, "unknown instruction")
        return u, d

    def successors(s, k):
        i = s.prog[k]; op = i.op
        if op in ("retn", "retfar", "iret"): return []
        t = []
        if op == "jmp" or op in JCC or op == "loop": t.append(s.labels[i.args[0]])
        if op != "jmp": t.append(k + 1)
        return t

    # ---- constants in a stretch without labels ----
    def constants(s):
        s.before = [None] * s.n; s.ah = [None] * s.n; c = {}
        for k in range(s.n):
            i = s.prog[k]
            if not s.want[k] or i.labels: c = {}
            if not s.want[k]: continue
            s.before[k] = dict(c); op, A = i.op, i.args
            s.ah[k] = c.get("ah", c["ax"] >> 8 if c.get("ax") is not None else s.number.get(k))
            def drop(r):
                c.pop(r, None)
                if r == "ax": c.pop("ah", None)
            if op == "mov":
                a, b = A
                if a in D:
                    v = None
                    if b in D: v = c.get(b)
                    elif b == "ds": v = DSEG
                    elif b == "es": v = c.get("es")
                    elif s.opnd(b) == "imm": v = s.imm(b) & 0xFFFF
                    drop(a)
                    if v is not None: c[a] = v
                elif a in HIGH or a in LOW:
                    r = HIGH.get(a) or LOW[a]; ah = c.get("ah"); drop(r)
                    if a == "ah" and s.opnd(b) == "imm": c["ah"] = s.imm(b)
                    elif a == "al" and ah is not None: c["ah"] = ah
                elif a == "es": c.pop("es", None); b in c and c.__setitem__("es", c[b])
            elif op == "lea" and not Mem(A[1], s.sym).regs: drop(A[0]); c[A[0]] = Mem(A[1], s.sym).disp & 0xFFFF
            elif op in ("xor", "sub") and A[0] == A[1] and A[0] in D: drop(A[0]); c[A[0]] = 0
            elif op in ("add", "sub", "inc", "dec") and A[0] in D and c.get(A[0]) is not None and (len(A) == 1 or s.opnd(A[1]) == "imm"):
                v = 1 if len(A) == 1 else s.imm(A[1]); v = c[A[0]] + (v if op in ("add", "inc") else -v); drop(A[0]); c[A[0]] = v & 0xFFFF
            elif op == "calln": c = {}
            else:
                for r in s.effects(k)[1]: drop(r) if r in D else None
            if op == "calln": c = {}

    def call_numbers(s):
        """ah for the calls whose number was set before a jump: the same on every way that leads there"""
        inn = {}; todo = [k for k in range(s.n) if s.want[k] and (k == 0 or not s.want[k - 1])]; todo += [s.labels[b] for b in s.called if s.want[s.labels[b]]]
        for k in todo: inn[k] = None
        while todo:
            k = todo.pop(); v = inn[k]; i = s.prog[k]; A = i.args
            if i.op == "mov" and A[0] in ("ah", "ax"): v = (s.imm(A[1]) >> (8 if A[0] == "ax" else 0)) & 255 if s.opnd(A[1]) == "imm" else None
            elif i.op == "calln" or i.op != "int" and "ax" in s.effects(k)[1] and "al" not in A[:1]: v = None
            elif i.op == "int" and A[0] != "0xef": v = None
            for t in s.successors(k) if k not in s.cut else [s.cut[k][0]]:
                if t >= s.n or not s.want[t] and t not in s.cut: continue
                n = v if t not in inn or inn[t] == v else None
                if t not in inn or inn[t] != n: inn[t] = n; todo.append(t)
        s.number = inn

    def liveness(s):
        s.live = [set() for _ in range(s.n + 1)]; E = [s.effects(k) if s.want[k] else None for k in range(s.n)]
        inn = [set() for _ in range(s.n + 1)]
        def entry(t): return inn[t] if t < s.n and s.want[t] else set(REGS)
        ch = True
        while ch:
            ch = False
            for k in range(s.n - 1, -1, -1):
                if not s.want[k]: continue
                o = set()
                for t in s.successors(k): o |= entry(t)
                n = E[k][0] | (o - E[k][1])
                # a load nobody reads does not read its source either
                if s.useless(k, o): n = o - E[k][1]
                if o != s.live[k] or n != inn[k]: s.live[k] = o; inn[k] = n; ch = True
        s.inn = inn

    def useless(s, k, live):
        i = s.prog[k]; op, A = i.op, i.args
        if op in ("mov", "lea") and A[0] in D: return A[0] not in live
        if op == "mov" and A[0] == "ah": return "ax" not in live
        if op in ("xor", "sub") and A[0] == A[1] and A[0] in D: return A[0] not in live and not live & set("XCO")
        return False

    # ---- output ----
    def e(s, t): s.out.append("        " + t)
    def forget(s, r=None):
        """pointers made from register r (or es) are out of date; without r, all of them"""
        s.ptr = [p for p in s.ptr if r and r not in p[0]]
    def pointer(s, key, make):
        """an address register that holds key; make(register) writes the code"""
        for p in s.ptr:
            if p[0] == key: s.ptr.remove(p); s.ptr.append(p); return p[1]
        used = [p[1] for p in s.ptr]; free = [a for a in ("a0", "a2", "a3") if a not in used]
        if not free: free = [s.ptr.pop(0)[1]]
        s.ptr.append((key, free[0])); make(free[0]); return free[0]

    def ea(s, m, c, off=0):
        """operand text for memory"""
        regs = list(m.regs); d = m.disp; es = m.es
        if es and c.get("es") == DSEG: es = False
        for r in list(regs):
            if c.get(r) is not None: d += c[r]; regs.remove(r)
        if not regs: d &= 0xFFFF
        elif not -0x100 <= d < 0: d &= 0xFFFF
        if es:
            if d >= 0x8000: raise SystemExit("far ES address %x" % d)
            b = "a1"; bk = "es"
        elif d >= 0x8000: b = "a5"; d -= 0x8000; bk = "hi"
        else: b = "a4"; bk = "lo"
        d += off
        if not regs: return "%d(%%%s)" % (d, b)
        p = s.pointer((bk, regs[0]), lambda a: s.e("lea     0(%%%s,%%%s.l),%%%s" % (b, D[regs[0]], a)))
        if len(regs) == 1: return "%d(%%%s)" % (d, p) if d else "(%%%s)" % p
        if -128 <= d < 128: return "%d(%%%s,%%%s.l)" % (d, p, D[regs[1]])
        q = s.pointer((bk, regs[0], regs[1]), lambda a: s.e("lea     0(%%%s,%%%s.l),%%%s" % (p, D[regs[1]], a)))
        return "%d(%%%s)" % (d, q)

    def byte_ea(s, m, c):
        """a byte: at its address xor 1.  Known evenness decides now, otherwise at run time, in a0."""
        d = m.disp + sum(c[r] for r in m.regs if c.get(r) is not None)
        if all(c.get(r) is not None for r in m.regs): return s.ea(m, c, -1 if d & 1 else 1)
        t = s.ea(m, c); s.forget()
        s.e("lea     %s,%%a0" % t); s.e("move.l  %a0,%d7"); s.e("bchg    #0,%d7"); s.e("movea.l %d7,%a0")
        return "(%a0)"

    def run(s):
        s.called = {i.args[0] for i in s.prog if i.op == "calln"}; s.call_numbers(); s.constants(); s.liveness(); s.ptr = []; s.saved = 0
        k = 0
        while k < s.n:
            if k in s.cut:
                b, text = s.cut[k]
                for l in s.prog[k].labels: s.out.append(l + ":")
                s.out.append(text); s.ptr = []; k = b; continue
            if not s.want[k]: k += 1; continue
            i = s.prog[k]
            if i.labels:
                s.ptr = []
                for l in i.labels: s.out.append(l + ":")
                for l in i.labels:
                    if l in s.hooks: s.out.append(s.hooks[l])
            k = s.one(k)
        for l, n in s.stubs.items(): s.out += [l + ":", "        moveq   #%d,%%d0" % n, "        jmp     stopped"]
        return "\n".join(s.out)

    def target(s, l):
        if l not in s.defined and l not in s.stubs: s.stubs[l] = len(s.stubs) + 1
        return l

    def one(s, k):
        i = s.prog[k]; op, A = i.op, i.args; c = s.before[k]; live = s.live[k]; e = s.e
        s.out.append("| %04x %s" % (i.addr, i.text))
        if s.useless(k, live):
            s.forget(A[0] if A[0] in D else "ax"); return k + 1
        wd = s.effects(k)[1]; F = set("CO"); through = (live & F) - wd
        if op in JCC: e("j%s     %s" % (JCC[op], s.target(A[0]))); return k + 1
        if op == "jmp": e("jra     " + s.target(A[0])); return k + 1
        if op in ("cli", "sti", "nop"): return k + 1
        if op == "calln": e("jbsr    " + s.target(A[0])); s.ptr = []; return k + 1
        if op in ("retn", "retfar", "iret"): e("rts"); return k + 1
        if through and op not in ("lea", "xchg", "stc"):
            if op in ("inc", "dec", "loop", "int") or s.opnd(A[0]) == "seg": 
                if not (op == "mov"): fail(i, "flags %s needed later" % through)
            s.saved += 1; e("move.w  %sr,-(%sp)")
        n = s.body(k, i, op, A, c, live)
        if through and op not in ("lea", "xchg", "stc"): e("move.w  (%sp)+,%ccr")
        for r in wd:
            if r in D: s.forget(r)
        return n

    def high(s, i, a):
        """the register of a high half, put on the stack so that the half is a byte there"""
        r = HIGH[a]
        if r == "bx": fail(i, "bh")
        s.e("move.w  %%%s,-(%%sp)" % D[r]); return "%" + D[r]

    def body(s, k, i, op, A, c, live):
        e = s.e; dd = lambda r: "%" + D[r]
        t = [s.opnd(a) for a in A]
        size = 1 if "half" in t[:2] and op not in ("shl", "shr", "sar", "rol", "ror") or any(x == "mem" and Mem(a, s.sym).size == 1 for x, a in zip(t, A)) else 2
        if t and t[0] == "half" and op in ("shl", "shr", "sar", "rol", "ror"): size = 1
        S = ".b" if size == 1 else ".w"
        def src(a, tt):
            """operand to read; high halves and odd words go through d7"""
            if tt == "reg": return dd(a)
            if tt == "imm": return "#%d" % s.imm(a)
            if tt == "half":
                if a in LOW: return dd(LOW[a])
                e("move.w  %s,%%d7" % dd(HIGH[a])); e("lsr.w   #8,%d7"); return "%d7"
            m = Mem(a, s.sym)
            if size == 1: return s.byte_ea(m, c)
            if i.addr in ODD:
                x = s.ea(m, c); s.forget(); e("lea     %s,%%a0" % x); e("jbsr    odd_load"); return "%d7"
            return s.ea(m, c)
        if op == "mov":
            a, b = A
            if a == "es":
                v = c.get(b)
                s.forget("es")
                if v == DSEG: e("move.l  %a4,%a1"); return k + 1
                if v is not None: e("lea     game_memory+%d,%%a1" % (v * 16 - 0xA280)); return k + 1
                e("move.w  %s,es_seg" % dd(b)); e("moveq   #0,%d7"); e("move.w  %s,%%d7" % dd(b)); e("lsl.l   #4,%d7")
                e("add.l   #game_memory-0xa280,%d7"); e("movea.l %d7,%a1"); return k + 1
            if a == "ds" and c.get(b) == DSEG: return k + 1
            if b == "ds": e("move.w  #%d,%s" % (DSEG, dd(a))); return k + 1
            if t[1] == "seg" or t[0] == "seg": fail(i, "segment")
            if a in HIGH:
                if t[1] == "imm": e("and.w   #0xff,%s" % dd("ax" if a == "ah" else HIGH[a])); e("or.w    #%d,%s" % (s.imm(b) << 8, dd(HIGH[a]))); return k + 1
                x = src(b, t[1]); r = dd(HIGH[a]); e("move.w  %s,-(%%sp)" % r); e("move.b  %s,(%%sp)" % x); e("move.w  (%%sp)+,%s" % r); return k + 1
            if t[0] == "reg":
                if t[1] == "imm":
                    v = s.imm(b) & 0xFFFF
                    if v < 128: e("moveq   #%d,%s" % (v, dd(a)))
                    elif v >= 0xFF80 and a in ("ax", "cx", "dx"): e("moveq   #%d,%s" % (v - 65536, dd(a)))
                    else: e("move.w  #%d,%s" % (v, dd(a)))
                else: e("move.w  %s,%s" % (src(b, t[1]), dd(a)))
                return k + 1
            if t[0] == "half": e("move.b  %s,%s" % (src(b, t[1]), dd(LOW[a]))); return k + 1
            m = Mem(a, s.sym)
            if i.addr in ODD:
                e("move.w  %s,%%d7" % src(b, t[1])); x = s.ea(m, c); s.forget(); e("lea     %s,%%a0" % x); e("jbsr    odd_store"); return k + 1
            x = src(b, t[1])
            if t[1] == "imm" and s.imm(b) & (0xFFFF if size == 2 else 0xFF) == 0: e("clr%s   %s" % (S, s.ea(m, c) if size == 2 else s.byte_ea(m, c)))
            else:
                if x == "%d7" and size == 1:  # byte_ea needs d7
                    e("move.w  %d7,-(%sp)"); y = s.byte_ea(m, c); e("move.b  1(%%sp),%s" % y); e("addq.l  #2,%sp"); return k + 1
                e("move%s  %s,%s" % (S, x, s.ea(m, c) if size == 2 else s.byte_ea(m, c)))
            return k + 1
        if op == "lea":
            m = Mem(A[1], s.sym)
            if m.regs: fail(i, "lea with registers")
            v = m.disp & 0xFFFF; e("move.w  #%d,%s" % (v, dd(A[0])) if v > 127 else "moveq   #%d,%s" % (v, dd(A[0]))); return k + 1
        if op in ("add", "sub", "and", "or", "xor", "cmp", "adc", "sbb"):
            a, b = A
            if op in ("xor", "sub") and a == b:
                if t[0] == "reg": e("moveq   #0,%s" % dd(a)); 
                else: fail(i, "half")
                if "X" in live: e("andi.b  #0xef,%ccr")
                return k + 1
            if op == "cmp" and "X" in live: fail(i, "carry of a comparison")
            if t[0] == "half" and a in HIGH or t[1] == "half" and b in HIGH:
                o = dict(xor="eor").get(op, op); x = src(b, t[1])
                if op in ("adc", "sbb") or logic_x(op, live): fail(i, "high half")
                if op == "cmp":
                    if x == "%d7": e("move.w  %d7,-(%sp)"); x = "1(%sp)"
                    if a in HIGH: e("move.w  %s,%%d7" % dd(HIGH[a])); e("lsr.w   #8,%d7")
                    elif t[0] == "half": e("move.b  %s,%%d7" % dd(LOW[a]))
                    else: fail(i, "compare")
                    e("cmp.b   %s,%%d7" % x)
                    if "sp" in x: e("lea     2(%sp),%sp")
                    return k + 1
                if a in HIGH:
                    if t[1] == "mem": e("move.b  %s,%%d7" % x); x = "%d7"
                    r = s.high(i, a); e("%s.b   %s,(%%sp)" % (o, x)); e("movem.w (%%sp)+,%s" % r)
                elif t[0] == "half": e("%s.b   %s,%s" % (o, x, dd(LOW[a])))
                else: fail(i, "high half to memory")
                return k + 1
            if op in ("adc", "sbb"):
                o = "addx" if op == "adc" else "subx"
                if size == 1: fail(i, "byte adc")
                if t[0] == "reg":
                    if b in D: e("%s.w  %s,%s" % (o, dd(b), dd(a)))
                    else: e("move.w  %s,%%d7" % src(b, t[1])); e("%s.w  %%d7,%s" % (o, dd(a)))
                else:
                    x = s.ea(Mem(a, s.sym), c); e("move.w  %s,%%d7" % x)
                    if b in D: e("%s.w  %s,%%d7" % (o, dd(b)))
                    else: e("move.w  %d0,-(%sp)"); e("move.w  #%d,%%d0" % s.imm(b)); e("%s.w  %%d0,%%d7" % o); e("move.w  (%sp)+,%d0")
                    e("move.w  %%d7,%s" % x)
                    if live & set("XCO"): fail(i, "flags of adc to memory")
                return k + 1
            logic = op in ("and", "or", "xor"); o = dict(xor="eor").get(op, op)
            if t[1] == "imm":
                v = s.imm(b) & (0xFFFF if size == 2 else 0xFF); x = dd(a) if t[0] == "reg" else dd(LOW[a]) if t[0] == "half" else s.ea(Mem(a, s.sym), c) if size == 2 else s.byte_ea(Mem(a, s.sym), c)
                neg = v - (65536 if size == 2 else 256); carry = live & set("XC")
                if op == "cmp" and v == 0: e("tst%s   %s" % (S, x))
                elif op == "cmp" and t[0] == "reg" and (v < 128 or neg >= -128): e("moveq   #%d,%%d7" % (v if v < 128 else neg)); e("cmp.w   %%d7,%s" % x)
                elif op in ("add", "sub") and 1 <= v <= 8: e("%sq%s  #%d,%s" % (op, S, v, x))
                elif op in ("add", "sub") and -8 <= neg and not carry: e("%sq%s  #%d,%s" % ("sub" if op == "add" else "add", S, -neg, x))
                elif t[0] == "reg" and not logic and (v < 128 or neg >= -128): e("moveq   #%d,%%d7" % (v if v < 128 else neg)); e("%s.w   %%d7,%s" % (op, x))
                else: e("%si%s  #%d,%s" % (o, S, v, x))
            elif t[0] == "reg" or t[0] == "half":
                x = src(b, t[1]); r = dd(a) if t[0] == "reg" else dd(LOW[a])
                if op == "xor" and t[1] == "mem": e("move%s  %s,%%d7" % (S, x)); x = "%d7"
                e("%s%s   %s,%s" % (o, S, x, r))
            else:
                x = src(b, t[1]); m = Mem(a, s.sym)
                y = s.ea(m, c) if size == 2 else s.byte_ea(m, c)
                if op == "cmp": e("move%s  %s,%%d7" % (S, y)); e("cmp%s   %s,%%d7" % (S, x))
                else: e("%s%s   %s,%s" % (o, S, x, y))
            if logic and "X" in live: e("andi.b  #0xef,%ccr")
            return k + 1
        if op in ("inc", "dec", "neg", "not"):
            if op in ("inc", "dec") and live & set("XC"): fail(i, "carry kept over inc")
            if A[0] in HIGH:
                r = s.high(i, A[0]); e({"inc": "addq.b  #1,", "dec": "subq.b  #1,", "neg": "neg.b   ", "not": "not.b   "}[op] + "(%sp)"); e("movem.w (%%sp)+,%s" % r); return k + 1
            x = dd(A[0]) if t[0] == "reg" else dd(LOW[A[0]]) if t[0] == "half" else s.ea(Mem(A[0], s.sym), c) if size == 2 else s.byte_ea(Mem(A[0], s.sym), c)
            e({"inc": "addq%s  #1,", "dec": "subq%s  #1,", "neg": "neg%s   ", "not": "not%s   "}[op] % S + x); return k + 1
        if op in ("shl", "shr", "sar", "rol", "ror", "rcl", "rcr"):
            r = A[0]
            if t[0] == "mem":
                if A[1] == "cl": fail(i, "shift of memory")
                x = s.ea(Mem(r, s.sym), c); e("%s.w   %s" % (dict(shl="asl", shr="lsr", sar="asr", rol="rol", ror="ror", rcl="roxl", rcr="roxr")[op], x)); return k + 1
            if t[0] == "half" and r in HIGH: fail(i, "half")
            x = dd(r if t[0] == "reg" else LOW[r])
            if A[1] == "cl": e("%s%s   %%d1,%s" % (dict(shl="lsl", shr="lsr", sar="asr", rol="rol", ror="ror")[op], S, x)); return k + 1
            n = 1; j = k + 1
            while op[0] == "s" and j < s.n and s.want[j] and not s.prog[j].labels and s.prog[j].text == i.text and n < 8 and not (op == "shl" and "O" in s.live[j]): n += 1; j += 1
            if op == "shl" and n == 1: e("add%s   %s,%s" % (S, x, x))
            else: e("%s%s   #%d,%s" % (dict(shl="lsl", shr="lsr", sar="asr", rol="rol", ror="ror", rcl="roxl", rcr="roxr")[op], S, n, x))
            if op in ("rol", "ror") and "X" in live: fail(i, "carry of a rotate")
            return j
        if op == "cwd":
            j = k + 1
            if j < s.n and s.want[j] and not s.prog[j].labels and s.prog[j].op == "idiv" and "dx" not in D.get(s.prog[j].args[0], "") and s.prog[j].args[0] != "dx":
                a = s.prog[j].args[0]; c2 = s.before[j]
                x = dd(a) if a in D else s.ea(Mem(a, s.sym), c2)
                e("move.w  %d0,%d7"); e("ext.l   %d7"); s.divide(x, s.live[j]); s.forget("ax"); return j + 1
            e("move.w  %d0,%d2"); e("ext.l   %d2"); e("swap    %d2"); return k + 1
        if op in ("mul", "imul"):
            if size == 1: fail(i, "byte multiply")
            x = src(A[0], t[0]); e("%s.w  %s,%%d0" % ("muls" if op == "imul" else "mulu", x))
            if "dx" in live: e("move.l  %d0,%d2"); e("swap    %d2")
            return k + 1
        if op in ("div", "idiv"):
            x = src(A[0], t[0])
            if x == "%d7" or size == 1: fail(i, "divide")
            e("move.w  %d2,%d7"); e("swap    %d7"); e("move.w  %d0,%d7"); s.divide(x, live, op == "div"); return k + 1
        if op == "loop": e("subq.w  #1,%d1"); e("jne     " + s.target(A[0])); return k + 1
        if op == "stc": e("ori.b   #0x11,%ccr"); return k + 1
        if op == "xchg":
            a, b = A
            if a in D and b in D: e("exg     %s,%s" % (dd(a), dd(b))) if (a in ("ax", "cx", "dx")) == (b in ("ax", "cx", "dx")) else [e("move.w  %s,%%d7" % dd(a)), e("move.w  %s,%s" % (dd(b), dd(a))), e("move.w  %%d7,%s" % dd(b))]
            elif {LOW.get(a), HIGH.get(b)} == {LOW.get(a)} and LOW.get(a): e("ror.w   #8,%s" % dd(LOW[a]))
            else: fail(i, "xchg")
            return k + 1
        if op == "push" and t[0] == "reg": e("move.w  %s,-(%%sp)" % dd(A[0])); return k + 1
        if op == "pop" and t[0] == "reg": e("move.w  (%%sp)+,%s" % dd(A[0])); return k + 1
        if op == "int":
            v = s.imm(A[0]); ah = s.ah[k]
            if v == 0xEF:
                if ah == 4 and c.get("es") is not None: e("move.w  #%d,es_seg" % c["es"])
                if ah in (8, 9, 0xA, 0xD, 0x1A): e("lea     0(%%%s,%%d3.l),%%a0" % ("a4" if c.get("es") == DSEG else "a1"))
                e("jbsr    gfx_%02x" % ah); s.ptr = []
            elif v == 0xEE:
                if ah == 0x1F: e("move.w  stick,%d0"); [e("moveq   #0,%s" % dd(r)) for r in ("cx", "dx", "bx", "si")]
                elif ah == 3: e("move.b  %d0,place")
                elif ah == 0x25: e("lea     0(%%%s,%%d4.l),%%a0" % ("a4" if c.get("es") == DSEG else "a1")); e("jbsr    sound_write"); s.ptr = []
            elif v == 0x16: e("jbsr    key_%s" % ("peek" if ah == 1 else "get"))
            elif v == 0x10: e("jbsr    text_%02x" % ah); s.ptr = []
            return k + 1
        fail(i, "not done")

    def divide(s, x, live, unsigned=False):
        """d7 / x.  Too large a result (or a division by 0) gives what the game's divide_error_isr gives."""
        e = s.e; s.nd = getattr(s, "nd", 0) + 1
        e("div%s.w  %s,%%d7" % ("u" if unsigned else "s", x)); e("jvs     .Lv%d" % s.nd); e("move.w  %d7,%d0")
        if "dx" in live: e("swap    %d7"); e("move.w  %d7,%d2")
        s.out.append(".Lw%d:" % s.nd); s.late.append(".Lv%d: jbsr divide_error\n        jra     .Lw%d" % (s.nd, s.nd))


def main(src, data, out):
    prog, labels, sym, aux = load(src, data); L = labels
    def find(start, text, n=0):
        k = L[start]
        while prog[k].text.replace(" ", "") != text.replace(" ", ""): k += 1
        return k
    J = "        jra     "
    cross = find("draw_scene", "mov bx, 0x103") - 1; prog[cross].labels.append("after_boxes"); L["after_boxes"] = cross
    pops = find("send_csp", "pop bp")
    cuts = [
        (L["outline_plot"], L["move_targets"], "        jra     plot"),
        (L["L0608"], L["L0621"], """        lea     0(%a4,%d3.l),%a0
        move.w  @speed_now@,%d2
1:      move.w  (%a0),%d7
        sub.w   %d2,%d7
        move.w  %d7,(%a0)+
        subq.w  #1,%d7
        ble.s   2f
        subq.w  #1,%d0
        bne.s   1b
        move.w  #394,%d1
        jra     bounce_back
2:      subq.l  #2,%a0
        suba.l  %a4,%a0
        moveq   #0,%d3
        move.w  %a0,%d3
        move.w  %d3,%d1
        sub.w   #""" + str(sym["wall_z"]) + """,%d1
        jra     L0621
L0613:  subq.w  #1,%d0
        jeq     bounce_back
        addq.w  #2,%d3
        jra     L0608"""),
        cut_loop(prog, L, "L07a7"), cut_loop(prog, L, "L07b4"), cut_loop(prog, L, "L07d7"), cut_loop(prog, L, "L07e4"),
        cut_loop(prog, L, "L090d"), cut_loop(prog, L, "L0920"),
        (L["project_walls"] + 1, L["enemy_volume_calc"], "        jbsr    scene\n" + J + "enemy_volume_calc"),
        (L["wait_flip"], cross, "        jbsr    flip"),
        (pops, pops + 11, "        rts"),
        (L["merge_pixel"], L["frame_begin"], "        jra     merge"),
    ]
    for k in range(len(prog) - 1):          # waiting for the display interrupt
        if prog[k].op == "cmp" and prog[k].args == ["word ptr [frame_sync]", "99"] and prog[k + 1].op == "jne" and L[prog[k + 1].args[0]] == k and k != L["wait_flip"]:
            cuts.append((k, k + 2, "        jbsr    wait_sync"))
    T = Translator(prog, labels, sym, cuts, {"main_loop": "        jbsr    picture_done", "frame_begin": "        jbsr    present"})
    T.late = []
    T.defined = set()
    for k in range(T.n):
        if T.want[k] or k in T.cut: T.defined.update(prog[k].labels)
    T.defined.update(("L0613", "L18c5"))
    text = T.run() + "\n" + "\n".join(T.late)
    ref = lambda n: "%d(%%a5)" % (sym[n] - 0x8000) if sym[n] >= 0x8000 else "%d(%%a4)" % sym[n]
    text = re.sub(r"@(\w+)@", lambda m: ref(m[1]), text)
    head = ["| made by translate.py from your disk: game code, not to be shared"]
    for n, v in sorted(sym.items()): head.append("        .equ    %s_%s,%d" % ("X" if n in aux else "G", n, v))
    open(out, "w").write("\n".join(head) + "\n        .text\n" + text + "\n")
    for a, b, _ in cuts:                    # the hand-written loops leave bx and di alone
        if prog[b - 1].op == "loop" and T.inn[b] & {"bx", "di"}: fail(prog[b], "bx or di is used after a loop")
    with open(out + ".labels", "w") as f:    # for comparing the two runs step by step
        for k in range(T.n):
            if T.want[k]:
                for l in prog[k].labels: f.write("%x %s\n" % (prog[k].addr, l))
    w = sum(T.want); print("translated %d instructions; %d places keep the flags; %d parts left out" % (w, T.saved, len(T.stubs)))
    print("left out:", " ".join(T.stubs))


def cut_loop(prog, L, label):
    """the loops that move all 198 boxes"""
    k = L[label]; j = k
    while prog[j].op != "loop": j += 1
    if len(prog[k].args) == 2 and prog[k + 1].op in ("adc", "sbb"):
        o = prog[k].op
        return (k, j + 1, """        lea     0(%%a4,%%d3.l),%%a0
        lea     0(%%a4,%%d5.l),%%a2
        lsr.w   #1,%%d1
1:      .rept   2
        %s.w   %%d0,(%%a0)+
        move.w  (%%a2),%%d7
        %sx.w  %%d2,%%d7
        move.w  %%d7,(%%a2)+
        .endr
        subq.w  #1,%%d1
        bne.s   1b""" % ((o,) * 2))
    return (k, j + 1, """        lea     0(%%a4,%%d3.l),%%a0
        lsr.w   #1,%%d1
1:      %s.w   %%d0,(%%a0)+
        %s.w   %%d0,(%%a0)+
        subq.w  #1,%%d1
        bne.s   1b""" % ((prog[k].op,) * 2))


if __name__ == "__main__": main(*sys.argv[1:])

"""Extract Vyper's graphics, sounds and text from vyper.img into assets/.

Graphics are exact pixels from the disk.  Sounds are a synthesis of the documented behaviour of the
Mindset sound processor (there is no recording on the disk): good for recognising them, not a reference."""
import math, os, struct, subprocess, sys, wave
sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
import png, unpack
ROOT = unpack.ROOT; A = os.path.join(ROOT, "assets")
img = open(os.path.join(ROOT, "vyper.img"), "rb").read()
M = unpack.modules(img); G = bytearray(M["game"]); T = M["title"]
DS, XS = 0x9180, 0x17E30
# the enemy sprites are stored byte-swapped; the game swaps them at start-up (code 3B0D)
for a in range(DS + 0xBAA0, DS + 0xBAA0 + 2 * 0xC1C, 2): G[a], G[a + 1] = G[a + 1], G[a]
w16 = lambda d, o, n: list(struct.unpack_from("<%dH" % n, d, o))
def out(*p):
    p = os.path.join(A, *p); os.makedirs(os.path.dirname(p), exist_ok=True); return p

# ---------------------------------------------------------------- graphics
SECTOR = [[png.rgb(c) for c in w16(G, DS + 0x1898 + 10 * s, 5)] for s in range(9)]
enemy = [(104,36,26,0xA968,0xA558),(80,28,20,0xBAA0,0xC6BC),(75,26,20,0xBCD0,0xC8EC),(69,24,18,0xBED8,0xCAF4),
         (63,22,16,0xC088,0xCCA4),(58,20,16,0xC1E8,0xCE04),(52,18,14,0xC328,0xCF44),(46,16,12,0xC424,0xD040),
         (40,14,10,0xC4E4,0xD100),(35,12,10,0xC570,0xD18C),(29,10,8,0xC5E8,0xD204),(23,8,6,0xC638,0xD254),
         (18,6,6,0xC668,0xD284),(15,5,4,0xC68C,0xD2A8),(12,4,4,0xC6A0,0xD2BC),(9,3,4,0xC6B0,0xD2CC)]
enemy = [(w, h, s, a + 6 * (i == 0), b + 6 * (i == 0)) for i, (w, h, s, a, b) in enumerate(enemy)]
shots = [[(88,48,22,0x73CA),(64,73,16,0x69A2),(64,73,16,0x6EB6)],[(72,38,18,0x7F1E),(48,59,12,0x7BFE),(48,59,12,0x78DE)],
         [(64,35,16,0x8766),(40,51,10,0x84D2),(40,51,10,0x823E)],[(56,31,14,0x8E0A),(40,45,10,0x8C02),(40,45,10,0x89FA)],
         [(48,26,12,0x9332),(32,37,8,0x91A2),(32,37,8,0x9012)],[(40,20,10,0x97E2),(32,32,8,0x9652),(32,32,8,0x94C2)],
         [(32,17,8,0x9AEE),(24,27,6,0x99EA),(24,27,6,0x98E6)],[(32,13,8,0x9DFA),(24,21,6,0x9CF6),(24,21,6,0x9BF2)],
         [(24,9,6,0x9F9E),(16,16,4,0x9F12),(16,16,4,0x9E86)],[(16,13,4,0xA0B6),(16,10,4,0xA02A)]]
shots = [[(w, h, s, a + 6) for w, h, s, a in r] for r in shots]; shots[-1] += [(10,7,4,0xE2AA),(10,7,4,0xE28E)]
boom = [(w, h, s, a + 6) for w, h, s, a in [(24,20,6,0xAD78),(40,29,10,0xADFC),(32,40,8,0xAF84),(32,32,8,0xB10C),(64,51,16,0xB294),(80,57,20,0xB618)]]
def px(w, h, s, a, base=DS): return png.unpack(G, base + a, s, w, h, 2)
def sheet(path, rows, pal, scale=3, gap=3, trans=None):
    """rows of pictures -> one PNG; background is colour index 4 (grey)"""
    width = max(sum(len(p[0]) + gap for p in r) for r in rows) + gap; o = [[4] * width for _ in range(gap)]
    for r in rows:
        H = max(map(len, r)); band = [[4] * width for _ in range(H + gap)]; x = gap
        for p in r:
            for y, l in enumerate(p): band[y][x:x + len(l)] = l
            x += len(p[0]) + gap
        o += band
    png.write(path, width, len(o), o, list(pal[:4]) + [(96, 96, 96)], scale, trans)
def graphics():
    P = SECTOR[0]; s0 = lambda n: out("graphics", n)
    sheet(s0("enemy_going.png"), [[px(w,h,s,a) for w,h,s,a,b in enemy[:4]], [px(w,h,s,a) for w,h,s,a,b in enemy[4:]]], P)
    sheet(s0("enemy_coming.png"), [[px(w,h,s,b) for w,h,s,a,b in enemy[:4]], [px(w,h,s,b) for w,h,s,a,b in enemy[4:]]], P)
    sheet(s0("enemy_shots.png"), [[px(*p) for p in r] for r in shots], P, 2)
    sheet(s0("explosions.png"), [[px(*p) for p in boom]], P)
    X = lambda *p: px(*p, XS)
    sheet(s0("panel.png"), [[X(80,40,20,0x3B88), px(38,36,10,0x4A2), X(8,4,2,0x391C), px(19,15,6,0x3FC)],
          [[r[d*16:d*16+10] for r in X(160,8,40,0x39F2)] for d in range(10)],
          [px(16,9,4,0x844+36*i) for i in range(9)] + [px(16,9,4,0xE450)]], P)
    sheet(s0("weapon_shots.png"), [[X(24,172,6,0x401C), X(24,41,6,0x3F12), X(56,26,14,0x44BE)]], P)
    # palettes: one row per sector, then the four "death" palettes and the hit flash
    allp = [w16(G, DS+0x1898+10*s, 5) for s in range(9)] + [w16(G, DS+0x1870+10*s, 5) for s in range(4)] + [w16(G, DS+0x18F2, 5)]
    cols = []; rows = []
    for p in allp:
        for c in p:
            if png.rgb(c) not in cols: cols.append(png.rgb(c))
        rows += [sum(([cols.index(png.rgb(c))] * 16 for c in p), [])] * 10
    png.write(s0("palettes.png"), 80, len(rows), rows, cols, 3)
    with open(out("graphics", "palettes.txt"), "w") as f:
        f.write("palette words: IRGB nibble for an RGBI monitor, then BBBGGGRRR for a TV; colours 0-3 and border\n")
        for i, p in enumerate(allp): f.write("%-9s %s\n" % ("sector %d" % i if i < 9 else "death %d" % (i-9) if i < 13 else "hit", " ".join("%04x" % c for c in p)))
    # title picture
    d = M["picture"]; o = bytearray(); i = 0x80
    while len(o) < 32000: o += bytes([d[i]]) * d[i+1]; i += 2
    pal = w16(d, 2, 16); rows = png.unpack(o, 0, 160, 320, 200, 4)
    png.write(s0("title_tv.png"), 320, 200, rows, [png.rgb(c) for c in pal], 2)
    png.write(s0("title_rgbi.png"), 320, 200, rows, [png.rgbi(c) for c in pal], 2)

# ---------------------------------------------------------------- sound
RATE = 24000
SINE = [math.sin(2 * math.pi * i / 256) for i in range(256)]
def lowpass(x):
    """6th-order Butterworth at 3.58 kHz, the machine's output filter"""
    w = 2 * math.pi * 3580 / RATE; c = math.cos(w)
    for q in (0.5176, 0.7071, 1.9319):
        al = math.sin(w) / (2 * q); a0 = 1 + al; b0 = (1 - c) / 2 / a0; b1 = 2 * b0; a1 = -2 * c / a0; a2 = (1 - al) / a0
        x1 = x2 = y1 = y2 = 0.0; o = []
        for v in x:
            y = b0 * v + b1 * x1 + b0 * x2 - a1 * y1 - a2 * y2; x2, x1, y2, y1 = x1, v, y1, y; o.append(y)
        x = o
    return x
class CSP:
    """Register-level model of sound modes 1 (4 voices) and 2 (3 voices + noise + sine masks)"""
    BYTES = [(0,),(1,),(2,3),(4,5),(6,7),(8,9),(10,),(11,),(12,),(13,),(14,15),(16,17),(18,19),(20,),(21,22,23),(24,25)]
    def __init__(s, mode):
        s.mode = mode; s.r = [0]*26; s.n = 4 if mode == 1 else 3; s.f = [0]*4; s.v = [0]*4; s.ph = [0.0]*4
        s.up = [True]*4; s.env = [False]*4; s.lfo = [0.0]*8; s.t = 0.0; s.nt = 0.0; s.rnd = 0x1234; s.nz = 0
        # the documented mode 1 divisor is 6.5536; recordings cited in Mindset_Rust/docs/ACCURACY.md give 243.1 Hz for count 1620
        s.div = 1620 / 243.1 if mode == 1 else 8.0282
    def write(s, mask, regs):
        for b in range(16):
            if mask >> b & 1:
                for i in s.BYTES[b]: s.r[i] = regs[i]
                if 2 <= b <= 5 and b - 2 < s.n: s.f[b-2] = regs[2*b-2] | regs[2*b-1] << 8
                if 6 <= b <= 9: s.v[b-6] = regs[b+4]
                if b == 0:
                    for k in range(4):
                        if regs[0] >> (2*k) & 1: s.env[k] = True; s.up[k] = True
                        else: s.env[k] = False
    def run(s, secs, o):
        r = s.r
        for _ in range(int(secs * RATE)):
            s.t += 1 / RATE
            if s.t >= .0032:
                s.t -= .0032
                for k in range(s.n):
                    if s.env[k]:
                        a, d = r[14+2*k], r[15+2*k]
                        if s.up[k]:
                            if s.v[k] + a > 255: s.up[k] = False
                            else: s.v[k] += a
                        elif s.v[k] - d < 0 or not d: s.env[k] = False
                        else: s.v[k] -= d
                    if k < 2 and r[1] >> (6+k) & 1: s.f[k] = (s.f[k] + (r[22+2*k] | r[23+2*k] << 8)) & 0xFFFF
            s.nt += 1 / RATE
            if s.nt >= 1e-4: s.nt -= 1e-4; s.rnd = (s.rnd >> 1) ^ (-(s.rnd & 1) & 0xB400); s.nz = s.rnd & 255
            mix = 0.0
            for k in range(s.n):
                f = s.f[k]; v = s.v[k]
                if k < 2 and r[1] >> (4+k) & 1:
                    s.lfo[k] += r[22+2*k] / .8192 / RATE; f = f & 0xFF00 | int(127.5 + 127.5 * SINE[int(s.lfo[k]*256) & 255])
                if r[1] >> k & 1:
                    s.lfo[4+k] += r[14+2*k] / .8192 / RATE; v = 63.5 + 63.5 * SINE[int(s.lfo[4+k]*256) & 255]
                m = 255
                if s.mode == 2 and k < 2: f ^= (s.nz & r[8+k]) << 8; m = r[20+k]
                if f > 0x7FFF: f = 0xFFFF - f
                if not f: continue
                s.ph[k] = (s.ph[k] + f / s.div / RATE) % 1.0
                mix += SINE[int(s.ph[k]*256) & m] * v / 255
            o.append(mix / s.n)
def save(name, x):
    x = lowpass(x); pk = max(max(map(abs, x)), 1e-9); g = 29000 / pk
    with wave.open(out("audio", name + ".wav"), "wb") as w:
        w.setnchannels(1); w.setsampwidth(2); w.setframerate(RATE)
        w.writeframes(b"".join(struct.pack("<h", max(-32767, min(32767, int(v * g)))) for v in x))
NAMES = "new_sector scanner_unfold fuel_out target_destroyed explosion weapon_hit enemy_shot_hum player_hit laser missile_launch " \
        "wall_crash climb_limit scrape enemy_killed_or_exploding target_already_hit scanner_open tunnel_shot tunnel_hit fuel_gauge scanner_toggle " \
        "enemy_hum engine opening_emblem".split()
NOTE = lambda hz: "-" if hz < 20 else (lambda n: "C C# D D# E F F# G G# A A# B".split()[n % 12] + str(n // 12 - 1))(round(69 + 12 * math.log2(hz / 440)))
def sound():
    # theme: 12 patterns x 3 voices x 8 {frequency count, ticks}; a tick is 0.15 s (timed delay loop)
    TICK = .15; ev = {}; lines = ["tick = about 0.15 s; note names from count/6.664 Hz; number = length in ticks", ""]
    for p in range(12):
        lines.append("pattern %d" % (p + 1))
        for v in range(3):
            n = w16(T, 0x14C + 96*p + 32*v, 16); t = 0; l = []
            while t < 8:
                f, d = n[2*t], max(n[2*t+1], 1); ev.setdefault(p*8 + t, []).append((v, f)); l.append("%s:%d" % (NOTE(f/6.664), d)); t += d
            lines.append("  voice %d  %s" % (v + 1, " ".join(l)))
    open(out("audio", "theme_score.txt"), "w").write("\n".join(lines) + "\n")
    c = CSP(1); o = []; regs = list(T[0x118:0x132]); c.write(0xFFFF, regs)
    for t in range(96):
        m = 0
        for v, f in ev.get(t, []): regs[2+2*v] = f & 255; regs[3+2*v] = f >> 8; m |= 1 | 4 << v
        if m: c.write(m, regs)
        c.run(TICK, o)
    save("theme", o)
    # effects: run the game's own sound engine and play the register writes it makes, ten a second
    b = os.path.join(ROOT, "build/sfx"); os.makedirs(b, exist_ok=True); exe = os.path.join(ROOT, "build/vyrun")
    subprocess.run(["cc", "-O2", "-w", "-o", exe, os.path.join(ROOT, "tools/vyrun.c")], check=True)
    subprocess.run([exe, os.path.join(ROOT, "vyper.img"), b, "1202", "210:key=1c0d 1100:key=3920 1200:sfx"], check=True, capture_output=True)
    log = {}
    for l in open(b + "/sfx.log"):
        q = l.split(); log.setdefault(int(q[0]), []).append((int(q[2], 16), [int(x, 16) for x in q[3:]]))
    for k, ws in sorted(log.items()):
        c = CSP(2); o = []; hum = k in (7, 21, 22)          # these repeat for as long as they are requested
        for m, regs in (ws[:-1] * 15 if hum else ws): c.write(m, regs); c.run(.1, o)
        save("sfx_%02d_%s" % (k, NAMES[k-1]), o)

# ---------------------------------------------------------------- text
def text():
    def recs(d, a):
        o = []
        while d[a] != 0xFF and len(o) < 200:
            c, r = d[a], d[a+1]; e = a + 2; s = ""
            while d[e] not in (0xC7, 0xFF): s += chr(d[e]) if 32 <= d[e] < 127 else "\\x%02x" % d[e]; e += 1
            o.append("%2d,%2d  %s" % (c, r, s)); a = e + (d[e] == 0xC7)
        return o
    def strings(d, n=5):
        o = []; i = 0
        while i < len(d):
            j = i
            while j < len(d) and 32 <= d[j] < 127: j += 1
            if j - i >= n: o.append((i, d[i:j].decode()))
            i = j + 1
        return o
    with open(out("text", "text.txt"), "w") as f:
        f.write("ENDING (column,row  text), game data 0000\n" + "\n".join(recs(G, DS)) + "\n\nTITLE STAGE strings\n")
        f.write("\n".join("%04x %s" % x for x in strings(T[:0x118]) + [(a, s) for a, s in strings(T[0x850:]) ]))
        f.write("\n\nBOOT SECTOR strings\n" + "\n".join("%04x %s" % x for x in strings(M["boot"])))
        f.write("\n\nGAME press text, data 56B2\n" + "\n".join("%04x %s" % x for x in strings(G[DS+0x56B2:DS+0x5800], 4)) + "\n")

if __name__ == "__main__": graphics(); sound(); text()

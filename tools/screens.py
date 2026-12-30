"""Run the disk in tools/vyrun.c and save screenshots to assets/screens/ (sector number is poked to visit each one)."""
import glob, os, subprocess, sys
sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
import render, unpack, raw2png
R = unpack.ROOT; B = os.path.join(R, "build/run"); O = os.path.join(R, "assets/screens")
os.makedirs(B, exist_ok=True); os.makedirs(O, exist_ok=True)
subprocess.run(["cc", "-O2", "-w", "-o", R + "/build/vyrun", R + "/tools/vyrun.c"], check=True)
for f in glob.glob(B + "/*.raw"): os.remove(f)
def run(n, cmds): subprocess.run([R + "/build/vyrun", R + "/vyper.img", B, str(n), " ".join(cmds)], check=True, capture_output=True)
P = lambda f, a, v: "%d:poke=a28:%s=%x" % (f, a, v)
start = ["210:key=1c0d", "1100:key=3920"]                       # Return leaves the title, Space starts a game
for k in range(9):
    run(1510, start + [P(1150, "556a", k), P(1150, "54d2", k * 10)] + ["%d:shot=s%d%d" % (f, k, i) for i, f in enumerate((1330, 1420, 1500))])
fuel = start + [P(f, "54fe", 2400) for f in range(1300, 3000, 20)]
run(1600, fuel + [P(1330, "5502", 0xFFFF)] + ["%d:shot=g%04d" % (f, f) for f in range(1340, 1600, 50)])
run(2400, fuel + ["1400:go=2608"] + ["%d:shot=h%04d" % (f, f) for f in range(1420, 2400, 160)])
def S(n, g):
    f = sorted(glob.glob(B + "/" + g)); raw2png.sheet(f, os.path.join(O, n + ".png"))
    for look in ("composite", "monitor"): render.sheet(f, os.path.join(O, "%s_%s.png" % (n, look)), look, 4)     # as in the players; 4: the border
S("sectors_0_to_8", "s*.raw"); S("exit_gate", "g*.raw"); S("tunnel", "h*.raw")

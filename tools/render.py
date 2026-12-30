"""Pictures and sounds as the players make them, through tools/render.c."""
import os, subprocess, sys
sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
import png, unpack
EXE = os.path.join(unpack.ROOT, "build", "render")
def run(*a, input=None):
    if not run.made:
        subprocess.run(["cc", "-O2", "-w", "-o", EXE, os.path.join(unpack.ROOT, "tools", "render.c"), "-lm"], check=True); run.made = True
    return subprocess.run([EXE, *a], input=input and input.encode(), stdout=subprocess.PIPE, check=True).stdout
run.made = False
def sheet(files, out, look, border, cols=3):
    """Contact sheet of screenshots; look: tv, composite or monitor.  border: number of the border's colour."""
    W = 640 * 3; ims = [run("picture", f, str(border), look) for f in files]; gap = bytes(8 * 3); rows = []
    while len(ims) % cols: ims.append(bytes(W * 200))
    for r in range(0, len(ims), cols):
        rows += [gap.join(im[y*W:y*W+W] for im in ims[r:r+cols]) for y in range(200)]
        if r + cols < len(ims): rows += [bytes(len(rows[0]))] * 4
    png.write_rgb(out, len(rows[0]) // 3, rows, 2)

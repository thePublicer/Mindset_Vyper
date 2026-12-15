import sys, os, struct
sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
import png
def conv(a, b, scale=2):
    d = open(a, "rb").read(); p = struct.unpack("<17H", d[64000:])
    png.write(b, 320, 200, [list(d[y*320:y*320+320]) for y in range(200)], [png.rgb(x) for x in p[:16]], scale)
def sheet(files, out, cols=3):
    """Contact sheet (each picture keeps its own palette)."""
    pal=[(0,0,0)]; ims=[]
    for f in files:
        d=open(f,"rb").read(); m=[]
        for x in struct.unpack("<16H",d[64000:64032]):
            c=png.rgb(x)
            if c not in pal: pal.append(c)
            m.append(pal.index(c))
        ims.append([[m[c] for c in d[y*320:y*320+320]] for y in range(200)])
    while len(ims)%cols: ims.append([[0]*320]*200)
    rows=[]
    for r in range(0,len(ims),cols):
        for y in range(200): rows.append(sum((im[y]+[0]*4 for im in ims[r:r+cols]),[]))
        rows+=[[0]*(324*cols)]*4
    png.write(out, 324*cols, len(rows), rows, pal)
if __name__=="__main__":
    if sys.argv[1]=="-s": sheet(sys.argv[3:], sys.argv[2])
    else: conv(sys.argv[1], sys.argv[2])

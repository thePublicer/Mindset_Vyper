"""Assemble a .s file with the system clang and return the raw .text bytes."""
import subprocess, struct, tempfile, os


def assemble(path, cwd=None):
    o = tempfile.mktemp(suffix=".o")
    r = subprocess.run(["clang", "-target", "i386-none-elf", "-c", "-x", "assembler", path, "-o", o],
                       capture_output=True, text=True, cwd=cwd)
    if r.returncode:
        raise SystemExit(r.stderr[:6000])
    e = open(o, "rb").read(); os.unlink(o)
    shoff, = struct.unpack_from("<I", e, 32); n, si = struct.unpack_from("<HH", e, 48)
    S = [struct.unpack_from("<10I", e, shoff + 40 * i) for i in range(n)]
    nm = lambda s: e[S[si][4] + s[0]:].split(b"\0")[0]
    if any(nm(s) == b".rel.text" for s in S):
        raise SystemExit(path + ": unresolved relocations")
    t = next(s for s in S if nm(s) == b".text")
    return e[t[4]:t[4] + t[5]]

"""Writes a Windows .ico of the app icon (a 256x256 PNG inside an icon container)."""
import os, struct, subprocess, sys, tempfile
here = os.path.dirname(os.path.abspath(__file__)); t = os.path.join(tempfile.mkdtemp(), "i.png")
subprocess.run([sys.executable, os.path.join(here, "..", "macos", "icon.py"), t, "4"], check=True)
p = open(t, "rb").read()
open(sys.argv[1], "wb").write(struct.pack("<3H4B2H2I", 0, 1, 1, 0, 0, 0, 0, 1, 32, len(p), 22) + p)

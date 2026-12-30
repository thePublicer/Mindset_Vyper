"""check.py PLAYER [--window]: run the player on our own test disk and check its picture, keys and sound."""
import array, json, math, os, shutil, struct, subprocess, sys, tempfile, zlib
here = os.path.dirname(os.path.abspath(__file__)); player = os.path.abspath(sys.argv[1])
d = tempfile.mkdtemp(); disk = os.path.join(d, "test.img")
subprocess.run([sys.executable, os.path.join(here, "testdisk.py"), disk], check=True)
def run(*a):
    r = subprocess.run([player, *a], stdout=subprocess.PIPE, stderr=subprocess.STDOUT, timeout=120)
    print(r.stdout.decode(errors="replace").strip())
    if r.returncode: sys.exit("player failed with code %d" % r.returncode)
run("--test", disk, "5", d, "2:shot=before 3:key=1c0d 4:shot=after")
def crc(n): return zlib.crc32(open(os.path.join(d, n + ".raw"), "rb").read())
def need(what, ok):
    print(("ok    " if ok else "WRONG ") + what)
    if not ok: need.bad = True
need.bad = False
need("picture %08x" % crc("before"), crc("before") == 0xBEA73C1C)
need("picture after a key %08x" % crc("after"), crc("after") == 0x2702A1BA)
s = array.array("h"); s.frombytes(open(os.path.join(d, "test.wav"), "rb").read()[44:])
if sys.byteorder == "big": s.byteswap()
s = s[48000:4 * 48000]; hz = sum(a < 0 <= b for a, b in zip(s, s[1:])) / 3; rms = math.sqrt(sum(x * x for x in s) / len(s))
movie = os.path.join(d, "test.vtas"); m = open(movie).read()
need("movie of the run: " + m.split()[-1], m.split()[-1] == "aa4191e3")          # the same sum on every system
run("--replay", disk, movie)
open(movie, "w").write(m.replace(" key=1c0d", ""))
need("a changed movie is noticed", subprocess.run([player, "--replay", disk, movie], stdout=subprocess.DEVNULL).returncode == 1)
if shutil.which("ffmpeg") and shutil.which("ffprobe"):                         # the movie as a video: every field is a picture, and the sound is as long
    open(movie, "w").write(m); mp4 = os.path.join(d, "test.mp4"); run("--video", disk, movie, mp4)
    probe = subprocess.run(["ffprobe", "-v", "error", "-count_frames", "-show_entries", "stream=codec_name,width,height,r_frame_rate,nb_read_frames,duration", "-of", "json", mp4], stdout=subprocess.PIPE, check=True).stdout
    v, a = json.loads(probe)["streams"]
    need("video %s %dx%d, %s pictures" % (v["codec_name"], v["width"], v["height"], v["nb_read_frames"]), (v["codec_name"], v["width"], v["height"], v["r_frame_rate"], v["nb_read_frames"]) == ("h264", 1360, 1008, "60/1", "300"))
    need("its sound %s, %s s" % (a["codec_name"], a["duration"]), a["codec_name"] == "aac" and abs(float(a["duration"]) - 5) < .05)
    pcm = array.array("h"); pcm.frombytes(subprocess.run(["ffmpeg", "-v", "error", "-i", mp4, "-f", "s16le", "-ac", "1", "-"], stdout=subprocess.PIPE, check=True).stdout)
    if sys.byteorder == "big": pcm.byteswap()
    pcm = pcm[48000:4 * 48000]; level = math.sqrt(sum(x * x for x in pcm) / len(pcm)); need("its level %.0f" % level, abs(level - rms) < rms * .05)
    need("a video that is there is kept", subprocess.run([player, "--video", disk, movie, mp4], stdout=subprocess.DEVNULL, stderr=subprocess.DEVNULL).returncode == 1)
    need("nothing left over", not [f for f in os.listdir(d) if f.startswith("test.mp4.")])
elif os.environ.get("VYPER_NEED_FFMPEG"): need("ffmpeg is here to test the video", False)
else: print("      (no ffmpeg here, so no video is tested)")
h = subprocess.run([player, "--help"], stdout=subprocess.PIPE, timeout=20)
need("help", h.returncode == 0 and all(w in h.stdout.decode() for w in ("--replay", "--video", "--help", "ffmpeg")))
need("an unknown option is refused", subprocess.run([player, "--nonsense"], stderr=subprocess.DEVNULL, timeout=20).returncode == 1)
need("tone %.1f Hz, level %.0f" % (hz, rms), abs(hz - 441.7) < 2 and abs(rms - 3239) < 65)
if "--window" in sys.argv:
    bmp = os.path.join(d, "window.bmp"); run("--selftest", disk, "4", bmp)
    need("window picture saved", os.path.getsize(bmp) > 100000)
sys.exit(1 if need.bad else 0)

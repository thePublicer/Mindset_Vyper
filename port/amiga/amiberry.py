#!/usr/bin/env python3
"""Run the Amiga version in the Amiberry emulator from the command line: no window, no sound, as fast as it goes.

    python3 port/amiga/amiberry.py battle N...    time the recorded battle of sectors N (build.sh must have made them)
    python3 port/amiga/amiberry.py play N         title, new game, gate, tunnel, next sector, crash, title again
    python3 port/amiga/amiberry.py disk N KICK    start the disk with your own Kickstart 1.3 ROM

A plain A500: 68000, 512 KB, PAL.  Amiberry gets settings of its own in build/amiga/amiberry, so yours stay as they are.
AMIBERRY=path names the program when it is not in /Applications or on the PATH."""
import fcntl, os, re, shutil, socket, subprocess, sys, time

ROOT = os.path.abspath(os.path.join(os.path.dirname(os.path.abspath(__file__)), "../.."))
BUILD = os.path.join(ROOT, "build/amiga")
MAC = "/Applications/Amiberry.app/Contents/MacOS/Amiberry"
CONFIG = """use_gui=no
chipset=ocs
chipmem_size=1
bogomem_size=0
fastmem_size=0
cpu_model=68000
cpu_speed=real
cpu_compatible=true
cpu_cycle_exact=true
blitter_cycle_exact=true
cycle_exact=true
immediate_blits=false
ntsc=false
floppy_speed=100
joyport0=mouse
joyport1=none
sound_output=none
warp=true
"""
DGROUP = 0xa280                         # where game_memory begins in the Mindset's memory


class Machine:
    def __init__(self, sector, name, rom=None, disk=None, **pokes):
        self.dir = os.path.join(BUILD, "amiberry", f"{name}{sector}")
        os.makedirs(self.dir, exist_ok=True)
        built = os.path.join(BUILD, f"s{sector}")
        self.names = {}
        for line in open(os.path.join(built, "symbols.txt")):
            at, _, symbol = line.split()
            self.names[symbol] = int(at, 16)
        if not rom:
            rom = os.path.join(self.dir, "rom.bin")
            image = bytearray(open(os.path.join(built, "rom.bin"), "rb").read())
            program = open(os.path.join(built, "vyper.prg"), "rb").read()
            start = image.index(program[:64])
            for symbol, value in pokes.items():
                at = start + self.names[symbol] - 0x20000
                image[at:at + 2] = value.to_bytes(2, "big")
            open(rom, "wb").write(image)
        config = os.path.join(self.dir, "a500.uae")
        open(config, "w").write(CONFIG)
        log = os.path.join(self.dir, "log.txt")
        env = dict(os.environ, HOME=self.dir, CFFIXED_USER_HOME=self.dir)
        for system in "VIDEO", "AUDIO":
            env[f"SDL_{system}_DRIVER"] = env[f"SDL_{system}DRIVER"] = "dummy"
        program = os.environ.get("AMIBERRY") or (MAC if os.path.exists(MAC) else shutil.which("amiberry"))
        if not program:
            sys.exit("Amiberry not found; name it with AMIBERRY=path")
        run = [program, "-G", "--log", "-f", config, "-r", rom] + (["-0", disk] if disk else [])
        turn = open(os.path.join(BUILD, "amiberry", "turn"), "w")
        fcntl.flock(turn, fcntl.LOCK_EX)    # two that start at the same moment take the same socket
        self.process = subprocess.Popen(run, env=env, stdin=subprocess.DEVNULL, stdout=open(log, "w"), stderr=subprocess.STDOUT)
        for _ in range(200):
            time.sleep(0.05)
            found = re.search(r"IPC: Listening on (\S+)", open(log, errors="replace").read())
            if found:
                break
        else:
            self.stop()
            sys.exit(f"Amiberry opened no control socket, see {log}")
        turn.close()
        self.path = found[1]
        self.log = log

    def __enter__(self):
        return self

    def __exit__(self, *_):
        self.stop()

    def stop(self):
        self.process.terminate()
        try:
            self.process.wait(5)
        except subprocess.TimeoutExpired:
            self.process.kill()

    def __call__(self, *words):
        with socket.socket(socket.AF_UNIX) as s:
            s.settimeout(20)
            s.connect(self.path)
            s.sendall(("\t".join(map(str, words)) + "\n").encode())
            answer = b""
            while not answer.endswith(b"\n"):
                more = s.recv(65536)
                if not more:
                    break
                answer += more
        fields = answer.decode().rstrip("\n").split("\t")
        if fields[0] != "OK":
            raise RuntimeError(f"{words}: {fields}")
        return fields[1:]

    def at(self, symbol):
        if symbol in self.names:
            return self.names[symbol]
        return self.names["game_memory"] + self.names["G_" + symbol]

    def read(self, symbol, size=2, signed=False):
        at = symbol if isinstance(symbol, int) else self.at(symbol)
        return int.from_bytes(bytes.fromhex(self("READ_MEM_BLOCK", hex(at), size)[0]), "big", signed=signed)

    def write(self, symbol, value):
        self("WRITE_MEM_BLOCK", hex(self.at(symbol)), value.to_bytes(2, "big").hex())

    def halted(self):
        return re.search(r"CPU halted.*", open(self.log, errors="replace").read())

    def until(self, test, seconds, what):
        end = time.time() + seconds
        while time.time() < end:
            if self.halted():
                raise RuntimeError(f"{what}: {self.halted()[0]}")
            if test():
                return
            time.sleep(0.05)
        self("SCREENSHOT", os.path.join(self.dir, "stuck.png"))
        raise RuntimeError(f"{what}: nothing after {seconds} s")


def battle(sector):
    with Machine(sector, "battle", skip_title=1) as m:
        m.until(lambda: m.read("count") and m.read("number") == m.read("count"), 120, "battle")
        time.sleep(0.3)
        n = m.read("count")
        ms = lambda ticks: ticks / 709.379
        print(f"sector {sector}: {n} pictures, {m.read('wrong')} wrong, average {ms(m.read('ticks', 4)) / n:.1f} ms, "
              f"slowest {ms(m.read('slowest', 4)):.1f} ms, {m.read('late')} over 100 ms", flush=True)


def play(sector):
    """The pilot sets the stick in memory at each place where the program would read it (Amiberry takes no stick for port 2 this way)."""
    with Machine(sector, "play", read_stick=0x4e75) as m:
        stopped = lambda: "stopped=1" in m("DEBUG_STATUS")
        shot = lambda name: m("SCREENSHOT", os.path.join(m.dir, name + ".png"))

        def toward(x, want, room, less, more):
            return less if x < want - room else more if x > want + room else 0

        m("SET_BREAKPOINT", hex(m.at("music_on")))
        m.until(stopped, 30, "title")
        print(f"title after {m.read('field_now') / 50:.1f} s")
        m("CLEAR_BREAKPOINT", "ALL")
        m("DEBUG_CONTINUE")
        time.sleep(0.5)
        shot("title")
        m("SEND_KEY", 0x40, 1)
        time.sleep(0.2)
        m("SEND_KEY", 0x40, 0)
        m.until(lambda: m.read("flying") == 1, 20, "new game")
        was, part, first, turned, places = None, None, m.read("sector"), 0, {}
        begin = time.time()
        n = seen = 0
        while True:
            if time.time() > begin + 100 or m.process.poll() is not None:
                shot("stuck")
                raise RuntimeError(f"still {part}")
            low = m.at("tunnel_x") - 0x1000     # all at once: each question costs time
            block = bytes.fromhex(m("READ_MEM_BLOCK", hex(low), 0x1800)[0])
            flags = m.at("restart_request")
            state_block = bytes.fromhex(m("READ_MEM_BLOCK", hex(flags), 0x100)[0])

            def get(symbol, add=0, signed=False):
                at = m.at(symbol) + add
                data, base = (state_block, flags) if at < flags + 0x100 else (block, low)
                return int.from_bytes(data[at - base:at - base + 2], "big", signed=signed)
            now, front = m.read("field_now"), m.read("front", 4)
            state, wiping, here = (get(v) for v in ("game_state", "wiping_in", "sector"))
            z = get("tunnel_z", 0, True)
            tunnel = z < 0
            name = ("ended" if state >= 0x270f else "opening" if state == 0x23 else "crash" if state else "tunnel" if tunnel else "wipe" if wiping else "flight") + f" {here}"
            if name != part:
                if part:
                    p = places[part]
                    if p:
                        print(f"{part}: {len(p)} pictures, {sum(p) / len(p):.1f} fields each, most {max(p)}, {sum(x > 5 for x in p)} over 5", flush=True)
                part = name
                places[part] = []
                shot(name.replace(" ", ""))
                was = None
                if name.startswith("ended"):
                    break
            if front != turned:
                n += 1
                if was is not None:
                    places[part].append((now - was) & 0xffff)
                was, turned = now, front
            if len(places[part]) == 60:
                shot(name.replace(" ", "") + "b")
            at = get("tunnel_pos") if tunnel else 0
            x, y = (get(v, at, True) for v in ("tunnel_x", "tunnel_y"))
            stick = 0x3f & ~toward(x, -14050 if not tunnel and z > 700 else -1500, 500 if tunnel else 300, 4, 8)
            if tunnel or z < 900:
                stick &= ~toward(y, -650, 200 if tunnel else 100, 1, 2)
            if n % 4 < 2:
                stick &= ~16
            if here == first and not state:
                m.write("targets_destroyed", 0xffff)    # the gate opens
                if get("fuel") < 1500:
                    m.write("fuel", 2400)
            if here != first and not wiping and not state and len(places[part]) > 60:
                m.write("fuel", 40)
            if os.environ.get("SAY") and n % 50 == 0 and front != seen:
                print(f"{time.time() - begin:.1f} s: stop {n}, {name}, x {x} y {y} z {z} at {at}, field {now}", flush=True)
            seen = front
            m.write("stick", 0x3f00 | stick)
        print("reached sector", m.read("sector"), "and the end of the game")


def disk(sector, kick):
    with Machine(sector, "disk", rom=os.path.abspath(kick), disk=os.path.join(BUILD, f"vyper-test-{sector}.adf")) as m:
        program = open(os.path.join(BUILD, f"s{sector}", "vyper.prg"), "rb").read()
        begin = time.time()
        m.until(lambda: bytes.fromhex(m("READ_MEM_BLOCK", hex(0x20000), 64)[0]) == program[:64], 60, "loading")
        m("SET_BREAKPOINT", hex(m.at("music_on")))
        m.until(lambda: "stopped=1" in m("DEBUG_STATUS"), 60, "title")
        m("CLEAR_BREAKPOINT", "ALL")
        m("DEBUG_CONTINUE")
        time.sleep(0.5)
        m("SCREENSHOT", os.path.join(m.dir, "title.png"))
        print(f"sector {sector}: the disk starts, loads and shows the title ({time.time() - begin:.0f} s here)")


if __name__ == "__main__":
    what, rest = (sys.argv[1], sys.argv[2:]) if len(sys.argv) > 2 else ("", [])
    if what == "battle":
        for n in rest:
            battle(int(n))
    elif what == "play":
        play(int(rest[0]))
    elif what == "disk" and len(rest) > 1:
        disk(int(rest[0]), rest[1])
    else:
        sys.exit(__doc__)

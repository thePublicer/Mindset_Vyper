# Vyper on an Amiga 500: flight and battle

A prototype for a stock Amiga 500 (68000 at 7 MHz, 512 KB). It has the flight over a sector: scenery, enemies, targets, shots, missiles,
crashes, scanner, gauges, score and sound. It first repeats a recorded battle of 300 pictures and times it, then you can fly.

Not there yet: the title and its music, starting a new game, the tunnel, the next sector and
the ending. When the flight gets to one of those, the program stops and says so. Fuel never runs out.

    brew install m68k-elf-binutils
    make sources
    sh port/amiga/build.sh 0        # or another sector, 0-8; add "check" to compare with the original on this computer

It needs your own `vyper.img`. What it writes to `build/amiga/` contains the game, so keep it to yourself:

- `vyper-test-0.adf`: a disk that starts by itself
- `vyper-test-0.vamiga`: the same for the [vAmiga](https://dirkwhoffmann.github.io/vAmiga) emulator, as an A500 with 512 KB. No system ROM is needed.

Use a joystick in port 2. After the test, press fire to fly.

## Results (vAmiga 5.1, PAL)

All 2,700 pictures are the same as the original's, dot for dot, panel included. `build.sh N check` also compares the game's memory after
every picture, except what the Amiga keeps in its own form (lists of boxes, the scanner's picture, a few words used only for a moment).

| Sector | Average ms | Slowest ms | Pictures over 100 ms (of 300) |
|---|---|---|---|
| 0 | 84.7 | 155.4 | 69 |
| 1 | 84.0 | 165.8 | 49 |
| 2 | 82.2 | 166.6 | 45 |
| 3 | 84.8 | 177.4 | 48 |
| 4 | 91.4 | 180.0 | 58 |
| 5 | 92.9 | 185.1 | 70 |
| 6 | 89.6 | 172.6 | 71 |
| 7 | 89.4 | 205.6 | 59 |
| 8 | 99.3 | 189.5 | 101 |

The Mindset takes about 100 ms a picture. Sound is included and costs 9 to 16 ms of each; without it the averages were 73 to 84 ms.
The slowest pictures are the first, when sprites must be converted, and those where a new sound begins in a full scene.
Sectors 4 to 7 were timed just before the last change, which shortened the slowest pictures in the others and left the averages alone.

Sound was compared with the model of the original's sound chip (`port/csp.h`), which got the same settings at the same moments. Over the
battles the level is within 0.1 dB, and within 0.8 dB in each band up to 2,500 Hz; above that the Amiga is about 1.5 dB louder, before its own
output filter. Each of the 23 sounds by itself is within 0.6 dB.

Not tested: the sound by ear, a real Amiga, starting from the disk, NTSC.

## How it works

`translate.py` turns the game's own flight code, from the source that `make sources` makes out of your disk, into 68000 code. It follows
registers and flags to leave out what nobody reads. The rest is written by hand, in `vyper.s`:

- Four colours are two bit planes, interleaved. The blitter fills each box; the 68000 works out the next one meanwhile.
- Enemies go between the boxes by distance, as in the original.
- Sprites are converted to bit planes when first needed, with a mask, and kept in 128 KB. The missile's outline is new every time.
- The original does not check where it draws that outline. Now and then it clears dots in the enemies' pictures; this does too.
- The Mindset's sound chip goes round a loop of three voices 8,154 times a second, so that is the sample rate here. An interrupt mixes 160
  samples at a time, the same for left and right. Envelopes, sweeps and wobbles move once in 32 samples, as in the original.
- Noisy voices that stay the same, such as the engine's hum, are made once, as loops of half a second, and played by the other two channels.
- Left out: a voice that is off is very faintly heard in the original, through the voice before it.
- The game's memory is kept with the bytes of each word swapped, so that its words are ordinary 68000 words.

| File | What it is |
|---|---|
| `translate.py` | 80186 flight code to 68000 |
| `vyper.s` | start, test, scenery, and the Mindset's graphics calls |
| `capture.c` | records the battle from your disk |
| `run68.c` | runs the Amiga program beside the recording and compares pictures, memory and sound; can also play the 23 sounds and fly freely |
| `boot.s`, `disk.py` | the self-starting disk |
| `rom.s` | starts the test in an emulator without a system ROM |

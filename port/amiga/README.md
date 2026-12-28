# Vyper on an Amiga 500: flight and battle

A prototype for a stock Amiga 500 (68000 at 7 MHz, 512 KB). It has the flight over a sector: scenery, enemies, targets, shots, missiles,
crashes, scanner, gauges and score. It first repeats a recorded battle of 300 pictures and times it, then you can fly.

Not there yet: sound (its rules run and are timed, but nothing is heard), the title, starting a new game, the tunnel, the next sector and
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
| 0 | 75.4 | 145.9 | 36 |
| 1 | 75.3 | 155.8 | 28 |
| 2 | 72.5 | 148.6 | 20 |
| 3 | 73.3 | 149.5 | 24 |
| 4 | 78.5 | 157.4 | 27 |
| 5 | 80.0 | 153.9 | 35 |
| 6 | 76.1 | 155.8 | 34 |
| 7 | 76.1 | 153.9 | 32 |
| 8 | 83.8 | 162.6 | 46 |

The Mindset takes about 100 ms a picture. The slowest picture is always the first, when every sprite must be converted.

Not tested: a real Amiga, starting from the disk, NTSC.

## How it works

`translate.py` turns the game's own flight code, from the source that `make sources` makes out of your disk, into 68000 code. It follows
registers and flags to leave out what nobody reads. The rest is written by hand, in `vyper.s`:

- Four colours are two bit planes, interleaved. The blitter fills each box; the 68000 works out the next one meanwhile.
- Enemies go between the boxes by distance, as in the original.
- Sprites are converted to bit planes when first needed, with a mask, and kept in 128 KB. The missile's outline is new every time.
- The original does not check where it draws that outline. Now and then it clears dots in the enemies' pictures; this does too.
- The game's memory is kept with the bytes of each word swapped, so that its words are ordinary 68000 words.

| File | What it is |
|---|---|
| `translate.py` | 80186 flight code to 68000 |
| `vyper.s` | start, test, scenery, and the Mindset's graphics calls |
| `capture.c` | records the battle from your disk |
| `run68.c` | runs the Amiga program beside the recording and stops at the first difference |
| `boot.s`, `disk.py` | the self-starting disk |
| `rom.s` | starts the test in an emulator without a system ROM |

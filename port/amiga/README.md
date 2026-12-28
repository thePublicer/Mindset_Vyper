# Vyper on an Amiga 500: a speed test

Can a stock Amiga 500 (68000 at 7 MHz, 512 KB) draw Vyper's city fast enough? This prototype flies over one sector without enemies, target
movement, crashes or sound, times every picture, then lets you steer. It is not a playable game.

    brew install m68k-elf-binutils
    sh port/amiga/build.sh 0        # or another sector, 0-8

It needs your own `vyper.img`. What it writes to `build/amiga/` holds game data from your disk, so keep it to yourself:

- `vyper-test-0.adf`: a disk that starts by itself
- `vyper-test-0.vamiga`: the same test for the [vAmiga](https://dirkwhoffmann.github.io/vAmiga) emulator, as an A500 with 512 KB. No system ROM is needed.

Press fire or the left mouse button after the test to fly, with a joystick in port 2.

## Results (vAmiga 5.1, PAL)

`capture.c` runs the original game through a 200-picture flight and stores a checksum of each picture. The Amiga makes the same flight and compares.
All 1,800 pictures are the same, dot for dot.

| Sector | Average ms | Slowest ms |
|---|---|---|
| 0 | 34.0 | 40.8 |
| 1 | 37.3 | 44.7 |
| 2 | 33.8 | 40.3 |
| 3 | 33.2 | 39.2 |
| 4 | 38.0 | 44.0 |
| 5 | 36.2 | 43.7 |
| 6 | 33.0 | 43.8 |
| 7 | 33.5 | 38.0 |
| 8 | 38.8 | 44.3 |

The Mindset takes about 100 ms a picture for the whole game. Enemies, shots, the scanner, sound and the game's rules must fit in what is left.

Not tested: a real Amiga, starting from the disk, NTSC.

## How it works

- Four colours are two bit planes, interleaved. The blitter fills each box; the 68000 works out the next one meanwhile.
- Boxes off the sides are found with a comparison instead of a division.
- Rounding is the game's own, including which stripes a box gets from the column it starts in.

| File | What it is |
|---|---|
| `capture.c` | records the flight from your disk |
| `flight.s` | the Amiga program |
| `boot.s`, `disk.py` | the self-starting disk |
| `rom.s` | starts the test in an emulator without a system ROM |

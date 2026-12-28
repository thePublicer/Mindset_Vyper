# Vyper on an Amiga 500

The whole game for a stock Amiga 500 (68000 at 7 MHz, 512 KB): title, new game, flight, battle, the gate, the tunnel to the next sector,
the ending, "mission failed", and sound and music throughout. It is a prototype: see "Not there yet".

    brew install m68k-elf-binutils
    make sources
    sh port/amiga/build.sh 0        # or another sector, 0-8; add "check" to compare with the original on this computer

It needs your own `vyper.img`. What it writes to `build/amiga/` contains the game, so keep it to yourself. `vyper-test-0.adf` is a disk that
starts by itself. The sector number is for the battle test only; a new game begins in the first sector.

Use a joystick in port 2. Its second button, if it has one, is the throttle: hold it, then up is faster and down slower. On the title, fire or any key starts a new game. The left mouse button starts the speed test instead: it repeats
a recorded battle of 300 pictures and shows how long they took. After it, press fire to fly on from there.

| Key | |
|---|---|
| Esc | start again |
| Space | laser or missile |
| Return | scanner |
| P | crosshair |
| X or Shift | the throttle, for sticks with one button |
| Tab | pause; any key or fire goes on |

Any Amiga joystick or two-button pad works. A CD32 pad has everything; the program notices one by itself, also when it is plugged in later:

| CD32 pad | |
|---|---|
| Red | fire |
| Blue or right shoulder | throttle |
| Green | laser or missile |
| Yellow | scanner |
| Left shoulder | crosshair |
| Play | pause |
| Play with both shoulders held | start again |

Amiberry can make a CD32 pad of a modern controller: `-s joyport1=joy0 -s joyport1mode=cd32joy`.

PAL and NTSC machines both work. The program counts the lines of a picture at the start and sets its speed and sound to suit.

## Trying it in Amiberry

[Amiberry](https://amiberry.com) can be run from the command line. `amiberry.py` does that, without a window and with settings of its own:

    python3 port/amiga/amiberry.py battle 0 1 2                 # time the battles of these sectors
    python3 port/amiga/amiberry.py play 0                       # title, new game, gate, tunnel, next sector, crash; with screenshots
    python3 port/amiga/amiberry.py keys 0                       # pause, throttle, second button, picture shake
    python3 port/amiga/amiberry.py pad 0                        # is a CD32 pad recognised, and a joystick not taken for one?
    NTSC=1 python3 port/amiga/amiberry.py play 0                # any of these on an NTSC Amiga
    python3 port/amiga/amiberry.py disk 0 your-kickstart-1.3.rom

Only the last needs a system ROM, your own.

## Results (Amiberry 8.6.1: A500, 512 KB, cycle exact; PAL unless it says NTSC)

All 2,700 pictures of the nine battles are the same as the original's, dot for dot, panel included. `build.sh N check` also compares the
game's memory after every picture, except what the Amiga keeps in its own form (lists of boxes, the scanner's picture, a few words used
only for a moment). It does the same, with colours, both pages and the place of the shaken picture, for a whole game from each sector: gate, tunnel, next sector, new game, crash
(from sector 8: the ending). In the nine games, 10,151 places in all, nothing differs.

| Battle, sector | Average ms | Slowest ms | Pictures over 100 ms (of 300) |
|---|---|---|---|
| 0 | 85.8 | 151.4 | 77 |
| 1 | 85.3 | 166.9 | 52 |
| 2 | 83.4 | 167.1 | 45 |
| 3 | 86.0 | 194.8 | 51 |
| 4 | 92.9 | 168.6 | 66 |
| 5 | 94.5 | 174.9 | 78 |
| 6 | 91.1 | 166.3 | 71 |
| 7 | 90.5 | 183.1 | 63 |
| 8 | 100.9 | 190.5 | 108 |

The Mindset takes about 100 ms a picture. Sound is included. The slowest pictures are the first, when sprites must be converted, and those
where a new sound begins in a full scene.

An NTSC Amiga takes the same time for these battles, 83 to 101 ms on average, with the same pictures: its processor is 1% faster.

In a game the flight is held to a picture every 100 ms (the original: about 110) and the tunnel to one every 80 ms (about 76), or on NTSC 75. In a flight
through the first sector and its tunnel, both kept that pace on average.

Sound was compared with the model of the original's sound chip (`port/csp.h`), which got the same settings at the same moments. Over the
battles the level is within 0.1 dB, and within 0.8 dB in each band up to 2,500 Hz; above that the Amiga is about 1.5 dB louder, before its own
output filter. Each of the 23 sounds by itself is within 0.6 dB, except the faint fourth, which is up to 1.5 dB softer.

The title's credits and picture are the same as the original's in every dot and colour. Its music, two times through, is within 0.1 dB of the
sound model of the other versions, and within 0.7 dB in each band.

The disk starts, loads and shows the title with Kickstart 1.3 in Amiberry.

Not tested: the sound by ear, a real Amiga, and a real joystick in Amiberry: its command line moves no stick in port 2, so the pilot of
`amiberry.py` sets the stick in memory. The second button was tested through the mouse's right button, which is wired the same way in port 1.
Amiberry's own CD32 pad is recognised, and costs no speed, but its buttons cannot be pressed from the command line either. They were tested in
`run68.c`, against a model of the pad made from its description. No real pad has been tried.

## How it works

`translate.py` turns the game's own flight code, from the source that `make sources` makes out of your disk, into 68000 code. It follows
registers and flags to leave out what nobody reads. The rest is written by hand, in `vyper.s`:

- Four colours are two bit planes, interleaved. The blitter fills each box; the 68000 works out the next one meanwhile.
- Enemies go between the boxes by distance, as in the original.
- Sprites are converted to bit planes when first needed, with a mask, and kept in 128 KB. The missile's outline is new every time.
- The original does not check where it draws that outline. Now and then it clears dots in the enemies' pictures; this does too.
- The picture shakes as on the Mindset, 3.7 dots or 2.7 lines a step. The display chip moves it, so it costs no drawing.
- The Mindset's sound chip goes round a loop of three voices 8,154 times a second, so that is the sample rate here. An interrupt mixes 160
  samples at a time, the same for left and right. Envelopes, sweeps and wobbles move once in 32 samples, as in the original.
- Noisy voices that stay the same, such as the engine's hum, are made once, as loops of half a second, and played by the other two channels.
- The title has 16 colours: four bit planes, in memory that the flight uses for sound. Its text and picture are drawn from your disk by
  `capture.c`. For music the sound chip's loop is shorter, 9,880 samples a second here. A beat is 0.154 s, the length of the original's delay loop.
- The credits stay for three seconds, about as long as the original needs to read the picture from its disk; a press ends them sooner.
- Left out: a voice that is off is very faintly heard in the original, through the voice before it.
- The game's memory is kept with the bytes of each word swapped, so that its words are ordinary 68000 words.

| File | What it is |
|---|---|
| `translate.py` | 80186 flight code to 68000 |
| `vyper.s` | start, test, scenery, and the Mindset's graphics calls |
| `capture.c` | records the battle, the title and its music from your disk |
| `run68.c` | runs the Amiga program beside the recording and compares pictures, memory and sound; can also play the 23 sounds and fly freely |
| `boot.s`, `disk.py` | the self-starting disk |
| `rom.s` | starts the program in an emulator without a system ROM |
| `amiberry.py` | runs and times it in Amiberry |

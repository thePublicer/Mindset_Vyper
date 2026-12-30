# Vyper (Synapse Software, 1984) for the Mindset: taken apart

Title-screen credits: Daniel Browning and Kelly Jones. `vyper.img` and `vyper.bin` are the same file.

Run on the original disk, these tools write `src/`, a complete assembly source for everything on the disk. `make` assembles it and rebuilds the
disk image, and the result is **byte-identical** to `vyper.img`.

The original was hand-written assembly, not compiled C or Pascal, so there is no higher-level source to
recover. The instructions are exact. Every label, variable name and comment is mine, worked out from what
the code does; the authors' own names are not on the disk.

## Getting started

The disk image and what is extracted from it (`src/` apart from `masm.inc`, and `assets/`) are not in this
repository. Put your own `vyper.img` (166,400 bytes, SHA-1 `c58e2b5dc808800ead1288b9278c371a0d5b1c96`) in
this folder, then:

    make sources    # writes src/
    make            # assembles it and compares with your disk
    make assets     # writes assets/

## Playing it

`port/player.c` runs the game from your own disk image in a window. It needs no Mindset ROMs, and it contains no
game code or data.

**Play in a browser:** https://thepublicer.github.io/Mindset_Vyper/ (you need your own `vyper.img`).

**Windows and Linux:** download from [Releases](https://github.com/thePublicer/Mindset_Vyper/releases), unzip, start `VyperPlayer` and
choose your `vyper.img`. These are for 64-bit Windows, and for Linux on Intel/AMD or ARM (Ubuntu 22.04, Debian 12 or newer). The
builds are tested automatically on a small test disk, but the game itself has not been played on them yet.

To build it yourself:

    make app        # macOS: writes "build/Vyper Player.app" (needs SDL3: brew install sdl3 pkgconf)
    make player     # just the program: build/player vyper.img
    make web        # writes build/vyper.html, the browser version in one file

    # Windows and Linux (CMake; downloads and builds SDL3)
    cmake -B build/desktop -DCMAKE_BUILD_TYPE=Release
    cmake --build build/desktop --config Release

On Windows add `-T ClangCL` to the first CMake command. `.github/workflows/desktop.yml` has the full recipe, including the packages Linux needs.

`make web` needs a clang that can write WebAssembly (Apple's can) and its linker: `wasm-ld` from LLVM, or the one that comes
with Rust. The page works offline, keeps your disk image in that browser and never uploads it. On phones it shows touch controls.

The first time, drop `vyper.img` on the window or press Return to choose it. The player remembers where it is.

| Action | Keyboard | Gamepad |
|---|---|---|
| Steer; up dives, down climbs | arrows or WASD | stick or D-pad |
| Fire | Z or Ctrl | A |
| Throttle: hold, then up is faster, down slower | X or Shift | B, right shoulder or right trigger |
| Switch laser / missile | Space | X |
| Scanner: from above / from the side | Return | Y |
| Crosshair on / off | P | left shoulder |
| Restart | Escape | Back |
| Pause (also when the window loses focus) | Tab | Start |
| Mute, picture (TV, composite TV, monitor), speed | M, C, - and = | |
| Full screen, open another disk | F or F11, O (browser: F, and a button) | |

### DOS prototype

Download `VyperDOS.zip` from [Releases](https://github.com/thePublicer/Mindset_Vyper/releases), or build it: `make dos` writes `build/dos/VYPER.COM`, for a DOS PC with a 386 or better, VGA and about 250 KB of free memory. Put it in a folder with your
`VYPER.IMG` and run `VYPER`. Here the game's own code runs directly on the PC's processor; `port/dos/` only loads it, moves it to free
memory and stands in for the Mindset's graphics and input calls. It is limited to about 10 pictures a second, like the original.
`port/dos/check.c` compares every drawing call with the desktop player.

Sound and the title music play on a Sound Blaster (it needs the usual `SET BLASTER=A220 I7 D1` line) or, without one, on an AdLib. The
Sound Blaster version follows the desktop player closely; on the AdLib the music is right and the noise effects are similar. `VYPER /A`
chooses the AdLib, `/Q` turns sound off (a slow 386 runs the game faster that way) and `/N` skips the title. `port/dos/soundcheck.c` compares the
sound with the desktop player.

Keys are as above, with Tab for pause; F10 returns to DOS. An analogue joystick on the game port is used if one is connected (leave it
centred while the program starts): button 1 fires, 2 is the throttle, and on a four-button pad 3 changes weapon and 4 is the scanner.
`/J` ignores it. The cheats below work too, and say on the screen what they did. The picture shakes
as on the Mindset when you are hit, crash or scrape a tunnel wall; VGA has no room around the picture, so the edge that moves off is
lost for that moment. So far it has only run in DOSBox-X, not on a real PC.

### Amiga 500 prototype

The whole game for a stock Amiga 500 (68000, 512 KB, PAL or NTSC), with title, sound and music. There is no download, because the finished disk
contains the game. Build your own from your `vyper.img`; on a Mac:

    brew install m68k-elf-binutils
    make sources
    sh port/amiga/build.sh      # writes build/amiga/vyper-test-0.adf, a disk that starts by itself

The game's flight code is translated from 80186 to 68000 while building, and the blitter draws the scenery. Pictures and the game's memory were
compared with the original's in all nine sectors, and are the same. It manages 10 to 12 pictures a second there; the Mindset makes about 10.

It takes a joystick, a two-button pad or a CD32 pad in port 2, or a modern controller through Amiberry. It has no cheats. So far it has only
run in emulators, not on a real Amiga, and no real CD32 pad has been tried.
[port/amiga/README.md](port/amiga/README.md) has the controls, the timings and how it works.

### Cheats

Cheats are off until you turn them on:

| Cheat | Key |
|---|---|
| Endless fuel | 1 |
| Shield: shots, buildings and tunnel walls do no harm | 2 |
| Missiles destroy targets that are not flashing | 3 |
| Destroy all 16 targets: opens the gate, or wins in sector 9 | G |
| Next / previous sector | N / B |

They work by stepping past a few places in the running game (`port/machine.h`, and `port/dos/extras.h` for DOS); the disk is never changed.

Speed is set to match two facts measured on real machines (in Mindset_Rust's `docs/ACCURACY.md`): the title music's beat, and about
10 pictures a second in flight. It is an estimate in between. Sound is a model of the sound processor that follows its loop step by step. It was
checked against the real chip program run in Mindset_Rust, for all 23 effects, and against recordings of a real Mindset's title music. Only the noise is our own, shaped like the original's, and the text font is a plain one drawn for this project. Hits make the whole screen flash, as in the original.

## Sector editor

**Use it in a browser:** https://thepublicer.github.io/Mindset_Vyper/editor.html (`make web` also writes it, as `build/editor.html`). Give it your `vyper.img`. For each of the nine sectors you can move the
16 targets, redesign them (eight boxes, one of which moves), and change the colours and how long a target flashes. You can also set what
the enemies do (shots, formations, heights, range) and the points and fuel they bring. The scenery is 42 boxes that all nine sectors share.
**Fly this sector** starts the game there at once.

- **Save edited disk** writes a new disk image; your own is not touched. The players built from this source run it, and so does the DOS
  one. Desktop players up to 1.1 beta 3 refuse it. It has not been tried on a real Mindset.
- **Save level file** writes only your changes, so you can share it. Others open it in the editor with their own disk.

There are always 16 targets, and no two can be at the same distance, because the game draws them in a fixed order. The gates, the
enemies' number and speed, and the tunnels cannot be edited; the game makes up the tunnels' bends each time.

## Composite picture

The game draws many walls in stripes one dot wide, and asks the machine for a steady colour signal when it is on a TV. Through the composite plug, a
TV takes such stripes for colour, so they become one solid colour that is not in the palette. The players (not the DOS version) show this as *composite TV*, with the
sums of [Mindset_Rust](https://github.com/thePublicer/Mindset_Rust)'s `composite.rs`.

It is a model of a plain NTSC TV. Its hues are fitted to a real Mindset's composite output, in Tech Time Traveller's video "Accelerated graphics in
1984! The Mindset" (43:00 to 44:30): gate walls are brown, buildings hot pink and outer walls green, and they keep their colours while the picture
shakes. Brightness is not fitted, so dark colours come out lighter than in the video, and other TVs may show other hues.

## Tool-assisted play (TAS)

The players for Mac, Windows, Linux and the browser can record your input, go back and try again, and replay a run exactly. Press T to turn these keys on
and off; the browser also has buttons for them.
They take the place of the cheats 1, 2 and 3; hold the stick, or press Space and so on, while you step.

| Key | Does |
|---|---|
| R | restart the disk with a new recording |
| . | stop and run one field (1/60 second); hold it to go on |
| / | run to the next picture (the game draws one about every six fields) |
| Tab | stop or run |
| - and = | speed, 10% to 400% |
| 0 to 9 | choose one of ten save states |
| V, L | save the state, load it and stop there |
| U | watch the movie from the start |
| J | while watching: stop there and record on |
| K | save the movie; to open one, drop it on the window or press O (browser: *Open movie*) |
| E | make an MP4 video of the movie (not in the browser) |

Recording is always on, from the moment the disk starts, so you can also press T in the middle of a game and save it with K. A recording made with these
keys on and not saved goes into the player's settings folder as `unsaved-DATE.vtas`. The browser keeps only the last one, and shows a button to open it.

    build/player --replay vyper.img run.vtas     # no window: is it exact, when was each sector reached, and the final score
    build/player --video vyper.img run.vtas run.mp4     # an MP4 of the run, 60 pictures a second with sound
    build/player --help     # these commands and the main keys

Making a video needs the free program [ffmpeg](https://ffmpeg.org) (on a Mac: `brew install ffmpeg`). It takes a few minutes for a whole game. A video shows
the game's own pictures and sound, unlike a movie, so think about that before you publish one.

A movie is a text file with only the input in it, so you can share it. It needs the same disk image. Loading a state counts as a re-record, and a movie
made with cheats says so. The file holds sums of the game's memory, so a replay that goes out of step is noticed. Save states contain the game, so
they are never written to a file and are gone when you close the player.

How all this works, and what is in a movie file, is explained in [docs/tas.md](docs/tas.md).

The player's timing is an estimate of the real machine's, so do not expect a movie to work on a real Mindset. The DOS and Amiga versions keep other time.
The other players take each other's movies: they all share `port/tas.h`. `port/test/webcheck.js` compares the browser version with the desktop player.

### A run that finishes the game

`movies/vyper-complete.vtas` goes from the title through all nine sectors to the ending text in 26 minutes, without cheats:

    build/player vyper.img movies/vyper-complete.vtas

A program made it, `port/bot.c` (Mac and Linux). It plans a moment ahead by trying 96 short flights from where it is and keeping the best, and all it
does to the game is move the stick and press keys. It plays to win, not to be quick. To let it make another run, in 10 to 15 minutes:

    make bot && build/bot vyper.img build/run.vtas 2     # the number is the seed: another one gives another run

In sectors 4 to 8 it circles above the city after the gate opens. That is on purpose: the game treats fuel above 32,767 as less than none and ends, and
waiting at the open gate burns fuel.

## Where things are

| Path | What |
|---|---|
| `src/boot.s` | boot sector |
| `src/title.s` | title picture, credits, theme music, loads the next stage |
| `src/loader.s` | game loader and copy protection |
| `src/game.s`, `src/game_data.inc` | the game: about 12,250 instructions, and its data |
| `src/masm.inc` | macros that reproduce the original assembler's instruction encodings |
| `assets/graphics`, `assets/audio`, `assets/text` | extracted assets |
| `assets/screens` | pictures made by running the disk in `tools/vyrun.c`, in the players' three looks: TV, composite TV and monitor |
| `port/` | the playable versions: `machine.h` is shared, `player.c` is the desktop program, `web/` the browser page, `editor/` the sector editor, `dos/` the DOS version, `amiga/` the Amiga 500 version, `bot.c` a program that finishes the game |
| `movies/` | a tool-assisted run of the whole game: only the input, no game data |
| `tools/` | disassembler, source generator, rebuild check, asset extractor, test runner |

    make            # assemble, rebuild the disk, compare
    make assets     # extract the assets again
    make sources    # regenerate src/ from the image (overwrites edits in src/)

Needs only Python 3 and clang. To change names or comments, edit `tools/symbols.py` and run `make sources`.
To change the game, edit `src/`: the modified disk is written to `build/vyper_rebuilt.img`
(`make` then reports the differences and exits with an error, which is expected).

## Disk and start-up

325 sectors of 512 bytes, no DOS. Track 0 holds sectors 1-9 plus an extra **sector 12**.

1. **Boot** (track 0 sector 1) loads the title stage from sectors 2-8.
2. **Title** unpacks a run-length coded 320x200, 16-colour picture (tracks 1-7) and plays the theme until a key is pressed.
3. **Loader** (track 7 sectors 3-5) reads the game (tracks 8-34, 124,416 bytes) to 0110:0000.
4. **Copy protection**: it then reads the odd sector 12 as a key and XORs 5,120 bytes of game code with it.
   An ordinary copy would miss that sector and the game would crash. The sources hold the decrypted code.

## How the game works

For the full explanation, rules included, see [docs/HOW_IT_WORKS.md](docs/HOW_IT_WORKS.md).

| Part | Labels in `src/game.s` |
|---|---|
| Frame loop | `main_loop`, `frame_begin`, `wait_flip` |
| Controls and flight | `flight_controls`, `throttle`, `steer_ramp` |
| City | `move_walls`, `project_walls`, `build_sector` |
| Drawing | `draw_scene`, `draw_scope`, `update_gauges` |
| Enemies, shots, hits | `update_objects`, `spawn_enemies`, `fly_enemies`, `weapon_hits` |
| Tunnel between sectors | `tunnel`, with its own frame loop |
| Display interrupt and sound | `display_isr`, `sound_tick` |

- **The ship never moves; the world does.** The city is 198 boxes whose depth wraps at 1000, so it repeats for ever.
- **Perspective** is `x = 160 + x/z`, `y = 90 - y/z`, done by multiplying with a table of reciprocals.
  Boxes are drawn far to near as plain rectangles by the Mindset's blitter.
- **Enemies** are not scaled: each is drawn in 17 sizes and the code picks one from the distance.
- **Two pages** of 320x200 in 4 colours. The display interrupt swaps them, paints sky and ground, and runs the sound engine every sixth time.
- **Sectors**: nine (0-8). Shooting an enemy makes one target flash, and only a flashing target can be destroyed, with a missile. Destroy all 16 to open the gate, fly through the tunnel to the next one. After the last, the ending text appears.
- **Fuel** is also your health and starts at 2400:

| Event | Fuel |
|---|---|
| Flying | -1 every third frame |
| Hitting a wall | -210 |
| Scraping the tunnel | -120 |
| Enemy shot | -280, less in later sectors |
| Laser | -1 per frame |
| Target destroyed | +420 |
| Enemy destroyed | +50 |

Controls: joystick port A steers, button 1 fires, holding button 2 makes up/down the throttle. Space switches
laser/missile, P the crosshair, Return the scanner view, Esc restarts. A key with scan code 86h pauses and 85h resumes.

## Assets

- **Enemy sprites** are stored with every byte pair swapped and put right at start-up, so a plain graphics viewer shows them garbled.
- **Missile, fuel gauge and laser images** are blank on the disk. The game draws them at start-up, so they are not in `assets/`.
- **Colours**: each colour has one value for an RGB monitor and one for a TV. `assets/` uses the TV values. The title and the screens also come
  as composite TV and monitor pictures, made by the players' own code (`tools/render.c`).
- **Music**: 12 patterns of 3 voices, written out as notes in `assets/audio/theme_score.txt`.
- **Sound effects**: 23, as short programs for the sound chip. The WAV names describe what triggers each one.
- **Leftovers**: the boot sector contains the unused text `SHIT!$VYPER RULES!$`. Track 35 holds a rectangle table that nothing loads (`src/unused_track35.bin`).

## What is and is not checked

- Checked: the rebuild is byte-identical. The disk was run in `tools/vyrun.c`, a small 80186 interpreter with
  stand-ins for the BIOS, through title, demo, play, all nine sector layouts, gate, tunnel and the ending.
- Those runs changed memory to jump to sectors, so later sectors were seen with sector 0's difficulty, and nobody has played it through.
- `vyrun` does not draw BIOS text and its speed is approximate.
- The WAVs are synthesised with a model of the sound chip (the one in `port/csp.h`), not recorded. Music pitch and tempo follow
  recordings of a real Mindset; the effects follow the chip's program as Mindset_Rust runs it. The noise is similar, not the same.

## References

`thePublicer/mindset_computer_doc` and `thePublicer/Mindset_Rust`. One difference found: the documentation gives SET CLIP
(`INT EFh`, AH=14h) the registers BX/CX/DX/SI, but Vyper passes x in SI..DI and y in CX..DX.

## Licence

The tools and documentation here are under the GNU GPL version 2 (`LICENSE`). Vyper itself, including its code,
graphics, music and text, is copyright 1984 Synapse Software Corp. or its successors; that licence does not cover it.

# How tool-assisted play works

A tool-assisted run (TAS) is a game played with help no arcade player had: you can slow time down, go back to an earlier moment and try again. The result
is a **movie**: a small text file with every move of the joystick and every key press. Play it back and the game does exactly the same again.

This page explains how that works in the players for Mac, Windows, Linux and the browser. The list of keys is in the
[README](../README.md#tool-assisted-play-tas), and the rules of the game are in [HOW_IT_WORKS.md](HOW_IT_WORKS.md).

- [The idea](#the-idea)
- [Making a run](#making-a-run)
- [The movie file](#the-movie-file)
- [Knowing that a replay is exact](#knowing-that-a-replay-is-exact)
- [Making a video](#making-a-video)
- [Save states](#save-states)
- [Cheats](#cheats)
- [The bot that finishes the game](#the-bot-that-finishes-the-game)
- [Limits](#limits)

## The idea

The players run the game's own program on a simulated computer. That computer has no source of chance: it starts the same way every time, and its clock
counts the program's instructions, not real time. So the same input at the same moments always gives the same game, down to each enemy's flight.

A movie therefore needs no pictures, positions or scores. It holds only the input, and the game works out the rest again.

Time is cut into **fields** of 1/60 second. Input can change once per field. The game itself draws a new picture only about every six fields.

```mermaid
flowchart LR
    I[Stick and keys] --> F[tas_field: one field]
    F -- recording --> M[Movie]
    M -- watching --> F
    F --> G[The game runs for 1/60 second]
    G --> F
```

`tas_field()` in [port/tas.h](../port/tas.h) is the heart of it. While you record, it writes down the input and runs one field. While you watch, it
takes the input from the movie instead.

## Making a run

Recording is always on, from the moment the disk starts. A run is usually made like this:

1. Press **T** to turn the TAS keys on, and **V** to save the state just before something difficult.
2. Play the difficult part slowly, or one field at a time with **.** (hold the stick while you step).
3. If it goes wrong, press **L** to go back to the saved state, and try again. The failed attempt disappears from the movie.
4. When it goes well, save the state again and move on.
5. Press **K** to save the movie.

You can also go on from any point of an existing movie: open it, let it play, and press **J**. What came after that point is dropped, and you record on
from there.

## The movie file

A movie ends in `.vtas` and can be read and changed in any text editor. This one starts the game, then flies right for a second and fires for half
a second:

```
VYPER-TAS 1
timing 1
disk 8c2a1dd0
120 -
1080 - key=3920
60 R
30 1
```

| Line | Meaning |
|---|---|
| `VYPER-TAS 1` | what kind of file this is; always the first line |
| `timing 1` | which version of the players' timing it was made with |
| `disk 8c2a1dd0` | a checksum of the disk image, so that a movie is not played with another disk |
| `fields 93723` | the length |
| `again 0` | how often a state was loaded, or a movie continued from the middle (re-records) |
| `cheated no` | whether cheats were used |
| `60 R` | for 60 fields, hold the stick to the right |
| `check 600 1a2b3c4d` | what the memory adds up to after 600 fields; see below |
| `# ...` | a note of your own; it is skipped |

The input lines are the movie proper. First comes the number of fields, then what is held: any of `U` `D` `L` `R` (up, down, left, right), `1` (fire) and
`2` (throttle), or `-` for nothing. `120 UR1` is two seconds of up, right and fire together.

After that can come things that happen once, at the first of those fields:

| Word | Meaning |
|---|---|
| `key=3920` | a key press, as the code the Mindset's keyboard gives: `3920` is Space, `1970` is P, `1c0d` is Return |
| `cheats=N` | cheats switched on or off |
| `gate`, `sector=5` | the cheats that open the gate or jump to a sector |

If you change the input by hand, take out the lines that start with `check`, because they no longer fit. The movie
then plays as before, but nothing can tell you whether a replay of it is exact.
If you record on from it with **J** and save, the new file gets one check, at its end, and that is enough to tell.

## Knowing that a replay is exact

One wrong bit early on could lead to a completely different game later. So while recording, the player adds up the whole memory of the simulated computer,
with the processor's registers and clock, every 600 fields (10 seconds) and once more at the end. These sums go into the file as `check` lines.

A replay makes the same sums and compares them. If one differs, the player says from where the replay is out of step. The memory for the
screen is left out, because rounding while drawing may differ between processors.

You can check a movie without watching it. This takes seconds, because nothing is shown:

    build/player --replay vyper.img movies/vyper-complete.vtas

It lists when each sector was reached, then the length, the re-records, whether cheats were used, and `exact` if every sum was right.

## Making a video

A movie can only be watched in a player. To show a run to anyone, turn it into an MP4: press **E** in TAS mode, or use the command

    build/player --video vyper.img movies/vyper-complete.vtas run.mp4

- **It needs [ffmpeg](https://ffmpeg.org)**, a free program that does the encoding. The player looks for it next to itself, in the search path and in the usual places on a
  Mac; to use another one, put its full path in the environment variable `VYPER_FFMPEG`.
- **It is not filmed from the screen.** The player replays the movie from the start and hands over one picture for every field, so the video has 60 pictures a second
  and never stutters, however slow the computer is. It goes through the movie twice: first for the sound, then for the pictures.
- **The picture** is 1360 x 1008, with the border and the shaking, but without the TAS display. It has the colours you chose with **C**; on the command line, add `tv`,
  `composite` or `monitor`.
- **Your recording is safe.** Afterwards the player is back where you were, and you can go on. Escape stops a video that is being made.

A movie holds only your input, but a video shows the game itself. That is worth a thought before you publish one. The game also flashes when you are hit,
so warn your viewers.

## Save states

A state is a copy of the whole simulated computer: its memory, processor, clock, screen and sound chip, about 1.1 MB. There are ten places for them.

Each state also remembers the input that led to it. That is what keeps the movie honest:

- **While recording**, loading a state also puts the movie back to that moment. The movie never contains a jump, and always plays from the start of the disk.
- **While watching**, you can load a state only if it lies on the path of the movie you are watching.

States are never written to a file, because they contain the game. They are gone when you close the player.

## Cheats

Cheats work in a movie, and are recorded like any other input. A movie that uses them says `cheated yes`, and a player works this out again from the input itself, so
changing that line changes nothing.

## The bot that finishes the game

[movies/vyper-complete.vtas](../movies/vyper-complete.vtas) finishes all nine sectors without cheats. No person played it. [port/bot.c](../port/bot.c) did,
with the same idea as a human TAS player: try, go back, try again.

```mermaid
flowchart TD
    A[Copy the machine] --> B[Make up 96 plans]
    B --> C[Fly each plan a few seconds ahead, from the copy]
    C --> D[Score where each one led]
    D --> E[Really fly the first moments of the best]
    E --> A
```

- **A plan** is something to go for (an enemy, a flashing target or the open gate), a weapon, a speed and a small offset. Some start with a swerve.
- **The score** goes up for enemies shot down and targets destroyed, and more if it happens soon. It goes down for lost fuel, and most of all for dying.
- **About every six pictures** it starts over with new plans, plus the best one from before.
- **In a tunnel** it steers for the middle a little way ahead. It first flies the entire tunnel with 24 different settings and keeps the one that saves the most fuel.

The bot looks into the game's memory to see where everything is, which no player could. But all it does *to* the game is move the stick and press keys,
so its movie is an ordinary one. The trial flights are not in the movie, and are not counted as re-records.

In sectors 4 to 8 the ship circles above the city after the gate opens. That is on purpose. Fuel above 32,767 counts as less than none and ends the game, and
the bot collects so much that it would get there. Waiting at an open gate burns fuel quickly.

To make another run (Mac and Linux, 10 to 15 minutes):

    make bot && build/bot vyper.img build/run.vtas 2

The number is the seed for the bot's choices. The same seed gives the same run, and another one gives a different run. The bot plays to win, not to be quick, so
there is plenty of time left to save.

## Limits

- **The disk must be the same**, to the byte. A movie made on a disk with changed sectors needs that disk.
- **Not for a real Mindset.** The players' timing is an estimate of the real machine's, and a small difference is enough to lose step.
- **Not for the DOS and Amiga versions**, which keep other time.
- **A change to the players' timing** can make old movies run differently. The `timing` line is there so that a player can warn you.
- **In beta 7 and earlier**, recording on with **J** from a movie longer than 10 seconds without its checks gives the new file a check with the wrong number.
  It is then said to be out of step although it plays correctly. Taking its `check` lines out helps.
- A movie holds only input, never any part of the game, so you may share it freely.

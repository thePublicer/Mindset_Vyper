# How Vyper works

Vyper is a 1984 first-person shooter by Synapse Software for the Mindset computer. This page explains it in two parts:
the rules you play by, and how the program does it. It is written from reading the disassembled game. It contains none of
the game's code or artwork.

Names in `code style` in part 2 are labels in `src/game.s`, which `make sources` writes from your own disk image (see the
[README](../README.md)). The labels are ours; the authors' own names are not on the disk.

- [Part 1: the rules](#part-1-the-rules)
- [Part 2: the program](#part-2-the-program)
- [What is not certain](#what-is-not-certain)

---

# Part 1: the rules

## The idea

You fly low over an enemy city that has 16 targets. A missile is the only thing that can destroy a target, and only while the target is
**flashing**. To make one flash, you must first shoot down an enemy fighter. So the game is a loop:

```mermaid
flowchart LR
    A[Shoot down an enemy] --> B[One target starts flashing]
    B --> C{Missile hits it in time?}
    C -- yes --> D[Target destroyed, fuel +420]
    C -- no --> A
    D --> E{All 16 destroyed?}
    E -- no --> A
    E -- yes --> F[Gate opens]
    F --> G[Tunnel]
    G --> H[Next sector]
```

There are nine sectors. In the ninth, destroying the last target wins the game at once, with no gate or tunnel.

Time in the game is counted in **frames**, one per picture. In flight there are roughly 10 a second, so 500 frames is a bit under a minute.

## Fuel is everything

Fuel is also your health. You start with 2400, and the game is over when it drops **below 200**, not at zero.

| Event | Fuel |
|---|---|
| Flying | -1 every third frame |
| Laser bolts in flight | -1 per frame |
| Hitting a building | -210 |
| Hit by an enemy shot | -280 in sectors 1-5, then 256, 192, 128, 64 |
| Scraping the tunnel wall | -120 |
| Shooting down an enemy | +50 |
| Destroying a target | +420 |
| Finishing a tunnel | +500 after sector 1, more each time |

Doing nothing at all, you would last about 6,600 frames. Fuel above 2400 is kept, though the gauge cannot show it.
Fuel above 32,767 ends the game: the number is signed, so it then counts as less than none. Hardly anyone will ever have collected that much.

## Flying

- Speed runs from 7 to 19 and starts at 8. Faster flight also means faster steering and climbing.
- Pushing up dives and pulling down climbs, as in an aircraft.
- You cannot hit the ground: the ship stops just above it with a sound, and no harm is done.
- Hitting a building throws you backwards for about ten frames.
- The city is a loop. Fly far enough and you come round to where you began.

## Weapons

| | Laser | Missile |
|---|---|---|
| Range | about 120 | 300 |
| Hits | enemies and their shots | those, and flashing targets |
| Cost | fuel | free, but one at a time |
| Points for an enemy | fewer | more |

The missile is not guided. It keeps its course after launch, so steering away does not bend its path. A missile that hits scenery or a target that is
not flashing is wasted.

## Enemies

Up to eight fly at once, but never more than the number of targets that are neither flashing nor destroyed.

Each one flies either your way at speed 16, or towards you. That is why the throttle matters: **you can only catch an enemy from behind when
flying faster than 16.**

They switch between two moods:

- **Formation**: all follow the first enemy in a pattern, high up in early sectors.
- **Loose**: each weaves by itself, low among the buildings.

Early sectors have as much formation as loose flying. By sector 9 it is nearly all loose. Enemies look ahead and swerve around buildings.
Touching one does nothing; the danger is their shots, which can also come from behind. A shot is aimed at where you are when it is fired, so keep moving.

If two shots hit in the same frame, the second damages your laser or your scanner instead of costing fuel. Either works again after 1200 frames.

## The gate and the tunnel

When the last target falls, the barrier in the exit gate sinks. Leave soon: 100 frames after it is fully open, you start losing 50 fuel **per frame**.

The tunnel is 200 square rings long, bends in every direction, and moves at a fixed speed. One enemy at a time flies ahead of you. Your shot
follows the middle of the tunnel, so it only hits if **you** are well centred just after firing. The scanner lights up when you are.

## Getting harder

| | Sector 1 | Sector 5 | Sector 9 |
|---|---|---|---|
| How long a target flashes (frames) | 500 | 350 | 300 |
| Enemy shots in the air at once | 2 | 4 | 5 |
| Formation time (frames) | 1000 | 600 | 200 |
| Loose time (frames) | 1000 | 1400 | 1800 |
| Points for a target | 10 | 50 | 90 |
| Points for an enemy, laser / missile | 6 / 13 | 26 / 33 | 46 / 53 |

In sector 1 of a new game, a laser kill gives 5 points instead of 6, because the first sector starts from a separate set of values.

---

# Part 2: the program

The game is about 12,250 hand-written instructions for the Mindset's 80186 processor. It draws 320x200 in four colours.
How it gets off the disk, including the copy protection, is in the [README](../README.md#disk-and-start-up).

## The world moves, not the ship

You are always at the origin, looking along z. Steering left moves everything else right. Three numbers place a thing: x sideways, y up, z the distance ahead.

Every city is **198 upright boxes**: the entry and exit gates, scenery shared by all nine sectors, and 16 targets of eight boxes each. A sector gets its
own look from different targets and a different palette.

Each frame `move_walls` takes your speed off every box's z. When a box passes you, 1000 is added and it is far ahead again. That is the
whole trick behind the endless city. If the box covers your position at that moment, you have crashed into it.

## One frame

```mermaid
flowchart TD
    K[Read keys and joystick] --> M[Move the city past the ship]
    M --> N[Move the missile and the targets' moving parts]
    N --> O[Update shots, lasers and enemies; check hits]
    O --> P[Turn boxes into rectangles]
    P --> W[Wait until the last picture is on screen]
    W --> S[Draw ground lines, city and enemies]
    S --> T[Draw scanner and panel]
    T --> K
```

| Step | Labels |
|---|---|
| Input and flight | `frame_begin`, `flight_controls`, `throttle`, `steer_ramp` |
| Move the world | `move_walls`, `move_sideways`, `move_vertically` |
| Missile and targets | `player_missile`, `missile_vs_walls`, `move_targets`, `check_gate` |
| Everything that flies | `update_objects`, `fly_enemies`, `enemy_fire`, `weapon_hits` |
| Perspective | `project_walls` |
| Drawing | `draw_scene`, `draw_scope`, `draw_panel` |

The tunnel has its own, separate loop (`tunnel`).

## 3D with rectangles

There is no rotation, so a box seen from the front is just a rectangle. Its place on the screen is

    screen x = 160 + x / z
    screen y =  90 - y / z

Division is slow on this processor. For heights the game multiplies by a ready-made table of 1/z instead; for x, where numbers are larger, it really divides.

Things must be drawn far to near, so that near ones cover far ones. Sorting 198 boxes every frame would be costly, and the game never does it. The boxes
are stored in depth order in a ring. Flying forward does not change their order, only which one is nearest, so it remembers that one
(`near_wall`) and starts there. For this to work, every sector's boxes have to be laid out far to near in the first place.

Only the few flying things are sorted (`depth_sort`). They split the city into layers: draw the boxes behind the farthest enemy, then that enemy, then the
boxes in front of it up to the next one, and so on. This is how an enemy can disappear behind a tower.

The Mindset has a blitter, hardware that fills rectangles and copies pictures. The game hands it whole lists of
rectangles at a time, which is what makes a full city possible on a 1984 machine.

## Enemies that grow

The blitter calls the game uses do not scale enemies. Each enemy is drawn in **17 sizes**, and `pick_sprites` chooses one from its distance.

## Two pages and an interrupt

The game draws on a hidden page while you look at the other. When a picture is done, `display_isr`, which the display hardware calls as the picture is
scanned, swaps the two. On its next call it paints sky and ground on the page now hidden. Each picture therefore takes at least two calls, which
limits the game to 30 a second; a busy city is much slower.

## Sound

The same interrupt runs the sound engine on every sixth call (`sound_tick`). The game does not play sounds directly. It sets one bit for each
sound it wants, and the engine shares three voices between them. Lower numbers matter more, and the engine hum is near the end of the list, so
explosions and hits push it aside.

Volume tells you things too: the hum of enemies and their shots grows as they get closer.

## Shaking the screen

When you are hit, nothing is redrawn. The game asks the hardware to shift the entire picture for a few frames, and changes the palette.

---

# What is not certain

- The rules come from reading the program and running parts of it. Nobody on this project has checked them all by playing the original from start to finish.
- About 10 pictures a second in flight is an estimate based on measurements in [Mindset_Rust](https://github.com/thePublicer/Mindset_Rust).
- Distances, speeds and sizes are in the game's own units. Some are rounded.

VYPER FOR DOS (prototype)

Plays Vyper (Synapse Software, 1984, for the Mindset) from your own
disk image.  The game is not included.

YOU NEED
  A 386 or better, VGA, and about 250 KB of free ordinary memory.
  Your own disk image, named VYPER.IMG, in the same folder.
  Sound Blaster or AdLib for sound (optional).  The Sound Blaster
  needs the usual line, for example:  SET BLASTER=A220 I7 D1

START
  VYPER [image file] [/A] [/Q] [/N] [/J]
  /A  use the AdLib even if there is a Sound Blaster
  /Q  no sound (faster on a slow 386)
  /N  skip the title
  /J  ignore the joystick

KEYS
  Arrows or W A S D  steer          Z or Ctrl   fire
  Space   change weapon             X or Shift  throttle
  Return  scanner view              P           crosshair
  Tab     pause                     Esc         restart
  F10     back to DOS
  Up dives and down climbs.  Hold the throttle and press up or down to
  change speed.

JOYSTICK (leave it centred while the program starts)
  Button 1 fire, 2 throttle, 3 change weapon, 4 scanner view

CHEATS
  1  endless fuel          G  destroy all targets
  2  shield                N  next sector
  3  sure missiles         B  previous sector

The screen flashes and shakes when you are hit, as in the original.

So far this has only been run in DOSBox-X, not on a real PC.  Reports
are welcome:  https://github.com/thePublicer/Mindset_Vyper/issues

It has no warranty.  The licence is in LICENSE.TXT, and the source is
in the dos-vga branch of https://github.com/thePublicer/Mindset_Vyper

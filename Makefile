.PHONY: all verify sources assets player app web dos amiga bot

all: verify

# assemble src/*.s, rebuild the disk, compare with vyper.img
verify: | build
	python3 tools/verify.py

# regenerate the sources from the image (overwrites src/*.s and src/game_data.inc)
sources: | build
	python3 tools/unpack.py
	python3 tools/gensrc.py

assets: | build
	python3 tools/assets.py
	python3 tools/screens.py

# the playable version (needs SDL3 and pkg-config)
player: | build
	$(CC) -O2 -Wall -Wno-unused-function -o build/player port/player.c `pkg-config --cflags --libs sdl3` -lm

# build/Vyper Player.app, with SDL3 inside it.  It contains no game data.
app: player
	sh port/macos/bundle.sh

# build/vyper.html, the browser version, and build/editor.html, the sector editor.  They contain no game data.
web: | build
	sh port/web/build.sh

# build/dos/VYPER.COM, the prototype for DOS PCs with a 386 and VGA
dos: | build
	sh port/dos/build.sh

# build/amiga/vyper-test-0.adf, the flight on an Amiga 500 (needs vyper.img and m68k-elf-binutils).  The disk contains the game.
amiga: sources | build
	sh port/amiga/build.sh 0

# build/bot, which finishes the game by itself and writes the run as a movie
bot: | build
	$(CC) -O3 -Wall -Wno-unused-function -Wno-parentheses -o build/bot port/bot.c -lm

build:
	mkdir -p build

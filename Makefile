.PHONY: all verify sources assets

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

build:
	mkdir -p build

#!/bin/sh
# build/amiga/vyper-test-N.adf: Vyper's flight on an Amiga 500, over sector N (0-8, 0 if you name none).
# Needs your vyper.img, "make sources" and the m68k-elf binutils.  The disk holds the game: keep it to yourself.
# With "check" as second argument it also runs the program on this computer beside the original and stops at the first difference.
set -e
cd "$(dirname "$0")/../.."
n=${1:-0}; b=build/amiga; o=$b/s$n; mkdir -p $o
cc -O2 -w -o $o/capture port/amiga/capture.c -lm
$o/capture vyper.img $n $o
$o/capture vyper.img title $o
python3 port/amiga/translate.py src/game.s src/game_data.inc $o/game68.s
m68k-elf-as -m68000 -I $o -o $o/vyper.o port/amiga/vyper.s
m68k-elf-ld -Ttext 0x20000 -o $o/vyper.elf $o/vyper.o
m68k-elf-objcopy -O binary $o/vyper.elf $o/vyper.prg
m68k-elf-nm $o/vyper.elf > $o/symbols.txt
# the title goes behind the program, where its empty memory begins; it moves away before that is cleared
[ $(wc -c < $o/vyper.prg) -eq $((0x$(awk '$3=="bss"{print $1}' $o/symbols.txt) - 0x20000)) ] || { echo "a gap before the title"; exit 1; }
cat $o/title.bin >> $o/vyper.prg
end=0x$(awk '$3=="bss_end"{print $1}' $o/symbols.txt)
[ $((end)) -lt $((0x7f000)) ] || { echo "too big for 512 KB: $end"; exit 1; }
if [ "$2" = check ]; then cc -O2 -w -o $o/run68 port/amiga/run68.c -lm; $o/run68 $o/vyper.prg $o/symbols.txt $o/ref.bin; TITLE=$o/title_ref.bin $o/run68 $o/vyper.prg $o/symbols.txt $o/ref.bin; fi
len=$(( ($(wc -c < $o/vyper.prg) + 511) / 512 * 512 ))
m68k-elf-as -m68000 --defsym LOAD_AT=0x20000 --defsym LENGTH=$len --defsym TOTAL=$((end - 0x20000 + 512)) -o $o/boot.o port/amiga/boot.s
m68k-elf-objcopy -O binary $o/boot.o $o/boot.bin
python3 port/amiga/disk.py $o/boot.bin $o/vyper.prg $b/vyper-test-$n.adf
echo "$b/vyper-test-$n.adf: program $len bytes, memory up to $end"
# the same test as a machine for the vAmiga emulator: a plain A500 that needs no system ROM
m=$b/vyper-test-$n.vamiga; mkdir -p $m
m68k-elf-as -m68000 -I $o --defsym LOAD_AT=0x20000 --defsym LENGTH=$len -o $o/rom.o port/amiga/rom.s
m68k-elf-ld -Ttext 0xfc0000 -e start -o $o/rom.elf $o/rom.o
m68k-elf-objcopy -O binary $o/rom.elf $m/rom.bin
cat > $m/config.retrosh <<EOF
try workspace init
try mem load rom rom.bin
try mem set CHIP_RAM 512
try mem set SLOW_RAM 0
try mem set FAST_RAM 0
try amiga set VIDEO_FORMAT PAL
try workspace activate
try amiga power on
EOF

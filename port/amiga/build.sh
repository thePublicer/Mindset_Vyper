#!/bin/sh
# build/amiga/vyper-test-N.adf: the Amiga 500 speed test for sector N (0-8, 0 if you name none).
# Needs your vyper.img and the m68k-elf binutils.  The disk holds game data: keep it to yourself.
set -e
cd "$(dirname "$0")/../.."
n=${1:-0}; b=build/amiga; o=$b/s$n; mkdir -p $o
cc -O2 -w -o $o/capture port/amiga/capture.c -lm
$o/capture vyper.img $n $o
m68k-elf-as -m68000 -I $o -o $o/flight.o port/amiga/flight.s
m68k-elf-ld -Ttext 0x20000 -o $o/flight.elf $o/flight.o
m68k-elf-objcopy -O binary $o/flight.elf $o/flight.prg
len=$(( ($(wc -c < $o/flight.prg) + 511) / 512 * 512 ))
end=0x$(m68k-elf-nm $o/flight.elf | awk '$3=="bss_end"{print $1}')
m68k-elf-as -m68000 --defsym LOAD_AT=0x20000 --defsym LENGTH=$len --defsym TOTAL=$((end - 0x20000 + 512)) -o $o/boot.o port/amiga/boot.s
m68k-elf-objcopy -O binary $o/boot.o $o/boot.bin
python3 port/amiga/disk.py $o/boot.bin $o/flight.prg $b/vyper-test-$n.adf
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

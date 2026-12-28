#!/bin/sh
# Makes build/dos/VYPER.COM.  Run by "make dos".  Needs clang and LLVM's linker (ld.lld, or the one that comes with Rust).
set -e
cd "$(dirname "$0")/../.."
if command -v ld.lld >/dev/null; then LD=ld.lld
else R=$(find "${RUSTUP_HOME:-$HOME/.rustup}/toolchains" -name rust-lld -type f 2>/dev/null | head -1)
  [ -n "$R" ] || { echo "no ELF linker found: install LLVM's lld or Rust"; exit 1; }
  LD="$R -flavor gnu"; fi
mkdir -p build/dos
clang -target i386-none-elf -c port/dos/start.S -o build/dos/start.o
clang -target i386-none-elf -m16 -march=i386 -Os -ffreestanding -fno-builtin -fno-pic -fno-stack-protector -fno-jump-tables \
  -fno-asynchronous-unwind-tables -Wall -Wno-unused-function $DEFS -c port/dos/vyper.c -o build/dos/vyper.o
$LD -m elf_i386 -T port/dos/link.ld build/dos/start.o build/dos/vyper.o -o build/dos/VYPER.COM
ls -l build/dos/VYPER.COM

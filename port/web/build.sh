#!/bin/sh
# Makes build/vyper.html: the whole browser player in one file, with no game data.  Run by "make web".
# Needs a clang that can write WebAssembly, and its linker: wasm-ld (from LLVM) or rust-lld (comes with Rust).
set -e
cd "$(dirname "$0")/../.."
if [ -n "$WASM_LD" ]; then LD="$WASM_LD"
elif command -v wasm-ld >/dev/null; then LD=wasm-ld
else R=$(find "${RUSTUP_HOME:-$HOME/.rustup}/toolchains" -name rust-lld -type f 2>/dev/null | head -1)
  [ -n "$R" ] || { echo "no WebAssembly linker found: install LLVM's lld (wasm-ld) or Rust"; exit 1; }
  LD="$R -flavor wasm"; fi
${WASM_CC:-clang} --target=wasm32 -O2 -ffreestanding -fno-builtin -nostdlibinc -Iport/web/include -Wall \
  -Wno-unused-function -Wno-unused-variable -c port/web/web.c -o build/web.o
$LD --no-entry --strip-all -z stack-size=65536 build/web.o -o build/web.wasm
python3 - <<'P'
import base64
w = base64.b64encode(open("build/web.wasm", "rb").read()).decode()
s = open("port/web/page.html", encoding="utf-8").read().replace("@WASM@", w)
open("build/vyper.html", "w", encoding="utf-8").write(s)
print("made build/vyper.html (%d KB)" % (len(s) // 1024))
P

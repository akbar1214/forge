#!/bin/bash
set -euo pipefail
if [[ $(uname -s) != Darwin || $(uname -m) != arm64 ]]; then
  echo 'Run on an Apple Silicon Mac in an arm64 shell, not Linux or Rosetta.' >&2
  exit 2
fi
if [[ $# -lt 2 || $# -gt 3 || ( $# == 3 && $3 != --bench ) ]]; then
  echo "Usage: $0 /absolute/main/librustc_codegen_forge.dylib /absolute/patched/librustc_codegen_forge.dylib [--bench]" >&2
  exit 2
fi
for f in "$1" "$2"; do
  [[ $f == /* && -f $f ]] || { echo "Expected an absolute dylib path: $f" >&2; exit 2; }
done
export RUSTUP_TOOLCHAIN=${RUSTUP_TOOLCHAIN:-nightly-2026-11-13}
here=$(cd "$(dirname "$0")" && pwd)
out=$(mktemp -d "${TMPDIR:-/tmp}/forge-urhadd.XXXXXXXX")
trap 'rm -rf "$out"' EXIT
r=${RUSTC:-rustc}
ver=$("$r" --version --verbose)
[[ $ver == *8eb778d04* && $ver == *aarch64-apple-darwin* ]] || { echo "$ver" >&2; echo 'Use pinned native rustc 8eb778d04.' >&2; exit 2; }
echo "$ver" >&2
sysctl -n machdep.cpu.brand_string >&2
flags=(--edition=2024 --crate-type=lib --target=aarch64-apple-darwin "-Ctarget-cpu=${TARGET_CPU:-native}" -Copt-level=3 -Cpanic=abort --emit=obj)
FORGE_NO_LLVM_FALLBACK=1 "$r" "${flags[@]}" --cfg base "-Zcodegen-backend=$1" "$here/probe.rs" -o "$out/base.o"
FORGE_NO_LLVM_FALLBACK=1 "$r" "${flags[@]}" --cfg patched "-Zcodegen-backend=$2" "$here/probe.rs" -o "$out/patched.o"
"$r" "${flags[@]}" "$here/probe.rs" -o "$out/llvm.o"
objdump="$("$r" --print sysroot)/lib/rustlib/aarch64-apple-darwin/bin/llvm-objdump"
if [[ -n ${ASM_DIR:-} ]]; then
  mkdir -p "$ASM_DIR"
  for arm in base patched llvm; do "$objdump" --macho -d "$out/$arm.o" >"$ASM_DIR/$arm.asm"; done
fi
"${CC:-cc}" -O3 -Wall -Wextra -Werror "$here/run.c" "$out/base.o" "$out/patched.o" "$out/llvm.o" -o "$out/program"
if [[ $# == 3 ]]; then
  "$out/program" "${BENCH_N:-128}"
else
  "$out/program"
fi

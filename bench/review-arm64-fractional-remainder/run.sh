#!/usr/bin/env bash
set -euo pipefail
[[ $# -eq 0 || $# -eq 2 ]] || { echo "Usage: $0 [/abs/patched.dylib /abs/upstream.dylib]" >&2; exit 2; }
[[ $(uname -s) == Darwin && $(uname -m) == arm64 ]] || { echo "Run this on native Apple Silicon" >&2; exit 2; }
patch=${1:-${PATCH_FORGE_BACKEND:?set PATCH_FORGE_BACKEND to an absolute dylib}}
baseline=${2:-${BASE_FORGE_BACKEND:?set BASE_FORGE_BACKEND to an absolute dylib}}
forge="$(cd "$(dirname "$patch")" && pwd -P)/$(basename "$patch")"
base="$(cd "$(dirname "$baseline")" && pwd -P)/$(basename "$baseline")"
[[ -r $forge && -r $base && $forge != "$base" ]] || { echo "Need distinct readable Forge dylibs" >&2; exit 2; }
cd "$(dirname "$0")"
export FORGE_NO_LLVM_FALLBACK=1
rustc=$(rustup which --toolchain nightly-2026-11-13 rustc)
sysroot=$("$rustc" --print sysroot)
objdump="$sysroot/lib/rustlib/aarch64-apple-darwin/bin/llvm-objdump"
[[ -x $objdump ]] || { echo "Install llvm-tools-preview for nightly-2026-11-13" >&2; exit 2; }
export DYLD_LIBRARY_PATH="$sysroot/lib${DYLD_LIBRARY_PATH:+:$DYLD_LIBRARY_PATH}"
cpu=${TARGET_CPU:-native}
echo "Target CPU: $cpu" >&2
"$rustc" -vV >&2
sysctl -n machdep.cpu.brand_string >&2
mkdir -p out
flags=(--target=aarch64-apple-darwin --edition=2024 --crate-type=lib --emit=obj -Copt-level=3 -Cpanic=abort "-Ctarget-cpu=$cpu")
for arm in forge llvm base; do
    opts=()
    case "$arm" in
        forge) opts+=("-Zcodegen-backend=$forge");;
        base) opts+=("-Zcodegen-backend=$base");;
    esac
    FORGE_BENCH_ARM="$arm" "$rustc" "${flags[@]}" "${opts[@]}" kernel.rs -o "out/$arm.o"
    "$objdump" -dr "out/$arm.o" >"out/$arm.asm"
done
xcrun clang -O3 -Wall -Wextra -Werror bench.c out/{base,forge,llvm}.o -o out/bench
out/bench --check
out/bench

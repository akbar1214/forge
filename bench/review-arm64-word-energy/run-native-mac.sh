#!/usr/bin/env bash
set -euo pipefail
if [[ "$(uname -s)" != Darwin || "$(uname -m)" != arm64 ]]; then
    echo "Run directly on an Apple Silicon Mac (not Rosetta)." >&2; exit 2
fi
if [[ $# != 2 || $1 != /* || $2 != /* || ! -f $1 || ! -f $2 ]]; then
    echo "usage: $0 /absolute/main/librustc_codegen_forge.dylib /absolute/patched/librustc_codegen_forge.dylib" >&2; exit 2
fi
main=$1 patch=$2
cd "$(dirname "$0")"
out=${OUTPUT_DIR:-native-results}
mkdir -p "$out"
RUSTC=${RUSTC:-rustc}
CC=${CC:-cc}
cpu=${TARGET_CPU:-native}
"$RUSTC" -vV > "$out/toolchain.txt"
{ uname -a; sysctl -n machdep.cpu.brand_string; echo "target-cpu=$cpu"; } > "$out/mac.txt"
flags=(--crate-type lib --edition 2024 --target aarch64-apple-darwin --emit obj -C opt-level=3 -C panic=abort -C target-cpu="$cpu")
FORGE_NO_LLVM_FALLBACK=1 "$RUSTC" "${flags[@]}" --cfg forge_main -Zcodegen-backend="$main" probe.rs -o "$out/main.o"
FORGE_NO_LLVM_FALLBACK=1 "$RUSTC" "${flags[@]}" --cfg forge_fix -Zcodegen-backend="$patch" probe.rs -o "$out/patched.o"
FORGE_NO_LLVM_FALLBACK=1 FORGE_VECTORIZE=0 "$RUSTC" "${flags[@]}" --cfg forge_fix -Zcodegen-backend="$patch" probe.rs -o "$out/scalar.o"
"$RUSTC" "${flags[@]}" --cfg llvm_ref probe.rs -o "$out/llvm.o"
"$RUSTC" "${flags[@]}" --cfg forge_main probe.rs -o "$out/llvm-duplicate.o"
for f in main patched scalar llvm; do
    xcrun otool -tvV "$out/$f.o" > "$out/$f.asm"
done
link() { "$CC" -O2 -fno-vectorize -fno-slp-vectorize run.c "$out/$1.o" "$out/llvm.o" "$out/$2.o" -o "$out/$3"; }
link main patched bench
link main scalar fallback
link llvm-duplicate patched aa
"$out/bench"
"$out/fallback"
"$out/bench" bench > "$out/timings.csv"
"$out/aa" bench > "$out/llvm-aa.csv"
if command -v python3 >/dev/null 2>&1; then
    python3 summarize.py "$out/timings.csv" "$out/llvm-aa.csv" | tee "$out/summary.txt"
else
    printf 'Raw results: %s/timings.csv and %s/llvm-aa.csv\n' "$out" "$out"
fi

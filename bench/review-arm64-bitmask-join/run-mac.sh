#!/usr/bin/env bash
set -euo pipefail
if [[ $# != 2 || $1 != /* || $2 != /* || ! -f $1 || ! -f $2 ]]; then
    echo "usage: $0 /abs/forge-main.dylib /abs/forge-patched.dylib" >&2
    exit 2
fi
if [[ $(uname -s) != Darwin || $(uname -m) != arm64 ]]; then
    echo "This runner requires native arm64 macOS." >&2
    exit 2
fi
here=$(cd "$(dirname "$0")" && pwd)
out=$(mktemp -d)
trap 'rm -rf "$out"' EXIT
toolchain=nightly-2026-11-13
cpu=${TARGET_CPU:-native}
RUSTC=${RUSTC:-rustc}
echo "# Machine: $(sysctl -n machdep.cpu.brand_string); macOS $(sw_vers -productVersion); CPU option $cpu"
"$RUSTC" "+$toolchain" -vV | sed 's/^/# /'
for name in llvm main patch; do
    backend=()
    case "$name" in main) backend=("-Zcodegen-backend=$1");; patch) backend=("-Zcodegen-backend=$2");; esac
    FORGE_NO_LLVM_FALLBACK=1 "$RUSTC" "+$toolchain" --edition=2024 --crate-type=lib --emit=obj --target=aarch64-apple-darwin \
        -Copt-level=3 -Cpanic=abort "-Ctarget-cpu=$cpu" "${backend[@]}" --cfg "backend_$name" "$here/kernels.rs" -o "$out/$name.o"
done
cc -O3 -Wall -Wextra -Werror "$here/bench.c" "$out/"{llvm,main,patch}.o -o "$out/bench"
"$out/bench"

# Verify AArch64 unsigned rounded SIMD average on Apple Silicon

Patch base: upstream Forge `e935831b5230e50a3bc8eec91c6be8b000546be5`.
Use the pristine commit for the baseline plugin, and the fork branch with
this patch for the patched plugin. This patch does not depend on other
candidate branches.

For unsigned lane values, the widened sum is
`x + y = 2*(x & y) + (x ^ y)`. The bitwise ceiling average
`(x & y) + ((x ^ y) >> 1) + ((x ^ y) & 1)` is therefore exactly
NEON `urhadd`, without overflow. Forge matches the exact same operands,
per-lane shift of one and parity mask of one, and only uses the defined
16-byte arrangements `.16b`, `.8h` and `.4s`. Shared XOR consumers
are preserved. This is a backend instruction-selection change, not a new
vectorization policy.

## Reproduce on a real Mac

Use a native arm64 shell (not Rosetta) and Xcode command-line tools. Install
the pinned Rust nightly if missing:

```sh
rustup toolchain install nightly-2026-11-13 --profile minimal \
  -c rustc-dev -c rust-src -c llvm-tools -c clippy
```

In each checkout, build the native plugin. Set distinct absolute Cargo
target directories so patched and unpatched objects are not mixed:

```sh
# In the exact pristine source:
CARGO_TARGET_DIR=/absolute/main-target cargo +nightly-2026-11-13 \
  build --locked -p rustc_codegen_forge
# In the candidate branch:
CARGO_TARGET_DIR=/absolute/patch-target cargo +nightly-2026-11-13 \
  build --locked -p rustc_codegen_forge
```

Run from this directory:

```sh
MAIN=/absolute/main-target/debug/librustc_codegen_forge.dylib
PATCH=/absolute/patch-target/debug/librustc_codegen_forge.dylib
ASM_DIR=mac-asm bash run-mac.sh "$MAIN" "$PATCH"    # correctness + disassembly
BENCH_N=128 bash run-mac.sh "$MAIN" "$PATCH" --bench > run1.csv
BENCH_N=128 bash run-mac.sh "$MAIN" "$PATCH" --bench > run2.csv
python3 summarize.py run1.csv run2.csv
```

The runner uses stock LLVM and strict clean/patched Forge for identical Rust
source and -O3 flags. Its scalar oracle covers 8/16/32-bit lanes, all 65,536
ordered byte pairs, random and extreme words including wrap boundaries,
empty/small loops, misalignment, and guard pages. No GNU-only tools are
needed. `TARGET_CPU` defaults to `native`; use the same value on both
runs. The timing estimates uncontended kernel throughput (minimum of nine
short batches, 18 rounds, six orders, both LLVM/patch orderings) with a
second identical LLVM A/A control. Default 128 vectors is 2 KiB per operand.
After the default, try `BENCH_N=16`, `1024` and `8192`. Record actual Apple
chip and OS, keep power mode fixed, and repeat if LLVM A/A jitter approaches
the paired win. A repeatable win should appear above A/A noise in both
run orders; report aligned and misaligned separately. No claim of a win on
Apple hardware is made without those results.

## Verified before handoff

- Actual strict patched Mach-O objects for `apple-m1` and `apple-m4`
  contain one `urhadd` instruction in each loop for bytes, halfwords and
  words: 7 loop instructions total, versus 12 for clean Forge and 9 for
  pinned LLVM 23.1.5. LLVM uses `eor; uhadd; and; add` and has shorter
  pointer bookkeeping; instruction counts are not a speed ratio.
- Generated AArch64 GNU/Linux ELF versions also passed 1,274,744 lane
  checks per backend in Unicorn, including exhaustive byte pairs and
  inaccessible pages. This verifies instruction behavior, not timing.
- The native runner itself passed 4,089,588 checks when smoke-tested on
  the Linux x86-64 host using three stock-codegen objects. It has not
  been executed on a Mac in this run.

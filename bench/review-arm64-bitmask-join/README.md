# NEON threshold-to-bitmask review

Build the main and patched Forge backend with `cargo build --locked -p rustc_codegen_forge` in separate checkouts on native Apple Silicon. Then, from this directory, run:

```sh
bash run-mac.sh /absolute/path/to/main/librustc_codegen_forge.dylib \
  /absolute/path/to/patched/librustc_codegen_forge.dylib > bitmask-join.csv
python3 summarize.py bitmask-join.csv > bitmask-join-summary.csv
```

The runner compares unmodified Forge, patched Forge, and LLVM with the same Rust source, toolchain, target CPU and optimization level. It verifies both threshold kernels against a scalar oracle before timing and rotates timing order across 20 rounds, including an LLVM A/A arm. The summary reports median time saved per matched round (positive is better), both run orders, and A/A noise. Keep the raw CSV and its machine metadata; don't infer speed from the cross-compiled instruction count alone.

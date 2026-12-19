#!/usr/bin/env python3
"""Turn run-mac.sh output into paired timing summaries, not independent ratios."""
import argparse
import collections
import csv
import statistics
import sys

cli = argparse.ArgumentParser(description=__doc__)
cli.add_argument("csv", help="run-mac.sh output")
args = cli.parse_args()
groups = collections.defaultdict(lambda: collections.defaultdict(dict))
with open(args.csv, newline="") as source:
    for row in csv.DictReader(line for line in source if not line.startswith("#")):
        key = row["kernel"], int(row["tiles"])
        group = groups[key][int(row["round"])]
        arm = row["backend"]
        if arm in group:
            sys.exit(f"duplicate row for {key}, round {row['round']}, {arm}")
        group[arm] = int(row["position"]), float(row["ns_per_call"]), row["checksum"]

patch, llvm, main, aa = "forge_patch", "llvm", "forge_main", "llvm_AA"
arms = {patch, llvm, main, aa}


def savings(rows, numerator, denominator, order=None, absolute=False):
    samples = []
    for row in rows:
        first, n, _ = row[numerator]
        second, d, _ = row[denominator]
        if order is None or (first < second) == order:
            x = 100 * (1 - n / d)
            samples.append(abs(x) if absolute else x)
    return f"{statistics.median(samples):.2f}" if samples else "NA"


out = csv.writer(sys.stdout, lineterminator="\n")
out.writerow((
    "kernel", "tiles", "pixels", "paired_rounds",
    "patch_median_ns", "llvm_median_ns", "main_median_ns",
    "saved_vs_llvm_pct", "saved_vs_main_pct",
    "vs_llvm_patch_first_pct", "vs_llvm_llvm_first_pct",
    "vs_main_patch_first_pct", "vs_main_main_first_pct", "llvm_aa_abs_pct",
))
if not groups:
    sys.exit("no timing results")
for (kernel, tiles), rounds in sorted(groups.items()):
    rows = list(rounds.values())
    for i, row in rounds.items():
        if set(row) != arms or any(v[1] <= 0 for v in row.values()):
            sys.exit(f"incomplete or invalid round for {(kernel, tiles)}, round {i}")
        if len({v[2] for v in row.values()}) != 1:
            sys.exit(f"checksum mismatch for {(kernel, tiles)}, round {i}")
    out.writerow((
        kernel, tiles, 32 * tiles, len(rows),
        *(f"{statistics.median(row[arm][1] for row in rows):.2f}" for arm in (patch, llvm, main)),
        savings(rows, patch, llvm), savings(rows, patch, main),
        savings(rows, patch, llvm, True), savings(rows, patch, llvm, False),
        savings(rows, patch, main, True), savings(rows, patch, main, False),
        savings(rows, aa, llvm, absolute=True),
    ))

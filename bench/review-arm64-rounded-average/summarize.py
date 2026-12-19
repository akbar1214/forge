#!/usr/bin/env python3
from collections import defaultdict
import csv
import statistics
import sys

median = statistics.median
for file in sys.argv[1:]:
    d = defaultdict(list)
    with open(file, newline="") as f:
        for row in csv.DictReader(f):
            d[(row["kernel"], row["vectors"], row["lane_offset"])].append(row)
    print(file)
    print("kernel vectors off   main ns  patch ns   LLVM ns   vs LLVM  LLVM A/A  patch first  LLVM first")
    for key, rows in d.items():
        base, patch, stock, aa = (
            [float(r[k]) for r in rows] for k in ("baseline_ns", "patched_ns", "llvm_ns", "llvm_aa_ns")
        )
        gain = [100*(1-p/l) for p,l in zip(patch,stock)]
        noise = median([100*abs(1-a/l) for a,l in zip(aa,stock)])
        first = [g for g,r in zip(gain,rows) if r["order"].index("1") < r["order"].index("2")]
        second = [g for g,r in zip(gain,rows) if r["order"].index("1") > r["order"].index("2")]
        print(f"{' '.join(key):16s} {median(base):9.2f} {median(patch):9.2f} {median(stock):9.2f} {median(gain):8.2f}% {noise:8.2f}% {median(first):10.2f}% {median(second):10.2f}%")

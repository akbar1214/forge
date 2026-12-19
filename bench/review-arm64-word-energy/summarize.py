#!/usr/bin/env python3
"""Show min/median and paired changes, including same-source LLVM A/A."""
import csv
from collections import defaultdict
from statistics import median
import sys

for path in sys.argv[1:]:
    aa = "aa" in path.rsplit("/", 1)[-1]
    rows = defaultdict(list)
    with open(path, newline="") as f:
        for r in csv.DictReader(f):
            rows[int(r["elements"]), int(r["buffers"])].append(r)
    print("\n" + path)
    print("elements buffers | Forge-main / LLVM-duplicate | LLVM | patched | paired vs main | paired vs LLVM | LLVM-first / last")
    for (n, ring), rs in rows.items():
        vals = [[float(r[k]) for r in rs] for k in ("main_ns", "llvm_ns", "patched_ns")]
        j = 0 if aa else 2
        rel = [100 * (a / b - 1) for a, b in zip(vals[j], vals[1])]
        base = [100 * (a / b - 1) for a, b in zip(vals[2], vals[0])]
        first = [d for d, r in zip(rel, rs) if r["order"].index("1") < r["order"].index(str(j))]
        last = [d for d, r in zip(rel, rs) if r["order"].index("1") > r["order"].index(str(j))]
        nums = " | ".join(f"{min(v):9.2f}/{median(v):9.2f}" for v in vals)
        print(f"{n:8} {ring:7} | {nums} | {median(base):+7.1f}% | {median(rel):+7.1f}% | "
              f"{median(first):+7.1f}% / {median(last):+7.1f}%")

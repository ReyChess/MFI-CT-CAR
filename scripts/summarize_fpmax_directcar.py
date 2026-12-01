#!/usr/bin/env python3
"""Aggregate the five-run FPMax + DirectCAR campaign."""

import csv
import statistics
from collections import defaultdict
from pathlib import Path

ROOT = Path(__file__).resolve().parents[1]
rows = list(csv.DictReader((ROOT / "results" / "fpmax_directcar_runs.csv").open()))
groups = defaultdict(list)
for row in rows:
    groups[(row["dataset"], row["support"])].append(row)

output = []
for (dataset, support), group in sorted(groups.items()):
    first = group[0]
    output.append({
        "dataset": dataset,
        "support": support,
        "global_mfis": first["global_mfis"],
        "class_containing_mfis": first["class_containing_mfis"],
        "discarded_nonclass_mfis": first["discarded_nonclass_mfis"],
        "discarded_nonclass_pct": f"{100 * int(first['discarded_nonclass_mfis']) / int(first['global_mfis']):.4f}",
        "direct_cars": first["direct_cars"],
        "rule_set_equal_to_mfi_ct_car": int(all(row["rule_set_equal_to_mfi_ct_car"] == "1" for row in group)),
        "median_fpmax_internal_ms": f"{statistics.median(float(row['fpmax_internal_ms']) for row in group):.3f}",
        "median_postprocess_ms": f"{statistics.median(float(row['postprocess_ms']) for row in group):.3f}",
        "median_pipeline_ms": f"{statistics.median(float(row['pipeline_ms']) for row in group):.3f}",
        "max_fpmax_reported_memory_mb": f"{max(float(row['fpmax_reported_memory_mb']) for row in group):.3f}",
        "repetitions": len(group),
    })

path = ROOT / "results" / "fpmax_directcar_aggregate.csv"
with path.open("w", newline="") as handle:
    writer = csv.DictWriter(handle, fieldnames=output[0].keys())
    writer.writeheader()
    writer.writerows(output)
print(path)

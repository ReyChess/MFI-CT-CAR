#!/usr/bin/env python3
"""Create manuscript-level aggregates and class-aware supplementary tables."""

from __future__ import annotations

import csv
import statistics
from collections import defaultdict
from pathlib import Path

ROOT = Path(__file__).resolve().parents[1]
RESULTS = ROOT / "results"


def read_runs() -> list[dict[str, str]]:
    with (RESULTS / "improved_main_runs.csv").open(newline="", encoding="utf-8") as handle:
        return list(csv.DictReader(handle))


def median(rows: list[dict[str, str]], key: str) -> float:
    return statistics.median(float(row[key]) for row in rows)


def parse_class_section(path: Path) -> list[dict[str, str]]:
    lines = path.read_text(encoding="utf-8").splitlines()
    marker = next(i for i, line in enumerate(lines) if line.startswith("class,rules,"))
    return list(csv.DictReader(lines[marker:]))


def main() -> None:
    runs = read_runs()
    groups: dict[tuple[str, float, str], list[dict[str, str]]] = defaultdict(list)
    for row in runs:
        groups[(row["dataset"], float(row["support"]), row["method"])].append(row)

    aggregate = []
    for (dataset, support, method), rows in sorted(groups.items()):
        first = rows[0]
        aggregate.append({
            "dataset": dataset,
            "support": support,
            "method": method,
            "rules": first["total_rules"],
            "coverage_correct": first["coverage_correct_ratio"],
            "coverage_any": first["coverage_any_ratio"],
            "coverage_incorrect_any": first["coverage_incorrect_any_ratio"],
            "coverage_conflict": first["coverage_conflict_ratio"],
            "coverage_correct_only": first["coverage_correct_only_ratio"],
            "coverage_incorrect_only": first["coverage_incorrect_only_ratio"],
            "coverage_correct_incorrect_conflict": first["coverage_correct_incorrect_conflict_ratio"],
            "coverage_uncovered": first["coverage_uncovered_ratio"],
            "avg_rule_activations_per_transaction": first["avg_rule_activations_per_transaction"],
            "median_external_wall_ms": f"{median(rows, 'external_wall_ms'):.3f}",
            "median_mining_ms": f"{median(rows, 'runtime_ms'):.3f}",
            "peak_rss_kb": max(int(row["peak_rss_kb"]) for row in rows),
            "repetitions": len(rows),
        })

    with (RESULTS / "improved_aggregate.csv").open("w", newline="", encoding="utf-8") as handle:
        writer = csv.DictWriter(handle, fieldnames=aggregate[0].keys())
        writer.writeheader()
        writer.writerows(aggregate)

    class_rows = []
    for dataset, support, method in sorted(groups):
        folder = "MFI" if method == "MFI-CT-CAR" else "FI"
        name = "MFI_DirectCAR_Summary.txt" if folder == "MFI" else "FI_CAR_Summary.txt"
        path = ROOT / "runs" / dataset / f"s{support:g}" / folder / "r1" / name
        for row in parse_class_section(path):
            row = {"dataset": dataset, "support": support, "method": method, **row}
            class_rows.append(row)

    with (RESULTS / "improved_class_metrics.csv").open("w", newline="", encoding="utf-8") as handle:
        writer = csv.DictWriter(handle, fieldnames=class_rows[0].keys())
        writer.writeheader()
        writer.writerows(class_rows)

    collapse_rows = []
    by_condition: dict[tuple[str, float, str], list[dict[str, str]]] = defaultdict(list)
    for row in class_rows:
        by_condition[(row["dataset"], float(row["support"]), row["method"])].append(row)
    for (dataset, support, method), rows in sorted(by_condition.items()):
        coverages = [float(row["class_correct_coverage"]) for row in rows]
        nonzero = [row["class"] for row in rows if int(row["rules"]) > 0]
        zero = [row["class"] for row in rows if int(row["rules"]) == 0]
        collapse_rows.append({
            "dataset": dataset, "support": support, "method": method,
            "classes": len(rows), "classes_with_rules": len(nonzero),
            "classes_without_rules": len(zero),
            "class_labels_with_rules": ";".join(nonzero),
            "class_labels_without_rules": ";".join(zero),
            "macro_class_correct_coverage": f"{statistics.mean(coverages):.8f}",
            "minimum_class_correct_coverage": f"{min(coverages):.8f}",
        })
    with (RESULTS / "class_collapse_summary.csv").open("w", newline="", encoding="utf-8") as handle:
        writer = csv.DictWriter(handle, fieldnames=collapse_rows[0].keys())
        writer.writeheader(); writer.writerows(collapse_rows)


if __name__ == "__main__":
    main()

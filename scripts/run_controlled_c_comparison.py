#!/usr/bin/env python3
"""Controlled C comparison: global MFI+filter+DirectCAR vs class-seeded MFI-CT-CAR."""

from __future__ import annotations

import argparse
import csv
import os
import re
import shutil
import statistics
import subprocess
import time
from pathlib import Path

ROOT = Path(__file__).resolve().parents[1]
SOURCE = ROOT / "src" / "MFI_CT_CAR.c"
RULE = re.compile(r"^\{(.*?)\}\s+->\s+\{(\d+)\}")


def compile_binaries() -> dict[str, Path]:
    (ROOT / "bin").mkdir(exist_ok=True)
    binaries = {
        "class_seeded": ROOT / "bin" / "MFI_CT_CAR",
        "global_filter": ROOT / "bin" / "Global_MFI_CT_DirectCAR",
    }
    common = ["gcc", "-O3", "-std=gnu11", "-msse4.2"]
    subprocess.run([*common, str(SOURCE), "-lm", "-o", str(binaries["class_seeded"])], check=True)
    subprocess.run([*common, "-DGLOBAL_TWO_STAGE", str(SOURCE), "-lm", "-o", str(binaries["global_filter"])], check=True)
    return binaries


def read_summary(path: Path) -> dict[str, str]:
    values: dict[str, str] = {}
    for line in path.read_text(encoding="utf-8").splitlines():
        if not line or line.startswith("class,"):
            break
        if "," in line:
            key, value = line.split(",", 1)
            values[key] = value
    return values


def read_rules(path: Path) -> set[tuple[tuple[int, ...], int]]:
    result = set()
    for line in path.read_text(encoding="utf-8").splitlines():
        match = RULE.match(line)
        if match:
            result.add((tuple(sorted(map(int, match.group(1).split()))), int(match.group(2))))
    return result


def run_one(binary: Path, dataset: Path, support: float, confidence: float, run_dir: Path, method: str):
    run_dir.mkdir(parents=True, exist_ok=True)
    started = time.perf_counter_ns()
    pid = os.fork()
    if pid == 0:
        os.chdir(run_dir)
        with open("stdout.txt", "w") as out:
            os.dup2(out.fileno(), 1)
            os.dup2(out.fileno(), 2)
            os.execv(binary, [str(binary), str(dataset), str(support), str(confidence)])
    _, status, usage = os.wait4(pid, 0)
    wall_ms = (time.perf_counter_ns() - started) / 1_000_000
    if os.waitstatus_to_exitcode(status) != 0:
        raise RuntimeError(f"failed: {method}, {dataset.name}, support={support}")
    if method == "class_seeded":
        output = run_dir / "MFI_CTOut.txt"
        summary = run_dir / "MFI_DirectCAR_Summary.txt"
    else:
        output = run_dir / "Global_MFI_CT_DirectCAR_Out.txt"
        summary = run_dir / "Global_MFI_CT_DirectCAR_Summary.txt"
    return read_rules(output), read_summary(summary), wall_ms, usage.ru_maxrss


def main() -> None:
    parser = argparse.ArgumentParser()
    parser.add_argument("--datasets", nargs="+", default=["adult", "breast_cancer", "car", "mushroom", "nursery", "tic_tac_toe", "voting"])
    parser.add_argument("--supports", nargs="+", type=float, default=[0.05, 0.10])
    parser.add_argument("--confidence", type=float, default=0.80)
    parser.add_argument("--repetitions", type=int, default=5)
    parser.add_argument("--output", default="results/controlled_c_runs.csv")
    args = parser.parse_args()
    binaries = compile_binaries()
    rows = []

    for dataset_name in args.datasets:
        dataset = ROOT / "transactional" / f"{dataset_name}.dat"
        for support in args.supports:
            for repetition in range(1, args.repetitions + 1):
                # Balanced AB/BA execution order limits systematic warm-cache bias.
                order = ["class_seeded", "global_filter"] if repetition % 2 else ["global_filter", "class_seeded"]
                observed = {}
                for method in order:
                    run_dir = ROOT / "runs" / "controlled_c" / dataset_name / f"s{support:g}" / f"r{repetition}" / method
                    rules, summary, wall_ms, rss = run_one(binaries[method], dataset, support, args.confidence, run_dir, method)
                    observed[method] = (rules, summary, wall_ms, rss)
                equal = observed["class_seeded"][0] == observed["global_filter"][0]
                if not equal:
                    a, b = observed["class_seeded"][0], observed["global_filter"][0]
                    raise AssertionError(f"rule mismatch {dataset_name} {support}: missing={len(a-b)}, extra={len(b-a)}")
                for method in ("class_seeded", "global_filter"):
                    rules, summary, wall_ms, rss = observed[method]
                    rows.append({
                        "dataset": dataset_name, "support": support, "confidence": args.confidence,
                        "repetition": repetition, "method": method,
                        "direct_cars": len(rules), "rule_set_equal": int(equal),
                        "class_containing_mfis": summary["total_class_containing_maximal_patterns"],
                        "global_mfis": summary.get("total_global_mfis", ""),
                        "discarded_nonclass_mfis": summary.get("discarded_nonclass_mfis", ""),
                        "controlled_runtime_ms": summary["runtime_ms"],
                        "external_wall_ms": f"{wall_ms:.3f}", "peak_rss_kb": rss,
                    })
    output = ROOT / args.output
    output.parent.mkdir(parents=True, exist_ok=True)
    with output.open("w", newline="", encoding="utf-8") as handle:
        writer = csv.DictWriter(handle, fieldnames=rows[0].keys())
        writer.writeheader(); writer.writerows(rows)
    aggregate = []
    for dataset_name in args.datasets:
        for support in args.supports:
            for method in ("class_seeded", "global_filter"):
                group = [row for row in rows if row["dataset"] == dataset_name and
                         float(row["support"]) == support and row["method"] == method]
                first = group[0]
                aggregate.append({
                    "dataset": dataset_name, "support": support, "method": method,
                    "median_runtime_ms": f"{statistics.median(float(row['controlled_runtime_ms']) for row in group):.6f}",
                    "median_wall_ms": f"{statistics.median(float(row['external_wall_ms']) for row in group):.3f}",
                    "peak_rss_kb": max(int(row["peak_rss_kb"]) for row in group),
                    "direct_cars": first["direct_cars"],
                    "class_containing_mfis": first["class_containing_mfis"],
                    "global_mfis": first["global_mfis"],
                    "discarded_nonclass_mfis": first["discarded_nonclass_mfis"],
                    "repetitions": len(group), "rule_set_equal": min(int(row["rule_set_equal"]) for row in group),
                })
    aggregate_path = ROOT / "results" / "controlled_c_aggregate.csv"
    with aggregate_path.open("w", newline="", encoding="utf-8") as handle:
        writer = csv.DictWriter(handle, fieldnames=aggregate[0].keys())
        writer.writeheader(); writer.writerows(aggregate)
    shutil.rmtree(ROOT / "runs" / "controlled_c")
    print(output)


if __name__ == "__main__":
    main()

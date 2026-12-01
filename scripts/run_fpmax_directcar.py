#!/usr/bin/env python3
"""Evaluate the two-stage FPMax -> class filter -> DirectCAR baseline."""

from __future__ import annotations

import argparse
import csv
import os
import re
import shutil
import subprocess
import time
from pathlib import Path

ROOT = Path(__file__).resolve().parents[1]
SPMF = ROOT / "external" / "spmf.jar"
FP_PATTERN = re.compile(r"^(.*?)\s+#SUP:\s+(\d+)\s*$")
MFI_RULE = re.compile(r"^\{(.*?)\}\s+->\s+\{(\d+)\}")
SPMF_TIME = re.compile(r"Total time ~\s+(\d+) ms")
SPMF_MEMORY = re.compile(r"Max memory usage:\s+([0-9.]+) mb")


def load_transactions(path: Path):
    transactions = [tuple(map(int, line.split())) for line in path.read_text().splitlines() if line.strip()]
    classes = {transaction[-1] for transaction in transactions}
    sets = [set(transaction) for transaction in transactions]
    return transactions, sets, classes


def convert(fpmax_output: Path, transaction_sets: list[set[int]], classes: set[int], confidence: float):
    global_mfis = class_mfis = 0
    rules = set()
    for line in fpmax_output.read_text(encoding="utf-8").splitlines():
        match = FP_PATTERN.match(line)
        if not match:
            continue
        global_mfis += 1
        pattern = frozenset(map(int, match.group(1).split()))
        pattern_classes = pattern & classes
        if len(pattern_classes) != 1:
            continue
        class_mfis += 1
        cls = next(iter(pattern_classes))
        antecedent = frozenset(pattern - {cls})
        if not antecedent:
            continue
        pattern_support = int(match.group(2))
        antecedent_support = sum(antecedent <= transaction for transaction in transaction_sets)
        if antecedent_support and pattern_support / antecedent_support + 1e-12 >= confidence:
            rules.add((tuple(sorted(antecedent)), cls))
    return global_mfis, class_mfis, rules


def mfi_rules(path: Path):
    rules = set()
    for line in path.read_text(encoding="utf-8").splitlines():
        match = MFI_RULE.match(line)
        if match:
            rules.add((tuple(sorted(map(int, match.group(1).split()))), int(match.group(2))))
    return rules


def main() -> None:
    parser = argparse.ArgumentParser()
    parser.add_argument("--datasets", nargs="+", required=True)
    parser.add_argument("--supports", nargs="+", type=float, required=True)
    parser.add_argument("--confidence", type=float, default=0.8)
    parser.add_argument("--repetitions", type=int, default=5)
    parser.add_argument("--output", default="results/fpmax_directcar_runs.csv")
    args = parser.parse_args()
    rows = []
    for dataset in args.datasets:
        dat = ROOT / "transactional" / f"{dataset}.dat"
        _, transaction_sets, classes = load_transactions(dat)
        for support in args.supports:
            expected = None
            for repetition in range(1, args.repetitions + 1):
                run_dir = ROOT / "runs" / "fpmax_directcar" / dataset / f"s{support:g}" / f"r{repetition}"
                run_dir.mkdir(parents=True, exist_ok=True)
                fp_output = run_dir / "fpmax_patterns.txt"
                stdout = run_dir / "stdout.txt"
                command = ["java", "-cp", str(SPMF), "ca.pfv.spmf.gui.Main", "run", "FPMax",
                           str(dat), str(fp_output), f"{support * 100:g}%"]
                started = time.perf_counter_ns()
                with stdout.open("w", encoding="utf-8") as out:
                    proc = subprocess.Popen(command, cwd=run_dir, stdout=out, stderr=subprocess.STDOUT)
                    _, status, usage = os.wait4(proc.pid, 0)
                mining_external_ms = (time.perf_counter_ns() - started) / 1_000_000
                if os.waitstatus_to_exitcode(status) != 0:
                    raise RuntimeError(f"FPMax failed: {dataset}, {support}, repetition {repetition}")
                log = stdout.read_text(encoding="utf-8")
                internal_match = SPMF_TIME.search(log)
                memory_match = SPMF_MEMORY.search(log)
                post_started = time.perf_counter_ns()
                global_mfis, class_mfis, rules = convert(fp_output, transaction_sets, classes, args.confidence)
                post_ms = (time.perf_counter_ns() - post_started) / 1_000_000

                if expected is None:
                    check_dir = run_dir / "mfi_check"
                    check_dir.mkdir(exist_ok=True)
                    subprocess.run([str(ROOT / "bin" / "MFI_CT_CAR"), str(dat), str(support), str(args.confidence)],
                                   cwd=check_dir, check=True, stdout=subprocess.DEVNULL)
                    expected = mfi_rules(check_dir / "MFI_CTOut.txt")
                    shutil.rmtree(check_dir)
                equal = rules == expected
                if not equal:
                    raise AssertionError(f"rule mismatch: {dataset}, {support}: missing={len(expected-rules)}, extra={len(rules-expected)}")
                rows.append({
                    "dataset": dataset, "support": support, "confidence": args.confidence,
                    "repetition": repetition, "global_mfis": global_mfis,
                    "class_containing_mfis": class_mfis, "discarded_nonclass_mfis": global_mfis - class_mfis,
                    "direct_cars": len(rules), "rule_set_equal_to_mfi_ct_car": int(equal),
                    "fpmax_external_ms": f"{mining_external_ms:.3f}",
                    "fpmax_internal_ms": internal_match.group(1) if internal_match else "",
                    "fpmax_reported_memory_mb": memory_match.group(1) if memory_match else "",
                    "postprocess_ms": f"{post_ms:.3f}",
                    "pipeline_ms": f"{mining_external_ms + post_ms:.3f}",
                    "peak_rss_kb": usage.ru_maxrss,
                })
                fp_output.unlink()
    output = ROOT / args.output
    output.parent.mkdir(parents=True, exist_ok=True)
    with output.open("w", newline="", encoding="utf-8") as handle:
        writer = csv.DictWriter(handle, fieldnames=rows[0].keys())
        writer.writeheader()
        writer.writerows(rows)
    print(output)


if __name__ == "__main__":
    main()

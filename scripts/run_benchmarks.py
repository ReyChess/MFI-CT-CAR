#!/usr/bin/env python3
"""Run both CAR miners under identical external measurement conditions."""

from __future__ import annotations

import argparse
import csv
import os
import subprocess
import threading
import time
from pathlib import Path


ROOT = Path(__file__).resolve().parents[1]
BINARIES = {
    "MFI": ROOT / "bin" / "MFI_CT_CAR",
    "FI": ROOT / "bin" / "FI_CAR",
}
SUMMARY = {"MFI": "MFI_DirectCAR_Summary.txt", "FI": "FI_CAR_Summary.txt"}
RULES = {"MFI": "MFI_CTOut.txt", "FI": "FI_CAR_Out.txt"}


def parse_summary(path: Path) -> dict[str, str]:
    values: dict[str, str] = {}
    with path.open(newline="", encoding="utf-8") as handle:
        for row in csv.reader(handle):
            if not row:
                break
            if len(row) >= 2:
                values[row[0]] = row[1]
    return values


def run_one(dataset: str, method: str, support: float, confidence: float,
            repetition: int, timeout: int, keep_rules: bool) -> dict:
    dat = (ROOT / "transactional" / f"{dataset}.dat").resolve()
    run_dir = ROOT / "runs" / dataset / f"s{support:g}" / method / f"r{repetition}"
    run_dir.mkdir(parents=True, exist_ok=True)
    command = [str(BINARIES[method].resolve()), str(dat), str(support), str(confidence)]
    started = time.perf_counter_ns()
    stdout_path, stderr_path = run_dir / "stdout.txt", run_dir / "stderr.txt"
    timed_out = threading.Event()
    with stdout_path.open("w", encoding="utf-8") as stdout_handle, \
         stderr_path.open("w", encoding="utf-8") as stderr_handle:
        proc = subprocess.Popen(command, cwd=run_dir, stdout=stdout_handle,
                                stderr=stderr_handle, text=True)
        def terminate() -> None:
            timed_out.set()
            try:
                proc.kill()
            except ProcessLookupError:
                pass
        timer = threading.Timer(timeout, terminate)
        timer.start()
        _, status, usage = os.wait4(proc.pid, 0)
        timer.cancel()
        proc.returncode = os.waitstatus_to_exitcode(status)
    elapsed_ms = (time.perf_counter_ns() - started) / 1_000_000
    record = {
        "dataset": dataset, "method": method, "support": support,
        "confidence": confidence, "repetition": repetition,
        "exit_code": proc.returncode, "timed_out": int(timed_out.is_set()),
        "external_wall_ms": round(elapsed_ms, 3),
        "peak_rss_kb": int(usage.ru_maxrss),
    }
    summary_path = run_dir / SUMMARY[method]
    if summary_path.exists():
        record.update(parse_summary(summary_path))
    rules_path = run_dir / RULES[method]
    record["rules_file_bytes"] = rules_path.stat().st_size if rules_path.exists() else 0
    if rules_path.exists() and not keep_rules:
        rules_path.unlink()
    return record


def main() -> None:
    parser = argparse.ArgumentParser()
    parser.add_argument("--datasets", nargs="+", required=True)
    parser.add_argument("--supports", nargs="+", type=float, required=True)
    parser.add_argument("--confidence", type=float, default=0.8)
    parser.add_argument("--methods", nargs="+", choices=sorted(BINARIES), default=["MFI", "FI"])
    parser.add_argument("--repetitions", type=int, default=3)
    parser.add_argument("--timeout", type=int, default=900)
    parser.add_argument("--keep-rules", action="store_true")
    parser.add_argument("--output", default="results/raw_runs.csv")
    args = parser.parse_args()
    records = []
    output = ROOT / args.output
    output.parent.mkdir(parents=True, exist_ok=True)
    for dataset in args.datasets:
        for support in args.supports:
            for method in args.methods:
                for repetition in range(1, args.repetitions + 1):
                    print(dataset, support, method, repetition, flush=True)
                    record = run_one(dataset, method, support, args.confidence,
                                     repetition, args.timeout, args.keep_rules)
                    records.append(record)
                    # A checkpoint survives interruption or a later timeout.
                    fields = sorted({key for item in records for key in item})
                    with output.open("w", newline="", encoding="utf-8") as handle:
                        writer = csv.DictWriter(handle, fieldnames=fields)
                        writer.writeheader()
                        writer.writerows(records)
    fields = sorted({key for record in records for key in record})
    with output.open("w", newline="", encoding="utf-8") as handle:
        writer = csv.DictWriter(handle, fieldnames=fields)
        writer.writeheader()
        writer.writerows(records)
    print(output)


if __name__ == "__main__":
    main()

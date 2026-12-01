#!/usr/bin/env python3
"""Build and measure MFI-CT-CAR pruning ablations on representative datasets."""

from __future__ import annotations

import csv
import os
import subprocess
import time
from pathlib import Path

ROOT = Path(__file__).resolve().parents[1]
CONFIGS = {
    "full": [],
    "no_support_equality": ["-DDISABLE_SUPPORT_EQUALITY"],
    "no_signature_filter": ["-DDISABLE_SIGNATURE_FILTER"],
}
DATASETS = ["adult", "mushroom", "voting"]


def parse_summary(path: Path) -> dict[str, str]:
    values = {}
    for row in csv.reader(path.open(encoding="utf-8")):
        if not row:
            break
        if len(row) >= 2:
            values[row[0]] = row[1]
    return values


def main() -> None:
    binaries = {}
    for name, flags in CONFIGS.items():
        binary = ROOT / "bin" / f"MFI_CT_CAR_{name}"
        subprocess.run(["gcc", "-O3", "-std=gnu11", "-msse4.2", *flags,
                        str(ROOT / "src" / "MFI_CT_CAR.c"), "-lm", "-o", str(binary)], check=True)
        binaries[name] = binary

    rows = []
    for dataset in DATASETS:
        for name, binary in binaries.items():
            for repetition in range(1, 6):
                run_dir = ROOT / "runs" / "ablations" / dataset / name / f"r{repetition}"
                run_dir.mkdir(parents=True, exist_ok=True)
                start = time.perf_counter_ns()
                proc = subprocess.Popen([str(binary), str(ROOT / "transactional" / f"{dataset}.dat"), "0.05", "0.80"],
                                        cwd=run_dir, stdout=subprocess.DEVNULL, stderr=subprocess.DEVNULL)
                _, status, usage = os.wait4(proc.pid, 0)
                elapsed = (time.perf_counter_ns() - start) / 1_000_000
                if os.waitstatus_to_exitcode(status) != 0:
                    raise RuntimeError(f"failed: {dataset} {name} {repetition}")
                summary = parse_summary(run_dir / "MFI_DirectCAR_Summary.txt")
                rows.append({"dataset": dataset, "support": 0.05, "configuration": name,
                             "repetition": repetition, "external_wall_ms": f"{elapsed:.3f}",
                             "peak_rss_kb": usage.ru_maxrss, **summary})
                rules = run_dir / "MFI_CTOut.txt"
                if rules.exists():
                    rules.unlink()

    output = ROOT / "results" / "improved_ablations.csv"
    with output.open("w", newline="", encoding="utf-8") as handle:
        fields = sorted({key for row in rows for key in row})
        writer = csv.DictWriter(handle, fieldnames=fields)
        writer.writeheader()
        writer.writerows(rows)


if __name__ == "__main__":
    main()

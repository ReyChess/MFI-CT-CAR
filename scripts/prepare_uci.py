#!/usr/bin/env python3
"""Convert selected official UCI categorical datasets to integer transactions.

Each attribute=value pair receives a dataset-local item identifier.  The class
item is always written last, as required by both CAR miners. Missing values are
retained as an explicit category. Adult numeric attributes are discretized into
five equal-frequency bins computed on the combined train/test records.
"""

from __future__ import annotations

import csv
import json
from collections import Counter
from pathlib import Path

import pandas as pd


ROOT = Path(__file__).resolve().parents[1]
RAW = ROOT / "raw" / "extracted"
OUT = ROOT / "transactional"

CONFIG = {
    "car": (RAW / "car_evaluation" / "car.data", -1),
    "chess": (RAW / "chess_krvskp" / "kr-vs-kp.data", -1),
    "mushroom": (RAW / "mushroom" / "agaricus-lepiota.data", 0),
    "nursery": (RAW / "nursery" / "nursery.data", -1),
    "tic_tac_toe": (RAW / "tic_tac_toe" / "tic-tac-toe.data", -1),
    "voting": (RAW / "congressional_voting" / "house-votes-84.data", 0),
    "breast_cancer": (RAW / "breast_cancer" / "breast-cancer.data", 0),
}


def read_rows(path: Path) -> list[list[str]]:
    with path.open(encoding="utf-8") as handle:
        return [
            [cell.strip() for cell in row]
            for row in csv.reader(handle)
            if row and any(cell.strip() for cell in row)
        ]


def read_adult() -> list[list[str]]:
    paths = [RAW / "adult" / "adult.data", RAW / "adult" / "adult.test"]
    rows: list[list[str]] = []
    for path in paths:
        for row in read_rows(path):
            if row[0].startswith("|") or len(row) != 15:
                continue
            row[-1] = row[-1].rstrip(".")
            rows.append(row)
    numeric = [0, 2, 4, 10, 11, 12]
    frame = pd.DataFrame(rows)
    for col in numeric:
        values = pd.to_numeric(frame[col], errors="raise")
        # Duplicated quantiles are expected for zero-inflated income fields.
        bins = pd.qcut(values.rank(method="first"), q=5, labels=False)
        frame[col] = [f"q{int(value) + 1}" for value in bins]
    return frame.astype(str).values.tolist()


def convert(name: str, rows: list[list[str]], class_col: int) -> dict:
    width = len(rows[0])
    if any(len(row) != width for row in rows):
        raise ValueError(f"{name}: inconsistent row widths")
    class_index = class_col if class_col >= 0 else width + class_col
    mapping: dict[str, int] = {}
    records: list[list[int]] = []
    labels: list[str] = []

    def item_id(key: str) -> int:
        if key not in mapping:
            mapping[key] = len(mapping) + 1
        return mapping[key]

    for row in rows:
        antecedent = [
            item_id(f"a{index}={value}")
            for index, value in enumerate(row)
            if index != class_index
        ]
        label = row[class_index]
        labels.append(label)
        records.append(antecedent + [item_id(f"class={label}")])

    OUT.mkdir(parents=True, exist_ok=True)
    dat_path = OUT / f"{name}.dat"
    dat_path.write_text("".join(" ".join(map(str, row)) + "\n" for row in records))
    with (OUT / f"{name}_mapping.csv").open("w", newline="", encoding="utf-8") as handle:
        writer = csv.writer(handle)
        writer.writerow(["item_id", "meaning"])
        for meaning, identifier in sorted(mapping.items(), key=lambda pair: pair[1]):
            writer.writerow([identifier, meaning])

    summary = {
        "dataset": name,
        "transactions": len(rows),
        "predictor_attributes": width - 1,
        "items": len(mapping),
        "classes": dict(sorted(Counter(labels).items())),
        "missing_cells": sum(value == "?" for row in rows for value in row),
        "class_last_in_output": True,
        "source": "UCI Machine Learning Repository official static archive",
    }
    (OUT / f"{name}_metadata.json").write_text(json.dumps(summary, indent=2) + "\n")
    return summary


def main() -> None:
    summaries = []
    for name, (path, class_col) in CONFIG.items():
        summaries.append(convert(name, read_rows(path), class_col))
    summaries.append(convert("adult", read_adult(), -1))
    (OUT / "datasets_metadata.json").write_text(json.dumps(summaries, indent=2) + "\n")
    for summary in summaries:
        print(json.dumps(summary, sort_keys=True))


if __name__ == "__main__":
    main()

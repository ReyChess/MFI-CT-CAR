#!/usr/bin/env python3
"""Map numeric fake-news CARs to tokens and audit source specificity.

The combined dataset order used in the case study is LIAR-PLUS first (10,252
rows), followed by NewsML (5,335 rows).  The script requires the numeric
transactions, item mapping, and MFI rule output produced by the supplied
preprocessing/mining materials.
"""

from __future__ import annotations

import argparse
import csv
import re
from pathlib import Path

RULE = re.compile(r"^\{(.*?)\}\s+->\s+\{(\d+)\}\s+:\s+(\d+)\s+([0-9.]+)\s+([0-9.]+)")


def main() -> None:
    ap = argparse.ArgumentParser()
    ap.add_argument("--transactions", type=Path, required=True)
    ap.add_argument("--mapping", type=Path, required=True)
    ap.add_argument("--rules", type=Path, required=True)
    ap.add_argument("--liar-rows", type=int, default=10252)
    ap.add_argument("--output", type=Path, required=True)
    args = ap.parse_args()

    with args.mapping.open(newline="", encoding="utf-8") as handle:
        names = {int(row["item_id"]): row["item"] for row in csv.DictReader(handle)}
    transactions = [set(map(int, line.split())) for line in args.transactions.read_text().splitlines() if line]
    rows = []
    for line in args.rules.read_text(encoding="utf-8").splitlines():
        match = RULE.match(line)
        if not match:
            continue
        antecedent = set(map(int, match.group(1).split()))
        liar = sum(antecedent <= transaction for transaction in transactions[:args.liar_rows])
        newsml = sum(antecedent <= transaction for transaction in transactions[args.liar_rows:])
        rows.append({
            "antecedent_items": " + ".join(names[item] for item in sorted(antecedent)),
            "consequent": names[int(match.group(2))],
            "support_count": int(match.group(3)), "support_rel": match.group(4),
            "confidence": match.group(5), "liar_plus_coverage": liar,
            "newsml_coverage": newsml,
            "newsml_share_of_antecedent_coverage": f"{newsml / (liar + newsml):.8f}",
        })
    args.output.parent.mkdir(parents=True, exist_ok=True)
    with args.output.open("w", newline="", encoding="utf-8") as handle:
        writer = csv.DictWriter(handle, fieldnames=rows[0].keys())
        writer.writeheader(); writer.writerows(rows)


if __name__ == "__main__":
    main()

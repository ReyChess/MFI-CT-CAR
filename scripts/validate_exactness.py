#!/usr/bin/env python3
"""Compare MFI-CT-CAR with exhaustive enumeration on deterministic random toys."""

from __future__ import annotations

import itertools
import random
import re
import subprocess
import tempfile
from pathlib import Path

ROOT = Path(__file__).resolve().parents[1]
RULE = re.compile(r"^\{(.*)\} -> \{(\d+)\}")


def support(transactions: list[set[int]], pattern: frozenset[int]) -> int:
    return sum(pattern <= transaction for transaction in transactions)


def expected(transactions: list[set[int]], items: list[int], classes: list[int], threshold: int):
    result = set()
    for cls in classes:
        frequent = []
        for size in range(len(items) + 1):
            for ant in itertools.combinations(items, size):
                pattern = frozenset((*ant, cls))
                if support(transactions, pattern) >= threshold:
                    frequent.append(pattern)
        for pattern in frequent:
            if len(pattern) > 1 and not any(pattern < other for other in frequent):
                result.add((frozenset(pattern - {cls}), cls))
    return result


def observed(path: Path):
    result = set()
    for line in path.read_text(encoding="utf-8").splitlines():
        match = RULE.match(line)
        if match:
            ant = frozenset(int(value) for value in match.group(1).split())
            result.add((ant, int(match.group(2))))
    return result


def main() -> None:
    items, classes = list(range(1, 7)), [90, 91]
    checked = 0
    with tempfile.TemporaryDirectory() as temp:
        temp_path = Path(temp)
        for seed in range(100):
            rng = random.Random(seed)
            transactions = []
            lines = []
            for _ in range(12):
                ant = sorted(item for item in items if rng.random() < 0.45)
                cls = classes[rng.randrange(2)]
                transactions.append(set((*ant, cls)))
                lines.append(" ".join(map(str, (*ant, cls))))
            dataset = temp_path / "toy.dat"
            dataset.write_text("\n".join(lines) + "\n", encoding="utf-8")
            subprocess.run([str(ROOT / "bin" / "MFI_CT_CAR"), str(dataset), "0.25", "0"],
                           cwd=temp_path, check=True, stdout=subprocess.DEVNULL)
            exp = expected(transactions, items, classes, 3)
            got = observed(temp_path / "MFI_CTOut.txt")
            if exp != got:
                raise AssertionError(f"seed {seed}: missing={exp-got}, extra={got-exp}")
            checked += 1
    print(f"exactness_ok,{checked}")


if __name__ == "__main__":
    main()

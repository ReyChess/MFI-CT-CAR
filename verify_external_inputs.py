#!/usr/bin/env python3
"""Check locally acquired historical dependencies, separate from deposited files."""
from pathlib import Path
import hashlib, argparse
root = Path(__file__).resolve().parent
parser = argparse.ArgumentParser(description=__doc__)
parser.add_argument('--spmf', action='store_true')
parser.add_argument('--fake-news', action='store_true')
args = parser.parse_args()
if not (args.spmf or args.fake_news): parser.error('select --spmf and/or --fake-news')
failed = False
for line in (root/'EXTERNAL_INPUT_SHA256SUMS.txt').read_text().splitlines():
    expected, name = line.split('  ', 1)
    if name.startswith('results/'): continue  # historical output, not an input
    if not ((args.spmf and name == 'external/spmf.jar') or (args.fake_news and name.startswith('data/fake_news/'))): continue
    path = root/name
    ok = path.is_file() and hashlib.sha256(path.read_bytes()).hexdigest() == expected
    print(f'{name}: {"OK" if ok else "MISSING OR HASH MISMATCH"}')
    failed |= not ok
raise SystemExit(int(failed))

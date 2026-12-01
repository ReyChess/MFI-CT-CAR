from pathlib import Path
import hashlib, zipfile
root=Path(__file__).resolve().parent
count=0
for line in (root/'SHA256SUMS.txt').read_text().splitlines():
    expected,name=line.split('  ',1)
    actual=hashlib.sha256((root/name).read_bytes()).hexdigest()
    if actual!=expected: raise SystemExit(f'Hash mismatch: {name}')
    count+=1
inner=0
for path in sorted((root/'experiments/mlwa_revision_2026/phases').glob('*.zip')):
    with zipfile.ZipFile(path) as z:
        if z.testzip() is not None: raise SystemExit(f'CRC failure: {path}')
        if 'SHA256SUMS.txt' in z.namelist():
            for line in z.read('SHA256SUMS.txt').decode().splitlines():
                if not line.strip(): continue
                expected,name=line.split(maxsplit=1)
                name=name.lstrip('*').removeprefix('./')
                if hashlib.sha256(z.read(name)).hexdigest()!=expected: raise SystemExit(f'Phase hash mismatch: {path.name}: {name}')
                inner+=1
print(f'VERIFY OK: {count} deposited files, {inner} internal phase hashes')
print('External dependencies and restricted inputs are not verified; see EXTERNAL_INPUT_SHA256SUMS.txt.')

# MFI-CT-CAR reproducibility package

This archive accompanies **Direct Maximal Class-Association Rule Mining without
Frequent-Subset Expansion**. It contains the C implementations, prepared UCI
transactional encodings and mappings, benchmark and validation scripts, frozen
reported result tables, the frozen SPMF/FPMax external-control results, and aggregate fake-news
case-study outputs. Restricted inputs are not redistributed.

Start with `ENVIRONMENT.md` and `BUILD_AND_RUN.md`. The build instructions create
`bin/` locally before compiling; no precompiled executable is required.

Important directories:

- `src/`: MFI-CT-CAR and exhaustive FI-CAR C sources.
- `transactional/`: prepared UCI transactions and mappings.
- `data/fake_news/`: aggregate fake-news output and restricted-input instructions.
- `scripts/`: experiments, exactness validation, external-control, and audit code.
- `results/`: frozen outputs reported or summarized in the manuscript.
- `external/`: SPMF license, expected binary hash and acquisition instructions.

Runtime measurements are machine-dependent. The CSV files under `results/` are
the frozen measurements used by the manuscript; rerunning timing experiments on
a different machine is expected to produce different times while preserving the
algorithmic outputs.

## December 2026 experiments

See [experimental evidence](experiments/mlwa_revision_2026/README.md), including the twelve original phase archives, consolidation script, and tables. VM05-Ref is an independent C reference inspired by Veloso and Meira (2005), not their original implementation. Python pilot timings are excluded from the performance comparison. No downstream classification is evaluated.

Verify the deposited files with `python verify_package.py`. The check validates file hashes and nested phase manifests; it does not rerun benchmarks. See the historical build instructions and individual phase archives for execution protocols.

## Redistribution and reproduction limits

See `THIRD_PARTY_LICENSES.md` and `EXPERIMENTAL_MANIFEST.md`. The SPMF 2.34 JAR and combined fake-news inputs are excluded from the public package. `EXTERNAL_INPUT_SHA256SUMS.txt` records the historical hashes, not deposited files. The exact SPMF binary availability is unverified; the complete original fake-news preprocessing pipeline is not present. Frozen results remain available, but full public end-to-end rerunning of those components is conditional on access to the missing resources. Verify deposited files before running experiments; use a working copy to avoid overwriting frozen evidence.

## Supplementary phases 11–12

Phase 11: targeted five-dataset scalability study, 20 configurations, five paired repetitions, 200 records, 175 successes and 25 timeouts; 80 jointly completed pairs have matching recorded rule digests. Phase 12: mechanism diagnostics and ablations, 10 configurations, 170 records, 162 successes and eight timeouts; successful variants agree on recorded rule digests. Phase 11 uses a five-second wall-time budget; phase 12 uses twelve seconds. Do not pool timings across campaigns. The reference is an independent VM05-inspired C implementation, not original code. Ablations isolate equality pruning and signature filtering within the proposed implementation, not bitmap layout or item ordering. See `experiments/mlwa_revision_2026/phases/` and `tables/phase11_summary.csv`, `tables/phase12_summary.csv` within the experimental evidence directory. Earlier unfavorable results remain unchanged. No classification claims.

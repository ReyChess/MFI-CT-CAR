# Build and run

Compile on an x86-64 system with SSE4.2 support:

```sh
mkdir -p bin
gcc -O3 -std=gnu11 -msse4.2 src/MFI_CT_CAR.c -lm -o bin/MFI_CT_CAR
gcc -O3 -std=gnu11 -msse4.2 -DGLOBAL_TWO_STAGE src/MFI_CT_CAR.c -lm -o bin/Global_MFI_CT_DirectCAR
gcc -O3 -std=gnu11 -msse4.2 src/FI_CAR.c -lm -o bin/FI_CAR
```

Run one condition:

```sh
bin/MFI_CT_CAR transactional/mushroom.dat 0.10 0.80
bin/FI_CAR transactional/mushroom.dat 0.10 0.80
```

Run repeated benchmarks from the repository root in a disposable working copy (the commands may overwrite frozen results):

```sh
python3 scripts/run_benchmarks.py --datasets car mushroom nursery \
  tic_tac_toe voting breast_cancer adult --supports 0.10 0.05 \
  --methods MFI FI --repetitions 5 --output results/improved_main_runs.csv
```

Generate the aggregate and class-aware tables:

```sh
python3 scripts/summarize_improved.py
```

Run the pruning ablations used in the manuscript:

```sh
python3 scripts/run_ablations.py
```

Validate exact output against exhaustive enumeration on 100 deterministic toys:

```sh
python3 scripts/validate_exactness.py
```

Audit the mapped fake-news rules by source only if the historical inputs can be lawfully obtained. The public package does not contain these inputs or the complete original preprocessing pipeline. See `data/fake_news/README.md` and verify the input hashes before running:

```sh
python3 scripts/audit_fake_news_rules.py \
  --transactions data/fake_news/fake_news_discretized_numeric.dat \
  --mapping data/fake_news/fake_news_discretized_item_mapping.csv \
  --rules data/fake_news/MFI_CTOut.txt \
  --output results/fake_news_rule_source_audit.csv
```

The historical full audit output is not deposited. Its expected hash, along with the historical input hashes, is recorded in `EXTERNAL_INPUT_SHA256SUMS.txt`. The public package retains aggregate outputs only.

Run and aggregate the external two-stage FPMax + DirectCAR baseline:

```sh
python3 scripts/run_fpmax_directcar.py \
  --datasets car mushroom nursery tic_tac_toe voting breast_cancer adult \
  --supports 0.10 0.05 --repetitions 5
python3 scripts/summarize_fpmax_directcar.py
```

This baseline requires Java 17 or later and the separately obtained SPMF 2.34 JAR. See `external/README.md` and run `python verify_external_inputs.py --spmf` before executing. The frozen results can be inspected without this dependency.

Run the controlled same-source C comparison (the script compiles both variants,
uses balanced AB/BA order, checks exact rule equality, and aggregates five runs):

```sh
python3 scripts/run_controlled_c_comparison.py
```

The primary reported files are `results/improved_main_runs.csv`,
`results/improved_aggregate.csv`, `results/improved_class_metrics.csv`,
`results/improved_ablations.csv`, and `results/improved_chess_runs.csv`.
Class collapse and threshold sensitivity are summarized in
`results/class_collapse_summary.csv` and `results/car_support_class_effect.csv`;
the exact coverage partition and activation statistics are in
`results/improved_aggregate.csv`. The Chess 0.10 timeout records are
`results/improved_chess_censored_010.csv` and
`results/improved_chess_fi_censored_010.csv`.
The controlled comparison is in `results/controlled_c_runs.csv` and
`results/controlled_c_aggregate.csv`.
The two-stage baseline is in `results/fpmax_directcar_runs.csv` and
`results/fpmax_directcar_aggregate.csv`.

# Experimental evidence manifest

| Evidence | Location | Public rerun status |
|---|---|---|
| Historical UCI rule compression, coverage, timings | `results/improved_*`, `transactional/`, `src/`, `scripts/` | Deposited; local build required |
| Same-source global/class-conditioned comparison | `results/controlled_c_*`, `scripts/run_controlled_c_comparison.py` | Deposited |
| Historical FPMax comparison | `results/fpmax_directcar_*` | Frozen results deposited; exact external JAR required |
| Fake-news source analysis | `results/fake_news_source_association.csv`, `data/fake_news/MFI_DirectCAR_Summary.txt` | Aggregate outputs only; exact prepared inputs withheld and raw-text preprocessing incomplete |
| December confidence, dimensionality, imbalance, discretization | phases 1–2 and `tables/` under `experiments/mlwa_revision_2026/` | Deposited; see phase protocols |
| External FPMax/CHARM-MFI and Digits oracle | phases 3–4, 10 | Frozen evidence deposited; exact JAR required |
| VM05-inspired reference | phases 5–10 | Deposited; phase 5 Python feasibility only, phase 6 unharmonized pilot only, phase 7 C matched comparison and phase 8 C diagnostics |
| Ablations and word width | phases 9–10 | Deposited; balanced Chess uses phase 10 |

See the December evidence README for table-level provenance and limitations. All ten phase archives are preserved byte-for-byte. The public package excludes the five files in `EXTERNAL_INPUT_SHA256SUMS.txt` and replaces their earlier bundled-input instructions. No classification evaluation is included. Hash checks establish deposited-byte integrity, not a fresh reproduction of all results.

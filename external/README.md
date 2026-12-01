# External baseline: SPMF 2.34

SPMF is a third-party Java library distributed under GPLv3; see `SPMF_LICENSE.txt` and the [official download/version history](https://www.philippe-fournier-viger.com/spmf/index.php?link=download.php). Version 2.34 (2018-10-03) is the recorded historical dependency. The JAR is **not redistributed here**. Obtain the exact historical binary lawfully from the maintainers or an authorized archive, put it at `external/spmf.jar`, and compare its SHA-256 with:

```
6e777e5f778d27b89d19c9878de4f55c0ee4e5591d7ea49281ff95ebb59fa189
```

The official page confirms the release history but an exact matching downloadable artifact has not been verified. A newer SPMF version is not a verified substitute for the historical binary. `python verify_external_inputs.py --spmf` checks a locally obtained JAR and fails on absence or mismatch.

The experiments invoke FPMax and CHARM-MFI as external maximal-frequent-itemset miners. `scripts/run_fpmax_directcar.py` filters class-containing MFIs, reconstructs antecedent support, applies the confidence threshold and checks exact output agreement. See the December phase archives for the additional pipelines. Their frozen measurements remain available without Java or the JAR. The pipeline comparisons are not claims of language-independent algorithmic speedup.

# Third-party materials and redistribution

Public distribution is deliberately restricted to materials with documented provenance or original research outputs. No blanket license is assigned to the authors’ own source code; rights remain with their respective holders pending an explicit license decision. The third-party licenses below do not license the authors’ code.

## UCI datasets

The eight UCI datasets are attributed in `UCI_SOURCES.csv`; original creator/donor acknowledgments are also preserved in the `.names`/README files and official archives under `raw/`. The official dataset records specify CC BY 4.0: https://creativecommons.org/licenses/by/4.0/. Original archives are retained unmodified; the derived transactions encode attribute-value pairs, explicit missing-value categories and class labels, with historical rank-based five-bin equal-frequency discretization of Adult numeric attributes (see `scripts/prepare_uci.py`). The December phases additionally contain alternative discretizations and synthetic data.

Digits derives from the UCI Optical Recognition of Handwritten Digits test set, as exposed by scikit-learn `load_digits`: https://archive.ics.uci.edu/dataset/80/optical+recognition+of+handwritten+digits (E. Alpaydin and C. Kaynak; UCI CC BY 4.0). Phase files binarize pixels at intensity >=8 and encode digit labels as class items. See https://scikit-learn.org/stable/modules/generated/sklearn.datasets.load_digits.html for loader documentation.

## SPMF

SPMF GPLv3: https://www.gnu.org/licenses/gpl-3.0.en.html. Official release information: https://www.philippe-fournier-viger.com/spmf/index.php?link=download.php. The historical JAR is excluded because matching corresponding source availability has not been confirmed. No binary is redistributed; the original license notice and expected checksum are retained. The official download page does not guarantee availability of a hash-identical 2.34 binary.

## Fake news

LIAR-PLUS: https://github.com/Tariq60/LIAR-PLUS (repository CC0 1.0; possible third-party rights remain). NewsML: https://www.kaggle.com/datasets/nopdev/real-and-fake-news-dataset (license unclear: “Other (specified in description)” with no description displayed, 2026-12-01). The combined prepared inputs, item dictionary, numeric rule output, and token-level rule audit are excluded conservatively. Only aggregate outputs and the audit script are retained. See `data/fake_news/README.md` for limits on reproducibility.

No article PDF, manuscript sources, or confidential reviewer correspondence is deposited.

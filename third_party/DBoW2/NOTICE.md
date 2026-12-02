# Vendored DBoW2

Bag-of-words place recognition library by Dorian Galvez-Lopez
(https://github.com/dorian3d/DBoW2, DLib/DUtils for `DUtils/`), taken from the
copy shipped in ORB-SLAM3's `Thirdparty/DBoW2`. Per that copy's README all of these
files are BSD-licensed. License texts: `LICENSE.txt` (DBoW2) and `DUtils/LICENSE.txt` (DLib).

Both licenses require that the original author (Dorian Galvez-Lopez) be notified of
any redistribution of source code or binaries (clause 3).

Local changes:
- Removed the Boost serialization hooks from `BowVector.h` / `FeatureVector.h`
  (only used by ORB-SLAM3's map save/load; drops the Boost dependency).
- `TemplatedVocabulary.h`: added `loadFromBinaryFile` / `saveToBinaryFile`
  (a compact binary vocabulary format that loads in about 1 s).
- `TemplatedVocabulary.h` `HKmeansStep`: an empty k-means cluster keeps its previous centre
  instead of taking the mean of nothing (fixes a crash when training on data with duplicate
  descriptors).


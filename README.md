# orb_vocabulary

Trains a general-purpose DBoW2 ORB bag-of-words vocabulary for loop closure and
relocalization, from openly licensed public images. It can replace ORB-SLAM's `ORBvoc`,
which comes from a GPLv3 project.

## Requirements

- OpenCV 4, CMake ≥ 3.16, `curl`, Python 3. DBoW2 is included in `third_party/`.
- About 15 GB of download traffic (TUM archives are streamed; ~2 GB stays on disk) and
  ~4 GB of RAM per training run.

## Usage

```bash
scripts/download.sh                 # -> data/  (resumable)
scripts/train.sh                    # extract + train L=6 -> data/out/orb_k10L6.bin
LEVELS="5 6" scripts/train.sh       # several depths
```

Each step skips work that already exists. Delete `data/*.desc` or `data/out/*` to redo it.
Training is deterministic (fixed seeds), so the same inputs give the same vocabulary.

Ship `orb_k10L6.openimages.csv` (per-image attribution) together with the vocabulary.

## Method

1. **Data** (`lists/`, committed so the image set is exact):
   - TUM RGB-D: 14 indoor sequences (office, household, large loop, Pioneer robot,
     textured and textureless scenes). Every 5th RGB frame is kept, 4,692 images.
   - Open Images V4 validation: 10,000 randomly sampled photos, indoor and outdoor.
2. **Descriptors**: images are converted to grayscale and scaled to at most 640 px wide.
   Up to 400 FAST corners (threshold 20, non-max suppression, at least 15 px apart,
   strongest first) are each described by ORB (31 px patch) at scales 1/1.3, 1 and 1.3.
   A vocabulary works best when the SLAM frontend computes descriptors the same way;
   change `src/vocab_train.cpp` to match yours and retrain.
3. **Balance**: every image is kept. Each image contributes the same random fraction of
   its descriptors, so both datasets supply the same number (about 2 M each).
4. **Training**: DBoW2 hierarchical k-means++ with k=10, L=6 (about 855k words, 43 MB),
   TF-IDF weighting and L1 scoring. IDF is computed per image. The output uses the
   binary format added in `third_party/DBoW2` (`loadFromBinaryFile`).

## Data licenses

- TUM RGB-D benchmark: CC BY 4.0. Cite Sturm et al., "A Benchmark for the Evaluation of
  RGB-D SLAM Systems", IROS 2012.
- Open Images: Open Images lists the images as CC BY 2.0 but makes no warranty about
  each image's license. `train.sh` writes per-image attribution next to the vocabulary.

Only cluster centres and word weights are distributed. No image data is.

## License

MIT, see `LICENSE`. `third_party/DBoW2` is BSD-licensed, see its `NOTICE.md`.

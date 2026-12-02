#!/bin/bash
# Download the training images listed in lists/: TUM RGB-D (CC BY 4.0), every 5th RGB frame of each
# sequence, and the listed Open Images V4 validation photos (listed as CC BY 2.0) with their
# attribution rows. Re-running resumes; finished sequences and images are skipped.
#   scripts/download.sh [DATA_DIR]      (default: ./data)
set -euo pipefail
repo="$(cd "$(dirname "${BASH_SOURCE[0]}")/.." && pwd)"
data="$(realpath -m "${1:-$repo/data}")"
mkdir -p "$data/tum" "$data/openimages/img"

while read -r seq; do
  name=$(basename "$seq")
  [ -d "$data/tum/$name" ] && continue
  tmp="$data/tum/.$name"; rm -rf "$tmp"; mkdir -p "$tmp"
  curl -sfL "https://cvg.cit.tum.de/rgbd/dataset/$seq.tgz" | tar -xz -C "$tmp" --wildcards '*/rgb/*.png'
  mkdir -p "$tmp/keep"
  find "$tmp" -path '*/rgb/*.png' | sort | awk 'NR % 5 == 1' | xargs -I{} mv {} "$tmp/keep/"
  mv "$tmp/keep" "$data/tum/$name"   # atomic: a partial sequence is never mistaken for a finished one
  rm -rf "$tmp"
  echo "tum $name $(ls "$data/tum/$name" | wc -l) images"
done < "$repo/lists/tum_sequences.txt"

cd "$data/openimages"
[ -s index.csv ] || curl -sfL -o index.csv \
  https://storage.googleapis.com/openimages/2018_04/validation/validation-images-with-rotation.csv
# Attribution rows (license, author, source) for exactly the listed images.
awk -F, 'NR == FNR {want[$1] = 1; next} FNR == 1 || ($1 in want)' "$repo/lists/openimages_v4_validation_10000.txt" index.csv > attribution.csv
xargs -P 16 -I{} sh -c '[ -s img/{}.jpg ] || curl -sfL --max-time 60 -o img/{}.jpg.part \
  https://s3.amazonaws.com/open-images-dataset/validation/{}.jpg && mv img/{}.jpg.part img/{}.jpg' \
  < "$repo/lists/openimages_v4_validation_10000.txt" || true
rm -f img/*.part
want=$(wc -l < "$repo/lists/openimages_v4_validation_10000.txt"); have=$(ls img | wc -l)
echo "openimages $have/$want images"
[ "$have" -eq "$want" ] || { echo "missing Open Images files; re-run to resume" >&2; exit 1; }

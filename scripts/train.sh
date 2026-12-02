#!/bin/bash
# Extract descriptors and train vocabularies.
#   scripts/train.sh [DATA_DIR]
# Environment:
#   LEVELS="6"          tree depths to train (k=10)
#   BUILD_DIR=./build   where vocab_train is built
set -euo pipefail
repo="$(cd "$(dirname "${BASH_SOURCE[0]}")/.." && pwd)"
data="$(realpath -m "${1:-$repo/data}")"
build="${BUILD_DIR:-$repo/build}"
levels="${LEVELS:-6}"
log() { echo "[$(date +%H:%M:%S)] $*"; }

cmake -S "$repo" -B "$build" >/dev/null && cmake --build "$build" -j"$(nproc)" >/dev/null
bin="$build/vocab_train"

log "extract"
find "$data/tum" -path '*/.*' -prune -o -name '*.png' -print | sort > "$data/tum.list"
find "$data/openimages/img" -name '*.jpg' | sort > "$data/openimages.list"
[ -s "$data/tum.desc" ] || "$bin" extract "$data/tum.desc" "$data/tum.list"
[ -s "$data/openimages.desc" ] || "$bin" extract "$data/openimages.desc" "$data/openimages.list"

mkdir -p "$data/out"
for L in $levels; do
  out="$data/out/orb_k10L$L.bin"
  log "train L=$L"
  [ -s "$out" ] || "$bin" train "$out" 10 "$L" 0 "$data/tum.desc" "$data/openimages.desc"
  # Ship this next to the vocabulary: per-image attribution for the Open Images photos.
  python3 -I - "$data/openimages/attribution.csv" "${out%.bin}.openimages.csv" <<'PY'
import csv, sys
with open(sys.argv[1], newline='') as f, open(sys.argv[2], 'w', newline='') as g:
    w = csv.writer(g); w.writerow(['ImageID', 'License', 'Author', 'OriginalLandingURL'])
    for r in csv.DictReader(f): w.writerow([r['ImageID'], r['License'], r['Author'], r['OriginalLandingURL']])
PY
done
log "done"

#!/bin/sh
# Train with private copies of the library, game data and ratings, so they can change meanwhile.
# usage: train/run.sh NAME MINUTES [extra train.py options]
cd "$(dirname "$0")/.." || exit 1
name=$1; min=$2; shift 2; mkdir -p "runs/$name"; rm -f "runs/$name/engine.so"; cp build/libtft.so "runs/$name/engine.so"
[ -f "runs/$name/last.pt" ] && [ -f "runs/$name/set.txt" ] || { cp data/set19.txt "runs/$name/set.txt"; cp data/set19.json "runs/$name/set.json"; cp data/ratings19.npz "runs/$name/ratings.npz"; }
TFT_LIB="$PWD/runs/$name/engine.so" "${PYTHON:-python3}" train/train.py --set "runs/$name/set.txt" --ratings "runs/$name/ratings.npz" --out "runs/$name" --minutes "$min" "$@" >> "runs/$name/out.log" 2>&1

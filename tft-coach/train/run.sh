#!/bin/sh
# Train with a private copy of the library so the engine can be rebuilt meanwhile.
# usage: train/run.sh NAME MINUTES [extra train.py options]
cd "$(dirname "$0")/.." || exit 1
name=$1; min=$2; shift 2; mkdir -p "runs/$name"; rm -f "runs/$name/engine.so"; cp build/libtft.so "runs/$name/engine.so"
TFT_LIB="$PWD/runs/$name/engine.so" "${PYTHON:-python3}" train/train.py --set data/set19.txt --ratings data/ratings19.npz --out "runs/$name" --minutes "$min" "$@" >> "runs/$name/out.log" 2>&1

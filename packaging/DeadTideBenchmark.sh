#!/bin/bash
# DEAD TIDE benchmark: Light Lab settings, then the houses and street levels (about 10 minutes).
# Results: DeadTideLab/bench.txt, history in DeadTideLab/bench_history.txt
cd "$(dirname "$0")/DeadTideLab" || exit 1
chmod +x ./deadtidelab
./deadtidelab --bench "$@" > log.txt 2>&1

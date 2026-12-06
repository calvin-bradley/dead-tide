#!/bin/bash
# DEAD TIDE - benchmark on a real level (houses), about 2 minutes; results in DeadTideLab/bench_level.txt
cd "$(dirname "$0")/DeadTideLab" || exit 1
chmod +x ./deadtidelab
./deadtidelab --bench --level houses "$@" > log.txt 2>&1

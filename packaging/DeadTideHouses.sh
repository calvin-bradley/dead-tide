#!/bin/bash
# DEAD TIDE - the houses test map: a full street with every door type
cd "$(dirname "$0")/DeadTideLab" || exit 1
chmod +x ./deadtidelab
./deadtidelab --level houses "$@" > log.txt 2>&1

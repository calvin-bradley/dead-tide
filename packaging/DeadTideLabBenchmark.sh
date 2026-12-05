#!/bin/bash
# DEAD TIDE Light Lab - runs the repeatable benchmark (about 6-8 min), writes bench.txt, then exits
cd "$(dirname "$0")/DeadTideLab" || exit 1
chmod +x ./deadtidelab
./deadtidelab --bench > log.txt 2>&1

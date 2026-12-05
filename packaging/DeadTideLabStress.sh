#!/bin/bash
# DEAD TIDE Light Lab - 20 minute thermal stress test, writes stress.txt, then exits
cd "$(dirname "$0")/DeadTideLab" || exit 1
chmod +x ./deadtidelab
./deadtidelab --stress 20 > log.txt 2>&1

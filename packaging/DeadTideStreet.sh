#!/bin/bash
# DEAD TIDE - level 1 test: the street (made in Tiled, levels/street.tmj)
cd "$(dirname "$0")/DeadTideLab" || exit 1
chmod +x ./deadtidelab
./deadtidelab --level street "$@" > log.txt 2>&1

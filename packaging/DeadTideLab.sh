#!/bin/bash
# DEAD TIDE Light Lab - lighting tech demo
cd "$(dirname "$0")/DeadTideLab" || exit 1
chmod +x ./deadtidelab
./deadtidelab "$@" > log.txt 2>&1

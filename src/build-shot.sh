#!/bin/bash
set -eu
cd "$(dirname "$0")/.."
gcc -std=gnu11 -O3 -Wall -D__ANSI__ -DDISABLE_PERF_MEASUREMENT -I"${JXR_INCLUDE:-/usr/include/jxrlib}" src/shot.c -L. -Wl,-rpath,'$ORIGIN' -l:libjxrglue.so.0 -l:libjpegxr.so.0 -lm -lz -o pv-shot

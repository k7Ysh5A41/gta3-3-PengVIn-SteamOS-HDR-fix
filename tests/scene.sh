#!/usr/bin/bash
set -eu
cd "$(dirname "$0")/.."
tmp=$(mktemp -d)
trap 'rm -rf -- "$tmp"' EXIT
python3 -I -B tests/test_hdr.py
python3 -I -B tests/test_scene.py
g++ -std=c++17 -O1 -Iheaders/include tests/test_scene.cpp -o "$tmp/test" -pthread
PV_X71_SESSION="$tmp" "$tmp/test"
if python3 -B -c 'import ctypes; ctypes.CDLL("libshaderc.so.1")' 2>/dev/null; then
    PV_X71_SESSION="$tmp" python3 -B tests/test_compilers.py "$tmp/test"
fi

#!/usr/bin/bash
set -eu
cd "$(dirname "$0")/.."
g++ -std=c++17 -Wextra -Wall -Wno-missing-field-initializers -fvisibility=hidden -fvisibility-inlines-hidden -O2 -shared -fPIC -Wl,-Bsymbolic,-z,defs,-z,relro,-z,now -Iheaders/include -o libX71QN.so src/layer.cpp -pthread

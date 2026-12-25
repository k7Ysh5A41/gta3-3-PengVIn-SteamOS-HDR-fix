#!/bin/bash
set -eu
cd "$(dirname "$0")"
inc=${INC:-/usr/include}
[ -n "$inc" ] || inc=/usr/include
for name in mirror p010; do
 glslangValidator -V --target-env vulkan1.1 -Os -x --vn "$([ "$name" = mirror ] && echo mirrorShader || echo p010)" -o src/$name.h src/$name.comp
done
g++ -std=c++17 -I"$inc" -O2 -shared -fPIC -fvisibility=hidden -fvisibility-inlines-hidden -Wl,-Bsymbolic,-z,defs,-z,relro,-z,now -o libX71QN.so src/layer.cpp -pthread
gcc -std=gnu11 -fPIC -shared -O2 -I"$inc" -I"$inc/obs" -o pv-direct.so src/obs.c -ldl

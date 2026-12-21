#!/usr/bin/bash
set -eu
cd "$(dirname "$0")"
python3 assemble.py
glslangValidator -V --target-env vulkan1.1 -x --vn mirrorShader -o mirror.h mirror.comp
glslangValidator -V --target-env vulkan1.1 -o mirror.spv mirror.comp
spirv-val --target-env vulkan1.1 mirror.spv
glslangValidator -V --target-env vulkan1.1 -x --vn p010 -o p010.h p010.comp
glslangValidator -V --target-env vulkan1.1 -o p010.spv p010.comp
spirv-val --target-env vulkan1.1 p010.spv
glslangValidator -V --target-env vulkan1.1 -x --vn matrix -o matrix.h matrix.comp
glslangValidator -V --target-env vulkan1.1 -o matrix.spv matrix.comp
spirv-val --target-env vulkan1.1 matrix.spv
g++ -std=c++17 -Wextra -Wall -Wno-missing-field-initializers -fvisibility=hidden -fvisibility-inlines-hidden -O2 -shared -fPIC -Wl,-Bsymbolic,-z,defs,-z,relro,-z,now -o ../libX71QN.so layer.cpp -pthread

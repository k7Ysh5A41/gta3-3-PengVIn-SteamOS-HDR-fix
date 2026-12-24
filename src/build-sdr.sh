#!/usr/bin/env bash
set -euo pipefail
cd "$(dirname "$0")"
tmp=$(mktemp -d)
trap 'rm -rf -- "$tmp"' EXIT
glslangValidator -V --target-env vulkan1.1 -Os -o "$tmp/mirror.spv" mirror.comp
spirv-val --target-env vulkan1.1 "$tmp/mirror.spv"
python3 - "$tmp/mirror.spv" <<'PY'
from pathlib import Path
import sys,struct
words=struct.iter_unpack('<I',Path(sys.argv[1]).read_bytes())
Path('mirror.h').write_text('static const uint32_t mirrorShader[]={'+','.join(str(x) for x, in words)+'};\n')
PY
bash build-shot.sh
bash build-layer.sh

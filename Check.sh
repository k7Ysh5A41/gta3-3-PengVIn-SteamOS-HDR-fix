#!/usr/bin/env bash
set -eu
cd "$(dirname "$0")"
if [[ "$#" -eq 0 ]]; then set -- --check; fi
if [[ "$1" != --check && "$1" != --output ]];then echo "支持 --check 或 --output 目录";exit 2;fi
rec="$HOME/.local/share/PengVIn/native-r3/x71qn-r13.2/recorder.py"
if [[ ! -f "$rec" ]]; then rec=recorder.py; fi
/usr/bin/python3 -I "$rec" "$@"

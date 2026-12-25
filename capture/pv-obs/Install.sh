#!/bin/bash
set -euo pipefail
cd -- "$(dirname -- "$0")"
umask 077
mkdir -p "$HOME/pv_logs"
[ ! -L "$HOME/pv_logs" ] && [ ! -L "$HOME/pv_logs/PV-OBS.log" ] || exit 1
/usr/bin/python3 -I -B install.py "$@" 2>&1 | tee "$HOME/pv_logs/PV-OBS.log"

#!/bin/bash
set -eu
mkdir -p "$(dirname "$0")/../HardwareMonitor"
cd "$(dirname "$0")"
python3 masks.py
gcc -std=gnu17 -Wall -Wextra -Werror -O2 -fPIC -fvisibility=hidden -shared -pthread -Wl,-z,defs,-z,relro,-z,now -o ../HardwareMonitor/HardwareMonitor.so monitor.c

#!/bin/bash
set -eu
cd "$(dirname "$0")"
src="$PWD"
d=$(mktemp -d)
trap 'rm -rf "$d"' EXIT
cd "$d"
dev=fake/sys/class/drm/card5/device
hw=$dev/hwmon/hwmon3
igpu=fake/sys/class/drm/card0/device
mkdir -p fake/proc "$igpu" "$hw"
echo 'cpu  690 12 76 1200 16 4 1 1 25 0' > fake/proc/stat
printf 'MemTotal: 33554432 kB\nMemFree: 1024 kB\nMemAvailable: 20971520 kB\n' > fake/proc/meminfo
echo 0x1002 > "$igpu/vendor"
echo 0x164e > "$igpu/device"
echo 1024 > "$igpu/mem_info_vram_used"
echo 0x1002 > "$dev/vendor"
echo 0x73a5 > "$dev/device"
echo 11408506880 > "$dev/mem_info_vram_used"
echo 17179869184 > "$dev/mem_info_vram_total"
echo amdgpu > "$hw/name"
echo 2 > "$hw/pwm1_enable"
echo 95 > "$hw/pwm1"
export PV_R4_STATUS="$PWD"
echo "2 126 1496 3 530 3840 2160" > rec-status
export PV_REC_PROFILE="$PWD/rec-prefs" PV_R4_SWITCH=1 PV_HDR_PROFILE="$PWD/profile"
touch steps
echo 1 > pv-vrr
echo 1699 > pv-hz
echo 1 > pv-link
echo 0 > pv-mode
echo 1 > pv-matrix
echo 3 > pv-scene
touch scene-toggle scene-level
echo 0 > pv-pq
echo 1 > pv-output
echo 1740 > "$hw/fan1_input"
echo mem > "$hw/temp1_label"
echo 78000 > "$hw/temp1_input"
echo edge > "$hw/temp2_label"
echo 65000 > "$hw/temp2_input"
echo junction > "$hw/temp3_label"
echo 85000 > "$hw/temp3_input"
gcc -std=gnu17 -O1 -g -DROOT='"fake"' "$src/test.c" -pthread -ldl -o test
./test "$src/../HardwareMonitor/HardwareMonitor.so"
if [[ -n "${PREVIEW:-}" ]]; then cp *.rgba "$PREVIEW/"; fi

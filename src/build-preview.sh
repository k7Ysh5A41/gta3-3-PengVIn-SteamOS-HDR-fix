#!/bin/bash
set -eu
cd "$(dirname "$0")"
d=$(mktemp -d)
trap 'rm -rf "$d"' EXIT
root=${WL_PROTOCOLS:-/usr/share/wayland-protocols}
for pair in xdg-shell/xdg-shell linux-dmabuf/linux-dmabuf-v1 viewporter/viewporter; do
 xml="$root/stable/$pair.xml"
 name=${pair#*/}
 if [[ ! -f "$xml" && "$name" == linux-dmabuf-v1 ]];then xml="$root/unstable/linux-dmabuf/linux-dmabuf-unstable-v1.xml";fi
 wayland-scanner client-header "$xml" "$d/$name.h"
 wayland-scanner private-code "$xml" "$d/$name.c"
done
gcc -std=gnu17 -O2 -Wall -Wextra -Wno-unused-parameter -Wno-missing-field-initializers -Werror -I"$d" preview.c "$d"/*.c -lwayland-client -o ../pv-preview

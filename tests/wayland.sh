#!/bin/bash
# Swap just the two named IPC endpoints for private descriptor pairs in this test.
set -eu
cd "$(dirname "$0")/../src"
d=$(mktemp -d)
trap 'rm -rf "$d"' EXIT
root=${WL_PROTOCOLS:-/usr/share/wayland-protocols}
wayland-scanner server-header "$root/stable/xdg-shell/xdg-shell.xml" "$d/xdg-server.h"
wayland-scanner private-code "$root/stable/xdg-shell/xdg-shell.xml" "$d/xdg.c"
wayland-scanner server-header "$root/stable/viewporter/viewporter.xml" "$d/viewporter-server.h"
wayland-scanner private-code "$root/stable/viewporter/viewporter.xml" "$d/viewporter.c"
gcc -I"$d" ../tests/wayland.c "$d/xdg.c" "$d/viewporter.c" -lwayland-server -o "$d/host"
cp preview.h "$d/"
sed -e 's/wl_display_connect(name)/wl_display_connect_to_fd(atoi(getenv("TEST_WAYLAND_FD")))/' -e 's/accept4(listener,NULL,NULL,SOCK_CLOEXEC)/dup(listener)/' preview.c > "$d/preview.c"
sed -e 's@ -o ../pv-preview@ -o "$PWD/test-client"@' build-preview.sh > "$d/build.sh"
bash "$d/build.sh"
"$d/host" "$d/test-client"
"$d/host" "$d/test-client" viewport

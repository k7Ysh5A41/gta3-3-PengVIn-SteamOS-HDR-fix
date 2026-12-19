#!/usr/bin/env bash
# Optional standalone launcher for existing native PengVIn installations.
set -eu
if [[ $# == 0 || "$1" != /* || ! -x "$1" ]]; then
    echo '用法  bash Launch.sh /绝对路径/原生PV程序 [原启动参数...]'
    exit 2
fi
exec /usr/bin/python3 -I "$(dirname "$0")/pv-r4.py" --standalone "$@"

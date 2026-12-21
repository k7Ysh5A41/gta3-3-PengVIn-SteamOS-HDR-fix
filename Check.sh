#!/usr/bin/env bash
set -eu
cd "$(dirname "$0")"
root="$HOME/.local/share/PengVIn/native-r3/x71qn-r13.3"
cfg="$HOME/.config/PengVIn"
case "${1:-}" in
 --preview)
    for f in pv-preview libX71QN.so X71QN.json; do
        [[ -f "$root/$f" ]] || { echo "未找到已安装的 $f";exit 1; }
    done
    [[ -x "$root/pv-preview" ]] || { echo '预览程序不可执行';exit 1; }
    ldd "$root/pv-preview"
    if ldd "$root/pv-preview" | grep -q 'not found'; then exit 1; fi
    [[ -e "$cfg/preview-shm" ]] && echo '预览使用共享内存' || echo '预览自动选择传输方式'
    [[ -f "$HOME/.local/share/PV-LG-R6/secondary.py" ]] || echo '未找到 R6.6 副屏服务'
    echo '预览文件已检查。实际连接在游戏模式启动 PV 后进行。';exit 0;;
 --shm|--auto)
    umask 077
    mkdir -p "$cfg"
    if [[ "$1" == --shm ]];then
        [[ -f "$cfg/preview-shm" ]] || (set -C; : > "$cfg/preview-shm")
        echo '下次启动 PV 时使用共享内存。'
    else
        rm -f -- "$cfg/preview-shm"
        echo '下次启动 PV 时自动选择传输方式。'
    fi;exit 0;;
 --check|--output) ;;
 '') set -- --check;;
 *) echo '可用参数 --check、--output 目录、--preview、--shm、--auto';exit 2;;
esac
rec="$root/recorder.py"
if [[ ! -f "$rec" ]]; then rec=recorder.py; fi
/usr/bin/python3 -I "$rec" "$@"

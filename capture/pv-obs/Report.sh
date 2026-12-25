#!/bin/bash
set -eu
umask 077
mkdir -p "$HOME/pv_logs"
python3 -I -B - <<'PY'
from pathlib import Path
import re,os
h=Path.home()
dst=h/'pv_logs/PV-OBS-report.txt'
if dst.resolve()!=dst:raise SystemExit('日志路径异常')
patterns=r'PV-direct|pv-direct\.so|record end id=|record start |swapchain \d+x\d+ cs=|setup line |snapshot (saved|failed)|probe \{|encode failed|verify failed|frames missed|skipped frames|dropped frames|lagged frames|rendering lag|encoding lag|insufficient bandwidth|connection stalls|Output .*total frames|Total frames output|Number of dropped frames'
files=[h/'pv_logs'/x for x in ['PV-R13.log','PV-Recording.log','PV-OBS.log']]
for root in [h/'.var/app/com.obsproject.Studio/config/obs-studio/logs',h/'.config/obs-studio/logs']:
    files.extend(sorted(root.glob('*.txt'),key=lambda p:p.stat().st_mtime,reverse=True)[:2])
with dst.open('w') as out:
    for p in files:
        if not p.is_file() or p.resolve()!=p:continue
        with p.open('rb') as f:
            f.seek(max(0,p.stat().st_size-4*1024**2))
            lines=f.read().decode(errors='replace').splitlines()
        out.write('\n['+p.name+']\n')
        for line in [x for x in lines if p.name=='PV-OBS.log' or re.search(patterns,x,re.I)][-120:]:
            out.write(line.replace(str(h),'~')[:400]+'\n')
print(dst)
PY

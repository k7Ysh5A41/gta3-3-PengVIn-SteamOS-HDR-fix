#!/usr/bin/env bash
set -eu
umask 077
cd "$(dirname "$0")"
if (( EUID == 0 )); then echo '请用 SteamOS 普通用户运行，不用 sudo。';exit 1;fi
if [[ -e /run/.containerenv || -e /.dockerenv ]];then echo '请在 SteamOS 宿主机桌面运行。';exit 1;fi
/usr/bin/python3 -I - "${1:-install}" <<'PY'
import os,sys,tomllib,hashlib,tempfile,fcntl
from pathlib import Path as P
def check(ok,msg):
    if not ok:sys.exit(msg)
def digest(b):return hashlib.sha256(b).hexdigest()
def atomic(p,data,mode):
    check(not p.is_symlink(), '跳过符号链接 '+str(p))
    with tempfile.NamedTemporaryFile(dir=p.parent,delete=False) as f:
        tmp=P(f.name)
        try:
            f.write(data);f.flush();os.fchmod(f.fileno(),mode);os.fsync(f.fileno());os.replace(tmp,p)
        finally:tmp.unlink(missing_ok=True)
arg=sys.argv[1]
check(arg in ('install','--restore'),'支持 install 或 --restore')
home=P.home()
root=home/'.local/share/PengVIn/native-r3'
dest=root/'pv-r4.py'
check(not root.is_symlink() and all((root/k).is_file() for k in ('pv-r4.py','launch-r4.sh','launch.sh')),'没有找到已安装的 PV Native R11。请确认当前用户。')
locked=[]
for ver in ('11','12'):
    p=home/('PV-R'+ver+'.log')
    if p.is_file() and not p.is_symlink():
        f=p.open('rb')
        try:fcntl.flock(f,fcntl.LOCK_EX|fcntl.LOCK_NB)
        except BlockingIOError:sys.exit('先关闭正在运行的 PV。')
        locked.append(f)


conf=P(os.getenv('XDG_CONFIG_HOME') or home/'.config')/'PengVIn/config.toml'
cfg=tomllib.loads(conf.read_text()) if conf.exists() else {}
mods=P(cfg.get('title',{}).get('mods') or P(os.getenv('XDG_DATA_HOME') or home/'.local/share')/'PengVIn/mods').expanduser()
m=mods/'HardwareMonitor'
check(m.is_absolute() and not m.is_symlink() and m.is_dir(),'未找到 R11 硬件监控插件。')
folder=root/'x71qn-r12'
check(not folder.is_symlink() and (not folder.exists() or folder.is_dir()),'目录异常')
if arg=='install':
    check(all((root/'x71qn-r11'/n).is_file() for n in ('libX71QN.so','X71QN.json')),'未检测到已安装的 R11，请先保留 R11。')
items=[
 (folder/'libX71QN.so','libX71QN.so',0o700,None,'9838ec3b3fe565a06cbb6bdd142a3f2b6fdd7fe5d709607d2896a658787b9c65'),
 (folder/'X71QN.json','X71QN.json',0o600,None,'d3c000a1b9ac35ce8c43d5f92fa1c53735bb84190d89f04d7378314d44a265ca'),
 (m/'HardwareMonitor.so','HardwareMonitor/HardwareMonitor.so',0o700,'454a55ea163d9e2a3bf219c0736549f4c0e096b3c4e6d166b158d0bfe627fc5e','67467149025643ad8a83bfa071c2f38aaf5e632d42e5e19c6f09e213cb2883a9'),
 (dest,'pv-r4.py',0o700,'3a52fb7af31c0c4edaf4a438ba7a2788a1f17e5b9958d32e98a534aa117e0c60','e8e18b3d694a5a505eca7f94d6296bbd3a19b69b526058cabc0457ce5809a5c8'),
]
if arg=='--restore':items.reverse()
if folder.is_dir():check(all(k.name in ('libX71QN.so','X71QN.json') for k in folder.iterdir()),'R12 目录有其他文件，未修改')
jobs=[]
for path,src,mode,old,new in items:
    backup=path.with_name(path.name+'.pre-r12')
    check(not path.is_symlink() and not backup.is_symlink(),'文件路径异常 '+str(path))
    if path.exists():check(path.is_file(),'文件路径异常 '+str(path))
    before=path.read_bytes() if path.exists() else None
    sha=digest(before) if before is not None else None
    if src.endswith('mod.toml') and sha not in (old,new):
        print('保留自定义插件配置。');continue
    check(sha in (old,new),'文件与 R11 或 R12 版本不匹配，已停止 '+str(path))
    if backup.exists():check(digest(backup.read_bytes())==old,'备份校验失败 '+str(backup))
    if arg=='--restore':
        if sha==old:continue
        if old:
            check(backup.is_file(),'缺少备份 '+str(backup))
            after=backup.read_bytes()
        else:after=None
    else:
        after=P(src).read_bytes()
        check(digest(after)==new,'包校验失败 '+src)
        if path==dest:compile(after,src,'exec')
        if before==after:continue
        if old and not backup.exists():atomic(backup,before,mode)
    jobs.append((path,before,after,mode))
def put(p,b,mode):
    if b is None:p.unlink(missing_ok=True)
    else:atomic(p,b,mode)
if arg=='install':folder.mkdir(exist_ok=True)
done=[]
try:
    for p,b,a,mode in jobs:
        put(p,a,mode);done.append((p,b,mode))
except BaseException:
    for p,b,mode in reversed(done):put(p,b,mode)
    raise

if arg=='--restore':
    if folder.exists() and not any(folder.iterdir()):folder.rmdir()
    print('已恢复 R11 的原生启动器和监控面板。')
else:
    print('R12 已安装。回游戏模式启动已有的 PV HDR Test。')
    print('F7 打开 HDR 设置，回车保存，0 查看监控，Shift+0 开关场景亮度，Alt+0 切换纸白，Ctrl+0 切换矩阵。日志 ~/PV-R12.log。')
PY

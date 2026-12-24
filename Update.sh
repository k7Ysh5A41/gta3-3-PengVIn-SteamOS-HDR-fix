#!/usr/bin/env bash
# SPDX-License-Identifier: GPL-3.0-or-later
set -eu
umask 077
if (( EUID == 0 )); then echo '请用 SteamOS 普通用户运行，无需 sudo。'; exit 1; fi
if [[ -e /run/.containerenv || -e /.dockerenv ]]; then echo '请在 SteamOS 宿主机桌面运行。'; exit 1; fi
/usr/bin/python3 -I -u - "$(dirname "$0")" "$@" <<'PY'
import fcntl,hashlib,os,stat,sys,tempfile,zipfile,io
from pathlib import Path as P
files=('libX71QN.so','pv-shot')
new=('b017a21e08b62a645e0a91b08ed0d24a299fa9f85cecdc86b434e2d33d12ae2f',
     '24972d54f35bd3319b4f70ee9b1f14ad950454e4bb5b09210fba2b92cd1fd8d2')
old_layers=('1df37149a5495b7b64612c2ca8f101b2bbce63b354443423eb7f046b4581aad5',
            '5be5166f7ce0653fbac213052c71d954537e603caa99b15c019c6db6e6eb848d')
old_shot='b7e6b22be20e89e56b261b68037dbc34e686b664f8d10f134d227cebb8fe84a2'
manifest='bb002bee472cbe95a3a776af0a8c5fffb3a816702f4b929abedf3b601e591cde'
def check(ok,msg):
    if not ok:raise ValueError(msg)
def sha(data):return hashlib.sha256(data).hexdigest()
def ids(pair):return tuple(map(sha,pair))
def read(p):
    st=p.lstat()
    check(p.resolve()==p and stat.S_ISREG(st.st_mode) and st.st_uid==os.getuid()
          and st.st_size<4*1024*1024,'文件类型、归属或大小异常 '+str(p))
    return p.read_bytes()
def verify_dir(p):
    check(p.resolve()==p and p.is_dir() and p.stat().st_uid==os.getuid(),'目录异常 '+str(p))
def lock(p,directory=False):
    fd=os.open(p,os.O_RDONLY|os.O_NOFOLLOW|(os.O_DIRECTORY if directory else os.O_NONBLOCK))
    try:fcntl.flock(fd,fcntl.LOCK_EX|fcntl.LOCK_NB)
    except BlockingIOError:raise ValueError('请先退出游戏、PV 和其他安装程序。')
    return fd
def staged(folder,data,mode):
    temp=None
    try:
        with tempfile.NamedTemporaryFile(dir=folder,delete=False) as f:
            temp=P(f.name)
            f.write(data);f.flush();os.fchmod(f.fileno(),mode);os.fsync(f.fileno())
        check(read(temp)==data,'临时文件校验失败')
        return temp
    except BaseException:
        if temp:temp.unlink(missing_ok=True)
        raise
def unpack(p):
    with zipfile.ZipFile(io.BytesIO(read(p))) as z:
        check(z.namelist()==list(files) and all(i.file_size<4*1024*1024 for i in z.infolist()),'回退包格式异常')
        pair=tuple(z.read(n) for n in files)
    check(ids(pair)[0] in old_layers and ids(pair)[1]==old_shot,'回退包校验失败')
    return pair
def run():
    args=sys.argv[2:]
    check(args in ([],['--restore']),'用法 bash Update.sh 或 bash Update.sh --restore')
    undo=bool(args)
    here=P(sys.argv[1]).resolve()
    home=P.home()
    base=home/'.local/share/PengVIn/native-r3'
    verify_dir(base);lock(base,True)
    logs=home/'pv_logs'
    for p in (home/'PV-R13.log',logs/'PV-R13.log'):
        if p.exists():
            check(p.is_file() and p.resolve()==p,'日志路径异常')
            lock(p)
    controller=read(base/'pv-r4.py')
    dirs=[name for name in ('x71qn-r13.4','x71qn-r13.5')
          if ("layer_dir=base/'"+name+"'").encode() in controller.splitlines()]
    check(len(dirs)==1,'无法确定原生 R13 目录，未修改。')
    folder=base/dirs[0];verify_dir(folder)
    check(sha(read(folder/'X71QN.json'))==manifest,'Vulkan 清单不匹配，未修改。')
    targets=[folder/n for n in files]
    before=tuple(map(read,targets))
    fingerprint=ids(before)
    check(fingerprint[0] in (*old_layers,new[0]) and fingerprint[1] in (old_shot,new[1]),
          '图层或截图组件与支持的版本不符，未修改。')
    original=fingerprint[0] in old_layers and fingerprint[1]==old_shot
    if (undo and original) or (not undo and fingerprint==new):
        print('已是目标版本，无需重复操作。');return
    backup=logs/'PV-SDR-rollback.zip'
    if not undo:
        payload=tuple(read(here/n) for n in files)
        check(ids(payload)==new,'安装包校验失败，未修改。')
    if not logs.exists() and not undo:logs.mkdir(mode=0o700)
    verify_dir(logs)
    check(logs.stat().st_dev==home.stat().st_dev and not logs.is_mount(),'pv_logs 须在主目录所在分区。')
    if not undo and not backup.exists():
        check(original,'发现不完整的升级且找不到回退包，已停止。')
        buf=io.BytesIO()
        with zipfile.ZipFile(buf,'w',zipfile.ZIP_DEFLATED) as z:
            for n,data in zip(files,before):z.writestr(n,data)
        tmp=staged(logs,buf.getvalue(),0o600)
        try:os.link(tmp,backup)
        finally:tmp.unlink(missing_ok=True)
    saved=unpack(backup)
    check(all(b in (a,c) for a,b,c in zip(ids(saved),fingerprint,new)),'回退包与当前版本不符，未覆盖。')
    if undo:payload=saved
    # Stage both directions before touching either installed binary.
    jobs=[];temps=[];done=[]
    try:
        for path,prior,after in zip(targets,before,payload):
            if prior==after:continue
            temp=staged(folder,after,0o700);temps.append(temp)
            prev=staged(folder,prior,stat.S_IMODE(path.stat().st_mode)&0o777);temps.append(prev)
            jobs.append((path,temp,prev))
        check(tuple(map(read,targets))==before and read(base/'pv-r4.py')==controller,'安装期间文件发生变化。')
        for path,temp,prev in jobs:
            os.replace(temp,path);done.append((path,prev))
        check(tuple(map(read,targets))==payload,'写入验证失败。')
        if undo:backup.unlink()
    except BaseException:
        for path,prev in reversed(done):os.replace(prev,path)
        raise
    finally:
        for tmp in temps:tmp.unlink(missing_ok=True)
    print('已恢复安装前的两个组件。' if undo else '已安装 0f70610 HDR 修复及 BT.2446 C 截图和副屏映射。')
    print(folder)
    if not undo:print('回退包',backup)
try:run()
except (OSError,ValueError,RuntimeError,zipfile.BadZipFile) as exc:sys.exit('操作停止 '+str(exc))
PY

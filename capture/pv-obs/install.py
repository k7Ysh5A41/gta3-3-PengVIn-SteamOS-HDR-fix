#!/usr/bin/env python3
# SPDX-License-Identifier: GPL-3.0-or-later
import hashlib,os,re,sys,tempfile,json,stat,shutil,subprocess,fcntl
from pathlib import Path
home=Path.home().resolve()
share=home/'.local/share'
base=share/'PengVIn/native-r3'
root=Path(__file__).resolve().parent
backup=share/'PV-OBS/rollback'
manifest=backup/'files.json'
def check(cond,msg):
    if not cond:raise RuntimeError(msg)
def safe(p):
    check(p.is_relative_to(home) and '..' not in p.parts and p.resolve()==p and not p.is_symlink(),f'路径异常，保留 {p}')
def read(p):
    safe(p)
    if not p.exists():return None
    check(p.is_file() and p.stat().st_uid==os.getuid(),f'不是当前用户的文件 {p}')
    return p.read_bytes()
def sha(data):
    return None if data is None else hashlib.sha256(data).hexdigest()
def put(p,data,mode=0o600):
    safe(p)
    if data is None:p.unlink(missing_ok=True);return
    p.parent.mkdir(mode=0o700,parents=True,exist_ok=True)
    with tempfile.NamedTemporaryFile(dir=p.parent,delete=False) as t:
        try:
            t.write(data);t.flush();os.fchmod(t.fileno(),mode);os.fsync(t.fileno())
            os.replace(t.name,p)
        finally:Path(t.name).unlink(missing_ok=True)
def plan():
    ctl=base/'pv-r4.py'
    s=(read(ctl) or b'').decode()
    m=re.search(r"(?m)^layer_dir\s*=\s*base\s*/\s*['\"](x71qn-r13\.[45])['\"]\s*$",s)
    mark="                note('R13 no matching DP-1 HDR game session, using original')"
    check(m and s.count(mark)==1 and 'layer_path(self.env)' in s and 'recorder.py' in s,'未找到兼容的 native-r3/pv-r4.py。请保留现状。')
    folder=base/m[1];lib=folder/'libX71QN.so';rec=folder/'recorder.py'
    print('活动图层',folder)
    check(sha(read(lib)) in ('b017a21e08b62a645e0a91b08ed0d24a299fa9f85cecdc86b434e2d33d12ae2f','1df37149a5495b7b64612c2ca8f101b2bbce63b354443423eb7f046b4581aad5'),'图层版本未知 '+str(sha(read(lib))))
    check(sha(read(rec))=='08c576d4d94575cd7b12b3e84af7eb7882bd77e36488a24b2a10eea78e24b201','录像脚本版本未知 '+str(sha(read(rec))))
    s=s.replace(mark,"""                if game:
                    layer_path(self.env)
                    self.env.update(PV_X71_SESSION=str(self.status),PV_X71QN_HDR='1',PV_OBS_SDR_ONLY='1')
                    note('PV-direct SDR capture only')
                else:note('PV-direct desktop passthrough')""")
    compile(s,str(ctl),'exec')
    changes={ctl:(s.encode(),stat.S_IMODE(ctl.stat().st_mode)),lib:((root/lib.name).read_bytes(),0o700),rec:((root/rec.name).read_bytes(),0o600)}
    compile(changes[rec][0],str(rec),'exec')
    configs=[home/'.var/app/com.obsproject.Studio/config/obs-studio',home/'.config/obs-studio']
    found=[c for c in configs if c.is_dir()]
    check(found,'先正常启动一次 OBS，然后完全退出。')
    for cfg in found:
        target=cfg/'plugins/pv-direct/bin/64bit/pv-direct.so'
        check(read(target) is None,'同名插件已存在 '+str(target))
        changes[target]=((root/'pv-direct.so').read_bytes(),0o700)
    old=share/'PV-Capture'
    preview=folder/'pv-preview'
    if sha(read(preview))=='083b46c0091fdd162a47221574bd2e532f0952dffeb5138cdcfc72b55d12c441':
        saved=read(old/'wayland-preview')
        if sha(saved)=='f09052dc4c07ee45cb2f5d9dcb8c9239e03f0aa1bfc9094d0b962c11e2993148':changes[preview]=(saved,0o700)
        else:print('缺少原始预览程序，保留原转发器')
    for key in ['chrome','obs','window']:
        for where in [share/'applications',home/'Desktop',home/'桌面']:
            p=where/('pv-capture-'+key+'.desktop')
            if not p.exists() or p.is_symlink():continue
            lines=read(p).decode(errors='replace').splitlines()
            if f'Exec=/usr/bin/python3 -I -B {old}/launch.py {key}' in lines and any(l.startswith('Name=PV 采集') for l in lines):
                changes[p]=(None,0)
            else:print('保留已修改的入口',p)
    return changes
def restore():
    check(manifest.is_file(),'没有还原记录')
    todo=[]
    for idx,row in enumerate(json.loads(read(manifest))):
        rel,mode,before,after=row;p=home/rel
        now=sha(read(p))
        if now==before:continue
        check(now==after,'安装后文件发生变化，停止还原 '+str(p))
        data=read(backup/str(idx)) if before else None
        check(sha(data)==before,'备份校验失败')
        todo.append((p,data,mode))
    for row in reversed(todo):put(*row)
    for idx in range(len(json.loads(read(manifest)))):(backup/str(idx)).unlink(missing_ok=True)
    manifest.unlink();backup.rmdir()
    print('已恢复旧图层、录像脚本及原有入口')
def main():
    args=sys.argv[1:]
    check(args in ([],['--restore'],['--check']),'参数仅支持 --check 或 --restore')
    for p in Path('/proc').glob('[0-9]*/comm'):
        try:
            if p.stat().st_uid==os.getuid() and p.read_text().strip().lower() in ('obs','pengvin','pengvin-launcher'):raise RuntimeError('请先退出 OBS、PV 和游戏')
        except OSError:pass
    safe(backup);backup.parent.mkdir(parents=True,exist_ok=True,mode=0o700)
    lock=os.open(backup.parent,os.O_DIRECTORY|os.O_RDONLY)
    fcntl.flock(lock,fcntl.LOCK_EX|fcntl.LOCK_NB)
    if args==['--restore']:restore()
    elif manifest.exists():
        check(all(sha(read(home/r[0]))==r[3] for r in json.loads(read(manifest))),'已有还原点且文件发生变化，未覆盖，请发安装日志')
        old={'libX71QN.so':'b79c5e472f126e377e042e8c206db484c26386613ca89c0a0ea209a5636c1e21',
             'pv-direct.so':'8c8d80e1861a98b808674677c13cc11080568cc3b4bf0db749e007da989e53ab'}
        rows=json.loads(read(manifest));changes={};seen=set()
        for row in rows:
            p=home/row[0]
            if p.name not in old:continue
            seen.add(p.name)
            data=(root/p.name).read_bytes()
            if row[3]==sha(data):continue
            check(row[3]==old[p.name],'保留未知版本 '+str(p))
            changes[p]=(read(p),data)
            row[3]=sha(data)
        check(seen==set(old),'未找到成对的 OBS 和 PV 组件')
        if not changes:print('1.1 已安装');return
        for p in changes:print('更新',p)
        if args:return
        try:
            for p,(prev,data) in changes.items():
                check(read(p)==prev,'安装时文件发生变化')
                put(p,data,0o700)
                check(read(p)==data,'校验失败')
            put(manifest,json.dumps(rows).encode())
        except BaseException:
            for p,(prev,data) in changes.items():put(p,prev,0o700)
            raise
        print('已升级至 1.1，保留首次安装前的还原点');return
    else:
        changes=plan();rows=[]
        for p,(data,mode) in changes.items():
            prev=read(p);rows.append([str(p.relative_to(home)),stat.S_IMODE(p.stat().st_mode) if prev is not None else 0,sha(prev),sha(data)])
            print('移除' if data is None else '写入',p)
        if args:return
        backup.mkdir(mode=0o700)
        try:
            for i,p in enumerate(changes):
                prev=read(p)
                check(sha(prev)==rows[i][2],'安装时文件发生变化')
                if prev is not None:put(backup/str(i),prev)
            put(manifest,json.dumps(rows).encode())
            for i,(p,(data,mode)) in enumerate(changes.items()):
                check(sha(read(p))==rows[i][2],'安装时文件发生变化')
                put(p,data,mode)
                check(sha(read(p))==rows[i][3],'写入校验失败')
        except BaseException:
            if manifest.exists():restore()
            else:shutil.rmtree(backup)
            raise
        print('安装完成。正常打开 OBS，来源 → + → PV 游戏画面 (SDR)')
    cmd=shutil.which('kbuildsycoca6')
    if cmd:
        try:subprocess.run([cmd,'--noincremental'],timeout=20,stdout=subprocess.DEVNULL,stderr=subprocess.DEVNULL)
        except (OSError,subprocess.TimeoutExpired):pass
if __name__=='__main__':
    os.umask(0o077)
    try:main()
    except Exception as e:sys.exit('停止：'+str(e))

#!/usr/bin/env bash
set -eu
umask 077
cd "$(dirname "$0")"
if (( EUID == 0 )); then echo '请用 SteamOS 普通用户运行，不用 sudo。';exit 1;fi
if [[ -e /run/.containerenv || -e /.dockerenv ]];then echo '请在 SteamOS 宿主机桌面运行。';exit 1;fi
/usr/bin/python3 -I -u - "${1:-install}" <<'PY'
import os,sys,subprocess,tomllib,hashlib,tempfile,fcntl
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
force_bundle=arg=='--bundled'
if force_bundle:arg='install'
check(arg in ('install','--restore'),'支持 install、--bundled 或 --restore')
home=P.home()
root=home/'.local/share/PengVIn/native-r3'
dest=root/'pv-r4.py'
check(not root.is_symlink() and all((root/k).is_file() for k in ('pv-r4.py','launch-r4.sh','launch.sh')),'没有找到已安装的 PV Native R11 / R12 / R13。请确认当前用户。')
locked=[]
for ver in ('11','12','13'):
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
check(m.is_absolute() and not m.is_symlink() and m.is_dir(),'未找到 R11 / R12 / R13 硬件监控插件。')
folder=root/'x71qn-r13.3'
check(not folder.is_symlink() and (not folder.exists() or folder.is_dir()),'目录异常')
if arg=='install':
    check(any(all((root/('x71qn-r'+ver)/n).is_file() for n in ('libX71QN.so','X71QN.json')) for ver in ('11','12','13','13.1','13.2')),'需要已安装的 R11、R12 或 R13。')
items=[
 (folder/'pv-shot','pv-shot',448,None,'b7e6b22be20e89e56b261b68037dbc34e686b664f8d10f134d227cebb8fe84a2'),
 (folder/'libjpegxr.so.0','libjpegxr.so.0',384,None,'9f1ed8596834738d349b3320e99e39afd59a616e19035ee4d2062f655e16e630'),
 (folder/'libjxrglue.so.0','libjxrglue.so.0',384,None,'db9439c648d9973d3c3d96269e27dd4dd5c0fbbb605d2ecfddaba2263ef63b4b'),
 (folder/'ffmpeg','media/ffmpeg',0o700,None,'b0e933ccb6ff525e28a2e0489b2d1e4a62bdfde421373cb0dcbd24cb9786e98f'),
 (folder/'ffprobe','media/ffprobe',0o700,None,'565e78d2f24fda3e5a1da038d02a91a51bfc9741fc3b17e792eb00d785695619'),
 (folder/'libX71QN.so','libX71QN.so',0o700,None,'0add79d35be1bda5711e54bb7977ecb8cbb3b2945de02e30cfa50023a0528ac0'),
 (folder/'X71QN.json','X71QN.json',0o600,None,'bb002bee472cbe95a3a776af0a8c5fffb3a816702f4b929abedf3b601e591cde'),
 (m/'HardwareMonitor.so','HardwareMonitor/HardwareMonitor.so',0o700,('454a55ea163d9e2a3bf219c0736549f4c0e096b3c4e6d166b158d0bfe627fc5e', '67467149025643ad8a83bfa071c2f38aaf5e632d42e5e19c6f09e213cb2883a9', 'e5c90fb20a968201296126326b5533ad06fc4aef1797964bca3410b9fce4b448', 'b2076e05df8898f7f3e69157ded63afbccd809e0716ce3eddd0e79283e65857f'),'8b1426651a3a50cd7e3fa1d915a955a86d1ec2566eb051715c76e7e05f083b56'),
 (dest,'pv-r4.py',0o700,('9b1a44fc2f66651e15f1b44670039a5595c246e1fdb230f955f4be37d7352ed3', '3a52fb7af31c0c4edaf4a438ba7a2788a1f17e5b9958d32e98a534aa117e0c60', 'e8e18b3d694a5a505eca7f94d6296bbd3a19b69b526058cabc0457ce5809a5c8', '8965a091133a1143aa19a0c320df14ebda0af77e61ed8901a595295c8a219e9c', '18272f8d824390284f493756855e16ac2302efbbb4626c6b6cbf3c8c6d8fb110'),'9a4ba1bc9c9da5a877eb4476c9204dc8600685ac494c6fe611a02a10ecd96633'),
 (folder/'recorder.py','recorder.py',0o600,None,'08c576d4d94575cd7b12b3e84af7eb7882bd77e36488a24b2a10eea78e24b201'),
 (folder/'pv-preview','pv-preview',0o700,None,'462eb6808861745e42ba7adcf60997f942a7b9e7d184ca0aa9d691831eca0c35'),
]
if arg=='--restore':items.reverse()
if folder.is_dir():check(all(k.name in ('pv-preview','libX71QN.so','X71QN.json','recorder.py','ffmpeg','ffprobe','pv-shot','libjpegxr.so.0','libjxrglue.so.0') for k in folder.iterdir()),'R13.3 目录有其他文件，未修改')
private=False
if arg=='install':
    checks={src:new for _,src,_,_,new in items}
    check(digest(P('recorder.py').read_bytes())==checks['recorder.py'],'录制程序校验失败')
    private=force_bundle or any((folder/k).exists() for k in ('ffmpeg','ffprobe'))
    if not private:
        try:
            private=subprocess.run(['/usr/bin/python3','-I','recorder.py','--external-ok'],timeout=32).returncode!=0
        except (OSError,subprocess.TimeoutExpired):private=True
    print('启用自带的离线 FFmpeg 和 ffprobe。' if private else '现有 FFmpeg 与 ffprobe 功能齐全，跳过离线组件。')
jobs=[]
for path,src,mode,old,new in items:
    if arg=='install' and src.startswith('media/') and not private:continue
    backup=path.with_name(path.name+'.pre-r13.3')
    check(not path.is_symlink() and not backup.is_symlink(),'文件路径异常 '+str(path))
    if path.exists():check(path.is_file(),'文件路径异常 '+str(path))
    before=path.read_bytes() if path.exists() else None
    sha=digest(before) if before is not None else None
    if isinstance(old,tuple):
        old=next((v for v in old if v==(digest(backup.read_bytes()) if backup.is_file() else sha)),None)
        check(old is not None,'原版或备份校验失败 '+str(path))
    check(sha in (old,new),'文件与 R11、R12、R13、R13.1、R13.2 或 R13.3 版本不匹配，已停止 '+str(path))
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
        if src.endswith('.py'):compile(after,src,'exec')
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
    print('已恢复升级前的原生启动器和监控面板。')
else:
    print('R13.3 已安装。回游戏模式启动已有的 PV HDR Test。')
    print('反斜杠键打开右下角面板，6 开始录制，7 停止，8 截图。日志 ~/PV-Recording.log。')
    print('Ctrl+8 打开或关闭 LG 副屏预览。Alt+8 切换跟随显示和修正前。')
    if not (home/'.local/share/PV-LG-R6/secondary.py').is_file():
        print('未找到 R6.6 副屏桌面。只有预览需要它，其他功能不受影响。')
    print('正在检查硬件编码和音频。检查失败不会撤销已完成的安装。')
    try:
        result=subprocess.run(['/usr/bin/python3','-I',str(folder/'recorder.py'),'--check'],timeout=48)
        if result.returncode:print('录制预检未通过。预览不依赖硬件编码，HDR 和副屏预览仍可使用。')
    except (OSError,subprocess.TimeoutExpired) as e:print('预检未完成',e)
PY

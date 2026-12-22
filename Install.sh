#!/usr/bin/env bash
set -eu
umask 077
cd "$(dirname "$0")"
if (( EUID == 0 )); then echo '请用 SteamOS 普通用户运行，不用 sudo。';exit 1;fi
if [[ -e /run/.containerenv || -e /.dockerenv ]];then echo '请在 SteamOS 宿主机桌面运行。';exit 1;fi
/usr/bin/python3 -I -u - "${1:-install}" <<'PY'
import os,sys,subprocess,tomllib,hashlib,tempfile,fcntl,stat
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
# Serialize installs and upgrades without leaving an extra lock file.
lock_fd=os.open(root,os.O_RDONLY|os.O_DIRECTORY|os.O_NOFOLLOW)
try:fcntl.flock(lock_fd,fcntl.LOCK_EX|fcntl.LOCK_NB)
except BlockingIOError:sys.exit('另一个安装任务正在运行。')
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
folder=root/'x71qn-r13.5'
check(not folder.is_symlink() and (not folder.exists() or folder.is_dir()),'目录异常')
if arg=='install':
    check(any(all((root/('x71qn-r'+ver)/n).is_file() for n in ('libX71QN.so','X71QN.json')) for ver in ('11','12','13','13.1','13.2','13.3','13.4','13.5')),'需要已安装的 R11、R12 或 R13。')
items=[
 (folder/'pv-shot','pv-shot',448,None,'b7e6b22be20e89e56b261b68037dbc34e686b664f8d10f134d227cebb8fe84a2'),
 (folder/'libjpegxr.so.0','libjpegxr.so.0',384,None,'9f1ed8596834738d349b3320e99e39afd59a616e19035ee4d2062f655e16e630'),
 (folder/'libjxrglue.so.0','libjxrglue.so.0',384,None,'db9439c648d9973d3c3d96269e27dd4dd5c0fbbb605d2ecfddaba2263ef63b4b'),
 (folder/'ffmpeg','media/ffmpeg',0o700,None,'b0e933ccb6ff525e28a2e0489b2d1e4a62bdfde421373cb0dcbd24cb9786e98f'),
 (folder/'ffprobe','media/ffprobe',0o700,None,'565e78d2f24fda3e5a1da038d02a91a51bfc9741fc3b17e792eb00d785695619'),
 (folder/'libX71QN.so','libX71QN.so',0o700,None,'1df37149a5495b7b64612c2ca8f101b2bbce63b354443423eb7f046b4581aad5'),
 (folder/'X71QN.json','X71QN.json',0o600,None,'bb002bee472cbe95a3a776af0a8c5fffb3a816702f4b929abedf3b601e591cde'),
 (m/'HardwareMonitor.so','HardwareMonitor/HardwareMonitor.so',0o700,('454a55ea163d9e2a3bf219c0736549f4c0e096b3c4e6d166b158d0bfe627fc5e', '67467149025643ad8a83bfa071c2f38aaf5e632d42e5e19c6f09e213cb2883a9', 'e5c90fb20a968201296126326b5533ad06fc4aef1797964bca3410b9fce4b448', 'b2076e05df8898f7f3e69157ded63afbccd809e0716ce3eddd0e79283e65857f', '8b1426651a3a50cd7e3fa1d915a955a86d1ec2566eb051715c76e7e05f083b56', '5acffe01ff6146398e5cd6b427d93b9f8b805bbebd8d521e11cbf3ee24699f91'),'2b891379da729f0f4e41a90e6abcdbb9278bcc19f908782494c07ee0c37df77f'),
 (dest,'pv-r4.py',0o700,('9b1a44fc2f66651e15f1b44670039a5595c246e1fdb230f955f4be37d7352ed3', '3a52fb7af31c0c4edaf4a438ba7a2788a1f17e5b9958d32e98a534aa117e0c60', 'e8e18b3d694a5a505eca7f94d6296bbd3a19b69b526058cabc0457ce5809a5c8', '8965a091133a1143aa19a0c320df14ebda0af77e61ed8901a595295c8a219e9c', '18272f8d824390284f493756855e16ac2302efbbb4626c6b6cbf3c8c6d8fb110', '9a4ba1bc9c9da5a877eb4476c9204dc8600685ac494c6fe611a02a10ecd96633', '771694c492a63ff29ac9af6f811c542c2023f787ff731153a22c58e685093809', '0fa76e2df652b3e8ea051f4c860e61ae3f08040eb9a9811a0f26a03d2110305a', '71ff4885ab8cc823a1780afdbae638e5e81c939cba21918271af3ad04f39da50'),'4ad7aabf7a031db03d62474f3b704121e5b85539a878cedbf7fce8489e1b7d35'),
 (folder/'recorder.py','recorder.py',0o600,None,'08c576d4d94575cd7b12b3e84af7eb7882bd77e36488a24b2a10eea78e24b201'),
 (folder/'pv-preview','pv-preview',0o700,None,'f09052dc4c07ee45cb2f5d9dcb8c9239e03f0aa1bfc9094d0b962c11e2993148'),
 (folder/'scene_probe.py','scene_probe.py',0o600,None,'9f0027f0bcf95194b0a7c7863d53cc755a85d030f62b41263e191e145c7fdd2e'),
]
# The package builder maintains the exact list of shipped files and hashes.
if arg=='--restore':items.reverse()
allowed={p.name for p,_,_,_,_ in items if p.parent==folder}
if folder.is_dir():
    check(all(k.name in allowed for k in folder.iterdir()),'R13.5 目录有其他文件，未修改')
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

# Two R13.4 builds already carry the compositor changes and a separate
# diagnostics extension. Keep it locally without distributing that extension.
extended={
    '0fa76e2df652b3e8ea051f4c860e61ae3f08040eb9a9811a0f26a03d2110305a',
    '71ff4885ab8cc823a1780afdbae638e5e81c939cba21918271af3ad04f39da50',
}
def local_upgrade(data):
    check(digest(data) in extended and data.count(b'x71qn-r13.4')==1,'无法核实扩展控制器')
    return (data.replace(b'x71qn-r13.4',b'x71qn-r13.5')
                .replace(b'PV-R13.4 native',b'PV-R13.5 native')
                .replace(b'R13 using built-in shader signatures only',
                         b'R13 static signatures incomplete; Vulkan runtime scene verification enabled'))

def read(p):
    try:st=p.lstat()
    except FileNotFoundError:return None
    check(stat.S_ISREG(st.st_mode) and st.st_uid==os.getuid(),'文件路径或归属异常 '+str(p))
    return p.read_bytes()

# No writes until the entire upgrade or restore plan has passed validation.
jobs=[];backups=[]
for path,src,mode,old,new in items:
    if arg=='install' and src.startswith('media/') and not private:continue
    before=read(path)
    sha=digest(before) if before is not None else None
    payload=None
    if arg=='install':
        payload=P(src).read_bytes()
        check(digest(payload)==new,'包校验失败 '+src)
    if isinstance(old,tuple):
        backup=path.with_name(path.name+'.pre-r13.5')
        saved=read(backup)
        original=saved if saved is not None else before
        prior=digest(original) if original is not None else None
        check(prior in old,'原版或备份校验失败 '+str(path))
        if path==dest and prior in extended:
            local=local_upgrade(original)
            new=digest(local)
            if arg=='install':
                print('保留本机已有的诊断扩展。')
                payload=local
        check(sha in (prior,new),'原生控制器或监控面板已被修改 '+str(path))
        if arg=='--restore':
            payload=original
            if saved is not None:backups.append((backup,saved,None,mode))
        elif saved is None and before!=payload:
            backups.append((backup,None,before,mode))
    else:
        check(sha in (None,new),'R13.5 组件与安装包不符，已停止 '+str(path))
    if payload is not None and src.endswith('.py'):compile(payload,src,'exec')
    if before!=payload:jobs.append((path,before,payload,mode))
def put(p,b,mode):
    if b is None:p.unlink()
    else:atomic(p,b,mode)
created=arg=='install' and not folder.exists()
if created:folder.mkdir()
done=[]
try:
    for p,b,a,mode in (backups+jobs if arg=='install' else jobs+backups):
        check(read(p)==b,'安装过程中发现其他修改 '+str(p))
        put(p,a,mode);done.append((p,b,mode))
    if arg=='--restore' and folder.exists():folder.rmdir()
except BaseException:
    for p,b,mode in reversed(done):put(p,b,mode)
    if created and not any(folder.iterdir()):folder.rmdir()
    raise

if arg=='--restore':
    print('已恢复升级前的原生启动器和监控面板。')
else:
    print('R13.5 已安装。回游戏模式从原有 PV 入口启动。')
    print('反斜杠键打开右下角面板，6 开始录制，7 停止，8 截图。日志 ~/PV-Recording.log。')
    print('Ctrl+8 打开或关闭 LG 副屏 16:9 预览。Alt+8 切换跟随显示和修正前。')
    if not (home/'.local/share/PV-LG-R6/secondary.py').is_file():
        print('未找到 R6.6 副屏桌面。只有预览需要它，其他功能不受影响。')
    print('正在检查硬件编码和音频。检查失败不会撤销已完成的安装。')
    try:
        result=subprocess.run(['/usr/bin/python3','-I',str(folder/'recorder.py'),'--check'],timeout=48)
        if result.returncode:print('录制预检未通过。预览不依赖硬件编码，HDR 和副屏预览仍可使用。')
    except (OSError,subprocess.TimeoutExpired) as e:print('预检未完成',e)
PY

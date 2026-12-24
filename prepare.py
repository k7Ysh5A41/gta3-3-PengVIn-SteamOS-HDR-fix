"""Reconstruct the offline release without duplicating the R13.2 media payload."""
import hashlib, io, os, subprocess, sys, tempfile, zipfile
from pathlib import Path as P
os.chdir(P(__file__).resolve().parent)
def sha(data):return hashlib.sha256(data).hexdigest()
def install(path,data):
    p=P(path)
    if p.is_symlink():raise SystemExit('Unexpected symlink '+str(p))
    if p.is_file():
        if p.read_bytes()!=data:raise SystemExit('Existing file differs: '+str(p))
        return
    p.parent.mkdir(parents=True,exist_ok=True)
    with tempfile.NamedTemporaryFile(dir=p.parent,delete=False) as f:
        f.write(data)
        os.fchmod(f.fileno(),0o755 if path in ('media/ffmpeg','media/ffprobe','pv-shot','pv-preview','libX71QN.so','HardwareMonitor/HardwareMonitor.so') else 0o644)
    os.replace(f.name,p)
original=b''.join(P(f'dist/R13.2.part-{i:02}').read_bytes() for i in range(15))
if sha(original)!='cdc0993f48d944c320e905427308cda18a742980c4f248812ec1c2b095dbfade':
    raise SystemExit('R13.2 component checksum mismatch')
with zipfile.ZipFile(io.BytesIO(original)) as z:
    for name in ['media/ffmpeg_7.1.6.orig.tar.xz','media/ffmpeg','media/ffprobe',
                 'libjxrglue.so.0','libjpegxr.so.0']:
        install(name,z.read('PV-X71QN-R13.2/'+name))
payload=P('dist/R13.5-components.zip').read_bytes()
if sha(payload)!='438da3142faab6612557f25389d5ed04273d4a09118c44000334b2b08a6235fb':
    raise SystemExit('R13.5 component checksum mismatch')
with zipfile.ZipFile(io.BytesIO(payload)) as z:
    for name in z.namelist():
        if P(name).is_absolute() or '..' in P(name).parts:
            raise SystemExit('Unexpected component name')
        if name not in ('libX71QN.so','src/mirror.h'):
            install(name,z.read(name))
patch=P('dist/PV-HDR-SDR-0f70610.zip').read_bytes()
if sha(patch)!='4138870768bf0daa09ed607561ad9fe155d6e42757d155c2089ea28e210bef65':
    raise SystemExit('SDR patch checksum mismatch')
with zipfile.ZipFile(io.BytesIO(patch)) as z:
    for name in ('pv-shot','libX71QN.so','Update.sh'):
        install(name,z.read('PV-HDR-SDR-0f70610/'+name))
expected=P('dist/SHA256SUMS').read_bytes()
installer=P('Install.sh').read_bytes()
subprocess.run([sys.executable,'package.py','--build'],check=True)
if expected!=P('dist/SHA256SUMS').read_bytes() or installer!=P('Install.sh').read_bytes():
    raise SystemExit('Release does not match the committed manifest')
subprocess.run([sys.executable,'package.py','--verify'],check=True)

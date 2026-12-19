"""Reconstruct the original offline archive and supply its unmodified LGPL sources."""
from pathlib import Path
from hashlib import sha256
from zipfile import ZipFile
import os, subprocess, sys, tempfile
os.chdir(Path(__file__).resolve().parent)
out=Path('dist/PV-X71QN-R13.2.zip')
expected=Path('dist/SHA256SUMS').read_text().split()[0]
def install(p,data,digest):
    if sha256(data).hexdigest()!=digest: sys.exit('Integrity check failed: '+str(p))
    if p.exists():
        if p.read_bytes()!=data: sys.exit('Existing file differs: '+str(p))
        return
    with tempfile.NamedTemporaryFile(dir=p.parent,delete=False) as f:
        f.write(data)
    os.replace(f.name,p)
install(out,b''.join(Path(f'dist/R13.2.part-{n:02}').read_bytes() for n in range(15)),expected)
src=Path('media/ffmpeg_7.1.6.orig.tar.xz')
with ZipFile(out) as z:
    install(src,z.read('PV-X71QN-R13.2/'+str(src)),'d1406dea139dba8b99409d78222272fe25fe30cc5dad7e11c70874f45e4ed17f')
subprocess.run([sys.executable,'package.py','--verify'],check=True)

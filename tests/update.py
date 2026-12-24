# SPDX-License-Identifier: GPL-3.0-or-later
"""Use an isolated home to test an unpacked PV SDR package on top of a prepared HDR build."""
from pathlib import Path as P
import fcntl,os,subprocess as sp,sys,tempfile
prev,patch=map(lambda p:P(p).resolve(),sys.argv[1:3])
files=['libX71QN.so','pv-shot']
for version in ('13.4','13.5'):
    with tempfile.TemporaryDirectory() as temp:
        home=P(temp).resolve();base=home/'.local/share/PengVIn/native-r3'
        layer=base/('x71qn-r'+version);layer.mkdir(parents=True)
        (home/'pv_logs').mkdir(mode=0o700)
        rollback=home/'pv_logs/PV-SDR-rollback.zip'
        (base/'pv-r4.py').write_bytes(P(sys.argv[3]).read_bytes() if version=='13.4' and len(sys.argv)>3 else (prev/'pv-r4.py').read_bytes().replace(b'r13.5',('r'+version).encode()))
        (base/'hdr-r13.profile').write_text('original user config')
        for n in files+['X71QN.json','libjpegxr.so.0','libjxrglue.so.0','recorder.py']:
            (layer/n).write_bytes((prev/n).read_bytes());(layer/n).chmod(0o700)
        def call(*args,ok=True):
            p=sp.run(['bash',str(patch/'Update.sh'),*args],text=True,capture_output=True,
                     cwd=home,env=dict(os.environ,HOME=str(home)),timeout=10)
            assert (p.returncode==0)==ok,(p.stdout,p.stderr)
        def snapshot():return {p:p.read_bytes() for p in home.rglob('*') if p.is_file()}
        for p in (home/'PV-R13.log',home/'pv_logs/PV-R13.log'):
            with p.open('wb') as f:
                fcntl.flock(f,fcntl.LOCK_EX);call(ok=False);assert not rollback.exists()
        old=snapshot()
        for n in files:
            p=layer/n
            p.write_bytes(b'edit');call(ok=False);assert p.read_bytes()==b'edit'
            p.unlink();p.symlink_to(prev/n);call(ok=False);assert p.is_symlink()
            p.unlink();p.write_bytes(old[p]);p.chmod(0o700)
        assert snapshot()==old
        call();installed=snapshot();assert rollback.is_file()
        for n in files:assert installed[layer/n]==(patch/n).read_bytes()
        assert set(installed)-set(old)=={rollback}
        assert all(installed[k]==v for k,v in old.items() if k.name not in files)
        call();assert installed==snapshot()
        # A partial upgrade can be resumed after an interruption.
        (layer/'pv-shot').write_bytes(old[layer/'pv-shot']);call();assert installed==snapshot()
        rollback.write_bytes(b'broken');call('--restore',ok=False)
        rollback.write_bytes(installed[rollback]);assert installed==snapshot()
        call('--restore');call('--restore');assert snapshot()==old
        print('PASS',prev.name,version,'lock, hash, links, install, resume, idempotence, tamper, restore')

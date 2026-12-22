# SPDX-License-Identifier: GPL-3.0-or-later
import importlib.util,os, tempfile,time,subprocess,io
from pathlib import Path as P
from unittest.mock import patch
spec=importlib.util.spec_from_file_location('launcher',P(__file__).resolve().parents[1]/'pv-r4.py')
pv=importlib.util.module_from_spec(spec)
spec.loader.exec_module(pv)
pv.log=io.StringIO()
with tempfile.TemporaryDirectory() as tmp,patch.object(P,'is_socket',lambda p:True):
    t=P(tmp)
    service=t/'pv-lg-r6';service.mkdir()
    endpoint=t/'wayland-pv-lg6-195';endpoint.touch()
    preview=pv.Preview(t);preview.root=t
    (t/'mirror-mode').write_text('1')
    preview.tick()
    assert not preview.child and preview.state==4
    (service/'ready').write_text('384 74.991 :3')
    (service/'desktop').write_text('apps')
    assert not pv.lg_socket(t)
    (service/'desktop').write_text('active')
    assert pv.lg_socket(t)==(endpoint.name,60)
    with patch.dict(os.environ,{'WAYLAND_DISPLAY':endpoint.name}):assert not pv.lg_socket(t)
    other=t/'wayland-pv-lg6-188';other.touch()
    assert not pv.lg_socket(t)
    other.unlink()
    preview.tick()
    assert preview.state==5
    (t/'panel-ok').touch()
    def viewer(screen,now):
        preview.session+=1;preview.screen=screen;preview.ready=preview.dma=preview.live=False
        preview.start_time=now;preview.line=b''
        preview.child=subprocess.Popen(['/bin/sh','-c','printf "ready dma 1920 1080\\nlive dma\\n";exec sleep 20'],stdout=subprocess.PIPE)
        os.set_blocking(preview.child.stdout.fileno(),False)
    preview.start=viewer
    target=t/'mirror-target'
    for _ in range(80):
        preview.tick()
        if target.exists():break
        time.sleep(.01)
    assert target.read_text()=='1 1 1 60' and preview.state==2
    (t/'mirror-mode').write_text('2')
    preview.tick()
    assert target.read_text()=='1 2 1 60'
    os.utime(service/'desktop',(0,0))
    preview.tick()
    assert not target.exists() and not preview.child and preview.state==4
    (t/'mirror-mode').write_text('0');preview.tick()
    assert preview.state==0
    for token in ('target=1920x1080','waiting for LG desktop','waiting for primary HDR','ready dma 1920 1080','DMA-BUF live','preview off'):
        assert token in pv.log.getvalue(),pv.log.getvalue()
print('PASS: desktop readiness, primary isolation, mode change and stale heartbeat')

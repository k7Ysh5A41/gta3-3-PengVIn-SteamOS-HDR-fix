# SPDX-License-Identifier: GPL-3.0-or-later
"""Run against an older release ZIP or extracted directory using an isolated HOME.

Usage: python3 tests/install.py PREVIOUS_RELEASE [PREVIOUS_CONTROLLER]
The optional controller argument exercises a supported R13.4 extension.
"""
from pathlib import Path as P
import os, subprocess as sp, zipfile, sys, tempfile
root=P(__file__).resolve().parents[1]
source=P(sys.argv[1])
def previous(name):
    if source.is_dir():return (source/name).read_bytes()
    with zipfile.ZipFile(source) as base:
        prefixes={s.rsplit('/',1)[0] for s in base.namelist() if s.endswith('/VERSION')}
        assert len(prefixes)==1
        return base.read(prefixes.pop()+'/'+name)

with tempfile.TemporaryDirectory() as temp:
    home=P(temp)
    env=dict(os.environ, HOME=temp,XDG_DATA_HOME=temp+'/.local/share',XDG_CONFIG_HOME=temp+'/.config',
             XDG_STATE_HOME=temp+'/.local/state',XDG_CACHE_HOME=temp+'/.cache')
    native=home/'.local/share/PengVIn/native-r3'
    monitor=native.parent/'mods/HardwareMonitor/HardwareMonitor.so'
    dest=native/'pv-r4.py'
    ver={'v1.1.2-rc1':'13.2','v1.1.2':'13.2','v1.1.3':'13.3','v1.1.4':'13.4'}[previous('VERSION').decode().strip()]
    old=native/('x71qn-r'+ver)
    new=native/'x71qn-r13.5'
    old.mkdir(parents=True)
    monitor.parent.mkdir(parents=True)
    for name in ['launch.sh','launch-r4.sh']:(native/name).write_text('#!/bin/false')
    original={}
    for target,name in [(monitor,'HardwareMonitor/HardwareMonitor.so'),(dest,'pv-r4.py'),
                        (old/'libX71QN.so','libX71QN.so'),(old/'X71QN.json','X71QN.json')]:
        original[target]=previous(name)
    if len(sys.argv)>2:
        assert ver=='13.4'
        original[dest]=P(sys.argv[2]).read_bytes()
    original[native/'hdr-r13.profile']=b'old configuration'
    original[native/'record-r13.profile']=b'old recording settings'
    original[monitor.parent/'mod.toml']=b'enabled = true\n'
    for target,data in original.items():target.write_bytes(data)
    def call(script,*args,ok=True):
        r=sp.run(['/usr/bin/bash',str(root/script),*args],cwd=home,env=env,text=True,
                 stdout=sp.PIPE,stderr=sp.STDOUT,timeout=80)
        assert (r.returncode==0)==ok,r.stdout
        return r.stdout
    def backups():
        return [p.with_name(p.name+'.pre-r13.5') for p in (monitor,dest)]
    for target in (monitor,dest):
        target.write_bytes(b'locally modified')
        call('Install.sh','--bundled',ok=False)
        assert target.read_bytes()==b'locally modified' and not new.exists()
        assert not any(p.exists() for p in backups())
        target.write_bytes(original[target])
    for i in range(2):
        call('Install.sh','--bundled')
        for f in ('pv-preview','libX71QN.so','X71QN.json','scene_probe.py','recorder.py'):
            assert (new/f).read_bytes()==(root/f).read_bytes(),f
        assert os.access(new/'pv-preview',os.X_OK)
        if len(sys.argv)>2:
            installed=dest.read_bytes()
            assert b'x71qn-r13.5' in installed and b'x71qn-r13.4' not in installed
            assert installed.count(b'def av_collect(')==1
        else:assert dest.read_bytes()==(root/'pv-r4.py').read_bytes()
        assert monitor.read_bytes()==(root/'HardwareMonitor/HardwareMonitor.so').read_bytes()
        for p,data in original.items():
            if p not in (monitor,dest):assert p.read_bytes()==data
        for backup,target in zip(backups(),[monitor,dest]):
            if original[target]!=target.read_bytes():assert backup.read_bytes()==original[target]
        touched={p:p.stat().st_mtime_ns for p in [dest,monitor,*new.iterdir()]}
        if i:assert touched==stamps
        stamps=touched
    assert 'fallback' in call('Check.sh','--scene',ok=False)
    call('Check.sh','--preview')
    call('Check.sh','--shm')
    assert (home/'.config/PengVIn/preview-shm').exists()
    call('Check.sh','--auto')
    assert not (home/'.config/PengVIn/preview-shm').exists()
    probe=new/'scene_probe.py'
    probe.write_bytes(b'local edit')
    call('Install.sh','--restore',ok=False)
    assert probe.read_bytes()==b'local edit' and (new/'libX71QN.so').exists()
    probe.write_bytes((root/probe.name).read_bytes())
    for _ in range(2):
        call('Install.sh','--restore')
        assert not new.exists() and not any(p.exists() for p in backups())
        for target,data in original.items():assert target.read_bytes()==data
    print(f'PASS: R{ver} upgrade, local edit protection, repeat install, transport mode and exact rollback')

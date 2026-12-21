# SPDX-License-Identifier: GPL-3.0-or-later
"""Simulate an existing R13.2 installation in an empty, disposable home."""
from pathlib import Path as P
import os, subprocess as sp, zipfile, sys, tempfile
root=P(__file__).resolve().parents[1]
with tempfile.TemporaryDirectory() as temp, zipfile.ZipFile(sys.argv[1]) as base:
    home=P(temp)
    env=dict(os.environ, HOME=temp,XDG_DATA_HOME=temp+'/.local/share',XDG_CONFIG_HOME=temp+'/.config')
    native=home/'.local/share/PengVIn/native-r3'
    monitor=native.parent/'mods/HardwareMonitor/HardwareMonitor.so'
    old=native/'x71qn-r13.2'
    new=native/'x71qn-r13.3'
    old.mkdir(parents=True)
    monitor.parent.mkdir(parents=True)
    for name in ['launch.sh','launch-r4.sh']:(native/name).write_text('#!/bin/false')
    original={}
    for target,source in [(monitor,'HardwareMonitor/HardwareMonitor.so'),(native/'pv-r4.py','pv-r4.py'),(old/'libX71QN.so','libX71QN.so'),(old/'X71QN.json','X71QN.json')]:
        original[target]=base.read('PV-X71QN-R13.2/'+source)
        target.write_bytes(original[target])
    profile=native/'hdr-r13.profile'
    profile.write_bytes(b'old configuration')
    def call(script,*args,ok=True):
        r=sp.run(['/usr/bin/bash',str(root/script),*args],env=env,text=True,stdout=sp.PIPE,stderr=sp.STDOUT,timeout=60)
        assert (r.returncode==0)==ok,r.stdout
    monitor.write_bytes(b'locally modified')
    call('Install.sh','--bundled',ok=False)
    assert monitor.read_bytes()==b'locally modified' and not new.exists()
    monitor.write_bytes(original[monitor])
    for _ in range(2):
        call('Install.sh','--bundled')
        assert (new/'pv-preview').read_bytes()==(root/'pv-preview').read_bytes()
        assert os.access(new/'pv-preview',os.X_OK)
        assert (native/'pv-r4.py').read_bytes()==(root/'pv-r4.py').read_bytes()
        assert monitor.read_bytes()==(root/'HardwareMonitor/HardwareMonitor.so').read_bytes()
        assert profile.read_bytes()==b'old configuration'
    call('Check.sh','--preview')
    call('Check.sh','--shm')
    assert (home/'.config/PengVIn/preview-shm').exists()
    call('Check.sh','--auto')
    assert not (home/'.config/PengVIn/preview-shm').exists()
    call('Install.sh','--restore')
    assert not new.exists()
    for target,data in original.items():assert target.read_bytes()==data
    assert profile.read_bytes()==b'old configuration'
    print('PASS: R13.2 upgrade, local edit protection, repeat install, transport mode and exact rollback')

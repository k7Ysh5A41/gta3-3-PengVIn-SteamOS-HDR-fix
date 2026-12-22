#!/usr/bin/python3
"""Offline regression tests using only synthetic ELF data and local shader sources."""
from pathlib import Path
import importlib.util as iu
import os, subprocess, sys, struct, tempfile, unittest
from unittest.mock import patch
root=Path(__file__).resolve().parents[1]
def load(name):
    spec=iu.spec_from_file_location('m',root/name)
    m=iu.module_from_spec(spec);spec.loader.exec_module(m);return m
scan=load('scene_probe.py');pv=load('pv-r4.py')
files={k:(root/'testdata'/(v+'.spv')).read_bytes() for k,v in scan.NAMES.items()}
def pseudo_image(shaders):
    blob=b''.join(shaders)
    f=bytearray(304+len(blob)); f[:6]=b'\x7fELF\x02\x01'
    struct.pack_into('<H',f,18,62)
    struct.pack_into('<Q',f,40,64)
    struct.pack_into('<HHH',f,58,64,3,1)
    struct.pack_into('<QQ',f,128+24,256,24)
    struct.pack_into('<IIQQQQ',f,192,1,1,2,0,304,len(blob))
    f[256:265]=b'\0.rodata\0'
    f[304:]=blob
    return f
class Scanner(unittest.TestCase):
    def test_originals(self):
        found,n=scan.inspect(pseudo_image(files.values()))
        self.assertEqual(n,8)
        self.assertEqual(set(found),set(files))
        for k,(length,digest) in found.items():self.assertIn('{%d,0x%016xULL,%d}'%(length,digest,k),(root/'src/modern_ids.h').read_text())
    def test_nonmatching(self):
        for f in (root/'testdata').glob('graded-*.spv'):
            blob=f.read_bytes();self.assertIsNone(scan.identify(blob,0,len(blob)))
        changed=files[102].replace(struct.pack('<I',1011862956),b'\0'*4)
        self.assertIsNone(scan.identify(changed,0,len(changed)))
    def test_unknown_ambiguous(self):
        alternate=bytearray(files[102]);struct.pack_into('<I',alternate,8,0x8000b)
        found,n=scan.inspect(pseudo_image([*files.values(),alternate]))
        self.assertEqual(n,9);self.assertNotIn(102,found)
        found,n=scan.inspect(pseudo_image([files[-2],*files.values()]))
        self.assertEqual(n,9);self.assertIn(-2,found)
    def test_cross_compiler(self):
        # Simulate glslang generator word and OpName debug decoration.
        generated=[]
        for k,v in files.items():
            data=bytearray(v);struct.pack_into('<I',data,8,0x8000b)
            pos=data.index(struct.pack('<I',0x20013))
            data[pos:pos]=struct.pack('<IIII',0x40005,4,0x6e69616d,0)
            generated.append(data)
        self.assertEqual(set(scan.inspect(pseudo_image(generated))[0]),set(files))
    def test_sectionless(self):
        f=pseudo_image(files.values())
        struct.pack_into('<Q',f,32,64)
        struct.pack_into('<HH',f,54,56,1)
        struct.pack_into('<IIQQQQQQ',f,64,1,5,304,0,0,len(f)-304,len(f)-304,1)
        struct.pack_into('<Q',f,192+8,0x32)
        self.assertEqual(len(scan.inspect(f)[0]),8)
        self.assertEqual(scan.inspect(f)[1],8)
        struct.pack_into('<HH',f,58,0,0)
        self.assertEqual(len(scan.inspect(f)[0]),8)
        struct.pack_into('<I',f,68,6)
        self.assertEqual(scan.inspect(f)[1],0)
    def test_rust_merge_strings(self):
        f=pseudo_image(files.values())
        struct.pack_into('<Q',f,192+8,0x32)
        self.assertEqual(scan.inspect(f)[1],8)
        struct.pack_into('<Q',f,192+8,3)
        self.assertEqual(scan.inspect(f)[1],0)
    def test_generator_zero_and_spv16(self):
        alternate=[]
        for data in files.values():
            alternate.append(data[:4]+struct.pack('<II',0x10600,0)+data[12:])
        self.assertEqual(set(scan.inspect(pseudo_image(alternate))[0]),set(files))
    def test_broken(self):
        for data in [b'', b'bad',pseudo_image([scan.MAGIC+b'\0'*24]),pseudo_image([files[-2][:100]])]:
            self.assertEqual(scan.inspect(data)[0],{})
    def test_steam(self):
        with tempfile.TemporaryDirectory() as d:
            home=Path(d)
            folder=home/'.local/share/PengVIn'
            core=folder/'versions'/('7202b57c98f8-0576a887')/'pengvin'
            core.parent.mkdir(parents=True);(folder/'current').symlink_to(core.parent)
            core.write_bytes(pseudo_image(files.values()));core.chmod(0o755)
            with core.open('r+b') as f:f.truncate(316047504)
            channel=core.with_name('channel')
            channel.write_text('unstable '+scan.COMMIT+'\n')
            status=home/'status';status.mkdir()
            logs=[]
            with patch.multiple(pv,home=home,layer_dir=root,note=logs.append):
                pv.scene_probe(status)
                self.assertIn('unique=quad,unchanged,plane1,plane2,plane3,plane4,plane5,plane-1',logs[0])
                table=(status/'scene-map').read_text().splitlines()
                self.assertEqual(len(table),9)
                self.assertEqual(table[0],'X71SCENE1 %s %s 8'%(core.stat().st_dev,core.stat().st_ino))
                (status/'scene-map').unlink()
                channel.write_text('unstable '+('0'*40)+'\n')
                pv.scene_probe(status);self.assertFalse((status/'scene-map').exists())
                self.assertIn('unverified channel',logs[-2])
if __name__=='__main__':unittest.main()

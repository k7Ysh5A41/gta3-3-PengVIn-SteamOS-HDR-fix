"""Rebuild the R13 installer checksums or verify the release against this tree."""
import hashlib, os, re, sys, zipfile
from pathlib import Path as P
os.chdir(P(__file__).resolve().parent)
prefix='PV-X71QN-R13.5/'
archive=P('dist/PV-X71QN-R13.5.zip')
sums=archive.parent/'SHA256SUMS'
installer=P('Install.sh')
runtime=['pv-shot','libjpegxr.so.0','libjxrglue.so.0','media/ffmpeg','media/ffprobe','libX71QN.so','X71QN.json','HardwareMonitor/HardwareMonitor.so','pv-r4.py','recorder.py','pv-preview','scene_probe.py']
source=['Update.sh','media/ffmpeg_7.1.6.orig.tar.xz','media/COPYING.LGPLv2.1','media/NOTICE.txt','media/build.sh','LICENSE','README.md','RELEASE.md','Check.sh','VERSION','Launch.sh','Install.sh','HardwareMonitor/mod.toml','package.py','build_shaders.py']
source+=sorted(str(p) for d in ('src','tests') for p in P(d).iterdir()
               if p.is_file() and p.name!='masks.h' and p.suffix in {'.py','.sh','.frag','.h','.comp','.rs','.cpp','.inc','.c','.txt','.glsl','.vert'})
source+=sorted(str(p) for p in P('headers').rglob('*') if p.is_file() and p.suffix in ('.h','.txt','.md'))
source+=sorted(str(p) for p in P('testdata').glob('*.spv'))
old={'pv-r4.py': ('9b1a44fc2f66651e15f1b44670039a5595c246e1fdb230f955f4be37d7352ed3','3a52fb7af31c0c4edaf4a438ba7a2788a1f17e5b9958d32e98a534aa117e0c60', 'e8e18b3d694a5a505eca7f94d6296bbd3a19b69b526058cabc0457ce5809a5c8', '8965a091133a1143aa19a0c320df14ebda0af77e61ed8901a595295c8a219e9c'), 'HardwareMonitor/HardwareMonitor.so': ('454a55ea163d9e2a3bf219c0736549f4c0e096b3c4e6d166b158d0bfe627fc5e', '67467149025643ad8a83bfa071c2f38aaf5e632d42e5e19c6f09e213cb2883a9', 'e5c90fb20a968201296126326b5533ad06fc4aef1797964bca3410b9fce4b448')}
old['pv-r4.py']+=('18272f8d824390284f493756855e16ac2302efbbb4626c6b6cbf3c8c6d8fb110',)
old['HardwareMonitor/HardwareMonitor.so']+=('b2076e05df8898f7f3e69157ded63afbccd809e0716ce3eddd0e79283e65857f',)
old['pv-r4.py']+=('9a4ba1bc9c9da5a877eb4476c9204dc8600685ac494c6fe611a02a10ecd96633',)
old['HardwareMonitor/HardwareMonitor.so']+=('8b1426651a3a50cd7e3fa1d915a955a86d1ec2566eb051715c76e7e05f083b56',)
old['pv-r4.py']+=('771694c492a63ff29ac9af6f811c542c2023f787ff731153a22c58e685093809',
                  '0fa76e2df652b3e8ea051f4c860e61ae3f08040eb9a9811a0f26a03d2110305a',
                  '71ff4885ab8cc823a1780afdbae638e5e81c939cba21918271af3ad04f39da50')
old['HardwareMonitor/HardwareMonitor.so']+=('5acffe01ff6146398e5cd6b427d93b9f8b805bbebd8d521e11cbf3ee24699f91',)
def sha(data):return hashlib.sha256(data).hexdigest()
def table(data):
 targets=["folder/'pv-shot'","folder/'libjpegxr.so.0'","folder/'libjxrglue.so.0'","folder/'ffmpeg'","folder/'ffprobe'","folder/'libX71QN.so'","folder/'X71QN.json'","m/'HardwareMonitor.so'","dest","folder/'recorder.py'","folder/'pv-preview'","folder/'scene_probe.py'"]
 return 'items=[\n'+''.join(f" ({target},'{name}',{mode},{old.get(name)!r},'{sha(data(name))}'),\n" for target,name,mode in zip(targets,runtime,[0o700,0o600,0o600,'0o700','0o700','0o700','0o600','0o700','0o700','0o600','0o700','0o600'],strict=True))+']'
def sums_text():return sha(archive.read_bytes())+'  '+str(archive)+'\n'
if sys.argv[1:]==['--build']:
 archive.parent.mkdir(exist_ok=True)
 installer.write_text(re.sub(r'items=\[\n.*?\n\]',table(lambda n:P(n).read_bytes()),installer.read_text(),flags=re.S))
 # Fixed metadata and stored entries for the same SHA across Python/zlib versions.
 with zipfile.ZipFile(archive,'w') as z:
  for name in runtime+source+['src/masks.h']:
   info=zipfile.ZipInfo(prefix+name,(2026,12,22,0,0,0))
   info.create_system=3
   info.external_attr=(0o100755 if name.endswith('.sh') or name in ('media/ffmpeg','media/ffprobe','pv-preview','pv-shot') else 0o100644)<<16
   z.writestr(info,P(name).read_bytes())
 sums.write_text(sums_text())
elif sys.argv[1:]!=['--verify']:sys.exit('Use --build or --verify')
with zipfile.ZipFile(archive) as z:
 assert sorted(z.namelist())==sorted(prefix+n for n in runtime+source+['src/masks.h'])
 assert sums.read_text()==sums_text()
 for name in source+runtime+['src/masks.h']:
  assert z.read(prefix+name)==P(name).read_bytes(),name
 assert table(lambda name:z.read(prefix+name)) in installer.read_text()
 print('Verified',sums_text())

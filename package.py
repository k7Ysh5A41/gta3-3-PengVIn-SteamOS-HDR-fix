"""Rebuild the R13 installer checksums or verify the release against this tree."""
import hashlib, os, re, sys, zipfile
from pathlib import Path as P
os.chdir(P(__file__).resolve().parent)
prefix='PV-X71QN-R13.3/'
archive=P('dist/PV-X71QN-R13.3.zip')
sums=archive.parent/'SHA256SUMS'
installer=P('Install.sh')
runtime=['pv-shot','libjpegxr.so.0','libjxrglue.so.0','media/ffmpeg','media/ffprobe','libX71QN.so','X71QN.json','HardwareMonitor/HardwareMonitor.so','pv-r4.py','recorder.py','pv-preview']
source=['media/ffmpeg_7.1.6.orig.tar.xz','media/COPYING.LGPLv2.1','media/NOTICE.txt','media/build.sh','LICENSE','README.md','RELEASE.md','Check.sh','VERSION','Launch.sh','Install.sh','HardwareMonitor/mod.toml','package.py']
source+=sorted(str(p) for d in ('src','tests') for p in P(d).iterdir() if p.is_file() and p.name not in ('p010.h','p010.spv','variants.h','masks.h','matrix.h','matrix.spv','mirror.h','mirror.spv') and p.suffix in {'.py','.sh','.frag','.h','.comp','.rs','.cpp','.inc','.c','.txt'})
old={'pv-r4.py': ('9b1a44fc2f66651e15f1b44670039a5595c246e1fdb230f955f4be37d7352ed3','3a52fb7af31c0c4edaf4a438ba7a2788a1f17e5b9958d32e98a534aa117e0c60', 'e8e18b3d694a5a505eca7f94d6296bbd3a19b69b526058cabc0457ce5809a5c8', '8965a091133a1143aa19a0c320df14ebda0af77e61ed8901a595295c8a219e9c'), 'HardwareMonitor/HardwareMonitor.so': ('454a55ea163d9e2a3bf219c0736549f4c0e096b3c4e6d166b158d0bfe627fc5e', '67467149025643ad8a83bfa071c2f38aaf5e632d42e5e19c6f09e213cb2883a9', 'e5c90fb20a968201296126326b5533ad06fc4aef1797964bca3410b9fce4b448')}
old['pv-r4.py']+=('18272f8d824390284f493756855e16ac2302efbbb4626c6b6cbf3c8c6d8fb110',)
old['HardwareMonitor/HardwareMonitor.so']+=('b2076e05df8898f7f3e69157ded63afbccd809e0716ce3eddd0e79283e65857f',)
def sha(data):return hashlib.sha256(data).hexdigest()
def table(data):
 targets=["folder/'pv-shot'","folder/'libjpegxr.so.0'","folder/'libjxrglue.so.0'","folder/'ffmpeg'","folder/'ffprobe'","folder/'libX71QN.so'","folder/'X71QN.json'","m/'HardwareMonitor.so'","dest","folder/'recorder.py'","folder/'pv-preview'"]
 return 'items=[\n'+''.join(f" ({target},'{name}',{mode},{old.get(name)!r},'{sha(data(name))}'),\n" for target,name,mode in zip(targets,runtime,[0o700,0o600,0o600,'0o700','0o700','0o700','0o600','0o700','0o700','0o600','0o700']))+']'
def sums_text():return sha(archive.read_bytes())+'  '+str(archive)+'\n'
if sys.argv[1:]==['--build']:
 archive.parent.mkdir(exist_ok=True)
 installer.write_text(re.sub(r'items=\[\n.*?\n\]',table(lambda n:P(n).read_bytes()),installer.read_text(),flags=re.S))
 # Fixed metadata and stored entries for the same SHA across Python/zlib versions.
 with zipfile.ZipFile(archive,'w') as z:
  for name in runtime+source+['src/masks.h']:
   info=zipfile.ZipInfo(prefix+name,(2026,12,21,0,0,0))
   info.create_system=3
   info.external_attr=(0o100755 if name.endswith('.sh') or name in ('media/ffmpeg','media/ffprobe','pv-preview','pv-shot') else 0o100644)<<16
   z.writestr(info,P(name).read_bytes())
 sums.write_text(sums_text())
elif sys.argv[1:]!=['--verify']:sys.exit('Use --build or --verify')
with zipfile.ZipFile(archive) as z:
 assert sorted(z.namelist())==sorted(prefix+n for n in runtime+source+['src/masks.h'])
 assert sums.read_text()==sums_text()
 for name in source+['X71QN.json','pv-r4.py','recorder.py']:
  assert z.read(prefix+name)==P(name).read_bytes(),name
 assert table(lambda name:z.read(prefix+name)) in installer.read_text()
 print('Verified',sums_text())

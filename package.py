"""Rebuild the R12 installer checksums or verify the release against this tree."""
import hashlib, os, re, sys, zipfile
from pathlib import Path as P
os.chdir(P(__file__).resolve().parent)
prefix='PV-X71QN-R12/'
archive=P('dist/PV-X71QN-R12.zip')
sums=archive.parent/'SHA256SUMS'
installer=P('Install.sh')
runtime=['libX71QN.so','X71QN.json','HardwareMonitor/HardwareMonitor.so','pv-r4.py']
source=['LICENSE','README.md','RELEASE.md','VERSION','Launch.sh','Install.sh','HardwareMonitor/mod.toml','package.py']
source+=sorted(str(p) for d in ('src','tests') for p in P(d).iterdir() if p.is_file() and p.name not in ('variants.h','masks.h','matrix.h','matrix.spv') and p.suffix in {'.py','.sh','.frag','.h','.comp','.rs','.cpp','.inc','.c','.txt'})
old={'pv-r4.py':'3a52fb7af31c0c4edaf4a438ba7a2788a1f17e5b9958d32e98a534aa117e0c60',
     'HardwareMonitor/HardwareMonitor.so':'454a55ea163d9e2a3bf219c0736549f4c0e096b3c4e6d166b158d0bfe627fc5e'}
def sha(data):return hashlib.sha256(data).hexdigest()
def table(data):
 targets=["folder/'libX71QN.so'","folder/'X71QN.json'","m/'HardwareMonitor.so'","dest"]
 return 'items=[\n'+''.join(f" ({target},'{name}',{mode},{old.get(name)!r},'{sha(data(name))}'),\n" for target,name,mode in zip(targets,runtime,['0o700','0o600','0o700','0o700']))+']'
def sums_text():return sha(archive.read_bytes())+'  '+str(archive)+'\n'
if sys.argv[1:]==['--build']:
 archive.parent.mkdir(exist_ok=True)
 installer.write_text(re.sub(r'items=\[\n.*?\n\]',table(lambda n:P(n).read_bytes()),installer.read_text(),flags=re.S))
 with zipfile.ZipFile(archive,'w',zipfile.ZIP_DEFLATED,compresslevel=9) as z:
  for name in runtime+source+['src/masks.h']:z.write(name,prefix+name)
 sums.write_text(sums_text())
elif sys.argv[1:]!=['--verify']:sys.exit('Use --build or --verify')
with zipfile.ZipFile(archive) as z:
 assert sorted(z.namelist())==sorted(prefix+n for n in runtime+source+['src/masks.h'])
 assert sums.read_text()==sums_text()
 for name in source+['X71QN.json','pv-r4.py']:
  assert z.read(prefix+name)==P(name).read_bytes(),name
 assert table(lambda name:z.read(prefix+name)) in installer.read_text()
 print('Verified',sums_text())

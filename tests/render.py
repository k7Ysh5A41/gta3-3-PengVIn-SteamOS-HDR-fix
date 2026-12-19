"""Vulkan render/readback tests. Set VK_ICD_FILENAMES to a Lavapipe ICD."""
from pathlib import Path as P
import subprocess as sp, struct, tempfile, os
root=P(__file__).resolve().parents[1]
src=root/'src'
def run(*cmd): sp.run(cmd,check=True)
def pq(x):
 v=(x/10000.)**(2610/16384)
 return ((3424/4096+(2413/128)*v)/(1+(2392/128)*v))**(2523/32)
def render(rgb=(203,203,203),cfg=None,mode=False):
 t=[0,420,350,0,100,100,100,100,100,100,75,0,0,0,0,0,0,100,0,1]
 for i,v in (cfg or {}).items():t[i]=v
 P('tuning').write_bytes(struct.pack('20i',*t))
 proc=sp.run(['./draw']+(['pq'] if mode else []),capture_output=True,check=True,timeout=15,
             input=' '.join(str(pq(x)) for x in rgb),text=True)
 assert not proc.stdout and not proc.stderr,(proc.stdout,proc.stderr)
 if mode:return struct.unpack_from('<I',P('pq.raw').read_bytes())[0]&1023
 data=P('grid.raw').read_bytes()
 return [struct.unpack_from('<4e',data,pos) for pos in (0,32)]
with tempfile.TemporaryDirectory() as tmp:
 os.chdir(tmp)
 P('spv').mkdir()
 run('rustc','--edition=2021',src/'composer.rs','-o','spv/gen')
 sp.run(['./gen'],cwd='spv',check=True,env=dict(os.environ,UI='420'))
 P('X71QN.json').write_bytes((root/'X71QN.json').read_bytes())
 # Offscreen harness has no presentation. Enable only this test layer.
 s=(src/'layer.cpp').read_text().replace(' logline("gpu=', ' d.brightness.store(1);loadTune("tuning",&d.tuning);\n logline("gpu=')
 P('layer.cpp').write_text(s)
 run('g++','-std=c++17','-O2','-DSOFTWARE_TEST','-I'+str(src),'-shared','-fvisibility=hidden','-fPIC','-Wl,-Bsymbolic','layer.cpp','-o','libX71QN.so')
 run('g++','-O2',root/'tests/draw.cpp','-l:libvulkan.so.1','-o','draw')
 os.environ.update(VK_ADD_IMPLICIT_LAYER_PATH=tmp,PV_X71QN_HDR='1',PV_X71_SESSION=tmp)
 for x in [0,1,20,100,203,300,409,420,600,1000,10000]:
  t=350*x/203 if x<=203 else 350+70*min(1,(x-203)/217)
  a=render([x]*3)[0][0]*100
  b=render([x]*3,mode=True)
  assert abs(a-t)<.5 and abs(b-round(pq(t)*1023))<=1,(x,a,b,t)
 print('PASS: 11 R11 neutral levels on PQ and FP16')
 a,b=render()
 c,d=render(cfg={3:210})
 assert a==c and 0.495<d[0]/b[0]<0.505 and d[3]==b[3],(a,b,c,d)
 c,d=render(cfg={2:250})
 assert b==d and abs(c[0]-2.5)<.01
 for mode in range(7):
  c,d=render((370,200,45),{0:mode})
  assert all(0<=v<=4.21 for v in c) and c[3]==1
  assert 0<render((370,200,45),{0:mode},True)<1023
 print('PASS: UI separation and seven curve modes')
 original=render((370,200,45))
 for i,v in enumerate([1,500,300,210,80,80,80,80,80,80,50,100,100,50,4,80,80,50,1,0]):
  rgb=(4,1,.2) if i in (6,11) else (370,200,45)
  base=render(rgb) if i in (6,11) else original
  other=render(rgb,{i:v})
  assert other!=base,(i,base,other)
  assert other[1]==base[1] or i==3
 print('PASS: every control has a measurable effect')

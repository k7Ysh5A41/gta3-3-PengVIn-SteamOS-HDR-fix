# SPDX-License-Identifier: GPL-3.0-or-later
"""Validate the real PNG encoder and GPU mirror readback with an independent Method C reference."""
from pathlib import Path
from PIL import Image
import numpy as np, subprocess, os, sys
root=Path(__file__).resolve().parents[1]
before=Path(sys.argv[1]).resolve()
def pq(x):
    t=(np.asarray(x)/10000)**(2610/16384)
    return np.rint(1023*((3424/4096+2413/128*t)/(1+2392/128*t))**(2523/32)).astype(np.uint32)
t=(np.arange(1024)/1023)**(32/2523)
nits=10000*(np.maximum(0,t-3424/4096)/(2413/128-2392/128*t))**(16384/2610)
rgb=np.array([[1.6604910021,-.5876411388,-.0728498633],[-.1245504745,1.1328998971,-.0083494226],[-.0181507634,-.100578898,1.1187296614]])
xyz=np.array([[.637,.1446,.1689],[.2627,.678,.0593],[0,.0281,1.061]])
panel=np.array([[.73981777,.21283689,.04734534],[.02907377,.96405977,.00686646],[.00306529,.04218928,.95474542]])
A=.7*np.eye(3)+.1
def ref(x):
    # Explicit XYZ, preserve chromaticity. Independently solve for the shoulder.
    cross=x@A.T
    triplet=cross@xyz.T
    Y=triplet[...,1:2]
    knee=58.5/.26
    target=100*.96**2.4
    lo,hi=.0001,.9999
    for _ in range(48):
        k=(lo+hi)*.5
        def f(y):
            return 58.5+58.5*(1-k)*np.log(np.maximum(y/knee-k,.0001)/(1-k))
        if f(max(203,knee+.0001))>target:lo=k
        else:hi=k
    newY=np.where(Y<knee,.26*Y,f(Y))
    out=triplet*(newY/np.maximum(Y,1e-12))@np.linalg.inv(xyz).T@np.linalg.inv(A).T@rgb.T/100
    lin=out.clip(0,1)
    return np.rint(255*np.where(lin<=.0031308,12.92*lin,1.055*lin**(1/2.4)-.055)).astype('i2')
def pack(c):
    return (0xc0000000 | c[...,0] | (c[...,1]<<10) | (c[...,2]<<20)).astype('<u4')
def run(*args):
    subprocess.run([str(x) for x in args],check=True,timeout=45)
def diff(name,a,b,maxerr=1):
    d=np.abs(a.astype('i2')-b.astype('i2'))
    print(name,'max',d.max(),'mean',round(float(d.mean()),6),flush=True)
    assert d.max()<=maxerr
def shoot(exe,name,arr,bgr=0):
    h,w=arr.shape[:2]
    pack(arr[...,::-1] if bgr else arr).tofile('shot.raw')
    run(exe,w,h,bgr,'shot.raw',name+'.jxr',name+'.png')
    pic=Image.open(name+'.png')
    assert pic.info['srgb']==0 and pic.size==(w,h)
    return np.array(pic,dtype='i2')
def frame(k):
    b=np.fromfile('frame%d.bgra'%k,dtype=np.uint8).reshape(1080,1920,4)
    assert np.all(b[...,3]==255)
    return b[...,2::-1]
# Use all 1024 PQ codes and samples through highlights, neutrals, primary colours and skin.
rng=np.random.default_rng(414)
a=rng.integers(0,697,size=(128,1920,3),dtype=np.uint32)
a[0,:1024]=np.arange(1024)[:,None]
a[1,:9]=pq(np.array([0,20,100,203,225,350,409,420,1000])[:,None])
a[2,:7]=pq(np.array([[280,129,88],[176,79,47],[82,150,390],[410,2,0],[0,410,0],[0,0,410],[2,1,7]]))
orig=shoot(before/'pv-shot','base',a)
png=shoot(root/'pv-shot','new',a)
diff('PNG/full XYZ',png,ref(nits[a]))
assert (np.diff(png[0,:1024,0])>=0).all()
print('gray before/after',orig[1,:9,0],png[1,:9,0])
assert Path('base.jxr').read_bytes()==Path('new.jxr').read_bytes()
diff('PNG/BGR',png,shoot(root/'pv-shot','bgr',a,1),0)
print('PASS JXR byte identity')
pack(np.resize(a,(1080,1920,3))).tofile('input.bin')
run('./preview',1920,1080,'input.bin')
diff('Vulkan/PNG',frame(0)[:128],png)
diff('Vulkan/BGR',frame(0),frame(1),0)
diff('Vulkan panel inverse/full XYZ',frame(2)[:128],ref(nits[a]@panel.T))
diff('Vulkan panel/BGR',frame(2),frame(3),0)
# Native 1440p input, including a high contrast pattern that differentiates PQ from linear filtering.
test=np.resize(a,(1440,2560,3))
test[0:32,::2]=pq(420);test[0:32,1::2]=0
pack(test).tofile('input.bin')
run('./preview',2560,1440,'input.bin')
X,Y=np.meshgrid(np.arange(1920),np.arange(80))
x,y=(X+.5)*4/3-.5,(Y+.5)*4/3-.5
u,v=x.astype(int),y.astype(int)
fx,fy=(x-u)[...,None],(y-v)[...,None]
lin=sum(nits[test[v+j,u+i]]*(fx if i else 1-fx)*(fy if j else 1-fy) for i in (0,1) for j in (0,1))
diff('1440 to 1080 pre-matrix',frame(0)[:80],ref(lin))
diff('1440 to 1080 post-matrix',frame(2)[:80],ref(lin@panel.T))
print('PASS SDR tests')

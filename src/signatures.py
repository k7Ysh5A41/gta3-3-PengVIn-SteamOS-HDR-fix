# Compare against fragments generated from the corresponding PV compositor source.
from pathlib import Path
import sys,struct
folder=Path(sys.argv[1])
for name,k in [('vert',-1),('plain',1)]+[('grid'+str(i),i+2) for i in range(9)]+[(name+str(i),base+i) for name,base in [("ui",11),("srgb",20)] for i in range(9)]:
 b=(folder/(name+'.spv')).read_bytes()
 w=struct.unpack('<%dI'%(len(b)//4),b)
 h=14695981039346656037
 for i,x in enumerate(w):
  if k>=2 and i in (412,416):continue
  h=((h^x)*1099511628211)&((1<<64)-1)
 print(' {%d,0x%016xULL,%d}, // %s'%(len(w),h,k,name))

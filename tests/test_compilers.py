#!/usr/bin/env python3
"""Optional live matcher tests using local shaderc on the upstream GLSL."""
from pathlib import Path
import subprocess, sys, tempfile
sys.path.insert(0, str(Path(__file__).resolve().parents[1]))
import build_shaders as b
def test(exe):
    with tempfile.TemporaryDirectory() as td:
        groups=[]
        for opt in (0,1,2):
            b.setopt(b.options,opt)
            b.work=Path(td)/str(opt);b.work.mkdir()
            groups.append(str(b.work))
            b.spv('quad',(b.src/'quad.vert').read_text())
            (b.work/'quad.spv').rename(b.work/'-2.spv')
            b.spv('101',(b.src/'pixel.frag').read_text())
            for code,taps in enumerate((1,2,3,4,5,-1,0),102):
                b.spv(str(code if taps else 0),(b.src/'plane.frag').read_text(),'#define TAPS '+str(taps))
        subprocess.run([exe,*groups],check=True)
if __name__=='__main__':test(sys.argv[1])

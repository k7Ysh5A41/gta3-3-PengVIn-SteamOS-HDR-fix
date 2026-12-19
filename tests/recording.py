"""Offline FFmpeg test. Does not access audio devices, a game or the GPU."""
import tempfile, subprocess as sp, sys, time, threading
from pathlib import Path
sys.path.insert(0,str(Path(__file__).resolve().parents[1]))
import recorder as rec

def test(folder):
    rec.config=folder/'output.txt'
    rec.config.write_text(str(folder))
    rec.rendernode=lambda:'mock'
    rec.monitor=lambda:'test-tone'
    real_command=rec.encode
    def synthetic(*args):
        cmd=real_command(*args)
        # Test the same timing, FIFO, flags, muxer and lifecycle with a sine
        # source and a software encoder. Never ship this as a fallback.
        i=cmd.index('-vaapi_device')
        del cmd[i:i+2]
        assert cmd[cmd.index('-c:v')+1]=='hevc_vaapi'
        assert cmd[cmd.index('-b:v')+1]=='150M'
        i=cmd.index('pulse');j=cmd.index('test-tone')
        cmd[i-1:j+1]=['-re','-f','lavfi','-i','sine=frequency=440:sample_rate=48000']
        i=cmd.index('-vf');j=cmd.index('-color_range',i)
        cmd[i:j]=['-vf','format=yuv420p10le','-c:v','libx265','-preset','ultrafast','-x265-params',
                  'pools=2:frame-threads=1:log-level=error','-threads','2']
        return cmd
    rec.encode=synthetic
    s=rec.Session(folder)
    def source():
        rec.publish(folder/'rec-source',1920,1080,time.monotonic_ns())
    def request(seq,key):
        rec.publish(folder/'rec-request',seq,key,0,30,150,0,1)
        s.tick()
    request(1,6)
    assert s.state==5 and not s.proc
    (folder/'panel-ok').touch()
    source();request(2,6)
    assert s.proc
    orig=s.proc.pid
    request(3,6)
    assert s.proc.pid==orig
    def frames():
        gray=bytes([0,106])*1920*1080+bytes([0,128])*1920*540
        with s.pipe.open('wb') as f:
            epoch=time.monotonic()
            for i in range(45):
                source()
                rec.publish(folder/'rec-stats',s.id,i+1,0,1)
                f.write(gray)
                time.sleep(max(0,epoch+(i+1)/30-time.monotonic()))
    t=threading.Thread(target=frames,daemon=True);t.start()
    try:
        while t.is_alive():
            s.tick();time.sleep(.02)
        request(4,7)
        rec.publish(folder/'rec-stats',s.id,45,0,2)
        while s.proc:
            s.tick();time.sleep(.05)
        assert s.state==4 and s.target.is_file()
        assert rec.verify(s.target,1920,1080,True)
        assert not (folder/'rec-active').exists()
        print('PASS: repeat start, stop, HEVC Main10 BT.2020 PQ, stereo AAC and finalization')
    finally:
        s.cleanup()
        if s.proc:s.proc.kill();s.proc.wait()

if __name__=='__main__':
    with tempfile.TemporaryDirectory() as d:test(Path(d))

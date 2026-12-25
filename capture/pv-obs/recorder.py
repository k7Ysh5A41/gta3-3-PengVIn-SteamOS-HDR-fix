#!/usr/bin/env python3
# SPDX-License-Identifier: GPL-3.0-or-later
"""Companion for the R13 Vulkan layer. Runs outside the game process."""
from pathlib import Path
import os,sys,subprocess as sp,time,shutil,signal,secrets,datetime,json,tempfile
home=Path.home()
config=home/'.config/PengVIn/recording-r13.txt'
logfile=home/'PV-Recording.log'
sizes=((1920,1080),(2560,1440),(3840,2160))
reserve=2*1024**3
def ints(path):
    try:return [int(i) for i in path.read_text().split()]
    except (OSError,ValueError):return []
def publish(path,*values):
    tmp=path.with_suffix('.new')
    tmp.write_text(' '.join(map(str,values))+'\n')
    tmp.replace(path)
def destination():
    if config.is_file():
        path=Path(config.read_text().strip()).expanduser()
        if not path.is_absolute():raise ValueError('录制目录应为绝对路径')
        if not path.is_dir():raise OSError('自定义目录不存在或磁盘尚未挂载')
        return path
    dest=home/'Videos/PengVIn'
    dest.mkdir(mode=0o700,parents=True,exist_ok=True)
    return dest
def external(name):
    return next((str(p) for p in (home/'.local/bin'/name,Path('/usr/bin')/name) if p.is_file() and os.access(p,os.X_OK)),None)
def tool(name):
    if name in ('ffmpeg','ffprobe'):
        folder=Path(__file__).resolve().parent
        candidate=folder/name
        if candidate.is_file() and os.access(candidate,os.X_OK):return str(candidate)
        # The standalone package keeps the extras under media/.
        if (folder/'media').is_dir() and not external_ready():
            candidate=folder/'media'/name
            if candidate.is_file() and os.access(candidate,os.X_OK):return str(candidate)
    return external(name)
def external_ready():
    ff=external('ffmpeg')
    probe=external('ffprobe')
    if not (ff and probe):return False
    try:
        for option,expected in (
            ('-encoders',('hevc_vaapi',' aac ')),('-devices',('pulse','lavfi')),
            ('-filters',(' hwupload ',' aresample ')),('-bsfs',('hevc_metadata',)),
            ('-muxers',('matroska',)),('-pix_fmts',('p010le',))):
            r=sp.run([ff,'-hide_banner',option],capture_output=True,text=True,timeout=4)
            if r.returncode or not all(k in r.stdout for k in expected):return False
        return sp.run([probe,'-version'],capture_output=True,timeout=3).returncode==0
    except (OSError,sp.SubprocessError,UnicodeError):return False
def rendernode():
    for p in sorted(Path('/sys/class/drm').glob('renderD[0-9]*')):
        try:
            if int((p/'device/vendor').read_text(),16)!=0x1002:continue
            if int((p/'device/device').read_text(),16)!=0x73a5:continue
            dev='/dev/dri/'+p.name
            if os.access(dev,os.R_OK|os.W_OK):return dev
        except (OSError,ValueError):pass
def monitor():
    # Never use Pulse's default input (normally the microphone).
    ctl=tool('pactl')
    if ctl:
        r=sp.run([ctl,'get-default-sink'],capture_output=True,text=True,timeout=3)
        if r.returncode==0 and r.stdout.strip():return r.stdout.strip()+'.monitor'
    return '@DEFAULT_MONITOR@'
def basecmd(ff,device):
    return [ff,'-nostdin','-n','-hide_banner','-loglevel','warning','-vaapi_device',device]
def vaapi(fps,mb):
    rate=str(mb)+'M'
    return ['-vf','format=p010le,hwupload','-c:v','hevc_vaapi','-profile:v','main10','-tier','high',
            '-rc_mode','CBR','-b:v',rate,'-maxrate',rate,'-bufsize',str(mb*2)+'M',
            '-bf','0','-g',str(2*fps),'-async_depth','4']
hdr_bsf='hevc_metadata=colour_primaries=9:transfer_characteristics=16:matrix_coefficients=9:video_full_range_flag=0'
def verify(path,width,height,audio,sdr=False):
    probe=tool('ffprobe')
    if not probe:
        log('ffprobe unavailable, stream tags not verified')
        return True
    try:
        r=sp.run([probe,'-loglevel','error','-show_streams','-of','json',str(path)],capture_output=True,timeout=4)
        streams=json.loads(r.stdout)['streams']
        v=next(s for s in streams if s['codec_type']=='video')
        expected={'width':width,'height':height,'codec_name':'hevc','color_primaries':'bt2020',
                  'color_space':'bt2020nc','color_transfer':'smpte2084'}
        if sdr:expected.update(color_space='bt709',color_transfer='bt709',color_primaries='bt709')
        log('probe',{k:v.get(k) for k in [*expected,'profile','pix_fmt','avg_frame_rate']})
        return (v.get('pix_fmt') in ('yuv420p10le','p010le') and
             all(v.get(k)==val for k,val in expected.items()) and
             (not audio or any(a.get('codec_name')=='aac' for a in streams)))
    except (OSError,ValueError,StopIteration,KeyError,sp.SubprocessError) as e:
        log('probe failed',e)
        return False
def tags(sdr=False):
    if sdr:return ['-color_range','tv','-colorspace','bt709','-color_primaries','bt709','-color_trc','bt709']
    return ['-color_range','tv','-colorspace','bt2020nc','-color_primaries','bt2020','-color_trc','smpte2084']
def choose(path):
    if path=='default':
        config.unlink(missing_ok=True)
    else:
        folder=Path(path).expanduser().resolve(strict=True)
        if not folder.is_dir() or not os.access(folder,os.W_OK):raise OSError('目录不存在或不可写')
        if '\n' in str(folder):raise ValueError('目录不能包含换行符')
        config.parent.mkdir(mode=0o700,parents=True,exist_ok=True)
        publish(config,folder)
    print('录制目录已保存',destination())
def check():
    print('录制位置',destination())
    ff=tool('ffmpeg');dev=rendernode()
    if not ff:print('未找到可执行的 FFmpeg，请先执行 bash Install.sh。');return 1
    print('使用编码器',ff)
    for exe in (ff,tool('ffprobe')):
        if not exe:continue
        info=sp.run([exe,'-version'],capture_output=True,text=True,timeout=5)
        if info.returncode:print('动态库加载失败',info.stderr[:500]);return 1
    if not dev:print('FFmpeg 已就绪。未发现可访问的 RX 6950 XT 渲染节点，请检查显卡与系统驱动。');return 1
    with tempfile.TemporaryDirectory(dir=destination()) as tmp:
        sample=Path(tmp)/'test.mkv'
        out=sp.run(basecmd(ff,dev)+['-f','lavfi','-i','color=size=3840x2160:rate=60,format=p010le',
            '-frames:v','6']+vaapi(60,150)+tags()+[ '-bsf:v',hdr_bsf,str(sample)],capture_output=True,timeout=18)
        if out.returncode==0 and not verify(sample,3840,2160,False):
            print('编码完成，但文件的 10 位 HDR 标记不正确。');return 1
    if out.returncode:
        print(out.stderr.decode(errors='replace')[-500:]);return 1
    print('4K HEVC Main10 硬编初始化正常')
    out=sp.run([ff,'-nostdin','-v','error','-f','pulse','-i',monitor(),'-t','0.12','-c:a','aac','-f','null','-'],
               capture_output=True,timeout=6)
    if out.returncode:print('播放设备回环不可用，可先选无声录制。',out.stderr.decode(errors='replace')[-280:]);return 1
    print('系统声音回环正常。按反斜杠键显示面板，6 开始，7 停止。');return 0
def encode(ff,dev,wh,fps,mb,audio,progress,out,sdr=False):
    w,h=wh
    cmd=basecmd(ff,dev)+['-nostats','-stats_period','0.5','-progress',str(progress),
        '-thread_queue_size','4','-fpsprobesize','0','-probesize','32',
        '-f','rawvideo','-pixel_format','p010le','-video_size',f'{w}x{h}','-framerate',str(fps),*tags(sdr),'-i','pipe:0']
    if audio:
        cmd+=['-thread_queue_size','128','-f','pulse','-fragment_size','3840','-sample_rate','48000',
              '-channels','2','-i',monitor(),'-map','0:v:0','-map','1:a:0',
              '-af','aresample=async=1000:first_pts=0','-ar','48000','-ac','2','-c:a','aac','-b:a','320k','-shortest']
    else:cmd+=['-map','0:v:0','-an']
    return cmd+vaapi(fps,mb)+tags(sdr)+['-bsf:v',('hevc_metadata=colour_primaries=1:transfer_characteristics=1:matrix_coefficients=1:video_full_range_flag=0' if sdr else hdr_bsf),'-r',str(fps),'-fps_mode','cfr','-f','matroska','-cluster_time_limit','1000',str(out)]
def progress_info(path):
    try:
        with path.open('rb') as f:
            f.seek(max(0,os.fstat(f.fileno()).st_size-4096))
            a=dict(s.split('=',1) for s in f.read().decode(errors='ignore').splitlines() if '=' in s)
        return max(0,int(a.get('out_time_us',0)))/1e6,int(a.get('drop_frames',0)),int(a.get('frame',0))
    except (ValueError,OSError):return 0.,0,0
def log(*a):print(datetime.datetime.now().isoformat(timespec='seconds'),*a,flush=True)
class Session:
    def __init__(self,st):
        self.st=st;self.proc=None;self.pipe=None;self.keep=None;self.id=0
        self.state=self.err=self.secs=self.rate=self.lost=0
        self.progress=st/'ff-progress'
        self.last=0;self.lastpub=0;self.source=(0,0);self.stopping=0
        self.out=None;self.target=None;self.fresh=0
    def report(self):
        try:
            root=self.out.parent if self.out else destination()
            free=shutil.disk_usage(root).free
        except (OSError,ValueError):free=-1
        if self.proc and (free<reserve or not self.out.parent.is_dir()):self.stop(8)
        publish(self.st/'rec-status',self.state,int(self.secs),self.rate,self.lost,
                max(-1,free//(1024**3)),*self.source)
    def start(self,opt):
        if self.proc:return
        if len(opt)!=5:return
        res,fps,mb,post,audio=opt
        if res not in range(3) or fps not in (30,60) or not 50<=mb<=300 or post not in (0,1) or audio not in (0,1):return
        self.secs=self.lost=self.rate=self.stopping=self.err=0;self.out=None
        w,h=sizes[res];self.sdr=self.source_sdr;self.verify_params=(w,h,audio,self.sdr)
        if not self.source[0] or self.source[0]*9!=self.source[1]*16 or (not self.sdr and not (self.st/'panel-ok').exists()):self.state=5;return
        ff=tool('ffmpeg');dev=rendernode()
        if not ff:self.state=6;return
        if not dev:self.state=7;return
        try:
            folder=destination()
            if shutil.disk_usage(folder).free<reserve:self.state=8;return
            self.id=secrets.randbelow(2000000000)+1
            label=datetime.datetime.now().strftime('%Y%m%d-%H%M%S-%f')
            name=f'PV-{label}-{w}x{h}-{fps}p-{mb}M-'+('SDR709' if self.sdr else 'display' if post else 'BT2020')
            self.out=folder/(name+'.partial.mkv')
            self.target=folder/(name+'.mkv')
            self.progress.unlink(missing_ok=True)
            cmd=encode(ff,dev,(w,h),fps,mb,audio,self.progress,self.out,self.sdr)
            self.pipe=self.st/f'frames-{self.id}'
            os.mkfifo(self.pipe,0o600)
            rd=os.open(self.pipe,os.O_RDONLY|os.O_NONBLOCK)
            try:
                self.keep=os.open(self.pipe,os.O_WRONLY|os.O_NONBLOCK)
                os.set_blocking(rd,True)
                log('start',self.id,'source',self.source,'command',cmd)
                self.proc=sp.Popen(cmd,stdin=rd,stdout=sp.DEVNULL,stderr=sys.stderr,start_new_session=True)
            finally:os.close(rd)
            self.began=time.monotonic();self.frames=0;self.fresh=self.began
            self.state=1
            publish(self.st/'rec-active',self.id,w,h,fps,post,int(self.sdr))
        except (OSError,ValueError,sp.SubprocessError) as e:
            log('start error',e);self.state=9
            if self.proc:self.stop(9)
            else:self.cleanup()
    def close_fd(self):
        if self.keep is not None:os.close(self.keep);self.keep=None
    def cleanup(self):
        (self.st/'rec-active').unlink(missing_ok=True)
        self.close_fd()
        if self.pipe:self.pipe.unlink(missing_ok=True)
        self.pipe=None
    def stop(self,error=0):
        if not self.proc or self.stopping:return
        self.err=error;self.state=3
        self.stopping=time.monotonic()
        (self.st/'rec-active').unlink(missing_ok=True)
        log('stop requested',self.id,error)
    def finish(self):
        rc=self.proc.returncode
        self.cleanup()
        self.proc=None
        duration,drop,frames=progress_info(self.progress)
        self.secs=duration;self.lost=self.gpulost+drop
        self.state=self.err or 10
        if rc==0 and frames and self.out.is_file() and self.out.stat().st_size>1024:
            size=self.out.stat().st_size
            self.rate=round(size*8/max(duration,.001)/1e5)
            if not verify(self.out,*self.verify_params):
                self.state=13;log('verify failed, kept',self.out);return
            if self.target.exists():self.state=9;return
            try:self.out.rename(self.target)
            except OSError as e:self.state=9;log('kept partial',self.out,e);return
            self.state=self.err or 4
            log('saved',self.target,'seconds',duration,'frames',frames,'missed',self.lost,'bytes',size)
        else:log('encode failed',rc,'frames',frames,'file',self.out)
    def tick(self,closing=False):
        now=time.monotonic()
        src=ints(self.st/'rec-source')
        self.source_sdr=len(src)==4 and src[3]==1
        self.source=tuple(src[:2]) if len(src)==4 and 0<=time.monotonic_ns()-src[2]<3000000000 else (0,0)
        req=ints(self.st/'rec-request')
        if closing:self.stop()
        elif len(req)==7 and req[0]!=self.last:
            self.last=req[0]
            if req[1]==6:self.start(req[2:])
            elif req[1]==7:self.stop()
            self.lastpub=0
        if self.proc:
            stats=ints(self.st/'rec-stats')
            sent=self.gpulost=code=0
            if len(stats)==4 and stats[0]==self.id:_,sent,self.gpulost,code=stats
            if sent>self.frames:self.fresh=now;self.frames=sent
            if self.proc.poll() is not None:self.finish()
            elif self.stopping:
                age=now-self.stopping
                if code in (2,3) or age>1.5:self.close_fd()
                if age>12:self.proc.kill()
                elif age>8:self.proc.terminate()
            elif code in (2,3) or self.source_sdr!=self.sdr or (not self.sdr and not (self.st/'panel-ok').exists()) or now-self.fresh>6:
                self.stop(11)
            elif now-self.lastpub>=.4:
                duration,drop,frames=progress_info(self.progress)
                if frames:self.state=2
                self.secs=duration;self.lost=self.gpulost+drop
                if self.out.exists() and duration>0:self.rate=round(self.out.stat().st_size*8/duration/1e5)
                if now-self.began>12 and not frames:self.stop(10)
        if now-self.lastpub>=.4:self.report();self.lastpub=now
class Snapshot:
    def __init__(self,st):
        self.st=st;self.proc=None;self.until=0
    def tick(self,closing=False):
        ready=self.st/'shot-ready';raw=self.st/'shot.raw'
        status=self.st/'shot-status'
        if self.proc is None:
            if not ready.exists():
                if self.until and time.monotonic()>self.until:
                    self.until=0
                    if ints(status) in ([2],[3]):publish(status,0)
                return
            try:
                w,h,b=ints(ready)
                if w*h>16776960 or b not in (0,1,4,5) or raw.stat().st_size!=4*w*h:raise ValueError('invalid RGB10')
                folder=home/'Pictures/PengVIn'
                folder.mkdir(parents=True,exist_ok=True,mode=0o700)
                if shutil.disk_usage(folder).free<max(256*1024**2,20*w*h):raise OSError('insufficient space')
                label=datetime.datetime.now().strftime('%Y%m%d-%H%M%S-%f')
                name=f'PV-{label}-{w}x{h}'
                self.outputs=[folder/(name+ext) for ext in (('.png',) if b&4 else ('.jxr','.png'))]
                self.tmp=tempfile.TemporaryDirectory(dir=folder)
                self.parts=[Path(self.tmp.name)/p.name for p in self.outputs]
                exe=Path(__file__).resolve().parent/'pv-shot'
                self.proc=sp.Popen(([sys.executable,"-I",__file__,"--png"] if b&4 else [str(exe)])+[str(w),str(h),str(b),str(raw),*map(str,self.parts)],start_new_session=True)
                self.start=time.monotonic()
            except (OSError,ValueError) as e:
                log('snapshot failed',e);self.end(False);return
        if closing or time.monotonic()-self.start>20:
            try:self.proc.wait(timeout=8)
            except sp.TimeoutExpired:self.proc.kill();self.proc.wait()
        if self.proc.poll() is None:return
        try:
            if self.proc.returncode or any(p.stat().st_size<100 for p in self.parts):raise OSError('encoder error')
            if any(p.exists() for p in self.outputs):raise OSError('duplicate name')
            for src,dst in zip(self.parts,self.outputs):src.rename(dst)
            log('snapshot saved',*self.outputs);self.end(True)
        except OSError as e:log('snapshot failed',e);self.end(False)
    def end(self,ok):
        self.proc=None
        if getattr(self,'tmp',None):self.tmp.cleanup();self.tmp=None
        self.until=time.monotonic()+4
        publish(self.st/'shot-status',2 if ok else 3)
        (self.st/'shot-ready').unlink(missing_ok=True)
        (self.st/'shot.raw').unlink(missing_ok=True)

def serve(st):
    snapshots=Snapshot(st)
    parent=os.getppid();s=Session(st)
    quit_now=[False]
    def handler(*args):quit_now[0]=True
    signal.signal(signal.SIGTERM,handler);signal.signal(signal.SIGINT,handler)
    try:
        while st.is_dir():
            closing=quit_now[0] or (st/'rec-quit').exists() or os.getppid()!=parent
            snapshots.tick(closing)
            s.tick(closing)
            if closing and not s.proc:break
            time.sleep(.08)
    finally:
        if s.proc:
            s.cleanup()
            try:s.proc.wait(timeout=4)
            except sp.TimeoutExpired:s.proc.kill();s.proc.wait()
def png(w,h,b,raw,out):
    import zlib,struct
    w,h,b=map(int,(w,h,b))
    pixels=Path(raw).read_bytes()
    if w<=0 or h<=0 or len(pixels)!=4*w*h or b not in (4,5):raise ValueError()
    def chunk(tag,body):
        return struct.pack('>I',len(body))+tag+body+struct.pack('>I',zlib.crc32(tag+body))
    with open(out,'xb') as f:
        f.write(b'\x89PNG\r\n\x1a\n'+chunk(b'IHDR',struct.pack('>IIBBBBB',w,h,8,2,0,0,0))+chunk(b'sRGB',b'\0'))
        enc=zlib.compressobj(2)
        row=bytearray(1+w*3)
        for i in range(h):
            src=pixels[i*w*4:(i+1)*w*4]
            row[1::3],row[2::3],row[3::3]=src[(2 if b==5 else 0)::4],src[1::4],src[(0 if b==5 else 2)::4]
            data=enc.compress(row)
            if data:f.write(chunk(b'IDAT',data))
        f.write(chunk(b'IDAT',enc.flush())+chunk(b'IEND',b''))
if __name__=='__main__':
    if sys.argv[1:2]==['--png']:png(*sys.argv[2:]);sys.exit(0)
    os.umask(0o077)
    if sys.argv[1:]==["--external-ok"]:sys.exit(0 if external_ready() else 1)
    if sys.argv[1:]==['--check'] or sys.argv[1:2]==['--output']:
        try:
            if sys.argv[1]=='--output':
                if len(sys.argv)!=3:sys.exit('请指定一个已有目录或 default')
                choose(sys.argv[2]);sys.exit(0)
            sys.exit(check())
        except (OSError,ValueError,sp.SubprocessError) as e:sys.exit('录制预检未通过 '+str(e))
    if len(sys.argv)==2:serve(Path(sys.argv[1]))

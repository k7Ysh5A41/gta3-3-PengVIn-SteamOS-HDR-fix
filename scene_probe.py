#!/usr/bin/python3
# SPDX-License-Identifier: GPL-3.0-or-later
"""Read-only recognition of the 7202b57c PengVIn display compositor."""
from collections import Counter
from pathlib import Path
import mmap, os, stat, struct, sys, time

COMMIT='7202b57c98f88aa8a8092e058fbd2d0b77c1346e'
MAGIC=bytes.fromhex('03022307')
NAMES={-2:'quad',101:'unchanged',102:'plane1',103:'plane2',104:'plane3',105:'plane4',106:'plane5',107:'plane-1'}
# Generated from 7202b57c plane.frag: PQ, sRGB, Rec.709 and Rec.2020 constants.
COLOUR=frozenset((1011862956,1062600704,1100402688,1100316672,1086906475,1120403456,
  1095678034,1054168405,1065814589,1029785518,994913820,1033798545,1064478574,
  1075419546,1025879782,1070893892,3205917940,3180664875,3187617353,1066468062,
  3154640057,3163887659,3184396127,1066348944,1059102025,1051236866,1026644823,
  1032684621,1064002650,1010485009,1015437643,1035221336,1063601675,
  1046066128,1060575065,1033100696))
ONE=0x3f800000
BIND=[(30,0),(33,0),(34,0)]
def identify(buf,at,limit):
    # glslang -Os inlines these eight shaders. The first OpFunctionEnd closes main.
    _,version,_,bound,schema=struct.unpack_from('<5I',buf,at)
    if not 0x10000<=version<=0x10600 or version&255 or not 10<bound<1000000 or schema:return
    i=at+20;stop=min(limit,at+131072)
    counts=Counter();deco=[];member=[];storage=[];sc={};ids={};const=set();entry=None;ext=Counter()
    while i+4<=stop:
        head=struct.unpack_from('<I',buf,i)[0];op=head&65535;n=head>>16
        if not 0<n<=1024 or i+n*4>stop:return
        counts[op]+=1
        if op in (12,15,17,43,48,49,50,59,71,72):
            a=struct.unpack_from('<%dI'%(n-1),buf,i+4)
            if op==15:
                if entry is not None or len(a)<4 or a[0] not in (0,4) or a[2:4]!=(0x6e69616d,0):return
                entry=a[0]
            elif op==17 and a!=(1,):return
            elif op==12:ext[a[3]]+=1
            elif op==71:
                if a[1]==1:ids[a[0]]=a[2]
                else:deco.append(a[1:])
            elif op==72:member.append(a[1:])
            elif op==59:storage.append(a[2])
            elif op==43 and len(a)==3:const.add(a[2])
            elif op in (48,49,50):sc[a[1]]=(op,a[2:])
        i+=n*4
        if op==56:break
    if counts[56]!=1 or counts[54]!=1 or counts[17]!=1 or counts[253]!=1:return
    words=(i-at)//4
    deco.sort();member.sort();storage.sort()
    if entry==0:
        if not (200<=words<=550 and not ids and storage==[1,3,3,9] and
            deco==[(2,),(2,),(11,42),(30,0)] and (0,35,0) in member and
            counts[195]==counts[199]==ext[46]==1 and counts[62]==2 and
            const=={0,1,ONE,0x40000000}):return
        kind=-2
    elif entry==4 and not ids:
        if not (110<=words<=440 and storage==[0,1,3] and not member and
                deco==[(11,15),*BIND] and counts[95]==counts[110]==1 and
                counts[248]==1 and counts[62] in (1,2) and const=={0,3,ONE}):return
        kind=101
    elif entry==4:
        if storage!=[0,1,3,9] or deco!=[(2,),(30,0),*BIND]:return
        if not COLOUR.issubset(const) or len(ids)!=len(sc) or set(ids)!=set(sc):return
        if counts[95]==1:
            kind={0:102,2:107}.get(counts[246])
        else:kind={4:103,9:104,16:105,25:106}.get(counts[95])
        if not kind:return
        expected=set(range(15))
        if kind in (102,107):expected.discard(4)
        if set(ids.values())!=expected or len(ids)!=len(expected):return
        for var,ident in ids.items():
            want=(49,()) if ident in (0,1,2,3,4,7) else (50,(0 if ident in (11,13) else ONE,))
            if sc[var]!=want:return
        offsets=[(k,35,v) for k,v in enumerate((0,16,24,32))]
        if member!=offsets and not (kind==102 and member==[(0,35,24),(1,35,32)]):return
        if counts[62]!=1 or counts[148]<20 or ext[26]<15:return
        if not (1400<=words<=32000):return
    else:return
    # Use the same whole-module fingerprint as R13.4. No masked words.
    digest=14695981039346656037
    for word, in struct.iter_unpack('<I',buf[at:i]):
        digest=((digest^word)*1099511628211)&0xffffffffffffffff
    return kind,words,digest

def sections(buf):
    if len(buf)<64 or buf[:6]!=b'\x7fELF\x02\x01' or buf[18:20]!=b'\x3e\x00':return
    spans=[]
    # Read-only PT_LOAD works even when packaging drops section metadata.
    phoff,shoff=struct.unpack_from('<QQ',buf,32)
    phsize,phnum,shsize,shnum=struct.unpack_from('<4H',buf,54)
    if phsize==56 and 0<phnum<=256 and phoff+phsize*phnum<=len(buf):
        for j in range(phnum):
            kind,flags,pos,_,_,span=struct.unpack_from('<II4Q',buf,phoff+j*phsize)
            if kind==1 and flags&4 and not flags&2 and span and pos+span<=len(buf):
                spans.append((pos,pos+span))
    # Rust toolchains can produce alloc/merge/strings flags on .rodata.
    # Ignore names, alignment and unrelated flags; only read allocated data.
    if shsize==64 and 0<shnum<=4096 and shoff+shsize*shnum<=len(buf):
        for j in range(shnum):
            _,kind,flags,_,pos,span=struct.unpack_from('<II4Q',buf,shoff+j*shsize)
            if kind==1 and flags&2 and not flags&5 and span and pos+span<=len(buf):
                spans.append((pos,pos+span))
    merged=[]
    for i,j in sorted(spans):
        if not merged or i>merged[-1][1]:merged.append([i,j])
        else:merged[-1][1]=max(merged[-1][1],j)
    yield from merged

def inspect(buf):
    candidates={k:set() for k in NAMES};n=0
    for start,end in sections(buf):
        while start<end:
            at=buf.find(MAGIC,start,end)
            if at<0:break
            start=at+len(MAGIC)
            if at+20>end:break
            version,_,bound,schema=struct.unpack_from('<4I',buf,at+4)
            if not 0x10000<=version<=0x10600 or version&255 or not 10<bound<1000000 or schema:continue
            n+=1
            if n>4096:raise ValueError('too many modules')
            try:result=identify(buf,at,end)
            except (struct.error,IndexError):continue
            if result:candidates[result[0]].add(result[1:])
    return {k:next(iter(options)) for k,options in candidates.items() if len(options)==1},n

def probe(path):
    started=time.monotonic()
    target=path.resolve(strict=True)
    if target.name!='pengvin' or target.parent.parent.name!='versions' or target.parent.name!=COMMIT[:12]+'-0576a887':
        raise ValueError('other PengVIn build')
    channel=target.with_name('channel')
    if channel.is_symlink() or not channel.is_file() or channel.stat().st_size>96 or channel.read_bytes().split()!=[b'unstable',COMMIT.encode()]:
        raise ValueError('unverified channel')
    st=target.lstat()
    if not stat.S_ISREG(st.st_mode) or st.st_size!=316047504 or st.st_uid!=os.getuid() or st.st_mode&0o6022:
        raise ValueError('unverified image')
    with target.open('rb') as f,mmap.mmap(f.fileno(),0,access=mmap.ACCESS_READ) as buf:
        matched,count=inspect(buf)
        actual=os.fstat(f.fileno())
        if (actual.st_dev,actual.st_ino,actual.st_mtime_ns,actual.st_size)!=(st.st_dev,st.st_ino,st.st_mtime_ns,st.st_size) or path.resolve(strict=True)!=target:raise ValueError('image changed')
    found=','.join(NAMES[k] for k in matched) or 'none'
    print('R13 core=7202b57c modules=%d unique=%s elapsed_ms=%d'%(count,found,(time.monotonic()-started)*1000))
    if -2 not in matched or not (101 in matched or 102 in matched):raise ValueError('incomplete static signatures, live Vulkan verification enabled')
    print('X71SCENE1',st.st_dev,st.st_ino,len(matched))
    for k,(words,digest) in matched.items():print(k,words,'%016x'%digest)

if __name__=='__main__':
    try:probe(Path(sys.argv[1]))
    except (IndexError,ValueError,OSError,RuntimeError,struct.error) as e:
        print('R13 scene signature fallback:',str(e)[:150]);sys.exit(1)

# SPDX-License-Identifier: GPL-3.0-or-later
"""Build X71QN display variants for PengVIn 7202b57c.
The original R13.4 code, grade and legacy variants are preserved. No Steam data,
game files, downloaded executables or generated code need to be executed.
"""
from pathlib import Path
import ctypes as C, struct, re
root=Path(__file__).resolve().parent
src=root/'src'
work=root/'testdata';work.mkdir(exist_ok=True)
u32=C.c_uint32;ptr=C.c_void_p;char=C.c_char_p;sz=C.c_size_t
lib=C.CDLL('libshaderc.so.1')
def get(name,res,*args):
    fn=getattr(lib,'shaderc_'+name);fn.argtypes=args;fn.restype=res;return fn
new=get('compiler_initialize',ptr)
opts=get('compile_options_initialize',ptr)
setenv=get('compile_options_set_target_env',None,ptr,u32,u32)
setspv=get('compile_options_set_target_spirv',None,ptr,u32)
setopt=get('compile_options_set_optimization_level',None,ptr,u32)
compile_spv=get('compile_into_spv',ptr,ptr,char,sz,u32,char,char,ptr)
error=get('result_get_error_message',char,ptr)
status=get('result_get_compilation_status',u32,ptr)
size=get('result_get_length',sz,ptr)
data=get('result_get_bytes',ptr,ptr)
free=get('result_release',None,ptr)
compiler=new();options=opts()
setenv(options,0,0x403000);setspv(options,0x10500);setopt(options,1)
def strip_includes(text):
    for inc in ('colour.glsl','pq.glsl'):
        text=text.replace('#include "'+inc+'"',(src/inc).read_text())
    return text
def spv(name,text,defines=''):
    text=strip_includes(text).replace('#version 460','#version 460\n'+defines)
    kind=0 if name=='quad' else 1
    buf=text.encode()
    result=compile_spv(compiler,buf,len(buf),kind,name.encode(),b'main',options)
    if status(result):raise RuntimeError(error(result).decode())
    raw=C.string_at(data(result),size(result));free(result)
    assert raw[:8]==bytes.fromhex('0302230700050100')
    (work/(name+'.spv')).write_bytes(raw)
    return raw
def words(raw):return struct.unpack('<%dI'%(len(raw)//4),raw)
def values(raw):return ','.join(map(str,words(raw)))
def case(i,raw):
    return 'case %d:{static const U data[]={%s};return Words(data,data+%d);}\n'%(i,values(raw),len(raw)//4)
def generate():
    # Grade after PV's optional colour correction. Keep the original UI and
    # colour key behaviour, including passthrough for keys and SDR surfaces.
    grade=(src/'grade.frag').read_text()
    grade=grade[grade.index('float top('):grade.index('layout(location=0) out')]
    plane=(src/'plane.frag').read_text()
    pixel=(src/'pixel.frag').read_text()
    original={-2:spv('quad',(src/'quad.vert').read_text()),101:spv('unchanged',pixel)}
    plain=pixel.replace('void main() {','layout(push_constant) uniform Plane { vec4 rect; vec2 footprint; vec2 size; vec4 key; } pc;\n'+grade+'\nvoid main() {')
    plain=plain.replace('colour.a = 1.0;', 'colour.a = 1.0;\n    colour=grade(colour,pc.key,gl_FragCoord.xy/pc.size);')
    variants=[case(101,spv('graded-unchanged',plain,'#define PQ'))]
    adapted=plane.replace('struct Average {',grade+'\nstruct Average {')
    anchor='    colour = keyed(!graded ? shown : sdr_output ? correct(linear) : correct_hdr(linear), shown, alpha);'
    assert adapted.count(anchor)==1
    adapted=adapted.replace(anchor,anchor+'''
    if (!sdr_output && pc.key.w < 0.0) {
        if (!over && pq_input) colour=grade(colour, pc.key, uv);
        if (over && !pq_input) colour.rgb*=pc.key.x;
    }''')
    for i,t in enumerate((1,2,3,4,5,-1),102):
        tag='#define TAPS '+str(t)
        original[i]=spv('plane'+str(t),plane,tag)
        variants.append(case(i,spv('graded-plane'+str(t),adapted,tag)))
    (src/'modern_variants.h').write_text(''.join(variants))
    return original
def fnv(raw):
    v=14695981039346656037
    for word in words(raw):
        v=(v^word)*1099511628211&((1<<64)-1)
    return v
def signatures(orig):
    entries=['{%d,0x%016xULL,%d},\n'%(len(buf)//4,fnv(buf),kind) for kind,buf in orig.items()]
    (src/'modern_ids.h').write_text(''.join(dict.fromkeys(entries)))
if __name__=='__main__':
    shaders=generate()
    signatures(shaders)
    print('Original sizes and generator:',[(k,len(v),hex(words(v)[2])) for k,v in shaders.items()])

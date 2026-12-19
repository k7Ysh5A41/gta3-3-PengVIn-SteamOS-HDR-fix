// SPDX-License-Identifier: GPL-3.0-or-later
// Extracted from PengVIn pengvin-vk compose.rs and compose/hdr.rs, with standalone build stubs.
#![allow(dead_code,unused)]
mod hdr_settings {pub struct Settings{pub ui_white:f32} pub fn settings()->Settings{Settings{ui_white:std::env::var("UI").unwrap_or("420".into()).parse().unwrap()}}}
mod pv {
#[derive(Clone,Copy,PartialEq,Eq)] enum Output {Sdr,Hdr10}
#[derive(Clone,Copy,PartialEq,Eq,Debug)]
pub(crate) enum Transfer {
    Sdr,
    /// A PQ plane on an SDR output, as an SDR plane beside it in HDR10 would show it: the scene's own light, SDR
    /// white at `ui_white`, brighter clipped.
    PqToSdr,
    DecodePq,
    LinearizeSdr,
    EncodePq,
}

impl Transfer {fn writes_srgb(self)->bool{matches!(self,Self::Sdr|Self::PqToSdr)}}
mod hdr {

use super::{Spirv, op};

pub(super) struct HdrTransfer {
    glsl: u32,
    float: u32,
    vec3: u32,
    pq_min: u32,
    pq_max: u32,
    luminance_max: u32,
    pq_c1: u32,
    pq_c2: u32,
    pq_c3: u32,
    pq_decode_inner_exp: u32,
    pq_decode_outer_exp: u32,
    pq_encode_inner_exp: u32,
    pq_encode_outer_exp: u32,
    pq_scale: u32,
    pq_normalize_scale: u32,
    sdr_scale: u32,
    sdr_unscale: u32,
    bt709_to_2020: [u32; 3],
    bt2020_to_709: [u32; 3],
}

impl HdrTransfer {
    pub(super) fn new(s: &mut Spirv, glsl: u32, float: u32, vec3: u32) -> Self {
        let settings = super::super::hdr_settings::settings();
        let scalar = |s: &mut Spirv, value| s.float(float, value);
        let vector = |s: &mut Spirv, values: [f32; 3]| {
            let components = values.map(|value| scalar(s, value));
            s.val(op::CONSTANT_COMPOSITE, vec3, &components)
        };

        let m1 = 2610.0 / 16384.0;
        let m2 = 2523.0 / 32.0;
        Self {
            glsl,
            float,
            vec3,
            pq_min: vector(s, [0.0; 3]),
            pq_max: vector(s, [1.0; 3]),
            luminance_max: vector(s, [100.0; 3]),
            pq_c1: vector(s, [3424.0 / 4096.0; 3]),
            pq_c2: vector(s, [2413.0 / 128.0; 3]),
            pq_c3: vector(s, [2392.0 / 128.0; 3]),
            pq_decode_inner_exp: vector(s, [1.0 / m2; 3]),
            pq_decode_outer_exp: vector(s, [1.0 / m1; 3]),
            pq_encode_inner_exp: vector(s, [m1; 3]),
            pq_encode_outer_exp: vector(s, [m2; 3]),
            pq_scale: scalar(s, 100.0),
            pq_normalize_scale: scalar(s, 1.0 / 100.0),
            sdr_scale: scalar(s, settings.ui_white / 100.0),
            sdr_unscale: scalar(s, 100.0 / settings.ui_white),
            bt709_to_2020: [
                vector(s, [0.6274, 0.3293, 0.0433]),
                vector(s, [0.0691, 0.9195, 0.0114]),
                vector(s, [0.0164, 0.0880, 0.8956]),
            ],
            bt2020_to_709: [
                vector(s, [1.6605, -0.5876, -0.0728]),
                vector(s, [-0.1246, 1.1329, -0.0083]),
                vector(s, [-0.0182, -0.1006, 1.1187]),
            ],
        }
    }

    pub(super) fn decode_pq(&self, s: &mut Spirv, rgb: u32) -> u32 {
        let code = s.val(
            op::EXT_INST,
            self.vec3,
            &[self.glsl, super::spv::FCLAMP, rgb, self.pq_min, self.pq_max],
        );
        let powered = s.val(
            op::EXT_INST,
            self.vec3,
            &[self.glsl, super::spv::POW, code, self.pq_decode_inner_exp],
        );
        let below = s.val(op::F_SUB, self.vec3, &[powered, self.pq_c1]);
        let numerator = s.val(
            op::EXT_INST,
            self.vec3,
            &[self.glsl, super::spv::FMAX, below, self.pq_min],
        );
        let c3_powered = s.val(op::F_MUL, self.vec3, &[self.pq_c3, powered]);
        let denominator = s.val(op::F_SUB, self.vec3, &[self.pq_c2, c3_powered]);
        let ratio = s.val(op::F_DIV, self.vec3, &[numerator, denominator]);
        let normalized = s.val(
            op::EXT_INST,
            self.vec3,
            &[self.glsl, super::spv::POW, ratio, self.pq_decode_outer_exp],
        );
        s.val(
            op::VECTOR_TIMES_SCALAR,
            self.vec3,
            &[normalized, self.pq_scale],
        )
    }

    pub(super) fn encode_pq(&self, s: &mut Spirv, rgb: u32) -> u32 {
        let clamped = s.val(
            op::EXT_INST,
            self.vec3,
            &[
                self.glsl,
                super::spv::FCLAMP,
                rgb,
                self.pq_min,
                self.luminance_max,
            ],
        );
        let normalized = s.val(
            op::VECTOR_TIMES_SCALAR,
            self.vec3,
            &[clamped, self.pq_normalize_scale],
        );
        let powered = s.val(
            op::EXT_INST,
            self.vec3,
            &[
                self.glsl,
                super::spv::POW,
                normalized,
                self.pq_encode_inner_exp,
            ],
        );
        let c2_powered = s.val(op::F_MUL, self.vec3, &[self.pq_c2, powered]);
        let numerator = s.val(op::F_ADD, self.vec3, &[self.pq_c1, c2_powered]);
        let c3_powered = s.val(op::F_MUL, self.vec3, &[self.pq_c3, powered]);
        let denominator = s.val(op::F_ADD, self.vec3, &[self.pq_max, c3_powered]);
        let ratio = s.val(op::F_DIV, self.vec3, &[numerator, denominator]);
        s.val(
            op::EXT_INST,
            self.vec3,
            &[self.glsl, super::spv::POW, ratio, self.pq_encode_outer_exp],
        )
    }

    /// Linear BT.2020 light (as `decode_pq` and `sdr_to_linear` give it) as the linear BT.709 an SDR plane holds:
    /// SDR white at `ui_white`, brighter clipped.
    pub(super) fn linear_to_sdr(&self, s: &mut Spirv, rgb: u32) -> u32 {
        let converted = self
            .bt2020_to_709
            .map(|row| s.val(op::DOT, self.float, &[row, rgb]));
        let linear_709 = s.val(op::COMPOSITE_CONSTRUCT, self.vec3, &converted);
        let sdr = s.val(
            op::VECTOR_TIMES_SCALAR,
            self.vec3,
            &[linear_709, self.sdr_unscale],
        );
        s.val(
            op::EXT_INST,
            self.vec3,
            &[self.glsl, super::spv::FCLAMP, sdr, self.pq_min, self.pq_max],
        )
    }

    pub(super) fn sdr_to_linear(&self, s: &mut Spirv, rgb: u32) -> u32 {
        let converted = self
            .bt709_to_2020
            .map(|row| s.val(op::DOT, self.float, &[row, rgb]));
        let linear_2020 = s.val(op::COMPOSITE_CONSTRUCT, self.vec3, &converted);
        s.val(
            op::VECTOR_TIMES_SCALAR,
            self.vec3,
            &[linear_2020, self.sdr_scale],
        )
    }
}
 }
pub(crate) struct Grade;
impl Grade {
 fn declare(self,_:&mut Spirv,_:u32,_:u32,_:u32)->Self{unreachable!()}
 fn linear(&self,_:&mut Spirv,_:u32)->u32{unreachable!()}
 fn encoded(&self,_:&mut Spirv,_:u32)->u32{unreachable!()}
}
pub(super) struct Spirv {
    words: Vec<u32>,
    next: u32,
}

impl Spirv {
    pub(super) fn new(model: u32, interface: usize) -> (Self, u32, u32, Vec<u32>) {
        let mut s = Self {
            words: vec![0x0723_0203, 0x0001_0500, 0, 0, 0],
            next: 1,
        };
        s.op(op::CAPABILITY, &[1]);
        let glsl = s.id();
        let mut import = vec![glsl];
        import.extend(text("GLSL.std.450"));
        s.op(op::EXT_INST_IMPORT, &import);
        s.op(op::MEMORY_MODEL, &[0, 1]);
        let main = s.id();
        let vars: Vec<u32> = (0..interface).map(|_| s.id()).collect();
        let mut entry = vec![model, main];
        entry.extend(text("main"));
        entry.extend(&vars);
        s.op(op::ENTRY_POINT, &entry);
        (s, glsl, main, vars)
    }

    pub(super) fn id(&mut self) -> u32 {
        let id = self.next;
        self.next += 1;
        id
    }

    pub(super) fn op(&mut self, code: u16, operands: &[u32]) {
        self.words
            .push(((operands.len() as u32 + 1) << 16) | u32::from(code));
        self.words.extend_from_slice(operands);
    }

    pub(super) fn def(&mut self, code: u16, operands: &[u32]) -> u32 {
        let id = self.id();
        let mut all = vec![id];
        all.extend_from_slice(operands);
        self.op(code, &all);
        id
    }

    pub(super) fn val(&mut self, code: u16, ty: u32, operands: &[u32]) -> u32 {
        let id = self.id();
        let mut all = vec![ty, id];
        all.extend_from_slice(operands);
        self.op(code, &all);
        id
    }

    pub(super) fn float(&mut self, ty: u32, v: f32) -> u32 {
        self.val(op::CONSTANT, ty, &[v.to_bits()])
    }

    pub(super) fn finish(mut self) -> Vec<u32> {
        self.words[3] = self.next;
        self.words
    }
}

fn text(s: &str) -> Vec<u32> {
    let mut bytes = s.as_bytes().to_vec();
    bytes.resize((bytes.len() / 4 + 1) * 4, 0);
    bytes
        .chunks(4)
        .map(|c| u32::from_le_bytes([c[0], c[1], c[2], c[3]]))
        .collect()
}

pub(super) mod op {
    pub const EXT_INST_IMPORT: u16 = 11;
    pub const EXT_INST: u16 = 12;
    pub const MEMORY_MODEL: u16 = 14;
    pub const ENTRY_POINT: u16 = 15;
    pub const EXECUTION_MODE: u16 = 16;
    pub const CAPABILITY: u16 = 17;
    pub const TYPE_VOID: u16 = 19;
    pub const TYPE_BOOL: u16 = 20;
    pub const TYPE_INT: u16 = 21;
    pub const TYPE_FLOAT: u16 = 22;
    pub const TYPE_VECTOR: u16 = 23;
    pub const TYPE_IMAGE: u16 = 25;
    pub const TYPE_SAMPLED_IMAGE: u16 = 27;
    pub const TYPE_STRUCT: u16 = 30;
    pub const TYPE_POINTER: u16 = 32;
    pub const TYPE_FUNCTION: u16 = 33;
    pub const CONSTANT: u16 = 43;
    pub const CONSTANT_COMPOSITE: u16 = 44;
    pub const FUNCTION: u16 = 54;
    pub const FUNCTION_END: u16 = 56;
    pub const VARIABLE: u16 = 59;
    pub const LOAD: u16 = 61;
    pub const STORE: u16 = 62;
    pub const ACCESS_CHAIN: u16 = 65;
    pub const DECORATE: u16 = 71;
    pub const MEMBER_DECORATE: u16 = 72;
    pub const VECTOR_SHUFFLE: u16 = 79;
    pub const COMPOSITE_CONSTRUCT: u16 = 80;
    pub const COMPOSITE_EXTRACT: u16 = 81;
    pub const COMPOSITE_INSERT: u16 = 82;
    pub const IMAGE_SAMPLE_EXPLICIT_LOD: u16 = 88;
    pub const IMAGE_FETCH: u16 = 95;
    pub const IMAGE: u16 = 100;
    pub const CONVERT_F_TO_S: u16 = 110;
    pub const CONVERT_S_TO_F: u16 = 111;
    pub const BITCAST: u16 = 124;
    pub const I_ADD: u16 = 128;
    pub const F_ADD: u16 = 129;
    pub const I_SUB: u16 = 130;
    pub const F_SUB: u16 = 131;
    pub const F_MUL: u16 = 133;
    pub const F_DIV: u16 = 136;
    pub const VECTOR_TIMES_SCALAR: u16 = 142;
    pub const DOT: u16 = 148;
    pub const SELECT: u16 = 169;
    pub const I_EQUAL: u16 = 170;
    pub const S_LESS_THAN_EQUAL: u16 = 179;
    pub const F_ORD_GREATER_THAN: u16 = 186;
    pub const SHIFT_RIGHT_ARITHMETIC: u16 = 195;
    pub const BITWISE_OR: u16 = 197;
    pub const BITWISE_AND: u16 = 199;
    pub const LOOP_MERGE: u16 = 246;
    pub const SELECTION_MERGE: u16 = 247;
    pub const LABEL: u16 = 248;
    pub const BRANCH: u16 = 249;
    pub const BRANCH_CONDITIONAL: u16 = 250;
    pub const KILL: u16 = 252;
    pub const RETURN: u16 = 253;
}

pub(super) mod spv {
    pub const VERTEX: u32 = 0;
    pub const FRAGMENT: u32 = 4;
    pub const ORIGIN_UPPER_LEFT: u32 = 7;
    pub const BLOCK: u32 = 2;
    pub const BUILT_IN: u32 = 11;
    pub const LOCATION: u32 = 30;
    pub const BINDING: u32 = 33;
    pub const DESCRIPTOR_SET: u32 = 34;
    pub const OFFSET: u32 = 35;
    pub const POSITION: u32 = 0;
    pub const FRAG_COORD: u32 = 15;
    pub const VERTEX_INDEX: u32 = 42;
    pub const UNIFORM_CONSTANT: u32 = 0;
    pub const INPUT: u32 = 1;
    pub const OUTPUT: u32 = 3;
    pub const PUSH_CONSTANT: u32 = 9;
    pub const FUNCTION: u32 = 7;
    pub const DIM_2D: u32 = 1;
    pub const LOD: u32 = 2;
    pub const ROUND_EVEN: u32 = 2;
    pub const FLOOR: u32 = 8;
    pub const CEIL: u32 = 9;
    pub const POW: u32 = 26;
    pub const FMIN: u32 = 37;
    pub const FMAX: u32 = 40;
    pub const FCLAMP: u32 = 43;
    pub const SCLAMP: u32 = 45;
    pub const FMIX: u32 = 46;
    pub const FABS: u32 = 4;
}

fn decorate_push(s: &mut Spirv, block: u32) {
    s.op(op::DECORATE, &[block, spv::BLOCK]);
    for (member, offset) in [(0, 0), (1, 16), (2, 24), (3, 32)] {
        s.op(op::MEMBER_DECORATE, &[block, member, spv::OFFSET, offset]);
    }
}

pub(crate) fn vertex_spirv() -> Vec<u32> {
    let (mut s, glsl, main, vars) = Spirv::new(spv::VERTEX, 4);
    let [vertex_index, position, uv, push] = [vars[0], vars[1], vars[2], vars[3]];
    s.op(
        op::DECORATE,
        &[vertex_index, spv::BUILT_IN, spv::VERTEX_INDEX],
    );
    s.op(op::DECORATE, &[position, spv::BUILT_IN, spv::POSITION]);
    s.op(op::DECORATE, &[uv, spv::LOCATION, 0]);
    let block = s.id();
    decorate_push(&mut s, block);
    let void = s.def(op::TYPE_VOID, &[]);
    let func = s.def(op::TYPE_FUNCTION, &[void]);
    let float = s.def(op::TYPE_FLOAT, &[32]);
    let vec2 = s.def(op::TYPE_VECTOR, &[float, 2]);
    let vec4 = s.def(op::TYPE_VECTOR, &[float, 4]);
    let int = s.def(op::TYPE_INT, &[32, 1]);
    s.op(op::TYPE_STRUCT, &[block, vec4, vec2, vec2, vec4]);
    let block_ptr = s.def(op::TYPE_POINTER, &[spv::PUSH_CONSTANT, block]);
    let vec4_push = s.def(op::TYPE_POINTER, &[spv::PUSH_CONSTANT, vec4]);
    let int_in = s.def(op::TYPE_POINTER, &[spv::INPUT, int]);
    let vec4_out = s.def(op::TYPE_POINTER, &[spv::OUTPUT, vec4]);
    let vec2_out = s.def(op::TYPE_POINTER, &[spv::OUTPUT, vec2]);
    let one = s.val(op::CONSTANT, int, &[1]);
    let zero = s.val(op::CONSTANT, int, &[0]);
    let f0 = s.float(float, 0.0);
    let f1 = s.float(float, 1.0);
    let f2 = s.float(float, 2.0);
    let ones = s.val(op::CONSTANT_COMPOSITE, vec2, &[f1, f1]);
    s.op(op::VARIABLE, &[int_in, vertex_index, spv::INPUT]);
    s.op(op::VARIABLE, &[vec4_out, position, spv::OUTPUT]);
    s.op(op::VARIABLE, &[vec2_out, uv, spv::OUTPUT]);
    s.op(op::VARIABLE, &[block_ptr, push, spv::PUSH_CONSTANT]);
    s.op(op::FUNCTION, &[void, main, 0, func]);
    let label = s.id();
    s.op(op::LABEL, &[label]);
    let index = s.val(op::LOAD, int, &[vertex_index]);
    let x = s.val(op::BITWISE_AND, int, &[index, one]);
    let y = s.val(op::SHIFT_RIGHT_ARITHMETIC, int, &[index, one]);
    let fx = s.val(op::CONVERT_S_TO_F, float, &[x]);
    let fy = s.val(op::CONVERT_S_TO_F, float, &[y]);
    let corner = s.val(op::COMPOSITE_CONSTRUCT, vec2, &[fx, fy]);
    let rect_at = s.val(op::ACCESS_CHAIN, vec4_push, &[push, zero]);
    let rect = s.val(op::LOAD, vec4, &[rect_at]);
    let from = s.val(op::VECTOR_SHUFFLE, vec2, &[rect, rect, 0, 1]);
    let to = s.val(op::VECTOR_SHUFFLE, vec2, &[rect, rect, 2, 3]);
    let at = s.val(op::EXT_INST, vec2, &[glsl, spv::FMIX, from, to, corner]);
    s.op(op::STORE, &[uv, at]);
    let doubled = s.val(op::VECTOR_TIMES_SCALAR, vec2, &[corner, f2]);
    let ndc = s.val(op::F_SUB, vec2, &[doubled, ones]);
    let nx = s.val(op::COMPOSITE_EXTRACT, float, &[ndc, 0]);
    let ny = s.val(op::COMPOSITE_EXTRACT, float, &[ndc, 1]);
    let out = s.val(op::COMPOSITE_CONSTRUCT, vec4, &[nx, ny, f0, f1]);
    s.op(op::STORE, &[position, out]);
    s.op(op::RETURN, &[]);
    s.op(op::FUNCTION_END, &[]);
    s.finish()
}

fn pixel_spirv(combine: Option<Output>) -> Vec<u32> {
    let (mut s, glsl, main, vars) = Spirv::new(spv::FRAGMENT, 3 + usize::from(combine.is_some()));
    let [plane, coord, color] = [vars[0], vars[1], vars[2]];
    s.op(op::EXECUTION_MODE, &[main, spv::ORIGIN_UPPER_LEFT]);
    s.op(op::DECORATE, &[plane, spv::DESCRIPTOR_SET, 0]);
    s.op(op::DECORATE, &[plane, spv::BINDING, 0]);
    s.op(op::DECORATE, &[coord, spv::BUILT_IN, spv::FRAG_COORD]);
    s.op(op::DECORATE, &[color, spv::LOCATION, 0]);
    if let Some(&ui) = vars.get(3) {
        s.op(op::DECORATE, &[ui, spv::DESCRIPTOR_SET, 0]);
        s.op(op::DECORATE, &[ui, spv::BINDING, 1]);
    }
    let void = s.def(op::TYPE_VOID, &[]);
    let func = s.def(op::TYPE_FUNCTION, &[void]);
    let float = s.def(op::TYPE_FLOAT, &[32]);
    let vec2 = s.def(op::TYPE_VECTOR, &[float, 2]);
    let vec3 = s.def(op::TYPE_VECTOR, &[float, 3]);
    let vec4 = s.def(op::TYPE_VECTOR, &[float, 4]);
    let int = s.def(op::TYPE_INT, &[32, 1]);
    let ivec2 = s.def(op::TYPE_VECTOR, &[int, 2]);
    let image = s.def(op::TYPE_IMAGE, &[float, spv::DIM_2D, 0, 0, 0, 1, 0]);
    let sampled = s.def(op::TYPE_SAMPLED_IMAGE, &[image]);
    let sampled_ptr = s.def(op::TYPE_POINTER, &[spv::UNIFORM_CONSTANT, sampled]);
    let vec4_in = s.def(op::TYPE_POINTER, &[spv::INPUT, vec4]);
    let vec4_out = s.def(op::TYPE_POINTER, &[spv::OUTPUT, vec4]);
    let opaque = s.float(float, 1.0);
    let lod = s.val(op::CONSTANT, int, &[0]);
    let hdr = (combine == Some(Output::Hdr10)).then(|| hdr::HdrTransfer::new(&mut s, glsl, float, vec3));
    let boolean = s.def(op::TYPE_BOOL, &[]);
    let zero = s.float(float, 0.0);
    if let Some(&ui) = vars.get(3) {
        s.op(op::VARIABLE, &[sampled_ptr, ui, spv::UNIFORM_CONSTANT]);
    }
    s.op(op::VARIABLE, &[sampled_ptr, plane, spv::UNIFORM_CONSTANT]);
    s.op(op::VARIABLE, &[vec4_in, coord, spv::INPUT]);
    s.op(op::VARIABLE, &[vec4_out, color, spv::OUTPUT]);
    s.op(op::FUNCTION, &[void, main, 0, func]);
    let entry = s.id();
    s.op(op::LABEL, &[entry]);
    let at = s.val(op::LOAD, vec4, &[coord]);
    let xy = s.val(op::VECTOR_SHUFFLE, vec2, &[at, at, 0, 1]);
    let texel_at = s.val(op::CONVERT_F_TO_S, ivec2, &[xy]);
    let fetch = |s: &mut Spirv, binding| {
        let texture = s.val(op::LOAD, sampled, &[binding]);
        let picture = s.val(op::IMAGE, image, &[texture]);
        s.val(op::IMAGE_FETCH, vec4, &[picture, texel_at, spv::LOD, lod])
    };
    let texel = fetch(&mut s, plane);
    let out = if let Some(&ui) = vars.get(3) {
        let layer = fetch(&mut s, ui);
        let alpha = s.val(op::COMPOSITE_EXTRACT, float, &[layer, 3]);
        let foreground = s.val(op::VECTOR_SHUFFLE, vec3, &[layer, layer, 0, 1, 2]);
        let scene = s.val(op::VECTOR_SHUFFLE, vec3, &[texel, texel, 0, 1, 2]);
        let background = if let Some(hdr) = &hdr {
            // The scene's codes pass as they are wherever the UI layer draws nothing.
            let energy = s.val(op::DOT, float, &[layer, layer]);
            let covered = s.val(op::F_ORD_GREATER_THAN, boolean, &[energy, zero]);
            let pass = s.id();
            let blend = s.id();
            s.op(op::SELECTION_MERGE, &[blend, 0]);
            s.op(op::BRANCH_CONDITIONAL, &[covered, blend, pass]);
            s.op(op::LABEL, &[pass]);
            let original = s.val(op::COMPOSITE_INSERT, vec4, &[opaque, texel, 3]);
            s.op(op::STORE, &[color, original]);
            s.op(op::RETURN, &[]);
            s.op(op::LABEL, &[blend]);
            hdr.decode_pq(&mut s, scene)
        } else {
            scene
        };
        let uncovered = s.val(op::F_SUB, float, &[opaque, alpha]);
        let visible = s.val(op::VECTOR_TIMES_SCALAR, vec3, &[background, uncovered]);
        let rgb = s.val(op::F_ADD, vec3, &[foreground, visible]);
        let rgb = hdr.map_or(rgb, |hdr| hdr.encode_pq(&mut s, rgb));
        s.val(op::COMPOSITE_CONSTRUCT, vec4, &[rgb, opaque])
    } else {
        s.val(op::COMPOSITE_INSERT, vec4, &[opaque, texel, 3])
    };
    s.op(op::STORE, &[color, out]);
    s.op(op::RETURN, &[]);
    s.op(op::FUNCTION_END, &[]);
    s.finish()
}

struct Srgb {
    glsl: u32,
    vec3: u32,
    bvec3: u32,
    encode_gain: u32,
    encode_exponent: u32,
    encode_scale: u32,
    offset: u32,
    encode_knee: u32,
    decode_gain: u32,
    decode_scale: u32,
    decode_exponent: u32,
    decode_knee: u32,
}

impl Srgb {
    fn encode(&self, s: &mut Spirv, linear: u32) -> u32 {
        let low = s.val(
            op::VECTOR_TIMES_SCALAR,
            self.vec3,
            &[linear, self.encode_gain],
        );
        let curve = s.val(
            op::EXT_INST,
            self.vec3,
            &[self.glsl, spv::POW, linear, self.encode_exponent],
        );
        let scaled = s.val(
            op::VECTOR_TIMES_SCALAR,
            self.vec3,
            &[curve, self.encode_scale],
        );
        let high = s.val(op::F_SUB, self.vec3, &[scaled, self.offset]);
        let above = s.val(
            op::F_ORD_GREATER_THAN,
            self.bvec3,
            &[linear, self.encode_knee],
        );
        s.val(op::SELECT, self.vec3, &[above, high, low])
    }

    fn decode(&self, s: &mut Spirv, encoded: u32) -> u32 {
        let low = s.val(
            op::VECTOR_TIMES_SCALAR,
            self.vec3,
            &[encoded, self.decode_gain],
        );
        let shifted = s.val(op::F_ADD, self.vec3, &[encoded, self.offset]);
        let base = s.val(
            op::VECTOR_TIMES_SCALAR,
            self.vec3,
            &[shifted, self.decode_scale],
        );
        let high = s.val(
            op::EXT_INST,
            self.vec3,
            &[self.glsl, spv::POW, base, self.decode_exponent],
        );
        let above = s.val(
            op::F_ORD_GREATER_THAN,
            self.bvec3,
            &[encoded, self.decode_knee],
        );
        s.val(op::SELECT, self.vec3, &[above, high, low])
    }
}

#[derive(Clone, Copy, Debug, PartialEq, Eq)]
pub(crate) enum Filter {
    Bilinear,
    Texel,
    Area(u32),
    Aligned(u32),
    AreaLoop,
}

const FILTERS: [Filter; 8] = [
    Filter::Bilinear,
    Filter::Area(3),
    Filter::Area(4),
    Filter::Area(5),
    Filter::Aligned(2),
    Filter::Aligned(3),
    Filter::Aligned(4),
    Filter::AreaLoop,
];

// The HDR grid replaces bilinear sampling with a 2x2 filter and adds one aligned variant.
const TEXEL_SLOT: usize = FILTERS.len();
const FILTER_SLOTS: usize = TEXEL_SLOT + 1;

pub(crate) fn plane_filters(hdr: bool) -> impl Iterator<Item = Filter> {
    let mut filters = FILTERS;
    if hdr {
        filters[0] = Filter::Area(2);
    }
    filters.into_iter().chain(hdr.then_some(Filter::Texel))
}

#[derive(Clone,Copy)]
struct Totals {
    linear: u32,
    cover: u32,
    alpha: u32,
    weight: u32,
    excess: Option<u32>,
}

pub(crate) fn fragment_spirv(
    srgb_view: bool,
    over: bool,
    filter: Filter,
    transfer: Transfer,
    grade: Option<Grade>,
) -> Vec<u32> {
    // The correction is for the bottom plane on an SDR output only: never the HUD drawn over it, never HDR.
    let grade = grade.filter(|_| !over && transfer.writes_srgb());
    let straight_pq = over && matches!(transfer, Transfer::PqToSdr | Transfer::DecodePq);
    let premultiplied = over && !straight_pq;
    let (mut s, glsl, main, vars) = Spirv::new(spv::FRAGMENT, 4);
    let [plane, uv, color, push] = [vars[0], vars[1], vars[2], vars[3]];
    s.op(op::EXECUTION_MODE, &[main, spv::ORIGIN_UPPER_LEFT]);
    s.op(op::DECORATE, &[plane, spv::DESCRIPTOR_SET, 0]);
    s.op(op::DECORATE, &[plane, spv::BINDING, 0]);
    s.op(op::DECORATE, &[uv, spv::LOCATION, 0]);
    s.op(op::DECORATE, &[color, spv::LOCATION, 0]);
    let block = s.id();
    decorate_push(&mut s, block);
    let void = s.def(op::TYPE_VOID, &[]);
    let func = s.def(op::TYPE_FUNCTION, &[void]);
    let float = s.def(op::TYPE_FLOAT, &[32]);
    let vec2 = s.def(op::TYPE_VECTOR, &[float, 2]);
    let vec3 = s.def(op::TYPE_VECTOR, &[float, 3]);
    let vec4 = s.def(op::TYPE_VECTOR, &[float, 4]);
    let int = s.def(op::TYPE_INT, &[32, 1]);
    let ivec2 = s.def(op::TYPE_VECTOR, &[int, 2]);
    let boolean = s.def(op::TYPE_BOOL, &[]);
    let bvec3 = s.def(op::TYPE_VECTOR, &[boolean, 3]);
    let image = s.def(op::TYPE_IMAGE, &[float, spv::DIM_2D, 0, 0, 0, 1, 0]);
    let sampled = s.def(op::TYPE_SAMPLED_IMAGE, &[image]);
    let sampled_ptr = s.def(op::TYPE_POINTER, &[spv::UNIFORM_CONSTANT, sampled]);
    s.op(op::TYPE_STRUCT, &[block, vec4, vec2, vec2, vec4]);
    let block_ptr = s.def(op::TYPE_POINTER, &[spv::PUSH_CONSTANT, block]);
    let vec2_push = s.def(op::TYPE_POINTER, &[spv::PUSH_CONSTANT, vec2]);
    let vec4_push = s.def(op::TYPE_POINTER, &[spv::PUSH_CONSTANT, vec4]);
    let vec2_in = s.def(op::TYPE_POINTER, &[spv::INPUT, vec2]);
    let vec4_out = s.def(op::TYPE_POINTER, &[spv::OUTPUT, vec4]);
    let int_local = s.def(op::TYPE_POINTER, &[spv::FUNCTION, int]);
    let float_local = s.def(op::TYPE_POINTER, &[spv::FUNCTION, float]);
    let vec3_local = s.def(op::TYPE_POINTER, &[spv::FUNCTION, vec3]);
    let splat = |s: &mut Spirv, v: f32| {
        let c = s.float(float, v);
        s.val(op::CONSTANT_COMPOSITE, vec3, &[c, c, c])
    };
    let srgb = Srgb {
        glsl,
        vec3,
        bvec3,
        encode_gain: s.float(float, 12.92),
        encode_exponent: splat(&mut s, 1.0 / 2.4),
        encode_scale: s.float(float, 1.055),
        offset: splat(&mut s, 0.055),
        encode_knee: splat(&mut s, 0.003_130_8),
        decode_gain: s.float(float, 1.0 / 12.92),
        decode_scale: s.float(float, 1.0 / 1.055),
        decode_exponent: splat(&mut s, 2.4),
        decode_knee: splat(&mut s, 0.040_45),
    };
    let hdr = (transfer != Transfer::Sdr).then(|| hdr::HdrTransfer::new(&mut s, glsl, float, vec3));
    let graded = grade.map(|grade| grade.declare(&mut s, glsl, float, vec3));
    let f0 = s.float(float, 0.0);
    let f1 = s.float(float, 1.0);
    let half = s.float(float, 0.5);
    let one2 = s.val(op::CONSTANT_COMPOSITE, vec2, &[f1, f1]);
    let whole_texels = match filter {
        Filter::Aligned(n) => Some(s.float(float, (n - 1) as f32)),
        _ => None,
    };
    let zero3 = splat(&mut s, 0.0);
    let one3 = splat(&mut s, 1.0);
    let steps: Vec<u32> = (0..5).map(|k| s.val(op::CONSTANT, int, &[k])).collect();
    let (i0, i1, i2) = (steps[0], steps[1], steps[2]);
    let izero2 = s.val(op::CONSTANT_COMPOSITE, ivec2, &[i0, i0]);
    let ione2 = s.val(op::CONSTANT_COMPOSITE, ivec2, &[i1, i1]);
    s.op(op::VARIABLE, &[sampled_ptr, plane, spv::UNIFORM_CONSTANT]);
    s.op(op::VARIABLE, &[vec2_in, uv, spv::INPUT]);
    s.op(op::VARIABLE, &[vec4_out, color, spv::OUTPUT]);
    s.op(op::VARIABLE, &[block_ptr, push, spv::PUSH_CONSTANT]);
    s.op(op::FUNCTION, &[void, main, 0, func]);
    let entry = s.id();
    s.op(op::LABEL, &[entry]);
    let locals = (filter == Filter::AreaLoop).then(|| {
        let mut local = |ty: u32| {
            let v = s.id();
            s.op(op::VARIABLE, &[ty, v, spv::FUNCTION]);
            v
        };
        (
            [local(int_local), local(int_local)],
            [
                local(vec3_local),
                local(float_local),
                local(float_local),
                local(float_local),
            ],
            local(vec3_local),
        )
    });
    let at = s.val(op::LOAD, vec2, &[uv]);
    let texture = s.val(op::LOAD, sampled, &[plane]);
    let key_at = s.val(op::ACCESS_CHAIN, vec4_push, &[push, steps[3]]);
    let key = s.val(op::LOAD, vec4, &[key_at]);
    // The key is an sRGB colour: a plane in linear light is keyed by what it shows as SDR.
    // `original`: the colour before any correction, so a correction never changes what is keyed.
    let keyed = |s: &mut Spirv, out: u32, original: u32| {
        let shown = s.val(op::VECTOR_SHUFFLE, vec3, &[out, out, 0, 1, 2]);
        let rgb = match &hdr {
            Some(hdr) if !transfer.writes_srgb() => {
                let sdr = hdr.linear_to_sdr(s, shown);
                srgb.encode(s, sdr)
            }
            _ => original,
        };
        let key_rgb = s.val(op::VECTOR_SHUFFLE, vec3, &[key, key, 0, 1, 2]);
        let tolerance = s.val(op::COMPOSITE_EXTRACT, float, &[key, 3]);
        let apart = s.val(op::F_SUB, vec3, &[rgb, key_rgb]);
        let apart = s.val(op::EXT_INST, vec3, &[glsl, spv::FABS, apart]);
        let [r, g, b] = [0, 1, 2].map(|k| s.val(op::COMPOSITE_EXTRACT, float, &[apart, k]));
        let rg = s.val(op::EXT_INST, float, &[glsl, spv::FMAX, r, g]);
        let far = s.val(op::EXT_INST, float, &[glsl, spv::FMAX, rg, b]);
        let past = s.val(op::F_SUB, float, &[far, tolerance]);
        let on = s.val(op::F_ORD_GREATER_THAN, boolean, &[tolerance, f0]);
        let scale = s.val(op::SELECT, float, &[on, tolerance, f1]);
        let ratio = s.val(op::F_DIV, float, &[past, scale]);
        let kept = s.val(op::EXT_INST, float, &[glsl, spv::FCLAMP, ratio, f0, f1]);
        let keep = s.val(op::SELECT, float, &[on, kept, f1]);
        // The key compares straight colour. The blend equation, however, expects
        // premultiplied RGB; apply the source alpha before scaling all channels by keep.
        let out = if straight_pq {
            let alpha = s.val(op::COMPOSITE_EXTRACT, float, &[out, 3]);
            let scaled = s.val(op::VECTOR_TIMES_SCALAR, vec3, &[shown, alpha]);
            s.val(op::COMPOSITE_CONSTRUCT, vec4, &[scaled, alpha])
        } else {
            out
        };
        s.val(op::VECTOR_TIMES_SCALAR, vec4, &[out, keep])
    };
    if filter == Filter::Bilinear {
        let texel = s.val(
            op::IMAGE_SAMPLE_EXPLICIT_LOD,
            vec4,
            &[texture, at, spv::LOD, f0],
        );
        let rgb = s.val(op::VECTOR_SHUFFLE, vec3, &[texel, texel, 0, 1, 2]);
        let (shown, alpha) = if transfer == Transfer::EncodePq {
            let hdr = hdr.as_ref().expect("made for every transfer but Sdr");
            (hdr.encode_pq(&mut s, rgb), f1)
        } else if transfer == Transfer::PqToSdr {
            let hdr = hdr.as_ref().expect("made for every transfer but Sdr");
            let decoded = hdr.decode_pq(&mut s, rgb);
            let sdr = hdr.linear_to_sdr(&mut s, decoded);
            let alpha = s.val(op::COMPOSITE_EXTRACT, float, &[texel, 3]);
            (srgb.encode(&mut s, sdr), alpha)
        } else {
            debug_assert!(transfer == Transfer::Sdr, "HDR grid planes never use bilinear sampling");
            let alpha = s.val(op::COMPOSITE_EXTRACT, float, &[texel, 3]);
            let shown = if srgb_view {
                srgb.encode(&mut s, rgb)
            } else {
                rgb
            };
            (shown, alpha)
        };
        let corrected = graded.as_ref().map_or(shown, |graded| {
            let encoded = s.val(op::EXT_INST, vec3, &[glsl, spv::FCLAMP, shown, zero3, one3]);
            let linear = srgb.decode(&mut s, encoded);
            let linear = graded.linear(&mut s, linear);
            let encoded = srgb.encode(&mut s, linear);
            graded.encoded(&mut s, encoded)
        });
        let out = s.val(op::COMPOSITE_CONSTRUCT, vec4, &[corrected, alpha]);
        let out = keyed(&mut s, out, shown);
        s.op(op::STORE, &[color, out]);
        s.op(op::RETURN, &[]);
        s.op(op::FUNCTION_END, &[]);
        return s.finish();
    }
    let picture = s.val(op::IMAGE, image, &[texture]);
    let rect_at = s.val(op::ACCESS_CHAIN, vec4_push, &[push, i0]);
    let rect = s.val(op::LOAD, vec4, &[rect_at]);
    let footprint_at = s.val(op::ACCESS_CHAIN, vec2_push, &[push, i1]);
    let footprint = s.val(op::LOAD, vec2, &[footprint_at]);
    let footprint = if hdr.is_some() {
        s.val(op::EXT_INST, vec2, &[glsl, spv::FMAX, footprint, one2])
    } else {
        footprint
    };
    let size_at = s.val(op::ACCESS_CHAIN, vec2_push, &[push, i2]);
    let size = s.val(op::LOAD, vec2, &[size_at]);
    let centre = s.val(op::F_MUL, vec2, &[at, size]);
    let reach = s.val(op::VECTOR_TIMES_SCALAR, vec2, &[footprint, half]);
    let near = s.val(op::VECTOR_SHUFFLE, vec2, &[rect, rect, 0, 1]);
    let far = s.val(op::VECTOR_SHUFFLE, vec2, &[rect, rect, 2, 3]);
    let first = s.val(op::EXT_INST, vec2, &[glsl, spv::FMIN, near, far]);
    let last = s.val(op::EXT_INST, vec2, &[glsl, spv::FMAX, near, far]);
    let start = s.val(op::F_MUL, vec2, &[first, size]);
    let end = s.val(op::F_MUL, vec2, &[last, size]);
    let below = s.val(op::F_SUB, vec2, &[centre, reach]);
    let low = s.val(op::EXT_INST, vec2, &[glsl, spv::FMAX, below, start]);
    let beyond = s.val(op::F_ADD, vec2, &[centre, reach]);
    let high = s.val(op::EXT_INST, vec2, &[glsl, spv::FMIN, beyond, end]);
    // Work from pixel centres. Rounding an interpolated edge down can lose the last tap.
    let (first_texel, spans) = if let Some(k) = whole_texels {
        // Each group of d pixels advances by one extra texel. Recover the
        // integer output extent and group count from the full plane.
        let extent = s.val(op::F_DIV, vec2, &[size, footprint]);
        let extent = s.val(op::EXT_INST, vec2, &[glsl, spv::ROUND_EVEN, extent]);
        let full = s.val(op::VECTOR_TIMES_SCALAR, vec2, &[extent, k]);
        let extra = s.val(op::F_SUB, vec2, &[size, full]);
        let d = s.val(op::F_DIV, vec2, &[extent, extra]);
        let d = s.val(op::EXT_INST, vec2, &[glsl, spv::ROUND_EVEN, d]);
        let pixel = s.val(op::F_MUL, vec2, &[at, extent]);
        let pixel = s.val(op::EXT_INST, vec2, &[glsl, spv::FLOOR, pixel]);
        let group = s.val(op::F_MUL, vec2, &[at, extra]);
        let group = s.val(op::EXT_INST, vec2, &[glsl, spv::FLOOR, group]);
        let start = s.val(op::VECTOR_TIMES_SCALAR, vec2, &[pixel, k]);
        let first = s.val(op::F_ADD, vec2, &[start, group]);
        // In units of 1/d texel, phase j covers d-j, d, ..., d, j+1.
        // Integer reductions have d=1 and equal weights throughout.
        let base = s.val(op::F_MUL, vec2, &[group, d]);
        let phase = s.val(op::F_SUB, vec2, &[pixel, base]);
        let left = s.val(op::F_SUB, vec2, &[d, phase]);
        let right = s.val(op::F_ADD, vec2, &[phase, one2]);
        (first, Some([left, d, right]))
    } else if filter == Filter::Texel {
        (centre, None)
    } else {
        (s.val(op::EXT_INST, vec2, &[glsl, spv::FLOOR, low]), None)
    };
    let from = s.val(op::CONVERT_F_TO_S, ivec2, &[first_texel]);
    let texels = s.val(op::CONVERT_F_TO_S, ivec2, &[size]);
    let edge = s.val(op::I_SUB, ivec2, &[texels, ione2]);
    let [from_x, from_y] = [0, 1].map(|k| s.val(op::COMPOSITE_EXTRACT, int, &[from, k]));
    let [low_x, low_y] = [0, 1].map(|k| s.val(op::COMPOSITE_EXTRACT, float, &[low, k]));
    let [high_x, high_y] = [0, 1].map(|k| s.val(op::COMPOSITE_EXTRACT, float, &[high, k]));
    let overlap = |s: &mut Spirv, index: u32, low: u32, high: u32| {
        let begin = s.val(op::CONVERT_S_TO_F, float, &[index]);
        let finish = s.val(op::F_ADD, float, &[begin, f1]);
        let right = s.val(op::EXT_INST, float, &[glsl, spv::FMIN, high, finish]);
        let left = s.val(op::EXT_INST, float, &[glsl, spv::FMAX, low, begin]);
        let width = s.val(op::F_SUB, float, &[right, left]);
        s.val(op::EXT_INST, float, &[glsl, spv::FMAX, width, f0])
    };
    let fetch = |s: &mut Spirv, x: u32, y: u32| {
        let spot = s.val(op::COMPOSITE_CONSTRUCT, ivec2, &[x, y]);
        let inside = s.val(
            op::EXT_INST,
            ivec2,
            &[glsl, spv::SCLAMP, spot, izero2, edge],
        );
        s.val(op::IMAGE_FETCH, vec4, &[picture, inside, spv::LOD, i0])
    };
    let tap = |s: &mut Spirv, width: u32, height: u32, texel: u32| {
        let weight = if filter == Filter::Texel {
            f1
        } else {
            s.val(op::F_MUL, float, &[width, height])
        };
        let rgb = s.val(op::VECTOR_SHUFFLE, vec3, &[texel, texel, 0, 1, 2]);
        let raw_alpha = s.val(op::COMPOSITE_EXTRACT, float, &[texel, 3]);
        let alpha = s.val(op::EXT_INST, float, &[glsl, spv::FCLAMP, raw_alpha, f0, f1]);
        let alpha_weight = s.val(op::F_MUL, float, &[alpha, weight]);
        let clamped =
            |s: &mut Spirv, v: u32| s.val(op::EXT_INST, vec3, &[glsl, spv::FCLAMP, v, zero3, one3]);
        let (linear, cover, excess) = if premultiplied {
            let stored = if srgb_view { srgb.encode(s, rgb) } else { rgb };
            let encoded = clamped(s, stored);
            let alphas = s.val(op::COMPOSITE_CONSTRUCT, vec3, &[alpha, alpha, alpha]);
            let covered = s.val(op::EXT_INST, vec3, &[glsl, spv::FMIN, encoded, alphas]);
            let excess = s.val(op::F_SUB, vec3, &[encoded, covered]);
            let unpremultiplied = s.val(op::F_DIV, vec3, &[covered, alphas]);
            let visible = s.val(op::F_ORD_GREATER_THAN, boolean, &[alpha, f0]);
            let straight = s.val(op::SELECT, vec3, &[visible, unpremultiplied, zero3]);
            let mut linear = srgb.decode(s, straight);
            let mut excess = excess;
            if let Some(hdr) = &hdr {
                debug_assert!(transfer == Transfer::LinearizeSdr);
                linear = hdr.sdr_to_linear(s, linear);
                let linear_excess = srgb.decode(s, excess);
                excess = hdr.sdr_to_linear(s, linear_excess);
            }
            let excess = s.val(op::VECTOR_TIMES_SCALAR, vec3, &[excess, weight]);
            (linear, alpha_weight, Some(excess))
        } else if let Some(hdr) = &hdr {
            let linear = match transfer {
                Transfer::DecodePq => hdr.decode_pq(s, rgb),
                Transfer::PqToSdr => {
                    let decoded = hdr.decode_pq(s, rgb);
                    hdr.linear_to_sdr(s, decoded)
                }
                _ => {
                    debug_assert!(transfer == Transfer::LinearizeSdr);
                    let sdr = if srgb_view { clamped(s, rgb) } else {
                        let encoded = clamped(s, rgb);
                        srgb.decode(s, encoded)
                    };
                    hdr.sdr_to_linear(s, sdr)
                }
            };
            (linear, weight, None)
        } else if srgb_view {
            (clamped(s, rgb), weight, None)
        } else {
            let encoded = clamped(s, rgb);
            (srgb.decode(s, encoded), weight, None)
        };
        let linear = s.val(op::VECTOR_TIMES_SCALAR, vec3, &[linear, cover]);
        Totals {
            linear,
            cover,
            alpha: alpha_weight,
            weight,
            excess,
        }
    };
    let add = |s: &mut Spirv, a: Totals, b: Totals| Totals {
        linear: s.val(op::F_ADD, vec3, &[a.linear, b.linear]),
        cover: s.val(op::F_ADD, float, &[a.cover, b.cover]),
        alpha: s.val(op::F_ADD, float, &[a.alpha, b.alpha]),
        weight: s.val(op::F_ADD, float, &[a.weight, b.weight]),
        excess: a
            .excess
            .zip(b.excess)
            .map(|(x, y)| s.val(op::F_ADD, vec3, &[x, y])),
    };
    let taps = match filter {
        Filter::Texel => Some(1),
        Filter::Aligned(n) | Filter::Area(n) => Some(n),
        Filter::AreaLoop => None,
        Filter::Bilinear => unreachable!("bilinear sampling returned above"),
    };
    let totals = if let Some(taps) = taps {
        let mut sum: Option<Totals> = None;
        let offsets = &steps[..taps as usize];
        let mut accumulate = |s: &mut Spirv, width, height, texel| {
            let one = tap(s, width, height, texel);
            sum = Some(match sum {
                Some(before) => add(s, before, one),
                None => one,
            });
        };
        let axis_taps = |s: &mut Spirv, axis, from, low, high| {
            let mut taps = Vec::with_capacity(offsets.len());
            for (i, &offset) in offsets.iter().enumerate() {
                let index = s.val(op::I_ADD, int, &[from, offset]);
                let width = if let Some([first, full, last]) = spans {
                    let span = match i {
                        0 => first,
                        i if i + 1 == offsets.len() => last,
                        _ => full,
                    };
                    s.val(op::COMPOSITE_EXTRACT, float, &[span, axis])
                } else if filter == Filter::Texel {
                    f1
                } else {
                    overlap(s, index, low, high)
                };
                taps.push((index, width));
            }
            taps
        };
        let columns = axis_taps(&mut s, 0, from_x, low_x, high_x);
        let rows = axis_taps(&mut s, 1, from_y, low_y, high_y);
        let check_empty = premultiplied && spans.is_some();
        let mut samples = Vec::new();
        for (y, height) in rows {
            for &(x, width) in &columns {
                let texel = fetch(&mut s, x, y);
                if check_empty {
                    samples.push((width, height, texel));
                } else {
                    accumulate(&mut s, width, height, texel);
                }
            }
        }
        // A zero premultiplied overlay contributes nothing to either blend equation.
        // Include RGB: even at zero alpha a texel can carry additive colour.
        if check_empty {
            let mut bits = i0;
            for &(_, _, texel) in &samples {
                for channel in 0..4 {
                    let value = s.val(op::COMPOSITE_EXTRACT, float, &[texel, channel]);
                    let raw = s.val(op::BITCAST, int, &[value]);
                    bits = s.val(op::BITWISE_OR, int, &[bits, raw]);
                }
            }
            let empty = s.val(op::I_EQUAL, boolean, &[bits, i0]);
            let skip = s.id();
            let shade = s.id();
            s.op(op::SELECTION_MERGE, &[shade, 0]);
            s.op(op::BRANCH_CONDITIONAL, &[empty, skip, shade]);
            s.op(op::LABEL, &[skip]);
            s.op(op::KILL, &[]);
            s.op(op::LABEL, &[shade]);
        }
        for (width, height, texel) in samples {
            accumulate(&mut s, width, height, texel);
        }
        sum.expect("at least one tap")
    } else {
        let ([row, column], [sum_linear, sum_cover, sum_alpha, sum_weight], sum_excess) =
            locals.expect("declared for the loop");
        let high_ceil = s.val(op::EXT_INST, vec2, &[glsl, spv::CEIL, high]);
        let past = s.val(op::CONVERT_F_TO_S, ivec2, &[high_ceil]);
        let to = s.val(op::I_SUB, ivec2, &[past, ione2]);
        let [to_x, to_y] = [0, 1].map(|k| s.val(op::COMPOSITE_EXTRACT, int, &[to, k]));
        s.op(op::STORE, &[row, from_y]);
        for (sum, zero) in [
            (sum_linear, zero3),
            (sum_cover, f0),
            (sum_alpha, f0),
            (sum_weight, f0),
            (sum_excess, zero3),
        ] {
            s.op(op::STORE, &[sum, zero]);
        }
        let [row_head, row_test, row_body, row_next, row_done] = [(); 5].map(|_| s.id());
        let [
            column_head,
            column_test,
            column_body,
            column_next,
            column_done,
        ] = [(); 5].map(|_| s.id());
        s.op(op::BRANCH, &[row_head]);
        s.op(op::LABEL, &[row_head]);
        s.op(op::LOOP_MERGE, &[row_done, row_next, 0]);
        s.op(op::BRANCH, &[row_test]);
        s.op(op::LABEL, &[row_test]);
        let y = s.val(op::LOAD, int, &[row]);
        let more_rows = s.val(op::S_LESS_THAN_EQUAL, boolean, &[y, to_y]);
        s.op(op::BRANCH_CONDITIONAL, &[more_rows, row_body, row_done]);
        s.op(op::LABEL, &[row_body]);
        let height = overlap(&mut s, y, low_y, high_y);
        s.op(op::STORE, &[column, from_x]);
        s.op(op::BRANCH, &[column_head]);
        s.op(op::LABEL, &[column_head]);
        s.op(op::LOOP_MERGE, &[column_done, column_next, 0]);
        s.op(op::BRANCH, &[column_test]);
        s.op(op::LABEL, &[column_test]);
        let x = s.val(op::LOAD, int, &[column]);
        let more_columns = s.val(op::S_LESS_THAN_EQUAL, boolean, &[x, to_x]);
        s.op(
            op::BRANCH_CONDITIONAL,
            &[more_columns, column_body, column_done],
        );
        s.op(op::LABEL, &[column_body]);
        let texel = fetch(&mut s, x, y);
        let width = overlap(&mut s, x, low_x, high_x);
        let one = tap(&mut s, width, height, texel);
        let mut store_sum = |sum: u32, ty: u32, add: u32| {
            let before = s.val(op::LOAD, ty, &[sum]);
            let after = s.val(op::F_ADD, ty, &[before, add]);
            s.op(op::STORE, &[sum, after]);
        };
        store_sum(sum_linear, vec3, one.linear);
        store_sum(sum_cover, float, one.cover);
        store_sum(sum_alpha, float, one.alpha);
        store_sum(sum_weight, float, one.weight);
        if let Some(excess) = one.excess {
            store_sum(sum_excess, vec3, excess);
        }
        s.op(op::BRANCH, &[column_next]);
        s.op(op::LABEL, &[column_next]);
        let next_x = s.val(op::I_ADD, int, &[x, i1]);
        s.op(op::STORE, &[column, next_x]);
        s.op(op::BRANCH, &[column_head]);
        s.op(op::LABEL, &[column_done]);
        s.op(op::BRANCH, &[row_next]);
        s.op(op::LABEL, &[row_next]);
        let next_y = s.val(op::I_ADD, int, &[y, i1]);
        s.op(op::STORE, &[row, next_y]);
        s.op(op::BRANCH, &[row_head]);
        s.op(op::LABEL, &[row_done]);
        Totals {
            linear: s.val(op::LOAD, vec3, &[sum_linear]),
            cover: s.val(op::LOAD, float, &[sum_cover]),
            alpha: s.val(op::LOAD, float, &[sum_alpha]),
            weight: s.val(op::LOAD, float, &[sum_weight]),
            excess: premultiplied.then(|| s.val(op::LOAD, vec3, &[sum_excess])),
        }
    };
    let reciprocal = |s: &mut Spirv, v: u32| {
        let positive = s.val(op::F_ORD_GREATER_THAN, boolean, &[v, f0]);
        let inverse = s.val(op::F_DIV, float, &[f1, v]);
        s.val(op::SELECT, float, &[positive, inverse, f0])
    };
    let per_cover = reciprocal(&mut s, totals.cover);
    let per_weight = reciprocal(&mut s, totals.weight);
    let mean_linear = s.val(op::VECTOR_TIMES_SCALAR, vec3, &[totals.linear, per_cover]);
    let mean_alpha = s.val(op::F_MUL, float, &[totals.alpha, per_weight]);
    let mean = if transfer.writes_srgb() {
        srgb.encode(&mut s, mean_linear)
    } else {
        mean_linear
    };
    let corrected = graded.as_ref().map(|graded| {
        let linear = graded.linear(&mut s, mean_linear);
        let encoded = srgb.encode(&mut s, linear);
        graded.encoded(&mut s, encoded)
    });
    let shown = match totals.excess {
        Some(excess) => {
            let mean_excess = s.val(op::VECTOR_TIMES_SCALAR, vec3, &[excess, per_weight]);
            let scaled = s.val(op::VECTOR_TIMES_SCALAR, vec3, &[mean, mean_alpha]);
            s.val(op::F_ADD, vec3, &[scaled, mean_excess])
        }
        None => mean,
    };
    let out = s.val(op::COMPOSITE_CONSTRUCT, vec4, &[corrected.unwrap_or(shown), mean_alpha]);
    let out = keyed(&mut s, out, shown);
    s.op(op::STORE, &[color, out]);
    s.op(op::RETURN, &[]);
    s.op(op::FUNCTION_END, &[]);
    s.finish()
}
pub fn generate(){
 let write=|name:String,v:Vec<u32>|std::fs::write(format!("./{}.spv",name),v.iter().flat_map(|i|i.to_le_bytes()).collect::<Vec<_>>()).unwrap();
 write("vert".into(),vertex_spirv());
 write("plain".into(),pixel_spirv(None));
 write("combine".into(),pixel_spirv(Some(Output::Hdr10)));
 write("encode".into(),fragment_spirv(false,false,Filter::Bilinear,Transfer::EncodePq,None));
 for (i,k) in plane_filters(true).enumerate(){
  write(format!("grid{}",i),fragment_spirv(false,false,k,Transfer::DecodePq,None));
  write(format!("overlay{}",i),fragment_spirv(false,true,k,Transfer::DecodePq,None));
  write(format!("ui{}",i),fragment_spirv(false,true,k,Transfer::LinearizeSdr,None));
  write(format!("srgb{}",i),fragment_spirv(true,true,k,Transfer::LinearizeSdr,None));
 }
}
}
fn main(){pv::generate()}

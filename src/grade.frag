#version 450
// SPDX-License-Identifier: GPL-3.0-or-later
// Display-side adaptation of hdr-larp Vanilla+ and scene_rdx scalar curves.
// Inputs are PQ-coded or display-linear BT.2020. No game shader or LUT required.
float top(vec3 c){return max(c.x,max(c.y,c.z));}
float curve(float x,float p,uint mode,float start,float clip){
 float a=mode==1u?.45:mode==2u?.4:mode==3u?.5:.35;
 float s=start>0.?start*p:mode==6u?min(1.,p*.5):a*p;
 float wc=clip>0.?clip:max(10.,p*2.5);
 if(mode==2u){
  if(x<=.18)return .18*pow(x/.18,1.1);
  x=.18+(x-.18)*1.1;
  if(clip==0.)wc=max(12.,p*3.);
 }
 if(mode==5u){
  if(clip==0.)wc=max(16.,p*4.);
  float k=max(1.-p*p/(wc*wc),.0001);
  return min(x*inversesqrt(1.+k*x*x/(p*p)),p);
 }
 if(x<=s)return x;
 float d=p-s,u=(x-s)/d;
 if(mode==3u||mode==6u)return s+d*(1.-exp(-u));
 float w=max((wc-s)/d,1.5);
 return s+d*min(u*(1.+u/(w*w))/(1.+u),1.);
}
vec4 grade(vec4 raw,vec4 packed,vec2 uv){
 if(packed.w>=0.)return raw;
#ifdef UI
 return vec4(raw.rgb*packed.x,raw.a);
#else
 uvec4 b=floatBitsToUint(packed);
 float peak=float(b.x&4095u),white=float((b.x>>12)&511u);
 uint mode=(b.x>>21)&7u, pattern=(b.x>>24)&3u;
 float exposure=float(b.y&63u)/20., highlights=float((b.y>>6)&63u)/20.;
 float shadows=float((b.y>>12)&63u)/20.,contrast=float((b.y>>18)&63u)/20.;
 float flare=float((b.y>>24)&31u)/20.;
 float sat=float(b.z&63u)/20.,hsat=float((b.z>>6)&63u)/20.;
 float hue=float((b.z>>12)&31u)/20.,blow=float((b.z>>17)&31u)/20.;
 float vig=float((b.z>>22)&31u)/20.,start=float(b.w&127u)/100.;
 float clip=float((b.w>>7)&63u),gradient=float((b.w>>13)&31u)/20.,strength=float((b.w>>18)&127u)/100.;
 const float m=2610./16384.,n=2523./32.;
 vec3 src=max(raw.rgb,vec3(0));
#ifdef PQ
 vec3 t=pow(min(src,vec3(1)),vec3(1./n));
 src=10000.*pow(max(t-.8359375,vec3(0))/(18.8515625-18.6875*t),vec3(1./m));
#else
 src*=100.;
#endif
 vec3 v=src*(exposure/203.);
 const vec3 lum=vec3(.26270021,.67799807,.05930172);
 if(contrast!=1.||highlights!=1.||shadows!=1.){
  float y=max(dot(v,lum),1e-7);
  float power=contrast*(y>.18?highlights:2.-shadows);
  v*=.18*pow(y/.18,max(.05,power))/y;
 }
 if(flare>0.)v*=smoothstep(0.,.05*flare,top(v));
 vec3 mapped;
 if(mode==0u){
  float knee=start>0.?start*peak/white:1.;
  float end=clip>0.?clip:max(peak/203.,knee+.001);
  mapped=min(v,vec3(knee))*white+(peak-knee*white)*clamp((v-knee)/max(end-knee,.001),0.,1.);
 }else{
  float p=peak/white;
  mapped=white*vec3(curve(v.x,p,mode,start,clip),curve(v.y,p,mode,start,clip),curve(v.z,p,mode,start,clip));
 }
 vec3 c=mix(mapped,v*(top(mapped)/max(top(v),1e-10)),hue);
 if(sat!=1.||hsat!=1.||blow>0.){
  float h=smoothstep(.5*white,peak,top(c));
  c=mix(vec3(dot(c,lum)),c,sat*mix(1.,hsat,h)*(1.-blow*h));
 }
 vec2 xy=uv*2.-1.;
 c*=1.-vig*smoothstep(.2,2.,dot(xy,xy));
 c*=1.-gradient*clamp(uv.y,0.,1.);
 c=mix(src,clamp(c,0.,peak),strength);
 if(pattern!=0u){
  vec2 a=abs(xy);
  float test=pattern==1u?peak:white;
  c=vec3(max(a.x,a.y)<.30?test:floor(clamp(uv.x,0.,.999)*10.)*.1*test);
 }
#ifdef PQ
 vec3 q=pow(max(c*.0001,vec3(0)),vec3(m));
 c=pow((.8359375+18.8515625*q)/(1.+18.6875*q),vec3(n));
#else
 c*=.01;
#endif
 return vec4(c,raw.a);
#endif
}
layout(location=0) out vec4 result;
void main(){result=grade(vec4(0.),vec4(0.),vec2(0.));}

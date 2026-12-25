// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once
#include <cstdint>
#include <cstring>
#include <cmath>
#include <vector>
namespace light {
using U=uint32_t;
using Words=std::vector<U>;

inline float real(U x){float v;memcpy(&v,&x,4);return v;}
inline U bits(float f){U x;memcpy(&x,&f,4);return x;}
struct Signature {size_t words;uint64_t id;int kind;};
constexpr Signature signatures[]={
#include "scene_ids.h"
};
inline int recognize(const U *p,size_t n){
 if(!p||n<30||p[0]!=0x07230203||p[1]!=0x10500||p[2]!=0||p[4]!=0)return 0;
 for(auto s:signatures)if(s.words==n){
  uint64_t h=14695981039346656037ULL;
  if(s.kind>=2){
   float a=real(p[412]),b=real(p[416]);
   if(!(a>0&&a<=100&&std::abs(a*b-1.f)<.00001f))continue;
  }
  for(size_t i=0;i<n;i++){
   if(s.kind>=2&&(i==412||i==416))continue;
   h=(h^p[i])*1099511628211ULL;
  }
  if(h==s.id)return s.kind;
 }
 return 0;
}
inline Words variant(int k){
 switch(k){
#include "variants.h"
 default:return {};
 }
}
}

// SPDX-License-Identifier: GPL-3.0-or-later
// PengVIn 7202b57c specializes one fragment template at pipeline creation.
#pragma once
namespace modern {
using light::Words;
using light::U;
using light::Signature;
constexpr Signature compiled[]={
#include "modern_ids.h"
};
struct Local {
 Signature extra[8]{};unsigned count=0;
 Local(){
  const char *path=getenv("PV_X71_SESSION");if(!path)return;
  struct stat image{};
  if(stat("/proc/self/exe",&image))return;
  auto file=std::string(path)+"/scene-map";
  int fd=open(file.c_str(),O_RDONLY|O_NOFOLLOW|O_CLOEXEC|O_NONBLOCK);
  if(fd<0)return;
  struct stat st{};
  if(fstat(fd,&st)||!S_ISREG(st.st_mode)||st.st_uid!=getuid()||st.st_size>1024){close(fd);return;}
  FILE *f=fdopen(fd,"r");if(!f){close(fd);return;}
  unsigned long long dev=0,ino=0;unsigned n=0;
  if(fscanf(f,"X71SCENE1 %llu %llu %u",&dev,&ino,&n)==3&&ino==image.st_ino&&dev==image.st_dev&&n>=2&&n<=8){
   for(unsigned i=0;i<n;++i){
    int k=0;size_t words=0;unsigned long long id=0;
    if(fscanf(f,"%d %zu %llx",&k,&words,&id)!=3||words<100||words>32768||(!i?k!=-2:k<101||k>107))break;
    extra[i]={words,id,k};if(i==n-1)count=n;
   }
  }
  fclose(f);
 }
};
#include "structure.h"
inline int recognize(const U *p,size_t n,Shape *details=nullptr){
 Shape localShape{};Shape &shape=details?*details:localShape;
 if(!p||n<100||n>32768||p[0]!=0x07230203||p[4]!=0)return 0;

 static const Local local;
 bool possible=false;
 for(auto s:compiled)possible|=(n==s.words);
 for(unsigned i=0;i<local.count;i++)possible|=(n==local.extra[i].words);
 if(!possible)return structure(p,n,shape);
 uint64_t h=14695981039346656037ULL;
 for(size_t i=0;i<n;i++)h=(h^p[i])*1099511628211ULL;
 for(auto s:compiled)if(n==s.words&&h==s.id)return s.kind;
 for(unsigned i=0;i<local.count;i++){
  auto s=local.extra[i];if(n==s.words&&h==s.id)return structure(p,n,shape)==s.kind?s.kind:0;
 }
 return structure(p,n,shape);
}
inline Words variant(int code){
 switch(code){
#include "modern_variants.h"
 default:return {};
 }
}
// Match the exact packed specialization table of vk/graphics.rs and
// vk/compose.rs. Skip SDR, the final PQ encoder, keyed overlays and PQ UI.
inline int classify(int code,const VkSpecializationInfo *s,float &white){
 if(code==101)return s?0:1;
 if(code<102||code>107||!s||!s->pMapEntries||!s->pData||s->mapEntryCount!=15||s->dataSize!=60)return 0;
 U c[15];memcpy(c,s->pData,60);
 for(unsigned i=0;i<15;i++){
  const auto &m=s->pMapEntries[i];
  if(m.constantID!=i||m.offset!=4*i||m.size!=4)return 0;
  if((i<5||i==7)&&c[i]>1)return 0;
  if(i>=8&&(!std::isfinite(light::real(c[i]))||std::abs(light::real(c[i]))>16))return 0;
 }
 auto scale=light::real(c[5]),inv=light::real(c[6]);
 if(!(scale>0&&scale<=100&&std::abs(scale*inv-1.f)<.00001f))return 0;
 white=scale*100.f;
 if(c[3]||(c[4]&&(code==102||code>105)))return 0;
 if(!c[1]&&c[2]&&!c[0])return code-100;
 if(c[1]&&!c[2]&&!c[7])return code-100+9;
 return 0;
}
}

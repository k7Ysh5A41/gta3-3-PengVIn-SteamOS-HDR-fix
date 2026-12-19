// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once
#include <stdint.h>
#include <stdio.h>
#include <string.h>
enum {CURVE, PEAK, PAPER, UI_NITS, EXPOSURE, HIGHLIGHTS, SHADOWS, CONTRAST, SAT, HSAT,
      HUE, FLARE, BLOWOUT, SHOULDER, CLIP, VIGNETTE, GRADIENT, STRENGTH, PATTERN, ENABLED, NCTRL};
typedef struct {int v[NCTRL];} Tuning;
typedef struct {int lo,hi,step;} Range;
static const Tuning baseline={{0,420,350,0,100,100,100,100,100,100,75,0,0,0,0,0,0,100,0,1}};
static const Range bounds[NCTRL]={
 {0,6,1},{200,4000,5},{80,500,5},{0,500,5},
 {0,200,5},{0,200,5},{0,200,5},{0,200,5},{0,200,5},{0,200,5},
 {0,100,5},{0,100,5},{0,100,5},{0,80,1},{0,50,1},{0,100,5},{0,100,5},{0,100,5},{0,2,1},{0,1,1}};
static inline int floorValue(int i){return i==UI_NITS?50:i==SHOULDER?15:i==CLIP?4:0;}
static inline int validTuning(const Tuning *s){
 for(int i=0;i<NCTRL;i++){
  int v=s->v[i];Range b=bounds[i];
  if(v<b.lo||v>b.hi||(v-b.lo)%b.step||(v&&v<floorValue(i)))return 0;
 }
 return s->v[PAPER]<s->v[PEAK];
}
static inline int loadTune(const char *path,Tuning *s){
 FILE *f=fopen(path,"rb"); if(!f)return 0;
 Tuning t; int ok=fread(&t,sizeof t,1,f)==1 && fgetc(f)==EOF && validTuning(&t);
 fclose(f);if(ok)*s=t;return ok;
}
// The compositor always supplies 48 bytes. Only an unused, zero colour key can
// carry these parameters. Normal finite floats, negative tolerance disables keying.
static inline void encodeTune(const Tuning *t,uint32_t *p){
 const int *v=t->v;
 p[0]=0x20000000u|v[PEAK]|(v[PAPER]<<12)|(v[CURVE]<<21)|(v[PATTERN]<<24);
 p[1]=0x20000000u|v[EXPOSURE]/5|((v[HIGHLIGHTS]/5)<<6)|((v[SHADOWS]/5)<<12)|((v[CONTRAST]/5)<<18)|((v[FLARE]/5)<<24);
 p[2]=0x20000000u|v[SAT]/5|((v[HSAT]/5)<<6)|((v[HUE]/5)<<12)|((v[BLOWOUT]/5)<<17)|((v[VIGNETTE]/5)<<22);
 p[3]=0xa0000000u|v[SHOULDER]|(v[CLIP]<<7)|((v[GRADIENT]/5)<<13)|(v[STRENGTH]<<18);
}

// SPDX-License-Identifier: GPL-3.0-or-later
// Included inside modern::. This is a recognizer for the PengVIn compositor,
// not a general SPIR-V validator. Called only after vkCreateShaderModule succeeds.
// Entry names, IDs, type and decoration operands all come from bounded words.
// Ignore compiler, ID numbering, debug information and instruction ordering
// within decoration sets. No filenames, strings, code or constants are logged.
struct Shape {
 U stage=9, specs=0, fetch=0, loops=0, functions=0;
 bool candidate=false;
};
inline int structure(const U *p,size_t n,Shape &s){
 constexpr U ONE=0x3f800000;
 if(!p||n<100||n>32768||p[0]!=0x07230203||p[1]<0x10000||p[1]>0x10600||
    (p[1]&255)||p[3]<11||p[3]>=1000000||p[4]||p[n-1]!=0x10038)return 0;
 U spec[15]{},mask=0,done=0,storage[10]{},block=0,loc=0,builtin=0,
   set=0,binding=0,sampler=0,source=0,image=0,sampled=0,offsets[4]{},offsetMask=0,
   pushStruct=0,cap=0,ends=0,converts=0,dots=0,shift=0,andOp=0,mix=0,
   discards=0,stores=0,labels=0,arrays=0,constants=0,num[64]{},id[64]{},ft=0,bt=0;
 for(size_t pos=5;pos<n;){
  const U w=p[pos]>>16,op=p[pos]&65535;
  if(!w||w>n-pos)return 0;
  const U *a=p+pos+1;pos+=w;
  switch(op){
   case 15: // OpEntryPoint "main"
    if(w<5||s.stage!=9||(a[0]!=0&&a[0]!=4)||a[2]!=0x6e69616d||a[3])return 0;
    s.stage=a[0];break;
   case 17:if(w!=2||a[0]!=1)return 0;cap++;break;
   case 12:if(w<5)return 0;mix+=(a[3]==46);break;
   case 20:if(w!=2)return 0;bt=a[0];break;
   case 22:if(w!=3||a[1]!=32)return 0;ft=a[0];break;
   case 25: // one floating-point, non-array, non-MSAA 2D image
    if(w!=9||!ft||a[1]!=ft||a[2]!=1||a[3]||a[4]||a[5]||a[6]!=1||a[7]||image)return 0;
    image=a[0];break;
   case 27:if(w!=3||a[1]!=image||!image||sampled)return 0;sampled++;break;
   case 28:
    if(w!=4)return 0;
    for(U j=0;j<constants;j++)if(id[j]==a[2]&&num[j]<=25)arrays|=1u<<num[j];
    break;
   case 43:
    if(w!=4||constants==64)return 0;
    id[constants]=a[1];num[constants++]=a[2];break;
   case 48:return 0; // no true defaults
   case 49:case 50:{
    if(w!=(op==49?3u:4u))return 0;
    U k=0;while(k<15&&spec[k]!=a[1])k++;
    if(k==15||(done&(1u<<k)))return 0;
    if(k<=4||k==7){if(op!=49||!bt||a[0]!=bt)return 0;}
    else if(op!=50||!ft||a[0]!=ft||a[2]!=((k==11||k==13)?0:ONE))return 0;
    done|=1u<<k;break;
   }
   case 54:s.functions++;break;
   case 56:if(w!=1)return 0;ends++;break;
   case 59:{
    if(w<4)return 0;
    U k=a[2];if(k==7)break; // local
    if(k!=0&&k!=1&&k!=3&&k!=9)return 0;
    storage[k]++;if(k==0)sampler=a[1];if(k==1)source=a[1];break;
   }
   case 62:stores++;break;
   case 71:
    if(w<3||!a[0])return 0;
    if(a[1]==2){block++;break;}
    if(a[1]==0||a[1]==42)break; // RelaxedPrecision, NoContraction
    if(w!=4)return 0;
    switch(a[1]){
     case 1:if(a[2]>=15||spec[a[2]])return 0;
      spec[a[2]]=a[0];mask|=1u<<a[2];s.specs++;s.candidate|=(s.specs>=14);break;
     case 11:if(builtin||(a[2]!=15&&a[2]!=42))return 0;
      builtin=a[0];s.candidate=(a[2]==42?s.stage==0:s.stage==4);
      if(!s.candidate)return 0;
      break;
     case 30:if(a[2])return 0;loc++;break;
     case 33:if(a[2]||binding)return 0;binding=a[0];break;
     case 34:if(a[2]||set)return 0;set=a[0];break;
     default:return 0;
    }break;
   case 72:
    if(w!=5)return 0;
    if(a[2]==11&&s.stage==0)break;
    if(a[2]!=35||a[1]>=4||(offsetMask&(1u<<a[1]))||(pushStruct&&pushStruct!=a[0]))return 0;
    pushStruct=a[0];offsets[a[1]]=a[3];offsetMask|=1u<<a[1];break;
   case 95:s.fetch++;break;
   case 110:converts++;break;
   case 148:dots++;break;
   case 195:shift++;break;
   case 199:andOp++;break;
   case 246:s.loops++;break;
   case 248:labels++;break;
   // Only multi-tap filters can discard a fully transparent aligned overlay.
   case 252:case 4416:case 5380:discards++;break;
   case 87:case 88:case 89:case 90:case 91:case 92:case 93:case 94:
   case 96:case 97:case 98:case 99:return 0;
  }
 }
 if(cap!=1||storage[1]!=1||!ends||ends!=s.functions||done!=mask)return 0;
 auto has=[&](U x){for(U j=0;j<constants;j++)if(num[j]==x)return true;return false;};
 if(s.stage==0){
  if(discards||s.functions!=1||labels!=1||image||storage[0]||storage[3]!=2||storage[9]!=1||
     mask||builtin!=source||!builtin||block!=2||loc!=1||offsetMask!=1||offsets[0]||
     s.fetch||mix!=1||shift!=1||andOp!=1||stores<2||stores>4||constants>6||
     !has(0)||!has(1)||!has(ONE)||!has(0x40000000))return 0;
  return -2; // quad.vert, excludes CUT and WARP
 }
 if(s.stage!=4||storage[3]!=1||storage[0]!=1||!sampler||binding!=sampler||set!=sampler||!image||!sampled)return 0;
 if(!mask){
  if(discards||s.functions!=1||labels!=1||storage[9]||block||offsetMask||loc!=1||!builtin||builtin!=source||
     s.fetch!=1||converts!=1||stores<1||stores>3||constants>8||!has(0)||!has(3)||!has(ONE))return 0;
  for(U j=0;j<constants;j++)switch(num[j]){
   case 0:case 3:case ONE:case 1042489344:case 1117630464:case 1062600704:case 1100402688:case 1100316672:break;
   default:return 0;
  }
  return 101; // pixel.frag, excludes CUT, COMBINE and HDR COMBINE
 }
 if(storage[9]!=1||builtin||block!=1||loc!=2||dots<8||!stores||s.functions>15)return 0;
 int kind=0;
 if(s.fetch==1){
  if(!s.loops&&!arrays)kind=102;
  if(s.loops==2&&!arrays)kind=107;
  if(s.loops==3)for(U t=2;t<=5;t++)if(arrays==((1u<<t)|(1u<<(t*t))))kind=101+t;
 }else if(!s.loops){
  for(U t=2;t<=5;t++)if(s.fetch==t*t)kind=101+t;
 }
 if(discards!=unsigned(kind>=103&&kind<=106))return 0;
 if(!kind||(mask!=0x7fff&&!((kind==102||kind==107)&&mask==0x7fef)))return 0;
 bool full=offsetMask==15&&!offsets[0]&&offsets[1]==16&&offsets[2]==24&&offsets[3]==32;
 bool pruned=kind==102&&offsetMask==3&&offsets[0]==24&&offsets[1]==32;
 if(!full&&!pruned)return 0;
 // PQ, sRGB, 709, 2020 and luma constants shared by the original filters.
 constexpr U colour[]={994913820,1010485009,1011862956,1015437643,1025879782,1026644823,1029785518,1032684621,1033100696,1033798545,1035221336,1046066128,1051236866,1054168405,1059102025,1060575065,1062600704,1063601675,1064002650,1064478574,1065814589,1066348944,1066468062,1070893892,1075419546,1086906475,1095678034,1100316672,1100402688,1120403456,3154640057,3163887659,3180664875,3184396127,3187617353,3205917940};
 for(U value:colour)if(!has(value))return 0;
 return kind;
}

// SPDX-License-Identifier: GPL-3.0-or-later
#include <math.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <arpa/inet.h>
#include <zlib.h>
#include <JXRGlue.h>
#define OK(x) do{if((x)<0){fprintf(stderr,"JXR error %d\n",__LINE__);return 1;}}while(0)
static int jxr(char *path,int w,int h,void *data){
 struct WMPStream *s=0; PKImageEncode *e=0;
 CWMIStrCodecParam p={0};
 p.cfColorFormat=YUV_444;p.bdBitDepth=BD_LONG;p.olOverlap=OL_NONE;
 p.bfBitstreamFormat=FREQUENCY;p.sbSubband=SB_ALL;p.uiDefaultQPIndex=1;
 p.uAlphaMode=2;p.uiDefaultQPIndexAlpha=1;
 OK(CreateWS_File(&s,path,"wb"));OK(PKImageEncode_Create_WMP(&e));
 OK(e->Initialize(e,s,&p,sizeof p));
 OK(e->SetPixelFormat(e,GUID_PKPixelFormat64bppRGBAHalf));
 OK(e->SetSize(e,w,h));OK(e->SetResolution(e,96,96));
 OK(e->WritePixels(e,h,data,w*8));OK(e->Release(&e));return 0;
}
static void chunk(FILE *f,const char *id,void *b,uint32_t n){
 uint32_t len=htonl(n),crc=crc32(0,(void*)id,4);
 fwrite(&len,4,1,f);fwrite(id,1,4,f);
 if(n){fwrite(b,1,n,f);crc=crc32(crc,b,n);}
 crc=htonl(crc);fwrite(&crc,4,1,f);
}
static int png(char *path,int w,int h,unsigned char *data){
 unsigned long size=(w*3+1UL)*h,n=compressBound(size);
 unsigned char *z=malloc(n);if(!z||compress2(z,&n,data,size,3)!=Z_OK)return 1;
 FILE *f=fopen(path,"wb");if(!f)return 1;
 fwrite("\211PNG\r\n\032\n",1,8,f);
 uint32_t ih[4]={htonl(w),htonl(h),htonl(0x08020000),0};
 chunk(f,"IHDR",ih,13);chunk(f,"sRGB","\0",1);chunk(f,"IDAT",z,n);chunk(f,"IEND",0,0);
 int bad=ferror(f);return fclose(f)||bad;
}
static double decode(unsigned x){
 double a=pow(x/1023.,32./2523.);
 return 10000*pow(fmax(a-3424./4096.,0)/(2413./128.-2392./128.*a),16384./2610.);
}
int main(int argc,char **argv){
 if(argc!=7)return 2;
 int w=atoi(argv[1]),h=atoi(argv[2]),bgr=atoi(argv[3]);
 if(w<16||h<16||w>8192||h>8192||w*h>34000000)return 2;
 size_t n=(size_t)w*h;
 uint32_t *raw=malloc(n*4);
 _Float16 *rgba=malloc(n*8);unsigned char *rgb=calloc(1,n*3+h);
 FILE *f=fopen(argv[4],"rb");
 if(!raw||!rgba||!rgb||!f||fread(raw,4,n,f)!=n||fgetc(f)!=EOF)return 3;
 fclose(f);
 double pq[1024];unsigned char lut[65536];
 for(int i=0;i<1024;i++)pq[i]=decode(i);
 for(int i=0;i<65536;i++){double t=i/65535.;lut[i]=lround(255*(t<=.0031308?12.92*t:1.055*pow(t,1/2.4)-.055));}
 for(int y=0;y<h;y++){
  unsigned char *row=rgb+y*(3*w+1);row[0]=1;
  for(int x=0;x<w;x++){
   int i=y*w+x;unsigned v=raw[i];
   double r=pq[(v>>(bgr?20:0))&1023],g=pq[(v>>10)&1023],b=pq[(v>>(bgr?0:20))&1023];
   double c[3]={1.660491*r-.587641*g-.072850*b,-.124550*r+1.132900*g-.008350*b,-.018151*r-.100579*g+1.118730*b};
   for(int k=0;k<3;k++)rgba[4*i+k]=c[k]/80.;
   rgba[4*i+3]=1;
   // Shoulder above 101.5 nit. Preserve luminance and hue when reducing out-of-gamut chroma.
   double Y=(.2627*r+.6780*g+.0593*b)/203.;
   double L=Y<=.5?Y:1-.5*exp(-2*(Y-.5)),scale=Y>0?L/Y:1;
   for(int k=0;k<3;k++){
    double d=c[k]/203.-Y;
    if(d>0)scale=fmin(scale,(1-L)/d);
    if(d<0)scale=fmin(scale,-L/d);
   }
   for(int k=0;k<3;k++)row[1+3*x+k]=lut[lround(65535*fmin(1,fmax(0,L+scale*(c[k]/203.-Y))))];
  }
  for(int j=3*w;j>3;j--)row[j]-=row[j-3];
 }
 return jxr(argv[5],w,h,rgba)||png(argv[6],w,h,rgb);
}

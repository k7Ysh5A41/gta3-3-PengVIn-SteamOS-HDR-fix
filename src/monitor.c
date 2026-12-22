// SPDX-License-Identifier: GPL-3.0-or-later
#define _GNU_SOURCE
#include "pengvin_mod.h"
#include <dirent.h>
#include <errno.h>
#include <fcntl.h>
#include <pthread.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <time.h>
#include <unistd.h>
#include "masks.h"

#ifndef ROOT
#define ROOT ""
#endif
enum { CPU, RAM, VRAM, MEMTEMP, HOT, FAN, ROWS };
typedef struct { long long value[ROWS], total[3]; int pwm,mode,hdr,test,signal,next,hz,gamut,pq,light,ui,shot,mirror,source,rec[7]; } Sample;
typedef struct { unsigned long long ticks, idle; } Cpu;
static const Sample empty = {{-1,-1,-1,-1,-1,-1},{1000,-1,-1},-1,-1,-1,-1,-1,-1,-1,-1,-1,-1,-1,0,0,0,{-1,0,0,0,-1,0,0}};

static bool read_line(const char *dir, const char *key, char *buf, size_t cap) {
    char path[512];
    if (snprintf(path,sizeof path,"%s/%s",dir,key) >= (int)sizeof path) return false;
    int fd=open(path,O_RDONLY|O_CLOEXEC);
    if(fd<0) return false;
    ssize_t n=read(fd,buf,cap-1);
    close(fd);
    if(n<=0) return false;
    buf[n]=0; buf[strcspn(buf,"\r\n")]=0;
    return true;
}
static long long num(const char *dir, const char *key) {
    char buf[80], *end;
    if(!read_line(dir,key,buf,sizeof buf)) return -1;
    errno=0;
    long long v=strtoll(buf,&end,0);
    return (errno || end==buf || *end || v<0) ? -1 : v;
}
static bool index_name(const char *s,const char *prefix) {
    size_t n=strlen(prefix);
    return !strncmp(s,prefix,n) && s[n] && !s[n+strspn(s+n,"0123456789")];
}
static void sensors(const char *hw,Sample *s) {
    s->pwm=num(hw,"pwm1");
    s->mode=num(hw,"pwm1_enable");
    s->value[FAN]=num(hw,"fan1_input");
    if(s->value[FAN]>30000) s->value[FAN]=-1;
    for(int n=1;n<=12;n++) {
        char name[48],label[80];
        snprintf(name,sizeof name,"temp%d_label",n);
        if(!read_line(hw,name,label,sizeof label)) continue;
        int row;
        if(!strcasecmp(label,"mem") || !strcasecmp(label,"memory") || !strcasecmp(label,"vram")) row=MEMTEMP;
        else if(!strcasecmp(label,"junction") || !strcasecmp(label,"hotspot") || !strcasecmp(label,"hot spot")) row=HOT;
        else continue;
        snprintf(name,sizeof name,"temp%d_input",n);
        long long v=num(hw,name);
        if(v>0 && v<160000) s->value[row]=(v+500)/1000;
    }
}
static void gpu(Sample *s) {
    const char *base=ROOT "/sys/class/drm";
    DIR *dir=opendir(base);
    if(!dir) return;
    struct dirent *e;
    while((e=readdir(dir))) {
        if(!index_name(e->d_name,"card") || strlen(e->d_name)>16) continue;
        char dev[256],hwdir[280],hw[320],name[80];
        snprintf(dev,sizeof dev,"%s/%.16s/device",base,e->d_name);
        // Never substitute the 7800X3D iGPU for this machine's RX 6950 XT.
        if(num(dev,"vendor")!=0x1002 || num(dev,"device")!=0x73a5) continue;
        s->value[VRAM]=num(dev,"mem_info_vram_used");
        s->total[VRAM]=num(dev,"mem_info_vram_total");
        snprintf(hwdir,sizeof hwdir,"%s/hwmon",dev);
        DIR *d=opendir(hwdir);
        if(d) {
            while((e=readdir(d))) {
                if(!index_name(e->d_name,"hwmon") || strlen(e->d_name)>16) continue;
                snprintf(hw,sizeof hw,"%s/%.16s",hwdir,e->d_name);
                if(read_line(hw,"name",name,sizeof name) && !strcmp(name,"amdgpu")) {
                    sensors(hw,s);
                    break;
                }
            }
            closedir(d);
        }
        break;
    }
    closedir(dir);
}
static Sample sample(Cpu *prev) {
    Sample s=empty;
    char line[512];
    unsigned long long u,n,k,idle,wait,irq,soft,steal;
    if(read_line(ROOT "/proc","stat",line,sizeof line) &&
       sscanf(line,"cpu %llu %llu %llu %llu %llu %llu %llu %llu",
              &u,&n,&k,&idle,&wait,&irq,&soft,&steal)==8) {
        Cpu now={u+n+k+idle+wait+irq+soft+steal,idle+wait};
        if(prev->ticks && now.ticks>prev->ticks && now.idle>=prev->idle) {
            unsigned long long dt=now.ticks-prev->ticks, di=now.idle-prev->idle;
            if(di<=dt) s.value[CPU]=((dt-di)*1000+dt/2)/dt;
        }
        *prev=now;
    } else *prev=(Cpu){0};
    FILE *f=fopen(ROOT "/proc/meminfo","re");
    if(f) {
        long long total=-1,avail=-1;
        while(fgets(line,sizeof line,f)) {
            if(sscanf(line,"MemTotal: %lld",&total)==1) continue;
            if(sscanf(line,"MemAvailable: %lld",&avail)==1) break;
        }
        fclose(f);
        if(total>0 && total<(1LL<<50) && avail>=0 && avail<=total) {
            s.value[RAM]=(total-avail)*1024;
            s.total[RAM]=total*1024;
        }
    }
    const char *folder=getenv("PV_R4_STATUS");
    if(folder && *folder=='/') {
        s.hdr=num(folder,"pv-output");
        s.test=num(folder,"pv-mode");
        s.gamut=num(folder,"pv-matrix");
        s.pq=num(folder,"pv-pq");
        char row[192];
        if(read_line(folder,"rec-status",row,sizeof row)){
            int *v=s.rec;
            if(sscanf(row,"%d%d%d%d%d%d%d",v,v+1,v+2,v+3,v+4,v+5,v+6)!=7)v[0]=-1;
        }
        s.shot=num(folder,"shot-status");
        s.mirror=num(folder,"mirror-status");s.source=num(folder,"mirror-mode");
        s.ui=num(folder,"pv-ui");
        s.light=num(folder,"pv-scene");
        s.hz=num(folder,"pv-hz");
        s.next=num(folder,"pv-vrr");
        s.signal=num(folder,"pv-link");
    }
    gpu(&s);
    return s;
}

// No sysfs/proc I/O inside the input and overlay callbacks.
static pthread_t worker;
static pthread_mutex_t lock=PTHREAD_MUTEX_INITIALIZER;
static pthread_cond_t wake;
static bool done,controls;
static unsigned pending;
static void send_steps(const char *name,unsigned n) {
    const char *folder=getenv("PV_R4_STATUS");
    if(!folder || !*folder) return;
    int d=open(folder,O_DIRECTORY|O_RDONLY|O_CLOEXEC|O_NOFOLLOW);
    if(d<0) return;
    int f=openat(d,name,O_WRONLY|O_APPEND|O_CLOEXEC|O_NOFOLLOW|O_NONBLOCK);
    if(f>=0) {
        const char data[]="++++";
        if(n) (void)write(f,data,n);
        close(f);
    }
    close(d);
}
static unsigned long generation,revision;
static Sample latest;
#include "controls.inc"
static void *loop(void *arg) {
    (void)arg;
    pthread_mutex_lock(&lock);
    for(;;) {
        while(!menu && !done && !pending && !dirty && !recCommand && !shotPending && !mirrorPending) pthread_cond_wait(&wake,&lock);
        if(pending||dirty||recCommand||shotPending||mirrorPending){
            bool snap=shotPending;shotPending=false;
            int preview=mirrorPending?mirrorMode:-1;mirrorPending=false;
            int cmd=recCommand;recCommand=0;
            RecOptions opts=recPrefs,req=queuedPrefs;
            unsigned steps=pending%2;pending=0;
            bool writeNow=dirty,save=request_save;
            Tuning t=tuning;dirty=request_save=false;
            pthread_mutex_unlock(&lock);
            if(preview>=0){
                const char *dir=getenv("PV_R4_STATUS");char path[4096],v='0'+preview;
                if(dir&&snprintf(path,sizeof path,"%s/mirror-mode",dir)<(int)sizeof path)save_bytes(path,&v,1);
            }
            if(snap){const char *dir=getenv("PV_R4_STATUS");char name[4096];if(dir&&snprintf(name,sizeof name,"%s/shot-request",dir)<(int)sizeof name)save_bytes(name,"1",1);}
            if(cmd)recWrite(getenv("PV_R4_STATUS"),++recSeq,cmd,req);
            if(steps)send_steps("steps",steps);
            bool ok=true,disk=true;
            if(writeNow){
                const char *dir=getenv("PV_R4_STATUS"); char path[4096];
                ok=dir&&snprintf(path,sizeof path,"%s/tuning",dir)<(int)sizeof path&&save_tune(path,t);
                if(save){
                    t.v[PATTERN]=0;
                    disk=save_tune(getenv("PV_HDR_PROFILE"),t)&&save_bytes(getenv("PV_REC_PROFILE"),&opts,sizeof opts);
                }
            }
            pthread_mutex_lock(&lock);
            if(!dirty&&writeNow){
                if(!ok)saved=3;
                else if(save)saved=disk?0:2;
                ++revision;
            }
            if(dirty||pending||recCommand||shotPending||mirrorPending)continue;
        }
        if(done)break;
        unsigned long id=generation;
        Cpu prev={0};
        int delay=300;
        while(!done && menu && generation==id) {
            pthread_mutex_unlock(&lock);
            Sample s=sample(&prev);
            pthread_mutex_lock(&lock);
            if(done || !menu || generation!=id) break;
            latest=s; ++revision;
            struct timespec t;
            clock_gettime(CLOCK_MONOTONIC,&t);
            t.tv_nsec+=delay*1000000L;
            t.tv_sec+=t.tv_nsec/1000000000L;
            t.tv_nsec%=1000000000L;
            delay=500;
            while(!done && generation==id && !pthread_cond_timedwait(&wake,&lock,&t)) {}
        }
    }
    pthread_mutex_unlock(&lock);
    return NULL;
}
static bool key(uintptr_t user,uint8_t vk,bool down,uint16_t repeat,uint8_t mods) {
    (void)user;
    if(vk!=PENGVIN_VK_0){
        if(!controls)return false;
        pthread_mutex_lock(&lock);
        bool handled=handle_menu(vk,down,repeat,mods);
        pthread_mutex_unlock(&lock);
        return handled;
    }
    if(controls && (mods==PENGVIN_MOD_CTRL||mods==PENGVIN_MOD_SHIFT||mods==PENGVIN_MOD_ALT)) {
        if(down && !repeat) {
            pthread_mutex_lock(&lock);
            if(mods==PENGVIN_MOD_CTRL) ++pending;
            if(mods==PENGVIN_MOD_SHIFT) {tuning.v[ENABLED]^=1;submit();}
            if(mods==PENGVIN_MOD_ALT) {
                int w=tuning.v[PAPER];
                tuning.v[PAPER]=w<250?250:w<300?300:w<350?350:w<390?390:250;
                if(tuning.v[PAPER]>=tuning.v[PEAK])tuning.v[PAPER]=tuning.v[PEAK]-5;
                submit();
            }
            ++generation;
            pthread_cond_signal(&wake);
            pthread_mutex_unlock(&lock);
        }
        return true;
    }
    return false;
}

// One transparent texture, updated only when the displayed sample changes.
enum { W=402, CW=816, H=714, FG=0xf8fbff, LABEL=0xd4e2f2, DIM=0xa8bdd4,
       AQUA=0x50edd1, SKY=0x6dbaff, LILAC=0xb8a1ff };
static unsigned char pixels[H][CW][4];
static int column;
static void put(int x,int y,unsigned rgb,unsigned alpha) {
    if((unsigned)x>=W || (unsigned)y>=H || !alpha) return;
    unsigned char *p=pixels[y][x+column];
    p[0]=rgb>>16; p[1]=rgb>>8; p[2]=rgb; p[3]=alpha;
}
static void bar(int x,int y,int w,int h,unsigned rgb) {
    for(int j=0;j<h;j++) for(int i=0;i<w;i++) put(x+i,y+j,rgb,255);
}
static void stamp(Label l,int x,int y,unsigned rgb) {
    for(int j=0;j<l.h;j++) for(int i=0;i<l.w;i++)
        put(x+i,y+j,rgb,l.mask[j*l.w+i]);
}
static int right(Label l,int x,int y,unsigned rgb) {
    stamp(l,x-l.w,y,rgb);
    return x-l.w-4;
}
static int number(const char *s,int x,int y,unsigned rgb) {
    for(int i=(int)strlen(s)-1;i>=0;i--) {
        Label g=digits[s[i]=='.'?10:s[i]=='-'?11:s[i]==':'?12:s[i]=='x'?13:s[i]-'0'];
        x-=g.w-4;
        stamp(g,x-2,y,rgb);
    }
    return x-6;
}
static void decimal(char out[32],long long tenths) {
    snprintf(out,32,"%lld.%lld",tenths/10,tenths%10);
}
static void format(const Sample *s,int i,char a[32],char b[32]) {
    long long v=s->value[i], t=i<3?s->total[i]:0;
    b[0]=0;
    if(v<0) strcpy(a,"--");
    else if(i==CPU) decimal(a,v);
    else if(i==RAM || i==VRAM) decimal(a,(long long)(v*(10.0/1073741824.0)+0.5));
    else snprintf(a,32,"%lld",v);
    if((i==RAM || i==VRAM) && t>0) decimal(b,(long long)(t*(10.0/1073741824.0)+0.5));
}
#include "panel.inc"
static void paint(const Sample *s,const Tuning *t,const RecOptions *pref,int sel,int state) {
    column=0;
    memset(pixels,0,sizeof pixels);
    unsigned accents[]={AQUA,SKY,LILAC};
    int unit[]={0,1,1,2,2,3};
    stamp(extra[s->mode==2?1:s->mode==1?2:s->mode==0?3:0],18,272,LABEL);
    int pos=number("255",W-18,272,DIM);
    pos=right(units[4],pos,272,DIM);
    char level[16]="--";
    if(s->pwm>=0 && s->pwm<=255) snprintf(level,sizeof level,"%d",s->pwm);
    number(level,pos,272,FG);
    bar(20,316,W-40,1,0x41526a);
    stamp(extra[4],18,318,LABEL);
    right(extra[s->hdr==1?5:s->hdr==0?6:7],W-18,318,s->hdr==1?AQUA:DIM);
    stamp(linkinfo[0],18,352,LABEL);
    right(linkinfo[s->signal>=0 && s->signal<=2 ? s->signal+1 : 4],W-18,352,s->signal==1?AQUA:DIM);
    stamp(modes[0],18,386,LABEL);
    right(modes[s->test>=0 && s->test<=2 ? s->test+1 : 3],W-18,386,s->test==0?AQUA:DIM);
    stamp(choice[0],18,420,LABEL);
    right(choice[s->next>=0 && s->next<=3?s->next+1:4],W-18,420,s->next==2?AQUA:DIM);
    stamp(rate[0],18,454,LABEL);
    char hz[20]="--";
    if(s->hz>0 && s->hz<20000) snprintf(hz,sizeof hz,"%d.%d",s->hz/10,s->hz%10);
    number(hz,right(rate[1],W-18,454,DIM),454,FG);
    stamp(gamuts[0],18,488,LABEL);
    right(gamuts[s->gamut>=0 && s->gamut<=2?s->gamut+1:4],W-18,488,s->gamut==1?AQUA:DIM);
    stamp(sceneWhite[0],18,522,LABEL);
    if(s->light>0){
        char val[16];snprintf(val,sizeof val,"%d",t->v[PAPER]);
        number(val,right(param[6],W-18,522,DIM),522,AQUA);
    }else right(sceneWhite[s->light==0?1:6],W-18,522,DIM);
    stamp(help[0],18,558,DIM); right(help[1],W-18,558,LABEL);
    stamp(help[2],18,590,DIM); right(help[3],W-18,590,LABEL);
    bar(20,158,W-40,1,0x41526a);
    for(int i=0;i<ROWS;i++) {
        int y=i<3 ? 5+i*49 : 164+(i-3)*36;
        int x=W-18;
        stamp(labels[i],18,y,LABEL);
        char a[32],b[32];
        format(s,i,a,b);
        x=right(units[unit[i]],x,y,DIM);
        if(*b) {
            x=number(b,x,y,DIM);
            x=right(units[4],x,y,DIM);
        }
        number(a,x,y,s->value[i]<0?DIM:FG);
        if(i<3) {
            bar(20,y+40,W-40,4,0x31435b);
            if(s->value[i]>=0 && s->total[i]>0) {
                double f=(double)s->value[i]/s->total[i];
                bar(20,y+40,(int)((W-40)*(f>1?1:f)+0.5),4,accents[i]);
            }
        }
    }
    bar(400,14,2,606,0x30415b);
    bar(18,635,W-18,1,0x41526a);
    int status=s->rec[0];
    if(status<0||status>13)status=12;
    stamp(recState[status],18,647,status==2?0xff827c:status>=5?0xffcb82:AQUA);
    right(recText[s->shot>=1&&s->shot<=3?13+s->shot:12],W-14,647,FG);
    column=CW-W;
    panel(s,t,pref,sel,state);
    bar(0,635,W-18,1,0x41526a);
    char elapsed[64],mb[32];int secs=s->rec[1];
    snprintf(elapsed,sizeof elapsed,"%02d:%02d:%02d",secs/3600,secs/60%60,secs%60);
    stamp(recText[13],15,647,LABEL);number(elapsed,205,647,FG);
    decimal(mb,s->rec[2]);number(mb,right(recText[6],W-14,647,DIM),647,AQUA);
    column=0;
}
static void fallback(const pengvin_overlay_t *o,const Sample *s,float x,float y,float scale) {
    if(!o->text) return;
    static const char *names[]={"CPU","RAM","VRAM","VRAM TEMP","GPU HOTSPOT","GPU FAN"};
    static const char *suffix[]={"%","GiB","GiB","C","C","RPM"};
    for(int i=0;i<ROWS;i++) {
        char a[32],b[32],v[96];
        format(s,i,a,b);
        snprintf(v,sizeof v,"%s%s%s %s",a,*b?" / ":"",b,suffix[i]);
        const char *texts[]={names[i],v};
        for(int j=0;j<2;j++) {
            pengvin_utf8_t t={(const uint8_t*)texts[j],strlen(texts[j])};
            o->text(o->ctx,x+(j?W-20:20)*scale,y+(18+43*i)*scale,t,1.15f*scale,
                    j?1.f:.6f,.95f,1.f,1.f,j?2:0);
        }
    }
}
static uint32_t canvas;
static unsigned long uploaded;
static void drop(const pengvin_overlay_t *o) {
    if(canvas && o->canvas_destroy) o->canvas_destroy(o->ctx,canvas);
    canvas=0; uploaded=0;
}
static void draw(uintptr_t user,const pengvin_overlay_t *o) {
    (void)user;
    if(!o || o->size<offsetof(pengvin_overlay_t,image_add) || o->width<1 || o->height<1) return;
    pthread_mutex_lock(&lock);
    bool active=menu;RecOptions pref=recPrefs;Tuning t=tuning;int sel=cursor,state=saved;
    Sample s=latest;
    unsigned long rev=revision;
    pthread_mutex_unlock(&lock);
    if(!active) { if(canvas) drop(o); return; }
    float z=o->height/1440.f;
    if(z<.75f) z=.75f;
    if(z*(CW+40)>o->width) z=(float)o->width/(CW+40);
    if(z*(H+40)>o->height) z=(float)o->height/(H+40);
    float x=o->width-(CW+20)*z,y=o->height-(H+20)*z;
    if(o->rect) o->rect(o->ctx,x,y,CW*z,H*z,.032f,.055f,.095f,.91f,12*z);
    if(o->canvas_create && o->canvas_update && o->canvas_draw && o->canvas_destroy) {
        if(!canvas) canvas=o->canvas_create(o->ctx,CW,H);
        if(canvas && uploaded!=rev) {
            paint(&s,&t,&pref,sel,state);
            if(o->canvas_update(o->ctx,canvas,&pixels[0][0][0],sizeof pixels,CW*4)) uploaded=rev;
            else drop(o);
        }
        if(canvas && o->canvas_draw(o->ctx,canvas,x,y,CW*z,H*z,1,1,1,1)) return;
        drop(o);
    }
    fallback(o,&s,x,y,z);
}
static void finish(uintptr_t user) {
    (void)user;
    pthread_mutex_lock(&lock);
    done=true;
    pthread_cond_signal(&wake);
    pthread_mutex_unlock(&lock);
    pthread_join(worker,NULL);
    pthread_cond_destroy(&wake);
}
__attribute__((visibility("default")))
bool pengvin_mod_entry(const pengvin_host_api_t *host,pengvin_mod_callbacks_t *cb) {
    if(!host || !cb || host->abi_version!=PENGVIN_MOD_ABI_VERSION ||
       host->size<sizeof(*host)) return false;
    controls=getenv("PV_R4_SWITCH")!=NULL; pending=0;
    menu=request_save=false;cursor=0;memset(held,0,sizeof held);
    tuning=baseline;
    const char *profile=getenv("PV_HDR_PROFILE");
    saved=profile&&loadTune(profile,&tuning)?0:1;
    const char *prev=getenv("PV_HDR_PREVIOUS");
    if(saved&&prev&&loadTune(prev,&tuning))saved=0;
    tuning.v[PATTERN]=0;dirty=controls; done=false;shotPending=mirrorPending=false;mirrorLast=1;mirrorMode=0;recSeq=recCommand=0;loadRecordOptions(); generation=revision=uploaded=canvas=0; latest=empty;
    pthread_condattr_t attr;
    if(pthread_condattr_init(&attr)) return false;
    int err=pthread_condattr_setclock(&attr,CLOCK_MONOTONIC);
    if(!err) err=pthread_cond_init(&wake,&attr);
    pthread_condattr_destroy(&attr);
    if(err) return false;
    if(pthread_create(&worker,NULL,loop,NULL)) {
        pthread_cond_destroy(&wake);
        return false;
    }
    *cb=(pengvin_mod_callbacks_t){.size=sizeof(*cb),.overlay=draw,.on_key=key,.shutdown=finish};
    if(host->log) {
        static const char msg[]="HardwareMonitor 1.9.2 loaded | Ctrl+8: LG | Backslash: panel, 6: start, 7: stop | AMD 1002:73a5";
        host->log(host->ctx,PENGVIN_LOG_INFO,(pengvin_utf8_t){(const uint8_t*)msg,sizeof(msg)-1});
    }
    return true;
}

// SPDX-License-Identifier: GPL-3.0-or-later
#include "tuning.h"
static Tuning tuning;
static int cursor,saved;
static bool menu,dirty,request_save;
static bool shotPending,mirrorPending;
static int mirrorMode,mirrorLast;
static bool held[256];
static bool save_bytes(const char *path,const void *data,size_t len){
    if(!path||!*path)return false;
    char tmp[4096];
    if(snprintf(tmp,sizeof tmp,"%s.tmp.XXXXXX",path)>=(int)sizeof tmp)return false;
    int fd=mkstemp(tmp);
    if(fd<0)return false;
    bool ok=write(fd,data,len)==(ssize_t)len;
    if(close(fd)||!ok||rename(tmp,path)){unlink(tmp);return false;}
    return true;
}
#include "capture_ui.inc"
static bool save_tune(const char *path,Tuning t){return save_bytes(path,&t,sizeof t);}
static void submit(void){
    dirty=true;
    saved=1;
    ++generation;
    ++revision;
    pthread_cond_signal(&wake);
}
static void adjust(int i,int delta){
    int *v=tuning.v;
    Range b=bounds[i];
    int val=v[i]+delta*b.step;
    if(val<b.lo)val=b.lo;
    if(val>b.hi)val=b.hi;
    if(val<floorValue(i))val=delta>0?floorValue(i):0;
    v[i]=val;
    if(v[PAPER]>=v[PEAK])v[PAPER]=v[PEAK]-5;
}
static bool handle_menu(uint8_t vk,bool down,uint16_t repeat,uint8_t mods){
    if(!down){
        bool consumed=held[vk];held[vk]=false;
        return consumed;
    }
    if(vk==PENGVIN_VK_8&&(mods==PENGVIN_MOD_CTRL||mods==PENGVIN_MOD_ALT)){
        if(!repeat&&!held[vk]){
            if(mods==PENGVIN_MOD_CTRL)mirrorMode=mirrorMode?0:mirrorLast;
            else{mirrorLast=3-mirrorLast;mirrorMode=mirrorLast;}
            mirrorPending=true;++generation;
            pthread_cond_signal(&wake);
        }
    }else if(vk==PENGVIN_VK_8&&!mods){
        if(!repeat&&!held[vk]){shotPending=true;++generation;pthread_cond_signal(&wake);}
    }else if((vk==PENGVIN_VK_6||vk==PENGVIN_VK_7)&&!mods){
        if(!repeat&&!held[vk]){
            recCommand=vk==PENGVIN_VK_6?6:7;
            queuedPrefs=recPrefs;
            ++generation;
            pthread_cond_signal(&wake);
        }
    }else if(vk==PENGVIN_VK_OEM_5&&!mods){
        if(!repeat){
            menu=!menu;
            if(!menu&&tuning.v[PATTERN]){tuning.v[PATTERN]=0;submit();}
            ++generation;++revision;
            pthread_cond_signal(&wake);
        }
    }else if(!menu||(mods&&mods!=PENGVIN_MOD_SHIFT))return false;
    else if(vk==PENGVIN_VK_UP||vk==PENGVIN_VK_DOWN)
        cursor=(cursor+(vk==PENGVIN_VK_UP?24:1))%25;
    else if(vk==PENGVIN_VK_PRIOR||vk==PENGVIN_VK_NEXT)
        {
        int page=(cursor/10+(vk==PENGVIN_VK_NEXT?1:2))%3;
        int row=cursor%10;
        cursor=page*10+(page==2&&row>4?4:row);
    }
    else if(vk==PENGVIN_VK_LEFT||vk==PENGVIN_VK_RIGHT){
        if(cursor>=NCTRL){
            int i=cursor-NCTRL;Range b=recBounds[i];
            int val=recPrefs.val[i]+(vk==PENGVIN_VK_RIGHT?1:-1)*b.step*(mods&&i==2?5:1);
            recPrefs.val[i]=val>b.hi?b.hi:val<b.lo?b.lo:val;
        }else adjust(cursor,(vk==PENGVIN_VK_RIGHT?1:-1)*(mods&&bounds[cursor].hi>10?5:1));
        submit();
    }else if(vk==PENGVIN_VK_HOME){if(cursor>=NCTRL)recPrefs=recDefault;else tuning=baseline;submit();}
    else if(vk==PENGVIN_VK_BACK){
        if(cursor>=NCTRL)recPrefs.val[cursor-NCTRL]=recDefault.val[cursor-NCTRL];
        else tuning.v[cursor]=baseline.v[cursor];
        if(tuning.v[PAPER]>=tuning.v[PEAK])tuning.v[PAPER]=tuning.v[PEAK]-5;
        submit();
    }else if(vk==PENGVIN_VK_RETURN){
        if(!repeat){submit();request_save=true;}
    }else return false;
    ++revision;
    held[vk]=true;
    return true;
}

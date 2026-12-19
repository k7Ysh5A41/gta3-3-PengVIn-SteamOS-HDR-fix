// SPDX-License-Identifier: GPL-3.0-or-later
#include "tuning.h"
static Tuning tuning;
static int cursor,saved;
static bool menu,dirty,request_save;
static bool held[256];
static bool save_tune(const char *path,Tuning t){
    if(!path||!*path)return false;
    char tmp[4096];
    if(snprintf(tmp,sizeof tmp,"%s.tmp.XXXXXX",path)>=(int)sizeof tmp)return false;
    int fd=mkstemp(tmp);
    if(fd<0)return false;
    bool ok=write(fd,&t,sizeof t)==sizeof t;
    if(close(fd)||!ok||rename(tmp,path)){unlink(tmp);return false;}
    return true;
}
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
    if(vk==PENGVIN_VK_F7&&!mods){
        if(!repeat){
            menu=!menu;
            if(!menu&&tuning.v[PATTERN]){tuning.v[PATTERN]=0;submit();}
            ++generation;++revision;
            pthread_cond_signal(&wake);
        }
    }else if(!menu||(mods&&mods!=PENGVIN_MOD_SHIFT))return false;
    else if(vk==PENGVIN_VK_UP||vk==PENGVIN_VK_DOWN)
        cursor=(cursor+(vk==PENGVIN_VK_UP?NCTRL-1:1))%NCTRL;
    else if(vk==PENGVIN_VK_PRIOR||vk==PENGVIN_VK_NEXT)
        cursor=(cursor+10)%NCTRL;
    else if(vk==PENGVIN_VK_LEFT||vk==PENGVIN_VK_RIGHT){
        adjust(cursor,(vk==PENGVIN_VK_RIGHT?1:-1)*(mods&&bounds[cursor].hi>10?5:1));
        submit();
    }else if(vk==PENGVIN_VK_HOME){tuning=baseline;submit();}
    else if(vk==PENGVIN_VK_BACK){
        tuning.v[cursor]=baseline.v[cursor];
        if(tuning.v[PAPER]>=tuning.v[PEAK])tuning.v[PAPER]=tuning.v[PEAK]-5;
        submit();
    }else if(vk==PENGVIN_VK_RETURN){
        if(!repeat){submit();request_save=true;}
    }else return false;
    ++revision;
    held[vk]=true;
    return true;
}

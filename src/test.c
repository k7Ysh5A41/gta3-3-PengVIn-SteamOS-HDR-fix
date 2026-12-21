#include "monitor.c"
#include <assert.h>
#include <dlfcn.h>
static int created,updates,draws,drops;
static uint32_t create(uintptr_t u,uint32_t w,uint32_t h) {
    assert(w==CW && h==H);
    return ++created;
}
static int update(uintptr_t u,uint32_t id,const uint8_t *data,size_t n,uint32_t stride) {
    assert(id==created && n==CW*H*4 && data && stride==CW*4);
    updates++;
    return 1;
}
static int display(uintptr_t u,uint32_t id,float x,float y,float w,float h,float r,float g,float b,float a) {
    assert(id==created && w==CW && h==H && x==2560-CW-20 && y==1440-H-20);
    draws++;
    return 1;
}
static void destroy(uintptr_t u,uint32_t id) {assert(id==created); drops++;}
int main(int argc,char **argv) {
    Cpu prev={1000,500};
    Sample s=sample(&prev);
    assert(s.value[CPU]==284 && s.value[RAM]==12884901888LL && s.total[RAM]==34359738368LL);
    assert(s.value[VRAM]==11408506880LL && s.total[VRAM]==17179869184LL);
    assert(s.value[MEMTEMP]==78 && s.value[HOT]==85 && s.value[FAN]==1740);
    assert(s.mode==2 && s.pwm==95 && s.hdr==1);
    assert(s.test==0 && s.gamut==1 && s.light==3 && s.pq==0 && s.signal==1 && s.next==1 && s.hz==1699);
    paint(&s,&baseline,&recDefault,21,0);
    FILE *out=fopen("mock.rgba","wb"); assert(out);
    fwrite(pixels,1,sizeof pixels,out); fclose(out);
    for(int j=0;j<2;j++){
        paint(&s,&baseline,&recDefault,j*10+1,1);
        out=fopen(j?"second.rgba":"first.rgba","wb");assert(out);
        fwrite(pixels,1,sizeof pixels,out);fclose(out);
    }
    assert(!remove("fake/sys/class/drm/card5/device/hwmon/hwmon3/temp1_label"));
    FILE *f=fopen("fake/sys/class/drm/card5/device/hwmon/hwmon3/fan1_input","w");
    assert(f); fputs("0\n",f); fclose(f);
    s=sample(&prev);
    assert(s.value[MEMTEMP]==-1 && s.value[HOT]==85 && s.value[FAN]==0 && s.value[CPU]==-1);
    assert(!remove("fake/sys/class/drm/card5/device/device"));
    s=sample(&prev);
    assert(s.value[VRAM]==-1 && s.value[FAN]==-1);
    puts("PASS: delta, memory, mixed cards, swapped labels, missing sensor, 0 RPM, absent GPU");
    assert(argc==2);
    void *lib=dlopen(argv[1],RTLD_NOW|RTLD_LOCAL); assert(lib);
    pengvin_mod_entry_fn entry=dlsym(lib,"pengvin_mod_entry"); assert(entry);
    pengvin_host_api_t host={.size=sizeof host,.abi_version=1};
    pengvin_mod_callbacks_t cb={0};
    pengvin_overlay_t o={.size=sizeof o,.width=2560,.height=1440,.canvas_create=create,
       .canvas_update=update,.canvas_draw=display,.canvas_destroy=destroy};
    assert(entry(&host,&cb));
    assert(!cb.on_key(0,PENGVIN_VK_NUMPAD0,1,0,0));
    assert(cb.on_key(0,PENGVIN_VK_0,1,0,PENGVIN_MOD_CTRL));
    assert(cb.on_key(0,PENGVIN_VK_0,1,1,PENGVIN_MOD_CTRL));
    assert(cb.on_key(0,PENGVIN_VK_0,1,0,PENGVIN_MOD_SHIFT));
    assert(cb.on_key(0,PENGVIN_VK_0,1,1,PENGVIN_MOD_SHIFT));
    assert(cb.on_key(0,PENGVIN_VK_0,1,0,PENGVIN_MOD_ALT));
    assert(cb.on_key(0,PENGVIN_VK_0,1,0,PENGVIN_MOD_ALT));
    usleep(80000);
    Tuning t;assert(loadTune("tuning",&t)&&!t.v[ENABLED]&&t.v[PAPER]==250);
    FILE *steps=fopen("steps","rb");assert(steps);
    assert(fgetc(steps)=='+' && fgetc(steps)==EOF);fclose(steps);
    cb.overlay(0,&o); assert(!created);
    assert(cb.on_key(0,PENGVIN_VK_OEM_5,1,0,0));
    cb.on_key(0,PENGVIN_VK_OEM_5,1,1,0);
    cb.on_key(0,PENGVIN_VK_OEM_5,0,0,0);
    cb.overlay(0,&o);
    assert(created==1 && draws==1 && updates==1);
    usleep(450000);
    cb.overlay(0,&o); assert(updates==2 && draws==2);
    cb.on_key(0,PENGVIN_VK_OEM_5,1,0,0);
    cb.overlay(0,&o);
    assert(drops==1 && draws==2);
    for(int i=0;i<50;i++) {
        cb.on_key(0,PENGVIN_VK_OEM_5,0,0,0);
        cb.on_key(0,PENGVIN_VK_OEM_5,1,0,0);
        cb.overlay(0,&o);
    }
    assert(created==26 && drops==26);
    #define PRESS(k) do {assert(cb.on_key(0,PENGVIN_VK_##k,1,0,0));assert(cb.on_key(0,PENGVIN_VK_##k,0,0,0));}while(0)
    assert(!cb.on_key(0,PENGVIN_VK_UP,1,0,0));
    PRESS(OEM_5);cb.overlay(0,&o);assert(created==27);
    PRESS(HOME);PRESS(DOWN);PRESS(RIGHT);PRESS(DOWN);PRESS(LEFT);
    PRESS(NEXT);PRESS(PRIOR);PRESS(BACK);PRESS(RETURN);
    usleep(80000);
    assert(loadTune("profile",&t)&&t.v[ENABLED]&&t.v[PEAK]==425&&t.v[PAPER]==350);
    PRESS(OEM_5);cb.overlay(0,&o);assert(drops==27);
    cb.shutdown(0);
    assert(entry(&host,&cb));usleep(80000);
    assert(loadTune("tuning",&t)&&t.v[PEAK]==425);
    PRESS(OEM_5);PRESS(HOME);
    for(int i=0;i<25;i++){
        for(int j=0;j<20;j++) PRESS(RIGHT);
        for(int j=0;j<20;j++) PRESS(LEFT);
        PRESS(BACK);PRESS(DOWN);
    }
    PRESS(HOME);PRESS(UP);PRESS(UP);PRESS(UP);PRESS(UP);PRESS(UP);PRESS(UP);PRESS(UP);PRESS(RIGHT);PRESS(RETURN);
    usleep(80000);
    assert(loadTune("profile",&t)&&!memcmp(&t,&baseline,sizeof t));
    assert(loadTune("tuning",&t)&&t.v[PATTERN]==1);
    PRESS(OEM_5);usleep(80000);assert(loadTune("tuning",&t)&&!t.v[PATTERN]);
    assert(!cb.on_key(0,PENGVIN_VK_F7,1,0,0));
    assert(!cb.on_key(0,PENGVIN_VK_0,1,0,0));
    assert(!cb.on_key(0,PENGVIN_VK_9,1,0,0));
    PRESS(OEM_5);PRESS(DOWN);PRESS(DOWN);PRESS(LEFT);PRESS(DOWN);PRESS(LEFT);PRESS(RETURN);
    PRESS(OEM_5);
    char mirror[16];
    int mods[]={PENGVIN_MOD_CTRL,PENGVIN_MOD_ALT,PENGVIN_MOD_CTRL};
    for(int i=0;i<3;i++){
        assert(cb.on_key(0,PENGVIN_VK_8,1,0,mods[i]));
        assert(cb.on_key(0,PENGVIN_VK_8,1,1,mods[i]));
        assert(cb.on_key(0,PENGVIN_VK_8,0,0,0));
        usleep(90000);
        assert(read_line(".","mirror-mode",mirror,sizeof mirror));
        assert(mirror[0]=="120"[i]&&!mirror[1]);
        assert(access("shot-request",F_OK)!=0);
    }
    puts("PASS: Ctrl+8 LG on/off, Alt+8 source selection and key repeat");
    PRESS(8);usleep(90000);assert(access("shot-request",F_OK)==0);
    PRESS(6);usleep(100000);
    char row[96];assert(read_line(".","rec-request",row,sizeof row));
    assert(strstr(row,"1 6 1 30 150 0 1"));
    assert(cb.on_key(0,PENGVIN_VK_6,1,1,0));
    PRESS(7);usleep(100000);assert(read_line(".","rec-request",row,sizeof row));
    assert(strstr(row,"2 7 1 30 150 0 1"));
    cb.shutdown(0);
    assert(entry(&host,&cb));PRESS(6);usleep(80000);
    assert(read_line(".","rec-request",row,sizeof row)&&strstr(row,"1 6 1 30 150 0 1"));
    cb.shutdown(0);
    puts("PASS: right-bottom unified 3-page panel, 6/7 and record profile");
    puts("PASS: backslash, 20 controls, profile save/reload, R11 reset, non-persistent test pattern");
    dlclose(lib);
    puts("PASS: actual .so load, shortcuts, repeat, overlay refresh, 50 toggles and shutdown");
}

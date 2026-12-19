// SPDX-License-Identifier: GPL-3.0-or-later
typedef struct {int val[5];} RecOptions;
static const RecOptions recDefault={{2,60,150,0,1}};
static const Range recBounds[5]={{0,2,1},{30,60,30},{50,300,5},{0,1,1},{0,1,1}};
static RecOptions recPrefs,queuedPrefs;
static int recCommand;
static unsigned recSeq;
static void loadRecordOptions(void){
    recPrefs=recDefault;
    const char *path=getenv("PV_REC_PROFILE");
    if(!path)return;
    FILE *f=fopen(path,"rb");if(!f)return;
    RecOptions t;
    bool ok=fread(&t,sizeof t,1,f)==1&&fgetc(f)==EOF;
    fclose(f);if(!ok)return;
    for(int i=0;i<5;i++){
        int v=t.val[i];Range r=recBounds[i];
        if(v<r.lo||v>r.hi||(v-r.lo)%r.step)return;
    }
    recPrefs=t;
}
static bool recWrite(const char *dir,unsigned seq,int cmd,RecOptions pref){
    char path[4096],msg[128];
    if(!dir||snprintf(path,sizeof path,"%s/rec-request",dir)>=(int)sizeof path)return false;
    int *v=pref.val;
    int n=snprintf(msg,sizeof msg,"%u %d %d %d %d %d %d\n",seq,cmd,v[0],v[1],v[2],v[3],v[4]);
    return n>0&&n<(int)sizeof msg&&save_bytes(path,msg,n);
}

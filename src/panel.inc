// SPDX-License-Identifier: GPL-3.0-or-later
static void panel(const Sample *s,const Tuning *t,const RecOptions *pref,int sel,int state){

    int page=sel/10;
    stamp(title[page],17,6,FG);right(title[3+page],W-16,6,AQUA);
    stamp(tips[6],17,40,DIM);
    right(param[s->light<0?10:s->light==0?9:11],W-16,40,s->light>0?AQUA:DIM);
    bar(18,83,W-36,1,0x41526a);
    if(page==2){
        for(int j=0;j<5;j++){
            int y=91+j*42,v=pref->val[j];
            if(sel==20+j){bar(9,y,W-18,40,0x183e52);bar(10,y+4,3,32,AQUA);}
            stamp(recField[j],20,y,sel==20+j?AQUA:LABEL);
            char val[28];snprintf(val,sizeof val,"%d",v);
            if(j==0)right(recText[v],W-20,y,FG);
            else if(j<=2)number(val,right(recText[4+j],W-20,y,DIM),y,FG);
            else right(recText[(j==3?7:9)+v],W-20,y,FG);
        }
        bar(18,308,W-36,1,0x41526a);
        for(int i=0;i<4;i++)stamp(recField[5+i],18,316+i*40,DIM);
        right(recText[3],W-18,316,AQUA);
        char buf[40];
        if(s->rec[5])snprintf(buf,sizeof buf,"%dx%d",s->rec[5],s->rec[6]);else strcpy(buf,"--");
        number(buf,W-18,356,FG);
        snprintf(buf,sizeof buf,"%d",s->rec[3]);number(buf,W-18,396,FG);
        if(s->rec[4]>=0)snprintf(buf,sizeof buf,"%d",s->rec[4]);else strcpy(buf,"--");
        number(buf,right(units[1],W-18,436,DIM),436,FG);
        int code=s->mirror>=0&&s->mirror<=7?s->mirror:0;
        stamp(previewLabel[0],18,472,SKY);
        right(previewStatus[code],W-18,472,code>3?0xffb07d:code?AQUA:DIM);
    }else for(int j=0;j<10;j++){
        int i=page*10+j,y=91+j*42,v=t->v[i];
        bool focus=i==sel;
        if(focus){
            bar(9,y,W-18,40,0x183e52);
            bar(10,y+4,3,32,AQUA);
        }
        stamp(fields[i],20,y,focus?AQUA:LABEL);
        int x=W-20;
        if(i==CURVE)right(tones[v],x,y,FG);
        else if(i==ENABLED)right(param[v?5:2],x,y,FG);
        else if(i==PATTERN)right(param[2+v],x,y,FG);
        else if(i==UI_NITS&&!v)right(param[1],x,y,FG);
        else if((i==SHOULDER||i==CLIP)&&!v)right(param[0],x,y,FG);
        else{
            char text[24];
            snprintf(text,sizeof text,"%d",v);
            x=right(param[i<=UI_NITS?6:i==CLIP?7:8],x,y,DIM);
            number(text,x,y,FG);
        }
        if(i!=CURVE&&i!=PATTERN&&i!=ENABLED){
            Range r=bounds[i];
            bar(19,y+37,W-40,2,0x344c62);
            bar(19,y+37,(W-40)*(v-r.lo)/(r.hi-r.lo),2,focus?AQUA:SKY);
        }
    }
    stamp(tips[0],17,511,LABEL);
    if(page==2){
        stamp(previewLabel[1],17,539,LABEL);
        right(previewLabel[s->source==2?3:2],W-18,539,FG);
    }else stamp(tips[1],17,539,LABEL);
    stamp(tips[2],17,567,LABEL);
    if(state==3) stamp(tips[9],17,596,0xffb07d);
    else{
        if(t->v[UI_NITS]) stamp(param[s->ui==t->v[UI_NITS]?12:13],17,596,DIM);
        else stamp(tips[8],17,596,DIM);
        right(tips[3+state],W-17,596,state==0?AQUA:0xffc887);
    }
}

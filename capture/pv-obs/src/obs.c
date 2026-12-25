// SPDX-License-Identifier: GPL-3.0-or-later
#define _GNU_SOURCE
#include <obs-module.h>
#include <sys/un.h>
#include <sys/socket.h>
#include <sys/mman.h>
#include <sys/stat.h>
#include <sys/file.h>
#include <stdatomic.h>
#include <dlfcn.h>
#include <fcntl.h>
#include <unistd.h>
#include <errno.h>
#include <time.h>
#include "preview.h"
OBS_DECLARE_MODULE()
struct feed {
 obs_source_t *source;
 int server,peer,lock,held,pending;
 atomic_uint mode;
 bool ready,shm,compat;
 struct sockaddr_un addr;
 gs_texture_t *tex[DIRECT_SLOTS];
 void *map[DIRECT_SLOTS],*sync[DIRECT_SLOTS],*gl;
 void *(*fence)(unsigned,unsigned);
 unsigned (*wait)(void*,unsigned,uint64_t);
 void (*del)(void*);
 void (*flush)(void);
 unsigned drawn,skip,ticks;
 time_t last;
};
static void reset(struct feed *f){
 if(f->peer>=0)close(f->peer);
 f->peer=-1;f->ready=false;f->held=f->pending=-1;
 for(int i=0;i<DIRECT_SLOTS;i++){
  if(f->sync[i])f->del(f->sync[i]);
  if(f->tex[i])gs_texture_destroy(f->tex[i]);
  if(f->map[i])munmap(f->map[i],LG_BYTES);
  f->map[i]=f->sync[i]=NULL;f->tex[i]=NULL;
 }
}
static void stop(struct feed *f){
 reset(f);
 if(f->server>=0){close(f->server);unlink(f->addr.sun_path);f->server=-1;}
 if(f->lock>=0){close(f->lock);f->lock=-1;}
}
static bool start(struct feed *f){
 const char *cfg=getenv("XDG_CONFIG_HOME"),*home=getenv("HOME");
 if(!home)return false;
 char path[160];
 int n=snprintf(path,sizeof path,"%s%s/obs-studio/pv-direct.sock",cfg&&*cfg?cfg:home,cfg&&*cfg?"":"/.config");
 if(n<1||n+5>=(int)sizeof f->addr.sun_path)return false;
 f->addr.sun_family=AF_UNIX;
 strcpy(f->addr.sun_path,path);
 if(f->compat)strcat(f->addr.sun_path,".shm");
 strcat(path,".lock");
 int lock=open(path,O_CREAT|O_CLOEXEC|O_NOFOLLOW|O_RDWR,0600);
 if(lock<0)return false;
 if(flock(lock,LOCK_EX|LOCK_NB)){close(lock);return false;}
 f->lock=lock;
 struct stat st;
 if(!lstat(f->addr.sun_path,&st)){
  if(!S_ISSOCK(st.st_mode)||st.st_uid!=getuid()||unlink(f->addr.sun_path))goto fail;
 }
 int fd=socket(AF_UNIX,SOCK_SEQPACKET|SOCK_NONBLOCK|SOCK_CLOEXEC,0);
 if(fd<0)goto fail;
 if(bind(fd,(struct sockaddr*)&f->addr,sizeof f->addr)){close(fd);goto fail;}
 f->server=fd;
 if(chmod(f->addr.sun_path,0600)||listen(fd,1))goto fail;
 blog(LOG_INFO,"PV-direct listening %s",f->addr.sun_path);
 return true;
fail:stop(f);return false;
}
static bool hello(struct feed *f){
 char code=0;
 struct iovec v={&code,1};struct msghdr m={0};
 union {struct cmsghdr h;char b[CMSG_SPACE(DIRECT_SLOTS*sizeof(int))];} control={0};
 m.msg_iov=&v;m.msg_iovlen=1;m.msg_control=control.b;m.msg_controllen=sizeof control;
 ssize_t n=recvmsg(f->peer,&m,MSG_CMSG_CLOEXEC|MSG_DONTWAIT);
 if(n<0&&(errno==EAGAIN||errno==EINTR))return true;
 if(n<=0)return false;
 struct cmsghdr *h=CMSG_FIRSTHDR(&m);
 if(!h||h->cmsg_level!=SOL_SOCKET||h->cmsg_type!=SCM_RIGHTS)return false;
 int *fds=(int*)CMSG_DATA(h);
 size_t count=(h->cmsg_len-CMSG_LEN(0))/sizeof(int);
 bool ok=count==DIRECT_SLOTS&&!(m.msg_flags&(MSG_TRUNC|MSG_CTRUNC))&&(code=='D'||code=='S');
 f->shm=code=='S';
 for(int i=0;ok&&i<DIRECT_SLOTS;i++){
  if(f->shm){
   struct stat st;int seals=fcntl(fds[i],F_GET_SEALS);
   if(fstat(fds[i],&st)||st.st_size!=LG_BYTES||seals<0||!(seals&F_SEAL_SHRINK)){ok=false;break;}
   void *p=mmap(NULL,LG_BYTES,PROT_READ,MAP_SHARED,fds[i],0);
   if(p==MAP_FAILED){ok=false;break;}
   f->map[i]=p;
   if(!i)f->tex[0]=gs_texture_create(LG_WIDTH,LG_HEIGHT,GS_BGRA,1,NULL,GS_DYNAMIC);
   ok=f->tex[0]!=NULL;
  }else{
   if(f->compat){ok=false;break;}
   uint32_t stride=LG_WIDTH*4,offset=0;uint64_t linear=0;
   f->tex[i]=gs_texture_create_from_dmabuf(LG_WIDTH,LG_HEIGHT,0x34325258,GS_BGRX,1,&fds[i],&stride,&offset,&linear);
   ok=f->tex[i]!=NULL;
  }
 }
 for(unsigned i=0;i<count;i++)close(fds[i]);
 if(!ok&&!f->shm){f->compat=true;stop(f);}
 if(ok)blog(LOG_INFO,"PV-direct 1.1 connected %s",f->shm?"SHM":"DMA-BUF");
 f->ready=ok;
 return ok;
}
static bool ack(struct feed *f,uint8_t i){return send(f->peer,&i,1,MSG_NOSIGNAL|MSG_DONTWAIT)==1;}
static bool pump(struct feed *f){
 if(!f->ready&&!hello(f))return false;
 if(!f->ready)return true;
 uint32_t mode=atomic_load(&f->mode);
 if(send(f->peer,&mode,4,MSG_NOSIGNAL|MSG_DONTWAIT)!=4&&errno!=EAGAIN)return false;
 for(int i=0;i<DIRECT_SLOTS;i++)if(f->sync[i]){
  unsigned r=f->wait(f->sync[i],0,0);
  if(r==0x911b)continue;
  if(r==0x911d){f->compat=true;stop(f);return false;}
  f->del(f->sync[i]);f->sync[i]=NULL;
  if(!ack(f,i))return false;
 }
 int latest=f->pending,older=-1;f->pending=-1;
 for(int j=0;j<DIRECT_SLOTS;j++){
  uint8_t id;ssize_t n=recv(f->peer,&id,1,MSG_DONTWAIT|MSG_TRUNC);
  if(n<0&&(errno==EAGAIN||errno==EINTR))break;
  if(n!=1||id>=DIRECT_SLOTS||(!f->shm&&(id==f->held||f->sync[id]))||id==older||id==latest)return false;
  if(older>=0){f->skip++;if(!ack(f,older))return false;}
  older=latest;
  latest=id;
 }
 if(older>=0){
  if(mode==1){f->pending=latest;latest=older;}
  else{f->skip++;if(!ack(f,older))return false;}
 }
 f->ticks++;
 if(latest>=0){
  if(f->shm){
   gs_texture_set_image(f->tex[0],f->map[latest],LG_WIDTH*4,false);
   if(!ack(f,latest))return false;
   f->held=0;
  }else{
   if(f->held>=0){
    f->sync[f->held]=f->fence(0x9117,0);
    if(!f->sync[f->held]){f->compat=true;stop(f);return false;}
    f->flush();
   }
   f->held=latest;
  }
  f->drawn++;
 }
 if(time(NULL)-f->last>=10){
  blog(LOG_INFO,"PV-direct mode=%u ticks=%u new=%u superseded=%u queued=%d",mode,f->ticks,f->drawn,f->skip,f->pending>=0);
  f->last=time(NULL);f->ticks=f->drawn=f->skip=0;
 }
 return true;
}
static void tick(void *data,float seconds){
 struct feed *f=data;
 if(!obs_source_showing(f->source)){
  if(f->server>=0){obs_enter_graphics();stop(f);obs_leave_graphics();}
  return;
 }
 if(f->server<0&&!start(f))return;
 if(f->peer<0){
  int fd=accept4(f->server,NULL,NULL,SOCK_CLOEXEC|SOCK_NONBLOCK);
  if(fd<0)return;
  struct ucred cred;socklen_t len=sizeof cred;
  if(getsockopt(fd,SOL_SOCKET,SO_PEERCRED,&cred,&len)||cred.uid!=getuid()){close(fd);return;}
  f->peer=fd;
 }
 obs_enter_graphics();
 if(!pump(f))reset(f);
 obs_leave_graphics();
}
static void draw(void *data,gs_effect_t *effect){
 struct feed *f=data;if(f->held<0||!effect)return;
 gs_effect_set_texture(gs_effect_get_param_by_name(effect,"image"),f->tex[f->held]);
 gs_draw_sprite(f->tex[f->held],0,LG_WIDTH,LG_HEIGHT);
}
static void update(void *data,obs_data_t *s){
 struct feed *f=data;
 int m=obs_data_get_int(s,"mode"),fps=obs_data_get_int(s,"fps");
 atomic_store(&f->mode,m==0?0:m==2&&fps>=2&&fps<=480?fps:1);
}
static void *create(obs_data_t *s,obs_source_t *src){
 struct feed *f=bzalloc(sizeof *f);f->source=src;f->peer=f->server=f->held=f->pending=f->lock=-1;
 f->gl=dlopen("libGL.so.1",RTLD_NOW|RTLD_LOCAL);
 if(f->gl){
  f->fence=dlsym(f->gl,"glFenceSync");f->wait=dlsym(f->gl,"glClientWaitSync");
  f->del=dlsym(f->gl,"glDeleteSync");f->flush=dlsym(f->gl,"glFlush");
 }
 f->compat=!f->fence||!f->wait||!f->del||!f->flush||getenv("PV_OBS_SHM");
 atomic_init(&f->mode,1);update(f,s);return f;
}
static void destroy(void *data){
 struct feed *f=data;obs_enter_graphics();stop(f);obs_leave_graphics();
 if(f->gl)dlclose(f->gl);
 bfree(f);
}
static void defaults(obs_data_t *s){obs_data_set_default_int(s,"mode",1);obs_data_set_default_int(s,"fps",60);}
static bool change(obs_properties_t *p,obs_property_t *v,obs_data_t *s){
 obs_property_set_visible(obs_properties_get(p,"fps"),obs_data_get_int(s,"mode")==2);return true;
}
static obs_properties_t *props(void *data){
 obs_properties_t *p=obs_properties_create();
 obs_property_t *v=obs_properties_add_list(p,"mode","采集帧率",OBS_COMBO_TYPE_LIST,OBS_COMBO_FORMAT_INT);
 obs_property_list_add_int(v,"跟随 OBS",1);obs_property_list_add_int(v,"不受限",0);obs_property_list_add_int(v,"自定义",2);
 obs_properties_add_int(p,"fps","自定义帧率 (FPS)",2,480,1);
 obs_property_set_modified_callback(v,change);return p;
}
static const char *name(void *d){return "PV 游戏画面 (SDR)";}
static uint32_t width(void *d){return LG_WIDTH;}
static uint32_t height(void *d){return LG_HEIGHT;}
static struct obs_source_info src={.id="pv_direct_sdr",.type=OBS_SOURCE_TYPE_INPUT,.output_flags=OBS_SOURCE_VIDEO,.get_name=name,.create=create,.destroy=destroy,.get_width=width,.get_height=height,.video_tick=tick,.video_render=draw,.update=update,.get_defaults=defaults,.get_properties=props};
bool obs_module_load(void){obs_register_source(&src);return true;}

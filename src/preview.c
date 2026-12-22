// SPDX-License-Identifier: GPL-3.0-or-later
// Narrow Wayland renderer. Connect explicitly to R6.6's nested desktop only.
// It never opens DRM, changes a display mode or reads any input devices.
#define _GNU_SOURCE
#include <stdio.h>
#include <errno.h>
#include <time.h>
#include <poll.h>
#include <signal.h>
#include <stdlib.h>
#include <stdint.h>
#include <string.h>
#include <unistd.h>
#include <sys/socket.h>
#include <sys/prctl.h>
#include <wayland-client.h>
#include "preview.h"
#include "xdg-shell.h"
#include "linux-dmabuf-v1.h"
#include "viewporter.h"
static struct wl_display *display;
static struct wl_compositor *comp;
static struct wl_shm *shm;
static struct xdg_wm_base *shell;
static struct zwp_linux_dmabuf_v1 *dmabuf;
static struct wp_viewporter *viewporter;
static struct wp_viewport *viewport;
static struct wl_surface *surface;
static struct wl_buffer *pictures[LG_SLOTS];
static int stream=-1,configured,linear,closed,is_dma,w=LG_WIDTH,h=LG_HEIGHT;
static unsigned frames,leases;
static int bound_w=LG_WIDTH,bound_h=LG_HEIGHT;
static void ping(void *d,struct xdg_wm_base *wm,uint32_t s){xdg_wm_base_pong(wm,s);}
static const struct xdg_wm_base_listener wmListener={.ping=ping};
static void format(void *u,struct zwp_linux_dmabuf_v1 *d,uint32_t f){}
#define XR24 0x34325258u
static void modifier(void *u,struct zwp_linux_dmabuf_v1 *d,uint32_t f,uint32_t hi,uint32_t lo){
 if(f==XR24 && !hi && !lo)linear=1;
}
static const struct zwp_linux_dmabuf_v1_listener dmaListener={format,modifier};
static void add(void *data,struct wl_registry *r,uint32_t id,const char *s,uint32_t v){
 if(!strcmp(s,"wl_compositor"))comp=wl_registry_bind(r,id,&wl_compositor_interface,v>=3?3:1);
 else if(!strcmp(s,"wl_shm"))shm=wl_registry_bind(r,id,&wl_shm_interface,1);
 else if(!strcmp(s,"xdg_wm_base")){
  shell=wl_registry_bind(r,id,&xdg_wm_base_interface,1);xdg_wm_base_add_listener(shell,&wmListener,NULL);
 }else if(!strcmp(s,"wp_viewporter"))viewporter=wl_registry_bind(r,id,&wp_viewporter_interface,1);
 else if(!strcmp(s,"zwp_linux_dmabuf_v1")&&v>=3){
  dmabuf=wl_registry_bind(r,id,&zwp_linux_dmabuf_v1_interface,3);
  zwp_linux_dmabuf_v1_add_listener(dmabuf,&dmaListener,NULL);
 }
}
static void gone(void *u,struct wl_registry *r,uint32_t name){}
static const struct wl_registry_listener registry={add,gone};
static void configure(void *d,struct xdg_surface *s,uint32_t serial){
 xdg_surface_ack_configure(s,serial);
 // xdg-shell gives fullscreen bounds, not an invitation to stretch the
 // content. A smaller fullscreen surface is centred by the compositor.
 int units=LG_WIDTH/16;
 if(bound_w/16<units)units=bound_w/16;
 if(bound_h/9<units)units=bound_h/9;
 if(units<1){closed=1;return;}
 if(viewport){
  w=16*units;h=9*units;
  wp_viewport_set_destination(viewport,w,h);
 }else{
  // Old compositors can still shrink using an exact integer buffer scale.
  int scale=1;
  while((LG_WIDTH/16)%scale || LG_WIDTH/16/scale>units)++scale;
  if(wl_surface_get_version(surface)>=WL_SURFACE_SET_BUFFER_SCALE_SINCE_VERSION)
   wl_surface_set_buffer_scale(surface,scale);
  else if(scale!=1){closed=1;return;}
  w=LG_WIDTH/scale;h=LG_HEIGHT/scale;
 }
 if(configured)printf("resize %d %d\n",w,h);
 configured=1;
}
static const struct xdg_surface_listener surfListener={.configure=configure};
static void resize(void *d,struct xdg_toplevel *top,int32_t width,int32_t height,struct wl_array *states){
 if(width>0)bound_w=width;
 if(height>0)bound_h=height;
}
static void close_cb(void *d,struct xdg_toplevel *top){closed=1;}
static const struct xdg_toplevel_listener topListener={.configure=resize,.close=close_cb};
static void release(void *data,struct wl_buffer *b){
 unsigned char i=(uintptr_t)data;
 leases&=~(1u<<i);
 if(send(stream,&i,1,MSG_NOSIGNAL|MSG_DONTWAIT)!=1)closed=1;
}
static const struct wl_buffer_listener bufferListener={release};
static void created(void *data,struct zwp_linux_buffer_params_v1 *p,struct wl_buffer *b){
 pictures[(uintptr_t)data]=b;zwp_linux_buffer_params_v1_destroy(p);
}
static void failed(void *data,struct zwp_linux_buffer_params_v1 *p){zwp_linux_buffer_params_v1_destroy(p);}
static const struct zwp_linux_buffer_params_v1_listener paramsListener={created,failed};
static int get_buffers(void){
 char format=0;int fds[LG_SLOTS];
 union {struct cmsghdr align; char c[CMSG_SPACE(sizeof(fds))];} data;
 struct iovec io={&format,1};
 struct msghdr msg={.msg_iov=&io,.msg_iovlen=1,.msg_control=data.c,.msg_controllen=sizeof(data.c)};
 if(recvmsg(stream,&msg,MSG_CMSG_CLOEXEC)!=1 || (msg.msg_flags&(MSG_TRUNC|MSG_CTRUNC)))return 0;
 struct cmsghdr *c=CMSG_FIRSTHDR(&msg);
 if(!c||c->cmsg_level!=SOL_SOCKET||c->cmsg_type!=SCM_RIGHTS||c->cmsg_len!=CMSG_LEN(sizeof fds))return 0;
 memcpy(fds,CMSG_DATA(c),sizeof fds);
 is_dma=format=='D';
 if(is_dma?(!dmabuf||!linear):format!='S')return 0;
 for(unsigned i=0;i<LG_SLOTS;i++){
  if(is_dma){
   struct zwp_linux_buffer_params_v1 *p=zwp_linux_dmabuf_v1_create_params(dmabuf);
   zwp_linux_buffer_params_v1_add_listener(p,&paramsListener,(void*)(uintptr_t)i);
   zwp_linux_buffer_params_v1_add(p,fds[i],0,0,LG_WIDTH*4,0,0);
   zwp_linux_buffer_params_v1_create(p,LG_WIDTH,LG_HEIGHT,XR24,0);
  }else{
   struct wl_shm_pool *p=wl_shm_create_pool(shm,fds[i],LG_BYTES);
   pictures[i]=wl_shm_pool_create_buffer(p,0,LG_WIDTH,LG_HEIGHT,LG_WIDTH*4,WL_SHM_FORMAT_XRGB8888);
   wl_shm_pool_destroy(p);
  }
  close(fds[i]);
 }
 if(wl_display_roundtrip(display)<0)return 0;
 for(unsigned i=0;i<LG_SLOTS;i++){
  if(!pictures[i])return 0;
  wl_buffer_add_listener(pictures[i],&bufferListener,(void*)(uintptr_t)i);
 }
 return 1;
}
static int loop(int listener){
 int phase=0;
 while(!closed){
  if(wl_display_dispatch_pending(display)<0)break;
  int want=wl_display_flush(display)<0;
  if(want&&errno!=EAGAIN)break;
  struct pollfd p[2]={{wl_display_get_fd(display),POLLIN|(want?POLLOUT:0),0},
                      {phase?stream:listener,POLLIN,0}};
  int rc=poll(p,2,500);
  if(rc<0&&errno==EINTR)continue;
  if(rc<0||((p[0].revents|p[1].revents)&(POLLHUP|POLLERR|POLLNVAL)))break;
  if(p[0].revents&POLLIN)if(wl_display_dispatch(display)<0)break;
  if(closed||!(p[1].revents&POLLIN))continue;
  if(!phase){
   stream=accept4(listener,NULL,NULL,SOCK_CLOEXEC);close(listener);
   struct ucred u={0};socklen_t len=sizeof u;
   if(stream<0||getsockopt(stream,SOL_SOCKET,SO_PEERCRED,&u,&len)||u.uid!=getuid())return 4;
   phase=1;
  }else if(phase==1){
   if(!get_buffers())return is_dma?42:5;
   phase=2;
  }else{
   uint8_t i;
   if(recv(stream,&i,1,0)!=1||i>=LG_SLOTS||(leases&(1u<<i)))break;
   leases|=1u<<i;
   wl_surface_attach(surface,pictures[i],0,0);
   wl_surface_damage(surface,0,0,INT32_MAX,INT32_MAX);
   wl_surface_commit(surface);
   if(!frames++)printf("live %s\n",is_dma?"dma":"shm");
   if(frames%300==0)printf("frames %u\n",frames);
  }
 }
 fprintf(stderr,"preview stopped, submitted %u frames\n",frames);
 return closed?0:is_dma&&!frames?42:6;
}
int main(int argc,char **argv){
 if(argc!=3)return 2;
 const char *name=argv[1],*prefix="wayland-pv-lg6-";
 size_t n=strlen(prefix);
 if(strncmp(name,prefix,n)||!name[n]||strspn(name+n,"0123456789")!=strlen(name+n))return 2;
 int listener=atoi(argv[2]);if(listener<3)return 2;
 prctl(PR_SET_PDEATHSIG,SIGTERM);if(getppid()==1)return 2;
 setvbuf(stdout,NULL,_IOLBF,0);signal(SIGPIPE,SIG_IGN);
 unsetenv("WAYLAND_SOCKET");
 display=wl_display_connect(name);
 if(!display)return 3;
 struct wl_registry *reg=wl_display_get_registry(display);
 wl_registry_add_listener(reg,&registry,NULL);
 if(wl_display_roundtrip(display)<0||!shell||!comp||!shm)return 3;
 surface=wl_compositor_create_surface(comp);
 if(viewporter)viewport=wp_viewporter_get_viewport(viewporter,surface);
 struct xdg_surface *xdg=xdg_wm_base_get_xdg_surface(shell,surface);
 xdg_surface_add_listener(xdg,&surfListener,NULL);
 struct xdg_toplevel *top=xdg_surface_get_toplevel(xdg);
 xdg_toplevel_add_listener(top,&topListener,NULL);
 xdg_toplevel_set_title(top,"PengVIn  ·  HDRFIX  /  LG");
 xdg_toplevel_set_app_id(top,"pengvin-hdr-preview");
 xdg_toplevel_set_fullscreen(top,NULL);
 wl_surface_commit(surface);
 while(!configured&&!closed)if(wl_display_dispatch(display)<0)return 3;
 if(closed)return 0;
 if(closed)return 0;
 printf("ready %s %d %d\n",linear?"dma":"shm",w,h);
 int result=loop(listener);
 wl_display_disconnect(display);
 return result;
}

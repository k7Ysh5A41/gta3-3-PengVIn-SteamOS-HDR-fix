// SPDX-License-Identifier: GPL-3.0-or-later
// A tiny, private compositor; no Steam session or physical display required.
#define _GNU_SOURCE
#include <assert.h>
#include <fcntl.h>
#include <stdio.h>
#include <stdlib.h>
#include <unistd.h>
#include <stdint.h>
#include <string.h>
#include <sys/mman.h>
#include <sys/socket.h>
#include <sys/wait.h>
#include <wayland-server.h>
#include "xdg-server.h"
#include "viewporter-server.h"
#include "../src/preview.h"
static struct wl_resource *xs,*top,*image;
static int configured,commits,fullscreen,vp,destw,desth;
static const int bounds[6][4]={
 {2560,1080,1920,1080},{1280,720,1280,720},{1024,768,1024,576},
 {1919,1079,1904,1071},{3440,1440,1920,1080},{2560,1080,1920,1080}};
static void configureNext(void){
 struct wl_array a;wl_array_init(&a);
 *(uint32_t*)wl_array_add(&a,sizeof(uint32_t))=XDG_TOPLEVEL_STATE_FULLSCREEN;
 xdg_toplevel_send_configure(top,bounds[commits][0],bounds[commits][1],&a);
 xdg_surface_send_configure(xs,11+commits);
 wl_array_release(&a);
}
static void destination(struct wl_client *c,struct wl_resource *r,int w,int h){destw=w;desth=h;}
static const struct wp_viewport_interface wp={.set_destination=destination};
static void getVP(struct wl_client*c,struct wl_resource*r,uint32_t id,struct wl_resource*surface){
 wl_resource_set_implementation(wl_resource_create(c,&wp_viewport_interface,1,id),&wp,NULL,NULL);
}
static const struct wp_viewporter_interface vpr={.get_viewport=getVP};
static void bindVP(struct wl_client*c,void*tag,uint32_t version,uint32_t id){
 wl_resource_set_implementation(wl_resource_create(c,&wp_viewporter_interface,1,id),&vpr,NULL,NULL);
}
static void scale(struct wl_client*c,struct wl_resource*r,int32_t n){
 assert(!vp&&n>0&&LG_WIDTH%n==0&&LG_HEIGHT%n==0);
 destw=LG_WIDTH/n;desth=LG_HEIGHT/n;
}
static void attach(struct wl_client *c,struct wl_resource *s,struct wl_resource *b,int32_t x,int32_t y){image=b;}
static void damage(struct wl_client *c,struct wl_resource *s,int32_t x,int32_t y,int32_t w,int32_t h){}
static void commit(struct wl_client *c,struct wl_resource *s){
 if(!configured){
  configureNext();
  configured=1;
 }else if(image){
  struct wl_shm_buffer *shm=wl_shm_buffer_get(image);
  assert(destw>0&&destw*9==desth*16);
  assert(destw<=bounds[commits][0]&&desth<=bounds[commits][1]);
  if(vp)assert(destw==bounds[commits][2]&&desth==bounds[commits][3]);
  assert(LG_WIDTH==1920&&LG_HEIGHT==1080);
  assert(fullscreen&&shm&&wl_shm_buffer_get_width(shm)==LG_WIDTH&&wl_shm_buffer_get_height(shm)==LG_HEIGHT);
  assert(wl_shm_buffer_get_format(shm)==WL_SHM_FORMAT_XRGB8888);
  assert(wl_shm_buffer_get_stride(shm)==LG_WIDTH*4);
  wl_shm_buffer_begin_access(shm);
  uint32_t color=*(uint32_t*)wl_shm_buffer_get_data(shm);
  assert(color==0xff123450u+(commits%3));
  wl_shm_buffer_end_access(shm);
  if(++commits==6)xdg_toplevel_send_close(top);else configureNext();
  wl_buffer_send_release(image);
 }
}
static const struct wl_surface_interface surf={.attach=attach,.damage=damage,.commit=commit,.set_buffer_scale=scale};
static void makeSurface(struct wl_client*c,struct wl_resource*r,uint32_t id){
 wl_resource_set_implementation(wl_resource_create(c,&wl_surface_interface,3,id),&surf,NULL,NULL);
}
static const struct wl_compositor_interface comp={.create_surface=makeSurface};
static void noop(struct wl_client*c,struct wl_resource*r,const char*str){}
static void full(struct wl_client*c,struct wl_resource*r,struct wl_resource*out){fullscreen=1;}
static const struct xdg_toplevel_interface role={.set_title=noop,.set_app_id=noop,.set_fullscreen=full};
static void toplevel(struct wl_client*c,struct wl_resource*r,uint32_t id){
 top=wl_resource_create(c,&xdg_toplevel_interface,1,id);wl_resource_set_implementation(top,&role,NULL,NULL);
}
static void ack(struct wl_client*c,struct wl_resource*r,uint32_t serial){assert(serial==11+commits);}
static const struct xdg_surface_interface xsurf={.get_toplevel=toplevel,.ack_configure=ack};
static void makeXSurface(struct wl_client*c,struct wl_resource*r,uint32_t id,struct wl_resource*surface){
 xs=wl_resource_create(c,&xdg_surface_interface,1,id);wl_resource_set_implementation(xs,&xsurf,NULL,NULL);
}
static const struct xdg_wm_base_interface wm={.get_xdg_surface=makeXSurface};
static void bindGlobal(struct wl_client*c,void*tag,uint32_t version,uint32_t id){
 const struct wl_interface*i=tag?&wl_compositor_interface:&xdg_wm_base_interface;
 wl_resource_set_implementation(wl_resource_create(c,i,version,id),tag?(const void*)&comp:(const void*)&wm,NULL,NULL);
}
int main(int argc,char**argv){
 alarm(12);
 int way[2],sock[2];
 assert(socketpair(AF_UNIX,SOCK_STREAM,0,way)==0&&socketpair(AF_UNIX,SOCK_SEQPACKET,0,sock)==0);
 pid_t pid=fork();assert(pid>=0);
 if(!pid){
  close(way[0]);close(sock[0]);
  char a[32],b[32];snprintf(a,sizeof a,"%d",way[1]);snprintf(b,sizeof b,"%d",sock[1]);
  setenv("TEST_WAYLAND_FD",a,1);
  execl(argv[1],argv[1],"wayland-pv-lg6-111",b,NULL);_exit(1);
 }
 close(way[1]);close(sock[1]);
 struct wl_display *d=wl_display_create();
 assert(d&&wl_display_init_shm(d)==0);
 vp=argc>2;
 if(vp)assert(wl_global_create(d,&wp_viewporter_interface,1,d,bindVP));
 assert(wl_global_create(d,&wl_compositor_interface,3,d,bindGlobal));
 assert(wl_global_create(d,&xdg_wm_base_interface,1,NULL,bindGlobal));
 assert(wl_client_create(d,way[0]));
 int fds[3];
 for(int i=0;i<3;i++){
  fds[i]=memfd_create("test",MFD_CLOEXEC);assert(fds[i]>=0&&ftruncate(fds[i],LG_BYTES)==0);
  uint32_t v=0xff123450u+i;assert(write(fds[i],&v,4)==4);
 }
 char msg='S';struct iovec io={&msg,1};char ancillary[CMSG_SPACE(sizeof fds)]={0};
 struct msghdr h={.msg_iov=&io,.msg_iovlen=1,.msg_control=ancillary,.msg_controllen=sizeof ancillary};
 struct cmsghdr *data=CMSG_FIRSTHDR(&h);data->cmsg_type=SCM_RIGHTS;data->cmsg_level=SOL_SOCKET;
 data->cmsg_len=CMSG_LEN(sizeof fds);memcpy(CMSG_DATA(data),fds,sizeof fds);
 assert(sendmsg(sock[0],&h,0)==1);
 for(int i=0;i<3;i++)close(fds[i]);
 int sent=0,released=0,status;
 for(;;){
  if(sent<6&&sent==released){uint8_t k=sent%3;assert(write(sock[0],&k,1)==1);sent++;}
  assert(wl_event_loop_dispatch(wl_display_get_event_loop(d),10)==0);
  wl_display_flush_clients(d);
  uint8_t k;if(recv(sock[0],&k,1,MSG_DONTWAIT)==1){assert(k==released%3);released++;}
  if(waitpid(pid,&status,WNOHANG)==pid)break;
 }
 assert(WIFEXITED(status)&&!WEXITSTATUS(status)&&commits==6&&released>=5);
 wl_display_destroy_clients(d);wl_display_destroy(d);
 printf("PASS: %s, 6 fullscreen sizes within bounds, SHM 1920x1080, reuse, close\n",vp?"viewport":"integer scale");
}

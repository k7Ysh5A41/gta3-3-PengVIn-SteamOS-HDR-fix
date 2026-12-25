// SPDX-License-Identifier: GPL-3.0-or-later
// Independent ring. No compositor roundtrip, encoder, or file I/O per frame.
// 0=free, 1=GPU pending, 2=fence complete, 3=leased to Wayland.
// Only the rendering thread touches Vulkan. The viewer receives three preview or eight direct fds
// exactly once. Each subsequent packet is one slot id, echoed upon release.
struct Mirror {
 Recorder gpu;
 int peer=-1;
 bool direct=false;
 std::atomic<int> modeReq{-1};std::atomic<bool> demand{false};
 int fds[DIRECT_SLOTS];
 Mirror(){std::fill_n(fds,DIRECT_SLOTS,-1);}
 void *maps[DIRECT_SLOTS]={};
 static constexpr size_t bytes=LG_BYTES;
 bool buffers(Device &d){
  for(int i=0;i<gpu.RING;i++){
   if(gpu.dma){
    VkMemoryGetFdInfoKHR fi{VK_STRUCTURE_TYPE_MEMORY_GET_FD_INFO_KHR};
    fi.memory=gpu.ring[i].mem;fi.handleType=VK_EXTERNAL_MEMORY_HANDLE_TYPE_DMA_BUF_BIT_EXT;
    TRY(d.exportFd(d.dev,&fi,&fds[i]));
   }else{
    fds[i]=memfd_create("pv-lg",MFD_CLOEXEC|MFD_ALLOW_SEALING);
    if(fds[i]<0||ftruncate(fds[i],bytes)||fcntl(fds[i],F_ADD_SEALS,F_SEAL_SHRINK|F_SEAL_GROW|F_SEAL_SEAL))return false;
    void *p=mmap(nullptr,bytes,PROT_READ|PROT_WRITE,MAP_SHARED,fds[i],0);
    if(p==MAP_FAILED)return false;
    maps[i]=p;
   }
  }
  char format=gpu.dma?'D':'S';
  iovec io{&format,1};msghdr h{};h.msg_iov=&io;h.msg_iovlen=1;
  alignas(cmsghdr) char control[CMSG_SPACE(sizeof(fds))]={};
  h.msg_control=control;h.msg_controllen=CMSG_SPACE(sizeof(int)*gpu.RING);
  auto msg=CMSG_FIRSTHDR(&h);
  msg->cmsg_level=SOL_SOCKET;msg->cmsg_type=SCM_RIGHTS;msg->cmsg_len=CMSG_LEN(sizeof(int)*gpu.RING);
  memcpy(CMSG_DATA(msg),fds,sizeof(int)*gpu.RING);
  return sendmsg(peer,&h,MSG_DONTWAIT|MSG_NOSIGNAL)==1;
 }
 void transfer(){
  while(!gpu.closing){
   pollfd p{peer,POLLIN,0};
   int result=poll(&p,1,1);
   if(result<0&&errno==EINTR)continue;
   if(result<0||(p.revents&(POLLERR|POLLNVAL|POLLHUP)))break;
   if(result>0){
    uint32_t ix=0;
    auto count=recv(peer,&ix,sizeof ix,MSG_DONTWAIT|MSG_TRUNC);
    if(direct&&count==4&&ix<=480){modeReq=ix;demand=true;continue;}
    if(count!=1||ix>=gpu.RING||gpu.ring[ix].state.load()!=3)break;
    gpu.ring[ix].state.store(0);
   }
   // Most recent completed frame wins. Never wait for a delayed display.
   bool paced=direct&&modeReq.load()==1;
   int newest=-1;
   for(int i=0;i<gpu.RING;i++)if(gpu.ring[i].state.load()==2)
       if(newest<0||(paced?sequence[i]<sequence[newest]:sequence[i]>sequence[newest]))newest=i;
   if(newest>=0){
    if(!paced)for(int i=0;i<gpu.RING;i++)if(i!=newest&&gpu.ring[i].state.load()==2&&sequence[i]<sequence[newest])gpu.ring[i].state.store(0);
    auto &slot=gpu.ring[newest];
    if(!gpu.dma)memcpy(maps[newest],slot.data,bytes);
    slot.state.store(3);
    unsigned char ix=(unsigned char)newest;
    if(send(peer,&ix,1,MSG_NOSIGNAL|MSG_DONTWAIT)!=1)break;
    gpu.sent++;
   }
  }
  gpu.broken=true;
 }
 unsigned sequence[DIRECT_SLOTS]={};
 bool start(Device &d,Chain &c,int session,int mode,bool requestDMA,int fps,const char *dir,const char *socketPath=nullptr){
  direct=socketPath!=nullptr;
  if(direct)gpu.RING=DIRECT_SLOTS;
  gpu.dir=dir;gpu.id=session;gpu.preview=true;gpu.bytes=bytes;
  gpu.width=LG_WIDTH;gpu.height=LG_HEIGHT;gpu.post=mode==1;gpu.rate=fps;
  gpu.dma=requestDMA&&d.exportFd;
  sockaddr_un address{};address.sun_family=AF_UNIX;
  if(direct){if(strlen(socketPath)>=sizeof address.sun_path)return false;strcpy(address.sun_path,socketPath);}
  else if(snprintf(address.sun_path,sizeof address.sun_path,"%s/" LG_SOCKET,dir)>=(int)sizeof address.sun_path)return false;
  peer=socket(AF_UNIX,SOCK_SEQPACKET|SOCK_NONBLOCK|SOCK_CLOEXEC,0);
  if(peer<0||connect(peer,(sockaddr*)&address,sizeof address))return false;
  ucred cred{};socklen_t l=sizeof cred;
  if(getsockopt(peer,SOL_SOCKET,SO_PEERCRED,&cred,&l)||cred.uid!=getuid())return false;
  if(!gpu.prepare(d,c)||!buffers(d)){
   if(gpu.dma&&!direct)statistic(dir,"mirror-shm","1\n");
   return false;
  }
  try{gpu.worker=std::thread(&Mirror::transfer,this);}catch(...){return false;}
  logline("%s %ux%u -> %ux%u %s @%d\n",direct?"PV-direct 1.1":"LG preview",c.w,c.h,LG_WIDTH,LG_HEIGHT,gpu.dma?"DMA-BUF":"shm",fps);
  return true;
 }
 void closeLink(Device &d){
  gpu.closing=true;
  if(gpu.worker.joinable())gpu.worker.join();
  if(peer>=0)close(peer);
  for(int i=0;i<gpu.RING;i++){
   if(maps[i])munmap(maps[i],bytes);
   if(fds[i]>=0)close(fds[i]);
  }
  gpu.release(d);
  logline("LG preview closed frames=%u busy=%u\n",gpu.sent.load(),gpu.dropped.load());
 }
 Surface *submit(Device &d,Chain &c,unsigned image,bool active){
  gpu.pollReady(d);
  auto now=clockNS();
  if(gpu.broken)return nullptr;
  int rate=direct?modeReq.load():gpu.rate;
  if(rate<0||(rate==1&&!demand.exchange(false)))return nullptr;
  if(rate!=gpu.rate){gpu.rate=rate;gpu.next=0;}
  if(now<gpu.next)return nullptr;
  if(rate>1){
  int64_t period=1000000000LL/gpu.rate;
  if(!gpu.next||now-gpu.next>period*2)gpu.next=now;
  do{gpu.next+=period;}while(gpu.next<=now);}
  for(unsigned j=0;j<gpu.RING;j++){
   unsigned i=(j+gpu.index)%gpu.RING;
   auto &s=gpu.ring[i];
   if(s.state.load()!=0)continue;
   sequence[i]=gpu.index;
   if(gpu.record(d,c,s,image,active&&gpu.post))return &s;
   gpu.broken=true;
   return nullptr;
  }
  gpu.dropped++;return nullptr;
 }
};
static Surface *mirrorTick(Device &d,Chain &c,unsigned idx,bool active,const char *dir){
 if(!dir)return nullptr;
 auto now=clockNS();
 if(now>=c.mirrorCheck){
  c.mirrorCheck=now+100000000;
  int id=0,mode=0,dma=0,fps=0;
  FILE *f=fopen((std::string(dir)+"/mirror-target").c_str(),"r");
  if(f){
   if(fscanf(f,"%d%d%d%d",&id,&mode,&dma,&fps)!=4||id<1||mode<1||mode>2||fps<24||fps>75||
     access((std::string(dir)+"/panel-ok").c_str(),F_OK))id=0;
   fclose(f);
  }
  if(c.mirror&&(c.mirror->gpu.id!=id||c.mirror->gpu.broken)){
   c.mirror->closeLink(d);c.mirror.reset();
  }
  if(id&&!c.mirror){
   c.mirror=std::make_unique<Mirror>();
   if(!c.mirror->start(d,c,id,mode,dma,fps,dir)){
    c.mirror->closeLink(d);c.mirror.reset();c.mirrorCheck=now+600000000;
   }
  }
  if(c.mirror)c.mirror->gpu.post=(mode==1);
 }
 return c.mirror?c.mirror->submit(d,c,idx,active):nullptr;
}

static Surface *obsTick(Device &d,Chain &c,unsigned idx,bool active,const char *dir){
 if(!dir)return nullptr;
 auto now=clockNS();
 if(c.stream||c.rec){
  if(!c.measure)c.measure=now;
  ++c.presents;
  if(now-c.measure>=5000000000LL){
   logline("PV-direct %s present=%.2f/s OBS total=%u busy=%u mode=%d rec total=%u busy=%u\n",c.sdr?"SDR":"HDR",c.presents*1.e9/(now-c.measure),
    c.stream?c.stream->gpu.sent.load():0,c.stream?c.stream->gpu.dropped.load():0,c.stream?c.stream->modeReq.load():-1,
    c.rec?c.rec->sent.load():0,c.rec?c.rec->dropped.load():0);
   c.measure=now;c.presents=0;
  }
 }else{c.measure=0;c.presents=0;}
 if(c.stream&&c.stream->gpu.broken){
  c.stream->closeLink(d);c.stream.reset();c.obsCheck=now+300000000;
 }
 if(!c.stream&&now>=c.obsCheck){
  c.obsCheck=now+500000000;
  const char* home=getenv("HOME");if(!home)return nullptr;
  for(auto root:{"/.config/obs-studio/pv-direct.sock","/.var/app/com.obsproject.Studio/config/obs-studio/pv-direct.sock"}){
   for(bool shm:{true,false}){
    std::string name=std::string(home)+root+(shm?".shm":"");
    struct stat st{};
    if(lstat(name.c_str(),&st)||!S_ISSOCK(st.st_mode)||st.st_uid!=getuid())continue;
    auto client=std::make_unique<Mirror>();
    if(client->start(d,c,1,1,!shm&&!c.forceSHM,60,dir,name.c_str())){
     c.stream=std::move(client);return nullptr;
    }
    if(client->gpu.dma&&client->gpu.pipeline)c.forceSHM=true;
    client->closeLink(d);
   }
  }
 }
 return c.stream?c.stream->submit(d,c,idx,active):nullptr;
}

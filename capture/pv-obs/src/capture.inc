// SPDX-License-Identifier: GPL-3.0-or-later
// Three asynchronous coherent readbacks. Only the presentation thread calls
// Vulkan. The writer never touches a buffer until its frame fence completes.
static int64_t clockNS(){
 timespec t{};clock_gettime(CLOCK_MONOTONIC,&t);return t.tv_sec*1000000000LL+t.tv_nsec;
}
static void statistic(const std::string &dir,const char *name,const char *fmt,...){
 char s[192];va_list ap;va_start(ap,fmt);int n=vsnprintf(s,sizeof s,fmt,ap);va_end(ap);
 auto dest=dir+"/"+name,tmp=dest+".tmp";
 int f=open(tmp.c_str(),O_CLOEXEC|O_WRONLY|O_CREAT|O_TRUNC|O_NOFOLLOW,0600);
 if(f>=0){bool ok=n>0&&size_t(n)<sizeof s&&write(f,s,n)==n;close(f);if(ok)rename(tmp.c_str(),dest.c_str());}
}
struct Surface {
 int64_t tick=0;
 VkBuffer buf{};VkDeviceMemory mem{};VkDescriptorSet set{};VkCommandBuffer cmd{};
 void *data=nullptr;VkFence fence{};std::atomic<int> state{0}; // free, submitted, ready
};
struct Recorder{
 unsigned RING=LG_SLOTS;
 bool preview=false,dma=false;
 Surface ring[DIRECT_SLOTS];
 VkDescriptorSetLayout sets{};VkDescriptorPool pool{};VkPipelineLayout layout{};
 VkPipeline pipeline{};VkShaderModule module{};VkCommandPool cmds{};
 int fd=-1,rate=60,post=0,id=0;unsigned width=0,height=0;size_t bytes=0;
 int64_t next=0,origin=0;unsigned index=0;
 std::atomic<unsigned> sent{0},dropped{0};
 std::atomic<bool> closing{false},broken{false};
 std::thread worker;
 std::string dir;
 void pump(){
  sigset_t blocked;sigemptyset(&blocked);sigaddset(&blocked,SIGPIPE);
  pthread_sigmask(SIG_BLOCK,&blocked,nullptr);
  unsigned idx=0;int64_t idleCheck=0,expected=0;
  for(;;){
   auto &s=ring[idx%RING];
   if(s.state.load()!=2){
    if(closing.load())break;
    // A paused game may stop presenting altogether. Close the pipe even
    // then, so the encoder can finish before the game resumes.
    if(clockNS()>=idleCheck){
     idleCheck=clockNS()+200000000;
     int wanted=0;
     FILE *f=fopen((dir+"/rec-active").c_str(),"r");
     if(f){if(fscanf(f,"%d",&wanted)!=1)wanted=0;fclose(f);}
     if(wanted!=id){close(fd);fd=-1;return;}
    }
    usleep(750);continue;
   }
   if(s.tick<expected||s.tick-expected>rate*2){logline("record stalled, ending gap=%lld\n",(long long)(s.tick-expected));broken=true;return;}
   while(expected<=s.tick){
   size_t pos=0;auto last=clockNS();
   while(pos<bytes){
    ssize_t n=write(fd,(char*)s.data+pos,bytes-pos);
    if(n>0){pos+=n;last=clockNS();continue;}
    if(n<0&&errno==EINTR)continue;
    if(n<0&&errno==EAGAIN&&clockNS()-last<(closing.load()?250000000LL:3000000000LL)){
     pollfd p{fd,POLLOUT,0};poll(&p,1,10);continue;
    }
    broken.store(true);return;
   }
   sent++;expected++;}
   s.state.store(0);idx++;
  }
 }
 void pollReady(Device &d,VkFence waited=VK_NULL_HANDLE){
  for(auto &s:ring)if(s.state.load()==1&&(s.fence==waited||
      d.WaitForFences(d.dev,1,&s.fence,VK_TRUE,0)==VK_SUCCESS))s.state.store(2);
 }
 void stats(int code){
  statistic(dir,"rec-stats","%d %u %u %d\n",id,sent.load(),dropped.load(),code);
 }
 void release(Device &d){
  auto h=d.dev;
  for(auto &s:ring)if(s.state.load()==1){
   if(d.WaitForFences(h,1,&s.fence,VK_TRUE,UINT64_MAX)==VK_SUCCESS)s.state.store(2);
  }
  closing.store(true);if(worker.joinable())worker.join();
  if(fd>=0)close(fd);
  if(cmds)d.DestroyCommandPool(h,cmds,nullptr);
  if(pipeline)d.DestroyPipeline(h,pipeline,nullptr);
  if(module)d.DestroyShaderModule(h,module,nullptr);
  if(layout)d.DestroyPipelineLayout(h,layout,nullptr);
  if(pool)d.DestroyDescriptorPool(h,pool,nullptr);
  if(sets)d.DestroyDescriptorSetLayout(h,sets,nullptr);
  for(auto &s:ring){
   if(s.data)d.UnmapMemory(h,s.mem);
   if(s.buf)d.DestroyBuffer(h,s.buf,nullptr);
   if(s.mem)d.FreeMemory(h,s.mem,nullptr);
  }
  if(preview)return;
  stats(broken?3:2);
  logline("record end id=%d sent=%u busy=%u broken=%d repeats=%u\n",id,sent.load(),dropped.load(),int(broken.load()),sent.load()>index?sent.load()-index:0);
 }
 bool start(Device &d,Chain &c){
  bytes=size_t(width)*height*3;
  std::string fifo=dir+"/frames-"+std::to_string(id);
  fd=open(fifo.c_str(),O_CLOEXEC|O_NOFOLLOW|O_WRONLY|O_NONBLOCK);
  struct stat st{};if(fd<0||fstat(fd,&st)||!S_ISFIFO(st.st_mode))return false;
  fcntl(fd,F_SETPIPE_SZ,1024*1024);
  if(!prepare(d,c))return false;
  try{worker=std::thread(&Recorder::pump,this);}catch(...){return false;}
  logline("record start %ux%u -> %ux%u %d fps post=%d\n",c.w,c.h,width,height,rate,post);
  stats(1);return true;
 }
 bool prepare(Device &d,Chain &c){
  auto h=d.dev;
  VkDescriptorSetLayoutBinding b[2]={{0,VK_DESCRIPTOR_TYPE_STORAGE_BUFFER,1,VK_SHADER_STAGE_COMPUTE_BIT,nullptr},
   {1,VK_DESCRIPTOR_TYPE_STORAGE_BUFFER,1,VK_SHADER_STAGE_COMPUTE_BIT,nullptr}};
  VkDescriptorSetLayoutCreateInfo sc{VK_STRUCTURE_TYPE_DESCRIPTOR_SET_LAYOUT_CREATE_INFO};sc.bindingCount=2;sc.pBindings=b;
  TRY(d.CreateDescriptorSetLayout(h,&sc,nullptr,&sets));
  VkDescriptorPoolSize ps{VK_DESCRIPTOR_TYPE_STORAGE_BUFFER,2*RING};
  VkDescriptorPoolCreateInfo pc{VK_STRUCTURE_TYPE_DESCRIPTOR_POOL_CREATE_INFO};pc.maxSets=RING;pc.poolSizeCount=1;pc.pPoolSizes=&ps;
  TRY(d.CreateDescriptorPool(h,&pc,nullptr,&pool));
  VkPushConstantRange range{VK_SHADER_STAGE_COMPUTE_BIT,0,20};
  VkPipelineLayoutCreateInfo pi{VK_STRUCTURE_TYPE_PIPELINE_LAYOUT_CREATE_INFO};pi.setLayoutCount=1;pi.pSetLayouts=&sets;
  pi.pushConstantRangeCount=1;pi.pPushConstantRanges=&range;TRY(d.CreatePipelineLayout(h,&pi,nullptr,&layout));
  VkShaderModuleCreateInfo sm{VK_STRUCTURE_TYPE_SHADER_MODULE_CREATE_INFO};sm.codeSize=preview?sizeof(mirrorShader):sizeof(p010);sm.pCode=preview?mirrorShader:p010;
  TRY(d.CreateShaderModule(h,&sm,nullptr,&module));
  VkComputePipelineCreateInfo ci{VK_STRUCTURE_TYPE_COMPUTE_PIPELINE_CREATE_INFO};ci.layout=layout;
  ci.stage.sType=VK_STRUCTURE_TYPE_PIPELINE_SHADER_STAGE_CREATE_INFO;ci.stage.stage=VK_SHADER_STAGE_COMPUTE_BIT;ci.stage.module=module;ci.stage.pName="main";
  TRY(d.CreateComputePipelines(h,VK_NULL_HANDLE,1,&ci,nullptr,&pipeline));
  VkCommandPoolCreateInfo cp{VK_STRUCTURE_TYPE_COMMAND_POOL_CREATE_INFO};cp.queueFamilyIndex=c.family;cp.flags=VK_COMMAND_POOL_CREATE_RESET_COMMAND_BUFFER_BIT;
  TRY(d.CreateCommandPool(h,&cp,nullptr,&cmds));
  for(unsigned iSlot=0;iSlot<RING;iSlot++){
   auto &s=ring[iSlot];
   VkBufferCreateInfo bc{VK_STRUCTURE_TYPE_BUFFER_CREATE_INFO};bc.size=bytes;bc.usage=VK_BUFFER_USAGE_STORAGE_BUFFER_BIT;
   VkExternalMemoryBufferCreateInfo ex{VK_STRUCTURE_TYPE_EXTERNAL_MEMORY_BUFFER_CREATE_INFO};
   ex.handleTypes=VK_EXTERNAL_MEMORY_HANDLE_TYPE_DMA_BUF_BIT_EXT;
   if(dma)bc.pNext=&ex;
   TRY(d.CreateBuffer(h,&bc,nullptr,&s.buf));VkMemoryRequirements req;d.GetBufferMemoryRequirements(h,s.buf,&req);
   VkMemoryAllocateInfo ma{VK_STRUCTURE_TYPE_MEMORY_ALLOCATE_INFO};ma.allocationSize=req.size;ma.memoryTypeIndex=UINT32_MAX;
   for(unsigned i=0;i<d.memory.memoryTypeCount;i++){
    auto flags=d.memory.memoryTypes[i].propertyFlags;
    VkMemoryPropertyFlags want=dma?VkMemoryPropertyFlags(VK_MEMORY_PROPERTY_DEVICE_LOCAL_BIT):VkMemoryPropertyFlags(VK_MEMORY_PROPERTY_HOST_COHERENT_BIT|VK_MEMORY_PROPERTY_HOST_VISIBLE_BIT);
    if((req.memoryTypeBits&(1u<<i))&&(flags&want)==want){
     ma.memoryTypeIndex=i;if(dma||(flags&VK_MEMORY_PROPERTY_HOST_CACHED_BIT))break;
    }
   }
   if(ma.memoryTypeIndex==UINT32_MAX)return false;
   VkExportMemoryAllocateInfo em{VK_STRUCTURE_TYPE_EXPORT_MEMORY_ALLOCATE_INFO};
   VkMemoryDedicatedAllocateInfo da{VK_STRUCTURE_TYPE_MEMORY_DEDICATED_ALLOCATE_INFO};
   if(dma){da.buffer=s.buf;em.pNext=&da;em.handleTypes=ex.handleTypes;ma.pNext=&em;}
   TRY(d.AllocateMemory(h,&ma,nullptr,&s.mem));TRY(d.BindBufferMemory(h,s.buf,s.mem,0));
   if(!dma){TRY(d.MapMemory(h,s.mem,0,bytes,0,&s.data));}
   VkDescriptorSetAllocateInfo sa{VK_STRUCTURE_TYPE_DESCRIPTOR_SET_ALLOCATE_INFO};sa.descriptorPool=pool;sa.descriptorSetCount=1;sa.pSetLayouts=&sets;
   TRY(d.AllocateDescriptorSets(h,&sa,&s.set));
   VkDescriptorBufferInfo ds[2]={{c.buf,0,VkDeviceSize(c.w)*c.h*4},{s.buf,0,bytes}};
   VkWriteDescriptorSet wr[2]{};
   for(int j=0;j<2;j++){
    wr[j].sType=VK_STRUCTURE_TYPE_WRITE_DESCRIPTOR_SET;wr[j].dstSet=s.set;wr[j].dstBinding=j;
    wr[j].descriptorCount=1;wr[j].descriptorType=VK_DESCRIPTOR_TYPE_STORAGE_BUFFER;wr[j].pBufferInfo=ds+j;
   }
   d.UpdateDescriptorSets(h,2,wr,0,nullptr);
   VkCommandBufferAllocateInfo ba{VK_STRUCTURE_TYPE_COMMAND_BUFFER_ALLOCATE_INFO};ba.commandPool=cmds;ba.commandBufferCount=1;
   TRY(d.AllocateCommandBuffers(h,&ba,&s.cmd));TRY(d.init(h,s.cmd));
  }
  return true;
 }
 bool record(Device &d,Chain &c,Surface &s,unsigned imageIndex,bool useMatrixOutput){
  auto cmd=s.cmd;
  VkCommandBufferBeginInfo begin{VK_STRUCTURE_TYPE_COMMAND_BUFFER_BEGIN_INFO};begin.flags=VK_COMMAND_BUFFER_USAGE_ONE_TIME_SUBMIT_BIT;
  TRY(d.BeginCommandBuffer(cmd,&begin));
  constexpr auto tr=VK_PIPELINE_STAGE_TRANSFER_BIT,cs=VK_PIPELINE_STAGE_COMPUTE_SHADER_BIT,all=VK_PIPELINE_STAGE_ALL_COMMANDS_BIT;
  VkMemoryBarrier mb{VK_STRUCTURE_TYPE_MEMORY_BARRIER};
  if(!useMatrixOutput){
   VkImageMemoryBarrier im{VK_STRUCTURE_TYPE_IMAGE_MEMORY_BARRIER};
   im.image=c.images[imageIndex];im.srcQueueFamilyIndex=im.dstQueueFamilyIndex=VK_QUEUE_FAMILY_IGNORED;
   im.subresourceRange={VK_IMAGE_ASPECT_COLOR_BIT,0,1,0,1};
   im.oldLayout=VK_IMAGE_LAYOUT_PRESENT_SRC_KHR;im.newLayout=VK_IMAGE_LAYOUT_TRANSFER_SRC_OPTIMAL;
   im.srcAccessMask=VK_ACCESS_MEMORY_WRITE_BIT;im.dstAccessMask=VK_ACCESS_TRANSFER_READ_BIT;
   mb.srcAccessMask=VK_ACCESS_MEMORY_WRITE_BIT;mb.dstAccessMask=VK_ACCESS_TRANSFER_WRITE_BIT;
   d.CmdPipelineBarrier(cmd,all,tr,0,1,&mb,0,nullptr,1,&im);
   VkBufferImageCopy copy{};copy.imageSubresource={1,0,0,1};copy.imageExtent={c.w,c.h,1};
   d.CmdCopyImageToBuffer(cmd,im.image,im.newLayout,c.buf,1,&copy);
   im.oldLayout=im.newLayout;im.newLayout=VK_IMAGE_LAYOUT_PRESENT_SRC_KHR;
   im.srcAccessMask=VK_ACCESS_TRANSFER_READ_BIT;im.dstAccessMask=0;
   d.CmdPipelineBarrier(cmd,tr,all,0,0,nullptr,0,nullptr,1,&im);
  }
  mb.srcAccessMask=VK_ACCESS_MEMORY_WRITE_BIT;mb.dstAccessMask=VK_ACCESS_SHADER_READ_BIT;
  d.CmdPipelineBarrier(cmd,all,cs,0,1,&mb,0,nullptr,0,nullptr);
  VkBufferMemoryBarrier barrier{VK_STRUCTURE_TYPE_BUFFER_MEMORY_BARRIER};
  if(dma){
   // Every output pixel is replaced. Reacquire a released foreign buffer
   // only after the compositor has returned it via wl_buffer.release.
   barrier.buffer=s.buf;barrier.size=VK_WHOLE_SIZE;
   if(s.fence){
    barrier.srcQueueFamilyIndex=VK_QUEUE_FAMILY_FOREIGN_EXT;barrier.dstQueueFamilyIndex=c.family;
    barrier.dstAccessMask=VK_ACCESS_SHADER_WRITE_BIT;
    d.CmdPipelineBarrier(cmd,VK_PIPELINE_STAGE_TOP_OF_PIPE_BIT,cs,0,0,nullptr,1,&barrier,0,nullptr);
   }
  }
  d.CmdBindPipeline(cmd,VK_PIPELINE_BIND_POINT_COMPUTE,pipeline);
  d.CmdBindDescriptorSets(cmd,VK_PIPELINE_BIND_POINT_COMPUTE,layout,0,1,&s.set,0,nullptr);
  uint32_t args[]={c.w,c.h,width,height,c.bgr|((preview&&useMatrixOutput)?2u:0u)};
  d.CmdPushConstants(cmd,layout,VK_SHADER_STAGE_COMPUTE_BIT,0,sizeof args,args);
  unsigned tile=preview?16:32;
  d.CmdDispatch(cmd,(width+tile-1)/tile,(height+tile-1)/tile,1);
  if(dma){
   barrier.srcQueueFamilyIndex=c.family;barrier.dstQueueFamilyIndex=VK_QUEUE_FAMILY_FOREIGN_EXT;
   barrier.srcAccessMask=VK_ACCESS_SHADER_WRITE_BIT;barrier.dstAccessMask=0;
   d.CmdPipelineBarrier(cmd,cs,VK_PIPELINE_STAGE_BOTTOM_OF_PIPE_BIT,0,0,nullptr,1,&barrier,0,nullptr);
  }
  mb.srcAccessMask=VK_ACCESS_SHADER_WRITE_BIT|VK_ACCESS_SHADER_READ_BIT;
  mb.dstAccessMask=VK_ACCESS_HOST_READ_BIT|VK_ACCESS_TRANSFER_WRITE_BIT;
  d.CmdPipelineBarrier(cmd,cs,VK_PIPELINE_STAGE_HOST_BIT|tr,0,1,&mb,0,nullptr,0,nullptr);
  TRY(d.EndCommandBuffer(cmd));return true;
 }
 Surface *nextFrame(Device &d,Chain &c,uint32_t idx,bool active){
  pollReady(d);
  auto now=clockNS();
  if(broken||now<next)return nullptr;
  if(!origin)origin=now;
  auto tick=(now-origin)*rate/1000000000LL;
  next=origin+((tick+1)*1000000000LL+rate-1)/rate;
  auto &s=ring[index%RING];if(s.state.load()){dropped++;return nullptr;}
  s.tick=tick;
  if(!record(d,c,s,idx,active&&post)){broken=true;return nullptr;}
  return &s;
 }
};
static void closeRecording(Device &d,Chain &c){
 if(c.rec){c.rec->release(d);c.rec.reset();}
}
static Surface *captureTick(Device &d,Chain &c,uint32_t idx,bool active,const char *dir){
 if(!dir)return nullptr;
 auto now=clockNS();
 if(now>=c.check){
  c.check=now+(c.rec?100000000:180000000);
  bool safe=c.sdr||access((std::string(dir)+"/panel-ok").c_str(),F_OK)==0;
  if(safe)statistic(dir,"rec-source","%u %u %lld %d\n",c.w,c.h,(long long)now,int(c.sdr));
  int id=0,rate=0,post=0,sd=0;unsigned w=0,h=0;
  FILE *f=fopen((std::string(dir)+"/rec-active").c_str(),"r");
  if(f){
   if(fscanf(f,"%d%u%u%d%d%d",&id,&w,&h,&rate,&post,&sd)!=6||sd!=int(c.sdr))id=0;
   fclose(f);
  }
  if(!safe||id<1||!((w==1920&&h==1080)||(w==2560&&h==1440)||(w==3840&&h==2160))||
     (rate!=30&&rate!=60)||post<0||post>1||c.w*9!=c.h*16)id=0;
  if(c.rec&&(c.rec->id!=id||c.rec->broken))closeRecording(d,c);
  if(id&&id!=c.lastID&&!c.rec){
   c.lastID=id;c.rec=std::make_unique<Recorder>();
   auto &r=*c.rec;r.id=id;r.width=w;r.height=h;r.rate=rate;r.post=post;r.dir=dir;
   if(!r.start(d,c)){r.broken=true;closeRecording(d,c);}
  }
  if(c.rec)c.rec->stats(1);
 }
 return c.rec?c.rec->nextFrame(d,c,idx,active):nullptr;
}

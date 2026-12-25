// SPDX-License-Identifier: GPL-3.0-or-later
// A single RGB10 readback separate from the video conversion ring.
struct Shot {
 VkBuffer buf{}; VkDeviceMemory mem{}; void *data=nullptr;
 std::vector<VkCommandBuffer> commands;
 VkFence pending{};std::thread task;std::atomic<bool> writing{false};
 std::string dir;int64_t check=0;bool ready=false;
 bool init(Device &d,Chain &c){
  auto h=d.dev;
  VkBufferCreateInfo b{VK_STRUCTURE_TYPE_BUFFER_CREATE_INFO};b.size=4ull*c.w*c.h;b.usage=VK_BUFFER_USAGE_TRANSFER_DST_BIT;
  TRY(d.CreateBuffer(h,&b,nullptr,&buf));
  VkMemoryRequirements req;d.GetBufferMemoryRequirements(h,buf,&req);
  VkMemoryAllocateInfo ma{VK_STRUCTURE_TYPE_MEMORY_ALLOCATE_INFO};ma.allocationSize=req.size;ma.memoryTypeIndex=UINT32_MAX;
  for(unsigned i=0;i<d.memory.memoryTypeCount;i++){
   auto flags=d.memory.memoryTypes[i].propertyFlags;
   auto need=VK_MEMORY_PROPERTY_HOST_VISIBLE_BIT|VK_MEMORY_PROPERTY_HOST_COHERENT_BIT;
   if((req.memoryTypeBits&(1u<<i))&&(flags&need)==unsigned(need)){
    ma.memoryTypeIndex=i;if(flags&VK_MEMORY_PROPERTY_HOST_CACHED_BIT)break;
   }
  }
  if(ma.memoryTypeIndex==UINT32_MAX)return false;
  TRY(d.AllocateMemory(h,&ma,nullptr,&mem));TRY(d.BindBufferMemory(h,buf,mem,0));
  TRY(d.MapMemory(h,mem,0,b.size,0,&data));
  for(auto image:c.images){
   VkCommandBuffer cmd{};VkCommandBufferAllocateInfo a{VK_STRUCTURE_TYPE_COMMAND_BUFFER_ALLOCATE_INFO};
   a.commandPool=c.commands;a.commandBufferCount=1;
   TRY(d.AllocateCommandBuffers(h,&a,&cmd));TRY(d.init(h,cmd));
   VkCommandBufferBeginInfo begin{VK_STRUCTURE_TYPE_COMMAND_BUFFER_BEGIN_INFO};TRY(d.BeginCommandBuffer(cmd,&begin));
   VkImageMemoryBarrier im{VK_STRUCTURE_TYPE_IMAGE_MEMORY_BARRIER};
   im.image=image;im.srcQueueFamilyIndex=im.dstQueueFamilyIndex=VK_QUEUE_FAMILY_IGNORED;
   im.subresourceRange={VK_IMAGE_ASPECT_COLOR_BIT,0,1,0,1};
   im.oldLayout=VK_IMAGE_LAYOUT_PRESENT_SRC_KHR;im.newLayout=VK_IMAGE_LAYOUT_TRANSFER_SRC_OPTIMAL;
   im.srcAccessMask=VK_ACCESS_MEMORY_WRITE_BIT;im.dstAccessMask=VK_ACCESS_TRANSFER_READ_BIT;
   d.CmdPipelineBarrier(cmd,VK_PIPELINE_STAGE_ALL_COMMANDS_BIT,VK_PIPELINE_STAGE_TRANSFER_BIT,0,0,nullptr,0,nullptr,1,&im);
   VkBufferImageCopy reg{};reg.imageSubresource={1,0,0,1};reg.imageExtent={c.w,c.h,1};
   d.CmdCopyImageToBuffer(cmd,image,im.newLayout,buf,1,&reg);
   im.oldLayout=im.newLayout;im.newLayout=VK_IMAGE_LAYOUT_PRESENT_SRC_KHR;
   im.srcAccessMask=VK_ACCESS_TRANSFER_READ_BIT;im.dstAccessMask=0;
   VkMemoryBarrier m{VK_STRUCTURE_TYPE_MEMORY_BARRIER};m.srcAccessMask=VK_ACCESS_TRANSFER_WRITE_BIT;m.dstAccessMask=VK_ACCESS_HOST_READ_BIT;
   d.CmdPipelineBarrier(cmd,VK_PIPELINE_STAGE_TRANSFER_BIT,VK_PIPELINE_STAGE_HOST_BIT|VK_PIPELINE_STAGE_ALL_COMMANDS_BIT,0,1,&m,0,nullptr,1,&im);
   TRY(d.EndCommandBuffer(cmd));commands.push_back(cmd);
  }
  return ready=true;
 }
 void flush(Device &d,Chain &c,bool wait=false){
  if(!pending||d.WaitForFences(d.dev,1,&pending,VK_TRUE,wait?UINT64_MAX:0)!=VK_SUCCESS)return;
  pending={};writing=true;
  try{task=std::thread([this,w=c.w,h=c.h,b=c.bgr]{
    auto temp=dir+"/shot.part",file=dir+"/shot.raw";
    int f=open(temp.c_str(),O_WRONLY|O_CREAT|O_TRUNC|O_CLOEXEC|O_NOFOLLOW,0600);
    size_t pos=0,len=4ull*w*h;
    while(f>=0&&pos<len){auto n=write(f,(char*)data+pos,len-pos);if(n<0&&errno==EINTR)continue;if(n<=0)break;pos+=n;}
    if(f>=0)close(f);
    if(pos==len&&!rename(temp.c_str(),file.c_str()))statistic(dir,"shot-ready","%u %u %u\n",w,h,b);
    else{unlink(temp.c_str());statistic(dir,"shot-status","3\n");}
    writing=false;
  });}catch(...){writing=false;statistic(dir,"shot-status","3\n");}
 }
 VkCommandBuffer tick(Device &d,Chain &c,unsigned idx,const char *path){
  flush(d,c);
  if(!path||pending||writing||clockNS()<check)return {};
  check=clockNS()+20000000;
  if(task.joinable())task.join();
  std::string request=std::string(path)+"/shot-request";
  if(access(request.c_str(),F_OK))return {};
  dir=path;
  if(!access((dir+"/shot.raw").c_str(),F_OK)||!access((dir+"/shot-ready").c_str(),F_OK))return {};
  if(unlink(request.c_str()))return {};
  if((!c.sdr&&access((dir+"/panel-ok").c_str(),F_OK))||(!ready&&(buf||!init(d,c)))){statistic(dir,"shot-status","3\n");return {};}
  statistic(dir,"shot-status","1\n");
  return commands[idx];
 }
 void release(Device &d,Chain &c){
  flush(d,c,true);if(task.joinable())task.join();
  if(data)d.UnmapMemory(d.dev,mem);
  if(buf)d.DestroyBuffer(d.dev,buf,nullptr);
  if(mem)d.FreeMemory(d.dev,mem,nullptr);
 }
};

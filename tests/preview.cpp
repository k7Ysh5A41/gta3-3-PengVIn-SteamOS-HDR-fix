// SPDX-License-Identifier: GPL-3.0-or-later
// Use actual Vulkan commands, shader, completion fences and the SHM transfer
// thread. A regular image in GENERAL stands in for the game's swapchain.
#include <vulkan/vulkan.h>
#define VK_IMAGE_LAYOUT_PRESENT_SRC_KHR VK_IMAGE_LAYOUT_GENERAL
#include "../src/layer.cpp"
#include <cassert>
#include <cmath>
#define VK(x) do {auto res=(x); if(res){fprintf(stderr,"line %d result %d\n",__LINE__,res);abort();}}while(0)
static VkResult VKAPI_CALL initSlot(VkDevice,void*){return VK_SUCCESS;}
uint32_t pq(double n){
 double a=pow(n/10000.,2610./16384.);
 return round(1023*pow((3424./4096.+2413./128.*a)/(1+2392./128.*a),2523./32.));
}
int main(){
 VkApplicationInfo app{VK_STRUCTURE_TYPE_APPLICATION_INFO};app.apiVersion=VK_API_VERSION_1_2;
 VkInstanceCreateInfo ci{VK_STRUCTURE_TYPE_INSTANCE_CREATE_INFO};ci.pApplicationInfo=&app;
 VkInstance instance;VK(vkCreateInstance(&ci,nullptr,&instance));
 Device d{};uint32_t one=1;
 VK(vkEnumeratePhysicalDevices(instance,&one,&d.gpu));
 VkDeviceQueueCreateInfo queue{VK_STRUCTURE_TYPE_DEVICE_QUEUE_CREATE_INFO};float priority=1.f;
 queue.queueCount=1;queue.pQueuePriorities=&priority;
 VkDeviceCreateInfo di{VK_STRUCTURE_TYPE_DEVICE_CREATE_INFO};di.queueCreateInfoCount=1;di.pQueueCreateInfos=&queue;
 VK(vkCreateDevice(d.gpu,&di,nullptr,&d.dev));
 #define ASSIGN(n) d.n=vk##n;
 FUNCS(ASSIGN)
 #undef ASSIGN
 d.init=initSlot;
 vkGetDeviceQueue(d.dev,0,0,&d.queue);
 vkGetPhysicalDeviceMemoryProperties(d.gpu,&d.memory);
 auto memory=[&](VkMemoryRequirements req, VkMemoryPropertyFlags want){
  VkMemoryAllocateInfo a{VK_STRUCTURE_TYPE_MEMORY_ALLOCATE_INFO};a.allocationSize=req.size;
  while(a.memoryTypeIndex<d.memory.memoryTypeCount&&
   (!(req.memoryTypeBits&(1u<<a.memoryTypeIndex))||(d.memory.memoryTypes[a.memoryTypeIndex].propertyFlags&want)!=want))a.memoryTypeIndex++;
  assert(a.memoryTypeIndex<d.memory.memoryTypeCount);
  VkDeviceMemory m;VK(d.AllocateMemory(d.dev,&a,nullptr,&m));return m;
 };
 Chain c{};c.w=320;c.h=180;
 VkBufferCreateInfo b{VK_STRUCTURE_TYPE_BUFFER_CREATE_INFO};b.size=c.w*c.h*4;
 b.usage=VK_BUFFER_USAGE_STORAGE_BUFFER_BIT|VK_BUFFER_USAGE_TRANSFER_SRC_BIT|VK_BUFFER_USAGE_TRANSFER_DST_BIT;
 VK(d.CreateBuffer(d.dev,&b,nullptr,&c.buf));
 VkMemoryRequirements req;d.GetBufferMemoryRequirements(d.dev,c.buf,&req);
 c.mem=memory(req,VK_MEMORY_PROPERTY_HOST_VISIBLE_BIT|VK_MEMORY_PROPERTY_HOST_COHERENT_BIT);
 VK(d.BindBufferMemory(d.dev,c.buf,c.mem,0));
 VkImageCreateInfo ii{VK_STRUCTURE_TYPE_IMAGE_CREATE_INFO};
 ii.imageType=VK_IMAGE_TYPE_2D; ii.format=VK_FORMAT_A2B10G10R10_UNORM_PACK32;
 ii.extent={c.w,c.h,1};ii.mipLevels=ii.arrayLayers=1;ii.samples=VK_SAMPLE_COUNT_1_BIT;
 ii.usage=VK_IMAGE_USAGE_TRANSFER_SRC_BIT|VK_IMAGE_USAGE_TRANSFER_DST_BIT;
 VkImage img;VK(vkCreateImage(d.dev,&ii,nullptr,&img));c.images.push_back(img);
 vkGetImageMemoryRequirements(d.dev,img,&req);
 auto imgmem=memory(req,0);VK(vkBindImageMemory(d.dev,img,imgmem,0));
 VkCommandPoolCreateInfo pool{VK_STRUCTURE_TYPE_COMMAND_POOL_CREATE_INFO};
 VK(d.CreateCommandPool(d.dev,&pool,nullptr,&c.commands));
 VkCommandBufferAllocateInfo alloc{VK_STRUCTURE_TYPE_COMMAND_BUFFER_ALLOCATE_INFO};
 alloc.commandPool=c.commands;alloc.commandBufferCount=1;
 VkCommandBuffer upload;VK(d.AllocateCommandBuffers(d.dev,&alloc,&upload));
 VkCommandBufferBeginInfo begin{VK_STRUCTURE_TYPE_COMMAND_BUFFER_BEGIN_INFO};
 VK(d.BeginCommandBuffer(upload,&begin));
 VkImageMemoryBarrier im{VK_STRUCTURE_TYPE_IMAGE_MEMORY_BARRIER};im.image=img;im.subresourceRange={1,0,1,0,1};
 im.oldLayout=VK_IMAGE_LAYOUT_UNDEFINED;im.newLayout=VK_IMAGE_LAYOUT_GENERAL;
 im.dstAccessMask=VK_ACCESS_TRANSFER_WRITE_BIT;
 d.CmdPipelineBarrier(upload,VK_PIPELINE_STAGE_TOP_OF_PIPE_BIT,VK_PIPELINE_STAGE_TRANSFER_BIT,0,0,0,0,0,1,&im);
 VkBufferImageCopy cp{};cp.imageSubresource={1,0,0,1};cp.imageExtent=ii.extent;
 d.CmdCopyBufferToImage(upload,c.buf,img,VK_IMAGE_LAYOUT_GENERAL,1,&cp);
 VK(d.EndCommandBuffer(upload));
 VkFence fence;VkFenceCreateInfo fc{VK_STRUCTURE_TYPE_FENCE_CREATE_INFO};VK(d.CreateFence(d.dev,&fc,nullptr,&fence));
 auto send=[&](VkCommandBuffer cmd){
  VkSubmitInfo sub{VK_STRUCTURE_TYPE_SUBMIT_INFO};sub.commandBufferCount=1;sub.pCommandBuffers=&cmd;
  VK(d.QueueSubmit(d.queue,1,&sub,fence));VK(d.WaitForFences(d.dev,1,&fence,VK_TRUE,5000000000ull));
 };
 Mirror m;auto &g=m.gpu;g.preview=true;g.width=LG_WIDTH;g.height=LG_HEIGHT;g.rate=60;g.bytes=LG_BYTES;
 assert(g.prepare(d,c));
 int fd[2];assert(!socketpair(AF_UNIX,SOCK_SEQPACKET|SOCK_CLOEXEC,0,fd));
 m.peer=fd[0];assert(m.buffers(d));
 char msg;assert(recv(fd[1],&msg,1,0)==1&&msg=='S');
 g.worker=std::thread(&Mirror::transfer,&m);
 void *mapped;VK(d.MapMemory(d.dev,c.mem,0,b.size,0,&mapped));
 auto src=(uint32_t*)mapped;
 unsigned char slots[6];
 for(int k=0;k<6;k++){
  c.bgr=k%2;g.post=k>=2;
  for(unsigned i=0;i<c.w*c.h;i++){
   unsigned x=i%c.w, r=pq(x<80?0:x<160?20:x<240?203:420),v=x>=240?0:r;
   src[i]=0xc0000000|(c.bgr?r<<20:r)|(v<<10)|(c.bgr?v:v<<20);
  }
  if(!g.post){send(upload);VK(d.ResetFences(d.dev,1,&fence));}
  g.next=0;
  auto *s=m.submit(d,c,0,true);assert(s);
  send(s->cmd);
  s->fence=fence;s->state.store(1);++g.index;
  g.pollReady(d);
  pollfd po{fd[1],POLLIN,0};assert(poll(&po,1,2000)>0);
  auto &i=slots[k];assert(recv(fd[1],&i,1,0)==1&&i<3);
  uint32_t *p=(uint32_t*)m.maps[i]+540*LG_WIDTH;
  assert(p[0]==0xff000000u&&p[319]==p[0]&&p[2240]==p[0]&&p[2559]==p[0]);
  auto gray=p[1000]&255, light=p[1550]&255;
  assert(gray>80&&gray<100&&light>225&&light<240);
  assert(((p[2050]>>16)&255)==255&&(p[2050]&255)<210);
  printf("PASS frame %d post=%d bgr=%d black=%08x gray=%u white=%u red=%08x\n",k,g.post,c.bgr,p[0],gray,light,p[2050]);
  if(k==2){
   g.next=0;assert(!m.submit(d,c,0,true));assert(g.dropped==1);
   puts("PASS: three in-flight leases drop frame 4 without blocking");
  }
  if(k>=2){
   auto ix=slots[k-2];assert(write(fd[1],&ix,1)==1);
   for(int n=0;n<500&&g.ring[ix].state;n++)usleep(1000);
   assert(!g.ring[ix].state);
  }
  VK(d.ResetFences(d.dev,1,&fence));
 }
 close(fd[1]);for(int i=0;i<500&&!g.broken;i++)usleep(1000);
 assert(g.broken);m.closeLink(d);
 d.DestroyFence(d.dev,fence,nullptr);
 vkDestroyImage(d.dev,img,nullptr);d.FreeMemory(d.dev,imgmem,nullptr);
 d.UnmapMemory(d.dev,c.mem);clean(d,c);
 vkDestroyDevice(d.dev,nullptr);vkDestroyInstance(instance,nullptr);
 puts("PASS: receiver disconnect and resource cleanup");
}

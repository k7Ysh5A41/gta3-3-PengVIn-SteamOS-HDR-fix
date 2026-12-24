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
int main(int argc,char **argv){
 static_assert(LG_WIDTH==1920 && LG_HEIGHT==1080);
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
 Chain c{};c.w=argc>1?atoi(argv[1]):320;c.h=argc>2?atoi(argv[2]):180;
 bool chart=argc>3;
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
 for(int k=0;k<(chart?4:6);k++){
  c.bgr=k%2;g.post=k>=2;
  if(chart){
   auto f=fopen(argv[3],"rb");assert(f&&fread(src,4,c.w*c.h,f)==c.w*c.h);fclose(f);
   if(c.bgr)for(unsigned i=0;i<c.w*c.h;i++){
    auto v=src[i];src[i]=(v&0xc00ffc00u)|((v&1023u)<<20)|((v>>20)&1023u);
   }
  }else for(unsigned i=0;i<c.w*c.h;i++){
   unsigned x=i%c.w, y=i/c.w, band=x*4/c.w;
   unsigned r=pq(!band?0:band==1?20:band==2?203:420),v=band==3?0:r;
   if(x==0||x==c.w-1||y==0||y==c.h-1)r=v=pq(203);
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
  auto *out=(uint32_t*)m.maps[i];
  if(chart){
   auto f=fopen(("frame"+std::to_string(k)+".bgra").c_str(),"wb");
   assert(f&&fwrite(out,1,LG_BYTES,f)==LG_BYTES);fclose(f);
  }else{
  int tw=c.w==240?1440:1920,th=c.w==480?720:1080;
  int left=(LG_WIDTH-tw)/2,top=(LG_HEIGHT-th)/2;
  auto *p=out+540*LG_WIDTH+left;
  auto gray=p[3*tw/8]&255, light=p[5*tw/8]&255, red=p[7*tw/8];
  assert(p[tw/8]==0xff000000u&&gray>=63&&gray<=66&&light>=190&&light<=194);
  assert(((red>>16)&255)==255&&(red&255)<210);
  for(int y: {top,top+th-1}){
   for(int x: {left,left+tw-1})assert((out[y*LG_WIDTH+x]&255)>=190);
  }
  if(left)assert(p[-1]==0xff000000u&&p[tw]==0xff000000u);
  if(top)assert(out[(top-1)*LG_WIDTH+960]==0xff000000u&&out[(top+th)*LG_WIDTH+960]==0xff000000u);
  printf("PASS %ux%u -> %dx%d active=%dx%d post=%d bgr=%d all four corners visible\n",c.w,c.h,LG_WIDTH,LG_HEIGHT,tw,th,g.post,c.bgr);
  }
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

// X71QN HDR comparison. Explicit Vulkan layer, process scope only.
#include <vulkan/vk_layer.h>
#include <cstring>
#include <cstdio>
#include <cstdlib>
#include <cstdarg>
#include <fcntl.h>
#include <unistd.h>
#include <sys/stat.h>
#include <map>
#include <memory>
#include <mutex>
#include <vector>
#include <string>
#include "matrix.h"
#include "brightness.h"
#include "tuning.h"
#include <atomic>
#include <cerrno>
#include <signal.h>
#include <thread>
#include <poll.h>
#include "p010.h"
#include "mirror.h"
#include "preview.h"
#include <sys/socket.h>
#include <sys/mman.h>
#include <sys/un.h>
#include <algorithm>
#include "modern.h"
namespace {
static void logline(const char *fmt,...){
 const char *dir=getenv("PV_X71_SESSION");if(!dir)return;
 int fd=open((std::string(dir)+"/matrix.log").c_str(),O_WRONLY|O_APPEND|O_CREAT|O_NOFOLLOW|O_CLOEXEC,0600);
 if(fd<0)return;
 va_list ap;va_start(ap,fmt);vdprintf(fd,fmt,ap);va_end(ap);close(fd);
}
template<class T> void *key(T h){return *reinterpret_cast<void**>(h);}
struct Instance {VkInstance self; PFN_vkGetInstanceProcAddr get; PFN_GetPhysicalDeviceProcAddr phys;};
#define FUNCS(X) X(DestroyDevice) X(CreateGraphicsPipelines) X(CreateSwapchainKHR) X(DestroySwapchainKHR) X(GetSwapchainImagesKHR) X(QueuePresentKHR) X(GetDeviceQueue) X(CreateBuffer) X(GetBufferMemoryRequirements) X(AllocateMemory) X(BindBufferMemory) X(CreateDescriptorPool) X(CreateDescriptorSetLayout) X(AllocateDescriptorSets) X(UpdateDescriptorSets) X(CreatePipelineLayout) X(CreateShaderModule) X(CreateComputePipelines) X(CreateCommandPool) X(AllocateCommandBuffers) X(BeginCommandBuffer) X(CmdPipelineBarrier) X(CmdCopyImageToBuffer) X(CmdBindPipeline) X(CmdBindDescriptorSets) X(CmdPushConstants) X(CmdDispatch) X(CmdCopyBufferToImage) X(EndCommandBuffer) X(CreateSemaphore) X(CreateFence) X(WaitForFences) X(ResetFences) X(QueueSubmit) X(DestroyBuffer) X(DestroyShaderModule) X(DestroyDescriptorSetLayout) X(DestroyDescriptorPool) X(DestroyPipeline) X(DestroyPipelineLayout) X(MapMemory) X(UnmapMemory) X(FreeMemory) X(DestroySemaphore) X(DestroyFence) X(DestroyCommandPool)
struct Slot{VkCommandBuffer cmd{};VkSemaphore ready{};VkFence fence{};bool busy=false;};
struct Recorder;struct Shot;struct Mirror;
struct Chain {
 std::mutex submitLock;VkQueue owner{};uint32_t family=0;bool other=false;
 std::vector<uint32_t> sharedFamilies;
 VkSwapchainCreateInfoKHR dims{VK_STRUCTURE_TYPE_SWAPCHAIN_CREATE_INFO_KHR};
 uint32_t w=0,h=0,bgr=0;int64_t check=0;int lastID=0;
 std::vector<VkImage> images;std::unique_ptr<Recorder> rec;std::unique_ptr<Shot> snap;
 std::unique_ptr<Mirror> mirror;int64_t mirrorCheck=0,obsCheck=0; std::unique_ptr<Mirror> stream; bool sdr=false,forceSHM=false; unsigned presents=0; int64_t measure=0;
 VkBuffer buf{};VkDeviceMemory mem{};VkDescriptorSetLayout setLayout{};VkDescriptorPool pool{};
 VkDescriptorSet set{};VkPipelineLayout layout{};VkShaderModule shader{};VkPipeline pipe{};VkCommandPool commands{};
 std::vector<Slot> slots;int state=-1;bool failed=false;
};
struct Module{int kind;light::Words data;};
struct Variants{VkPipeline p[2];int kind;VkPipelineLayout layout;float uiWhite;};
struct Device{
 std::map<VkDescriptorSetLayout,unsigned> sceneSets;
 std::map<VkPipelineLayout,unsigned> sceneLayouts;
 unsigned setCount=0,layoutCount=0;
 std::atomic<unsigned> created{0},matched{0},rejected{0},graphics{0},pairs{0},checked{0},ready{0},binds{0},pushes{0};
 std::mutex sceneLock;std::map<VkShaderModule,Module> modules;std::map<VkPipeline,Variants> variants;
 std::atomic<int> brightness{0},seen{-1},uiSeen{0};Tuning tuning=baseline;int lastUI=0;
 std::mutex reportLock;
 unsigned frame=0,missed=0;int lastLight=-2;
 VkDevice dev{};PFN_vkGetDeviceProcAddr next{}; PFN_vkSetDeviceLoaderData init{}; VkPhysicalDevice gpu{};
 PFN_vkGetPhysicalDeviceSurfaceCapabilitiesKHR caps{};VkPhysicalDeviceMemoryProperties memory{};
 PFN_vkGetMemoryFdKHR exportFd{};
 uint32_t family{};VkQueue queue{};std::map<VkQueue,uint32_t> computeQueues;bool eligible=false;
 std::mutex lock;std::map<VkSwapchainKHR,std::shared_ptr<Chain>> chains;
 #define MEMBER(n) PFN_vk##n n{};
 FUNCS(MEMBER)
 #undef MEMBER
};
std::mutex mx;
std::map<void*,Instance> instances;
std::map<void*,std::shared_ptr<Device>> devices;
template<typename T> Instance instance(T h){std::lock_guard<std::mutex> l(mx);return instances.at(key(h));}
template<typename T> std::shared_ptr<Device> device(T h){std::lock_guard<std::mutex> l(mx);return devices.at(key(h));}
#include "layout.inc"
#include "scene.inc"
#define TRY(x) do {VkResult r=(x);if(r!=VK_SUCCESS){logline("setup line %d result=%d\n",__LINE__,r);return false;}}while(0)
#include "capture.inc"
#include "shot.inc"
#include "mirror.inc"
void clean(Device &d,Chain &c){
 if(c.stream)c.stream->closeLink(d);
 if(c.mirror)c.mirror->closeLink(d);
 if(c.snap)c.snap->release(d,c);
 closeRecording(d,c);
 auto h=d.dev;
 for(auto &v:c.slots){
  if(v.busy)d.WaitForFences(h,1,&v.fence,VK_TRUE,UINT64_MAX);
  if(v.ready)d.DestroySemaphore(h,v.ready,nullptr);
  if(v.fence)d.DestroyFence(h,v.fence,nullptr);
 }
 if(c.commands)d.DestroyCommandPool(h,c.commands,nullptr);
 if(c.pipe)d.DestroyPipeline(h,c.pipe,nullptr);
 if(c.shader)d.DestroyShaderModule(h,c.shader,nullptr);
 if(c.layout)d.DestroyPipelineLayout(h,c.layout,nullptr);
 if(c.pool)d.DestroyDescriptorPool(h,c.pool,nullptr);
 if(c.setLayout)d.DestroyDescriptorSetLayout(h,c.setLayout,nullptr);
 if(c.buf)d.DestroyBuffer(h,c.buf,nullptr);
 if(c.mem)d.FreeMemory(h,c.mem,nullptr);
}
bool build(Device &d,Chain &c,const VkSwapchainCreateInfoKHR &ci,VkSwapchainKHR swap){
 VkDevice h=d.dev;uint32_t n=0;
 TRY(d.GetSwapchainImagesKHR(h,swap,&n,nullptr));if(!n||n>32)return false;
 std::vector<VkImage> images(n);TRY(d.GetSwapchainImagesKHR(h,swap,&n,images.data()));
 const uint32_t params[]={ci.imageExtent.width*ci.imageExtent.height,ci.imageFormat==VK_FORMAT_A2R10G10B10_UNORM_PACK32};
 c.images=images;c.w=ci.imageExtent.width;c.h=ci.imageExtent.height;c.bgr=params[1];
 const VkDeviceSize bytes=4ull*params[0];
 VkBufferCreateInfo bc{VK_STRUCTURE_TYPE_BUFFER_CREATE_INFO};bc.size=bytes;bc.usage=VK_BUFFER_USAGE_STORAGE_BUFFER_BIT|VK_BUFFER_USAGE_TRANSFER_DST_BIT|VK_BUFFER_USAGE_TRANSFER_SRC_BIT;
 TRY(d.CreateBuffer(h,&bc,nullptr,&c.buf));VkMemoryRequirements req;d.GetBufferMemoryRequirements(h,c.buf,&req);
 VkMemoryAllocateInfo ma{VK_STRUCTURE_TYPE_MEMORY_ALLOCATE_INFO};ma.allocationSize=req.size;
 for(;ma.memoryTypeIndex<d.memory.memoryTypeCount;ma.memoryTypeIndex++)if((req.memoryTypeBits&(1u<<ma.memoryTypeIndex))&&(d.memory.memoryTypes[ma.memoryTypeIndex].propertyFlags&VK_MEMORY_PROPERTY_DEVICE_LOCAL_BIT))break;
 if(ma.memoryTypeIndex==d.memory.memoryTypeCount)return false;
 TRY(d.AllocateMemory(h,&ma,nullptr,&c.mem));TRY(d.BindBufferMemory(h,c.buf,c.mem,0));
 VkDescriptorSetLayoutBinding binding{0,VK_DESCRIPTOR_TYPE_STORAGE_BUFFER,1,VK_SHADER_STAGE_COMPUTE_BIT,nullptr};
 VkDescriptorSetLayoutCreateInfo dc{VK_STRUCTURE_TYPE_DESCRIPTOR_SET_LAYOUT_CREATE_INFO};dc.bindingCount=1;dc.pBindings=&binding;
 TRY(d.CreateDescriptorSetLayout(h,&dc,nullptr,&c.setLayout));
 VkDescriptorPoolSize ps{VK_DESCRIPTOR_TYPE_STORAGE_BUFFER,1};
 VkDescriptorPoolCreateInfo dp{VK_STRUCTURE_TYPE_DESCRIPTOR_POOL_CREATE_INFO};dp.maxSets=dp.poolSizeCount=1;dp.pPoolSizes=&ps;
 TRY(d.CreateDescriptorPool(h,&dp,nullptr,&c.pool));
 VkDescriptorSetAllocateInfo da{VK_STRUCTURE_TYPE_DESCRIPTOR_SET_ALLOCATE_INFO};da.descriptorPool=c.pool;da.descriptorSetCount=1;da.pSetLayouts=&c.setLayout;
 TRY(d.AllocateDescriptorSets(h,&da,&c.set));VkDescriptorBufferInfo bi{c.buf,0,bytes};
 VkWriteDescriptorSet wr{VK_STRUCTURE_TYPE_WRITE_DESCRIPTOR_SET};wr.descriptorCount=1;wr.dstSet=c.set;wr.descriptorType=VK_DESCRIPTOR_TYPE_STORAGE_BUFFER;wr.pBufferInfo=&bi;d.UpdateDescriptorSets(h,1,&wr,0,nullptr);
 VkPushConstantRange push{VK_SHADER_STAGE_COMPUTE_BIT,0,sizeof(params)};
 VkPipelineLayoutCreateInfo pl{VK_STRUCTURE_TYPE_PIPELINE_LAYOUT_CREATE_INFO};pl.setLayoutCount=pl.pushConstantRangeCount=1;pl.pPushConstantRanges=&push;pl.pSetLayouts=&c.setLayout;
 TRY(d.CreatePipelineLayout(h,&pl,nullptr,&c.layout));
 VkShaderModuleCreateInfo sm{VK_STRUCTURE_TYPE_SHADER_MODULE_CREATE_INFO};sm.codeSize=sizeof(matrix);sm.pCode=matrix;
 TRY(d.CreateShaderModule(h,&sm,nullptr,&c.shader));
 VkComputePipelineCreateInfo cp{VK_STRUCTURE_TYPE_COMPUTE_PIPELINE_CREATE_INFO};cp.layout=c.layout;cp.stage.sType=VK_STRUCTURE_TYPE_PIPELINE_SHADER_STAGE_CREATE_INFO;
 cp.stage.stage=VK_SHADER_STAGE_COMPUTE_BIT;cp.stage.module=c.shader;cp.stage.pName="main";
 TRY(d.CreateComputePipelines(h,VK_NULL_HANDLE,1,&cp,nullptr,&c.pipe));
 VkCommandPoolCreateInfo pc{VK_STRUCTURE_TYPE_COMMAND_POOL_CREATE_INFO};pc.queueFamilyIndex=c.family;
 TRY(d.CreateCommandPool(h,&pc,nullptr,&c.commands));
 c.slots.resize(n);
 for(uint32_t i=0;i<n;i++){
  Slot &v=c.slots[i];
  VkSemaphoreCreateInfo sem{VK_STRUCTURE_TYPE_SEMAPHORE_CREATE_INFO};TRY(d.CreateSemaphore(h,&sem,nullptr,&v.ready));
  VkFenceCreateInfo fc{VK_STRUCTURE_TYPE_FENCE_CREATE_INFO};TRY(d.CreateFence(h,&fc,nullptr,&v.fence));
  VkCommandBufferAllocateInfo alloc{VK_STRUCTURE_TYPE_COMMAND_BUFFER_ALLOCATE_INFO};alloc.commandPool=c.commands;alloc.commandBufferCount=1;
  TRY(d.AllocateCommandBuffers(h,&alloc,&v.cmd));auto cmd=v.cmd;TRY(d.init(h,cmd));
  VkCommandBufferBeginInfo begin{VK_STRUCTURE_TYPE_COMMAND_BUFFER_BEGIN_INFO};TRY(d.BeginCommandBuffer(cmd,&begin));
  const auto tr=VK_PIPELINE_STAGE_TRANSFER_BIT,cs=VK_PIPELINE_STAGE_COMPUTE_SHADER_BIT,all=VK_PIPELINE_STAGE_ALL_COMMANDS_BIT;
  VkImageMemoryBarrier im{VK_STRUCTURE_TYPE_IMAGE_MEMORY_BARRIER};im.srcQueueFamilyIndex=im.dstQueueFamilyIndex=VK_QUEUE_FAMILY_IGNORED;
  im.image=images[i];im.subresourceRange={VK_IMAGE_ASPECT_COLOR_BIT,0,1,0,1};
  im.oldLayout=VK_IMAGE_LAYOUT_PRESENT_SRC_KHR;im.newLayout=VK_IMAGE_LAYOUT_TRANSFER_SRC_OPTIMAL;
  im.srcAccessMask=VK_ACCESS_MEMORY_WRITE_BIT;im.dstAccessMask=VK_ACCESS_TRANSFER_READ_BIT;
  // Also serializes reuse of the one scratch buffer on the presentation queue.
  d.CmdPipelineBarrier(cmd,all,tr,0,0,nullptr,0,nullptr,1,&im);
  VkBufferImageCopy reg{};reg.imageSubresource={VK_IMAGE_ASPECT_COLOR_BIT,0,0,1};reg.imageExtent={ci.imageExtent.width,ci.imageExtent.height,1};
  d.CmdCopyImageToBuffer(cmd,images[i],im.newLayout,c.buf,1,&reg);
  VkMemoryBarrier m{VK_STRUCTURE_TYPE_MEMORY_BARRIER};m.srcAccessMask=VK_ACCESS_TRANSFER_WRITE_BIT;m.dstAccessMask=VK_ACCESS_SHADER_READ_BIT|VK_ACCESS_SHADER_WRITE_BIT;
  d.CmdPipelineBarrier(cmd,tr,cs,0,1,&m,0,nullptr,0,nullptr);
  d.CmdBindPipeline(cmd,VK_PIPELINE_BIND_POINT_COMPUTE,c.pipe);d.CmdBindDescriptorSets(cmd,VK_PIPELINE_BIND_POINT_COMPUTE,c.layout,0,1,&c.set,0,nullptr);
  d.CmdPushConstants(cmd,c.layout,VK_SHADER_STAGE_COMPUTE_BIT,0,sizeof(params),params);d.CmdDispatch(cmd,(params[0]+255)/256,1,1);
  im.oldLayout=im.newLayout;im.newLayout=VK_IMAGE_LAYOUT_TRANSFER_DST_OPTIMAL;im.srcAccessMask=VK_ACCESS_TRANSFER_READ_BIT;im.dstAccessMask=VK_ACCESS_TRANSFER_WRITE_BIT;
  m.srcAccessMask=VK_ACCESS_SHADER_WRITE_BIT|VK_ACCESS_TRANSFER_WRITE_BIT;m.dstAccessMask=VK_ACCESS_TRANSFER_READ_BIT;
  d.CmdPipelineBarrier(cmd,tr|cs,tr,0,1,&m,0,nullptr,1,&im);
  d.CmdCopyBufferToImage(cmd,c.buf,images[i],im.newLayout,1,&reg);
  im.oldLayout=im.newLayout;im.newLayout=VK_IMAGE_LAYOUT_PRESENT_SRC_KHR;im.srcAccessMask=VK_ACCESS_TRANSFER_WRITE_BIT;im.dstAccessMask=0;
  d.CmdPipelineBarrier(cmd,tr,VK_PIPELINE_STAGE_BOTTOM_OF_PIPE_BIT,0,0,nullptr,0,nullptr,1,&im);
  TRY(d.EndCommandBuffer(cmd));
 }
 return true;
}
VKAPI_ATTR VkResult VKAPI_CALL makeSwap(VkDevice h,const VkSwapchainCreateInfoKHR *p,const VkAllocationCallbacks *a,VkSwapchainKHR *out){
 auto ptr=device(h);auto &d=*ptr;auto ci=*p;
 bool bg=ci.imageFormat==VK_FORMAT_B8G8R8A8_UNORM||ci.imageFormat==VK_FORMAT_B8G8R8A8_SRGB;
 bool sdr=ci.imageColorSpace==VK_COLOR_SPACE_SRGB_NONLINEAR_KHR&&(bg||ci.imageFormat==VK_FORMAT_R8G8B8A8_UNORM||ci.imageFormat==VK_FORMAT_R8G8B8A8_SRGB);
 bool use=d.eligible&&(sdr||(!getenv("PV_OBS_SDR_ONLY")&&ci.imageColorSpace==VK_COLOR_SPACE_HDR10_ST2084_EXT&&
 (ci.imageFormat==VK_FORMAT_A2R10G10B10_UNORM_PACK32||ci.imageFormat==VK_FORMAT_A2B10G10R10_UNORM_PACK32)))&&
 ci.imageArrayLayers==1&&uint64_t(ci.imageExtent.width)*ci.imageExtent.height<=16776960&&!(ci.flags&VK_SWAPCHAIN_CREATE_PROTECTED_BIT_KHR);
 VkSurfaceCapabilitiesKHR caps{};
 constexpr VkImageUsageFlags both=VK_IMAGE_USAGE_TRANSFER_SRC_BIT|VK_IMAGE_USAGE_TRANSFER_DST_BIT;
 if(use&&((ci.imageUsage&both)!=both)){
  if(d.caps&&d.caps(d.gpu,ci.surface,&caps)==VK_SUCCESS&&(caps.supportedUsageFlags&both)==both)ci.imageUsage|=both;
  else use=false;
 }
 invalidateReport(d,"swapchain %ux%u cs=%d format=%d candidate=%d usage=%x\n",ci.imageExtent.width,ci.imageExtent.height,ci.imageColorSpace,ci.imageFormat,use,ci.imageUsage);
 auto r=d.CreateSwapchainKHR(h,&ci,a,out);
 if(!use||r!=VK_SUCCESS)return r;
 auto c=std::make_shared<Chain>();
 c->family=d.family;c->dims.imageExtent=ci.imageExtent;c->dims.imageFormat=ci.imageFormat;
 if(ci.imageSharingMode==VK_SHARING_MODE_CONCURRENT&&ci.queueFamilyIndexCount>1&&ci.pQueueFamilyIndices)
  c->sharedFamilies.assign(ci.pQueueFamilyIndices,ci.pQueueFamilyIndices+ci.queueFamilyIndexCount);
 if(c->sharedFamilies.empty()&&!build(d,*c,ci,*out)){clean(d,*c);logline("setup unavailable, unmodified\n");return r;}
 c->sdr=sdr;if(sdr){c->bgr=4u|unsigned(bg);d.brightness.store(0);}
 std::lock_guard<std::mutex> l(d.lock);d.chains[*out]=c;return r;
}
VKAPI_ATTR void VKAPI_CALL dropSwap(VkDevice h,VkSwapchainKHR s,const VkAllocationCallbacks *a){
 auto ptr=device(h);auto &d=*ptr;
 std::shared_ptr<Chain> c;
 {std::lock_guard<std::mutex> l(d.lock);auto i=d.chains.find(s);if(i!=d.chains.end()){c=i->second;d.chains.erase(i);}}
 if(c)clean(d,*c);
 d.DestroySwapchainKHR(h,s,a);
}
VKAPI_ATTR VkResult VKAPI_CALL present(VkQueue q,const VkPresentInfoKHR *p){
 auto ptr=device(q);auto &d=*ptr;
 if(!d.eligible||p->swapchainCount!=1||p->waitSemaphoreCount>32)return d.QueuePresentKHR(q,p);
 std::shared_ptr<Chain> c;
 {std::lock_guard<std::mutex> l(d.lock);auto i=d.chains.find(p->pSwapchains[0]);if(i!=d.chains.end())c=i->second;}
 uint32_t idx=*p->pImageIndices;
 if(!c)return d.QueuePresentKHR(q,p);
 std::unique_lock<std::mutex> submitting(c->submitLock,std::try_to_lock);
 if(!submitting)return d.QueuePresentKHR(q,p);
 if(!c->owner&&!c->failed){
  auto pos=d.computeQueues.find(q);
  bool allowed=pos!=d.computeQueues.end()&&(c->sharedFamilies.empty()?pos->second==d.family:
   std::find(c->sharedFamilies.begin(),c->sharedFamilies.end(),pos->second)!=c->sharedFamilies.end());
  if(allowed){
   c->owner=q;c->family=pos->second;
   if(!c->sharedFamilies.empty()){
    auto layout=c->bgr;
    if(!build(d,*c,c->dims,p->pSwapchains[0]))c->failed=true;
    if(c->sdr)c->bgr=layout;
   }
   logline("PV-direct queue family=%u primary=%d shared=%d SDR=%d failed=%d\n",c->family,q==d.queue,!c->sharedFamilies.empty(),c->sdr,c->failed);
  }
 }
 if(c->owner!=q){
  if(!c->other){c->other=true;logline("PV-direct bypass additional or unsupported queue\n");}
  return d.QueuePresentKHR(q,p);
 }
 if(c->failed||idx>=c->slots.size())return d.QueuePresentKHR(q,p);
 struct stat st{};
 const char *path=getenv("PV_X71_SESSION");
 if(!c->sdr)sceneTick(d,path);else d.brightness.store(0);
 bool active=!c->sdr&&path&&stat((std::string(path)+"/steps").c_str(),&st)==0&&!(st.st_size&1)
    &&access((std::string(path)+"/panel-ok").c_str(),F_OK)==0;
 if(!c->snap)c->snap=std::make_unique<Shot>();
 auto snap=c->snap->tick(d,*c,idx,path);
 Surface *surf=captureTick(d,*c,idx,active,path);
 Surface *obs=obsTick(d,*c,idx,active,path);
 Surface *preview=c->sdr?nullptr:mirrorTick(d,*c,idx,active,path);
 if(!active){
  if(c->state!=0){logline("matrix OFF (original)\n");c->state=0;}
  if(!surf&&!snap&&!preview&&!obs)return d.QueuePresentKHR(q,p);
 }
 auto &slot=c->slots[idx];
 if(slot.busy){
  auto r=d.WaitForFences(d.dev,1,&slot.fence,VK_TRUE,UINT64_MAX);if(r!=VK_SUCCESS)return r;
  if(c->rec)c->rec->pollReady(d,slot.fence);
  if(c->stream)c->stream->gpu.pollReady(d,slot.fence);
  if(c->mirror)c->mirror->gpu.pollReady(d,slot.fence);
  c->snap->flush(d,*c);
  slot.busy=false;
  r=d.ResetFences(d.dev,1,&slot.fence);if(r!=VK_SUCCESS)return r;
 }
 VkPipelineStageFlags stages[32];for(auto &s:stages)s=VK_PIPELINE_STAGE_ALL_COMMANDS_BIT;
 VkSubmitInfo sub{VK_STRUCTURE_TYPE_SUBMIT_INFO};sub.waitSemaphoreCount=p->waitSemaphoreCount;sub.pWaitSemaphores=p->pWaitSemaphores;sub.pWaitDstStageMask=stages;
 VkCommandBuffer cmds[5];uint32_t num=0;
 if(snap)cmds[num++]=snap;
 if(surf&&!c->rec->post)cmds[num++]=surf->cmd;
 if(preview&&!c->mirror->gpu.post)cmds[num++]=preview->cmd;
 if(active)cmds[num++]=slot.cmd;
 if(obs)cmds[num++]=obs->cmd;
 if(preview&&c->mirror->gpu.post)cmds[num++]=preview->cmd;
 if(surf&&c->rec->post)cmds[num++]=surf->cmd;
 sub.commandBufferCount=num;sub.pCommandBuffers=cmds;sub.signalSemaphoreCount=1;sub.pSignalSemaphores=&slot.ready;
 auto r=d.QueueSubmit(q,1,&sub,slot.fence);
 if(r!=VK_SUCCESS){invalidateReport(d,"submit error %d\n",r);c->failed=true;return r;}
 if(surf){surf->fence=slot.fence;surf->state.store(1);c->rec->index++;}
 if(obs){obs->fence=slot.fence;obs->state.store(1);++c->stream->gpu.index;}
 if(preview){preview->fence=slot.fence;preview->state.store(1);++c->mirror->gpu.index;}
 if(snap)c->snap->pending=slot.fence;
 slot.busy=true;
 auto info=*p;info.waitSemaphoreCount=1;info.pWaitSemaphores=&slot.ready;
 r=d.QueuePresentKHR(q,&info);
 if(r==VK_SUCCESS||r==VK_SUBOPTIMAL_KHR){
  if(active&&c->state!=1){logline("matrix ON X71QN PQ submitted\n");c->state=1;}
 }else{invalidateReport(d,"present error %d\n",r);c->failed=true;}
 return r;
}
VKAPI_ATTR VkResult VKAPI_CALL makeInstance(const VkInstanceCreateInfo *p,const VkAllocationCallbacks *a,VkInstance *out){
 auto l=(VkLayerInstanceCreateInfo*)p->pNext;
 while(l&&(l->sType!=VK_STRUCTURE_TYPE_LOADER_INSTANCE_CREATE_INFO||l->function!=VK_LAYER_LINK_INFO))l=(VkLayerInstanceCreateInfo*)l->pNext;
 if(!l||!l->u.pLayerInfo)return VK_ERROR_INITIALIZATION_FAILED;
 auto link=l->u.pLayerInfo;auto next=link->pfnNextGetInstanceProcAddr;auto phys=link->pfnNextGetPhysicalDeviceProcAddr;
 l->u.pLayerInfo=link->pNext;
 auto fn=(PFN_vkCreateInstance)next(nullptr,"vkCreateInstance");
 if(!fn)return VK_ERROR_INITIALIZATION_FAILED;
 auto r=fn(p,a,out);if(r==VK_SUCCESS){std::lock_guard<std::mutex> guard(mx);instances[key(*out)]={*out,next,phys};logline("Vulkan instance\n");}return r;
}
VKAPI_ATTR void VKAPI_CALL dropInstance(VkInstance h,const VkAllocationCallbacks *a){
 if(!h)return;
 auto i=instance(h);auto f=(PFN_vkDestroyInstance)i.get(h,"vkDestroyInstance");
 {std::lock_guard<std::mutex> l(mx);instances.erase(key(h));}f(h,a);
}
VKAPI_ATTR VkResult VKAPI_CALL makeDevice(VkPhysicalDevice gpu,const VkDeviceCreateInfo *p,const VkAllocationCallbacks *a,VkDevice *out){
 auto in=instance(gpu);
 VkLayerDeviceCreateInfo *l=nullptr;PFN_vkSetDeviceLoaderData init=nullptr;
 for(auto it=(VkLayerDeviceCreateInfo*)p->pNext;it;it=(VkLayerDeviceCreateInfo*)it->pNext){
  if(it->sType!=VK_STRUCTURE_TYPE_LOADER_DEVICE_CREATE_INFO)continue;
  if(it->function==VK_LAYER_LINK_INFO)l=it;
  if(it->function==VK_LOADER_DATA_CALLBACK)init=it->u.pfnSetDeviceLoaderData;
 }
 if(!l||!l->u.pLayerInfo)return VK_ERROR_INITIALIZATION_FAILED;
 auto link=l->u.pLayerInfo;auto next=link->pfnNextGetDeviceProcAddr;
 auto fn=(PFN_vkCreateDevice)link->pfnNextGetInstanceProcAddr(in.self,"vkCreateDevice");
 if(!fn)return VK_ERROR_INITIALIZATION_FAILED;
 l->u.pLayerInfo=link->pNext;
 // Only request the external buffer extensions on the target GPU when
 // the driver advertises every dependency. The shm path needs none.
 VkDeviceCreateInfo ci=*p;
 std::vector<const char*> names;
 VkPhysicalDeviceProperties details{};
 ((PFN_vkGetPhysicalDeviceProperties)in.get(in.self,"vkGetPhysicalDeviceProperties"))(gpu,&details);
 bool exportable=false;
 if(details.vendorID==0x1002 && details.deviceID==0x73a5 && details.apiVersion>=VK_API_VERSION_1_1
    &&getenv("PV_X71_SESSION")&&!getenv("PV_MIRROR_SHM")){
  auto query=(PFN_vkEnumerateDeviceExtensionProperties)in.get(in.self,"vkEnumerateDeviceExtensionProperties");
  auto bufferInfo=(PFN_vkGetPhysicalDeviceExternalBufferProperties)in.get(in.self,"vkGetPhysicalDeviceExternalBufferProperties");
  uint32_t n=0;
  if(query&&bufferInfo&&query(gpu,nullptr,&n,nullptr)==VK_SUCCESS&&n){
   std::vector<VkExtensionProperties> available(n);
   if(query(gpu,nullptr,&n,available.data())==VK_SUCCESS){
    const char *need[]={"VK_KHR_external_memory_fd","VK_EXT_external_memory_dma_buf","VK_EXT_queue_family_foreign"};
    exportable=true;
    for(auto name:need)if(std::none_of(available.begin(),available.end(),[&](auto &e){return !strcmp(e.extensionName,name);}))exportable=false;
    if(exportable){
     VkPhysicalDeviceExternalBufferInfo bi{VK_STRUCTURE_TYPE_PHYSICAL_DEVICE_EXTERNAL_BUFFER_INFO};
     bi.usage=VK_BUFFER_USAGE_STORAGE_BUFFER_BIT;bi.handleType=VK_EXTERNAL_MEMORY_HANDLE_TYPE_DMA_BUF_BIT_EXT;
     VkExternalBufferProperties bp{VK_STRUCTURE_TYPE_EXTERNAL_BUFFER_PROPERTIES};bufferInfo(gpu,&bi,&bp);
     exportable=bp.externalMemoryProperties.externalMemoryFeatures&VK_EXTERNAL_MEMORY_FEATURE_EXPORTABLE_BIT;
    }
    if(exportable){
     for(uint32_t n=0;n<p->enabledExtensionCount;n++)names.push_back(p->ppEnabledExtensionNames[n]);
     for(auto name:need)if(std::none_of(names.begin(),names.end(),[&](auto s){return !strcmp(name,s);}))names.push_back(name);
     ci.enabledExtensionCount=names.size();ci.ppEnabledExtensionNames=names.data();
    }
   }
  }
 }
 auto r=fn(gpu,&ci,a,out);if(r!=VK_SUCCESS)return r;
 auto dev=std::make_shared<Device>();auto &d=*dev;d.dev=*out;d.gpu=gpu;d.next=next;d.init=init;
 if(exportable)d.exportFd=(PFN_vkGetMemoryFdKHR)next(*out,"vkGetMemoryFdKHR");
 bool complete=true;
 #define LOAD(n) d.n=(PFN_vk##n)next(*out,"vk"#n);complete=complete&&d.n;
 FUNCS(LOAD)
 #undef LOAD
 #define INST(n) ((PFN_vk##n)in.get(in.self,"vk"#n))
 d.caps=INST(GetPhysicalDeviceSurfaceCapabilitiesKHR);
 VkPhysicalDeviceProperties props{};INST(GetPhysicalDeviceProperties)(gpu,&props);
 INST(GetPhysicalDeviceMemoryProperties)(gpu,&d.memory);
 uint32_t count=0;auto queues=INST(GetPhysicalDeviceQueueFamilyProperties);queues(gpu,&count,nullptr);
 std::vector<VkQueueFamilyProperties> families(count);queues(gpu,&count,families.data());
 bool match=props.vendorID==0x1002&&props.deviceID==0x73a5;
 #ifdef SOFTWARE_TEST
 match=true;
 #endif
 if(match&&complete&&init&&getenv("PV_X71_SESSION")&&props.limits.maxComputeWorkGroupInvocations>=256&&props.limits.maxComputeWorkGroupSize[0]>=256){
  for(unsigned j=0;j<p->queueCreateInfoCount;j++){
   auto ci=p->pQueueCreateInfos[j];auto idx=ci.queueFamilyIndex;
   if(ci.flags||idx>=count||!(families[idx].queueFlags&VK_QUEUE_COMPUTE_BIT))continue;
   for(uint32_t k=0;k<ci.queueCount;k++){
    VkQueue candidate{};d.GetDeviceQueue(*out,idx,k,&candidate);
    if(!candidate)continue;
    d.computeQueues[candidate]=idx;
    if(!d.queue&&(families[idx].queueFlags&VK_QUEUE_GRAPHICS_BIT)){d.family=idx;d.queue=candidate;d.eligible=true;}
   }
  }
 }
 logline("gpu=%x:%x eligible=%d queueFamily=%u init=%d functions=%d\n",props.vendorID,props.deviceID,d.eligible,d.family,!!init,complete);
 {std::lock_guard<std::mutex> guard(mx);devices[key(*out)]=dev;}
 return r;
}
VKAPI_ATTR void VKAPI_CALL dropDevice(VkDevice h,const VkAllocationCallbacks *a){
 if(!h)return;
 auto ptr=device(h);
 for(auto &v:ptr->variants)clearVariants(*ptr,v.second);
 for(auto &entry:ptr->chains)clean(*ptr,*entry.second);
 {std::lock_guard<std::mutex> l(mx);devices.erase(key(h));epoch.fetch_add(1);}ptr->DestroyDevice(h,a);
}
VKAPI_ATTR PFN_vkVoidFunction VKAPI_CALL getI(VkInstance,const char*);
VKAPI_ATTR PFN_vkVoidFunction VKAPI_CALL getD(VkDevice,const char*);
#define ENTRY(str,f) if(!strcmp(n,"vk"#str))return (PFN_vkVoidFunction)f
static PFN_vkVoidFunction common(const char *n){
 ENTRY(CreateDescriptorSetLayout,makeSceneSet);ENTRY(DestroyDescriptorSetLayout,dropSceneSet);
 ENTRY(CreatePipelineLayout,makeSceneLayout);ENTRY(DestroyPipelineLayout,dropSceneLayout);
 ENTRY(CreateShaderModule,makeShader);ENTRY(DestroyShaderModule,freeShader);ENTRY(CreateGraphicsPipelines,makeGraphics);ENTRY(DestroyPipeline,freePipeline);ENTRY(CmdBindPipeline,bindScene);ENTRY(CmdPushConstants,pushScene);
 ENTRY(GetDeviceProcAddr,getD);ENTRY(DestroyDevice,dropDevice);ENTRY(CreateSwapchainKHR,makeSwap);ENTRY(DestroySwapchainKHR,dropSwap);ENTRY(QueuePresentKHR,present);return nullptr;
}
VKAPI_ATTR PFN_vkVoidFunction VKAPI_CALL getD(VkDevice h,const char*n){
 if(!h)return nullptr;
 auto d=device(h);auto f=d->next(h,n);
 if(f)if(auto own=common(n))return own;
 return f;
}
VKAPI_ATTR PFN_vkVoidFunction VKAPI_CALL getI(VkInstance h,const char*n){
 ENTRY(GetInstanceProcAddr,getI);ENTRY(CreateInstance,makeInstance);
 if(!h)return nullptr;
 ENTRY(DestroyInstance,dropInstance);ENTRY(CreateDevice,makeDevice);
 if(auto own=common(n))return own;
 return instance(h).get(h,n);
}
VKAPI_ATTR PFN_vkVoidFunction VKAPI_CALL getP(VkInstance h,const char*n){
 if(!h)return nullptr;
 auto i=instance(h);return i.phys?i.phys(h,n):nullptr;
}
}
extern "C" __attribute__((visibility("default"))) VKAPI_ATTR VkResult VKAPI_CALL vkNegotiateLoaderLayerInterfaceVersion(VkNegotiateLayerInterface *p){
 if(p->loaderLayerInterfaceVersion<2)return VK_ERROR_INITIALIZATION_FAILED;
 p->loaderLayerInterfaceVersion=2;p->pfnGetInstanceProcAddr=getI;p->pfnGetDeviceProcAddr=getD;p->pfnGetPhysicalDeviceProcAddr=getP;return VK_SUCCESS;
}

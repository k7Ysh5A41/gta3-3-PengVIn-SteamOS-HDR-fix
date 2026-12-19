#include <cstring>
#include <vulkan/vulkan_core.h>
#include <vector>
#include <fstream>
#include <cstdio>
#include <cmath>
#include <cassert>
#include <cstdlib>
#define OK(expr) do {VkResult res=(expr); if(res){printf("line %d %d\n",__LINE__,res);abort();}}while(0)
int main(int argc,char**argv){
 bool plain=argc>1;
 auto fmt=plain?VK_FORMAT_A2B10G10R10_UNORM_PACK32:VK_FORMAT_R16G16B16A16_SFLOAT;
 VkApplicationInfo app{VK_STRUCTURE_TYPE_APPLICATION_INFO};app.apiVersion=VK_API_VERSION_1_3;
 const char *ext="VK_KHR_surface";
 VkInstanceCreateInfo ii{VK_STRUCTURE_TYPE_INSTANCE_CREATE_INFO};ii.pApplicationInfo=&app;ii.enabledExtensionCount=1;ii.ppEnabledExtensionNames=&ext;
 VkInstance inst;OK(vkCreateInstance(&ii,0,&inst));
 uint32_t n=1;VkPhysicalDevice gpu;OK(vkEnumeratePhysicalDevices(inst,&n,&gpu));
 VkDeviceQueueCreateInfo qci{VK_STRUCTURE_TYPE_DEVICE_QUEUE_CREATE_INFO};float pri=1;qci.queueCount=1;qci.pQueuePriorities=&pri;
 VkPhysicalDeviceDynamicRenderingFeatures dr{VK_STRUCTURE_TYPE_PHYSICAL_DEVICE_DYNAMIC_RENDERING_FEATURES};dr.dynamicRendering=VK_TRUE;
 const char *swap="VK_KHR_swapchain";
 VkDeviceCreateInfo dc{VK_STRUCTURE_TYPE_DEVICE_CREATE_INFO};dc.pNext=&dr;dc.pQueueCreateInfos=&qci;dc.queueCreateInfoCount=1;dc.enabledExtensionCount=1;dc.ppEnabledExtensionNames=&swap;
 VkDevice d;OK(vkCreateDevice(gpu,&dc,0,&d));VkQueue q;vkGetDeviceQueue(d,0,0,&q);
 VkImage image[2];VkImageView v[2];VkDeviceMemory mem[3];VkMemoryRequirements req;
 auto alloc=[&](int i){VkMemoryAllocateInfo m{VK_STRUCTURE_TYPE_MEMORY_ALLOCATE_INFO};m.allocationSize=req.size;OK(vkAllocateMemory(d,&m,0,mem+i));};
 for(int i=0;i<2;i++){
  VkImageCreateInfo im{VK_STRUCTURE_TYPE_IMAGE_CREATE_INFO};im.imageType=VK_IMAGE_TYPE_2D;im.extent={8,4,1};im.format=i?fmt:VK_FORMAT_R32G32B32A32_SFLOAT;im.mipLevels=im.arrayLayers=1;im.samples=VK_SAMPLE_COUNT_1_BIT;im.usage=i?17:6;
  OK(vkCreateImage(d,&im,0,image+i));vkGetImageMemoryRequirements(d,image[i],&req);alloc(i);OK(vkBindImageMemory(d,image[i],mem[i],0));
  VkImageViewCreateInfo vi{VK_STRUCTURE_TYPE_IMAGE_VIEW_CREATE_INFO};vi.viewType=VK_IMAGE_VIEW_TYPE_2D;vi.image=image[i];vi.format=im.format;vi.subresourceRange={1,0,1,0,1};OK(vkCreateImageView(d,&vi,0,v+i));
 }
 VkBuffer buf;VkBufferCreateInfo b{VK_STRUCTURE_TYPE_BUFFER_CREATE_INFO};b.size=512;b.usage=2;OK(vkCreateBuffer(d,&b,0,&buf));vkGetBufferMemoryRequirements(d,buf,&req);alloc(2);OK(vkBindBufferMemory(d,buf,mem[2],0));
 VkSamplerCreateInfo sa{VK_STRUCTURE_TYPE_SAMPLER_CREATE_INFO};VkSampler sampler;OK(vkCreateSampler(d,&sa,0,&sampler));
 VkDescriptorSetLayoutBinding lb{0,VK_DESCRIPTOR_TYPE_COMBINED_IMAGE_SAMPLER,1,VK_SHADER_STAGE_FRAGMENT_BIT,nullptr};
 VkDescriptorSetLayoutCreateInfo sl{VK_STRUCTURE_TYPE_DESCRIPTOR_SET_LAYOUT_CREATE_INFO};sl.bindingCount=1;sl.pBindings=&lb;VkDescriptorSetLayout setLayout;OK(vkCreateDescriptorSetLayout(d,&sl,NULL,&setLayout));
 VkDescriptorPoolSize ps{VK_DESCRIPTOR_TYPE_COMBINED_IMAGE_SAMPLER,1};
 VkDescriptorPoolCreateInfo dp{VK_STRUCTURE_TYPE_DESCRIPTOR_POOL_CREATE_INFO};dp.maxSets=dp.poolSizeCount=1;dp.pPoolSizes=&ps;VkDescriptorPool pool;OK(vkCreateDescriptorPool(d,&dp,NULL,&pool));
 VkDescriptorSetAllocateInfo da{VK_STRUCTURE_TYPE_DESCRIPTOR_SET_ALLOCATE_INFO};da.descriptorPool=pool;da.descriptorSetCount=1;da.pSetLayouts=&setLayout;VkDescriptorSet set;OK(vkAllocateDescriptorSets(d,&da,&set));
 VkDescriptorImageInfo di{sampler,v[0],VK_IMAGE_LAYOUT_GENERAL};
 VkWriteDescriptorSet wr{VK_STRUCTURE_TYPE_WRITE_DESCRIPTOR_SET};wr.descriptorCount=1;wr.dstSet=set;wr.descriptorType=lb.descriptorType;wr.pImageInfo=&di;vkUpdateDescriptorSets(d,1,&wr,0,nullptr);
 VkPushConstantRange range{17,0,48};VkPipelineLayoutCreateInfo pl{VK_STRUCTURE_TYPE_PIPELINE_LAYOUT_CREATE_INFO};pl.setLayoutCount=pl.pushConstantRangeCount=1;pl.pSetLayouts=&setLayout;pl.pPushConstantRanges=&range;
 VkPipelineLayout layout;OK(vkCreatePipelineLayout(d,&pl,0,&layout));
 auto module=[&](const char *name){
 std::ifstream f(std::string("spv/")+name+".spv",std::ios::ate|std::ios::binary);std::vector<uint32_t> x(size_t(f.tellg())/4);f.seekg(0);f.read((char*)x.data(),x.size()*4);
 VkShaderModuleCreateInfo sc{VK_STRUCTURE_TYPE_SHADER_MODULE_CREATE_INFO};sc.codeSize=x.size()*4;sc.pCode=x.data();VkShaderModule m;OK(vkCreateShaderModule(d,&sc,0,&m));return m;};
 auto vert=module("vert");
 auto pipeline=[&](const char *name){
 auto fs=module(name);
 VkPipelineShaderStageCreateInfo s[2]{};for(int j=0;j<2;j++){s[j].sType=VK_STRUCTURE_TYPE_PIPELINE_SHADER_STAGE_CREATE_INFO;s[j].pName="main";s[j].stage=j?VK_SHADER_STAGE_FRAGMENT_BIT:VK_SHADER_STAGE_VERTEX_BIT;s[j].module=j?fs:vert;}
 VkPipelineVertexInputStateCreateInfo vin{VK_STRUCTURE_TYPE_PIPELINE_VERTEX_INPUT_STATE_CREATE_INFO};VkPipelineInputAssemblyStateCreateInfo ia{VK_STRUCTURE_TYPE_PIPELINE_INPUT_ASSEMBLY_STATE_CREATE_INFO};ia.topology=VK_PRIMITIVE_TOPOLOGY_TRIANGLE_STRIP;
 VkViewport vp{0,0,8,4,0,1};VkPipelineViewportStateCreateInfo view{VK_STRUCTURE_TYPE_PIPELINE_VIEWPORT_STATE_CREATE_INFO};view.viewportCount=view.scissorCount=1;view.pViewports=&vp;
 VkPipelineRasterizationStateCreateInfo rs{VK_STRUCTURE_TYPE_PIPELINE_RASTERIZATION_STATE_CREATE_INFO};rs.lineWidth=1;
 VkPipelineMultisampleStateCreateInfo ms{VK_STRUCTURE_TYPE_PIPELINE_MULTISAMPLE_STATE_CREATE_INFO};ms.rasterizationSamples=VK_SAMPLE_COUNT_1_BIT;
 VkPipelineColorBlendAttachmentState att{};att.colorWriteMask=15;if(!strcmp(name,"ui8")){att.blendEnable=1;att.srcColorBlendFactor=att.srcAlphaBlendFactor=VK_BLEND_FACTOR_ONE;}VkPipelineColorBlendStateCreateInfo cb{VK_STRUCTURE_TYPE_PIPELINE_COLOR_BLEND_STATE_CREATE_INFO};cb.attachmentCount=1;cb.pAttachments=&att;
 VkDynamicState dyn=VK_DYNAMIC_STATE_SCISSOR;VkPipelineDynamicStateCreateInfo ds{VK_STRUCTURE_TYPE_PIPELINE_DYNAMIC_STATE_CREATE_INFO};ds.dynamicStateCount=1;ds.pDynamicStates=&dyn;
 VkPipelineRenderingCreateInfo render{VK_STRUCTURE_TYPE_PIPELINE_RENDERING_CREATE_INFO};render.colorAttachmentCount=1;render.pColorAttachmentFormats=&fmt;
 VkGraphicsPipelineCreateInfo ci{VK_STRUCTURE_TYPE_GRAPHICS_PIPELINE_CREATE_INFO};ci.pNext=&render;ci.layout=layout;ci.stageCount=2;ci.pStages=s;ci.pVertexInputState=&vin;ci.pInputAssemblyState=&ia;ci.pViewportState=&view;ci.pRasterizationState=&rs;ci.pMultisampleState=&ms;ci.pColorBlendState=&cb;ci.pDynamicState=&ds;
 VkPipeline p;OK(vkCreateGraphicsPipelines(d,0,1,&ci,0,&p));vkDestroyShaderModule(d,fs,0);return p;};
 auto p0=pipeline(plain?"plain":"grid8"),p1=pipeline("ui8");
 VkCommandPoolCreateInfo pc{VK_STRUCTURE_TYPE_COMMAND_POOL_CREATE_INFO};VkCommandPool cp;OK(vkCreateCommandPool(d,&pc,0,&cp));VkCommandBufferAllocateInfo ac{VK_STRUCTURE_TYPE_COMMAND_BUFFER_ALLOCATE_INFO};ac.commandPool=cp;ac.commandBufferCount=1;
 VkCommandBuffer cmd;OK(vkAllocateCommandBuffers(d,&ac,&cmd));VkCommandBufferBeginInfo beg{VK_STRUCTURE_TYPE_COMMAND_BUFFER_BEGIN_INFO};OK(vkBeginCommandBuffer(cmd,&beg));
 VkImageMemoryBarrier bar{VK_STRUCTURE_TYPE_IMAGE_MEMORY_BARRIER};bar.srcQueueFamilyIndex=bar.dstQueueFamilyIndex=~0u;bar.subresourceRange={1,0,1,0,1};
 auto barrier=[&](int i,VkImageLayout old,VkImageLayout next){bar.image=image[i];bar.oldLayout=old;bar.newLayout=next;bar.srcAccessMask=old?VK_ACCESS_MEMORY_WRITE_BIT:0;bar.dstAccessMask=VK_ACCESS_MEMORY_READ_BIT|VK_ACCESS_MEMORY_WRITE_BIT;vkCmdPipelineBarrier(cmd,65536,65536,0,0,0,0,0,1,&bar);};
 barrier(0,VK_IMAGE_LAYOUT_UNDEFINED,VK_IMAGE_LAYOUT_GENERAL);
 float r,g,blue;assert(scanf("%f%f%f",&r,&g,&blue)==3);VkClearColorValue color{{r,g,blue,1}};vkCmdClearColorImage(cmd,image[0],VK_IMAGE_LAYOUT_GENERAL,&color,1,&bar.subresourceRange);
 barrier(0,VK_IMAGE_LAYOUT_GENERAL,VK_IMAGE_LAYOUT_GENERAL);barrier(1,VK_IMAGE_LAYOUT_UNDEFINED,VK_IMAGE_LAYOUT_COLOR_ATTACHMENT_OPTIMAL);
 VkRenderingAttachmentInfo at{VK_STRUCTURE_TYPE_RENDERING_ATTACHMENT_INFO};at.imageView=v[1];at.imageLayout=VK_IMAGE_LAYOUT_COLOR_ATTACHMENT_OPTIMAL;at.loadOp=VK_ATTACHMENT_LOAD_OP_CLEAR;
 VkRenderingInfo ri{VK_STRUCTURE_TYPE_RENDERING_INFO};ri.renderArea.extent={8,4};ri.layerCount=1;ri.colorAttachmentCount=1;ri.pColorAttachments=&at;
 vkCmdBeginRendering(cmd,&ri);
 float push[12]={0,0,1,1,1,1,8,4};
 vkCmdBindDescriptorSets(cmd,VK_PIPELINE_BIND_POINT_GRAPHICS,layout,0,1,&set,0,0);
 for(int i=0;i<(plain?1:2);i++){
 VkRect2D rect{{i*4,0},{unsigned(8-i*4),4}};vkCmdSetScissor(cmd,0,1,&rect);vkCmdBindPipeline(cmd,VK_PIPELINE_BIND_POINT_GRAPHICS,i?p1:p0);vkCmdPushConstants(cmd,layout,17,0,sizeof push,push);vkCmdDraw(cmd,4,1,0,0);}
 vkCmdEndRendering(cmd);barrier(1,VK_IMAGE_LAYOUT_COLOR_ATTACHMENT_OPTIMAL,VK_IMAGE_LAYOUT_TRANSFER_SRC_OPTIMAL);
 VkBufferImageCopy reg{};reg.imageSubresource={1,0,0,1};reg.imageExtent={8,4,1};vkCmdCopyImageToBuffer(cmd,image[1],VK_IMAGE_LAYOUT_TRANSFER_SRC_OPTIMAL,buf,1,&reg);
 OK(vkEndCommandBuffer(cmd));VkSubmitInfo submit{VK_STRUCTURE_TYPE_SUBMIT_INFO};submit.commandBufferCount=1;submit.pCommandBuffers=&cmd;OK(vkQueueSubmit(q,1,&submit,0));OK(vkQueueWaitIdle(q));
 void *addr;OK(vkMapMemory(d,mem[2],0,512,0,&addr));
 auto file=fopen(plain?"pq.raw":"grid.raw","wb");fwrite(addr,1,plain?128:256,file);fclose(file);vkUnmapMemory(d,mem[2]);
 vkDestroyCommandPool(d,cp,0);vkDestroyPipeline(d,p0,0);vkDestroyPipeline(d,p1,0);vkDestroyShaderModule(d,vert,0);vkDestroyPipelineLayout(d,layout,0);vkDestroyDescriptorPool(d,pool,0);vkDestroyDescriptorSetLayout(d,setLayout,0);vkDestroySampler(d,sampler,0);vkDestroyBuffer(d,buf,0);
 for(int i=0;i<2;i++){vkDestroyImageView(d,v[i],0);vkDestroyImage(d,image[i],0);vkFreeMemory(d,mem[i],0);}vkFreeMemory(d,mem[2],0);vkDestroyDevice(d,0);vkDestroyInstance(inst,0);
}

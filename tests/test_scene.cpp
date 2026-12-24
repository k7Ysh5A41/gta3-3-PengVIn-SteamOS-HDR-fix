// SPDX-License-Identifier: GPL-3.0-or-later
// Offline CPU-only tests for module recognition, routing and packed controls.
#include <cassert>
#include <fstream>
#include <sstream>
#include <iomanip>
#include "../src/layer.cpp"
namespace {
static VkPipeline selected{};
static uint32_t pushed[12]{};
static unsigned long seq=100;
static VkResult VKAPI_CALL shader(VkDevice,const VkShaderModuleCreateInfo *ci,const VkAllocationCallbacks*,VkShaderModule *m){
 assert(ci->pCode&&ci->codeSize>300&&ci->pCode[0]==0x07230203);
 *m=reinterpret_cast<VkShaderModule>(seq++);return VK_SUCCESS;
}
static VkResult VKAPI_CALL graphics(VkDevice,VkPipelineCache,uint32_t count,const VkGraphicsPipelineCreateInfo *ci,const VkAllocationCallbacks*,VkPipeline *p){
 assert(count==1&&ci->stageCount==2);*p=reinterpret_cast<VkPipeline>(seq++);return VK_SUCCESS;
}
static VkResult VKAPI_CALL layout(VkDevice,const VkPipelineLayoutCreateInfo*,const VkAllocationCallbacks*,VkPipelineLayout *out){
 *out=reinterpret_cast<VkPipelineLayout>(seq++);return VK_SUCCESS;
}
static VkResult VKAPI_CALL descriptor(VkDevice,const VkDescriptorSetLayoutCreateInfo*,const VkAllocationCallbacks*,VkDescriptorSetLayout *out){
 *out=reinterpret_cast<VkDescriptorSetLayout>(seq++);return VK_SUCCESS;
}
static void VKAPI_CALL dropShader(VkDevice,VkShaderModule,const VkAllocationCallbacks*){}
static void VKAPI_CALL dropPipe(VkDevice,VkPipeline,const VkAllocationCallbacks*){}
static void VKAPI_CALL bind(VkCommandBuffer,VkPipelineBindPoint,VkPipeline p){selected=p;}
static void VKAPI_CALL push(VkCommandBuffer,VkPipelineLayout,VkShaderStageFlags,uint32_t off,uint32_t bytes,const void *p){
 assert(!off&&bytes==48);memcpy(pushed,p,48);
}
static light::Words load(const std::string &file){
 std::ifstream f((file[0]=='/'?file:"testdata/"+file)+".spv",std::ios::binary|std::ios::ate);
 assert(f);auto len=f.tellg();light::Words words(size_t(len)/4);
 f.seekg(0);f.read((char*)words.data(),len);assert(f);return words;
}
static uint64_t id(const light::Words &words){
 uint64_t hash=14695981039346656037ULL;
 for(auto x:words)hash=(hash^x)*1099511628211ULL;
 return hash;
}
}
static light::Words debug(light::Words w){
 w[1]=0x10600;w[2]=0;
 size_t i=5;
 while(i<w.size()&&(w[i]&65535)!=71)i+=w[i]>>16;
 assert(i<w.size());w.insert(w.begin()+i,{0x40005,4,0x6e69616d,0});return w;
}
int main(int argc,char **argv){
 for(int a=1;a<argc;a++){
  for(int code:{-2,101,102,103,104,105,106,107,0}){
   auto w=load(std::string(argv[a])+"/"+std::to_string(code));modern::Shape shape;
   int got=modern::structure(w.data(),w.size(),shape);
   if(got!=code)fprintf(stderr,"compiler test %s expected=%d got=%d fetch=%u loops=%u specs=%u\n",argv[a],code,got,shape.fetch,shape.loops,shape.specs);
   assert(got==code);
  }
 }

 // Verify dynamic IDs are usable only in the process that owns the verified image.
 auto vs=load("quad"),fs=load("plane1");vs[2]=fs[2]=0x8000b;
 struct stat me{};assert(stat("/proc/self/exe",&me)==0);
 const char *root=getenv("PV_X71_SESSION");assert(root);
 std::ofstream table(std::string(root)+"/scene-map");
 table<<"X71SCENE1 "<<me.st_dev<<" "<<me.st_ino<<" 2\n-2 "<<vs.size()<<" "<<std::hex<<id(vs)<<"\n102 "<<std::dec<<fs.size()<<" "<<std::hex<<id(fs)<<"\n";table.close();
 assert(modern::recognize(vs.data(),vs.size())==-2);
 assert(modern::recognize(fs.data(),fs.size())==102);
 fs.back()^=1;assert(!modern::recognize(fs.data(),fs.size()));fs.back()^=1;
 for(int i=101;i<=107;i++){
  auto orig=load(i==101?"unchanged":"plane"+std::to_string(i==107?-1:i-101));
  auto altered=debug(orig);
  if(modern::recognize(altered.data(),altered.size())!=i)fprintf(stderr,"failed %d\n",i);
  assert(modern::recognize(altered.data(),altered.size())==i);
  auto graded=modern::variant(i);graded[1]=0x10600;graded[2]=0;
  assert(!modern::recognize(graded.data(),graded.size()));
  assert(modern::recognize(orig.data(),orig.size())==i);assert(modern::variant(i).size()>orig.size());
 }
 // From here on no module matches a known hash or the file table.
 vs=debug(vs);fs=debug(fs);
 assert(modern::recognize(vs.data(),vs.size())==-2);
 for(auto op:{43,71,72,49}){
  auto changed=fs;bool found=false;
  for(size_t i=5;i<changed.size();i+=changed[i]>>16){
   if((changed[i]&65535)!=unsigned(op))continue;
   if(op==43&&changed[i+3]==1011862956)changed[i+3]^=1;
   else if(op==71&&changed[i+2]==33)changed[i+3]=2;
   else if(op==72&&changed[i+3]==35)changed[i+4]+=4;
   else if(op==49)changed[i]^=1;
   else continue;
   found=true;break;
  }
  assert(found&&!modern::recognize(changed.data(),changed.size()));
 }
 void *handle=(void*)1;
 VkDevice deviceH=reinterpret_cast<VkDevice>(&handle);auto cmd=reinterpret_cast<VkCommandBuffer>(&handle);
 auto ptr=std::make_shared<Device>();auto& d=*ptr;
 devices[key(deviceH)]=ptr;d.dev=deviceH;d.eligible=true;d.brightness.store(1);d.tuning=baseline;
 d.CreateShaderModule=shader;d.CreateGraphicsPipelines=graphics;d.DestroyPipeline=dropPipe;d.DestroyShaderModule=dropShader;
 d.CmdBindPipeline=bind;d.CmdPushConstants=push;
 auto module=[&](const light::Words &w){
  VkShaderModuleCreateInfo info{VK_STRUCTURE_TYPE_SHADER_MODULE_CREATE_INFO};info.codeSize=4*w.size();info.pCode=w.data();
  VkShaderModule result{};assert(makeShader(deviceH,&info,nullptr,&result)==VK_SUCCESS);return result;
 };
 VkPipelineShaderStageCreateInfo stages[2]{};
 stages[0].pName=stages[1].pName="main";
 stages[0].stage=VK_SHADER_STAGE_VERTEX_BIT;stages[0].module=module(vs);
 stages[1].stage=VK_SHADER_STAGE_FRAGMENT_BIT;stages[1].module=module(fs);
 VkSpecializationMapEntry fields[15]{};for(unsigned i=0;i<15;i++)fields[i]={i,i*4,4};
 uint32_t data[15]={0,0,1,0,0,light::bits(3.f),light::bits(1/3.f)};
 VkSpecializationInfo spec{15,fields,60,data};
 stages[1].pSpecializationInfo=&spec;
 VkFormat format=VK_FORMAT_R16G16B16A16_SFLOAT;
 VkPipelineRenderingCreateInfo render{VK_STRUCTURE_TYPE_PIPELINE_RENDERING_CREATE_INFO};
 render.colorAttachmentCount=1;render.pColorAttachmentFormats=&format;
 VkPipelineInputAssemblyStateCreateInfo input{};input.topology=VK_PRIMITIVE_TOPOLOGY_TRIANGLE_STRIP;
 VkPipelineColorBlendStateCreateInfo blend{};
 VkPipelineColorBlendAttachmentState colour{};blend.attachmentCount=1;blend.pAttachments=&colour;
 VkGraphicsPipelineCreateInfo ci{VK_STRUCTURE_TYPE_GRAPHICS_PIPELINE_CREATE_INFO};
 ci.pNext=&render;ci.stageCount=2;ci.pStages=stages;ci.layout=(VkPipelineLayout)123;
 ci.pInputAssemblyState=&input;ci.pColorBlendState=&blend;
 auto pipeline=[&](int kind){
  VkPipeline p{};assert(makeGraphics(deviceH,nullptr,1,&ci,nullptr,&p)==VK_SUCCESS);
  assert((d.variants.count(p)?d.variants.at(p).kind:0)==kind);return p;
 };
 auto draw=[&](VkPipeline p,bool active,bool keyed=false){
  uint32_t args[12]{};if(keyed)args[11]=light::bits(.5f);
  bindScene(cmd,VK_PIPELINE_BIND_POINT_GRAPHICS,p);
  pushScene(cmd,ci.layout,17,0,48,args);
  if(active){assert(selected==d.variants.at(p).p[1]&&light::real(pushed[11])<0);}
  else assert(selected==p&&memcmp(pushed,args,48)==0);
 };
 pipeline(0); // no verified layout
 d.CreateDescriptorSetLayout=descriptor;d.CreatePipelineLayout=layout;
 VkDescriptorSetLayout set{};
 VkDescriptorSetLayoutCreateInfo setInfo{VK_STRUCTURE_TYPE_DESCRIPTOR_SET_LAYOUT_CREATE_INFO};
 setInfo.flags=VK_DESCRIPTOR_SET_LAYOUT_CREATE_PUSH_DESCRIPTOR_BIT_KHR;
 VkSampler sampler=(VkSampler)18;VkDescriptorSetLayoutBinding b[2]{};
 for(unsigned j=0;j<2;j++)b[j]={j,VK_DESCRIPTOR_TYPE_COMBINED_IMAGE_SAMPLER,1,VK_SHADER_STAGE_FRAGMENT_BIT,&sampler};
 setInfo.bindingCount=2;setInfo.pBindings=b;
 VkPushConstantRange range{17,0,48};
 VkPipelineLayoutCreateInfo l{VK_STRUCTURE_TYPE_PIPELINE_LAYOUT_CREATE_INFO};
 l.setLayoutCount=1;l.pSetLayouts=&set;l.pushConstantRangeCount=1;l.pPushConstantRanges=&range;
 b[1].binding=3;makeSceneSet(deviceH,&setInfo,nullptr,&set);makeSceneLayout(deviceH,&l,nullptr,&ci.layout);pipeline(0);
 b[1].binding=1;makeSceneSet(deviceH,&setInfo,nullptr,&set);
 range.size=64;makeSceneLayout(deviceH,&l,nullptr,&ci.layout);pipeline(0);
 range.size=48;makeSceneLayout(deviceH,&l,nullptr,&ci.layout);
 auto scene=pipeline(2);draw(scene,true);
 assert(d.ready==1&&d.binds==1&&d.pushes==1);
 assert((pushed[8]&4095)==420);
 d.tuning.v[PEAK]=575;draw(scene,true);assert((pushed[8]&4095)==575);
 d.tuning.v[PAPER]=270;draw(scene,true);assert(((pushed[8]>>12)&511)==270);
 draw(scene,false,true);
 d.brightness.store(0);draw(scene,false);d.brightness.store(1);
 d.tuning.v[ENABLED]=0;draw(scene,false);d.tuning.v[ENABLED]=1;
 data[3]=1;pipeline(0);data[3]=0;
 data[7]=1;pipeline(2);data[7]=0;
 data[4]=1;pipeline(0);data[4]=0;
 fields[4].offset=21;pipeline(0);fields[4].offset=16;
 spec.dataSize=56;pipeline(0);spec.dataSize=60;
 data[1]=1;colour.blendEnable=1;pipeline(0);
 data[2]=0;auto ui=pipeline(11);draw(ui,false);
 d.tuning.v[UI_NITS]=150;draw(ui,true);assert(light::real(pushed[8])==.5f);draw(ui,false,true);
 data[0]=1;pipeline(11);
 data[1]=0;colour.blendEnable=0;pipeline(0);
 stages[1].module=module(debug(load("unchanged")));stages[1].pSpecializationInfo=nullptr;
 pipeline(0);format=VK_FORMAT_A2B10G10R10_UNORM_PACK32;
 auto plain=pipeline(1);draw(plain,true);
 format=VK_FORMAT_A2R10G10B10_UNORM_PACK32;pipeline(1);
 freePipeline(deviceH,plain,nullptr);assert(!d.variants.count(plain));
 assert(d.setCount==1&&d.layoutCount==1);
 sceneTick(d,root);
 // Same device, same compositor pipeline, new WSI swapchain. Stub WSI
 // enumeration only, and drive the layer's real scene hooks separately.
 std::ofstream(std::string(root)+"/panel-ok").close();
 d.brightness.store(1);
 d.CreateSwapchainKHR=[](VkDevice,const VkSwapchainCreateInfoKHR*,const VkAllocationCallbacks*,VkSwapchainKHR *out){
  *out=reinterpret_cast<VkSwapchainKHR>(seq++);return VK_SUCCESS;
 };
 d.GetSwapchainImagesKHR=[](VkDevice,VkSwapchainKHR,uint32_t *n,VkImage*){*n=0;return VK_SUCCESS;};
 VkSwapchainCreateInfoKHR swapInfo{VK_STRUCTURE_TYPE_SWAPCHAIN_CREATE_INFO_KHR};
 swapInfo.imageExtent={2560,1440};swapInfo.imageArrayLayers=1;
 swapInfo.imageFormat=VK_FORMAT_A2B10G10R10_UNORM_PACK32;swapInfo.imageColorSpace=VK_COLOR_SPACE_HDR10_ST2084_EXT;
 swapInfo.imageUsage=VK_IMAGE_USAGE_TRANSFER_SRC_BIT|VK_IMAGE_USAGE_TRANSFER_DST_BIT;
 auto recreate=[&](){
  VkSwapchainKHR swap{};assert(makeSwap(deviceH,&swapInfo,nullptr,&swap)==VK_SUCCESS);swapInfo.oldSwapchain=swap;
 };
 auto tail=[&](){
  std::ifstream f(std::string(root)+"/matrix.log");std::stringstream s;s<<f.rdbuf();
  auto text=s.str();return text.substr(text.rfind("swapchain "));
 };
 draw(scene,true);sceneTick(d,root);
 for(int i=0;i<3;++i){
  recreate();
  draw(scene,true);sceneTick(d,root);
  assert(tail().find("scene status=1 kind=2")!=std::string::npos);
 }
 draw(scene,true); // pending evidence from the old chain cannot count
 recreate();
 draw(ui,false);sceneTick(d,root);
 assert(tail().find("scene status=")==std::string::npos);
 for(int i=1;i<90;++i)sceneTick(d,root);
 assert(tail().find("scene status=-1")!=std::string::npos);
 d.brightness.store(0);draw(scene,false);sceneTick(d,root);
 assert(tail().find("scene status=0 kind=2")!=std::string::npos);
 d.brightness.store(1);draw(scene,true);sceneTick(d,root);
 assert(tail().find("scene status=1 kind=2")!=std::string::npos);
 puts("PASS: repeated WSI reset, same pipeline, stale pushes, UI only, timeout and re-enable");
 std::ifstream logs(std::string(root)+"/matrix.log");std::stringstream summary;summary<<logs.rdbuf();
 assert(summary.str().find("via=live")!=std::string::npos);
 assert(summary.str().find("scene live frame=1")!=std::string::npos);
 puts("PASS: 8 modules, alternate compiler, complete pipeline selection, HDR controls, UI, bypass, fallback");
}

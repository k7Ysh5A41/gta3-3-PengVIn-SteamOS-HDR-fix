// Only the verified PV scene shaders get optional variants. Draw calls bind
// the original pipeline for all overlays, unknown versions, and the off mode.
static std::atomic<unsigned long long> epoch{1};
static VkResult VKAPI_CALL makeShader(VkDevice h,const VkShaderModuleCreateInfo *info,const VkAllocationCallbacks *a,VkShaderModule *out){
 auto p=device(h); auto r=p->CreateShaderModule(h,info,a,out);
 if(r==VK_SUCCESS&&p->eligible&&info->codeSize%4==0&&info->codeSize<=131072){
  ++p->created;
  auto n=info->codeSize/4;
  auto k=light::recognize(info->pCode,n);
  modern::Shape shape;
  if(!k)k=modern::recognize(info->pCode,n,&shape);
  if(!k&&shape.candidate&&p->rejected.fetch_add(1)<12)
   logline("scene candidate skipped stage=%u specs=%u fetch=%u loops=%u functions=%u\n",
           shape.stage,shape.specs,shape.fetch,shape.loops,shape.functions);
  if(k){
   std::lock_guard<std::mutex> g(p->sceneLock);
   p->modules[*out]={k,light::Words(info->pCode,info->pCode+n)};
   if(p->matched.fetch_add(1)<16)logline("scene shader recognized %d via=%s\n",k,shape.stage==9?"compiled":"live");
  }
 }
 return r;
}
static void VKAPI_CALL freeShader(VkDevice h,VkShaderModule m,const VkAllocationCallbacks *a){
 auto p=device(h);
 if(p->eligible){std::lock_guard<std::mutex> g(p->sceneLock);p->modules.erase(m);}
 p->DestroyShaderModule(h,m,a);
}
static void clearVariants(Device &d,const Variants& v){
 for(int i=1;i<=1;++i)if(v.p[i])d.DestroyPipeline(d.dev,v.p[i],nullptr);
}
static VkResult VKAPI_CALL makeGraphics(VkDevice h,VkPipelineCache cache,uint32_t count,const VkGraphicsPipelineCreateInfo *ci,const VkAllocationCallbacks *a,VkPipeline *out){
 auto p=device(h);auto &d=*p;
 VkResult r=d.CreateGraphicsPipelines(h,cache,count,ci,a,out);
 if(d.eligible)++d.graphics;
 if(!d.eligible||r!=VK_SUCCESS||count!=1||a||ci->flags||ci->renderPass||ci->stageCount!=2||!ci->pNext||!ci->pStages)return r;
 const auto &vs=ci->pStages[0],&fs=ci->pStages[1];
 if(vs.stage!=VK_SHADER_STAGE_VERTEX_BIT||fs.stage!=VK_SHADER_STAGE_FRAGMENT_BIT||vs.pSpecializationInfo||fs.pNext||vs.pNext)return r;
 Module mod;
 {
  std::lock_guard<std::mutex> g(d.sceneLock);
  auto vert=d.modules.find(vs.module),frag=d.modules.find(fs.module);
  if(vert==d.modules.end()||frag==d.modules.end()||frag->second.kind<=0||vert->second.kind!=(frag->second.kind>=101?-2:-1))return r;
  ++d.pairs;
  if(frag->second.kind>=101&&(!d.sceneLayouts.count(ci->layout)||!vs.pName||!fs.pName||
     strcmp(vs.pName,"main")||strcmp(fs.pName,"main")))return r;
  mod=frag->second;
 }
 const int code=mod.kind;
 float white=420.f;
 if(code>=101){
  mod.kind=modern::classify(code,fs.pSpecializationInfo,white);
  if(!mod.kind)return r;
 }else if(fs.pSpecializationInfo)return r;
 ++d.checked;
 auto render=(const VkPipelineRenderingCreateInfo*)ci->pNext;
 if(render->sType!=VK_STRUCTURE_TYPE_PIPELINE_RENDERING_CREATE_INFO||render->pNext||render->colorAttachmentCount!=1||!render->pColorAttachmentFormats)return r;
 VkFormat f=*render->pColorAttachmentFormats;
 if(mod.kind==1?(f!=VK_FORMAT_A2B10G10R10_UNORM_PACK32&&f!=VK_FORMAT_A2R10G10B10_UNORM_PACK32):f!=VK_FORMAT_R16G16B16A16_SFLOAT)return r;
 if(!ci->pInputAssemblyState||ci->pInputAssemblyState->topology!=VK_PRIMITIVE_TOPOLOGY_TRIANGLE_STRIP||
     !ci->pColorBlendState||ci->pColorBlendState->attachmentCount!=1||!ci->pColorBlendState->pAttachments||bool(ci->pColorBlendState->pAttachments[0].blendEnable)!=(mod.kind>=11))return r;
 Variants v{};v.uiWhite=white;v.kind=mod.kind;v.layout=ci->layout;v.p[0]=*out;
 for(int i=1;i<=1;i++){
  auto words=code>=101?modern::variant(code):light::variant(mod.kind);
  if(words.empty()){clearVariants(d,v);return r;}
  VkShaderModuleCreateInfo sc{VK_STRUCTURE_TYPE_SHADER_MODULE_CREATE_INFO};sc.codeSize=words.size()*4;sc.pCode=words.data();
  VkShaderModule m{};auto rc=d.CreateShaderModule(h,&sc,nullptr,&m);
  if(rc==VK_SUCCESS){
   VkPipelineShaderStageCreateInfo stages[]={vs,fs};stages[1].module=m;
   auto alt=*ci;alt.pStages=stages;
   rc=d.CreateGraphicsPipelines(h,VK_NULL_HANDLE,1,&alt,nullptr,&v.p[i]);
   d.DestroyShaderModule(h,m,nullptr);
  }
  if(rc!=VK_SUCCESS){logline("scene variant failed kind=%d result=%d\n",mod.kind,rc);clearVariants(d,v);return r;}
 }
 {
  std::lock_guard<std::mutex> g(d.sceneLock);d.variants[*out]=v;epoch.fetch_add(1);
 }
 if(d.ready.fetch_add(1)<32)logline("scene variants ready kind=%d target=%d live\n",mod.kind,f);
 return r;
}
static void VKAPI_CALL freePipeline(VkDevice h,VkPipeline pipe,const VkAllocationCallbacks *a){
 auto p=device(h);Variants v{};
 if(p->eligible){
  std::lock_guard<std::mutex> g(p->sceneLock);
  auto it=p->variants.find(pipe);
  if(it!=p->variants.end()){v=it->second;p->variants.erase(it);epoch.fetch_add(1);}
 }
 if(v.kind)clearVariants(*p,v);
 p->DestroyPipeline(h,pipe,a);
}
static thread_local struct {VkCommandBuffer cmd;Variants v;} pending{};
static void VKAPI_CALL bindScene(VkCommandBuffer cmd,VkPipelineBindPoint bp,VkPipeline pipe){
 // Snapshot only when recognized pipelines change, never touch the filesystem per draw.
 struct Local{void *dispatch;Device *d;unsigned long long rev;Variants scene[256];int count;};
 static thread_local Local cache{};
 auto rev=epoch.load();auto k=key(cmd);
 if(cache.rev!=rev||cache.dispatch!=k){
  auto p=device(cmd);
  std::lock_guard<std::mutex> g(p->sceneLock);
  cache.dispatch=k;cache.d=p.get();cache.rev=rev;cache.count=0;
  for(const auto &pair:p->variants)if(cache.count<256)cache.scene[cache.count++]=pair.second;
 }
 auto &d=*cache.d;
 pending.cmd=nullptr;
 if(bp==VK_PIPELINE_BIND_POINT_GRAPHICS){
  for(int i=0;i<cache.count;i++){
   const auto &v=cache.scene[i];if(pipe!=v.p[0])continue;
   ++d.binds;pending={cmd,v};
   break;
  }
 }
 d.CmdBindPipeline(cmd,bp,pipe);
}
// PV's compositor binds the pipeline then immediately supplies Push. Fail
// closed on keyed planes or other layouts. No extra descriptors or GPU waits.
static void VKAPI_CALL pushScene(VkCommandBuffer cmd,VkPipelineLayout layout,VkShaderStageFlags flags,uint32_t offset,uint32_t size,const void *data){
 struct Dispatch{void *k;Device *d;unsigned long long rev;};
 static thread_local Dispatch cache{};
 auto rev=epoch.load();auto k=key(cmd);
 if(cache.rev!=rev||cache.k!=k)cache={k,device(cmd).get(),rev};
 auto &d=*cache.d;
 uint32_t push[12];const auto &v=pending.v;
 if(pending.cmd==cmd&&v.layout==layout&&flags==17&&offset==0&&size==48&&data){
  ++d.pushes;memcpy(push,data,48);
  bool idle=!(push[8]|push[9]|push[10]|push[11]);
  bool ui=v.kind>=11;
  Tuning t;
  {std::lock_guard<std::mutex> g(d.sceneLock);t=d.tuning;}
  bool active=idle&&d.brightness.load()&&t.v[ENABLED]&&(!ui||t.v[UI_NITS]);
  if(active){
   if(ui){
    push[8]=light::bits(t.v[UI_NITS]/v.uiWhite);
    push[11]=light::bits(-1.f);
   }else encodeTune(&t,push+8);
   data=push;
   d.CmdBindPipeline(cmd,VK_PIPELINE_BIND_POINT_GRAPHICS,v.p[1]);
  }
  if(ui)d.uiSeen.store(active?t.v[UI_NITS]:-1);
  else d.seen.store(v.kind*10+(active?1:0));
 }
 pending.cmd=nullptr;
 d.CmdPushConstants(cmd,layout,flags,offset,size,data);
}
// Control.read_layer invalidates pv-scene at each of these log boundaries.
// Keep the notification and the deduplication reset ordered against sceneTick.
// Do not change shader matching, retained pipelines, tuning or the GPU queue.
template<class... Args>
static void invalidateReport(Device &d,const char *fmt,Args... args){
 std::lock_guard<std::mutex> guard(d.reportLock);
 d.seen.store(-1);d.uiSeen.store(0);
 d.lastLight=-2;d.lastUI=0;d.missed=0;
 logline(fmt,args...);
}
static void sceneTick(Device &d,const char *path){
 if(!path)return;
 if((++d.frame%5)==1){
  Tuning t=baseline;
  loadTune((std::string(path)+"/tuning").c_str(),&t);
  bool enabled=access((std::string(path)+"/panel-ok").c_str(),F_OK)==0;
  {std::lock_guard<std::mutex> g(d.sceneLock);
   if(memcmp(&d.tuning,&t,sizeof t)){
    d.tuning=t;
    logline("settings enabled=%d curve=%d white=%d peak=%d ui=%d\n",t.v[ENABLED],t.v[CURVE],t.v[PAPER],t.v[PEAK],t.v[UI_NITS]);
   }
  }
  d.brightness.store(enabled);
 }
 if(d.frame==1||d.frame==90||d.frame==600||d.frame==1800||d.frame==5400){
  std::lock_guard<std::mutex> g(d.sceneLock);
  logline("scene live frame=%u modules=%u recognized=%u sets=%u layouts=%u graphics=%u pairs=%u classified=%u ready=%u binds=%u pushes=%u panel=%d\n",
          d.frame,d.created.load(),d.matched.load(),d.setCount,d.layoutCount,d.graphics.load(),d.pairs.load(),d.checked.load(),
          d.ready.load(),d.binds.load(),d.pushes.load(),d.brightness.load());
 }
 std::lock_guard<std::mutex> guard(d.reportLock);
 int ui=d.uiSeen.exchange(0);
 if(ui&&ui!=d.lastUI){logline("ui white=%d\n",ui);d.lastUI=ui;}
 int value=d.seen.exchange(-1);
 if(value<0){if(++d.missed<90)return;value=-1;}else d.missed=0;
 if(value!=d.lastLight){
  if(value<0)logline("scene status=-1 no matched scene draw\n");
  else logline("scene status=%d kind=%d\n",value%10,value/10);
  d.lastLight=value;
 }
}

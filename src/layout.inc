// Independently verify compose.rs::create + context.rs::push_layout. Device
// dispatch bypasses these interceptors for our own compute/matrix pipelines.
static VkResult VKAPI_CALL makeSceneSet(VkDevice h,const VkDescriptorSetLayoutCreateInfo *ci,const VkAllocationCallbacks *a,VkDescriptorSetLayout *out){
 auto p=device(h);auto r=p->CreateDescriptorSetLayout(h,ci,a,out);
 if(r!=VK_SUCCESS||!p->eligible||a||ci->pNext||ci->flags!=VK_DESCRIPTOR_SET_LAYOUT_CREATE_PUSH_DESCRIPTOR_BIT_KHR||
    ci->bindingCount!=2||!ci->pBindings)return r;
 for(unsigned i=0;i<2;i++){
  const auto &b=ci->pBindings[i];
  if(b.binding!=i||b.descriptorType!=VK_DESCRIPTOR_TYPE_COMBINED_IMAGE_SAMPLER||b.descriptorCount!=1||
     b.stageFlags!=VK_SHADER_STAGE_FRAGMENT_BIT||!b.pImmutableSamplers||!*b.pImmutableSamplers)return r;
 }
 if(*ci->pBindings[0].pImmutableSamplers!=*ci->pBindings[1].pImmutableSamplers)return r;
 std::lock_guard<std::mutex> g(p->sceneLock);++p->sceneSets[*out];p->setCount++;return r;
}
static void VKAPI_CALL dropSceneSet(VkDevice h,VkDescriptorSetLayout m,const VkAllocationCallbacks *a){
 auto p=device(h);
 if(p->eligible){
  std::lock_guard<std::mutex> g(p->sceneLock);auto it=p->sceneSets.find(m);
  if(it!=p->sceneSets.end()&&!--it->second)p->sceneSets.erase(it);
 }
 p->DestroyDescriptorSetLayout(h,m,a);
}
static VkResult VKAPI_CALL makeSceneLayout(VkDevice h,const VkPipelineLayoutCreateInfo *ci,const VkAllocationCallbacks *a,VkPipelineLayout *out){
 auto p=device(h);auto r=p->CreatePipelineLayout(h,ci,a,out);
 if(r!=VK_SUCCESS||!p->eligible||a||ci->pNext||ci->flags||ci->setLayoutCount!=1||!ci->pSetLayouts||
    ci->pushConstantRangeCount!=1||!ci->pPushConstantRanges)return r;
 auto &range=*ci->pPushConstantRanges;
 if(range.stageFlags!=17||range.offset||range.size!=48)return r;
 std::lock_guard<std::mutex> g(p->sceneLock);
 if(p->sceneSets.count(*ci->pSetLayouts)){++p->sceneLayouts[*out];p->layoutCount++;}
 return r;
}
static void VKAPI_CALL dropSceneLayout(VkDevice h,VkPipelineLayout m,const VkAllocationCallbacks *a){
 auto p=device(h);
 if(p->eligible){
  std::lock_guard<std::mutex> g(p->sceneLock);auto it=p->sceneLayouts.find(m);
  if(it!=p->sceneLayouts.end()&&!--it->second)p->sceneLayouts.erase(it);
 }
 p->DestroyPipelineLayout(h,m,a);
}

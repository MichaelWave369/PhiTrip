// Private renderer, included after the shared Vulkan render-pass helpers.
struct LivingGpu {
    static constexpr auto stateFormat=SDL_GPU_TEXTUREFORMAT_R16G16B16A16_FLOAT;
    std::array<SDL_GPUTexture*,2> state{};
    SDL_GPUSampler* nearest=nullptr;
    SDL_GPUSampler* linear=nullptr;
    SDL_GPUGraphicsPipeline* update=nullptr;
    SDL_GPUGraphicsPipeline* composite=nullptr;
    trip::living::Clock clock{};
    unsigned current=0, flowFrame=0;
    trip::living::Style active=trip::living::Style::off;
    bool seeded=false;
    void reset(){seeded=false;current=0;flowFrame=0;active=trip::living::Style::off;clock={};}
    void release(SDL_GPUDevice* device){
        for(auto& t:state){if(t)SDL_ReleaseGPUTexture(device,t);t=nullptr;}
        if(nearest)SDL_ReleaseGPUSampler(device,nearest);
        if(linear)SDL_ReleaseGPUSampler(device,linear);
        if(update)SDL_ReleaseGPUGraphicsPipeline(device,update);
        if(composite)SDL_ReleaseGPUGraphicsPipeline(device,composite);
        nearest=nullptr;linear=nullptr;update=nullptr;composite=nullptr;reset();
    }
    bool prepare(App& a){
        if(composite)return true;
        auto device=a.gpu;
        release(device);
        SDL_GPUTextureCreateInfo init{};
        init.type=SDL_GPU_TEXTURETYPE_2D;init.format=stateFormat;
        init.width=trip::living::width;init.height=trip::living::height;
        init.layer_count_or_depth=1;init.num_levels=1;init.sample_count=SDL_GPU_SAMPLECOUNT_1;
        init.usage=SDL_GPU_TEXTUREUSAGE_SAMPLER|SDL_GPU_TEXTUREUSAGE_COLOR_TARGET;
        if(!SDL_GPUTextureSupportsFormat(device,init.format,init.type,init.usage))return false;
        for(auto& t:state)t=SDL_CreateGPUTexture(device,&init);
        SDL_GPUSamplerCreateInfo sampler{};
        sampler.min_filter=sampler.mag_filter=SDL_GPU_FILTER_NEAREST;
        sampler.mipmap_mode=SDL_GPU_SAMPLERMIPMAPMODE_NEAREST;
        sampler.address_mode_u=sampler.address_mode_v=sampler.address_mode_w=SDL_GPU_SAMPLERADDRESSMODE_REPEAT;
        nearest=SDL_CreateGPUSampler(device,&sampler);
        sampler.min_filter=sampler.mag_filter=SDL_GPU_FILTER_LINEAR;
        linear=SDL_CreateGPUSampler(device,&sampler);
        if(!state[0]||!state[1]||!nearest||!linear){release(device);return false;}
        try{
            update=create_pipeline(a,true,false,stateFormat);
            composite=create_pipeline(a,true,true);
        }catch(...){release(device);throw;}
        return true;
    }
    void step(SDL_GPUCommandBuffer* cmd,const trip::living::Recipe& recipe,unsigned seed,
              bool flow=false,float force=0,float brush=0){
        const unsigned next=current^1u;
        auto pass=target_pass(cmd,state[next]);
        SDL_BindGPUGraphicsPipeline(pass,update);
        auto filter=flow?linear:nearest;
        SDL_GPUTextureSamplerBinding b[2]{{state[current],filter},{state[current],filter}};
        SDL_BindGPUFragmentSamplers(pass,0,b,2);
        alignas(16) float u[8]{float(trip::living::width),float(trip::living::height),
            float(seed%65536),seeded?1.f:0.f,flow?float(flowFrame):recipe.feed,
            flow?force:recipe.kill,flow?-4.f:-2.f,flow?brush:0.f};
        SDL_PushGPUFragmentUniformData(cmd,0,u,sizeof u);
        SDL_DrawGPUPrimitives(pass,3,1,0,0);
        SDL_EndGPURenderPass(pass);
        current=next;seeded=true;
        if(flow)flowFrame=(flowFrame+1)%trip::living::flow_period;
    }
    unsigned tick(SDL_GPUCommandBuffer* cmd,trip::living::Style style,unsigned seed,double dt,bool paused,float force=0,float brush=0){
        if(style==trip::living::Style::off||!trip::living::valid(int(style)))return 0;
        if(active!=style){reset();active=style;}
        const bool flow=style==trip::living::Style::dye_flow;
        const auto& r=trip::living::recipes[int(style)];
        force=std::isfinite(force)?std::clamp(force,0.f,1.f):0.f;
        if(!seeded)step(cmd,r,seed,flow);
        const auto n=clock.advance(dt,paused,flow?trip::living::flow_cadence:trip::living::cadence);
        for(unsigned i=0;i<n;i++)step(cmd,r,seed,flow,force,brush);
        return n;
    }
    void overlay(SDL_GPUCommandBuffer* cmd,SDL_GPUTexture* target,const trip::Uniforms& f){
        if(!composite||!seeded)return;
        SDL_GPUColorTargetInfo t{};t.texture=target;t.load_op=SDL_GPU_LOADOP_LOAD;t.store_op=SDL_GPU_STOREOP_STORE;
        auto pass=SDL_BeginGPURenderPass(cmd,&t,1,nullptr);
        SDL_BindGPUGraphicsPipeline(pass,composite);
        SDL_GPUTextureSamplerBinding b[2]{{state[current],linear},{state[current],linear}};
        SDL_BindGPUFragmentSamplers(pass,0,b,2);
        alignas(16) float u[8]{f.resolution[0],f.resolution[1],f.zoom,f.angle,f.palette_style,f.audio_pulse,active==trip::living::Style::dye_flow?-5.f:-3.f,f.symmetry};
        SDL_PushGPUFragmentUniformData(cmd,0,u,sizeof u);
        SDL_DrawGPUPrimitives(pass,3,1,0,0);
        SDL_EndGPURenderPass(pass);
    }
};

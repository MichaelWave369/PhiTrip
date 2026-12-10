// Exercise the real GPU paths with controlled offscreen targets.
#define PHITRIP_GPU_PROOF
#include "../src/main.cpp"
#include <vector>
#include <cstdlib>
#include <chrono>
int main(int argc,char** argv){
    try{
        App a;
        require(SDL_Init(SDL_INIT_VIDEO),"SDL init");
        a.gpu=require(SDL_CreateGPUDevice(SDL_GPU_SHADERFORMAT_SPIRV,false,"vulkan"),"Create Vulkan device");
        a.format=SDL_GPU_TEXTUREFORMAT_R8G8B8A8_UNORM;
        a.pipeline=create_pipeline(a);
        if(argc==2&&(std::string_view(argv[1])=="--clip-proof"||
                    std::string_view(argv[1])=="--mp4-proof")){
            const bool mp4=std::string_view(argv[1])=="--mp4-proof";
            namespace fs=std::filesystem;
            const fs::path root(mp4?"mp4-proof":"clip-proof");
            require(!fs::exists(root),"Use a fresh clip-proof directory");
            trip::clip::Clock clock{100};
            require(clock.due(99)==trip::clip::no_slot&&clock.due(100)==0,"Capture begins at slot zero");
            clock.visited=0;
            require(clock.due(101)==trip::clip::no_slot&&clock.due(100+trip::clip::interval)==1&&
                    clock.due(100+3*trip::clip::interval)==3,"One frame per sampling slot; gaps are skipped");
            require(clock.expired(100+trip::clip::limit*trip::clip::interval),"Five second bound");
            const auto fit=trip::clip::fit(nullptr,320,240);
            require(fit.w==480&&fit.h==360&&fit.x==80&&fit.y==0,"Aspect fit");
            constexpr Uint32 sw=320,sh=240;
            auto free=[&](SDL_GPUTexture* t){SDL_ReleaseGPUTexture(a.gpu,t);};
            std::unique_ptr<SDL_GPUTexture,decltype(free)> scene(
                require(trip::performance::canvas_target(a.gpu,a.format,sw,sh),"Create clip canvas"),free);
            trip::performance::Still read(a.gpu);
            require(read.prepare(a.format,trip::clip::width,trip::clip::height),"Create clip readback");
            {
                trip::clip::Writer empty;
                require(empty.open(root)&&empty.finish().empty(),"Refuse empty clip");
            }
            trip::clip::Writer writer;
            require(writer.open(root),"Open clip");
            for(int i=0;i<16;++i){
                auto cmd=require(SDL_AcquireGPUCommandBuffer(a.gpu),"Clip command buffer");
                trip::Uniforms u{{float(sw),float(sh)},float(i)*.12f,1.f,12.f,12.f,0.f,.8f,0.f,1.f,0.f,0.f};
                draw_formation(cmd,scene.get(),a.pipeline,u);
                trip::clip::read_frame(read,cmd,scene.get(),sw,sh);
                SDL_GPUColorTargetInfo panel{};
                panel.texture=scene.get();panel.clear_color={1,0,0,1};
                panel.load_op=SDL_GPU_LOADOP_CLEAR;panel.store_op=SDL_GPU_STOREOP_STORE;
                SDL_EndGPURenderPass(SDL_BeginGPURenderPass(cmd,&panel,1,nullptr));
                auto release=[&](SDL_GPUFence* p){SDL_ReleaseGPUFence(a.gpu,p);};
                std::unique_ptr<SDL_GPUFence,decltype(release)> fence(
                    require(SDL_SubmitGPUCommandBufferAndAcquireFence(cmd),"Submit clip"),release);
                auto* raw=fence.get();
                require(SDL_WaitForGPUFences(a.gpu,true,&raw,1)&&trip::clip::write_frame(read,writer),"Write clip frame");
            }
            const auto path=writer.finish();
            require(writer.count()==16&&!path.empty()&&fs::file_size(path)<12*1024*1024,"Published bounded AVI");
            if(mp4){
                require(trip::mp4::supported,"Windows MP4 proof");
                require(trip::mp4::export_clip(path,0,writer.first_chunk()).path.empty(),"Refuse zero frames");
                require(trip::mp4::export_clip(path,writer.count(),writer.first_chunk()+1).path.empty(),"Refuse wrong offset");
                const auto result=trip::mp4::export_clip(path,writer.count(),writer.first_chunk());
                if(!result.error.empty())throw std::runtime_error(result.error);
                require(result.path==path.parent_path()/"PhiTrip.mp4"&&fs::is_regular_file(path),"AVI retained beside MP4");
                const auto size=fs::file_size(result.path);
                require(trip::mp4::export_clip(path,writer.count(),writer.first_chunk()).path.empty()&&
                    fs::file_size(result.path)==size,"Refuse overwrite");
                require(!fs::exists(path.parent_path()/".phitrip-mp4-work"),"Staging cleanup");
                std::cout<<"Windows Media Foundation MP4: "<<size<<" bytes for 16 frames; AVI retained, bad requests refused and staging cleaned\n";
            }
            std::cout<<"Clip proof: 16 GPU frames, pre-panel capture, skipped-slot clock, 4:3 aspect fit, empty clip refused\n";
            return 0;
        }
        if(argc==2&&std::string_view(argv[1])=="--still-proof"){
            namespace fs=std::filesystem;
            const auto root=fs::path("still-proof");
            require(!fs::exists(root),"Use a fresh still-proof directory");
            require(!trip::performance::supported_extent(0,72)&&
                    !trip::performance::supported_extent(8192,4320)&&
                    trip::performance::supported_extent(3840,2160),"Capture extent budget");
            for(const auto format:{SDL_GPU_TEXTUREFORMAT_R8G8B8A8_UNORM,SDL_GPU_TEXTUREFORMAT_B8G8R8A8_UNORM}){
                a.drop_trails();
                if(a.feedback){SDL_ReleaseGPUGraphicsPipeline(a.gpu,a.feedback);a.feedback=nullptr;}
                SDL_ReleaseGPUGraphicsPipeline(a.gpu,a.pipeline);a.pipeline=nullptr;
                a.format=format;a.pipeline=create_pipeline(a);
                constexpr Uint32 w=128,h=72;
                trip::performance::Still still(a.gpu),opposite(a.gpu);
                require(still.prepare(format,w,h)&&opposite.prepare(format,w,h),"Prepare two stills");
                const bool trails=format==SDL_GPU_TEXTUREFORMAT_B8G8R8A8_UNORM;
                auto cmd=require(SDL_AcquireGPUCommandBuffer(a.gpu),"Acquire still proof");
                trip::Uniforms u{{float(w),float(h)},1.25f,1.f,12.f,12.f,0.f,.8f,0.f,1.f,0.f,0.f};
                if(trails){
                    require(prepare_trails(a,w,h),"Prepare still feedback");
                    require(draw_trails(a,cmd,still.texture,w,h,u,.016f,false,.8f,0,1.f),"Draw feedback plus glow");
                }else draw_formation(cmd,still.texture,a.pipeline,u);
                still.copy_clean_frame(cmd,opposite.texture);
                // Simulate a panel masking the entire displayed image after the capture point.
                SDL_GPUColorTargetInfo color{};
                color.texture=opposite.texture;color.load_op=SDL_GPU_LOADOP_CLEAR;
                color.store_op=SDL_GPU_STOREOP_STORE;color.clear_color={1,0,0,1};
                SDL_EndGPURenderPass(SDL_BeginGPURenderPass(cmd,&color,1,nullptr));
                SDL_GPUTextureCreateInfo t{};
                t.type=SDL_GPU_TEXTURETYPE_2D;t.format=format;t.usage=SDL_GPU_TEXTUREUSAGE_COLOR_TARGET;
                t.width=w;t.height=h;t.layer_count_or_depth=1;t.num_levels=1;t.sample_count=SDL_GPU_SAMPLECOUNT_1;
                auto release=[&](SDL_GPUTexture* p){SDL_ReleaseGPUTexture(a.gpu,p);};
                std::unique_ptr<SDL_GPUTexture,decltype(release)> sink(require(SDL_CreateGPUTexture(a.gpu,&t),"Create sink"),release);
                opposite.copy_clean_frame(cmd,sink.get());
                auto releaseFence=[&](SDL_GPUFence* p){SDL_ReleaseGPUFence(a.gpu,p);};
                std::unique_ptr<SDL_GPUFence,decltype(releaseFence)> fence(
                    require(SDL_SubmitGPUCommandBufferAndAcquireFence(cmd),"Submit still proof"),releaseFence);
                auto* raw=fence.get();
                require(SDL_WaitForGPUFences(a.gpu,true,&raw,1),"Wait still proof");
                const auto path=still.save(root),again=still.save(root),panel=opposite.save(root);
                const auto denied=root/"blocked";
                {std::ofstream blocker(denied);blocker<<"not a directory";}
                require(still.save(denied).empty()&&fs::is_regular_file(denied),"Refuse blocked output without replacement");
                require(!path.empty()&&!again.empty()&&again!=path&&!panel.empty(),"Save three separate BMPs");
                auto load=[&](const fs::path& f){
                    auto name=f.u8string();
                    return std::unique_ptr<SDL_Surface,decltype(&SDL_DestroySurface)>(
                        require(SDL_LoadBMP(reinterpret_cast<const char*>(name.c_str())),"Load BMP"),SDL_DestroySurface);
                };
                auto clean=load(path),covered=load(panel);
                require(clean->w==int(w)&&clean->h==int(h),"Exact drawable dimensions");
                Uint8 r=0,g=0,b=0,alpha=0;
                require(SDL_ReadSurfacePixel(covered.get(),64,36,&r,&g,&b,&alpha)&&r==255&&g==0&&b==0,
                    "Red channel and swizzle survive BMP round-trip");
                require(SDL_ReadSurfacePixel(clean.get(),64,36,&r,&g,&b,&alpha)&&!(r==255&&g==0&&b==0),
                    "Clean frame excludes display overlay");
                std::cout<<(trails?"BGRA feedback plus glow":"RGBA direct")<<": exact dimensions, clean pixels, distinct saves, correct channel order\n";
            }
            std::ofstream blocker("still-proof/blocked");
            blocker<<"not a directory";
            blocker.close();
            require(fs::is_regular_file("still-proof/blocked"),"Fixture obstruction created");
            trip::performance::Still blocked(a.gpu);
            require(blocked.prepare(a.format,0,10)==false,"Reject zero extent");
            return 0;
        }
        if(argc==2&&std::string_view(argv[1])=="--new-worlds-timing"){
            using Clock=std::chrono::steady_clock;
            for(auto extent:{trip::TrailExtent{1920,1080},trip::TrailExtent{3840,2160}}){
                SDL_GPUTextureCreateInfo info{};
                info.type=SDL_GPU_TEXTURETYPE_2D;info.format=a.format;
                info.usage=SDL_GPU_TEXTUREUSAGE_COLOR_TARGET;
                info.width=extent.w;info.height=extent.h;info.layer_count_or_depth=1;
                info.num_levels=1;info.sample_count=SDL_GPU_SAMPLECOUNT_1;
                auto free=[&](SDL_GPUTexture* p){SDL_ReleaseGPUTexture(a.gpu,p);};
                std::unique_ptr<SDL_GPUTexture,decltype(free)> target(
                    require(SDL_CreateGPUTexture(a.gpu,&info),"Timing texture"),free);
                for(int sid:{8,9,10,11,12}){
                    std::array<double,24> ms{};
                    for(int i=-4;i<int(ms.size());i++){
                        auto start=Clock::now();
                        trip::Uniforms u{{float(extent.w),float(extent.h)},1.25f+float(i)*.02f,
                            1.f,float(sid),float(sid),0,.8f,0,1,0,0};
                        auto cmd=require(SDL_AcquireGPUCommandBuffer(a.gpu),"Timing acquire");
                        draw_formation(cmd,target.get(),a.pipeline,u);
                        require(SDL_SubmitGPUCommandBuffer(cmd)&&SDL_WaitForGPUIdle(a.gpu),"Timing completion");
                        if(i>=0)ms[i]=std::chrono::duration<double,std::milli>(Clock::now()-start).count();
                    }
                    std::sort(ms.begin(),ms.end());
                    std::cout<<extent.w<<"x"<<extent.h<<" "<<trip::deck::scenes[sid]
                        <<" offscreen submit-to-idle incl. encoding ms: median "<<(ms[11]+ms[12])*.5
                        <<" p95 "<<ms[22]<<" n="<<ms.size()<<"\n";
                }
            }
            return 0;
        }
        constexpr Uint32 w=128,h=72;
        require(prepare_trails(a,w,h),"Prepare feedback");
        SDL_GPUTextureCreateInfo tex{};
        tex.type=SDL_GPU_TEXTURETYPE_2D;tex.format=a.format;
        tex.usage=SDL_GPU_TEXTUREUSAGE_COLOR_TARGET|SDL_GPU_TEXTUREUSAGE_SAMPLER;
        tex.width=w;tex.height=h;tex.layer_count_or_depth=1;tex.num_levels=1;tex.sample_count=SDL_GPU_SAMPLECOUNT_1;
        auto release_tex=[&](SDL_GPUTexture* x){SDL_ReleaseGPUTexture(a.gpu,x);};
        std::unique_ptr<SDL_GPUTexture,decltype(release_tex)> out(require(SDL_CreateGPUTexture(a.gpu,&tex),"Output"),release_tex);
        SDL_GPUTransferBufferCreateInfo cfg{};
        cfg.usage=SDL_GPU_TRANSFERBUFFERUSAGE_DOWNLOAD;cfg.size=w*h*4;
        auto release_buffer=[&](SDL_GPUTransferBuffer* x){SDL_ReleaseGPUTransferBuffer(a.gpu,x);};
        std::unique_ptr<SDL_GPUTransferBuffer,decltype(release_buffer)> buffer(require(SDL_CreateGPUTransferBuffer(a.gpu,&cfg),"Readback"),release_buffer);
        DeckGpu overlay;
        auto free_deck=[&](DeckGpu* d){SDL_WaitForGPUIdle(a.gpu);d->release(a.gpu);};
        std::unique_ptr<DeckGpu,decltype(free_deck)> deckOwner(&overlay,free_deck);
        LivingGpu living;
        auto free_living=[&](LivingGpu* d){SDL_WaitForGPUIdle(a.gpu);d->release(a.gpu);};
        std::unique_ptr<LivingGpu,decltype(free_living)> lifeOwner(&living,free_living);
        const trip::syn::Matrix* routed=nullptr;
        trip::syn::Inputs synthetic{};
        bool showMatrix=false,showDna=false;
        const trip::touch::Input* gesture=nullptr;
        trip::holo::Orbit* cameraOverride=nullptr;
        const std::array<std::string,6> dnaRows{"Slot 1","Slot 2","Enter","4/9","Preview child","Enter"};
        auto frame=[&](trip::Scene scene,float time,bool trails,bool paused=false,trip::Symmetry sym=trip::Symmetry::off,float half=.4f,trip::audio::Bands bands={},
                       int effect=0,float glow=0,float zoom=1,float angle=0,float depth=0,float pulse=0,int palette=0,int mix=-1,float amount=0,int panel=-1,bool life=false){
            trip::Uniforms u{{float(w),float(h)},time,1,float(scene.a),float(scene.b),scene.blend,.8f,0,1,float(sym),0};
            u.audio_bass=bands.bass;u.audio_mid=bands.mid;u.audio_high=bands.high;
            u.zoom=zoom;u.angle=angle;u.depth=depth;u.audio_pulse=pulse;
            u.palette_style=float(palette);u.mix_scene=float(mix);u.mix_amount=amount;
            if(routed)trip::syn::apply(*routed,synthetic,u,half,glow);
            if(gesture)gesture->uniforms(u);
            if(cameraOverride)cameraOverride->uniforms(u);
            auto cmd=require(SDL_AcquireGPUCommandBuffer(a.gpu),"Acquire");
            bool updated=false;
            if(trails)updated=draw_trails(a,cmd,out.get(),w,h,u,.080f,paused,half,effect,glow,life?&living:nullptr);
            else if(glow>0.){
                draw_formation(cmd,a.fresh,a.pipeline,u);
                if(life)living.overlay(cmd,a.fresh,u);
                draw_glow(a,cmd,a.fresh,out.get(),w,h,glow);
            }else{
                draw_formation(cmd,out.get(),a.pipeline,u);
                if(life)living.overlay(cmd,out.get(),u);
            }
            if(panel>=0)require(overlay.draw(a,cmd,out.get(),{10,5,57,62},trip::deck::Look{},panel,120,"",
                false,1,0,showMatrix?routed:nullptr,0,panel,true,showDna?&dnaRows:nullptr,"Choose two parents"),"Control Deck overlay");
            auto copy=SDL_BeginGPUCopyPass(cmd);
            SDL_GPUTextureRegion src{};src.texture=out.get();src.w=w;src.h=h;src.d=1;
            SDL_GPUTextureTransferInfo dst{};dst.transfer_buffer=buffer.get();dst.pixels_per_row=w;dst.rows_per_layer=h;
            SDL_DownloadFromGPUTexture(copy,&src,&dst);
            SDL_EndGPUCopyPass(copy);
            require(SDL_SubmitGPUCommandBuffer(cmd),"Submit");
            if(updated)a.history.submitted();
            require(SDL_WaitForGPUIdle(a.gpu),"Complete");
            auto mem=static_cast<const Uint8*>(require(SDL_MapGPUTransferBuffer(a.gpu,buffer.get(),false),"Map readback"));
            std::vector<Uint8> bytes(mem,mem+cfg.size);
            SDL_UnmapGPUTransferBuffer(a.gpu,buffer.get());
            return bytes;
        };
        auto count_delta=[](const auto& x,const auto& y,int threshold){
            unsigned n=0;
            for(size_t i=0;i<x.size();i++)if(std::abs(int(x[i])-int(y[i]))>threshold)n++;
            return n;
        };
        for(int scene=0;scene<trip::scenes;scene++){
            auto fixed=trip::timeline(0,scene);
            a.history.reset();
            auto original=frame(fixed,0,false),first=frame(fixed,0,true);
            auto retention=frame(fixed,1.8f,true),flat=frame(fixed,1.8f,false);
            auto paused=frame(fixed,3.f,true,true);
            a.history.reset();
            auto reset=frame(fixed,1.8f,true);
            unsigned delta=count_delta(retention,flat,2);
            unsigned firstDiff=count_delta(original,first,1),resetDiff=count_delta(flat,reset,1);
            std::cout<<"Scene "<<scene+1<<": "<<delta<<" changed bytes; initial="<<firstDiff
                <<"; reset="<<resetDiff<<"; pausedExact="<<(retention==paused)<<"\n";
            if(delta<=100||firstDiff||resetDiff||retention!=paused)return 1;
        }
        std::array<std::vector<Uint8>,trip::new_worlds> worlds{};
        for(int i=0;i<trip::new_worlds;i++){
            const auto s=trip::timeline(0,trip::scenes+i);
            auto plain=frame(s,.25f,false);
            worlds[i]=plain;
            auto moved=frame(s,2.1f,false);
            auto symmetric=frame(s,.25f,false,false,trip::Symmetry::quad);
            auto reactive=frame(s,.25f,false,false,trip::Symmetry::off,.4f,{.72f,.49f,.31f});
            a.history.reset();frame(s,.25f,true);auto feedback=frame(s,2.1f,true);
            require(count_delta(plain,moved,2)>100&&count_delta(plain,symmetric,2)>100&&
                    count_delta(plain,reactive,2)>100&&count_delta(moved,feedback,2)>100,
                    "New Worlds movement and controls change pixels");
            for(int prior=0;prior<i;prior++)require(count_delta(plain,worlds[prior],3)>500,"Distinct worlds");
        }
        auto blendWorlds=frame(trip::timeline(33,trip::worlds_auto),.25f,false);
        require(count_delta(blendWorlds,worlds[0],3)>500&&count_delta(blendWorlds,worlds[1],3)>500,
                "New Worlds transition");
        std::cout<<"Vulkan New Worlds: distinct effects, animation, trails, symmetry, audio and blend passed.\n";
        a.history.reset();
        auto now=trip::timeline(33),next=trip::timeline(36);
        auto blend=frame(now,0,true);
        auto blendPlain=frame(now,0,false);
        auto carry=frame(next,1.8f,true);
        auto carryPlain=frame(next,1.8f,false);
        if(count_delta(blend,blendPlain,1)||count_delta(carry,carryPlain,2)<=100)return 1;
        std::cout<<"Vulkan offscreen: 9/9 fixed scenes and automatic transition passed.\n";
        {
            auto world=trip::timeline(0,10);
            auto flat=frame(world,.4f,false);
            trip::syn::Matrix m;
            routed=&m;synthetic={1,0,0,0,0};
            require(frame(world,.4f,false)==flat,"Classic routing bypass");
            m.custom=true;
            for(auto& row:m.cells)row.fill(0);
            require(frame(world,.4f,false)==flat,"Zero routes leave pixels unchanged");
            for(int col=0;col<trip::syn::cols;col++){
                m.cells[0].fill(0);m.cells[0][col]=3;
                if(col==4){
                    a.history.reset();frame(world,.4f,true);auto longer=frame(world,2.55f,true);
                    synthetic={};a.history.reset();frame(world,.4f,true);auto normal=frame(world,2.55f,true);
                    require(count_delta(longer,normal,2)>60,"Trail mapping affects history");
                    synthetic={1,0,0,0,0};
                }else require(count_delta(flat,frame(world,.4f,false),2)>100,"Matrix target affects pixels");
            }
            synthetic={};require(frame(world,.4f,false)==flat,"Silence restores exact baseline");
            showMatrix=true;
            auto a0=frame(world,.4f,false,false,trip::Symmetry::off,.4f,{},0,0,1,0,0,0,0,-1,0,0);
            auto a1=frame(world,.4f,false,false,trip::Symmetry::off,.4f,{},0,0,1,0,0,0,0,-1,0,1);
            require(count_delta(a0,flat,2)>500&&count_delta(a0,a1,2)>20,"Rendered matrix cursor moves");
            routed=nullptr;showMatrix=false;a.history.reset();
            std::cout<<"Vulkan Synesthesia: six independent targets, silence, and matrix overlay passed.\n";
        }
        {
            const auto world=trip::timeline(0,trip::holo::observatory), classic=trip::timeline(0,4);
            auto neutral=frame(world,.3f,false), old=frame(classic,.3f,false);
            trip::holo::Orbit camera;
            cameraOverride=&camera;
            require(frame(world,.3f,false)==neutral,"Neutral camera is exact");
            camera.dragging=true;camera.move(171,31);
            auto orbited=frame(world,.3f,false);
            require(count_delta(neutral,orbited,3)>500,"3D orbit changes perspective");
            camera.dolly(3);auto closer=frame(world,.3f,false);
            require(count_delta(orbited,closer,3)>500,"3D dolly changes geometry scale");
            require(old==frame(classic,.3f,false),"Classic ignores 3D camera");
            camera={};require(frame(world,.3f,false)==neutral,"Camera reset is exact");
            cameraOverride=nullptr;
            std::cout<<"Vulkan Holographic Canvas: orbit, dolly, exact reset, and Classic isolation passed.\n";
        }
        auto sample=trip::timeline(0,1);
        auto off=frame(sample,.23f,false);
        std::array<std::vector<Uint8>,5> versions;
        versions[0]=off;
        for(int i=1;i<5;i++){
            versions[i]=frame(sample,.23f,false,false,trip::Symmetry(i));
            for(int other=0;other<i;other++)if(count_delta(versions[i],versions[other],2)<=100)return 1;
        }
        auto mirror_errors=[&](const auto& bytes,bool vertical){
            unsigned errors=0;
            for(unsigned y=0;y<h;y++)for(unsigned x=0;x<w;x++)for(unsigned c=0;c<3;c++){
                unsigned xx=vertical?x:w-1-x,yy=vertical?h-1-y:y;
                if(std::abs(int(bytes[4*(y*w+x)+c])-int(bytes[4*(yy*w+xx)+c]))>1)errors++;
            }
            return errors;
        };
        if(mirror_errors(versions[1],false)||mirror_errors(versions[2],false)||mirror_errors(versions[2],true))return 1;
        auto k=trip::timeline(0,5);
        a.history.reset();frame(k,0,true);auto shortTrail=frame(k,1.8f,true,false,trip::Symmetry::off,.1f);
        a.history.reset();frame(k,0,true);auto longTrail=frame(k,1.8f,true,false,trip::Symmetry::off,3.2f);
        unsigned retained=0,lost=0;
        for(size_t i=0;i<shortTrail.size();i++){
            int d=int(longTrail[i])-int(shortTrail[i]);if(d>2)retained++;if(d < -1)lost++;
        }
        if(retained<=100||lost)return 1;
        std::cout<<"Vulkan controls: 4 distinct symmetry modes; Double and Quad mirror checks exact to 1 level; long decay retains "<<retained<<" additional color bytes.\n";
        auto quiet=frame(sample,.42f,false);
        const trip::audio::Bands probes[]{{.8f,0,0},{0,.8f,0},{0,0,.8f}};
        for(auto levels:probes){
            auto reacted=frame(sample,.42f,false,false,trip::Symmetry::off,.4f,levels);
            if(count_delta(quiet,reacted,2)<=100)return 1;
        }
        if(quiet!=frame(sample,.42f,false,false,trip::Symmetry::off,.4f,{}))return 1;
        std::cout<<"Vulkan audio controls: bass, mid and treble each affect pixels; silence restores exact baseline.\n";
        for(int scene=0;scene<trip::scenes;scene++){
            auto sc=trip::timeline(0,scene);
            auto original=frame(sc,.81f,false);
            auto zoom=frame(sc,.81f,false,false,trip::Symmetry::off,.4f,{},0,0,1.5f);
            auto yaw=frame(sc,.81f,false,false,trip::Symmetry::off,.4f,{},0,0,1,.5f);
            auto deep=frame(sc,.81f,false,false,trip::Symmetry::off,.4f,{},0,0,1,0,1);
            auto glow=frame(sc,.81f,false,false,trip::Symmetry::off,.4f,{},0,.78f);
            if(count_delta(original,zoom,2)<=100||count_delta(original,yaw,2)<=100||
               count_delta(original,deep,2)<=100||count_delta(original,glow,0)<=20){
                std::cerr<<"Dimensions failed scene "<<scene+1<<"\n";return 1;
            }
            a.history.reset();
            auto combined=frame(sc,.81f,true,false,trip::Symmetry::spiral,1.6f,{.4f,.2f,.5f},3,.52f,1.3f,.4f,.5f);
            auto combined2=frame(sc,1.8f,true,false,trip::Symmetry::spiral,1.6f,{.4f,.2f,.5f},3,.52f,1.3f,.4f,.5f);
            auto freeze=frame(sc,4.0f,true,true,trip::Symmetry::spiral,1.6f,{.4f,.2f,.5f},3,.52f,1.3f,.4f,.5f);
            if(count_delta(combined,combined2,2)<=100||combined2!=freeze)return 1;
        }
        std::cout<<"Vulkan dimensions: zoom, rotation, layered depth and glow affect all nine scenes; combined audio, symmetry and trails freeze exactly.\n";
        std::array<std::vector<Uint8>,10> style;
        for(int i=0;i<int(style.size());i++){
            a.history.reset();
            for(int f=0;f<7;f++)style[i]=frame(k,.3f+f*.23f,true,false,trip::Symmetry::off,1.6f,{},i);
            for(int j=0;j<i;j++)if(count_delta(style[i],style[j],2)<=40){
                std::cerr<<"Indistinguishable feedback modes "<<i<<" and "<<j<<"\n";return 1;
            }
        }
        for(int scene=0;scene<trip::scenes;scene++){
            auto sc=trip::timeline(0,scene);
            auto base=frame(sc,.81f,false);
            auto hit=frame(sc,.81f,false,false,trip::Symmetry::off,.4f,{},0,0,1,0,0,.9f);
            if(count_delta(hit,base,2)<=50||base!=frame(sc,.81f,false))return 1;
        }
        std::cout<<"Vulkan resonance: ripples affect all nine scenes, and zero onset restores the baseline.\n";
        std::cout<<"Vulkan feedback: all ten styles produce distinct readbacks on the shared trail path.\n";
        auto orig=frame(sample,.7f,false);
        std::array<std::vector<Uint8>,6> palettes;
        palettes[0]=orig;
        for(int i=1;i<6;i++){
            palettes[i]=frame(sample,.7f,false,false,trip::Symmetry::off,.4f,{},0,0,1,0,0,0,i);
            for(int j=0;j<i;j++)if(count_delta(palettes[i],palettes[j],2)<=150)return 1;
        }
        auto other=frame(trip::timeline(0,7),.7f,false);
        auto mix=frame(sample,.7f,false,false,trip::Symmetry::off,.4f,{},0,0,1,0,0,0,0,7,.50f);
        if(count_delta(orig,mix,2)<=150||count_delta(other,mix,2)<=150)return 1;
        auto panel1=frame(sample,.7f,false,false,trip::Symmetry::off,.4f,{},0,0,1,0,0,0,0,-1,0,0);
        auto panel2=frame(sample,.7f,false,false,trip::Symmetry::off,.4f,{},0,0,1,0,0,0,0,-1,0,3);
        unsigned inside=0,outside=0;
        for(unsigned y=0;y<h;y++)for(unsigned x=0;x<w;x++)
          for(unsigned c=0;c<3;c++)if(orig[4*(y*w+x)+c]!=panel1[4*(y*w+x)+c]){
            if(x>=10&&x<67&&y>=5&&y<67)inside++;else outside++;
        }
        if(inside<=1000||outside||count_delta(panel1,panel2,2)<=20)return 1;
        std::cout<<"Vulkan deck: six distinct palettes, two-formation mix and scoped alpha-blended Control Deck with selection changes passed.\n";
        {
            auto world=trip::timeline(0,10);
            const auto flat=frame(world,.4f,false);
            trip::touch::Input fx;gesture=&fx;
            fx.click({.27f,.38f},true);
            require(frame(world,.4f,false)==flat,"Touch defaults off");
            fx.toggle();fx.click({.27f,.38f},true);
            fx.tick(.1f,false);fx.tick(.1f,false);
            const auto a=frame(world,.4f,false);
            require(count_delta(a,flat,2)>200,"Pointer ripple changes render");
            fx.tick(.1f,true);require(a==frame(world,.4f,false),"Pointer ripple freezes");
            fx.tick(.1f,false);require(a!=frame(world,.4f,false),"Pointer front moves");
            for(int i=0;i<13;i++)fx.tick(.1f,false);
            require(frame(world,.4f,false)==flat,"Expired ripple is exact baseline");
            gesture=nullptr;
            std::cout<<"Vulkan Touch Reality: local ring, animation, pause, and exact expiry passed.\n";
        }
        using trip::living::Style;
        constexpr unsigned gw=trip::living::width, gh=trip::living::height;
        require(living.prepare(a),"Living state and composite pipelines");
        SDL_GPUTransferBufferCreateInfo fieldInfo{};
        fieldInfo.usage=SDL_GPU_TRANSFERBUFFERUSAGE_DOWNLOAD;fieldInfo.size=gw*gh*8;
        std::unique_ptr<SDL_GPUTransferBuffer,decltype(release_buffer)> field(
            require(SDL_CreateGPUTransferBuffer(a.gpu,&fieldInfo),"Living state readback"),release_buffer);
        auto read_field=[&](Style style,unsigned seed,int frames,bool paused=false,float force=0,double dt=1./60,float brush=0){
            for(int i=0;i<frames;i++){
                auto cmd=require(SDL_AcquireGPUCommandBuffer(a.gpu),"Living acquire");
                living.tick(cmd,style,seed,dt,paused,force,brush);
                require(SDL_SubmitGPUCommandBuffer(cmd),"Living submit");
            }
            auto cmd=require(SDL_AcquireGPUCommandBuffer(a.gpu),"Living read acquire");
            auto copy=SDL_BeginGPUCopyPass(cmd);
            SDL_GPUTextureRegion from{};from.texture=living.state[living.current];from.w=gw;from.h=gh;from.d=1;
            SDL_GPUTextureTransferInfo to{};to.transfer_buffer=field.get();to.pixels_per_row=gw;to.rows_per_layer=gh;
            SDL_DownloadFromGPUTexture(copy,&from,&to);
            SDL_EndGPUCopyPass(copy);
            require(SDL_SubmitGPUCommandBuffer(cmd)&&SDL_WaitForGPUIdle(a.gpu),"Living read complete");
            const auto ptr=static_cast<const Uint16*>(require(SDL_MapGPUTransferBuffer(a.gpu,field.get(),false),"Map living state"));
            std::vector<Uint16> value(ptr,ptr+gw*gh*4);
            SDL_UnmapGPUTransferBuffer(a.gpu,field.get());
            return value;
        };
        auto half=[](Uint16 bits){
            unsigned exponent=(bits>>10)&31,mantissa=bits&1023;
            if(bits&32768||exponent==31)throw std::runtime_error("Invalid living concentration");
            return exponent?std::ldexp(1.f+float(mantissa)/1024,int(exponent)-15):std::ldexp(float(mantissa),-24);
        };
        constexpr unsigned seed=369;
        auto seed0=read_field(Style::coral,seed,1,true);
        auto cmd=require(SDL_AcquireGPUCommandBuffer(a.gpu),"Single living step");
        living.step(cmd,trip::living::recipes[1],seed);
        require(SDL_SubmitGPUCommandBuffer(cmd),"Single step submit");
        auto step0=read_field(Style::coral,seed,0);
        auto get=[&](int x,int y,int channel){
            return half(seed0[(unsigned((y+int(gh))%int(gh))*gw+unsigned((x+int(gw))%int(gw)))*4+channel]);
        };
        float error=0;
        for(int y=0;y<int(gh);y++)for(int x=0;x<int(gw);x++){
            float uv[2]{get(x,y,0),get(x,y,1)}, lap[2]{};
            for(int c=0;c<2;c++){
                for(int dy=-1;dy<=1;dy++)for(int dx=-1;dx<=1;dx++)
                    lap[c]+=(dx==0&&dy==0?-1.f:dx!=0&&dy!=0?.05f:.20f)*get(x+dx,y+dy,c);
            }
            float reaction=uv[0]*uv[1]*uv[1];
            float exp[2]{uv[0]+lap[0]-reaction+.0545f*(1-uv[0]),uv[1]+.5f*lap[1]+reaction-.1165f*uv[1]};
            for(unsigned c=0;c<2;c++)
                error=std::max(error,std::abs(std::clamp(exp[c],0.f,1.f)-half(step0[(unsigned(y)*gw+x)*4+c])));
        }
        if(error>.001f){std::cerr<<"Living scalar mismatch: "<<error<<"\n";return 1;}
        std::array<std::vector<Uint16>,3> patterns;
        for(unsigned i=0;i<patterns.size();i++){
            living.reset();
            auto style=Style(i+1);
            patterns[i]=read_field(style,seed,30);
            if(patterns[i]==seed0||patterns[i]!=read_field(style,seed,3,true))return 1;
            unsigned active=0;
            for(size_t j=1;j<patterns[i].size();j+=4){
                auto v=half(patterns[i][j]);if(v>1)return 1;
                if(v>.035f)active++;
            }
            if(active<200||active>gw*gh/2){std::cerr<<"Living shape coverage "<<active<<"\n";return 1;}
            for(unsigned j=0;j<i;j++)if(patterns[j]==patterns[i])return 1;
        }
        living.reset();
        if(read_field(Style::maze,seed,30)!=patterns[2])return 1;
        living.reset();
        if(read_field(Style::maze,seed+1,1,true)==seed0)return 1;
        read_field(Style::maze,seed+1,30);
        auto lifeFrame=frame(sample,.7f,false,false,trip::Symmetry::off,.4f,{},0,0,1,0,0,0,0,-1,0,-1,true);
        if(count_delta(orig,lifeFrame,2)<=300||orig!=frame(sample,.7f,false))return 1;
        a.history.reset();
        auto withLife=frame(sample,.7f,true,false,trip::Symmetry::spiral,.4f,{},3,.52f,1.3f,.4f,.5f,0,2,7,.5f,0,true);
        if(withLife!=frame(sample,2.f,true,true,trip::Symmetry::spiral,.4f,{},3,.52f,1.3f,.4f,.5f,0,2,7,.5f,0,true))return 1;
        std::cout<<"Vulkan Living Geometry: scalar step max error "<<error
                 <<"; three growing fields, pause, reseed, repeat, and combined composite passed.\n";
        // Independent host reference for the first backtrace, including wrapped bilinear sampling.
        living.reset();
        auto dyeStart=read_field(Style::dye_flow,seed,1,true);
        auto dyeNext=read_field(Style::dye_flow,seed,1);
        auto hs=uint32_t(seed);
        hs^=hs>>16;hs*=0x7feb352dU;hs^=hs>>15;hs*=0x846ca68bU;hs^=hs>>16;
        const double phase=6.283185307*(1./7200+(hs&65535)/65535.);
        struct XY { double x,y; };
        auto source=[&](double side){
            return XY{.68*side*.255+.062*std::cos(2*phase+side*1.9),
                .34*std::sin(phase+side)+.062*std::sin(2*phase+side*1.9)};
        };
        const auto sa=source(-1),sb=source(1);
        auto square=[](double v){return v*v;};
        auto at=[&](int x,int y,int c){
            x=(x+int(gw))%int(gw);y=(y+int(gh))%int(gh);
            return double(half(dyeStart[(unsigned(y)*gw+unsigned(x))*4+c]));
        };
        double maxErr=0;
        for(unsigned y=0;y<gh;y++)for(unsigned x=0;x<gw;x++){
            double u=(x+.5)/gw,v=(y+.5)/gh;
            double ax=u-.5-sa.x,ay=v-.5-sa.y,bx=u-.5-sb.x,by=v-.5-sb.y;
            double da=square(ax)+square(ay),db=square(bx)+square(by);
            double vx=-.35*ay/(.07+da)+.38*by/(.07+db)+.24*std::sin(12.56637*(v-.5)+4*phase);
            double vy=.35*ax/(.07+da)-.38*bx/(.07+db)+.24*std::cos(12.56637*(u-.5)-3*phase);
            double px=(u-.0034*vx)*gw-.5,py=(v-.0034*vy)*gh-.5;
            int ix=int(std::floor(px)),iy=int(std::floor(py));
            double dx=px-ix,dy=py-iy;
            for(int c=0;c<2;c++){
                double dye=std::lerp(std::lerp(at(ix,iy,c),at(ix+1,iy,c),dx),
                    std::lerp(at(ix,iy+1,c),at(ix+1,iy+1,c),dx),dy);
                auto expect=std::clamp(std::max(0.,dye-.00014)*.992+.115*std::exp(-1220*(c==0?da:db)),0.,1.);
                maxErr=std::max(maxErr,std::abs(expect-half(dyeNext[(y*gw+x)*4+c])));
            }
        }
        require(maxErr<.002,"Dye scalar backtrace mismatch");
        auto dye30=read_field(Style::dye_flow,seed,30);
        unsigned changed=0;
        for(size_t i=0;i<dye30.size();i+=4){
            require(half(dye30[i])<=1&&half(dye30[i+1])<=1,"Finite bounded dye");
            if(std::abs(half(dye30[i])-half(dyeStart[i]))>.02f||
               std::abs(half(dye30[i+1])-half(dyeStart[i+1]))>.02f)changed++;
        }
        require(changed>200&&dye30==read_field(Style::dye_flow,seed,3,true,1),"Dye evolves and freezes");
        living.reset();
        require(dye30==read_field(Style::dye_flow,seed,31),"Dye deterministic replay");
        living.reset();
        auto dyeDriven=read_field(Style::dye_flow,seed,31,false,1);
        require(dyeDriven!=dye30,"Force changes dye state");
        auto dyeReseeded=read_field(Style::coral,seed,1,true);
        require(dyeReseeded==seed0,"Dye and Gray-Scott state cannot contaminate each other");
        require(read_field(Style::dye_flow,seed,1,true)==dyeStart,"Switching restores deterministic initial dye");
        living.reset();
        require(read_field(Style::dye_flow,seed+1,1,true)!=dyeStart,"K reseed variant");
        read_field(Style::dye_flow,seed+1,31);
        auto dyePixels=frame(sample,.7f,false,false,trip::Symmetry::off,.4f,{},0,0,1,0,0,0,0,-1,0,-1,true);
        require(count_delta(orig,dyePixels,2)>200,"Dye composited output");
        a.history.reset();
        auto dyeTrails=frame(sample,.7f,true,false,trip::Symmetry::spiral,.4f,{},3,.52f,1.3f,.4f,.5f,0,2,7,.5f,0,true);
        require(dyeTrails==frame(sample,1.8f,true,true,trip::Symmetry::spiral,.4f,{},3,.52f,1.3f,.4f,.5f,0,2,7,.5f,0,true),
                "Dye and feedback freeze together");
        std::cout<<"Vulkan Dye Flow: scalar step max error "<<maxErr<<"; "<<changed
            <<" changed dye cells; force, pause, replay, reseed, style switch and composite passed.\n";
        {
            // Play a real shader step forward, reverse back to the same time, and
            // prove the independently clocked GPU dye still evolves.
            trip::weaver::Clocks c;
            double time=.50;
            const auto world=trip::timeline(0,9);
            auto startPixels=frame(world,float(time),false);
            time+=c.slice(.1,false).scene;
            require(count_delta(startPixels,frame(world,float(time),false),2)>100,"Forward procedural step");
            c.step_scene(1);
            living.reset();
            auto first=read_field(Style::dye_flow,seed,1,true);
            auto reverse=c.slice(.1,false);
            time+=reverse.scene;
            auto continued=read_field(Style::dye_flow,seed,12,false,0,reverse.living);
            require(startPixels==frame(world,float(time),false)&&first!=continued,"Reverse pixels while dye continues");
            c.step_living(1);
            auto hold=c.slice(.05,false);
            time+=hold.scene;
            require(startPixels!=frame(world,float(time),false)&&
                continued==read_field(Style::dye_flow,seed,3,c.living_held(),0,hold.living),"Hold dye while the scene changes");
            c.step_scene(1);c.step_living(1);
            auto sceneHold=c.slice(.1,false);
            require(sceneHold.scene==0&&continued!=read_field(Style::dye_flow,seed,3,false,0,sceneHold.living),"Hold scene while dye restarts its motion");
            std::cout<<"Vulkan Timeweaver: exact reverse retrace, live dye during reverse, independent holds passed.\n";
        }
        {
            living.reset();
            auto plain=read_field(Style::dye_flow,seed,3);
            living.reset();
            const auto packed=trip::touch::pack({.22f,.33f});
            auto stirred=read_field(Style::dye_flow,seed,3,false,0,1./60,packed);
            unsigned near=0,far=0;
            for(unsigned y=0;y<gh;y++)for(unsigned x=0;x<gw;x++){
                auto i=(y*gw+x)*4;
                if(std::abs(half(stirred[i])-half(plain[i]))<.005&&
                   std::abs(half(stirred[i+1])-half(plain[i+1]))<.005)continue;
                if(std::hypot((x+.5)/gw-.22,(y+.5)/gh-.33)<.26)near++;
                else far++;
            }
            require(near>200&&far==0,"Dye brush is localized and changes stored state");
            require(stirred==read_field(Style::dye_flow,seed,3,true,0,1./60,packed),"Held dye ignores the brush");
            require(stirred!=read_field(Style::dye_flow,seed,5),"Dye continues when pointer releases");
            living.reset();
            require(plain==read_field(Style::dye_flow,seed,3),"Touch off leaves baseline dye exact");
            std::cout<<"Vulkan Touch Reality brush: "<<near<<" local changes, no distant changes, held layer and exact no-brush replay passed.\n";
        }
        showDna=true;
        auto dnaPanelA=frame(sample,.7f,false,false,trip::Symmetry::off,.4f,{},0,0,1,0,0,0,0,-1,0,0);
        auto dnaPanelB=frame(sample,.7f,false,false,trip::Symmetry::off,.4f,{},0,0,1,0,0,0,0,-1,0,3);
        require(count_delta(orig,dnaPanelA,2)>400&&count_delta(dnaPanelA,dnaPanelB,2)>20,"Visual DNA panel selects rows");
        showDna=false;
        trip::deck::Look stateA{},stateB{};
        stateA.hue=1;stateB.hue=4;
        trip::canvas::Evolution ev;
        ev.source=stateA;ev.target=stateB;ev.morphing=true;
        auto shown=[&]{
            auto v=ev.appearance(stateB,.7);
            // Integration of the evolved hue in the real formation pipeline is exercised below.
            trip::Uniforms u{{float(w),float(h)},.7f,1.f,1,1,0,.8f,v.hue,1.f,0,0};
            auto cmd=require(SDL_AcquireGPUCommandBuffer(a.gpu),"Canvas acquire");
            draw_formation(cmd,out.get(),a.pipeline,u);
            auto copy=SDL_BeginGPUCopyPass(cmd);
            SDL_GPUTextureRegion src{};src.texture=out.get();src.w=w;src.h=h;src.d=1;
            SDL_GPUTextureTransferInfo dst{};dst.transfer_buffer=buffer.get();dst.pixels_per_row=w;dst.rows_per_layer=h;
            SDL_DownloadFromGPUTexture(copy,&src,&dst);SDL_EndGPUCopyPass(copy);
            require(SDL_SubmitGPUCommandBuffer(cmd)&&SDL_WaitForGPUIdle(a.gpu),"Canvas readback");
            auto ptr=static_cast<const Uint8*>(require(SDL_MapGPUTransferBuffer(a.gpu,buffer.get(),false),"Canvas bytes"));
            std::vector<Uint8> b(ptr,ptr+cfg.size);SDL_UnmapGPUTransferBuffer(a.gpu,buffer.get());return b;
        };
        ev.age=0;auto start=shown();
        ev.age=trip::canvas::glideSeconds*.5;auto middle=shown();
        ev.age=trip::canvas::glideSeconds;auto end=shown();
        if(count_delta(start,middle,2)<=200||count_delta(middle,end,2)<=200)return 1;
        std::cout<<"Vulkan Infinite Canvas: transition start, midpoint and end give distinct readbacks.\n";
        if(argc==2){
            const auto root=std::filesystem::u8path(argv[1]);
            const auto p=root/"visual-preset.phitrip";
            require(std::filesystem::is_directory(root)&&!std::filesystem::exists(p),"Fresh isolated preset file required");
            trip::deck::Look x,y;
            x.scene=7;x.palette=3;x.mix=0;x.zoom=3;
            require(save_preset(x,p)&&load_preset(y,p)&&y==x,"Preset round trip");
            x.palette=5;
            require(save_preset(x,p)&&load_preset(y,p)&&y==x,"Preset replace round trip");
            auto u=p.u8string();const char* raw_path=reinterpret_cast<const char*>(u.c_str());
            require(SDL_SaveFile(raw_path,"bad",3)&&!load_preset(y,p)&&y==x,"Malformed preset leaves look unchanged");
            require(save_preset(x,p),"Legacy preset fixture");
            using trip::canvas::Favorite;
            Favorite f{x,trip::living::Style::maze,64321}, loaded;
            require(load_favorite(loaded,0,p)&&loaded.look==x&&loaded.layer==Style::off,"Legacy fallback");
            require(save_favorite(f,0,p)&&load_favorite(loaded,0,p)&&loaded==f,"Slot 1 round trip");
            auto f9=f;f9.look.scene=2;f9.layer=Style::dye_flow;
            require(save_favorite(f9,8,p)&&load_favorite(loaded,8,p)&&loaded==f9,"Slot 9 round trip");
            require(load_favorite(loaded,0,p)&&loaded==f,"Slot 1 unaffected");
            require(!load_favorite(loaded,3,p)&&loaded==f&&!save_favorite(f,9,p),"Missing and invalid slot");
            // Fill one extra slot so no-replace publication must skip it.
            require(save_favorite(f9,1,p),"DNA collision fixture");
            trip::dna::Record cross{{f,f9,0,8,12345u},4};
            auto kidSlot=save_dna(cross,p);
            require(kidSlot&&*kidSlot==2&&load_favorite(loaded,2,p)&&loaded==trip::dna::child(cross),"DNA no-replace save and reload");
            require(load_favorite(loaded,0,p)&&loaded==f&&load_favorite(loaded,1,p)&&loaded==f9&&load_favorite(loaded,8,p)&&loaded==f9,
                "DNA save preserves both parents and occupied slots");
            trip::dna::Record custody;
            require(read_recipe(canvas_path(2,p),[&](auto s){return trip::dna::decode(s,custody);})&&custody==cross,
                "DNA lineage is saved with the child");
            for(unsigned slot=3;slot<8;slot++)require(save_favorite(f9,slot,p),"Full slots fixture");
            require(!save_dna(cross,p)&&load_favorite(loaded,2,p)&&loaded==trip::dna::child(cross),"Full slots never overwrite a child");
            std::cout<<"Visual DNA storage: occupied slots protected, full refusal, lineage and cold reload passed.\n";
            loaded=f;
            auto corrupted=canvas_path(0,p).u8string();
            require(SDL_SaveFile(reinterpret_cast<const char*>(corrupted.c_str()),"invalid",7)&&
                    !load_favorite(loaded,0,p)&&loaded==f,"Malformed slot refuses legacy fallback");
            require(load_preset(y,p)&&y==x,"Legacy still intact");
            std::cout<<"Infinite Canvas storage: slots 1/9 round trip, legacy preserved, missing and malformed refuse.\n";
            std::cout<<"Preset isolated storage: initial save/load, replacement and malformed refusal passed.\n";
        }
        return 0;
    }catch(const std::exception& ex){std::cerr<<ex.what()<<"\n";return 1;}
}

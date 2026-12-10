// Readback is confined to this no-window test executable, never the visualizer.
#define PHITRIP_GPU_PROOF
#include "../src/main.cpp"
#include <vector>
#include <cstdlib>
int main(int argc,char** argv){
    try{
        App a;
        require(SDL_Init(SDL_INIT_VIDEO),"SDL init");
        a.gpu=require(SDL_CreateGPUDevice(SDL_GPU_SHADERFORMAT_SPIRV,false,"vulkan"),"Create Vulkan device");
        a.format=SDL_GPU_TEXTUREFORMAT_R8G8B8A8_UNORM;
        a.pipeline=create_pipeline(a);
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
        auto frame=[&](trip::Scene scene,float time,bool trails,bool paused=false,trip::Symmetry sym=trip::Symmetry::off,float half=.4f,trip::audio::Bands bands={},
                       int effect=0,float glow=0,float zoom=1,float angle=0,float depth=0,float pulse=0,int palette=0,int mix=-1,float amount=0,int panel=-1){
            trip::Uniforms u{{float(w),float(h)},time,1,float(scene.a),float(scene.b),scene.blend,.8f,0,1,float(sym),0};
            u.audio_bass=bands.bass;u.audio_mid=bands.mid;u.audio_high=bands.high;
            u.zoom=zoom;u.angle=angle;u.depth=depth;u.audio_pulse=pulse;
            u.palette_style=float(palette);u.mix_scene=float(mix);u.mix_amount=amount;
            auto cmd=require(SDL_AcquireGPUCommandBuffer(a.gpu),"Acquire");
            bool updated=false;
            if(trails)updated=draw_trails(a,cmd,out.get(),w,h,u,.080f,paused,half,effect,glow);
            else if(glow>0.){
                draw_formation(cmd,a.fresh,a.pipeline,u);
                draw_glow(a,cmd,a.fresh,out.get(),w,h,glow);
            }else draw_formation(cmd,out.get(),a.pipeline,u);
            if(panel>=0)require(overlay.draw(a,cmd,out.get(),{10,5,57,62},trip::deck::Look{},panel,120,""),"Control Deck overlay");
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
        a.history.reset();
        auto now=trip::timeline(33),next=trip::timeline(36);
        auto blend=frame(now,0,true);
        auto blendPlain=frame(now,0,false);
        auto carry=frame(next,1.8f,true);
        auto carryPlain=frame(next,1.8f,false);
        if(count_delta(blend,blendPlain,1)||count_delta(carry,carryPlain,2)<=100)return 1;
        std::cout<<"Vulkan offscreen: 9/9 fixed scenes and automatic transition passed.\n";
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
        if(argc==2){
            const auto root=std::filesystem::u8path(argv[1]);
            const auto p=root/"visual-preset.phitrip";
            require(std::filesystem::is_directory(root)&&!std::filesystem::exists(p),"Fresh isolated preset file required");
            trip::deck::Look x,y;
            x.scene=7;x.palette=3;x.mix=0;x.zoom=3;
            require(save_preset(x,p)&&load_preset(y,p)&&y==x,"Preset round trip");
            x.palette=5;
            require(save_preset(x,p)&&load_preset(y,p)&&y==x,"Preset replace round trip");
            auto u=p.u8string();const char* f=reinterpret_cast<const char*>(u.c_str());
            require(SDL_SaveFile(f,"bad",3)&&!load_preset(y,p)&&y==x,"Malformed preset leaves look unchanged");
            std::cout<<"Preset isolated storage: initial save/load, replacement and malformed refusal passed.\n";
        }
        return 0;
    }catch(const std::exception& ex){std::cerr<<ex.what()<<"\n";return 1;}
}

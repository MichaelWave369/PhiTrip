#include <SDL3/SDL.h>
#ifndef PHITRIP_GPU_PROOF
#include <SDL3/SDL_main.h>
#endif
#include "core.hpp"
#include "synesthesia.hpp"
#include "dna.hpp"
#include "timeweaver.hpp"
#include "touch.hpp"
#include "holographic.hpp"
#include "performance.hpp"
#include "clip.hpp"
#include "mp4.hpp"
#include <chrono>
#include <future>
#include "deck.hpp"
#include "canvas.hpp"
#include "display_route.hpp"
#include "living.hpp"
#include <cstring>
#include <filesystem>
#include <fstream>
#include <random>
#include "audio_capture.hpp"
#include "trip_vert.hpp"
#include "trip_frag.hpp"
#include "trip_trails.hpp"
#include <array>
#include <iostream>
#include <stdexcept>
#include <string>
#include <memory>

namespace {
void require(bool ok, const char* what) {
    if (!ok) throw std::runtime_error(std::string(what)+": "+SDL_GetError());
}
template<class T> T* require(T* p,const char* what){require(p!=nullptr,what);return p;}
struct App {
    SDL_Window* window{};
    SDL_GPUDevice* gpu{};
    SDL_GPUGraphicsPipeline* pipeline{};
    SDL_GPUTextureFormat format{};
    SDL_GPUGraphicsPipeline* feedback{};
    SDL_GPUSampler* sampler{};
    SDL_GPUTexture* fresh{};
    std::array<SDL_GPUTexture*,2> trail{};
    trip::TrailExtent extent{};
    trip::TrailHistory history{};
    bool claimed=false;
    void drop_trails(){
        if(fresh)SDL_ReleaseGPUTexture(gpu,fresh);
        fresh=nullptr;
        for(auto& t:trail){if(t)SDL_ReleaseGPUTexture(gpu,t);t=nullptr;}
        extent={};history.reset();
    }
    ~App(){
        if(gpu) {
            SDL_WaitForGPUIdle(gpu);
            drop_trails();
            if(sampler)SDL_ReleaseGPUSampler(gpu,sampler);
            if(feedback)SDL_ReleaseGPUGraphicsPipeline(gpu,feedback);
            if(pipeline)SDL_ReleaseGPUGraphicsPipeline(gpu,pipeline);
            if(claimed)SDL_ReleaseWindowFromGPUDevice(gpu,window);
            SDL_DestroyGPUDevice(gpu);
        }
        if(window)SDL_DestroyWindow(window);
        SDL_Quit();
    }
};
SDL_GPUShader* shader(SDL_GPUDevice* gpu, const Uint8* bytes, size_t size, SDL_GPUShaderStage stage,Uint32 samplers=0) {
    require(size>=20 && size%4==0,"Invalid shader length");
    SDL_GPUShaderCreateInfo info{};
    info.code_size=size;info.code=bytes;
    info.entrypoint="main";info.format=SDL_GPU_SHADERFORMAT_SPIRV;info.stage=stage;
    info.num_samplers=samplers;
    info.num_uniform_buffers=stage==SDL_GPU_SHADERSTAGE_FRAGMENT?1:0;
    return require(SDL_CreateGPUShader(gpu,&info),"Create shader");
}
SDL_GPUGraphicsPipeline* create_pipeline(App& app,bool feedback=false,bool alpha=false,
                                          SDL_GPUTextureFormat overrideFormat=SDL_GPU_TEXTUREFORMAT_INVALID) {
    auto deleter=[&](SDL_GPUShader* s){SDL_ReleaseGPUShader(app.gpu,s);};
    std::unique_ptr<SDL_GPUShader,decltype(deleter)> vs(shader(app.gpu,trip_vert,sizeof trip_vert,SDL_GPU_SHADERSTAGE_VERTEX),deleter);
    std::unique_ptr<SDL_GPUShader,decltype(deleter)> fs(shader(app.gpu,feedback?trip_trails:trip_frag,feedback?sizeof trip_trails:sizeof trip_frag,SDL_GPU_SHADERSTAGE_FRAGMENT,feedback?2:0),deleter);
    SDL_GPUColorTargetDescription target{};
    target.format=overrideFormat==SDL_GPU_TEXTUREFORMAT_INVALID?app.format:overrideFormat;
    if(alpha){
        auto& b=target.blend_state;
        b.enable_blend=true;
        b.src_color_blendfactor=SDL_GPU_BLENDFACTOR_SRC_ALPHA;
        b.dst_color_blendfactor=SDL_GPU_BLENDFACTOR_ONE_MINUS_SRC_ALPHA;
        b.color_blend_op=SDL_GPU_BLENDOP_ADD;
        b.src_alpha_blendfactor=SDL_GPU_BLENDFACTOR_ONE;
        b.dst_alpha_blendfactor=SDL_GPU_BLENDFACTOR_ONE_MINUS_SRC_ALPHA;
        b.alpha_blend_op=SDL_GPU_BLENDOP_ADD;
    }
    SDL_GPUGraphicsPipelineCreateInfo info{};
    info.vertex_shader=vs.get();info.fragment_shader=fs.get();
    info.primitive_type=SDL_GPU_PRIMITIVETYPE_TRIANGLELIST;
    info.rasterizer_state.fill_mode=SDL_GPU_FILLMODE_FILL;
    info.rasterizer_state.cull_mode=SDL_GPU_CULLMODE_NONE;
    info.multisample_state.sample_count=SDL_GPU_SAMPLECOUNT_1;
    info.target_info.color_target_descriptions=&target;
    info.target_info.num_color_targets=1;
    return require(SDL_CreateGPUGraphicsPipeline(app.gpu,&info),"Create graphics pipeline");
}
bool prepare_trails(App& a,Uint32 w,Uint32 h){
    auto e=trip::trail_extent(w,h);
    if(!e.w||!e.h)return false;
    if(a.fresh&&a.extent.w==e.w&&a.extent.h==e.h)return true;
    a.drop_trails();
    SDL_GPUTextureCreateInfo spec{};
    spec.type=SDL_GPU_TEXTURETYPE_2D;
    spec.format=a.format;
    spec.usage=SDL_GPU_TEXTUREUSAGE_COLOR_TARGET|SDL_GPU_TEXTUREUSAGE_SAMPLER;
    if(!SDL_GPUTextureSupportsFormat(a.gpu,spec.format,spec.type,spec.usage))return false;
    if(!a.feedback)a.feedback=create_pipeline(a,true);
    if(!a.sampler){
        SDL_GPUSamplerCreateInfo si{};
        si.min_filter=si.mag_filter=SDL_GPU_FILTER_LINEAR;
        si.mipmap_mode=SDL_GPU_SAMPLERMIPMAPMODE_NEAREST;
        si.address_mode_u=si.address_mode_v=si.address_mode_w=SDL_GPU_SAMPLERADDRESSMODE_CLAMP_TO_EDGE;
        a.sampler=SDL_CreateGPUSampler(a.gpu,&si);
        if(!a.sampler)return false;
    }
    spec.width=e.w;spec.height=e.h;spec.layer_count_or_depth=1;spec.num_levels=1;
    spec.sample_count=SDL_GPU_SAMPLECOUNT_1;
    a.fresh=SDL_CreateGPUTexture(a.gpu,&spec);
    for(auto& t:a.trail)t=SDL_CreateGPUTexture(a.gpu,&spec);
    if(!a.fresh||!a.trail[0]||!a.trail[1]){a.drop_trails();return false;}
    a.extent=e;return true;
}
SDL_GPURenderPass* target_pass(SDL_GPUCommandBuffer* cmd,SDL_GPUTexture* dest){
    SDL_GPUColorTargetInfo t{};
    t.texture=dest;t.load_op=SDL_GPU_LOADOP_DONT_CARE;t.store_op=SDL_GPU_STOREOP_STORE;
    return SDL_BeginGPURenderPass(cmd,&t,1,nullptr);
}
void draw_formation(SDL_GPUCommandBuffer* cmd,SDL_GPUTexture* dest,SDL_GPUGraphicsPipeline* pipe,const trip::Uniforms& u){
    auto pass=target_pass(cmd,dest);
    SDL_BindGPUGraphicsPipeline(pass,pipe);
    SDL_PushGPUFragmentUniformData(cmd,0,&u,sizeof u);
    SDL_DrawGPUPrimitives(pass,3,1,0,0);
    SDL_EndGPURenderPass(pass);
}
void draw_glow(App& a,SDL_GPUCommandBuffer* cmd,SDL_GPUTexture* source,SDL_GPUTexture* dest,
               Uint32 w,Uint32 h,float glow){
    alignas(16) float params[8]{float(w),float(h),0,0,.4f,0,0,glow};
    auto pass=target_pass(cmd,dest);
    SDL_BindGPUGraphicsPipeline(pass,a.feedback);
    SDL_GPUTextureSamplerBinding bindings[]{{source,a.sampler},{source,a.sampler}};
    SDL_BindGPUFragmentSamplers(pass,0,bindings,2);
    SDL_PushGPUFragmentUniformData(cmd,0,params,sizeof params);
    SDL_DrawGPUPrimitives(pass,3,1,0,0);
    SDL_EndGPURenderPass(pass);
}
#include "living_gpu.hpp"
bool draw_trails(App& a,SDL_GPUCommandBuffer* cmd,SDL_GPUTexture* image,Uint32 w,Uint32 h,
                 trip::Uniforms u,float dt,bool paused,float halfLife=trip::trail_halves[trip::default_trail_length],int effect=0,float glow=0,LivingGpu* living=nullptr){
    SDL_GPUTexture* result=a.trail[a.history.index];
    bool update=!paused||!a.history.valid;
    if(update){
        u.resolution[0]=float(a.extent.w);u.resolution[1]=float(a.extent.h);
        draw_formation(cmd,a.fresh,a.pipeline,u);
        if(living)living->overlay(cmd,a.fresh,u);
        result=a.trail[a.history.next()];
        alignas(16) float params[8]{float(a.extent.w),float(a.extent.h),std::clamp(dt,.001f,.1f),a.history.valid?1.f:0.f,halfLife,u.audio_mid,float(effect),0.f};
        auto pass=target_pass(cmd,result);
        SDL_BindGPUGraphicsPipeline(pass,a.feedback);
        SDL_GPUTextureSamplerBinding bindings[]{{a.fresh,a.sampler},{a.history.valid?a.trail[a.history.index]:a.fresh,a.sampler}};
        SDL_BindGPUFragmentSamplers(pass,0,bindings,2);
        SDL_PushGPUFragmentUniformData(cmd,0,params,sizeof params);
        SDL_DrawGPUPrimitives(pass,3,1,0,0);
        SDL_EndGPURenderPass(pass);
    }
    if(glow>0.f){draw_glow(a,cmd,result,image,w,h,glow);return update;}
    SDL_GPUBlitInfo blit{};
    blit.source.texture=result;blit.source.w=a.extent.w;blit.source.h=a.extent.h;
    blit.destination.texture=image;blit.destination.w=w;blit.destination.h=h;
    blit.load_op=SDL_GPU_LOADOP_DONT_CARE;blit.filter=SDL_GPU_FILTER_LINEAR;
    SDL_BlitGPUTexture(cmd,&blit);
    return update;
}
#include "deck_ui.hpp"
constexpr const char* help="PhiTrip 0.17 | Ctrl+Shift+F12 MP4 | Shift+F12 AVI clip | F12 clean screenshot | F4 then 4 Prism Observatory | F10 touch | F8 scene time, F9 living time | F7 Visual DNA | F5 matrix, F6 audio mode | F4 formation bank | F2 MIDI input, F3 move display | E evolve, J pace, U favorite slot, Y undo evolution | L living layer, K reseed | Tab Control Deck, C palette, M mix, P save preset, O load, X randomize | 1-9 scene (New Worlds: 1-4), 0 bank auto, Space pause, +/- speed, Q quality, H hue, T trails, [/] trail length, S symmetry, A system audio, B sensitivity, N beat ripples, V feedback, G glow, Z zoom, R rotation, D depth, F fullscreen, Esc quit. CLI: --fullscreen --fps 15..240 --scene 1..13 --trails --frames N /s /c";
int run(const trip::Options& opts) {
    App app;
    require(SDL_Init(SDL_INIT_VIDEO),"SDL init");
    if(opts.mode==trip::Mode::config){
        SDL_ShowSimpleMessageBox(SDL_MESSAGEBOX_INFORMATION,"PhiTrip",help,nullptr);return 0;
    }
    if(opts.mode==trip::Mode::preview){
        // Windows control-panel embedded preview is not implemented in R0.1.
        return 0;
    }
    app.window=require(SDL_CreateWindow("PhiTrip | First Immersion",1280,720,SDL_WINDOW_RESIZABLE|SDL_WINDOW_HIGH_PIXEL_DENSITY),"Create window");
    const bool saver=opts.mode==trip::Mode::saver;
    if(opts.fullscreen)require(SDL_SetWindowFullscreen(app.window,true),"Fullscreen");
    if(saver)SDL_HideCursor();
    app.gpu=require(SDL_CreateGPUDevice(SDL_GPU_SHADERFORMAT_SPIRV,false,"vulkan"),"Create Vulkan GPU device");
    SDL_Log("GPU driver: %s",SDL_GetGPUDeviceDriver(app.gpu));
    require(SDL_ClaimWindowForGPUDevice(app.gpu,app.window),"Claim window");
    app.claimed=true;
    require(SDL_SetGPUSwapchainParameters(app.gpu,app.window,SDL_GPU_SWAPCHAINCOMPOSITION_SDR,SDL_GPU_PRESENTMODE_VSYNC),"Set vsync");
    app.format=SDL_GetGPUSwapchainTextureFormat(app.gpu,app.window);
    app.pipeline=create_pipeline(app);
    bool running=true,paused=false,deckOpen=false,stillRequested=false;
    std::string stillStatus,clipStatus;
    std::optional<trip::clip::Writer> clip;
    std::future<trip::mp4::Result> mp4Job;
    bool exportMp4=false;
    trip::clip::Clock clipClock;
    std::unique_ptr<trip::performance::Still> clipRead;
    auto releaseClipCanvas=[&](SDL_GPUTexture* p){SDL_ReleaseGPUTexture(app.gpu,p);};
    std::unique_ptr<SDL_GPUTexture,decltype(releaseClipCanvas)> clipCanvas(nullptr,releaseClipCanvas);
    Uint32 clipW=0,clipH=0;
    DeckGpu deckGpu;
    LivingGpu living;
    auto livingCleanup=[&](LivingGpu* p){SDL_WaitForGPUIdle(app.gpu);p->release(app.gpu);};
    std::unique_ptr<LivingGpu,decltype(livingCleanup)> livingOwner(&living,livingCleanup);
    auto livingStyle=trip::living::Style::off;
    unsigned livingSeed=369,favoriteSlot=0;
    trip::canvas::Evolution evolution;
    trip::immersion::MidiInput midi;
    auto deckCleanup=[&](DeckGpu* d){SDL_WaitForGPUIdle(app.gpu);d->release(app.gpu);};
    std::unique_ptr<DeckGpu,decltype(deckCleanup)> deckOwner(&deckGpu,deckCleanup);
    trip::deck::Look look;
    look.scene=opts.scene;look.trails=opts.trails;
    auto& [chosen,symmetry,trails,effect,lengthStep,speedStep,glow,zoom,rotation,depth,
           palette,hue,mix,mixAmount,sensitivity,beatRipples]=look;
    trip::syn::Matrix matrix;
    trip::syn::Envelope envelope;
    bool matrixOpen=false;
    int matrixRow=0,matrixCol=0;
    trip::weaver::Clocks clocks;
    trip::touch::Input touch;
    trip::holo::Orbit orbit;
    bool dnaOpen=false;
    int dnaRow=0;
    unsigned parentA=0,parentB=1,childIndex=0;
    std::optional<trip::dna::Family> family;
    std::optional<trip::canvas::Favorite> beforePreview;
    trip::canvas::Evolution beforeEvolution;
    std::string dnaNotice;
    int trailFrames=0,deckRow=0;
    std::string deckNotice;
    float quality=saver?.45f:.8f,moveX=0,moveY=0;
    trip::audio::Capture audio;
    trip::audio::Reading music;
    int displayedTempo=0;
    auto audioState=audio.status();
    auto title=[&]{
        if(saver)return;
        char caption[256]{};
        SDL_snprintf(caption,sizeof caption,"PhiTrip | Tab: Deck | %.1fx | Trails: %s %.2fs | %s | Audio: %s | G:%d Z:%.2fx%s R:%s D:%d",
            trip::animation_speed(speedStep),trails?trip::feedback_names[effect]:"Off",trip::trail_halves[lengthStep],
            trip::symmetry_names[int(symmetry)],trip::audio::label(audioState),glow,trip::zoom_steps[zoom],
            zoom==3?" pulse":"",rotation==1?"CW":rotation==2?"CCW":"Off",depth);
        char resonance[90]{};
        if(displayedTempo>0)
            SDL_snprintf(resonance,sizeof resonance," | B:%.1fx N:%s ~%d BPM",
                trip::audio::sensitivity[sensitivity],beatRipples?"On":"Off",displayedTempo);
        else SDL_snprintf(resonance,sizeof resonance," | B:%.1fx N:%s",
                trip::audio::sensitivity[sensitivity],beatRipples?"On":"Off");
        const auto life=trip::living::recipes[int(livingStyle)].name;
        auto evo=std::string(evolution.active?trip::canvas::paces[evolution.pace]:"Evolve off");
        SDL_SetWindowTitle(app.window,(std::string("PhiTrip | ")+(trip::worlds_bank(chosen)?"New Worlds":"Classic")+" | "+trip::deck::value(look,0)+" | "+evo+" | Slot "+std::to_string(favoriteSlot+1)+" | Living: "+life+
            (touch.enabled?" | TOUCH ON":"")+" | Time: "+trip::weaver::sceneModes[clocks.scene].label+"/"+trip::weaver::lifeModes[clocks.living].label+
            (matrix.custom?" | MATRIX":" | CLASSIC AUDIO")+" | MIDI: "+midi.label()+" | "+(caption+10)+resonance+stillStatus+clipStatus).c_str());
    };
    auto dropClip=[&]{
        clipRead.reset();clipCanvas.reset();clip.reset();clipW=clipH=0;
    };
    auto finishClip=[&]{
        if(!clip)return;
        std::filesystem::path output;
        const auto count=clip->count();
        const auto first=clip->first_chunk();
        try{output=clip->finish();}
        catch(const std::exception& ex){SDL_SetError("%s",ex.what());}
        if(output.empty()){
            SDL_LogWarn(SDL_LOG_CATEGORY_APPLICATION,"Clip: %s",SDL_GetError());
            clipStatus=" | Clip not saved";
        }else{
            const auto path=output.u8string();
            SDL_Log("Clip saved (%u frames at 20 fps): %s",count,reinterpret_cast<const char*>(path.c_str()));
            clipStatus=" | Clip saved ("+std::to_string(count)+" frames)";
            if(exportMp4){
                try{
                    mp4Job=std::async(std::launch::async,trip::mp4::export_clip,output,count,first);
                    clipStatus=" | AVI saved; exporting MP4";
                }catch(const std::exception& e){
                    SDL_LogWarn(SDL_LOG_CATEGORY_APPLICATION,"MP4 unavailable: %s",e.what());
                    clipStatus=" | AVI saved; MP4 unavailable";
                }
            }
        }
        dropClip();title();
    };
    auto checkMp4=[&](bool wait){
        if(!mp4Job.valid()||(!wait&&mp4Job.wait_for(std::chrono::seconds(0))!=std::future_status::ready))return;
        try{
            const auto result=mp4Job.get();
            if(result.path.empty()){
                SDL_LogWarn(SDL_LOG_CATEGORY_APPLICATION,"AVI retained; MP4: %s",result.error.c_str());
                clipStatus=" | AVI saved; MP4 unavailable";
            }else{
                const auto path=result.path.u8string();
                SDL_Log("MP4 saved: %s",reinterpret_cast<const char*>(path.c_str()));
                clipStatus=" | AVI + MP4 saved";
            }
        }catch(const std::exception& ex){
            SDL_LogWarn(SDL_LOG_CATEGORY_APPLICATION,"AVI retained; MP4: %s",ex.what());
            clipStatus=" | AVI saved; MP4 unavailable";
        }
        title();
    };
    auto startClip=[&](bool wantMp4){
        if(mp4Job.valid())return; // One background export at a time.
        if(wantMp4&&!trip::mp4::supported){
            clipStatus=" | MP4 is Windows-only; use Shift+F12 for AVI";title();return;
        }
        exportMp4=wantMp4;
        try{
            const auto root=trip::performance::root_path();
            clip.emplace();
            if(root.empty()||!clip->open(root))throw std::runtime_error(SDL_GetError());
            clipClock={SDL_GetTicksNS(),trip::clip::no_slot};
            clipStatus=" | REC CLIP";title();
            SDL_Log("Clip started: visual only, up to five seconds.");
        }catch(const std::exception& ex){
            SDL_LogWarn(SDL_LOG_CATEGORY_APPLICATION,"Clip: %s",ex.what());dropClip();
            clipStatus=" | Clip unavailable";title();
        }
    };
    title();
    int frames=0;
    double sceneTime=0,animationTime=0,viewAngle=0;
    auto installDNA=[&](const trip::canvas::Favorite& f){
        look=f.look;livingStyle=f.layer;livingSeed=f.seed;
        living.reset();app.history.reset();sceneTime=0;viewAngle=0;title();
    };
    auto restoreDNA=[&]{
        if(beforePreview){
            evolution=beforeEvolution;
            installDNA(*beforePreview);
            beforePreview.reset();
        }
    };
    auto dnaAction=[&](int dir,bool activate){
        if(dnaRow==0||dnaRow==1){
            restoreDNA();family.reset();childIndex=0;
            auto& slot=dnaRow==0?parentA:parentB;
            slot=unsigned(trip::cycle(int(slot),int(trip::canvas::slots),dir));
            dnaNotice="Choose two distinct slots";
        }else if(dnaRow==2&&activate){
            restoreDNA();family.reset();childIndex=0;
            trip::canvas::Favorite a,b;
            if(parentA==parentB){dnaNotice="Choose two distinct slots";return;}
            if(!load_favorite(a,parentA)||!load_favorite(b,parentB)){dnaNotice="Parent favorite missing or invalid";return;}
            family=trip::dna::Family{a,b,parentA,parentB,Uint32(SDL_GetTicksNS())};
            dnaNotice="Nine offspring ready";
        }else if(dnaRow==3&&family){
            childIndex=unsigned(trip::cycle(int(childIndex),trip::dna::children,dir));
            if(beforePreview)installDNA(trip::dna::child({*family,childIndex}));
        }else if(dnaRow==4&&activate&&family){
            if(beforePreview){restoreDNA();dnaNotice="Original look restored";}
            else{
                beforePreview=trip::canvas::Favorite{look,livingStyle,livingSeed};
                beforeEvolution=evolution;evolution={};
                installDNA(trip::dna::child({*family,childIndex}));
                dnaNotice="Audition only; F7 restores your look";
            }
        }else if(dnaRow==5&&activate&&family){
            if(auto saved=save_dna({*family,childIndex})){
                favoriteSlot=*saved;dnaNotice="Saved offspring to slot "+std::to_string(*saved+1);
            }else dnaNotice="No free slot or storage unavailable";
        }
    };
    auto action=[&](int row,int dir){
        using namespace trip::deck;
        deckNotice.clear();
        const int n=int(fields.size());
        if(row<n){
            auto before=look;step(look,row,dir);
            if(row==3)trails=1;
            if(chosen!=before.scene)sceneTime=0;
            if(row!=5&&row!=6&&row!=14&&row!=15)app.history.reset();
        }else if(row==n){
            deckNotice=save_favorite({look,livingStyle,livingSeed},favoriteSlot)?
                "Favorite "+std::to_string(favoriteSlot+1)+" saved":"Could not save favorite";
        }else if(row==n+1){
            trip::canvas::Favorite favorite;
            if(load_favorite(favorite,favoriteSlot)){
                evolution={};look=favorite.look;livingStyle=favorite.layer;livingSeed=favorite.seed;
                living.reset();app.history.reset();sceneTime=0;viewAngle=0;deckNotice="Favorite loaded";
            }else deckNotice="Favorite missing or invalid";
        }else if(row==n+2){
            evolution={};look={};livingStyle=trip::living::Style::off;livingSeed=369;
            living.reset();app.history.reset();sceneTime=0;viewAngle=0;deckNotice="Original look restored";
        }else if(row==n+3){
            if(evolution.active){evolution.stop();deckNotice="Evolution stopped";}
            else {evolution.start(Uint32(SDL_GetTicksNS()),evolution.pace);deckNotice="Evolution started";}
        }else if(row==n+4){
            evolution.set_pace(unsigned(trip::cycle(int(evolution.pace),int(trip::canvas::paces.size()),dir)));
            deckNotice="Pace: "+std::string(trip::canvas::paces[evolution.pace]);
        }else if(row==n+5){
            favoriteSlot=unsigned(trip::cycle(int(favoriteSlot),int(trip::canvas::slots),dir));
            deckNotice="Favorite slot "+std::to_string(favoriteSlot+1);
        }else if(row==n+6){
            if(evolution.rewind(look)){app.history.reset();deckNotice="Previous look restored";}
            else deckNotice="No earlier evolved look";
        }
        title();
    };
    const Uint64 start=SDL_GetTicksNS();
    Uint64 last=start,lastReport=start;
    int reportFrames=0;
    const Uint64 framePeriod=1000000000ULL/opts.fps;
    while(running){
        const Uint64 begin=SDL_GetTicksNS();
        double dt=std::min(.1,double(begin-last)/1e9);last=begin;
        SDL_Event e;
        while(SDL_PollEvent(&e)){
            if(e.type==SDL_EVENT_QUIT||e.type==SDL_EVENT_WINDOW_CLOSE_REQUESTED)running=false;
            if(saver&&begin-start>1500000000ULL){
                if(e.type==SDL_EVENT_MOUSE_MOTION){
                    moveX+=e.motion.xrel;moveY+=e.motion.yrel;
                    if(std::hypot(moveX,moveY)>8)running=false;
                }
                if(e.type==SDL_EVENT_MOUSE_BUTTON_DOWN||e.type==SDL_EVENT_KEY_DOWN||e.type==SDL_EVENT_MOUSE_WHEEL)running=false;
            }
            if(e.type==SDL_EVENT_WINDOW_FOCUS_LOST||e.type==SDL_EVENT_WINDOW_MOUSE_LEAVE||
                (e.type==SDL_EVENT_MOUSE_BUTTON_UP&&e.button.button==SDL_BUTTON_LEFT))touch.cancel_drag();
            const auto sceneAtInput=trip::timeline(sceneTime,chosen);
            const bool in3D=!saver&&!paused&&!dnaOpen&&!matrixOpen&&!deckOpen&&
                orbit.available(sceneAtInput,mix,mix<0?0.f:trip::deck::mixAmounts[mixAmount]);
            if(!in3D||e.type==SDL_EVENT_WINDOW_FOCUS_LOST||e.type==SDL_EVENT_WINDOW_MOUSE_LEAVE||
               (e.type==SDL_EVENT_MOUSE_BUTTON_UP&&e.button.button==SDL_BUTTON_RIGHT))orbit.dragging=false;
            if(in3D){
                if(e.type==SDL_EVENT_MOUSE_BUTTON_DOWN&&e.button.button==SDL_BUTTON_RIGHT&&
                    e.button.which!=SDL_TOUCH_MOUSEID)orbit.dragging=true;
                if(e.type==SDL_EVENT_MOUSE_MOTION&&orbit.dragging&&e.motion.which!=SDL_TOUCH_MOUSEID){
                    if(e.motion.state&SDL_BUTTON_RMASK)orbit.move(e.motion.xrel,e.motion.yrel);
                    else orbit.dragging=false;
                }
                if(e.type==SDL_EVENT_MOUSE_WHEEL&&e.wheel.which!=SDL_TOUCH_MOUSEID)
                    orbit.dolly(e.wheel.direction==SDL_MOUSEWHEEL_FLIPPED?-e.wheel.y:e.wheel.y);
            }
            if(touch.enabled&&!saver&&!paused&&!dnaOpen&&!matrixOpen&&!deckOpen){
                const bool down=e.type==SDL_EVENT_MOUSE_BUTTON_DOWN&&e.button.button==SDL_BUTTON_LEFT;
                const bool drag=e.type==SDL_EVENT_MOUSE_MOTION&&touch.held;
                if((down&&e.button.which!=SDL_TOUCH_MOUSEID)||(drag&&e.motion.which!=SDL_TOUCH_MOUSEID)){
                    int ww=0,hh=0;SDL_GetWindowSize(app.window,&ww,&hh);
                    auto p=trip::touch::normalize(down?e.button.x:e.motion.x,down?e.button.y:e.motion.y,float(ww),float(hh));
                    if(down&&p)touch.click(*p,true);
                    if(drag){if(p)touch.motion(*p,(e.motion.state&SDL_BUTTON_LMASK)!=0);else touch.cancel_drag();}
                }
            }
            if(dnaOpen&&e.type==SDL_EVENT_MOUSE_BUTTON_DOWN&&e.button.button==SDL_BUTTON_LEFT){
                int ww=0,hh=0;SDL_GetWindowSize(app.window,&ww,&hh);
                auto box=trip::deck::layout(float(ww),float(hh));
                if(box.w>0&&box.h>0&&e.button.x>=box.x&&e.button.x<box.x+box.w){
                    float local=(e.button.y-box.y)*trip::deck::height/box.h;
                    if(local>=89&&local<89+35*int(trip::dna::labels.size())){
                        dnaRow=int((local-89)/35);dnaAction(e.button.x<box.x+box.w*.5f?-1:1,true);
                    }
                }
            }
            if(matrixOpen&&e.type==SDL_EVENT_MOUSE_BUTTON_DOWN&&e.button.button==SDL_BUTTON_LEFT){
                int ww=0,hh=0;SDL_GetWindowSize(app.window,&ww,&hh);
                auto box=trip::deck::layout(float(ww),float(hh));
                if(box.w>0&&box.h>0){
                    auto cell=trip::syn::hit((e.button.x-box.x)*trip::deck::width/box.w,
                        (e.button.y-box.y)*trip::deck::height/box.h);
                    if(cell.row>=0){
                        matrixRow=cell.row;matrixCol=cell.col;
                        matrix.cycle_cell(matrixRow,matrixCol,(SDL_GetModState()&SDL_KMOD_SHIFT)?-1:1);
                    }
                }
            }
            if(deckOpen&&e.type==SDL_EVENT_MOUSE_BUTTON_DOWN&&e.button.button==SDL_BUTTON_LEFT){
                int ww=0,hh=0;SDL_GetWindowSize(app.window,&ww,&hh);
                auto box=trip::deck::layout(float(ww),float(hh));
                int row=trip::deck::hit(box,e.button.x,e.button.y);
                if(row>=0){deckRow=row;action(row,e.button.x<box.x+box.w*.5f?-1:1);}
            }
            if(e.type==SDL_EVENT_KEY_DOWN){
                auto k=e.key.key;
                if(e.key.repeat&&k!=SDLK_PLUS&&k!=SDLK_EQUALS&&k!=SDLK_MINUS&&
                   k!=SDLK_LEFTBRACKET&&k!=SDLK_RIGHTBRACKET&&
                   !((deckOpen||matrixOpen||dnaOpen)&&(k==SDLK_LEFT||k==SDLK_RIGHT||k==SDLK_UP||k==SDLK_DOWN)))continue;
                if(dnaOpen&&(k==SDLK_F7||k==SDLK_ESCAPE)){
                    restoreDNA();dnaOpen=false;continue;
                }
                if(k==SDLK_ESCAPE)running=false;
                if(saver)continue;
                if(k==SDLK_F12&&opts.mode==trip::Mode::live){
                    if(e.key.mod&SDL_KMOD_SHIFT){if(clip)finishClip();else if(running)startClip((e.key.mod&SDL_KMOD_CTRL)!=0);}
                    else stillRequested=true;
                    continue;
                }
                if(k==SDLK_F7){dnaOpen=true;deckOpen=false;matrixOpen=false;continue;}
                if(dnaOpen){
                    if(k==SDLK_UP||k==SDLK_DOWN){
                        dnaRow=trip::cycle(dnaRow,int(trip::dna::labels.size()),k==SDLK_UP?-1:1);
                    }else if(k==SDLK_LEFT||k==SDLK_RIGHT||k==SDLK_RETURN){
                        dnaAction(k==SDLK_LEFT?-1:1,k==SDLK_RETURN);
                    }
                    continue;
                }
                if(k==SDLK_TAB){deckOpen=!deckOpen;matrixOpen=false;continue;}
                if(k==SDLK_F5){matrixOpen=!matrixOpen;deckOpen=false;continue;}
                if(k==SDLK_F11){
                    if(in3D){orbit={};app.history.reset();}
                    continue;
                }
                if(k==SDLK_F10){
                    touch.toggle();app.history.reset();
                    deckNotice=touch.enabled?"Touch on: click or drag":"Touch off";title();continue;
                }
                if(k==SDLK_F8||k==SDLK_F9){
                    int dir=(e.key.mod&SDL_KMOD_SHIFT)?-1:1;
                    if(k==SDLK_F8){
                        clocks.step_scene(dir);
                        deckNotice=std::string("Scene time: ")+trip::weaver::sceneModes[clocks.scene].label;
                    }else{
                        clocks.step_living(dir);
                        deckNotice=std::string("Living time: ")+trip::weaver::lifeModes[clocks.living].label;
                    }
                    title();continue;
                }
                if(k==SDLK_F6){
                    matrix.custom=!matrix.custom;envelope={};app.history.reset();title();continue;
                }
                if(matrixOpen){
                    if(k==SDLK_UP||k==SDLK_DOWN){
                        matrixRow=trip::cycle(matrixRow,trip::syn::rows,k==SDLK_UP?-1:1);continue;
                    }
                    if(k==SDLK_LEFT||k==SDLK_RIGHT){
                        matrixCol=trip::cycle(matrixCol,trip::syn::cols,k==SDLK_LEFT?-1:1);continue;
                    }
                    if(k==SDLK_RETURN){
                        matrix.cycle_cell(matrixRow,matrixCol,(e.key.mod&SDL_KMOD_SHIFT)?-1:1);continue;
                    }
                }
                if(k==SDLK_F2){
                    if(e.key.mod&SDL_KMOD_SHIFT)midi.stop();else midi.cycle_input();
                    deckNotice="MIDI: "+midi.label();title();continue;
                }
                if(k==SDLK_F4){
                    chosen=trip::toggle_bank(chosen);sceneTime=0;mix=-1;
                    evolution.stop();evolution.forget_glide();app.history.reset();
                    deckNotice=trip::worlds_bank(chosen)?"New Worlds: 1-4":"Classic: 1-9";
                    title();continue;
                }
                if(k==SDLK_F3){
                    deckNotice=trip::immersion::relocate(app.window,(e.key.mod&SDL_KMOD_SHIFT)?-1:1);
                    SDL_Log("%s",deckNotice.c_str());title();continue;
                }
                const int extra=int(trip::deck::fields.size());
                if(k==SDLK_E){action(extra+3,1);continue;}
                if(k==SDLK_J){action(extra+4,(e.key.mod&SDL_KMOD_SHIFT)?-1:1);continue;}
                if(k==SDLK_U){action(extra+5,(e.key.mod&SDL_KMOD_SHIFT)?-1:1);continue;}
                if(k==SDLK_Y){action(extra+6,1);continue;}
                if(k==SDLK_L){
                    livingStyle=trip::living::next(livingStyle,(e.key.mod&SDL_KMOD_SHIFT)?-1:1);
                    living.reset();app.history.reset();title();continue;
                }
                if(k==SDLK_K&&livingStyle!=trip::living::Style::off){
                    livingSeed=(livingSeed+1)%65536;
                    living.reset();app.history.reset();continue;
                }
                if(deckOpen&&(k==SDLK_UP||k==SDLK_DOWN)){
                    deckRow=trip::cycle(deckRow,trip::deck::rowCount,k==SDLK_UP?-1:1);continue;
                }
                if(deckOpen&&(k==SDLK_LEFT||k==SDLK_RIGHT||k==SDLK_RETURN)){
                    action(deckRow,k==SDLK_LEFT?-1:1);continue;
                }
                if(k==SDLK_P||k==SDLK_O){
                    deckOpen=true;deckRow=int(trip::deck::fields.size())+(k==SDLK_O?1:0);
                    action(deckRow,1);continue;
                }
                if(k==SDLK_C){action(10,1);continue;}
                if(k==SDLK_M){
                    auto current=trip::timeline(sceneTime,chosen).a;
                    mix=mix<0?trip::next_in_bank(current):-1;app.history.reset();continue;
                }
                if(k==SDLK_X){
                    // Randomize the look, never playback capture or application state.
                    std::mt19937 rng{Uint32(SDL_GetTicksNS())};
                    auto pick=[&](int lo,int hi){return std::uniform_int_distribution<int>(lo,hi)(rng);};
                    chosen=trip::bank_pick(chosen,pick(0,trip::bank_count(chosen)-1));symmetry=pick(0,4);trails=1;effect=pick(0,9);
                    lengthStep=pick(1,4);speedStep=pick(5,14);glow=pick(0,2);zoom=pick(0,3);
                    rotation=pick(0,2);depth=pick(0,2);palette=pick(0,5);hue=pick(0,9);
                    mix=pick(-1,trip::bank_count(chosen)-1);if(mix>=0)mix=trip::bank_pick(chosen,mix);mixAmount=pick(0,2);
                    app.history.reset();sceneTime=0;deckNotice="New look";title();continue;
                }
                if(k==SDLK_A){
                    auto status=audio.status();
                    if(status==trip::audio::Status::active||status==trip::audio::Status::starting){
                        audio.stop();music={};app.history.reset();
                    }else{
                        audio.stop();audio.start();
                    }
                    audioState=audio.status();title();
                }
                if(k>=SDLK_1&&k<=SDLK_9){
                    int next=trip::bank_pick(chosen,int(k-SDLK_1));
                    if(next!=chosen){chosen=next;sceneTime=0;app.history.reset();title();}
                }
                if(k==SDLK_0){chosen=trip::bank_auto(chosen);sceneTime=0;app.history.reset();title();}
                if(k==SDLK_T){
                    trails=!trails;
                    if(!trails)app.drop_trails();
                    SDL_Log("Liquid Trails %s",trails?"on":"off");
                    title();
                }
                if(k==SDLK_LEFTBRACKET||k==SDLK_RIGHTBRACKET){
                    lengthStep=trip::step_trail(lengthStep,k==SDLK_RIGHTBRACKET?1:-1);
                    title();
                }
                if(k==SDLK_S){
                    symmetry=int(trip::next_symmetry(trip::Symmetry(symmetry)));
                    app.history.reset();
                    title();
                }
                if(k==SDLK_B){sensitivity=(sensitivity+1)%trip::audio::sensitivity.size();title();}
                if(k==SDLK_N){beatRipples=!beatRipples;title();}
                if(k==SDLK_V){
                    if(!trails)trails=true;
                    const int direction=(e.key.mod&SDL_KMOD_SHIFT)?-1:1;
                    effect=trip::cycle(effect,int(trip::feedback_names.size()),direction);
                    app.history.reset();title();
                }
                if(k==SDLK_G){glow=trip::cycle(glow,int(trip::glow_steps.size()));title();}
                if(k==SDLK_Z){zoom=trip::cycle(zoom,int(trip::zoom_steps.size()));app.history.reset();title();}
                if(k==SDLK_R){rotation=trip::cycle(rotation,3);title();}
                if(k==SDLK_D){depth=trip::cycle(depth,int(trip::depth_steps.size()));app.history.reset();title();}
                if(k==SDLK_SPACE)paused=!paused;
                if(k==SDLK_EQUALS||k==SDLK_PLUS||k==SDLK_MINUS){
                    speedStep=trip::step_speed(speedStep,k==SDLK_MINUS?-1:1);
                    title();
                }
                if(k==SDLK_Q)quality=quality>.8f?.25f:quality>.4f?1.f:.55f;
                if(k==SDLK_H){hue=trip::cycle(hue,10);app.history.reset();}
                if(k==SDLK_F)SDL_SetWindowFullscreen(app.window,!(SDL_GetWindowFlags(app.window)&SDL_WINDOW_FULLSCREEN));
            }
        }
        if(!running)break;
        auto currentAudio=audio.status();
        if(currentAudio!=audioState){audioState=currentAudio;title();}
        if(currentAudio!=trip::audio::Status::active)music={};
        else if(!paused)music=audio.reading();
        if(!beatRipples)envelope.value[3]=0;
        envelope.tick(trip::syn::read(music,sensitivity,beatRipples!=0),float(dt),
            matrix.custom&&currentAudio==trip::audio::Status::active,paused);
        if(displayedTempo!=music.rhythm.bpm){displayedTempo=music.rhythm.bpm;title();}
        if(!saver&&!dnaOpen&&midi.consume(look)){
            evolution.stop();evolution.forget_glide();title();
        }
        evolution.tick(dt,paused,look);
        auto visual=evolution.appearance(look,animationTime);
        if(dnaOpen||matrixOpen||deckOpen||paused)touch.cancel_drag();
        touch.tick(float(dt),paused);
        checkMp4(false);
        const auto clipNow=SDL_GetTicksNS();
        if(clip&&(clipClock.expired(clipNow)||!running))finishClip();
        const auto ticks=clocks.slice(dt,paused);
        sceneTime+=ticks.schedule;
        animationTime+=ticks.scene*visual.speed;
        if(rotation&&ticks.scene!=0.)
            viewAngle=std::remainder(viewAngle+ticks.scene*(rotation==1?-.28:.28),6.283185307179586);
        SDL_GPUCommandBuffer* cmd=require(SDL_AcquireGPUCommandBuffer(app.gpu),"Acquire command buffer");
        SDL_GPUTexture* image=nullptr;Uint32 w=0,h=0;
        if(!SDL_WaitAndAcquireGPUSwapchainTexture(cmd,app.window,&image,&w,&h)){
            SDL_CancelGPUCommandBuffer(cmd);require(false,"Acquire swapchain");
        }
        bool updated=false;
        std::optional<trip::performance::Still> still;
        bool clipFrame=false;
        if(image){
            if(stillRequested&&running){
                stillRequested=false;
                still.emplace(app.gpu);
                if(!still->prepare(app.format,w,h)){
                    SDL_LogWarn(SDL_LOG_CATEGORY_APPLICATION,"Screenshot: %s",SDL_GetError());
                    still.reset();stillStatus=" | Screenshot unavailable";title();
                }
            }
            const auto slot=clip?clipClock.due(SDL_GetTicksNS()):trip::clip::no_slot;
            if(clip&&slot!=trip::clip::no_slot){
                clipClock.visited=slot;
                if(!clipRead){
                    clipRead=std::make_unique<trip::performance::Still>(app.gpu);
                    if(!clipRead->prepare(app.format,trip::clip::width,trip::clip::height))
                        clipRead.reset();
                }
                if(!still&&(!clipCanvas||clipW!=w||clipH!=h)){
                    clipCanvas.reset(trip::performance::supported_extent(w,h)?
                        trip::performance::canvas_target(app.gpu,app.format,w,h):nullptr);
                    clipW=w;clipH=h;
                }
                clipFrame=clipRead&&(still||clipCanvas);
                if(!clipFrame)finishClip();
            }
            auto* canvas=still?still->texture:clipFrame?clipCanvas.get():image;
            auto s=trip::timeline(sceneTime,chosen);
            trip::Uniforms u{{float(w),float(h)},float(animationTime),1.f,float(s.a),float(s.b),s.blend,quality,visual.hue,1.f,float(symmetry),0.f};
            u.audio_bass=trip::audio::boost(music.bands.bass,sensitivity);
            u.audio_mid=trip::audio::boost(music.bands.mid,sensitivity);
            u.audio_high=trip::audio::boost(music.bands.high,sensitivity);
            u.audio_pulse=beatRipples?trip::audio::boost(music.rhythm.pulse,sensitivity):0.f;
            u.zoom=visual.zoom;
            u.angle=rotation?float(viewAngle):0.f;
            u.depth=visual.depth;
            u.palette_style=float(palette);u.mix_scene=float(mix);
            u.mix_amount=visual.mix;
            float frameHalf=visual.half, frameGlow=visual.glow;
            trip::syn::apply(matrix,envelope.value,u,frameHalf,frameGlow);
            touch.uniforms(u);
            orbit.uniforms(u);
            const float touchBrush=touch.brush_uniform(u);
            LivingGpu* layer=nullptr;
            if(livingStyle!=trip::living::Style::off){
                try{
                    if(!living.prepare(app))throw std::runtime_error("Living Geometry textures unavailable");
                    // In Custom mode only a user-selected Warp route can feed dye velocity.
                    const float flowForce=matrix.custom?u.audio_warp/.12f:u.audio_bass;
                    living.tick(cmd,livingStyle,livingSeed,ticks.living,paused||clocks.living_held(),flowForce,touchBrush);
                    layer=&living;
                }catch(const std::exception& ex){
                    SDL_LogWarn(SDL_LOG_CATEGORY_APPLICATION,"%s",ex.what());
                    livingStyle=trip::living::Style::off;title();
                }
            }
            bool use_buffers=false;
            if(trails||frameGlow>0.f){
                try{use_buffers=prepare_trails(app,w,h);}
                catch(const std::exception& e){SDL_LogWarn(SDL_LOG_CATEGORY_APPLICATION,"Feedback: %s",e.what());}
                if(!use_buffers){
                    app.drop_trails();trails=false;glow=0;title();
                    evolution.forget_glide();
                    SDL_LogWarn(SDL_LOG_CATEGORY_APPLICATION,"Feedback unavailable; using direct rendering.");
                }
            }else if(app.fresh)app.drop_trails();
            if(use_buffers&&trails)
                updated=draw_trails(app,cmd,canvas,w,h,u,float(dt),paused,frameHalf,effect,frameGlow,layer);
            else if(use_buffers&&frameGlow>0.f){
                u.resolution[0]=float(app.extent.w);u.resolution[1]=float(app.extent.h);
                draw_formation(cmd,app.fresh,app.pipeline,u);
                if(layer)layer->overlay(cmd,app.fresh,u);
                draw_glow(app,cmd,app.fresh,canvas,w,h,frameGlow);
            }else{
                draw_formation(cmd,canvas,app.pipeline,u);
                if(layer)layer->overlay(cmd,canvas,u);
            }
            if(still)still->copy_clean_frame(cmd,image);
            else if(clipFrame)trip::performance::display_canvas(cmd,canvas,image,w,h);
            if(clipFrame)trip::clip::read_frame(*clipRead,cmd,canvas,w,h);
            if(deckOpen||matrixOpen||dnaOpen){
                int ww=0,hh=0;SDL_GetWindowSize(app.window,&ww,&hh);
                auto box=trip::deck::layout(float(ww),float(hh));
                const float sx=float(w)/std::max(1,ww),sy=float(h)/std::max(1,hh);
                try{
                    const std::array<std::string,6> dnaRows{
                        "Slot "+std::to_string(parentA+1),"Slot "+std::to_string(parentB+1),"Enter",
                        family?std::to_string(childIndex+1)+"/9":"Not bred",
                        beforePreview?"Restore look":"Preview child","Enter"};
                    if(!deckGpu.draw(app,cmd,image,{box.x*sx,box.y*sy,box.w*sx,box.h*sy},look,dnaOpen?dnaRow:deckRow,displayedTempo,deckNotice,evolution.active,evolution.pace,favoriteSlot,
                        matrixOpen?&matrix:nullptr,matrixRow,matrixCol,currentAudio==trip::audio::Status::active,
                        dnaOpen?&dnaRows:nullptr,dnaNotice))
                        throw std::runtime_error("Control Deck unavailable");
                }catch(const std::exception& ex){SDL_LogWarn(SDL_LOG_CATEGORY_APPLICATION,"%s",ex.what());restoreDNA();deckOpen=false;matrixOpen=false;dnaOpen=false;}
            }
        }
        if(still||clipFrame){
            auto releaseFence=[&](SDL_GPUFence* f){SDL_ReleaseGPUFence(app.gpu,f);};
            std::unique_ptr<SDL_GPUFence,decltype(releaseFence)> fence(
                require(SDL_SubmitGPUCommandBufferAndAcquireFence(cmd),"Submit screenshot frame"),releaseFence);
            std::filesystem::path output;
            auto* raw=fence.get();
            const bool completed=SDL_WaitForGPUFences(app.gpu,true,&raw,1);
            if(clipFrame&&(!completed||!trip::clip::write_frame(*clipRead,*clip))){
                SDL_LogWarn(SDL_LOG_CATEGORY_APPLICATION,"Clip frame: %s",SDL_GetError());
                dropClip();clipStatus=" | Clip failed";title();
            }
            if(still){
                if(completed){
                    try{
                        const auto root=trip::performance::root_path();
                        if(!root.empty())output=still->save(root);
                    }catch(const std::exception& ex){SDL_SetError("%s",ex.what());}
                }
                if(output.empty()){
                    stillStatus=" | Screenshot failed";
                    SDL_LogWarn(SDL_LOG_CATEGORY_APPLICATION,"Screenshot: %s",SDL_GetError());
                }else{
                    stillStatus=" | Screenshot saved";
                    const auto path=output.u8string();
                    SDL_Log("Screenshot saved: %s",reinterpret_cast<const char*>(path.c_str()));
                }
                title();
            }
        }else require(SDL_SubmitGPUCommandBuffer(cmd),"Submit GPU commands");
        if(updated){app.history.submitted();trailFrames++;}
        if(image){frames++;reportFrames++;}
        if(opts.frames>0&&frames>=opts.frames)running=false;
        Uint64 now=SDL_GetTicksNS();
        if(opts.frames>0&&now-start>120000000000ULL)throw std::runtime_error("Render smoke test timed out");
        if(!saver&&now-lastReport>=2000000000ULL){
            SDL_Log("Presented %.1f FPS | scene %d | quality %.2f",reportFrames*1e9/double(now-lastReport),chosen+1,quality);
            lastReport=now;reportFrames=0;
        }
        if(now-begin<framePeriod)SDL_DelayPrecise(framePeriod-(now-begin));
    }
    if(clip)finishClip();
    checkMp4(true);
    if(opts.frames>0){
        require(frames>=opts.frames,"Smoke test ended before target frames");
        require(SDL_WaitForGPUIdle(app.gpu),"Wait for smoke test");
        if(opts.trails)
            require(trailFrames==frames,"Liquid Trails smoke did not exercise every feedback frame");
        SDL_Log("Smoke test: %d completed frames; %d Liquid Trails updates",frames,trailFrames);
    }
    return 0;
}
}
#ifndef PHITRIP_GPU_PROOF
int main(int argc,char** argv){
    trip::Options opts;
    if(!trip::parse(argc,argv,opts)){std::cerr<<help<<"\n";return 2;}
    if(opts.mode==trip::Mode::help){std::cout<<help<<"\n";return 0;}
    try{return run(opts);}catch(const std::exception& e){
        SDL_LogError(SDL_LOG_CATEGORY_APPLICATION,"%s",e.what());
        if(opts.mode!=trip::Mode::test&&opts.mode!=trip::Mode::saver)SDL_ShowSimpleMessageBox(SDL_MESSAGEBOX_ERROR,"PhiTrip",e.what(),nullptr);
        return 1;
    }
}

#endif

#include <SDL3/SDL.h>
#include <SDL3/SDL_main.h>
#include "core.hpp"
#include "trip_vert.hpp"
#include "trip_frag.hpp"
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
    bool claimed=false;
    ~App(){
        if(gpu) {
            SDL_WaitForGPUIdle(gpu);
            if(pipeline)SDL_ReleaseGPUGraphicsPipeline(gpu,pipeline);
            if(claimed)SDL_ReleaseWindowFromGPUDevice(gpu,window);
            SDL_DestroyGPUDevice(gpu);
        }
        if(window)SDL_DestroyWindow(window);
        SDL_Quit();
    }
};
SDL_GPUShader* shader(SDL_GPUDevice* gpu, const Uint8* bytes, size_t size, SDL_GPUShaderStage stage) {
    require(size>=20 && size%4==0,"Invalid shader length");
    SDL_GPUShaderCreateInfo info{};
    info.code_size=size;info.code=bytes;
    info.entrypoint="main";info.format=SDL_GPU_SHADERFORMAT_SPIRV;info.stage=stage;
    info.num_uniform_buffers=stage==SDL_GPU_SHADERSTAGE_FRAGMENT?1:0;
    return require(SDL_CreateGPUShader(gpu,&info),"Create shader");
}
void create_pipeline(App& app) {
    auto deleter=[&](SDL_GPUShader* s){SDL_ReleaseGPUShader(app.gpu,s);};
    std::unique_ptr<SDL_GPUShader,decltype(deleter)> vs(shader(app.gpu,trip_vert,sizeof trip_vert,SDL_GPU_SHADERSTAGE_VERTEX),deleter);
    std::unique_ptr<SDL_GPUShader,decltype(deleter)> fs(shader(app.gpu,trip_frag,sizeof trip_frag,SDL_GPU_SHADERSTAGE_FRAGMENT),deleter);
    SDL_GPUColorTargetDescription target{};
    target.format=SDL_GetGPUSwapchainTextureFormat(app.gpu,app.window);
    SDL_GPUGraphicsPipelineCreateInfo info{};
    info.vertex_shader=vs.get();info.fragment_shader=fs.get();
    info.primitive_type=SDL_GPU_PRIMITIVETYPE_TRIANGLELIST;
    info.rasterizer_state.fill_mode=SDL_GPU_FILLMODE_FILL;
    info.rasterizer_state.cull_mode=SDL_GPU_CULLMODE_NONE;
    info.multisample_state.sample_count=SDL_GPU_SAMPLECOUNT_1;
    info.target_info.color_target_descriptions=&target;
    info.target_info.num_color_targets=1;
    app.pipeline=require(SDL_CreateGPUGraphicsPipeline(app.gpu,&info),"Create graphics pipeline");
}
constexpr const char* help="PhiTrip 0.1 | 1-9 scene, 0 auto, Space pause, +/- speed, Q quality, H hue, F fullscreen, Esc quit. CLI: --fullscreen --fps 15..240 --scene 1..9 --frames N /s /c";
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
    app.window=require(SDL_CreateWindow("PhiTrip | First Light",1280,720,SDL_WINDOW_RESIZABLE|SDL_WINDOW_HIGH_PIXEL_DENSITY),"Create window");
    const bool saver=opts.mode==trip::Mode::saver;
    if(opts.fullscreen)require(SDL_SetWindowFullscreen(app.window,true),"Fullscreen");
    if(saver)SDL_HideCursor();
    app.gpu=require(SDL_CreateGPUDevice(SDL_GPU_SHADERFORMAT_SPIRV,false,"vulkan"),"Create Vulkan GPU device");
    SDL_Log("GPU driver: %s",SDL_GetGPUDeviceDriver(app.gpu));
    require(SDL_ClaimWindowForGPUDevice(app.gpu,app.window),"Claim window");
    app.claimed=true;
    require(SDL_SetGPUSwapchainParameters(app.gpu,app.window,SDL_GPU_SWAPCHAINCOMPOSITION_SDR,SDL_GPU_PRESENTMODE_VSYNC),"Set vsync");
    create_pipeline(app);
    bool running=true,paused=false;
    float speed=.8f,quality=saver?.45f:.8f,hue=0,moveX=0,moveY=0;
    int chosen=opts.scene,frames=0;
    double sceneTime=0,animationTime=0;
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
            if(e.type==SDL_EVENT_KEY_DOWN&&!e.key.repeat){
                auto k=e.key.key;
                if(k==SDLK_ESCAPE)running=false;
                if(saver)continue;
                if(k>=SDLK_1&&k<=SDLK_9)chosen=int(k-SDLK_1);
                if(k==SDLK_0){chosen=-1;sceneTime=0;}
                if(k==SDLK_SPACE)paused=!paused;
                if(k==SDLK_EQUALS||k==SDLK_PLUS)speed=std::min(2.0f,speed+.1f);
                if(k==SDLK_MINUS)speed=std::max(.1f,speed-.1f);
                if(k==SDLK_Q)quality=quality>.8f?.25f:quality>.4f?1.f:.55f;
                if(k==SDLK_H)hue=std::fmod(hue+.1f,1.f);
                if(k==SDLK_F)SDL_SetWindowFullscreen(app.window,!(SDL_GetWindowFlags(app.window)&SDL_WINDOW_FULLSCREEN));
            }
        }
        if(!running)break;
        if(!paused){sceneTime+=dt;animationTime+=dt*speed;}
        SDL_GPUCommandBuffer* cmd=require(SDL_AcquireGPUCommandBuffer(app.gpu),"Acquire command buffer");
        SDL_GPUTexture* image=nullptr;Uint32 w=0,h=0;
        if(!SDL_WaitAndAcquireGPUSwapchainTexture(cmd,app.window,&image,&w,&h)){
            SDL_CancelGPUCommandBuffer(cmd);require(false,"Acquire swapchain");
        }
        if(image){
            auto s=trip::timeline(sceneTime,chosen);
            trip::Uniforms u{{float(w),float(h)},float(animationTime),1.f,float(s.a),float(s.b),s.blend,quality,hue,1.f,{0,0}};
            SDL_GPUColorTargetInfo target{};
            target.texture=image;target.load_op=SDL_GPU_LOADOP_DONT_CARE;target.store_op=SDL_GPU_STOREOP_STORE;
            auto pass=SDL_BeginGPURenderPass(cmd,&target,1,nullptr);
            SDL_BindGPUGraphicsPipeline(pass,app.pipeline);
            SDL_PushGPUFragmentUniformData(cmd,0,&u,sizeof u);
            SDL_DrawGPUPrimitives(pass,3,1,0,0);
            SDL_EndGPURenderPass(pass);
        }
        require(SDL_SubmitGPUCommandBuffer(cmd),"Submit GPU commands");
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
    if(opts.frames>0){
        require(frames>=opts.frames,"Smoke test ended before target frames");
        SDL_Log("Smoke test: %d submitted swapchain frames",frames);
    }
    return 0;
}
}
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

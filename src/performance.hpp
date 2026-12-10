#pragma once
#include <SDL3/SDL.h>
#include <filesystem>
#include <memory>
#include <system_error>

namespace trip::performance {
namespace fs = std::filesystem;
inline constexpr bool supported_extent(Uint32 w, Uint32 h) {
    return w && h && w <= 4096 && h <= 4096 &&
           Uint64(w)*h <= 4096u*2160u;
}
inline SDL_PixelFormat readback_format(SDL_GPUTextureFormat format) {
    switch(format){
    case SDL_GPU_TEXTUREFORMAT_R8G8B8A8_UNORM:
    case SDL_GPU_TEXTUREFORMAT_R8G8B8A8_UNORM_SRGB: return SDL_PIXELFORMAT_RGBA32;
    case SDL_GPU_TEXTUREFORMAT_B8G8R8A8_UNORM:
    case SDL_GPU_TEXTUREFORMAT_B8G8R8A8_UNORM_SRGB: return SDL_PIXELFORMAT_BGRA32;
    default: return SDL_PIXELFORMAT_UNKNOWN;
    }
}
inline SDL_GPUTexture* canvas_target(SDL_GPUDevice* gpu,SDL_GPUTextureFormat format,Uint32 w,Uint32 h){
    SDL_GPUTextureCreateInfo spec{};
    spec.type=SDL_GPU_TEXTURETYPE_2D;spec.format=format;
    spec.usage=SDL_GPU_TEXTUREUSAGE_COLOR_TARGET|SDL_GPU_TEXTUREUSAGE_SAMPLER;
    spec.width=w;spec.height=h;spec.layer_count_or_depth=1;
    spec.num_levels=1;spec.sample_count=SDL_GPU_SAMPLECOUNT_1;
    return SDL_CreateGPUTexture(gpu,&spec);
}
inline void display_canvas(SDL_GPUCommandBuffer* cmd,SDL_GPUTexture* canvas,SDL_GPUTexture* display,Uint32 w,Uint32 h){
    SDL_GPUBlitInfo blit{};
    blit.source.texture=canvas;blit.source.w=w;blit.source.h=h;
    blit.destination.texture=display;blit.destination.w=w;blit.destination.h=h;
    blit.load_op=SDL_GPU_LOADOP_DONT_CARE;blit.filter=SDL_GPU_FILTER_NEAREST;
    SDL_BlitGPUTexture(cmd,&blit);
}
inline fs::path root_path(){
    std::unique_ptr<char,decltype(&SDL_free)> path(SDL_GetPrefPath("PhiTrip","PhiTrip"),SDL_free);
    return path?fs::u8path(path.get())/"Captures":fs::path{};
}
struct Still {
    SDL_GPUDevice* gpu;
    SDL_GPUTexture* texture{};
    SDL_GPUTransferBuffer* download{};
    Uint32 w{},h{};
    SDL_PixelFormat pixelFormat=SDL_PIXELFORMAT_UNKNOWN;
    explicit Still(SDL_GPUDevice* device):gpu(device){}
    Still(const Still&)=delete;
    Still& operator=(const Still&)=delete;
    ~Still(){
        if(download)SDL_ReleaseGPUTransferBuffer(gpu,download);
        if(texture)SDL_ReleaseGPUTexture(gpu,texture);
    }
    bool prepare(SDL_GPUTextureFormat format, Uint32 width, Uint32 height){
        w=width;h=height;pixelFormat=readback_format(format);
        if(!supported_extent(w,h))
            return SDL_SetError("Screenshot exceeds the 4096 x 2160 pixel budget");
        if(pixelFormat==SDL_PIXELFORMAT_UNKNOWN)
            return SDL_SetError("Screenshot requires an RGBA8 or BGRA8 SDR target");
        texture=canvas_target(gpu,format,w,h);
        if(!texture)return false;
        SDL_GPUTransferBufferCreateInfo info{};
        info.usage=SDL_GPU_TRANSFERBUFFERUSAGE_DOWNLOAD;info.size=w*h*4;
        download=SDL_CreateGPUTransferBuffer(gpu,&info);
        return download!=nullptr;
    }
    void copy_clean_frame(SDL_GPUCommandBuffer* cmd,SDL_GPUTexture* display) const {
        display_canvas(cmd,texture,display,w,h);
        download_frame(cmd);
    }
    void download_frame(SDL_GPUCommandBuffer* cmd) const {
        auto copy=SDL_BeginGPUCopyPass(cmd);
        SDL_GPUTextureRegion src{};src.texture=texture;src.w=w;src.h=h;src.d=1;
        SDL_GPUTextureTransferInfo dst{};dst.transfer_buffer=download;
        dst.pixels_per_row=w;dst.rows_per_layer=h;
        SDL_DownloadFromGPUTexture(copy,&src,&dst);
        SDL_EndGPUCopyPass(copy);
    }
    // Call after the frame's submission fence signals.
    fs::path save(const fs::path& root) const {
        auto pixels=SDL_MapGPUTransferBuffer(gpu,download,false);
        if(!pixels)return {};
        struct Unmap {
            SDL_GPUDevice* gpu;
            SDL_GPUTransferBuffer* download;
            ~Unmap(){SDL_UnmapGPUTransferBuffer(gpu,download);}
        } unmap{gpu,download};
        std::unique_ptr<SDL_Surface,decltype(&SDL_DestroySurface)> raw(
            SDL_CreateSurfaceFrom(int(w),int(h),pixelFormat,pixels,int(w*4)),SDL_DestroySurface);
        if(!raw)return {};
        std::unique_ptr<SDL_Surface,decltype(&SDL_DestroySurface)> rgb(
            SDL_ConvertSurface(raw.get(),SDL_PIXELFORMAT_RGB24),SDL_DestroySurface);
        if(!rgb)return {};
        std::error_code ec;
        fs::create_directories(root,ec);
        if(ec){SDL_SetError("Could not create the screenshot folder");return {};}
        SDL_Time timestamp=0;
        if(!SDL_GetCurrentTime(&timestamp))return {};
        for(int i=0;i<32;i++){
            const auto folder=root/("Still-"+std::to_string(timestamp)+"-"+std::to_string(i));
            if(!fs::create_directory(folder,ec)){
                if(ec){SDL_SetError("Could not reserve a new screenshot folder");return {};}
                continue;
            }
            const auto dest=folder/"PhiTrip.bmp", partial=folder/"PhiTrip.tmp";
            const auto utf8=partial.u8string();
            if(SDL_SaveBMP(rgb.get(),reinterpret_cast<const char*>(utf8.c_str()))){
                fs::rename(partial,dest,ec);
                if(!ec)return dest;
                SDL_SetError("Could not finalize the screenshot");
            }
            fs::remove(partial,ec);
            fs::remove(folder,ec);
            return {};
        }
        SDL_SetError("Could not reserve a unique screenshot name");
        return {};
    }
};
}

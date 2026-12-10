#pragma once
#include "performance.hpp"
#include <algorithm>
#include <array>
#include <fstream>
#include <limits>
#include <vector>

namespace trip::clip {
namespace fs=std::filesystem;
inline constexpr Uint32 width=640,height=360,fps=20,limit=100;
inline constexpr Uint32 bytes_per_frame=width*height*3,frame_bytes=8+bytes_per_frame;
inline constexpr Uint64 interval=1000000000ULL/fps;
inline constexpr Uint32 no_slot=std::numeric_limits<Uint32>::max();
struct Clock {
    Uint64 start{};
    Uint32 visited=no_slot;
    Uint32 due(Uint64 now) const {
        if(now<start||now-start>=limit*interval)return no_slot;
        const auto slot=Uint32((now-start)/interval);
        return visited==no_slot||slot>visited?slot:no_slot;
    }
    bool expired(Uint64 now) const {return now>=start&&now-start>=limit*interval;}
};
inline SDL_GPUBlitRegion fit(SDL_GPUTexture* dest,Uint32 w,Uint32 h){
    SDL_GPUBlitRegion r{};
    r.texture=dest;
    if(Uint64(w)*height>=Uint64(h)*width){r.w=width;r.h=std::max(1u,Uint32(Uint64(h)*width/w));}
    else {r.h=height;r.w=std::max(1u,Uint32(Uint64(w)*height/h));}
    r.x=(width-r.w)/2;r.y=(height-r.h)/2;
    return r;
}
// Video-only, uncompressed 24-bit DIB AVI. All offsets and memory are bounded.
class Writer {
    fs::path dir_,tmp_;
    std::ofstream out_;
    std::vector<Uint8> dib_;
    std::streamoff riff_,frames_,length_,movi_;
    Uint32 count_=0;
    void four(const char* s){out_.write(s,4);}
    void u16(Uint16 v){const char b[]{char(v&255),char(v>>8)};out_.write(b,2);}
    void u32(Uint32 v){u16(Uint16(v));u16(Uint16(v>>16));}
    std::streamoff offset(){return out_.tellp();}
    std::streamoff placeholder(){const auto p=offset();u32(0);return p;}
    void fix(std::streamoff p,Uint32 v){const auto end=offset();out_.seekp(p);u32(v);out_.seekp(end);}
    std::streamoff list(const char* type){four("LIST");auto p=placeholder();four(type);return p;}
    void end_list(std::streamoff p){fix(p,Uint32(offset()-p-4));}
public:
    Writer()=default;
    Writer(const Writer&)=delete;
    Writer& operator=(const Writer&)=delete;
    ~Writer(){
        if(out_.is_open())out_.close();
        if(!dir_.empty()){
            std::error_code ec;
            fs::remove(tmp_,ec);fs::remove(dir_,ec);
        }
    }
    Uint32 count()const{return count_;}
    Uint64 first_chunk()const{return Uint64(movi_+8);}
    bool open(const fs::path& root){
        std::error_code ec;
        fs::create_directories(root,ec);
        if(ec)return SDL_SetError("Cannot open the capture directory");
        SDL_Time t=0;
        if(!SDL_GetCurrentTime(&t))return false;
        for(int i=0;i<32&&dir_.empty();++i){
            auto p=root/("Clip-"+std::to_string(t)+"-"+std::to_string(i));
            if(fs::create_directory(p,ec))dir_=std::move(p);
            else if(ec)return SDL_SetError("Cannot reserve a clip folder");
        }
        if(dir_.empty())return SDL_SetError("No unique clip name");
        tmp_=dir_/"PhiTrip.partial";
        out_.open(tmp_,std::ios::binary|std::ios::out);
        if(!out_)return SDL_SetError("Cannot create temporary clip");
        dib_.resize(bytes_per_frame);
        four("RIFF");riff_=placeholder();four("AVI ");
        const auto hdrl=list("hdrl");
        four("avih");u32(56);u32(Uint32(interval/1000));u32(frame_bytes*fps);u32(0);u32(0x10);
        frames_=placeholder();u32(0);u32(1);u32(bytes_per_frame);u32(width);u32(height);
        for(int i=0;i<4;++i)u32(0);
        const auto strl=list("strl");
        four("strh");u32(56);four("vids");four("DIB ");u32(0);u16(0);u16(0);u32(0);
        u32(1);u32(fps);u32(0);length_=placeholder();u32(bytes_per_frame);u32(0xffffffffu);u32(0);
        u16(0);u16(0);u16(Uint16(width));u16(Uint16(height));
        four("strf");u32(40);u32(40);u32(width);u32(height);u16(1);u16(24);u32(0);
        u32(bytes_per_frame);u32(0);u32(0);u32(0);u32(0);
        end_list(strl);end_list(hdrl);
        movi_=list("movi");
        return out_.good()||SDL_SetError("Cannot write clip header");
    }
    bool append(const Uint8* rgba,bool bgra) {
        if(!rgba||!out_||count_>=limit)return SDL_SetError("Invalid clip frame or clip limit reached");
        for(Uint32 y=0;y<height;++y){
            const auto* from=rgba+(height-1-y)*width*4;
            auto* to=dib_.data()+y*width*3;
            for(Uint32 x=0;x<width;++x,from+=4,to+=3){
                to[0]=from[bgra?0:2];to[1]=from[1];to[2]=from[bgra?2:0];
            }
        }
        four("00db");u32(bytes_per_frame);
        out_.write(reinterpret_cast<const char*>(dib_.data()),bytes_per_frame);
        if(!out_)return SDL_SetError("Cannot write clip frame");
        ++count_;return true;
    }
    fs::path finish(){
        if(!out_||!count_){SDL_SetError("No complete clip frames");return {};}
        end_list(movi_);four("idx1");u32(16*count_);
        for(Uint32 i=0;i<count_;++i){four("00db");u32(0x10);u32(4+i*frame_bytes);u32(bytes_per_frame);}
        fix(riff_,Uint32(offset()-8));fix(frames_,count_);fix(length_,count_);
        out_.close();
        if(!out_){SDL_SetError("Cannot finalize the clip");return {};}
        std::error_code ec;
        const auto dest=dir_/"PhiTrip.avi";
        fs::rename(tmp_,dest,ec);
        if(ec){SDL_SetError("Cannot publish the clip");return {};}
        dir_.clear();return dest;
    }
};

inline void read_frame(performance::Still& read,SDL_GPUCommandBuffer* cmd,SDL_GPUTexture* clean,Uint32 w,Uint32 h){
    // Clear the entire target first, so the unused bars never retain pixels.
    SDL_GPUColorTargetInfo clear{};
    clear.texture=read.texture;clear.load_op=SDL_GPU_LOADOP_CLEAR;
    clear.store_op=SDL_GPU_STOREOP_STORE;clear.clear_color={0,0,0,1};
    SDL_EndGPURenderPass(SDL_BeginGPURenderPass(cmd,&clear,1,nullptr));
    SDL_GPUBlitInfo b{};
    b.source.texture=clean;b.source.w=w;b.source.h=h;
    b.destination=fit(read.texture,w,h);b.load_op=SDL_GPU_LOADOP_LOAD;
    b.filter=SDL_GPU_FILTER_LINEAR;SDL_BlitGPUTexture(cmd,&b);
    read.download_frame(cmd);
}
inline bool write_frame(const performance::Still& read,Writer& writer){
    auto* mapped=static_cast<const Uint8*>(SDL_MapGPUTransferBuffer(read.gpu,read.download,false));
    if(!mapped)return false;
    const bool ok=writer.append(mapped,read.pixelFormat==SDL_PIXELFORMAT_BGRA32);
    SDL_UnmapGPUTransferBuffer(read.gpu,read.download);return ok;
}
}

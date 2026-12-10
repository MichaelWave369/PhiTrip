#include "mp4.hpp"
#ifdef _WIN32
#include "clip.hpp"

#ifndef NOMINMAX
#define NOMINMAX
#endif
#include <windows.h>
#include <mfapi.h>
#include <mfidl.h>
#include <mfreadwrite.h>
#include <wrl/client.h>
#include <array>
#include <cstdio>
#include <cstring>
#include <stdexcept>
#include <vector>

namespace trip::mp4 {
namespace {
namespace fs=std::filesystem;
using Microsoft::WRL::ComPtr;
using namespace trip::clip;
void check(HRESULT hr,const char* stage){
    if(FAILED(hr)){
        char code[16]{};
        std::snprintf(code,sizeof code,"0x%08lX",static_cast<unsigned long>(hr));
        throw std::runtime_error(std::string(stage)+" ("+code+")");
    }
}
struct SystemLibrary {
    HMODULE handle;
    explicit SystemLibrary(const wchar_t* name):handle(LoadLibraryExW(name,nullptr,LOAD_LIBRARY_SEARCH_SYSTEM32)){
        if(!handle)throw std::runtime_error("Windows Media Foundation components are unavailable");
    }
    ~SystemLibrary(){FreeLibrary(handle);}
};
struct Apartment {
    Apartment(){check(CoInitializeEx(nullptr,COINIT_MULTITHREADED),"COM initialization");}
    ~Apartment(){CoUninitialize();}
};
struct MediaFoundation {
    MediaFoundation(){check(MFStartup(MF_VERSION,MFSTARTUP_LITE),"Windows Media Foundation startup");}
    ~MediaFoundation(){MFShutdown();}
};
struct Staging {
    fs::path dir;
    fs::path file;
    explicit Staging(const fs::path& parent):dir(parent/".phitrip-mp4-work"),file(dir/"encode.mp4"){
        std::error_code ec;
        if(!fs::create_directory(dir,ec))throw std::runtime_error("MP4 staging folder unavailable");
    }
    ~Staging(){std::error_code ec;fs::remove(file,ec);fs::remove(dir,ec);}
};
Uint32 le32(const char* d) {
    return Uint32(Uint8(d[0]))|(Uint32(Uint8(d[1]))<<8)|(Uint32(Uint8(d[2]))<<16)|(Uint32(Uint8(d[3]))<<24);
}
void expect(bool ok,const char* what){if(!ok)throw std::runtime_error(what);}
ComPtr<IMFMediaType> video_type(const GUID& subtype){
    ComPtr<IMFMediaType> t;
    check(MFCreateMediaType(t.GetAddressOf()),"Media type");
    check(t->SetGUID(MF_MT_MAJOR_TYPE,MFMediaType_Video),"Video stream");
    check(t->SetGUID(MF_MT_SUBTYPE,subtype),"Video subtype");
    check(t->SetUINT32(MF_MT_INTERLACE_MODE,MFVideoInterlace_Progressive),"Progressive");
    check(MFSetAttributeSize(t.Get(),MF_MT_FRAME_SIZE,width,height),"Frame size");
    check(MFSetAttributeRatio(t.Get(),MF_MT_FRAME_RATE,fps,1),"Frame rate");
    check(MFSetAttributeRatio(t.Get(),MF_MT_PIXEL_ASPECT_RATIO,1,1),"Pixel aspect ratio");
    check(t->SetUINT32(MF_MT_YUV_MATRIX,MFVideoTransferMatrix_BT601),"Color matrix");
    check(t->SetUINT32(MF_MT_VIDEO_NOMINAL_RANGE,MFNominalRange_16_235),"Color range");
    return t;
}
// PhiTrip's AVI is bottom-up BGR. Convert to top-down studio-range BT.601 NV12.
void nv12(const Uint8* bgr,Uint8* out){
    auto q=[](int v,int low,int high){return Uint8(std::clamp(v,low,high));};
    for(Uint32 y=0;y<height;y+=2)for(Uint32 x=0;x<width;x+=2){
        int sr=0,sg=0,sb=0;
        for(Uint32 j=0;j<2;++j)for(Uint32 i=0;i<2;++i){
            const auto* p=bgr+((height-1-y-j)*width+x+i)*3;
            int b=p[0],g=p[1],r=p[2];
            sb+=b;sg+=g;sr+=r;
            out[(y+j)*width+x+i]=q(16+(66*r+129*g+25*b+128)/256,16,235);
        }
        auto* uv=out+width*height+(y/2)*width+x;
        uv[0]=q((131072-38*sr-74*sg+112*sb+512)/1024,16,240);
        uv[1]=q((131072+112*sr-94*sg-18*sb+512)/1024,16,240);
    }
}
}
Result export_clip(const std::filesystem::path& avi,std::uint32_t count,std::uint64_t first){
    try {
        expect(avi.filename()==L"PhiTrip.avi"&&count>0&&count<=limit&&first>=16&&first<=4096,"Invalid PhiTrip clip reference");
        std::ifstream in(avi,std::ios::binary|std::ios::ate);
        const auto total=first+std::uint64_t(count)*frame_bytes+8+std::uint64_t(count)*16;
        expect(in&&in.tellg()==std::streamoff(total),"AVI size changed or input is missing");
        std::array<char,12> signature{};
        in.seekg(0);in.read(signature.data(),signature.size());
        expect(in&&std::memcmp(signature.data(),"RIFF",4)==0&&
               le32(signature.data()+4)==total-8&&std::memcmp(signature.data()+8,"AVI ",4)==0,"Invalid AVI header");
        in.seekg(std::streamoff(first)-4);in.read(signature.data(),4);
        expect(in&&std::memcmp(signature.data(),"movi",4)==0,"Invalid AVI frame region");
        const auto target=avi.parent_path()/"PhiTrip.mp4";
        std::error_code ec;
        expect(!fs::exists(target,ec)&&!ec,"MP4 already exists or output is unavailable");
        Staging stage(avi.parent_path());
        SystemLibrary mediaPlatform(L"mfplat.dll"),mediaWriter(L"mfreadwrite.dll");
        Apartment apartment;
        MediaFoundation mf;
        ComPtr<IMFSinkWriter> writer;
        check(MFCreateSinkWriterFromURL(stage.file.c_str(),nullptr,nullptr,writer.GetAddressOf()),"MP4 writer");
        auto out=video_type(MFVideoFormat_H264);
        check(out->SetUINT32(MF_MT_AVG_BITRATE,2500000),"Target bitrate");
        DWORD stream{};
        check(writer->AddStream(out.Get(),&stream),"H.264 stream");
        auto input=video_type(MFVideoFormat_NV12);
        check(writer->SetInputMediaType(stream,input.Get(),nullptr),"NV12 input");
        check(writer->BeginWriting(),"Begin MP4");
        std::vector<Uint8> bgr(bytes_per_frame);
        constexpr DWORD nv_size=width*height*3/2;
        constexpr LONGLONG duration=10000000LL/fps;
        for(Uint32 i=0;i<count;++i){
            std::array<char,8> chunk{};
            in.read(chunk.data(),chunk.size());
            expect(in&&std::memcmp(chunk.data(),"00db",4)==0&&le32(chunk.data()+4)==bytes_per_frame,"Invalid AVI frame");
            in.read(reinterpret_cast<char*>(bgr.data()),bgr.size());
            expect(bool(in),"Truncated AVI payload");
            ComPtr<IMFMediaBuffer> buffer;
            check(MFCreateMemoryBuffer(nv_size,buffer.GetAddressOf()),"NV12 buffer");
            BYTE* pixels=nullptr;
            check(buffer->Lock(&pixels,nullptr,nullptr),"Map NV12 buffer");
            nv12(bgr.data(),pixels);
            check(buffer->Unlock(),"Unmap NV12 buffer");
            check(buffer->SetCurrentLength(nv_size),"NV12 payload size");
            ComPtr<IMFSample> sample;
            check(MFCreateSample(sample.GetAddressOf()),"Video sample");
            check(sample->AddBuffer(buffer.Get()),"Video sample buffer");
            check(sample->SetSampleTime(i*duration),"Sample timestamp");
            check(sample->SetSampleDuration(duration),"Sample duration");
            check(writer->WriteSample(stream,sample.Get()),"Encode frame");
        }
        in.read(signature.data(),8);
        expect(in&&std::memcmp(signature.data(),"idx1",4)==0&&le32(signature.data()+4)==count*16,"Invalid AVI final index");
        check(writer->Finalize(),"Finalize MP4");
        writer.Reset();
        const auto bytes=fs::file_size(stage.file,ec);
        expect(!ec&&bytes>0&&bytes<=8*1024*1024,"MP4 staging size outside expected bounds");
        // Windows MoveFileW never overwrites a destination, even if it appeared during the encode.
        if(!MoveFileW(stage.file.c_str(),target.c_str()))throw std::runtime_error("Could not publish MP4 without replacement");
        return {target,{}};
    }catch(const std::exception& e){return {{},e.what()};}
}
}
#else
namespace trip::mp4 {
Result export_clip(const std::filesystem::path&,std::uint32_t,std::uint64_t){
    return {{},"Windows Media Foundation export is unavailable"};
}
}
#endif

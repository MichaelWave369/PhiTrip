// Included inside main.cpp's private namespace after the pipeline helpers.
struct DeckGpu {
    SDL_GPUTexture* texture=nullptr;
    SDL_GPUTransferBuffer* transfer=nullptr;
    SDL_GPUSampler* sampler=nullptr;
    SDL_GPUGraphicsPipeline* pipeline=nullptr;
    std::string cached;
    void release(SDL_GPUDevice* gpu){
        if(texture)SDL_ReleaseGPUTexture(gpu,texture);
        if(transfer)SDL_ReleaseGPUTransferBuffer(gpu,transfer);
        if(sampler)SDL_ReleaseGPUSampler(gpu,sampler);
        if(pipeline)SDL_ReleaseGPUGraphicsPipeline(gpu,pipeline);
        texture=nullptr;transfer=nullptr;sampler=nullptr;pipeline=nullptr;cached.clear();
    }
    bool prepare(App& a){
        if(texture&&transfer&&sampler&&pipeline)return true;
        release(a.gpu);
        SDL_GPUTextureCreateInfo tex{};
        tex.type=SDL_GPU_TEXTURETYPE_2D;
        tex.format=SDL_GPU_TEXTUREFORMAT_R8G8B8A8_UNORM;
        tex.usage=SDL_GPU_TEXTUREUSAGE_SAMPLER;
        tex.width=trip::deck::width;tex.height=trip::deck::height;
        tex.layer_count_or_depth=1;tex.num_levels=1;tex.sample_count=SDL_GPU_SAMPLECOUNT_1;
        texture=SDL_CreateGPUTexture(a.gpu,&tex);
        SDL_GPUTransferBufferCreateInfo x{};
        x.usage=SDL_GPU_TRANSFERBUFFERUSAGE_UPLOAD;x.size=tex.width*tex.height*4;
        transfer=SDL_CreateGPUTransferBuffer(a.gpu,&x);
        SDL_GPUSamplerCreateInfo si{};
        si.min_filter=si.mag_filter=SDL_GPU_FILTER_NEAREST;
        si.mipmap_mode=SDL_GPU_SAMPLERMIPMAPMODE_NEAREST;
        si.address_mode_u=si.address_mode_v=si.address_mode_w=SDL_GPU_SAMPLERADDRESSMODE_CLAMP_TO_EDGE;
        sampler=SDL_CreateGPUSampler(a.gpu,&si);
        if(!texture||!transfer||!sampler){release(a.gpu);return false;}
        pipeline=create_pipeline(a,true,true);
        return true;
    }
    bool draw(App& a,SDL_GPUCommandBuffer* cmd,SDL_GPUTexture* dest,trip::deck::Layout box,
              const trip::deck::Look& look,int selected,int bpm,std::string_view notice,
              bool evolving=false,unsigned pace=1,unsigned slot=0,
              const trip::syn::Matrix* matrix=nullptr,int matrixRow=0,int matrixCol=0,bool audioActive=false,
              const std::array<std::string,6>* dnaRows=nullptr,std::string_view dnaNotice={}){
        using namespace trip::deck;
        if(box.w<1||box.h<1)return true;
        if(!prepare(a))return false;
        std::string signature=encode(look)+std::to_string(selected)+":"+std::to_string(bpm)+":"+std::string(notice)+":"+
          std::to_string(evolving)+":"+std::to_string(pace)+":"+std::to_string(slot);
        if(matrix)signature="matrix:"+matrix->signature(matrixRow,matrixCol)+char('0'+audioActive);
        if(dnaRows){
            signature="dna:"+std::to_string(selected)+":"+std::string(dnaNotice);
            for(const auto& v:*dnaRows)signature+=":"+v;
        }
        if(signature!=cached){
            std::unique_ptr<SDL_Surface,decltype(&SDL_DestroySurface)> surface(
                SDL_CreateSurface(width,height,SDL_PIXELFORMAT_RGBA32),SDL_DestroySurface);
            if(!surface)return false;
            std::unique_ptr<SDL_Renderer,decltype(&SDL_DestroyRenderer)> renderer(
                SDL_CreateSoftwareRenderer(surface.get()),SDL_DestroyRenderer);
            if(!renderer)return false;
            auto r=renderer.get();
            auto ink=[&](Uint8 red,Uint8 green,Uint8 blue,Uint8 alpha=255){SDL_SetRenderDrawColor(r,red,green,blue,alpha);};
            SDL_SetRenderDrawBlendMode(r,SDL_BLENDMODE_NONE);
            ink(12,15,27,225);if(!SDL_RenderClear(r))return false;
            ink(123,240,231);
            if(dnaRows){
                if(!SDL_RenderDebugText(r,12,11,"PHITRIP / VISUAL DNA"))return false;
                ink(200,205,221);
                if(!SDL_RenderDebugText(r,12,35,"F7 CLOSE / ARROWS + ENTER OR CLICK"))return false;
                if(!SDL_RenderDebugText(r,12,59,"CHOOSE TWO SAVED FAVORITE SLOTS"))return false;
                for(int row=0;row<int(dnaRows->size());row++){
                    float y=93.f+35.f*row;
                    if(row==selected){
                        ink(37,82,87,246);SDL_FRect rect{8,y-4,width-16.f,23.f};
                        if(!SDL_RenderFillRect(r,&rect))return false;
                    }
                    ink(232,236,244);
                    if(!SDL_RenderDebugText(r,12,y,trip::dna::labels[row]))return false;
                    ink(132,234,220);
                    if(!SDL_RenderDebugText(r,175,y,(*dnaRows)[row].c_str()))return false;
                }
                ink(255,201,127);
                if(!SDL_RenderDebugText(r,12,329,std::string(dnaNotice).c_str()))return false;
                if(!SDL_RenderDebugText(r,12,360,"SAVING NEVER REPLACES A FAVORITE"))return false;
                if(!SDL_RenderDebugText(r,12,387,"SEED AND BOTH PARENTS ARE KEPT"))return false;
            }else if(matrix){
                using namespace trip::syn;
                if(!SDL_RenderDebugText(r,12,11,"PHITRIP / SYNESTHESIA"))return false;
                ink(200,205,221);
                if(!SDL_RenderDebugText(r,12,31,"F5 CLOSE  /  F6 CLASSIC OR CUSTOM"))return false;
                if(!SDL_RenderDebugText(r,12,52,"ARROWS + ENTER / CLICK TO SET"))return false;
                if(!SDL_RenderDebugText(r,12,72,audioActive?"AUDIO ACTIVE":"A: ENABLE PLAYBACK AUDIO"))return false;
                for(int c=0;c<cols;c++){
                    if(!SDL_RenderDebugText(r,cellX+c*cellW+4,99,targets[c]))return false;
                }
                for(int j=0;j<rows;j++){
                    ink(232,236,244);
                    if(!SDL_RenderDebugText(r,12,cellY+j*cellH+11,sources[j]))return false;
                    for(int c=0;c<cols;c++){
                        bool selected=j==matrixRow&&c==matrixCol;
                        auto amount=matrix->cells[j][c];
                        if(selected)ink(159,103,50);
                        else if(amount>0)ink(38,71+Uint8(amount*14),85);
                        else ink(26,31,48);
                        SDL_FRect rect{cellX+c*cellW,cellY+j*cellH,cellW-3,cellH-4};
                        if(!SDL_RenderFillRect(r,&rect))return false;
                        ink(241,247,250);
                        if(!SDL_RenderDebugText(r,rect.x+7,rect.y+11,strengths[amount]))return false;
                    }
                }
                ink(132,234,220);
                if(!SDL_RenderDebugText(r,12,326,matrix->custom?"MODE: CUSTOM MATRIX":"MODE: CLASSIC (MATRIX BYPASSED)"))return false;
                if(!SDL_RenderDebugText(r,12,352,"T ENABLES TRAILS / N MUTES BEAT"))return false;
                if(!SDL_RenderDebugText(r,12,373,"SHIFT+ENTER / SHIFT+CLICK REVERSE"))return false;
                if(!SDL_RenderDebugText(r,12,394,"ROUTES ARE CURRENT SESSION ONLY"))return false;
            }else{
            if(!SDL_RenderDebugText(r,12,11,"PHITRIP / CONTROL DECK"))return false;
            ink(200,205,221);
            if(!SDL_RenderDebugText(r,12,27,"TAB CLOSE  /  ARROWS OR CLICK"))return false;
            auto status=notice.empty()?(bpm>0?"Tempo estimate: "+std::to_string(bpm)+" BPM":"A: playback audio  /  X: surprise me"):std::string(notice);
            if(!SDL_RenderDebugText(r,12,43,status.c_str()))return false;
            for(int i=0;i<rowCount;i++){
                const float y=float(rowY+i*rowH);
                if(i==selected){
                    ink(37,82,87,246);SDL_FRect bar{7,y,width-14.f,float(rowH)};
                    if(!SDL_RenderFillRect(r,&bar))return false;
                }
                ink(232,236,244);
                if(i<int(fields.size())){
                    if(!SDL_RenderDebugText(r,12,y+4,fields[i].label))return false;
                    auto v=value(look,i);
                    ink(132,234,220);
                    if(!SDL_RenderDebugText(r,168,y+4,v.c_str()))return false;
                }else{
                    ink(255,201,127);
                    unsigned which=unsigned(i-fields.size());
                    if(!SDL_RenderDebugText(r,12,y+4,actions[which]))return false;
                    std::string v;
                    if(which==3)v=evolving?"On":"Off";
                    if(which==4)v=trip::canvas::paces[pace];
                    if(which==5)v=std::to_string(slot+1)+"/9";
                    if(!v.empty()&&!SDL_RenderDebugText(r,192,y+4,v.c_str()))return false;
                }
            }
            }
            if(!SDL_RenderPresent(r))return false;
            auto* bytes=static_cast<Uint8*>(SDL_MapGPUTransferBuffer(a.gpu,transfer,true));
            if(!bytes)return false;
            for(int y=0;y<height;y++)std::memcpy(bytes+y*width*4,
                 static_cast<const Uint8*>(surface->pixels)+y*surface->pitch,width*4);
            SDL_UnmapGPUTransferBuffer(a.gpu,transfer);
            SDL_GPUTextureTransferInfo src{};src.transfer_buffer=transfer;src.pixels_per_row=width;src.rows_per_layer=height;
            SDL_GPUTextureRegion dst{};dst.texture=texture;dst.w=width;dst.h=height;dst.d=1;
            auto copy=SDL_BeginGPUCopyPass(cmd);
            SDL_UploadToGPUTexture(copy,&src,&dst,true);
            SDL_EndGPUCopyPass(copy);
            cached=std::move(signature);
        }
        SDL_GPUColorTargetInfo t{};t.texture=dest;t.load_op=SDL_GPU_LOADOP_LOAD;t.store_op=SDL_GPU_STOREOP_STORE;
        auto pass=SDL_BeginGPURenderPass(cmd,&t,1,nullptr);
        SDL_GPUViewport view{box.x,box.y,box.w,box.h,0,1};
        SDL_SetGPUViewport(pass,&view);
        SDL_BindGPUGraphicsPipeline(pass,pipeline);
        SDL_GPUTextureSamplerBinding bindings[]{{texture,sampler},{texture,sampler}};
        SDL_BindGPUFragmentSamplers(pass,0,bindings,2);
        alignas(16) float params[8]{box.w,box.h,box.x,box.y,0,0,-1,0};
        SDL_PushGPUFragmentUniformData(cmd,0,params,sizeof params);
        SDL_DrawGPUPrimitives(pass,3,1,0,0);
        SDL_EndGPURenderPass(pass);
        return true;
    }
};
std::filesystem::path preset_path(){
    const char* p=SDL_GetPrefPath("PHI369 Labs","PhiTrip");
    if(!p)return {};
    auto result=std::filesystem::u8path(p)/"visual-preset.phitrip";
    SDL_free(const_cast<char*>(p));return result;
}
bool write_recipe(std::string_view data,const std::filesystem::path& p){
    if(p.empty())return false;
    const auto tmp=p.parent_path()/("visual-preset-"+std::to_string(SDL_GetTicksNS())+".tmp");
    const auto source=tmp.u8string(),target=p.u8string();
    auto from=reinterpret_cast<const char*>(source.c_str());
    const bool ok=SDL_SaveFile(from,data.data(),data.size()) &&
        SDL_RenamePath(from,reinterpret_cast<const char*>(target.c_str()));
    if(!ok)SDL_RemovePath(from);
    return ok;
}
bool save_preset(const trip::deck::Look& look,const std::filesystem::path& p=preset_path()){
    return write_recipe(trip::deck::encode(look),p);
}
template<class Decode>
bool read_recipe(const std::filesystem::path& p,Decode decode){
    if(p.empty())return false;
    std::ifstream in(p,std::ios::binary);
    if(!in)return false;
    std::array<char,641> bytes{};
    in.read(bytes.data(),bytes.size());
    return in.eof()&&!in.bad()&&decode(std::string_view(bytes.data(),size_t(in.gcount())));
}
bool load_preset(trip::deck::Look& look,const std::filesystem::path& p=preset_path()){
    return read_recipe(p,[&](auto s){return trip::deck::decode(s,look);});
}
std::filesystem::path canvas_path(unsigned slot,const std::filesystem::path& legacy){
    auto name=trip::canvas::slot_name(slot);
    if(name.empty()||legacy.empty())return {};
    return legacy.parent_path()/name;
}
bool save_favorite(const trip::canvas::Favorite& f,unsigned slot,const std::filesystem::path& legacy=preset_path()){
    return write_recipe(trip::canvas::encode(f),canvas_path(slot,legacy));
}
bool load_favorite(trip::canvas::Favorite& f,unsigned slot,const std::filesystem::path& legacy=preset_path()){
    const auto p=canvas_path(slot,legacy);
    if(p.empty())return false;
    std::error_code error;
    const bool present=std::filesystem::exists(p,error);
    if(error)return false;
    if(!present&&slot==0){
        trip::canvas::Favorite old;
        if(load_preset(old.look,legacy)){f=old;return true;}
        return false;
    }
    return read_recipe(p,[&](auto s){return trip::dna::decode_favorite(s,f);});
}
std::optional<unsigned> save_dna(const trip::dna::Record& r,const std::filesystem::path& legacy=preset_path()){
    if(legacy.empty())return {};
    const auto data=trip::dna::encode(r);
    const auto temp=legacy.parent_path()/("dna-work-"+std::to_string(SDL_GetTicksNS())+".tmp");
    {
        // Never truncate an existing temp file. Publish only a complete, closed file.
        std::ofstream file(temp,std::ios::binary|std::ios::out|std::ios::noreplace);
        if(!file)return {};
        file.write(data.data(),std::streamsize(data.size()));
        file.close();
        if(!file){std::error_code ec;std::filesystem::remove(temp,ec);return {};}
    }
    std::optional<unsigned> saved;
    // Reserve slot 1 for the legacy fallback, including a legacy path we cannot inspect.
    for(unsigned slot=1;slot<trip::canvas::slots;slot++){
        const auto p=canvas_path(slot,legacy);
        if(p.empty())break;
        std::error_code ec;
        // Atomic no-replace publication on filesystems supporting hard links.
        std::filesystem::create_hard_link(temp,p,ec);
        if(!ec){saved=slot;break;}
        if(ec!=std::errc::file_exists)break;
    }
    std::error_code ec;
    std::filesystem::remove(temp,ec);
    return saved;
}

#include "core.hpp"
#include "dna.hpp"
#include "timeweaver.hpp"
#include "touch.hpp"
#include "holographic.hpp"
#include "synesthesia.hpp"
#include "deck.hpp"
#include "living.hpp"
#include "canvas.hpp"
#include "immersion.hpp"
#include "audio_dsp.hpp"
#include <iostream>
#include <cstdlib>
void check(bool result){if(!result){std::cerr<<"test failed\n";std::exit(1);}}
int main(){
    using namespace trip;
    check(timeline(0).a==0 && timeline(0).blend==0);
    check(timeline(30).blend==0);
    check(timeline(33).blend==.5f);
    check(timeline(36).a==1 && timeline(36).blend==0);
    check(timeline(323).b==0);
    check(timeline(324).a==0);
    check(timeline(-1).a==0 && timeline(INFINITY).a==0);
    check(timeline(1000,8).a==8 && timeline(1000,8).b==8);
    char name[]="PhiTrip", scene[]="--scene", nine[]="9", fps[]="--fps", bad[]="0", saver[]="/s";
    char* args[]={name,saver,scene,nine}; Options o;
    check(parse(4,args,o)&&o.mode==Mode::saver&&o.fullscreen&&o.fps==30&&o.scene==8);
    char* invalid[]={name,fps,bad}; check(!parse(3,invalid,o));
    char* missing[]={name,scene};check(!parse(2,missing,o));
    char trail[]="--trails", frames[]="--frames", twelve[]="12", preview[]="/p:7";
    char* optin[]={name,trail};Options t;
    check(parse(2,optin,t)&&t.trails&&t.scene==-1);
    char* smoke[]={name,trail,frames,twelve};Options v;
    check(parse(4,smoke,v)&&v.mode==Mode::test&&v.frames==12&&v.trails);
    char* refuse[]={name,saver,frames,twelve,trail};Options x;
    check(!parse(5,refuse,x));
    char* refusePreview[]={name,trail,preview};Options y;
    check(!parse(3,refusePreview,y));
    check(!Options{}.trails);
    for(char numeral='1';numeral<='9';numeral++){
        char index[]={numeral,0};
        char* selected[]={name,trail,scene,index};
        Options m;
        check(parse(4,selected,m)&&m.trails&&m.scene==numeral-'1'&&m.mode==Mode::live);
    }
    check(toggle_bank(classic_auto)==worlds_auto && toggle_bank(10)==classic_auto);
    check(bank_pick(worlds_auto,0)==9 && bank_pick(9,2)==11 && bank_pick(10,3)==12 && bank_pick(10,4)==10);
    check(next_in_bank(8)==0 && next_in_bank(11)==12 && next_in_bank(12)==9 && bank_auto(11)==worlds_auto);
    check(timeline(0,worlds_auto).a==9 && timeline(33,worlds_auto).b==10);
    check(timeline(105,worlds_auto).b==12 && timeline(108,worlds_auto).a==12 && timeline(144,worlds_auto).a==9);
    check(timeline(108).a==3 && timeline(0,11).a==11);
    char lastWorld[]="13", beyondWorld[]="14"; char* maxScene[]={name,scene,lastWorld};
    Options world; check(parse(3,maxScene,world)&&world.scene==12);
    maxScene[2]=beyondWorld; check(!parse(3,maxScene,world));
    trip::deck::Look newLook,newCopy;newLook.scene=worlds_auto;newLook.mix=11;
    check(trip::deck::decode(trip::deck::encode(newLook),newCopy)&&newCopy==newLook);
    std::cout<<"New Worlds: bank, wrap, empty slots, CLI and recipe roundtrip passed\n";
    {
        namespace syn=trip::syn;
        syn::Matrix m;
        syn::Inputs signal{1,1,1,1,1};
        check(syn::route(m,signal)==std::array<float,syn::cols>{});
        Uniforms u{};u.audio_bass=.8f;float half=.4f,glow=0;
        syn::apply(m,signal,u,half,glow);
        check(u.audio_bass==.8f&&u.zoom==1&&half==.4f&&glow==0);
        m.custom=true;
        for(auto& row:m.cells)row.fill(0);
        m.cycle_cell(0,0,-1);m.cycle_cell(4,0,-1);m.cycle_cell(-1,0);
        auto out=syn::route(m,signal);check(out[0]==1&&out[1]==0);
        signal[0]=NAN;signal[4]=INFINITY;check(syn::route(m,signal)[0]==0);
        auto cell=syn::hit(syn::cellX+5*syn::cellW+1,syn::cellY+4*syn::cellH+1);
        check(cell.row==4&&cell.col==5&&syn::hit(1,1).row==-1);
        syn::Envelope env;
        env.tick({1,0,0,0,0},.05f,true,false);
        float a=env.value[0];check(a>.63f&&a<.64f);
        env.tick({},.05f,true,true);check(env.value[0]==a);
        env.tick({},.05f,true,false);check(env.value[0]<a&&env.value[0]>.49f);
        env.tick({},.05f,false,true);check(env.value==syn::Inputs{});
        trip::audio::Reading r{};r.rhythm.pulse=.9f;
        check(syn::read(r,0,false)[3]==0&&syn::read(r,0,true)[3]==.9f);
        std::cout<<"Synesthesia: classic bypass, routing, hit bounds, smoothing, pause and audio-off reset passed.\n";
    }
    {
        dna::Record r; r.family.seed=0xfedcba98u;r.family.slotA=2;r.family.slotB=6;
        r.family.a.look.scene=11;r.family.a.look.speed=2;r.family.a.look.symmetry=4;r.family.a.layer=living::Style::dye_flow;
        r.family.b.look.scene=4;r.family.b.look.speed=38;r.family.b.look.palette=5;
        std::array<bool,10> hues{};
        for(unsigned i=0;i<dna::children;i++){
            r.index=i;
            auto original=r;auto kid=dna::child(r);check(r==original);
            check(!hues[kid.look.hue]);hues[kid.look.hue]=true;
            check(kid.look.scene==(i%2?4:11)&&kid.look.palette==(i%2?0:5));
            dna::Record reopened;
            check(dna::decode(dna::encode(r),reopened)&&reopened==r&&dna::child(reopened)==kid);
            canvas::Favorite f;check(dna::decode_favorite(dna::encode(r),f)&&f==kid);
            check(!dna::decode(dna::encode(r)+"garbage",reopened)&&reopened==r);
        }
        r.family.slotB=r.family.slotA;dna::Record out;check(!dna::decode(dna::encode(r),out));
        std::cout<<"Visual DNA: nine deterministic children, bounded lineage and malformed refusal passed.\n";
    }
    {
        weaver::Clocks c;
        auto standard=c.slice(.05,false);
        check(standard.schedule==.05&&standard.scene==.05&&standard.living==.05);
        c.step_scene(1);
        auto reverse=c.slice(.05,false);
        check(reverse.scene==-.05&&reverse.schedule==.05&&reverse.living==.05);
        c.step_living(1);
        auto frozen=c.slice(.05,false);
        check(frozen.living==0&&frozen.scene==-.05&&c.living_held());
        c.step_scene(1);c.step_living(1);
        auto split=c.slice(.06,false);
        check(split.scene==0&&split.living==.03&&split.schedule==.06);
        c.step_scene(1);c.step_living(1);
        auto scaled=c.slice(12,false);
        check(scaled.scene==.05&&scaled.living==.2&&scaled.schedule==.1);
        auto paused=c.slice(.05,true);
        check(paused.scene==0&&paused.living==0&&paused.schedule==0);
        check(c.slice(NAN,false).scene==0&&c.slice(-1,false).living==0);
        c.step_scene(-1);check(c.slice(.1,false).scene==0);
        std::cout<<"Timeweaver: reversible scene clock, independent living clock, forward dwell and full pause passed.\n";
    }
    {
        auto p=touch::normalize(960,270,1920,1080);
        check(p&&p->x==.5f&&p->y==.25f);
        check(!touch::normalize(1920,0,1920,1080)&&!touch::normalize(-1,0,100,100)
              &&!touch::normalize(NAN,0,100,100)&&!touch::normalize(0,0,0,100));
        check(touch::pack({0,0})==1&&touch::pack({1,1})==1048576&&touch::pack({-1,0})==0);
        Uniforms u{};u.resolution[0]=1920;u.resolution[1]=1080;
        touch::Input fx;fx.click(*p,true);fx.uniforms(u);check(u.touches[0][3]==0&&!fx.held);
        fx.toggle();fx.click(*p,false);check(!fx.held);
        for(unsigned i=0;i<9;i++)fx.click({.1f*float(i),.25f},true);
        check(fx.next==1&&fx.held&&fx.brush_uniform(u)==0);
        fx.motion(*p,true);auto projected=touch::dye_uv(*p,u);
        check(projected.x==p->x&&projected.y==p->y&&fx.brush_uniform(u)==touch::pack(projected));
        auto before=fx.pulses[0].age;fx.tick(.10f,true);check(fx.pulses[0].age==before);
        fx.cancel_drag();check(!fx.held&&fx.brush_uniform(u)==0);
        for(int i=0;i<13;i++)fx.tick(.1f,false);
        fx.uniforms(u);check(u.touches[0][3]==0);
        fx.toggle();check(!fx.enabled&&fx.next==0);
        std::cout<<"Touch Reality: opt-in, render-normalized bounds, ring limits, pause, expiry and release passed.\n";
    }
    {
        holo::Orbit camera;Uniforms base{};
        camera.move(120,100);camera.uniforms(base);
        check(base.holo_camera[0]==.57f&&base.holo_camera[2]==3.65f);
        camera.dragging=true;camera.move(120,99999);
        check(camera.yaw!=.57f&&camera.elevation==.84f);
        camera.move(NAN,0);check(camera.elevation==.84f);
        camera.dolly(99999);check(camera.distance==2.50f);
        camera.dolly(-99999);camera.dolly(-99999);check(camera.distance==5.80f);
        check(!camera.available({7,12,0},-1,0)&&camera.available({7,12,.5f},-1,0)
              &&camera.available({12,12,0},-1,0)&&camera.available({7,7,0},12,.5f));
        std::cout<<"Holographic Canvas: bounded camera orbit and dolly, input gating, and formation slot passed.\n";
    }
    auto small=trail_extent(257,321),big=trail_extent(3840,2160),tall=trail_extent(1080,1920);
    check(small.w==257&&small.h==321&&big.w==1280&&big.h==720);
    check(tall.w<=1280&&tall.h==720&&trail_extent(0,2).h==0);
    TrailHistory hist;
    check(!hist.valid&&hist.next()!=hist.index);
    hist.submitted();check(hist.valid&&hist.index==1&&hist.next()==0);
    hist.submitted();check(hist.index==0&&hist.valid);
    hist.reset();check(!hist.valid&&hist.index==0);
    check(animation_speed(speed_default)==.8f);
    check(animation_speed(speed_max)==4.f&&animation_speed(speed_min)==.1f);
    check(step_speed(speed_max,1)==speed_max&&step_speed(speed_min,-1)==speed_min);
    check(step_speed(39,1)==40&&step_speed(2,-1)==1);
    check(trail_halves[default_trail_length]==.4f&&trail_halves.front()==.1f&&trail_halves.back()==3.2f);
    check(step_trail(0,-1)==0&&step_trail(5,1)==5&&step_trail(2,1)==3);
    auto sym=Symmetry::off;
    for(int i=1;i<=int(symmetry_names.size());i++){sym=next_symmetry(sym);check(int(sym)==i%int(symmetry_names.size()));}
    check(cycle(9,10)==0&&cycle(0,10,-1)==9);
    check(cycle(3,4)==0&&cycle(2,3)==0);
    check(glow_steps.front()==0&&zoom_steps.front()==1&&depth_steps.front()==0);
    Uniforms neutral{};
    check(neutral.zoom==1&&neutral.angle==0&&neutral.depth==0);
    {
        trip::deck::Look original,look;
        auto payload=trip::deck::encode(original);
        check(trip::deck::decode(payload,look)&&look==original);
        trip::deck::step(look,0,-1);trip::deck::step(look,10,1);trip::deck::step(look,12,1);
        check(look.scene==8&&look.palette==1&&look.mix==0);
        auto saved=look;
        check(!trip::deck::decode(payload+"junk",look)&&look==saved);
        check(!trip::deck::decode(payload.substr(0,payload.size()-2),look)&&look==saved);
        auto malformed=payload;
        malformed.replace(trip::deck::magic.size(),2,"99");
        check(!trip::deck::decode(malformed,look)&&look==saved);
        check(!trip::deck::decode(std::string(257,'0'),look));
        trip::deck::step(look,5,-1);check(look.speed==7);
        auto small=trip::deck::layout(310,270);
        float scale=small.h/trip::deck::height;
        check(trip::deck::hit(small,small.x+1,small.y+(trip::deck::rowY+2)*scale)==0);
        check(trip::deck::hit(small,small.x+1,small.y+1)==-1);
        check(trip::deck::hit(small,small.x+small.w+1,small.y+5)==-1);
    }
    {
        using namespace trip::living;
        Clock a,b;
        unsigned totalA=0,totalB=0;
        for(int i=0;i<60;i++)totalA+=a.advance(1./60,false);
        for(int i=0;i<144;i++)totalB+=b.advance(1./144,false);
        check(totalA==240&&totalB==240);
        check(a.advance(8,true)==0&&a.advance(8,false)==max_steps);
        check(a.advance(-.01,false)==0&&a.advance(INFINITY,false)==0);
        check(next(Style::maze)==Style::dye_flow&&next(Style::off,-1)==Style::dye_flow);
        check(next(Style::dye_flow)==Style::off&&!valid(5)&&!valid(-1));
        Clock fast,slow;
        unsigned nFast=0,nSlow=0;
        for(int i=0;i<60;i++)nFast+=fast.advance(1./60,false,flow_cadence);
        for(int i=0;i<30;i++)nSlow+=slow.advance(1./30,false,flow_cadence);
        check(nFast==60&&nSlow==60&&fast.advance(2,true,flow_cadence)==0&&
              fast.advance(2,false,flow_cadence)==max_steps);
    }
    {
        using namespace trip::canvas;
        auto start=trip::deck::Look{};
        start.scene=7;start.symmetry=2;start.mix=0;start.trails=1;
        auto a=start,b=start;
        Evolution x,y;
        x.start(369,1);y.start(369,1);
        unsigned changes=0;
        for(int i=0;i<60*70;i++){
            auto previous=a;
            if(x.tick(1./60,false,a)){
                unsigned edited=0;
                for(const auto& f:trip::deck::fields){
                    auto v=a.*f.key;
                    check(v>=f.low&&v<=f.high);
                    edited+=(v!=previous.*f.key);
                }
                check(edited==1);
                check(a.scene==7&&a.symmetry==2&&a.mix==0&&a.trails==1&&a.ripples==1&&a.sensitivity==0);
                auto from=visual(previous,2);
                auto at=x.appearance(a,2);
                check(at.hue==from.hue&&at.speed==from.speed&&at.zoom==from.zoom&&at.half==from.half);
                changes++;
            }
        }
        for(int i=0;i<30*70;i++)y.tick(1./30,false,b);
        check(changes==10&&x.changes==y.changes&&a==b);
        auto age=x.age;
        auto history=x.saved;
        check(!x.tick(40,true,a)&&x.saved==history&&a==b&&x.age==age);
        check(history==historySize&&x.rewind(a)&&!x.active&&a==x.source);
        check(!x.tick(40,false,a));
        for(unsigned i=1;i<historySize;i++)check(x.rewind(a));
        check(!x.rewind(a));
        auto f=Favorite{start,trip::living::Style::maze,65355},d=Favorite{};
        check(decode(encode(f),d)&&f==d);
        check(!decode(encode(f)+"junk",d)&&d==f);
        check(!decode("PHITRIP_CANVAS_V1\n4\n0\n",d)&&d==f);
        check(!decode("PHITRIP_CANVAS_V1\n0\n65536\n"+trip::deck::encode(start),d)&&d==f);
        check(slot_name(0)=="canvas-look-1.phitrip"&&slot_name(8)=="canvas-look-9.phitrip"&&slot_name(9).empty());
        std::cout<<"Infinite Canvas: one-field mutations, fixed seed across frame rates, pause, rewind and bounded recipe validation passed\n";
    }
    {
        using namespace trip::immersion;
        Mailbox box;
        box.ingest(0x00600190); // Note On cannot change the look.
        box.ingest(0x008001b0); // malformed value
        box.ingest(0x000009b0); // unmapped CC
        check(box.take(0)==0&&box.take(7)==0);
        for(unsigned v=0;v<20000;v++)box.ingest(((v%128)<<16)|0x01b1);
        check(box.take(0)==((19999%128)+1)&&box.take(0)==0);
        trip::deck::Look l;
        check(apply(l,{0,127})&&l.hue==9);
        check(apply(l,{1,127})&&l.speed==40);
        check(apply(l,{2,127})&&l.glow==3);
        check(apply(l,{3,127})&&l.zoom==3);
        check(apply(l,{4,127})&&l.depth==2);
        check(apply(l,{5,127})&&l.length==5);
        check(apply(l,{6,127})&&l.mixAmount==2&&l.mix==-1);
        check(apply(l,{7,127})&&l.sensitivity==3);
        check(!apply(l,{8,127})&&!apply(l,{7,128})&&l.scene==-1&&l.trails==0);
        box.ingest(0x000001b0);box.clear();check(box.take(0)==0);
        constexpr uint32_t ids[]{12,37,55};
        check(next_display(ids,55,1)==12&&next_display(ids,12,-1)==55);
        check(next_display(ids,99,1)==12&&next_display({ids,1},12,1)==0);
        auto screen=fit({-1920,0,1920,1040},1280,720);
        check(screen&&screen->x==-1600&&screen->y==160);
        auto snug=fit({1920,-240,1024,768},1280,900);
        check(snug&&snug->x==1920&&snug->y==-240&&snug->w==1024&&snug->h==768);
        check(!fit({0,0,0,20},50,50));
        std::cout<<"First Immersion: 8 MIDI routes, rejected inputs, coalescing and display routing geometry passed\n";
    }
    auto tone=[](float hz,bool invert=false){
        trip::audio::Analyzer f(48000);trip::audio::Bands meter{};
        for(unsigned n=0;n<f.n;n++){
            float v=.20f*std::sin(2*std::numbers::pi_v<float>*hz*n/48000.f);
            check(f.push(v,invert?-v:v,meter)==(n+1==f.n));
        }
        return meter;
    };
    auto bass=tone(94.f),mid=tone(750.f),high=tone(4500.f,true),silence=tone(0.f);
    check(bass.bass>.5f&&bass.mid<.04f&&bass.high<.04f);
    check(mid.mid>.5f&&mid.bass<.04f&&mid.high<.04f);
    check(high.high>.5f&&high.bass<.04f&&high.mid<.04f);
    check(trip::audio::pack(silence)==0&&trip::audio::pack(trip::audio::unpack(trip::audio::pack(high)))==trip::audio::pack(high));
    check(trip::audio::smooth(high,{}).high<high.high);
    using namespace trip::audio;
    check(boost(.7f,2)==1.f&&boost(.8f,3)==.4f);
    auto roundtrip=unpack_reading(pack_reading({.25f,.5f,1.f},{.6f,120}));
    check(roundtrip.rhythm.bpm==120&&std::abs(roundtrip.rhythm.pulse-.6f)<.005f);
    check(roundtrip.bands.high==1.f&&roundtrip.bands.mid>.49f);
    for(unsigned rate:{44100u,48000u,96000u}){
        Analyzer fft(rate);
        RhythmTracker tracker;
        Reading value{};
        int reached=0;
        for(unsigned i=0;i<rate*4;++i){
            double phase=double(i%(rate/2))/rate;
            float x=phase<.100?.31f*std::sin(2*std::numbers::pi*94.*i/rate):0.f;
            Bands bands;
            if(fft.push(x,x,bands)){
                value={bands,tracker.push(bands,double(Analyzer::n)/rate)};
                if(value.rhythm.bpm>=115&&value.rhythm.bpm<=125)reached++;
            }
        }
        check(reached>10);
        for(int i=0;i<60;++i)value.rhythm=tracker.push({},.05);
        check(value.rhythm.bpm==0&&value.rhythm.pulse==0);
    }
    RhythmTracker steady;
    for(int i=0;i<150;++i)check(steady.push({.55f,0,0},.02).bpm==0);
    check(steady.push({},.5).bpm==0);
    RhythmTracker irregular;
    int locks=0;
    for(int i=0;i<210;++i){
        bool hit=i==1||i==20||i==63||i==90||i==139||i==155;
        if(irregular.push(hit?Bands{.7f,0,0}:Bands{},.02).bpm)locks++;
    }
    check(locks==0);
    std::cout<<"First Resonance: 120-BPM synthetic bursts at 44.1/48/96 kHz, silence, sustained tone, irregular beats and sensitivity passed\n";
    std::cout<<"Visual core passed; 4 digital audio fixtures and meter behavior passed\n";
}

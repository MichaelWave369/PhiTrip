#include "core.hpp"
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
    std::cout<<"11 checks passed\n";
}

#include "../src/display_route.hpp"
#include <iostream>
int main(int argc,char** argv){
    if(!SDL_Init(SDL_INIT_VIDEO)){std::cerr<<SDL_GetError()<<"\n";return 1;}
    int n=0;auto displays=SDL_GetDisplays(&n);SDL_free(displays);
    std::cout<<"SDL enumerated "<<n<<" display(s); WinMM enumerated "
             <<trip::immersion::MidiInput::count()<<" MIDI input(s); no inputs opened or displays changed.\n";
    if(argc==2&&std::string_view(argv[1])=="--hidden-move"){
        if(n<2){std::cout<<"Hidden window move skipped: fewer than two displays.\n";SDL_Quit();return 3;}
        auto w=SDL_CreateWindow("PhiTrip hidden routing fixture",320,220,SDL_WINDOW_HIDDEN);
        if(!w){std::cerr<<SDL_GetError()<<"\n";SDL_Quit();return 4;}
        auto initial=SDL_GetDisplayForWindow(w);
        const std::string first=trip::immersion::relocate(w,1);
        auto next=SDL_GetDisplayForWindow(w);
        const std::string back=trip::immersion::relocate(w,-1);
        const auto returned=SDL_GetDisplayForWindow(w);
        auto hidden=(SDL_GetWindowFlags(w)&SDL_WINDOW_HIDDEN)!=0;
        SDL_DestroyWindow(w);
        const bool moved=initial&&next&&next!=initial&&returned==initial&&hidden&&
            first=="Moved to selected display"&&back=="Moved to selected display";
        std::cout<<"Hidden window forward/back: "<<(moved?"passed":"unconfirmed")<<"\n";
        SDL_Quit();return moved?0:5;
    }
    SDL_Quit();
    return n>0?0:2;
}

#pragma once
#include <SDL3/SDL.h>
#include "immersion.hpp"
#include <memory>

namespace trip::immersion {
inline const char* relocate(SDL_Window* window,int direction){
    const auto flags=SDL_GetWindowFlags(window);
    if(flags&(SDL_WINDOW_FULLSCREEN|SDL_WINDOW_MAXIMIZED))return "Restore window before moving";
    int n=0;
    std::unique_ptr<SDL_DisplayID,decltype(&SDL_free)> ids(SDL_GetDisplays(&n),SDL_free);
    if(!ids||n<1)return "No displays detected";
    if(n==1)return "Only one display detected";
    auto id=next_display({ids.get(),size_t(n)},SDL_GetDisplayForWindow(window),direction);
    SDL_Rect usable{};int w=0,h=0;
    if(!id||!SDL_GetDisplayUsableBounds(id,&usable)||!SDL_GetWindowSize(window,&w,&h))
        return "Display unavailable";
    const auto box=fit({usable.x,usable.y,usable.w,usable.h},w,h);
    if(!box)return "Could not fit target display";
    if((box->w!=w||box->h!=h)&&!SDL_SetWindowSize(window,box->w,box->h))
        return "Window resize refused";
    if(!SDL_SetWindowPosition(window,box->x,box->y)||!SDL_SyncWindow(window)||
       SDL_GetDisplayForWindow(window)!=id)return "Window move not confirmed";
    return "Moved to selected display";
}
}

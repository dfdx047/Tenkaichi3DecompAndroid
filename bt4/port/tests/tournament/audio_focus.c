#include "../../src/gs/audio_focus.c"
#include <assert.h>
#include <stdio.h>
static void check(Uint32 kind, int id, int mute) {
    SDL_Event e={0};
    e.type=kind; e.window.windowID=id;
    Bt4AudioEvent(&e);
    float music[2]={0.75f,-0.25f};
    short chat[2]={3200,-1800};
    Bt4AudioFilter(music,sizeof(music));
    Bt4AudioFilter(chat,sizeof(chat));
    assert(music[0]==(mute?0:0.75f) && music[1]==(mute?0:-0.25f));
    assert(chat[0]==(mute?0:3200) && chat[1]==(mute?0:-1800));
}
int main(void) {
    mainWindow=1;
    check(SDL_EVENT_WINDOW_FOCUS_GAINED,1,0);
    check(SDL_EVENT_WINDOW_FOCUS_LOST,2,0);
    check(SDL_EVENT_WINDOW_FOCUS_LOST,1,1);
    check(SDL_EVENT_WINDOW_MINIMIZED,1,1);
    check(SDL_EVENT_WINDOW_RESTORED,1,1);
    check(SDL_EVENT_WINDOW_FOCUS_GAINED,1,0);
    check(SDL_EVENT_WINDOW_MINIMIZED,1,1);
    check(SDL_EVENT_WINDOW_FOCUS_GAINED,1,1);
    check(SDL_EVENT_WINDOW_RESTORED,1,0);
    check(SDL_EVENT_WINDOW_HIDDEN,1,1);
    check(SDL_EVENT_WINDOW_SHOWN,1,0);
    puts("OK   |  11 window transitions, float and PCM16 output");
}

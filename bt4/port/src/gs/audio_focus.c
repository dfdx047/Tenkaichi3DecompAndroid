#include "audio_focus.h"
#include <SDL3/SDL.h>
#include <string.h>

/* Only the window thread writes. Mixer threads never touch SDL_Window. */
static SDL_AtomicInt silent;
static SDL_WindowID mainWindow;
static int hidden, minimized, focused;

static void sync_output(void) {
    SDL_SetAtomicInt(&silent, hidden || minimized || !focused);
}

void Bt4AudioWindow(SDL_Window *window) {
    SDL_WindowFlags flags = SDL_GetWindowFlags(window);
    mainWindow = SDL_GetWindowID(window);
    hidden = !!(flags & SDL_WINDOW_HIDDEN);
    minimized = !!(flags & SDL_WINDOW_MINIMIZED);
    focused = !!(flags & SDL_WINDOW_INPUT_FOCUS);
    sync_output();
}

void Bt4AudioEvent(const SDL_Event *ev) {
    if (ev->type < SDL_EVENT_WINDOW_FIRST || ev->type > SDL_EVENT_WINDOW_LAST ||
        ev->window.windowID != mainWindow) return;
    switch(ev->type) {
    case SDL_EVENT_WINDOW_FOCUS_GAINED: focused=1; break;
    case SDL_EVENT_WINDOW_FOCUS_LOST: focused=0; break;
    case SDL_EVENT_WINDOW_HIDDEN: hidden=1; break;
    case SDL_EVENT_WINDOW_SHOWN: hidden=0; break;
    case SDL_EVENT_WINDOW_MINIMIZED: minimized=1; break;
    case SDL_EVENT_WINDOW_MAXIMIZED:
    case SDL_EVENT_WINDOW_RESTORED: minimized=0; break;
    default: return;
    }
    sync_output();
}

void Bt4AudioFilter(void *samples, size_t bytes) {
    if (samples && SDL_GetAtomicInt(&silent)) memset(samples,0,bytes);
}

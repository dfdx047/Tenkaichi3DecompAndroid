/* SDL virtual controller, no game assets. */
#include "gs_input.c"
#include <assert.h>
int Port_Setting(const char*name,int value){return value;}
static void pump(void){
    SDL_Event e;
    while(SDL_PollEvent(&e)) PortInput_Hotkey(&e);
    pads_refresh();
}
int main(void){
    setenv("BT3_STICK_TEST","1",1);
    pads_refresh();pump();pump();
    assert(pad_of(0));
    int saved = *PortInput_PadSlot(0);
    PortInput_Rescan(); pump();
    assert(pad_of(0) && *PortInput_PadSlot(0)==saved);
    assert(SDL_GetGamepadID(pad_of(0))==SDL_GetJoystickID(sTestPad));
    SDL_JoystickID old=SDL_GetJoystickID(sTestPad);
    SDL_CloseJoystick(sTestPad);
    sTestPad=NULL;
    assert(SDL_DetachVirtualJoystick(old));
    pump();
    assert(!pad_of(0));
    test_pad();
    pump();
    assert(pad_of(0) && SDL_GetGamepadID(pad_of(0))!=old);
    assert(SDL_SetJoystickVirtualButton(sTestPad,SDL_GAMEPAD_BUTTON_SOUTH,true));
    SDL_UpdateJoysticks();
    assert(SDL_GetGamepadButton(pad_of(0),SDL_GAMEPAD_BUTTON_SOUTH));
    puts("OK   |  SDL3 / reconexion virtual y boton de aceptar");
    /* Losing P1 must not transfer P2's input to P1. */
    SDL_JoystickID first = SDL_GetJoystickID(sTestPad);
    SDL_Joystick *one = sTestPad;
    test_pad();
    pump();
    SDL_JoystickID second = SDL_GetJoystickID(sTestPad);
    assert(second && second != first);
    assert(SDL_GetGamepadID(pad_of(0)) == first);
    assert(SDL_GetGamepadID(pad_of(1)) == second);
    for (int cycle = 0; cycle < 50; ++cycle) {
        SDL_CloseJoystick(one);
        assert(SDL_DetachVirtualJoystick(first));
        pump();
        assert(!pad_of(0));
        assert(SDL_GetGamepadID(pad_of(1)) == second);
        PortInput_Rescan();
        pump();
        assert(!pad_of(0) && SDL_GetGamepadID(pad_of(1)) == second);
        SDL_Joystick *two = sTestPad;
        test_pad();
        one = sTestPad;
        sTestPad = two;
        first = SDL_GetJoystickID(one);
        pump();
        assert(first && SDL_GetGamepadID(pad_of(0)) == first);
        assert(SDL_GetGamepadID(pad_of(1)) == second);
        assert(SDL_SetJoystickVirtualButton(two, SDL_GAMEPAD_BUTTON_SOUTH, true));
        SDL_UpdateJoysticks();
        assert(!SDL_GetGamepadButton(pad_of(0), SDL_GAMEPAD_BUTTON_SOUTH));
        assert(SDL_GetGamepadButton(pad_of(1), SDL_GAMEPAD_BUTTON_SOUTH));
        assert(SDL_SetJoystickVirtualButton(two, SDL_GAMEPAD_BUTTON_SOUTH, false));
        SDL_UpdateJoysticks();
    }
    SDL_CloseJoystick(one);
    puts("OK   |  P1 reconnect x50, P2 stays assigned and isolated");
    SDL_Quit();
}
#undef getenv
const char *Port_GetEnv(const char *name){return getenv(name);}
volatile int gUiPresentX,gUiPresentY,gUiPresentW,gUiPresentH;

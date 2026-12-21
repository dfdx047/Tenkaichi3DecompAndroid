/* Android (Dragon Rage): the PC's window functions that the shared game code asks for and that have no meaning on a
   phone (a mouse, the HUD placement editor). They answer "nothing there" with every output filled, where the automatic
   stubs (port/tools/android.py link) would leave the caller's variables as they were. */
#ifdef __ANDROID__
#include <string.h>

/* src/menu/port_zw.c: the mouse as {x, y, buttons, wheel, moved} in 0..10000 of the window: no mouse. */
void Port_MouseState(int *out) {
    if (out != NULL) memset(out, 0, 5 * sizeof(*out));
}

/* port/src/gs/mods_ui.cpp: a HUD group's offset set in the PC's placement editor: none. */
void Port_HudGetOffset(int group, int *x, int *y) {
    (void)group;
    if (x != NULL) *x = 0;
    if (y != NULL) *y = 0;
}
#endif

/* The PC's redesigned options pages ask for a cue to play; Android has its own menus. -1: none (the link's empty
   stand-in answered 0, "play cue 0", at every blank, before the sound system existed: the game died on starting). */
int Ui_TakeOptionsSound(void) { return -1; }

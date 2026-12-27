/*
 * Controller input for the windowed PC build: fills the game's pad buffer (the libpad2 layout the game reads in
 * src/sys/pad.c) from the keyboard and from SDL gamepads, through bindings the settings window (ui.cpp) edits and
 * the settings file keeps.
 *
 * Each player has: one key per action (the 16 buttons and the 8 stick directions), one controller button or
 * trigger per pad button, and a controller slot (the n-th connected controller, or none). Defaults:
 *   player 1   first controller; arrows = d-pad, W A S D = left stick, Enter = START, Right Shift = SELECT,
 *              K = cross, L = circle, J = square, I = triangle, U = L1, O = R1, 7 = L2, 9 = R2
 *   player 2   second controller, no keys
 *   controller the usual layout (south = cross, east = circle, west = square, north = triangle, triggers = L2 / R2)
 * The sticks of a controller are passed through, or given a round deadzone first (stick_bytes, below). The pressure
 * bytes of the buffer are left at zero. The game's motor commands go to the player's controller (Port_PadVibrate).
 */
#ifdef __ANDROID__
#include <stdint.h>
#include <unistd.h>
#endif
#include <SDL3/SDL.h>
#include <math.h>
#include <pthread.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include "gs_internal.h"
#include "ui.h"
#include "presentation.h"
/* Dragon Rage's controller seats (its include/menu/tag_controllers.h, used by the controller check below) */
#ifndef MENU_TAG_CONTROLLERS_H
#define MENU_TAG_CONTROLLERS_H
/* IDs pin actual devices, never their shifting index in SDL's connected list.
   Negative IDs are keyboard binding profiles. Zero is an empty seat. */
typedef struct TagControllerSeats { int device[4], count; } TagControllerSeats;
static int TagSeats_Find(const TagControllerSeats *s,int device) {
    int i;
    if(!device) return -1;
    for(i=0;i<s->count;i++) if(s->device[i]==device) return i;
    return -1;
}
static int TagSeats_Join(TagControllerSeats *s,int device) {
    int i=TagSeats_Find(s,device);
    if(i>=0 || !device) return i;
    for(i=0;i<s->count;i++) if(!s->device[i]) {s->device[i]=device; return i;}
    return -1;
}
static void TagSeats_Leave(TagControllerSeats *s,int device) {
    int i=TagSeats_Find(s,device);
    if(i>=0) s->device[i]=0;
}
void Port_TagControllersBegin(int players);
void Port_TagControllersPoll(void);
int Port_TagControllersReady(int players);
int Port_TagControllersCommit(void);
void Port_TagControllersCancel(void);
void Port_TagControllersName(int player,unsigned address,int capacity);
int Port_TagControllersActive(void);
#endif

int gPortOverlayOpen, gPortInputCapture, gPortChatTyping;

/* The on-screen controller (Android: android/.../touch/TouchPadView.kt through the loader): player 1's buttons
   (1 = pressed, the bits below) and sticks, added to whatever the keyboard and controllers give. */
static volatile unsigned sTouchButtons;
/* The buttons pressed since the pad was last read (Port_PadRead): a quick tap, down and up between two of the game's
   frames, still counts as one press (read as the buttons are now, it was lost: the menus seemed not to answer). */
static unsigned sTouchTapped;
static unsigned sTouchJoinTapped; /* (the same for the Tag Team mod's check-in, Port_TagControllersPoll: its own copy) */
static volatile unsigned char sTouchStick[4] = {0x80, 0x80, 0x80, 0x80}; /* lx, ly, rx, ry */
void Port_TouchPad(unsigned buttons, int lx, int ly, int rx, int ry) {
    unsigned now = buttons & 0xFFFF;

    __atomic_fetch_or(&sTouchTapped, now & ~sTouchButtons, __ATOMIC_ACQ_REL);
    __atomic_fetch_or(&sTouchJoinTapped, now & ~sTouchButtons, __ATOMIC_ACQ_REL);
    sTouchButtons = now;
    sTouchStick[0] = (unsigned char)lx;
    sTouchStick[1] = (unsigned char)ly;
    sTouchStick[2] = (unsigned char)rx;
    sTouchStick[3] = (unsigned char)ry;
}
/* The on-screen controller's buttons as they are now (the bits below): a spectator's R1 changes the view (gs/ui.cpp). */
unsigned Port_TouchButtons(void) { return sTouchButtons; }

/* A tap on the screen that was not on a control of the on-screen controller (Android: TouchPadView), in window
   pixels: the Tag Team mod's menus take it as a press of what was under it (gs/tag_net_ui.cpp, TagNet_MenuPointer). */
static volatile int sTapX, sTapY;
static volatile unsigned sTapSeq;
static volatile Uint64 sTapAt;
void Port_TouchTap(int x, int y) {
    sTapX = x;
    sTapY = y;
    sTapAt = SDL_GetTicks();
    __atomic_fetch_add(&sTapSeq, 1, __ATOMIC_ACQ_REL);
}
/* 1 and where, once per tap; a tap no menu took within a third of a second is dropped (one made in a fight must
   not press the next menu's first row). */
int Port_TouchTapTake(int *x, int *y) {
    static unsigned seen;
    unsigned seq = __atomic_load_n(&sTapSeq, __ATOMIC_ACQUIRE);

    if (seq == seen) {
        return 0;
    }
    seen = seq;
    if (SDL_GetTicks() - sTapAt > 350) {
        return 0;
    }
    *x = sTapX;
    *y = sTapY;
    return 1;
}
/* A tap for the game's own menus, in the picture's 512 x 448 (out: two ints, a game address). 1 once per tap. */
int Port_MenuTap(unsigned out) {
    extern volatile int gUiPresentX, gUiPresentY, gUiPresentW, gUiPresentH;
    int x, y;
    int *o = (int *)(uintptr_t)out;

    if (!Port_TouchTapTake(&x, &y) || gUiPresentW <= 0 || gUiPresentH <= 0) {
        return 0;
    }
    if (x < gUiPresentX || x >= gUiPresentX + gUiPresentW || y < gUiPresentY || y >= gUiPresentY + gUiPresentH) {
        return 0;
    }
    o[0] = (int)((double)(x - gUiPresentX) * 512.0 / (double)gUiPresentW + 0.5);
    o[1] = (int)((double)(y - gUiPresentY) * 448.0 / (double)gUiPresentH + 0.5);
    if (o[0] < 0) o[0] = 0; else if (o[0] > 511) o[0] = 511;
    if (o[1] < 0) o[1] = 0; else if (o[1] > 447) o[1] = 447;
    return 1;
}
/* Direct in-menu drag/scroll anchored at (ox, oy) with delta (dx, dy) in window pixels (Android: TouchPadView). */
static volatile int sScrollOx, sScrollOy, sScrollDx, sScrollDy;
static volatile unsigned sScrollSeq;
static volatile Uint64 sScrollAt;
static SDL_SpinLock sScrollLock;
void Port_TouchScroll(int ox, int oy, int dx, int dy) {
    SDL_LockSpinlock(&sScrollLock);
    sScrollOx = ox;
    sScrollOy = oy;
    sScrollDx += dx;
    sScrollDy += dy;
    sScrollAt = SDL_GetTicks();
    __atomic_fetch_add(&sScrollSeq, 1, __ATOMIC_ACQ_REL);
    SDL_UnlockSpinlock(&sScrollLock);
}
int Port_TouchScrollTake(int *ox, int *oy, int *dx, int *dy) {
    unsigned seq = __atomic_load_n(&sScrollSeq, __ATOMIC_ACQUIRE);
    static unsigned seen;
    int cdx, cdy;
    Uint64 at;

    if (seq == seen) {
        return 0;
    }
    SDL_LockSpinlock(&sScrollLock);
    seen = __atomic_load_n(&sScrollSeq, __ATOMIC_RELAXED);
    *ox = sScrollOx;
    *oy = sScrollOy;
    cdx = sScrollDx;
    cdy = sScrollDy;
    at = sScrollAt;
    sScrollDx = 0;
    sScrollDy = 0;
    SDL_UnlockSpinlock(&sScrollLock);
    if (SDL_GetTicks() - at > 350 || (cdx == 0 && cdy == 0)) {
        return 0;
    }
    *dx = cdx;
    *dy = cdy;
    return 1;
}
/* Menu scroll in 512 x 448 units (out: 4 ints = ox, oy, dx, dy). 1 once per scroll delta. */
int Port_MenuScroll(unsigned out) {
    extern volatile int gUiPresentX, gUiPresentY, gUiPresentW, gUiPresentH;
    int ox, oy, dx, dy;
    int *o = (int *)(uintptr_t)out;

    if (!Port_TouchScrollTake(&ox, &oy, &dx, &dy) || gUiPresentW <= 0 || gUiPresentH <= 0) {
        return 0;
    }
    if (ox < gUiPresentX || ox >= gUiPresentX + gUiPresentW || oy < gUiPresentY || oy >= gUiPresentY + gUiPresentH) {
        return 0;
    }
    o[0] = (int)((double)(ox - gUiPresentX) * 512.0 / (double)gUiPresentW + 0.5);
    o[1] = (int)((double)(oy - gUiPresentY) * 448.0 / (double)gUiPresentH + 0.5);
    o[2] = (int)((double)dx * 512.0 / (double)gUiPresentW + (dx >= 0 ? 0.5 : -0.5));
    o[3] = (int)((double)dy * 448.0 / (double)gUiPresentH + (dy >= 0 ? 0.5 : -0.5));
    return 1;
}
extern int Port_Setting(const char *name, int def); /* plat_settings.c */
extern void Port_SettingSave(const char *name, int value), Port_SettingsWrite(void);

/* bits of the two button bytes together (byte 0 low), as include/sys/pad.h has them; 1 = pressed here */
enum { B_SELECT = 0x0001, B_L3 = 0x0002, B_R3 = 0x0004, B_START = 0x0008, B_UP = 0x0010, B_RIGHT = 0x0020, B_DOWN = 0x0040,
       B_LEFT = 0x0080, B_L2 = 0x0100, B_R2 = 0x0200, B_L1 = 0x0400, B_R1 = 0x0800, B_TRIANGLE = 0x1000, B_CIRCLE = 0x2000,
       B_CROSS = 0x4000, B_SQUARE = 0x8000 };

/* The actions in the order the settings window lists them. 16..23: left stick up, down, left, right, then right. */
static const struct { const char *name, *label; unsigned bit; int key; int pad; } kActions[PORT_ACTIONS] = {
    {"up", "D-pad up", B_UP, SDL_SCANCODE_UP, SDL_GAMEPAD_BUTTON_DPAD_UP},
    {"down", "D-pad down", B_DOWN, SDL_SCANCODE_DOWN, SDL_GAMEPAD_BUTTON_DPAD_DOWN},
    {"left", "D-pad left", B_LEFT, SDL_SCANCODE_LEFT, SDL_GAMEPAD_BUTTON_DPAD_LEFT},
    {"right", "D-pad right", B_RIGHT, SDL_SCANCODE_RIGHT, SDL_GAMEPAD_BUTTON_DPAD_RIGHT},
    {"cross", "Cross", B_CROSS, SDL_SCANCODE_K, SDL_GAMEPAD_BUTTON_SOUTH},
    {"circle", "Circle", B_CIRCLE, SDL_SCANCODE_L, SDL_GAMEPAD_BUTTON_EAST},
    {"square", "Square", B_SQUARE, SDL_SCANCODE_J, SDL_GAMEPAD_BUTTON_WEST},
    {"triangle", "Triangle", B_TRIANGLE, SDL_SCANCODE_I, SDL_GAMEPAD_BUTTON_NORTH},
    {"l1", "L1", B_L1, SDL_SCANCODE_U, SDL_GAMEPAD_BUTTON_LEFT_SHOULDER},
    {"r1", "R1", B_R1, SDL_SCANCODE_O, SDL_GAMEPAD_BUTTON_RIGHT_SHOULDER},
    {"l2", "L2", B_L2, SDL_SCANCODE_7, PORT_PAD_LT},
    {"r2", "R2", B_R2, SDL_SCANCODE_9, PORT_PAD_RT},
    {"l3", "L3", B_L3, 0, SDL_GAMEPAD_BUTTON_LEFT_STICK},
    {"r3", "R3", B_R3, 0, SDL_GAMEPAD_BUTTON_RIGHT_STICK},
    {"start", "START", B_START, SDL_SCANCODE_RETURN, SDL_GAMEPAD_BUTTON_START},
    {"select", "SELECT", B_SELECT, SDL_SCANCODE_RSHIFT, SDL_GAMEPAD_BUTTON_BACK},
    {"ls_up", "Left stick up", 0, SDL_SCANCODE_W, -1}, {"ls_down", "Left stick down", 0, SDL_SCANCODE_S, -1},
    {"ls_left", "Left stick left", 0, SDL_SCANCODE_A, -1}, {"ls_right", "Left stick right", 0, SDL_SCANCODE_D, -1},
    {"rs_up", "Right stick up", 0, 0, -1}, {"rs_down", "Right stick down", 0, 0, -1},
    {"rs_left", "Right stick left", 0, 0, -1}, {"rs_right", "Right stick right", 0, 0, -1},
};

static int sKeys[4][PORT_ACTIONS], sPadBtn[4][PORT_PAD_BUTTONS], sPadSlot[4];
static SDL_JoystickID sSlotId[4];
static int sSecondController;
static unsigned sQuickPress[4];
static SDL_SpinLock sQuickPressLock;
extern int gPortTboTyping;
/* Per player: the deadzone of the left and of the right stick (-1 = the game's own, as the pad's bytes always were
   passed; 0..PORT_DEADZONE_MAX = a round one of that many percent, stick_bytes below), and vibration (on, strength
   in percent). (Four players' room, as Dragon Rage's; BT4 reads sockets 0 and 1.) */
static int sDeadzone[4][2], sVib[4][2], sTargetStick[4], sTargetLatch[4];
/* What opens and closes the settings window: a key (F1) and a controller button (none), both of the settings
   window's list; and START + SELECT of any controller together, always. */
static int sOverlayKey = SDL_SCANCODE_F1, sOverlayPad = -1;
static int sChatKey = SDL_SCANCODE_TAB; /* opens the online chat's line (setting key_chat; Tab by default) */
static int sComboLatch; /* START + SELECT has opened or closed the window and is still held */
static int sTouchSwallow; /* the on-screen START + SELECT opened the window: its two buttons are not the game's until let go */
static int sSwallow; /* a controller opened or closed the window: nothing of the controllers reaches the game until those buttons are let go */
static Uint64 sSwallowUntil; /* safety ceiling (ms) so a missed button-up can never permanently silence controllers */
static volatile int sKeySwallow; /* the chat's line was sent or put away: nothing of the keyboard reaches the game until no bound key is held
                                    (Enter, which sends it, is START) */
static Uint64 sKeySwallowUntil;
static pthread_once_t sLoadOnce = PTHREAD_ONCE_INIT;
static volatile int sPadsStale; /* the list of controllers is read again at the next pads_refresh */

static void swallow_set(int level) {
    sSwallow = level;
    sSwallowUntil = level ? SDL_GetTicks() + 600 : 0;
}
static void key_swallow_set(int on) {
    sKeySwallow = on;
    sKeySwallowUntil = on ? SDL_GetTicks() + 600 : 0;
}

static void defaults(int player) {
    int a;
    for (a = 0; a < PORT_ACTIONS; a++) {
        sKeys[player][a] = player == 0 ? kActions[a].key : 0;
        if (a < PORT_PAD_BUTTONS) {
            sPadBtn[player][a] = kActions[a].pad;
        }
    }
    sPadSlot[player] = player;
    if (player == 0 && getenv("BT3_TAG_TEAM") != NULL) {
        sKeys[player][12] = SDL_SCANCODE_C; /* L3: native target cycling. */
    }
    if (player == 1 && getenv("BT3_PAD_SHARED") != NULL) {
        sPadSlot[player] = 0; /* BT3_PAD_SHARED: both players on controller 1 (testing 1P vs 2P with one pad) */
    }
    sDeadzone[player][0] = sDeadzone[player][1] = -1;
    sTargetStick[player] = sTargetLatch[player] = 0;
    sVib[player][0] = 1;
    sVib[player][1] = 100;
}

static int range(int v, int lo, int hi) { return v < lo ? lo : v > hi ? hi : v; }

static void load(void) {
    char name[32];
    int p, a;
    for (p = 0; p < 4; p++) {
        defaults(p);
        for (a = 0; a < PORT_ACTIONS; a++) {
            snprintf(name, sizeof(name), "key_p%d_%s", p + 1, kActions[a].name);
            sKeys[p][a] = Port_Setting(name, sKeys[p][a]);
            if (a < PORT_PAD_BUTTONS) {
                snprintf(name, sizeof(name), "pad_p%d_%s", p + 1, kActions[a].name);
                sPadBtn[p][a] = Port_Setting(name, sPadBtn[p][a]);
            }
        }
        snprintf(name, sizeof(name), "padslot_p%d", p + 1);
        sPadSlot[p] = Port_Setting(name, sPadSlot[p]);
        if (p == 1 && getenv("BT3_PAD_SHARED") != NULL) {
            sPadSlot[p] = 0; /* overrides the saved setting too */
        }
        for (a = 0; a < 2; a++) {
            snprintf(name, sizeof(name), "deadzone_p%d_%s", p + 1, a == 0 ? "ls" : "rs");
#ifdef __ANDROID__
            int dz = Port_Setting(name, 10);
            sDeadzone[p][a] = range(dz < 0 ? 10 : dz, 0, PORT_DEADZONE_MAX);
#else
            sDeadzone[p][a] = range(Port_Setting(name, -1), -1, PORT_DEADZONE_MAX);
#endif
        }
        snprintf(name, sizeof(name), "target_stick_p%d", p + 1);
        sTargetStick[p] = Port_Setting(name, 0) != 0;
        snprintf(name, sizeof(name), "vibration_p%d", p + 1);
        sVib[p][0] = Port_Setting(name, 1) != 0;
        snprintf(name, sizeof(name), "vibration_p%d_strength", p + 1);
        sVib[p][1] = range(Port_Setting(name, 100), 0, 100);
    }
    sOverlayKey = Port_Setting("key_overlay", SDL_SCANCODE_F1);
    sOverlayPad = Port_Setting("pad_overlay", -1);
    sChatKey = Port_Setting("key_chat", SDL_SCANCODE_TAB);
    sSecondController = Port_Setting("second_controller", 0) != 0;
    sPadsStale = 1;
}

const char *PortInput_ActionLabel(int action) { return kActions[action].label; }
void PortInput_Reload(void) { pthread_once(&sLoadOnce, load); load(); }
int *PortInput_Keys(int player) { pthread_once(&sLoadOnce, load); return sKeys[player]; }
int *PortInput_PadButtons(int player) { pthread_once(&sLoadOnce, load); return sPadBtn[player]; }
int *PortInput_PadSlot(int player) { pthread_once(&sLoadOnce, load); return &sPadSlot[player]; }
int *PortInput_Deadzone(int player) { pthread_once(&sLoadOnce, load); return sDeadzone[player]; }
int *PortInput_TargetStick(int player) { pthread_once(&sLoadOnce, load); return &sTargetStick[player]; }
int *PortInput_Vibration(int player) { pthread_once(&sLoadOnce, load); return sVib[player]; }
int *PortInput_OverlayKey(void) { pthread_once(&sLoadOnce, load); return &sOverlayKey; }
int *PortInput_OverlayPad(void) { pthread_once(&sLoadOnce, load); return &sOverlayPad; }

/* 1 = this event opens or closes the settings window. */
int PortInput_Hotkey(const SDL_Event *ev) {
    pthread_once(&sLoadOnce, load);
    if (ev->type == SDL_EVENT_GAMEPAD_ADDED || ev->type == SDL_EVENT_GAMEPAD_REMOVED) {
        sPadsStale = 1;
        return 0;
    }
    if (ev->type == SDL_EVENT_GAMEPAD_BUTTON_UP &&
        (ev->gbutton.button == SDL_GAMEPAD_BUTTON_START || ev->gbutton.button == SDL_GAMEPAD_BUTTON_BACK)) {
        sComboLatch = 0;
        return 0;
    }
    if (gPortInputCapture) { /* (a binding is being taken, or the online screen is up) */
        return 0;
    }
    if (ev->type == SDL_EVENT_KEY_DOWN && !ev->key.repeat) {
        if (!gPortOverlayOpen && !gPortChatTyping && !gPortTboTyping && !sKeySwallow) {
            int p, a;
            SDL_LockSpinlock(&sQuickPressLock);
            for (p = 0; p < 2; p++) for (a = 0; a < PORT_PAD_BUTTONS; a++)
                if (sKeys[p][a] == (int)ev->key.scancode) sQuickPress[p] |= kActions[a].bit;
            SDL_UnlockSpinlock(&sQuickPressLock);
        }
        return sOverlayKey > 0 && (int)ev->key.scancode == sOverlayKey;
    }
    if (ev->type == SDL_EVENT_GAMEPAD_BUTTON_DOWN) {
#ifdef __ANDROID__
        /* On Android, GameActivity.kt handles physical controller hotkeys and START+SELECT to open the native
           Compose side drawer (GameMenu), so avoid double-handling them here. */
        return 0;
#else
        SDL_Gamepad *g = SDL_GetGamepadFromID(ev->gbutton.which);
        int b = (int)ev->gbutton.button;
        if (sOverlayPad >= 0 && b == sOverlayPad) {
            swallow_set(1);
            return 1;
        }
        /* START + SELECT counts once per press of the two (sComboLatch, cleared when either is let go). Pressed
           in the same moment, both "down" events come in one round and each already finds the other held:
           without the latch the window opened and closed again at once, and only "hold one, press the other"
           worked. */
        if (g != NULL && (b == SDL_GAMEPAD_BUTTON_START || b == SDL_GAMEPAD_BUTTON_BACK) &&
            SDL_GetGamepadButton(g, SDL_GAMEPAD_BUTTON_START) && SDL_GetGamepadButton(g, SDL_GAMEPAD_BUTTON_BACK)) {
            swallow_set(1);
            if (sComboLatch) {
                return 0;
            }
            sComboLatch = 1;
            return 1;
        }
#endif
    }
    return 0;
}
/* The settings window closed, or its exit question was answered, with a controller button: that press is not the game's. */
void PortInput_Swallow(void) { swallow_set(2); }
void PortInput_SwallowKeys(void) { key_swallow_set(1); }

/* Tenkaichi Budokai Online's keypads (src/menu/port_tbo.c): while one takes text (gPortTboTyping), what is typed
   goes to it, a character at a time (PortTbo_TextRead: the character, 8 backspace, 13 enter, 27 escape, 0 none),
   and the keys that type (letters, digits, space, punctuation, enter, backspace, escape) are not the pad's: the
   arrow keys and the controller still move on the keypad. The window's events come in on the renderer's thread
   (PortInput_TboEvent, from Ui_Event), the game reads them on its own. */
int gPortTboTyping;
static char sTboKeys[64];
static unsigned sTboHead, sTboTail;
static SDL_SpinLock sTboLock;
static struct {
    float left, top, right, bottom;
    int active, clicked;
} sCommunity;

void PortTbo_CommunityBounds(int active, float left, float top, float right, float bottom) {
    SDL_LockSpinlock(&sTboLock);
    sCommunity.active = active;
    sCommunity.left = left;
    sCommunity.top = top;
    sCommunity.right = right;
    sCommunity.bottom = bottom;
    if (!active) sCommunity.clicked = 0;
    SDL_UnlockSpinlock(&sTboLock);
}

int PortTbo_CommunityTake(void) {
    SDL_LockSpinlock(&sTboLock);
    int clicked = sCommunity.clicked;
    sCommunity.clicked = 0;
    SDL_UnlockSpinlock(&sTboLock);
    return clicked;
}

static void SDLCALL community_open(void *unused) {
    (void)unused;
    if (!SDL_OpenURL("https://discord.gg/EBhh5ef3T6"))
        fprintf(stderr, "bt4 community: %s\n", SDL_GetError());
}

void PortTbo_OpenCommunity(void) {
    if (getenv("BT4_RENDER_TEST")) {
        fprintf(stderr, "bt4 community: activation verified\n");
        return;
    }
    SDL_RunOnMainThread(community_open, NULL, false);
}

static int typing_key(int sc) {
    return (sc >= SDL_SCANCODE_A && sc <= SDL_SCANCODE_SLASH && sc != SDL_SCANCODE_TAB) ||
           (sc >= SDL_SCANCODE_KP_DIVIDE && sc <= SDL_SCANCODE_KP_PERIOD);
}

static void tbo_push(int c) {
    SDL_LockSpinlock(&sTboLock);
    if (sTboHead - sTboTail < sizeof(sTboKeys)) {
        sTboKeys[sTboHead++ % sizeof(sTboKeys)] = (char)c;
    }
    SDL_UnlockSpinlock(&sTboLock);
}

void PortTbo_TextMode(int on) {
    SDL_LockSpinlock(&sTboLock);
    sTboHead = sTboTail = 0;
    SDL_UnlockSpinlock(&sTboLock);
    if (gPortTboTyping && !on) {
        sKeySwallow = 1; /* (Enter, which ended it, is START: not the game's until it is let go) */
    }
    gPortTboTyping = on != 0;
}

int PortTbo_TextRead(void) {
    int c = 0;
    SDL_LockSpinlock(&sTboLock);
    if (sTboTail != sTboHead) {
        c = (unsigned char)sTboKeys[sTboTail++ % sizeof(sTboKeys)];
    }
    SDL_UnlockSpinlock(&sTboLock);
    return c;
}

/* "Copy Code" (the room's code, to give the rival): the game's thread hands the text over, the window's thread
   puts it on the clipboard (PortInput_TboClipboard, from the overlay's frame: SDL wants the clipboard there). */
static char sTboCopy[64];
static int sTboCopyDue;
static int sTboPasteDue; /* the keypad's PASTE: 1 the clipboard's code (Join), 2 its plain characters (Join by Address) */

void PortTbo_Copy(const char *text) {
    SDL_LockSpinlock(&sTboLock);
    SDL_strlcpy(sTboCopy, text != NULL ? text : "", sizeof(sTboCopy));
    sTboCopyDue = sTboCopy[0] != '\0';
    SDL_UnlockSpinlock(&sTboLock);
}

void PortTbo_Paste(void) {
    SDL_LockSpinlock(&sTboLock);
    sTboPasteDue = 1;
    SDL_UnlockSpinlock(&sTboLock);
}

void PortTbo_PasteText(void) {
    SDL_LockSpinlock(&sTboLock);
    sTboPasteDue = 2;
    SDL_UnlockSpinlock(&sTboLock);
}

/* The room code in a copied text: the last run of exactly six letters and digits ("Room code: MFT8FD"); without
   one, every letter and digit of it. Typed as if by hand. */
static void tbo_paste_code(const char *clip) {
    const unsigned char *p = (const unsigned char *)clip, *code = NULL;
    int run = 0, n = 0;

    for (; p != NULL && *p; p++) {
        int alnum = (*p >= '0' && *p <= '9') || (*p >= 'A' && *p <= 'Z') || (*p >= 'a' && *p <= 'z');
        run = alnum ? run + 1 : 0;
        if (run == 6 && !((p[1] >= '0' && p[1] <= '9') || (p[1] >= 'A' && p[1] <= 'Z') || (p[1] >= 'a' && p[1] <= 'z'))) {
            code = p - 5;
        }
    }
    if (code != NULL) {
        for (n = 0; n < 6; n++) {
            tbo_push(code[n]);
        }
        return;
    }
    for (p = (const unsigned char *)clip; p != NULL && *p && n < 48; p++) {
        if ((*p >= '0' && *p <= '9') || (*p >= 'A' && *p <= 'Z') || (*p >= 'a' && *p <= 'z')) {
            tbo_push(*p);
            n++;
        }
    }
}

/* An address in copied text: use its last word ("192.168.1.20:7000" of "My address: 192.168.1.20:7000"). */
static void tbo_paste_text(const char *clip) {
    const unsigned char *p = (const unsigned char *)clip, *from = p;
    int n = 0;

    for (; p != NULL && *p; p++) {
        if (*p == ' ' && p[1] != '\0' && p[1] != ' ') {
            from = p + 1;
        }
    }
    for (p = from; p != NULL && *p && *p != ' ' && *p != '\n' && *p != '\r' && n < 48; p++) {
        if (*p > 32 && *p < 127) {
            tbo_push(*p);
            n++;
        }
    }
}

void PortInput_TboClipboard(void) {
    char text[sizeof(sTboCopy)];
    int due, paste;
    SDL_LockSpinlock(&sTboLock);
    due = sTboCopyDue;
    sTboCopyDue = 0;
    paste = sTboPasteDue;
    sTboPasteDue = 0;
    memcpy(text, sTboCopy, sizeof(text));
    SDL_UnlockSpinlock(&sTboLock);
    if (due) {
        if(getenv("BT4_RENDER_TEST")&&getenv("BT4_TAG_CLIPBOARD_OUT")){
            FILE *f=fopen(getenv("BT4_TAG_CLIPBOARD_OUT"),"ab");
            if(f){fprintf(f,"%s\n",text);fclose(f);}
        }else SDL_SetClipboardText(text);
    }
    if (paste) {
        char *clip = getenv("BT4_RENDER_TEST")&&getenv("BT4_TAG_CLIPBOARD_TEXT")?
            SDL_strdup(getenv("BT4_TAG_CLIPBOARD_TEXT")):SDL_GetClipboardText();
        if (paste == 2) {
            tbo_paste_text(clip);
        } else {
            tbo_paste_code(clip);
        }
        SDL_free(clip);
    }
}

static int community_click(const SDL_MouseButtonEvent *ev) {
    const int width = gUiPresentW, height = gUiPresentH;
    if (width <= 0 || height <= 0) return 0;
    SDL_Window *window = SDL_GetWindowFromID(ev->windowID);
    int w, h, pixelW, pixelH;
    if (!window || !SDL_GetWindowSize(window, &w, &h) || w <= 0 || h <= 0 ||
        !SDL_GetWindowSizeInPixels(window, &pixelW, &pixelH)) return 0;
    float x = (ev->x * pixelW / w - gUiPresentX) * 512.0f / width;
    float y = (ev->y * pixelH / h - gUiPresentY) * 448.0f / height;

    SDL_LockSpinlock(&sTboLock);
    int hit = sCommunity.active && x >= sCommunity.left && x <= sCommunity.right &&
                                  y >= sCommunity.top && y <= sCommunity.bottom;
    if (hit) sCommunity.clicked = 1;
    SDL_UnlockSpinlock(&sTboLock);
    return hit;
}

/* 1: handled by the online menu. The keypad only types plain characters (32..126). */
int PortInput_TboEvent(const SDL_Event *ev) {
    if (ev->type == SDL_EVENT_MOUSE_BUTTON_DOWN && ev->button.button == SDL_BUTTON_LEFT)
        return community_click(&ev->button);
    if (!gPortTboTyping) {
        return 0;
    }
    if (ev->type == SDL_EVENT_TEXT_INPUT) {
        const unsigned char *p = (const unsigned char *)ev->text.text;
        for (; p != NULL && *p; p++) {
            if (*p >= 32 && *p < 127) {
                tbo_push(*p);
            }
        }
        return 1;
    }
    if (ev->type == SDL_EVENT_KEY_DOWN) {
        SDL_Scancode sc = ev->key.scancode;
        /* Back means the configured Triangle key even while a keypad takes
         * text. Send the keypad's cancel command, not a held gameplay button. */
        pthread_once(&sLoadOnce, load);
        if (sKeys[0][7] > 0 && sc == sKeys[0][7] && !(ev->key.mod & (SDL_KMOD_CTRL | SDL_KMOD_GUI | SDL_KMOD_ALT))) {
            if (!ev->key.repeat) tbo_push(27);
            return 1;
        }
        if (sc == SDL_SCANCODE_V && (ev->key.mod & (SDL_KMOD_CTRL | SDL_KMOD_GUI)) && !ev->key.repeat) {
            /* Ctrl+V (Cmd+V): the clipboard's text, as if typed (a room code copied from a message); only its
               plain characters, and no more than the keypad can hold */
            char *clip = SDL_GetClipboardText();
            const unsigned char *p = (const unsigned char *)clip;
            int n = 0;
            for (; p != NULL && *p && n < 48; p++) {
                if (*p >= 32 && *p < 127) {
                    tbo_push(*p);
                    n++;
                }
            }
            SDL_free(clip);
            return 1;
        }
        if (sc == SDL_SCANCODE_BACKSPACE) {
            tbo_push(8);
        } else if ((sc == SDL_SCANCODE_RETURN || sc == SDL_SCANCODE_KP_ENTER) && !ev->key.repeat) {
            tbo_push(13);
        } else if (sc == SDL_SCANCODE_ESCAPE && !ev->key.repeat) {
            tbo_push(27);
        }
        return typing_key(sc);
    }
    return ev->type == SDL_EVENT_KEY_UP && typing_key(ev->key.scancode);
}
int *PortInput_ChatKey(void) { pthread_once(&sLoadOnce, load); return &sChatKey; }
void PortInput_ResetDefaults(int player) { pthread_once(&sLoadOnce, load); defaults(player); }


void PortInput_Save(void) {
    char name[32];
    int p, a;
    for (p = 0; p < 4; p++) {
        for (a = 0; a < PORT_ACTIONS; a++) {
            snprintf(name, sizeof(name), "key_p%d_%s", p + 1, kActions[a].name);
            Port_SettingSave(name, sKeys[p][a]);
            if (a < PORT_PAD_BUTTONS) {
                snprintf(name, sizeof(name), "pad_p%d_%s", p + 1, kActions[a].name);
                Port_SettingSave(name, sPadBtn[p][a]);
            }
        }
        snprintf(name, sizeof(name), "padslot_p%d", p + 1);
        Port_SettingSave(name, sPadSlot[p]);
        for (a = 0; a < 2; a++) {
            snprintf(name, sizeof(name), "deadzone_p%d_%s", p + 1, a == 0 ? "ls" : "rs");
            Port_SettingSave(name, sDeadzone[p][a]);
        }
        snprintf(name, sizeof(name), "target_stick_p%d", p + 1);
        Port_SettingSave(name, sTargetStick[p]);
        snprintf(name, sizeof(name), "vibration_p%d", p + 1);
        Port_SettingSave(name, sVib[p][0]);
        snprintf(name, sizeof(name), "vibration_p%d_strength", p + 1);
        Port_SettingSave(name, sVib[p][1]);
    }
    Port_SettingSave("key_overlay", sOverlayKey);
    Port_SettingSave("pad_overlay", sOverlayPad);
    Port_SettingSave("key_chat", sChatKey);
    Port_SettingSave("second_controller", sSecondController);
    Port_SettingsWrite();
}

/* Testing without a controller or a person. BT3_STICK_TEST="lx,ly,rx,ry[,lt,rt]" (the sticks -32768..32767, + =
   right / down; the triggers 0..32767) and BT3_RUMBLE_LOG=1 each attach a controller made by SDL itself ("virtual"),
   which becomes controller 1 and the only one (the real ones are left out): its sticks are held at those values,
   and what SDL hands its motors is printed (BT3_RUMBLE_SLOW=ms: it keeps the caller waiting that long). The rest of
   the program does not know it from a real one. */
static bool SDLCALL test_pad_rumble(void *userdata, Uint16 low, Uint16 high) {
    const char *slow = getenv("BT3_RUMBLE_SLOW"); /* ms the controller keeps the caller waiting (a slow one) */
    (void)userdata;
    fprintf(stderr, "rumble: the test controller's motors: low %u, high %u\n", low, high);
    if (slow != NULL) {
        SDL_Delay((Uint32)atoi(slow));
    }
    return true;
}

static SDL_Joystick *sTestPad;

/* (Said again after the program has opened the controller: an axis SDL has not seen move reads as resting.) */
static void test_pad_axes(void) {
    const char *t = getenv("BT3_STICK_TEST");
    int v[6] = {0, 0, 0, 0, 0, 0}, i, pass;

    if (sTestPad == NULL) {
        return;
    }
    if (t != NULL) {
        sscanf(t, "%d,%d,%d,%d,%d,%d", &v[0], &v[1], &v[2], &v[3], &v[4], &v[5]);
    }
    for (pass = 0; pass < 2; pass++) {
        for (i = 0; i < 6; i++) { /* (a trigger is an axis whose rest is its lowest value) */
            int x = range(i < 4 ? v[i] : v[i] * 2 - 32768, -32768, 32767);
            SDL_SetJoystickVirtualAxis(sTestPad, i, (Sint16)(pass == 0 ? x ^ 1 : x));
        }
        SDL_UpdateJoysticks();
    }
}

static SDL_Joystick *sCheckPads[4];
static SDL_JoystickID sCheckIds[4];
static void test_pad(void) {
    SDL_VirtualJoystickDesc desc;
    SDL_JoystickID id;

    if(getenv("BT3_TAG_CHECKIN_TEST")) {
        SDL_SetHint(SDL_HINT_JOYSTICK_ALLOW_BACKGROUND_EVENTS,"1");
        for(int p=0;p<4;p++) {
            SDL_INIT_INTERFACE(&desc);
            desc.type=SDL_JOYSTICK_TYPE_GAMEPAD;
            desc.naxes=SDL_GAMEPAD_AXIS_COUNT; desc.nbuttons=SDL_GAMEPAD_BUTTON_COUNT;
            desc.name="Check-in test controller";
            sCheckIds[p]=SDL_AttachVirtualJoystick(&desc);
            sCheckPads[p]=SDL_OpenJoystick(sCheckIds[p]);
        }
        return;
    }
    if (getenv("BT3_STICK_TEST") == NULL && getenv("BT3_RUMBLE_LOG") == NULL) {
        return;
    }
    SDL_INIT_INTERFACE(&desc);
    desc.type = SDL_JOYSTICK_TYPE_GAMEPAD;
    desc.naxes = SDL_GAMEPAD_AXIS_COUNT;
    desc.nbuttons = SDL_GAMEPAD_BUTTON_COUNT;
    desc.name = "Test controller";
    desc.Rumble = test_pad_rumble;
    id = SDL_AttachVirtualJoystick(&desc);
    sTestPad = id != 0 ? SDL_OpenJoystick(id) : NULL;
    if (sTestPad == NULL) {
        fprintf(stderr, "bt3: no test controller: %s\n", SDL_GetError());
    }
}

/* The connected controllers, in SDL's order (the order the settings window lists them in), kept open. */
#define MAX_PADS 8
static struct { SDL_JoystickID id; SDL_Gamepad *pad; unsigned char digL2, digR2; } sOpen[MAX_PADS];
static SDL_JoystickID sIds[MAX_PADS];
static int sIdCount, sInit;
static TagControllerSeats sSeats, sSavedSeats;
static int sSeatsActive,sSeatsSavedActive,sChecking;
/* The on-screen controller in the Tag Team mod's check-in: a device of its own (START takes a seat, SELECT leaves it),
   so one player on the touch screen and others on controllers can play together. Not an SDL device nor a keyboard
   profile (those are > 0 and -1..-4). */
#define TOUCH_SEAT (-100)
static unsigned sJoinHeld[MAX_PADS+4];
static int touch_socket(void) { /* the player the on-screen controller plays as */
    if (sSeatsActive) {
        for (int p = 0; p < sSeats.count; p++) if (sSeats.device[p] == TOUCH_SEAT) return p;
    }
    return 0;
}
static SDL_JoystickID sJoinIds[MAX_PADS];
static SDL_Gamepad *pad_id(int id) {
    int k;
    if(id<=0) return NULL;
    for(k=0;k<MAX_PADS;k++) if(sOpen[k].pad && sOpen[k].id==(SDL_JoystickID)id &&
        SDL_GamepadConnected(sOpen[k].pad)) return sOpen[k].pad;
    return NULL;
}

/* START + SELECT, polled once a frame (poll_events, gs_gpu.c), besides the events PortInput_Hotkey sees: it is the
   one way the on-screen controller can open the window (its buttons are not SDL events), and a physical pad whose
   second button's "down" event was lost still counts. Once per press of the two, with the events' latch. */
int PortInput_ComboPoll(void) {
    int touchStart = (sTouchButtons & 0x0008u) != 0, touchSelect = (sTouchButtons & 0x0001u) != 0;
    int padStart = 0, padSelect = 0, padBoth = 0, k;
    pthread_once(&sLoadOnce, load);
    for (k = 0; k < MAX_PADS; k++) {
        if (sOpen[k].pad != NULL) {
            int a = SDL_GetGamepadButton(sOpen[k].pad, SDL_GAMEPAD_BUTTON_START) != 0;
            int b = SDL_GetGamepadButton(sOpen[k].pad, SDL_GAMEPAD_BUTTON_BACK) != 0;
            padStart |= a;
            padSelect |= b;
            padBoth |= a && b;
        }
    }
    if (!touchStart && !touchSelect) {
        sTouchSwallow = 0;
    }
    if (!touchStart && !touchSelect && !padStart && !padSelect) {
        sComboLatch = 0; /* (the pads' latch is also cleared by their own button-up events) */
        return 0;
    }
    if (gPortInputCapture || sComboLatch) {
        return 0;
    }
    if (touchStart && touchSelect) {
        sComboLatch = 1;
        sTouchSwallow = 1;
        return 1;
    }
#ifndef __ANDROID__
    if (padBoth) {
        sComboLatch = 1;
        swallow_set(1);
        return 1;
    }
#endif
    return 0;
}

/* Controllers SDL does not know (many cheap wireless ones, the PS2 controller adapters): the automatic set-up
   (PortInput_AutoConfigure) gives each a mapping in the PS2 adapters' order, kept in this file next to the settings
   and read again at every start. */
#define PAD_MAPPINGS "gamepad_mappings.txt"

static SDL_Mutex *sPadLock; /* (below, with the vibration's thread) */
static int generic_mapping(SDL_Joystick *js, char *out, size_t size);
#ifdef __ANDROID__
static void setup_digital_triggers(int k, SDL_JoystickID id); /* (below, with pad_of) */
#endif
static int pad_quality_score(SDL_Gamepad *g) {
    SDL_Joystick *js;
    int score = 0;
    if (g == NULL) return -1;
    js = SDL_GetGamepadJoystick(g);
    if (js != NULL) {
        score += SDL_GetNumJoystickAxes(js) * 10;
        score += SDL_GetNumJoystickButtons(js);
    }
    if (SDL_GamepadHasAxis(g, SDL_GAMEPAD_AXIS_LEFTX) && SDL_GamepadHasAxis(g, SDL_GAMEPAD_AXIS_LEFTY)) {
        score += 100;
    }
    if (SDL_GamepadHasButton(g, SDL_GAMEPAD_BUTTON_SOUTH)) {
        score += 50;
    }
    return score;
}
static void pads_refresh(void) {
    static unsigned calls;
    SDL_JoystickID *ids;
    int n = 0, i, k;
    if(getenv("BT4_RENDER_TEST") != NULL)return;

    if (!sInit) {
#ifdef __ANDROID__
        /* Route USB & Bluetooth controllers cleanly through Android InputManager / SDLControllerManager:
           avoids raw USB HIDAPI permission loops, focus-freeze disconnects, and duplicate handles on OEM ROMs. */
        SDL_SetHint(SDL_HINT_JOYSTICK_HIDAPI, "0");
        SDL_SetHint(SDL_HINT_JOYSTICK_ALLOW_BACKGROUND_EVENTS, "1");
#endif
        SDL_InitSubSystem(SDL_INIT_GAMEPAD);
#ifdef __ANDROID__
        {   /* (the current folder, written out whole: SDL opens a relative path inside the APK's assets, not where the
                auto-setup below writes the file) */
            char cwd[768], path[800];
            if (getcwd(cwd, sizeof(cwd)) != NULL) {
                snprintf(path, sizeof(path), "%s/%s", cwd, PAD_MAPPINGS);
                SDL_AddGamepadMappingsFromFile(path); /* (none yet: -1, nothing added) */
            }
        }
#else
        SDL_AddGamepadMappingsFromFile(PAD_MAPPINGS); /* (none yet: -1, nothing added) */
#endif
        sPadLock = SDL_CreateMutex();
        sInit = 1;
        test_pad();
    } else if (sPadsStale) {
        sPadsStale = 0;
    } else if (calls++ % (sIdCount == 0 ? 30u : 120u) != 0) { /* look for plugged and unplugged controllers */
        return;
    }
    {   /* Automatically give unmapped physical USB/Bluetooth joysticks (PS2 USB adapters, Generic USB pads,
           DirectInput/Switch-mode pads) a standard PS2 mapping so they work out of the box without setup. */
        static SDL_JoystickID tried[16];
        static int triedCount;
        int nj = 0, j, s;
        SDL_JoystickID *js = SDL_GetJoysticks(&nj);
        for (j = 0; js != NULL && j < nj; j++) {
            SDL_Joystick *raw;
            char map[1024];
            if (SDL_IsGamepad(js[j]) || SDL_IsJoystickVirtual(js[j])) {
                continue;
            }
            for (s = 0; s < triedCount && tried[s] != js[j]; s++) {
            }
            if (s < triedCount) {
                continue;
            }
            if (triedCount < (int)(sizeof(tried) / sizeof(tried[0]))) {
                tried[triedCount++] = js[j];
            }
            raw = SDL_OpenJoystick(js[j]);
            if (raw != NULL) {
                if (generic_mapping(raw, map, sizeof(map)) && SDL_AddGamepadMapping(map) >= 0) {
                    fprintf(stderr, "bt4: auto-mapped USB/generic controller: %s (%04x:%04x)\n",
                            SDL_GetJoystickName(raw) ? SDL_GetJoystickName(raw) : "?",
                            SDL_GetJoystickVendor(raw), SDL_GetJoystickProduct(raw));
                } else {
                    fprintf(stderr, "bt4: controller not used (too few buttons/axes): %s (%04x:%04x)\n",
                            SDL_GetJoystickName(raw) ? SDL_GetJoystickName(raw) : "?",
                            SDL_GetJoystickVendor(raw), SDL_GetJoystickProduct(raw));
                }
                SDL_CloseJoystick(raw);
            }
        }
        SDL_free(js);
    }
    ids = SDL_GetGamepads(&n);
    sIdCount = 0;
    for (i = 0; ids != NULL && i < n && sIdCount < MAX_PADS; i++) {
        if (sTestPad != NULL && !SDL_IsJoystickVirtual(ids[i])) {
            continue; /* (a test is never felt on a real controller) */
        }
        sIds[sIdCount++] = ids[i];
    }
    SDL_free(ids);
    for (k = 0; k < MAX_PADS; k++) { /* close the ones that are gone */
        for (i = 0; i < sIdCount && sIds[i] != sOpen[k].id; i++) {
        }
        if (sOpen[k].pad != NULL && i == sIdCount) {
            fprintf(stderr, "bt3: controller gone: %s\n", SDL_GetGamepadName(sOpen[k].pad) != NULL ? SDL_GetGamepadName(sOpen[k].pad) : "?");
            SDL_LockMutex(sPadLock); /* (not while the vibration's thread sends to it) */
            SDL_CloseGamepad(sOpen[k].pad);
            sOpen[k].pad = NULL;
            sOpen[k].digL2 = sOpen[k].digR2 = 0;
            SDL_UnlockMutex(sPadLock);
        }
    }
    for (i = 0; i < sIdCount; i++) { /* open the new ones */
        for (k = 0; k < MAX_PADS && !(sOpen[k].pad != NULL && sOpen[k].id == sIds[i]); k++) {
        }
        if (k == MAX_PADS) {
            for (k = 0; k < MAX_PADS && sOpen[k].pad != NULL; k++) {
            }
            if (k < MAX_PADS) {
                Uint64 t0 = SDL_GetTicksNS();
                sOpen[k].id = sIds[i];
                sOpen[k].pad = SDL_OpenGamepad(sIds[i]);
                sOpen[k].digL2 = sOpen[k].digR2 = 0;
#ifdef __ANDROID__
                if (sOpen[k].pad != NULL && !SDL_IsJoystickVirtual(sIds[i])) {
                    setup_digital_triggers(k, sIds[i]);
                }
#endif
                if (sOpen[k].pad != NULL && !SDL_IsJoystickVirtual(sIds[i])) {
                    /* (in the log: which controller, its link and battery, and how long opening it held the game) */
                    int pct = -1;
                    SDL_PowerState pw = SDL_GetGamepadPowerInfo(sOpen[k].pad, &pct);
                    SDL_JoystickConnectionState c = SDL_GetGamepadConnectionState(sOpen[k].pad);
                    fprintf(stderr, "bt3: controller added: %s (%04x:%04x, %s), battery %s %d%%, opened in %.1f ms\n",
                            SDL_GetGamepadName(sOpen[k].pad) != NULL ? SDL_GetGamepadName(sOpen[k].pad) : "?", SDL_GetGamepadVendor(sOpen[k].pad),
                            SDL_GetGamepadProduct(sOpen[k].pad),
                            c == SDL_JOYSTICK_CONNECTION_WIRED ? "cable" : c == SDL_JOYSTICK_CONNECTION_WIRELESS ? "wireless" : "link unknown",
                            pw == SDL_POWERSTATE_ON_BATTERY ? "on battery" : pw == SDL_POWERSTATE_CHARGING ? "charging" : pw == SDL_POWERSTATE_CHARGED ? "charged" :
                            pw == SDL_POWERSTATE_NO_BATTERY ? "none" : "unknown", pct, (double)(SDL_GetTicksNS() - t0) / 1e6);
                }
            }
        }
    }
    /* Preserve pinned SDL_JoystickID -> slot assignments across disconnects/reconnects and handle Touch P1 + Pad P2. */
    {
        int p, shared = getenv("BT3_PAD_SHARED") != NULL;
        for (p = 0; p < 4; p++) {
            if (sSlotId[p] != 0) {
                int found = -1;
                for (i = 0; i < sIdCount; i++) {
                    if (sIds[i] == sSlotId[p]) { found = i; break; }
                }
                if (found >= 0) {
                    sPadSlot[p] = found;
                } else {
                    sSlotId[p] = 0;
                }
            }
        }
        if (sSecondController && sIdCount == 1) {
            sPadSlot[0] = -1;
            sSlotId[0] = 0;
            sPadSlot[1] = 0;
            sSlotId[1] = sIds[0];
        } else if (sIdCount > 0) {
            if (sSecondController && sIdCount >= 2 && sPadSlot[0] < 0) {
                sPadSlot[0] = 0;
            }
            if (sPadSlot[0] >= sIdCount) {
                int best = -1, bestScore = -1;
                for (i = 0; i < sIdCount; i++) {
                    int taken = 0;
                    for (p = 1; p < 4 && !shared; p++) {
                        if (sPadSlot[p] == i) { taken = 1; break; }
                    }
                    if (taken) continue;
                    for (k = 0; k < MAX_PADS; k++) {
                        if (sOpen[k].pad != NULL && sOpen[k].id == sIds[i]) {
                            int sc = pad_quality_score(sOpen[k].pad);
                            if (sc > bestScore) { bestScore = sc; best = i; }
                            break;
                        }
                    }
                }
                if (best < 0) best = 0;
                sPadSlot[0] = best;
            }
            if (!shared && sIdCount >= 2 && sPadSlot[0] >= 0 && sPadSlot[1] == sPadSlot[0]) {
                for (i = 0; i < sIdCount; i++) {
                    if (i != sPadSlot[0]) { sPadSlot[1] = i; break; }
                }
            }
            for (p = 0; p < 4; p++) {
                if (sPadSlot[p] >= 0 && sPadSlot[p] < sIdCount) {
                    sSlotId[p] = sIds[sPadSlot[p]];
                } else {
                    sSlotId[p] = 0;
                }
            }
        } else {
            for (p = 0; p < 4; p++) sSlotId[p] = 0;
        }
    }
    if (calls < 400) {
        test_pad_axes();
    }
    if (calls % 240 == 0) { /* (about every two minutes: a controller that switches itself off on a low battery shows here) */
        for (k = 0; k < MAX_PADS; k++) {
            int pct = -1;
            if (sOpen[k].pad != NULL && !SDL_IsJoystickVirtual(sOpen[k].id) && SDL_GetGamepadPowerInfo(sOpen[k].pad, &pct) == SDL_POWERSTATE_ON_BATTERY) {
                fprintf(stderr, "bt3: controller %s: battery %d%%\n", SDL_GetGamepadName(sOpen[k].pad) != NULL ? SDL_GetGamepadName(sOpen[k].pad) : "?", pct);
            }
        }
    }
}

#ifdef __ANDROID__
static int mapping_uses(const char *m, const char *input) {
    size_t n = strlen(input);
    const char *at;
    for (at = strstr(m, input); at != NULL; at = strstr(at + 1, input)) {
        if (at > m && at[-1] == ':' && (at[n] == ',' || at[n] == '\0')) {
            return 1;
        }
    }
    return 0;
}
static void triggers_from_keys(SDL_Gamepad *pad, SDL_JoystickID id) {
    SDL_GUID guid = SDL_GetGamepadGUIDForID(id);
    unsigned keys = (unsigned)guid.data[12] | (unsigned)guid.data[13] << 8;
    char *m, *more;
    int r2;
    if (SDL_GamepadHasAxis(pad, SDL_GAMEPAD_AXIS_LEFT_TRIGGER) || SDL_GamepadHasAxis(pad, SDL_GAMEPAD_AXIS_RIGHT_TRIGGER) ||
        !(keys & (1u << 15)) || SDL_GetNumJoystickButtons(SDL_GetGamepadJoystick(pad)) < 16) {
        return;
    }
    r2 = SDL_GetNumJoystickButtons(SDL_GetGamepadJoystick(pad)) >= 17;
    m = SDL_GetGamepadMapping(pad);
    if (m == NULL || mapping_uses(m, "b15") || mapping_uses(m, "b16")) {
        SDL_free(m);
        return;
    }
    if (SDL_asprintf(&more, "%s%slefttrigger:b15,%s", m, m[0] != '\0' && m[strlen(m) - 1] != ',' ? "," : "", r2 ? "righttrigger:b16," : "") > 0) {
        if (SDL_AddGamepadMapping(more) >= 0) {
            fprintf(stderr, "bt3: controls: %s has L2 / R2 as keys only: they are its triggers\n",
                    SDL_GetGamepadName(pad) != NULL ? SDL_GetGamepadName(pad) : "?");
        }
        SDL_free(more);
    }
    SDL_free(m);
}
static void setup_digital_triggers(int k, SDL_JoystickID id) {
    SDL_Gamepad *pad = sOpen[k].pad;
    SDL_Joystick *js;
    char *m;
    int nbtns;
    sOpen[k].digL2 = sOpen[k].digR2 = 0;
    if (pad == NULL || SDL_IsJoystickVirtual(id)) {
        return;
    }
    triggers_from_keys(pad, id);
    js = SDL_GetGamepadJoystick(pad);
    nbtns = js != NULL ? SDL_GetNumJoystickButtons(js) : 0;
    m = SDL_GetGamepadMapping(pad);
    if (nbtns > 15 && (m == NULL || !mapping_uses(m, "b15"))) {
        sOpen[k].digL2 = 1;
    }
    if (nbtns > 16 && (m == NULL || !mapping_uses(m, "b16"))) {
        sOpen[k].digR2 = 1;
    }
    SDL_free(m);
}
#endif

static int trigger_pressed(SDL_Gamepad *g, int right) {
    if (SDL_GetGamepadAxis(g, right ? SDL_GAMEPAD_AXIS_RIGHT_TRIGGER : SDL_GAMEPAD_AXIS_LEFT_TRIGGER) > PORT_TRIGGER_AT) {
        return 1;
    }
#ifdef __ANDROID__
    {
        int k;
        for (k = 0; k < MAX_PADS; k++) {
            if (sOpen[k].pad == g) {
                if (right ? sOpen[k].digR2 : sOpen[k].digL2) {
                    SDL_Joystick *js = SDL_GetGamepadJoystick(g);
                    if (js != NULL && SDL_GetJoystickButton(js, right ? 16 : 15)) {
                        return 1;
                    }
                }
                break;
            }
        }
    }
#endif
    return 0;
}

static SDL_Gamepad *pad_of(int player) {
    int slot = sPadSlot[player], k;
    SDL_JoystickID wantId;
    if(sSeatsActive) return pad_id(sSeats.device[player]);
    if (slot < 0 || slot >= sIdCount) {
        return NULL;
    }
    wantId = sSlotId[player] != 0 ? sSlotId[player] : sIds[slot];
    for (k = 0; k < MAX_PADS; k++) {
        if (sOpen[k].pad != NULL && sOpen[k].id == wantId) {
            return sOpen[k].pad;
        }
    }
    for (k = 0; k < MAX_PADS; k++) {
        if (sOpen[k].pad != NULL && sOpen[k].id == sIds[slot]) {
            return sOpen[k].pad;
        }
    }
    return NULL;
}

int PortInput_ConnectedPadsText(char *out, int size) {
    int i, k, pos = 0;
    if (out == NULL || size <= 0) return 0;
    out[0] = '\0';
    pthread_once(&sLoadOnce, load);
    pads_refresh();
    for (i = 0; i < sIdCount; i++) {
        const char *nm = "Controller";
        char clean[64];
        int j = 0;
        for (k = 0; k < MAX_PADS; k++) {
            if (sOpen[k].pad != NULL && sOpen[k].id == sIds[i]) {
                const char *gn = SDL_GetGamepadName(sOpen[k].pad);
                if (gn != NULL && gn[0] != '\0') nm = gn;
                break;
            }
        }
        for (k = 0; nm[k] != '\0' && j + 1 < (int)sizeof(clean); k++) {
            clean[j++] = (nm[k] == '|' || nm[k] == ':' || nm[k] == '\n' || nm[k] == '\r') ? ' ' : nm[k];
        }
        clean[j] = '\0';
        pos += snprintf(out + pos, (size_t)(size - pos), "%s%d:%s", i > 0 ? "|" : "", i, clean);
        if (pos >= size - 1) break;
    }
    return pos;
}

/* A mapping for a joystick SDL has none for, in the order of the PS2 controller's USB adapters and of most generic
   pads made after them: 0 triangle, 1 circle, 2 cross, 3 square, 4 L2, 5 R2, 6 L1, 7 R1, 8 SELECT, 9 START, 10 L3,
   11 R3, the d-pad on the first hat, the sticks on axes 0 1 (left) and 2 3 (right). Only what the joystick has. */
static int generic_mapping(SDL_Joystick *js, char *out, size_t size) {
    static const char *const kButton[12] = {"y", "b", "a", "x", "lefttrigger", "righttrigger", "leftshoulder", "rightshoulder",
                                            "back", "start", "leftstick", "rightstick"};
    static const char *const kAxis[4] = {"leftx", "lefty", "rightx", "righty"};
    char guid[64];
    const char *name = SDL_GetJoystickName(js);
    int buttons = SDL_GetNumJoystickButtons(js), axes = SDL_GetNumJoystickAxes(js), b, first = 0;
    size_t used;

#ifdef __ANDROID__
    if (buttons > 20) {
        first = 20;
    }
#endif

    SDL_GUIDToString(SDL_GetJoystickGUID(js), guid, (int)sizeof(guid));
    used = (size_t)snprintf(out, size, "%s,%s,", guid, name != NULL && name[0] != '\0' ? name : "Controller");
    for (b = 0; b < 12 && first + b < buttons && used < size; b++) {
        used += (size_t)snprintf(out + used, size - used, "%s:b%d,", kButton[b], first + b);
    }
    if (SDL_GetNumJoystickHats(js) > 0 && used < size) {
        used += (size_t)snprintf(out + used, size - used, "dpup:h0.1,dpright:h0.2,dpdown:h0.4,dpleft:h0.8,");
    }
    for (b = 0; b < 4 && b < axes && used < size; b++) {
        used += (size_t)snprintf(out + used, size - used, "%s:a%d,", kAxis[b], b);
    }
    return buttons - first >= 4 && used < size;
}

/* The automatic set-up (the Controls page's button): every connected controller SDL does not know gets the PS2
   order above (kept in PAD_MAPPINGS); the player plays with the wireless one (else the first one); its buttons are
   the PS2 controller's (cross at the bottom, circle right, square left, triangle top, L1 / R1, L2 / R2, L3 / R3,
   START, SELECT), the sticks get a deadzone of 10 % (a worn or cheap stick drifts) and vibration is on. The
   keyboard is left as it is. Returns the controller's slot, -1 when none is connected; its name in `name`. */
int PortInput_AutoConfigure(int player, char *name, int size) {
    SDL_JoystickID *ids;
    int n = 0, i, a, chosen = -1, wireless = -1;

    pthread_once(&sLoadOnce, load);
    if (!sInit) {
        SDL_InitSubSystem(SDL_INIT_GAMEPAD);
    }
    ids = SDL_GetJoysticks(&n);
    for (i = 0; ids != NULL && i < n; i++) {
        SDL_Joystick *js;
        char map[1024];

        if (SDL_IsGamepad(ids[i]) || SDL_IsJoystickVirtual(ids[i]) || (js = SDL_OpenJoystick(ids[i])) == NULL) {
            continue;
        }
        if (generic_mapping(js, map, sizeof(map)) && SDL_AddGamepadMapping(map) >= 0) {
            FILE *f = fopen(PAD_MAPPINGS, "a");
            fprintf(stderr, "bt3: controls: %s had no mapping: the PS2 order given to it\n", SDL_GetJoystickName(js));
            if (f != NULL) {
                fprintf(f, "%s\n", map);
                fclose(f);
            }
        }
        SDL_CloseJoystick(js);
    }
    SDL_free(ids);
    ids = SDL_GetGamepads(&n); /* (in the order pads_refresh numbers them) */
    for (i = 0; ids != NULL && i < n; i++) {
        SDL_Gamepad *pad;

        if (SDL_IsJoystickVirtual(ids[i])) {
            continue;
        }
        if (chosen < 0) {
            chosen = i;
        }
        if (wireless < 0 && (pad = SDL_OpenGamepad(ids[i])) != NULL) {
            if (SDL_GetGamepadConnectionState(pad) == SDL_JOYSTICK_CONNECTION_WIRELESS) {
                wireless = i;
            }
            SDL_CloseGamepad(pad);
        }
    }
    if (wireless >= 0) {
        chosen = wireless;
    }
    if (name != NULL && size > 0) {
        snprintf(name, (size_t)size, "%s", chosen >= 0 && SDL_GetGamepadNameForID(ids[chosen]) != NULL ? SDL_GetGamepadNameForID(ids[chosen]) : "");
    }
    SDL_free(ids);
    for (a = 0; a < PORT_PAD_BUTTONS; a++) {
        sPadBtn[player][a] = kActions[a].pad;
    }
    if (chosen >= 0 && player >= 0 && player < 4) {
        int o;
        sPadSlot[player] = chosen;
        sSlotId[player] = 0;
        for (o = 0; o < 4; o++) {
            if (o != player && sPadSlot[o] == chosen) {
                int alt = -1;
                for (i = 0; i < n; i++) {
                    if (i != chosen) { alt = i; break; }
                }
                sPadSlot[o] = alt;
                sSlotId[o] = 0;
            }
        }
    }
    sDeadzone[player][0] = sDeadzone[player][1] = 10;
    sVib[player][0] = 1;
    sVib[player][1] = 100;
    sPadsStale = 1;
    PortInput_Save();
    return chosen;
}

/* Alt+Enter belongs to the window, even when input is sampled before its
   queued event is handled. Keep Enter reserved if Alt is released first. */
static int window_key(const bool *keys, int sc) {
    static unsigned held;
    unsigned bit = sc == SDL_SCANCODE_RETURN ? 1 : sc == SDL_SCANCODE_KP_ENTER ? 2 : 0;
    if (sc == SDL_SCANCODE_F11) return 1;
    if (!bit) return 0;
    if (!keys[sc]) held &= ~bit;
    else if (keys[SDL_SCANCODE_LALT] || keys[SDL_SCANCODE_RALT]) held |= bit;
    return (held & bit) != 0;
}

static unsigned join_keys(int profile) {
    const bool *keys=SDL_GetKeyboardState(NULL);
    int start=sKeys[profile][14],back=sKeys[profile][15];
    return (start>0&&start<SDL_SCANCODE_COUNT&&!window_key(keys,start)&&keys[start]?B_START:0) |
        (back>0&&back<SDL_SCANCODE_COUNT&&!window_key(keys,back)&&keys[back]?B_SELECT:0);
}
static int join_key_unique(int profile) {
    int i,key=sKeys[profile][14];
    if(key<=0) return 0;
    for(i=0;i<profile;i++) if(sKeys[i][14]==key) return 0;
    return 1;
}
void Port_TagControllersBegin(int players) {
    pthread_once(&sLoadOnce,load); pads_refresh();
    sSavedSeats=sSeats; sSeatsSavedActive=sSeatsActive;
    memset(&sSeats,0,sizeof(sSeats)); sSeats.count=range(players,1,4);
    sChecking=1; sSeatsActive=0;
    for(int k=0;k<MAX_PADS;k++) {
        sJoinIds[k]=sOpen[k].id;
        sJoinHeld[k]=sOpen[k].pad?
            (SDL_GetGamepadButton(sOpen[k].pad,SDL_GAMEPAD_BUTTON_START)?B_START:0)|
            (SDL_GetGamepadButton(sOpen[k].pad,SDL_GAMEPAD_BUTTON_BACK)?B_SELECT:0):0;
    }
    for(int k=0;k<4;k++) sJoinHeld[MAX_PADS+k]=join_keys(k);
    __atomic_store_n(&sTouchJoinTapped,0u,__ATOMIC_RELEASE);
}
void Port_TagControllersPoll(void) {
    if(!sChecking || gPortOverlayOpen || gPortInputCapture) return;
    pads_refresh();
    for(int k=0;k<MAX_PADS+4;k++) {
        int id; unsigned held;
        if(k<MAX_PADS) {
            if(!sOpen[k].pad || !SDL_GamepadConnected(sOpen[k].pad)) continue;
            id=(int)sOpen[k].id;
            if(sJoinIds[k]!=sOpen[k].id) {sJoinIds[k]=sOpen[k].id;sJoinHeld[k]=0;}
            held=(SDL_GetGamepadButton(sOpen[k].pad,SDL_GAMEPAD_BUTTON_START)?B_START:0)|
                (SDL_GetGamepadButton(sOpen[k].pad,SDL_GAMEPAD_BUTTON_BACK)?B_SELECT:0);
        } else {
            int profile=k-MAX_PADS;
            if(!join_key_unique(profile)) continue;
            id=-1-profile; held=join_keys(profile);
        }
        unsigned pressed=held&~sJoinHeld[k]; sJoinHeld[k]=held;
        if(pressed&B_SELECT) TagSeats_Leave(&sSeats,id);
        else if(pressed&B_START) TagSeats_Join(&sSeats,id);
    }
    {   /* the on-screen controller: its taps since the last poll */
        unsigned tapped=__atomic_exchange_n(&sTouchJoinTapped,0u,__ATOMIC_ACQ_REL);
        if(tapped&B_SELECT) TagSeats_Leave(&sSeats,TOUCH_SEAT);
        else if(tapped&B_START) TagSeats_Join(&sSeats,TOUCH_SEAT);
    }
    /* A disconnected seat becomes available for an explicit new check-in.
       Nothing in an active match silently moves to a different controller. */
    for(int p=0;p<sSeats.count;p++) if(sSeats.device[p]>0&&!pad_id(sSeats.device[p])) sSeats.device[p]=0;
    sSeatsActive=sSeats.device[0]!=0;
}
int Port_TagControllersReady(int players) {
    if(!sSeatsActive || players>sSeats.count) return 0;
    for(int p=0;p<players;p++) {
        int id=sSeats.device[p];
        if(!id || (id>0&&!pad_id(id)) || (id<0&&id!=TOUCH_SEAT&&!join_key_unique(-id-1))) return 0;
    }
    return 1;
}
int Port_TagControllersCommit(void) {
    if(!Port_TagControllersReady(sSeats.count)) return 0;
    sChecking=0; swallow_set(2); key_swallow_set(1);
    return 1;
}
void Port_TagControllersCancel(void) {
    if(!sChecking) return;
    sSeats=sSavedSeats; sSeatsActive=sSeatsSavedActive; sChecking=0;
    swallow_set(2); key_swallow_set(1);
}
int Port_TagControllersActive(void) {return sChecking;}
void Port_TagControllersName(int player,unsigned address,int capacity) {
    char *out=(char *)(uintptr_t)address;
    int id=sSeats.device[player];
    const char *name=id>0&&pad_id(id)?SDL_GetGamepadName(pad_id(id)):NULL;
    if(capacity<1) return;
    if(!id) snprintf(out,capacity,"Press START to join");
    else if(id==TOUCH_SEAT) snprintf(out,capacity,"Touch screen");
    else if(id<0) snprintf(out,capacity,"Keyboard profile %d",-id);
    else snprintf(out,capacity,"%s",name?name:"Disconnected - check in again");
}
/* Real SDL devices and the real packet reader, opt-in only. Tests shuffled
   joins, duplicate claims, leaving, buttons, sticks, disconnect and cancel. */
static void checkin_test(void) {
    static int ran;
    extern int Port_PadRead(int,unsigned char *);
    extern void Port_TagTestCheck(int,int);
    const int order[4]={2,0,3,1};
    unsigned char data[18];
    if(ran || !getenv("BT3_TAG_CHECKIN_TEST")) return;
    ran=1;
    Port_TagControllersBegin(4);
    for(int p=0;p<4;p++) {
        int source=order[p];
        Port_TagTestCheck(sCheckPads[source]!=NULL,110+p);
        SDL_SetJoystickVirtualButton(sCheckPads[source],SDL_GAMEPAD_BUTTON_START,true);
        SDL_UpdateJoysticks(); Port_TagControllersPoll(); Port_TagControllersPoll();
        Port_TagTestCheck(sSeats.device[p]==(int)sCheckIds[source],120+p);
        Port_TagTestCheck(Port_TagControllersReady(4)==(p==3),130+p);
        SDL_SetJoystickVirtualButton(sCheckPads[source],SDL_GAMEPAD_BUTTON_START,false);
        SDL_UpdateJoysticks(); Port_TagControllersPoll();
    }
    SDL_SetJoystickVirtualButton(sCheckPads[0],SDL_GAMEPAD_BUTTON_BACK,true);
    SDL_UpdateJoysticks(); Port_TagControllersPoll();
    Port_TagTestCheck(sSeats.device[1]==0 && !Port_TagControllersCommit(),140);
    SDL_SetJoystickVirtualButton(sCheckPads[0],SDL_GAMEPAD_BUTTON_BACK,false);
    SDL_SetJoystickVirtualButton(sCheckPads[2],SDL_GAMEPAD_BUTTON_START,true);
    SDL_UpdateJoysticks(); Port_TagControllersPoll();
    Port_TagTestCheck(sSeats.device[1]==0,141);
    SDL_SetJoystickVirtualButton(sCheckPads[2],SDL_GAMEPAD_BUTTON_START,false);
    SDL_SetJoystickVirtualButton(sCheckPads[0],SDL_GAMEPAD_BUTTON_START,true);
    SDL_UpdateJoysticks(); Port_TagControllersPoll();
    SDL_SetJoystickVirtualButton(sCheckPads[0],SDL_GAMEPAD_BUTTON_START,false);
    SDL_UpdateJoysticks(); Port_TagControllersPoll();
    Port_TagTestCheck(Port_TagControllersCommit(),142);
    Port_PadRead(0,data); /* let the commit buttons go */
    for(int p=0;p<4;p++) {
        int source=order[p];
        SDL_SetJoystickVirtualButton(sCheckPads[source],SDL_GAMEPAD_BUTTON_NORTH,true);
        SDL_SetJoystickVirtualAxis(sCheckPads[source],SDL_GAMEPAD_AXIS_LEFTX,32767);
        SDL_UpdateJoysticks();
        for(int k=0;k<4;k++) {
            Port_PadRead(k,data);
            unsigned held=(~(data[0]|data[1]<<8))&0xffff;
            Port_TagTestCheck(((held&B_TRIANGLE)!=0)==(k==p),150+p*4+k);
            Port_TagTestCheck((data[4]>240)==(k==p),170+p*4+k);
        }
        SDL_SetJoystickVirtualButton(sCheckPads[source],SDL_GAMEPAD_BUTTON_NORTH,false);
        SDL_SetJoystickVirtualAxis(sCheckPads[source],SDL_GAMEPAD_AXIS_LEFTX,0);
        SDL_UpdateJoysticks();
    }
    SDL_CloseJoystick(sCheckPads[0]); SDL_DetachVirtualJoystick(sCheckIds[0]); SDL_UpdateJoysticks();
    Port_TagTestCheck(!Port_TagControllersReady(4)&&pad_of(1)==NULL&&pad_of(0)!=NULL,190);
    Port_TagControllersBegin(2); Port_TagControllersCancel();
    Port_TagTestCheck(sSeats.device[0]==(int)sCheckIds[2]&&sSeats.device[1]==(int)sCheckIds[0],191);
    fprintf(stderr,"tagteam: SDL controller check-in and routing passed\n");
    Port_TagTestCheck(1,99);
}

/* BT3_PAD="frame:button,frame:button,...": scripted presses for player 1, each held for 4 frames from that frame
   (frame = the renderer's frame counter). Buttons: start select up down left right cross circle square triangle
   l1 r1 l2 r2 l3 r3. For tests without a person at the keyboard. */
static unsigned script_buttons(int socket) {
    static const struct { const char *name; unsigned bit; } names[] = {
        {"start", B_START}, {"select", B_SELECT}, {"up", B_UP}, {"down", B_DOWN}, {"left", B_LEFT}, {"right", B_RIGHT},
        {"cross", B_CROSS}, {"circle", B_CIRCLE}, {"square", B_SQUARE}, {"triangle", B_TRIANGLE}, {"l1", B_L1}, {"r1", B_R1},
        {"l2", B_L2}, {"r2", B_R2}, {"l3", B_L3}, {"r3", B_R3},
    };
    static struct { unsigned frame, bit; } events[4][256];
    static int counts[4] = {-1,-1,-1,-1};
    int count=counts[socket];
    __typeof__(events[0][0]) *ev=events[socket];
    unsigned btn = 0;
    int i;

    if (count < 0) {
        static const char *const keys[] = {"BT3_PAD", "BT3_PAD_2", "BT3_PAD_3", "BT3_PAD_4"};
        /* The renderer's getenv macro caches per call site; Port_GetEnv caches
           by pointer. Each controller needs its own permanent key string. */
        const char *p = Port_GetEnv(keys[socket]);
        count = 0;
        while (p != NULL && *p != 0 && count < 256) {
            char name[16];
            unsigned frame;
            int used = 0;
            size_t k;
            if (sscanf(p, "%u:%15[a-z0-9]%n", &frame, name, &used) != 2) {
                break;
            }
            for (k = 0; k < sizeof(names) / sizeof(names[0]); k++) {
                if (strcmp(name, names[k].name) == 0) {
                    ev[count].frame = frame;
                    ev[count++].bit = names[k].bit;
                }
            }
            p += used;
            if (*p == ',') { p++; }
        }
    }
    counts[socket]=count;
    for (i = 0; i < count; i++) {
        if (gGsFrame >= ev[i].frame && gGsFrame < ev[i].frame + 4) {
            btn |= ev[i].bit;
        }
    }
    return btn;
}

/* Fills `data` (18 bytes) for controller port `socket`. Returns 0 when there is no window (the caller keeps the
   idle pad). */
/* "Clashes: Square counts as a direction" (setting clash_square, off by default, on by default on Android; BT3_CLASH_SQUARE=1).
 *
 * In a clash (two beams or two rushes meeting) the game counts one thing: the frames in which a direction is newly
 * pressed (input 51 = BTLC_DIR_P; BtlAct_ClashStruggleHandler and BtlAct_ClashBlowsHandler). Turning the stick is
 * the usual way to make them, four a turn; tapping directions makes them as well. With the setting on, while this
 * player's fighter is in a clash action, Square is taken off the pad and each press of it holds the stick in the
 * next of up, right, down, left for as long as it is held: one press, one newly pressed direction, as a tap of
 * the d-pad gives. The stick and the d-pad go on working beside it.
 *
 * A press can be made to count for more than one (setting clash_square_x, in quarters: 4, 6, 7, 8 or 9 for 1, 1.5,
 * 1.75, 2 or 2.25; 2.25 unless set; BT3_CLASH_SQUARE_X): the d-pad has four buttons to tap in turn and the stick four
 * directions a turn, Square is one button. What a press is worth beyond one is kept as credit, and whenever a
 * whole point of it is owed the stick is put in the next direction for one frame without a press: four presses at
 * 1.75 give 2, 2, 2, 1. Still at most one newly pressed direction a frame, the game's own limit, and credit does
 * not pile up beyond two points or outlast the clash.
 *
 * This is done to the pad's own bytes, before they reach the game or the other player of an online match: the
 * game sees an ordinary pad, so the two copies of an online match compute the same fight whoever has it on. */
static int sClashSquare = -1;
static int sClashStick = -1;
int Port_ClashStick(void) {
    if(sClashStick<0)sClashStick=Port_Setting("clash_stick",0)!=0;
    return sClashStick;
}
void Port_ClashStickSet(int on) {
    sClashStick=on!=0;Port_SettingSave("clash_stick",sClashStick);Port_SettingsWrite();
}

/* Adapt only local pad bytes before networking/recording. Keep the original
 * BT4 scoring and let peers replay ordinary button presses. One sector change
 * earns one tap, with a release between taps, never one tap per held frame. */
static void clash_stick(int socket,unsigned *btn,unsigned char lx,unsigned char ly) {
    extern void *BtlChar_FindByObjId(int), *BtlChar_FindBySide(int);
    extern int BtlAct_GetCurrent(void *),Port_NetActive(void),Port_NetMe(void);
    extern int PortMods_ViewActor(int);
    static int sector[2]={-1,-1},pulse[2];
    int side=Port_NetActive()?Port_NetMe():socket;
    void *chr=BtlChar_FindBySide(PortMods_ViewActor(side));
    int action=chr?BtlAct_GetCurrent(chr):-1;
    int in=(action>=0x130&&action<=0x132)||action==0xFA||action==0xFB||action==0xFC;
    int x=(int)lx-128,y=(int)ly-128,next=-1;
    if(!Port_ClashStick()||!in){sector[socket]=-1;pulse[socket]=0;return;}
    if(abs(x)>80||abs(y)>80)next=abs(x)>abs(y)?(x>0?1:3):(y>0?2:0);
    if(pulse[socket]){pulse[socket]=0;return;}
    if(next>=0&&next!=sector[socket]){
        *btn|=B_SQUARE|B_TRIANGLE;pulse[socket]=1;
    }
    sector[socket]=next;
}

int Port_ClashSquare(void) {
    if (sClashSquare < 0) {
#ifdef __ANDROID__
        /* Android: on unless the player turned it off (the launcher's Controls page, or the in-game window): turning a
           stick round in a clash is awkward on a screen and on a handheld's small sticks, a button to mash is not. */
        sClashSquare = getenv("BT3_CLASH_SQUARE") != NULL ? atoi(getenv("BT3_CLASH_SQUARE")) != 0 : Port_Setting("clash_square", 1) != 0;
#else
        sClashSquare = getenv("BT3_CLASH_SQUARE") != NULL ? atoi(getenv("BT3_CLASH_SQUARE")) != 0 : Port_Setting("clash_square", 0) != 0;
#endif
    }
    return sClashSquare;
}

/* What a press of Square is worth in a clash, in quarters of a point (4, 6, 7, 8 or 9). */
static int sClashSquareX = -1;

int Port_ClashSquareX(void) {
    if (sClashSquareX < 0) {
        int x = getenv("BT3_CLASH_SQUARE_X") != NULL ? atoi(getenv("BT3_CLASH_SQUARE_X")) : Port_Setting("clash_square_x", 9);
        sClashSquareX = x == 4 || x == 6 || x == 7 || x == 8 || x == 9 ? x : 9;
    }
    return sClashSquareX;
}

void Port_ClashSquareXSet(int quarters) {
    sClashSquareX = quarters == 4 || quarters == 6 || quarters == 7 || quarters == 8 || quarters == 9 ? quarters : 9;
    Port_SettingSave("clash_square_x", sClashSquareX);
    Port_SettingsWrite(); /* (in the file at once: the value was lost at the end unless another setting was written after it) */
}

void Port_ClashSquareSet(int on) {
    sClashSquare = on != 0;
    Port_SettingSave("clash_square", sClashSquare);
    Port_SettingsWrite();
}

static void clash_square(int socket, unsigned *btn, unsigned char *lx, unsigned char *ly) {
    extern void *BtlChar_FindByObjId(int objId); /* the game: the fighter of a side, NULL outside a fight */
    extern int BtlAct_GetCurrent(void *chr);     /* its action */
    extern int Port_NetActive(void), Port_NetMe(void);
    static int dir[4], was[4], credit[4]; /* (credit: quarters of a point owed beyond the press's own) */
    int side = Port_NetActive() ? Port_NetMe() : socket, in = 0, down = (*btn & B_SQUARE) != 0, extra = 0;
    void *chr;

    extern int TagTeam_Active(void),TagNet_Enabled(void);
    if (getenv("BT3_TAG_TEAM") && (TagTeam_Active() || TagNet_Enabled())) { /* (a normal match keeps Port_NetMe: its guest is fighter 1) */
        extern int TagTeam_ViewActor(int),TagNet_Role(void);
        int player=TagNet_Enabled()?TagNet_Role():socket;
        if(TagNet_Enabled() && (player<0 || player>=10))return; /* Free camera input never assists a clash. */
        side=TagTeam_ViewActor(player);
    }
    if (!Port_ClashSquare()) {
        return;
    }
    if (getenv("BT3_CLASH_TEST") != NULL) {
        in = 1; /* testing: as if in a clash all the time */
    } else if ((chr = BtlChar_FindByObjId(side)) != NULL) {
        int action = BtlAct_GetCurrent(chr);
        in = (action >= 0x130 && action <= 0x132) || action == 0xFA || action == 0xFB || action == 0xFC;
    }
    if (!in) {
        was[socket] = down; /* (a Square held into the clash is not a press in it) */
        credit[socket] = 0;
        return;
    }
    if (down && !was[socket]) {
        dir[socket] = (dir[socket] + 1) & 3;
        credit[socket] += Port_ClashSquareX() - 4;
        if (credit[socket] > 8) {
            credit[socket] = 8;
        }
    } else if (credit[socket] >= 4) { /* a whole point is owed: the next direction for this frame, without a press */
        dir[socket] = (dir[socket] + 1) & 3;
        credit[socket] -= 4;
        extra = 1;
    }
    was[socket] = down;
    *btn &= ~(unsigned)B_SQUARE;
    if (down || extra) {
        switch (dir[socket]) {
        case 0: *ly = 0x00; break; /* up */
        case 1: *lx = 0xFF; break; /* right */
        case 2: *ly = 0xFF; break; /* down */
        default: *lx = 0x00; break; /* left */
        }
    }
}

/* BT3_CLASH_LOG=1: one line for every point a clash counts from a newly pressed direction (the stick, the d-pad, or
   Square with the option above), and the total as a beam clash ends. Called from the game's clash handlers. */
void Port_ClashLog(int player, const char *what, int fromInput, int total, int frame) {
    static int on = -1;

    if (on < 0) {
        on = getenv("BT3_CLASH_LOG") != NULL;
    }
    if (!on) {
        return;
    }
    if (fromInput) {
        fprintf(stderr, "clash: player %d, %s, frame %d: +1 from input, total %d%s\n", player + 1, what, frame, total,
                Port_ClashSquare() ? " (Square option on)" : "");
    } else {
        fprintf(stderr, "clash: player %d, %s ended after %d frames with %d points\n", player + 1, what, frame, total);
    }
}

/* The sticks.
 *
 * The game (src/sys/pad.c, Pad_Update) takes each axis as a byte, 0..255 with the rest between 127 and 128, and
 * gives every axis by itself a deadzone of PAD_STICK_DEADZONE = 50 of the 127.5 (39%): value = (|byte - 127.5| -
 * 50) / 77.5, zero below. The pair is then brought inside the unit circle, and the stick counts as a direction
 * (the menus, dashes, the clash counter) when the larger of the two values is beyond 0.5: 69.6% of the way on an
 * axis. Its zone of rest is therefore a square, and a diagonal starts late.
 *
 * Deadzone -1 ("Original") passes the controller's bytes as they are: that. A deadzone d of 0..PORT_DEADZONE_MAX
 * percent is a round one instead: with m the stick's distance from the centre (0..1, the corners of a square gate
 * cut to 1), nothing below d, and from there
 *     out = (m - d) / (1 - d)        in the stick's own direction
 * which is zero at the edge of the zone and 1 at full tilt. The bytes are then the ones the game's own formula
 * turns back into `out` (0x80 for zero, else 127.5 +- (50 + |out| * 77.5), to the nearest of the 78 steps a side),
 * so the game is left as it is and its direction test, 0.5 of `out`, falls at d + (1 - d) / 2 of the way: half way
 * between the zone's edge and full tilt, in every direction. It is done to the pad's bytes, before they reach the
 * game or the other player of an online match (as the Square option above).
 */
static unsigned char game_byte(double v) {
    double a = fabs(v) * 77.5;
    int k;

    if (a < 0.25) { /* (nearer to nothing than to the first step, 0.5) */
        return 0x80;
    }
    k = range((int)a, 0, 77); /* the steps are at k + 0.5 */
    return (unsigned char)(v > 0.0 ? 178 + k : 77 - k);
}

static void stick_bytes(int deadzone, int x, int y, unsigned char *bx, unsigned char *by) {
#ifdef __ANDROID__
    if (deadzone < 0) deadzone = 10;
#endif
    double fx = x < -32767 ? -1.0 : x / 32767.0, fy = y < -32767 ? -1.0 : y / 32767.0;
    double m = sqrt(fx * fx + fy * fy), d = deadzone / 100.0, out;

    if (deadzone < 0) {
        *bx = (unsigned char)((x + 32768) >> 8);
        *by = (unsigned char)((y + 32768) >> 8);
        return;
    }
    if (m <= d || m <= 0.0) {
        *bx = *by = 0x80;
        return;
    }
    out = ((m > 1.0 ? 1.0 : m) - d) / (1.0 - d);
    *bx = game_byte(fx / m * out);
    *by = game_byte(fy / m * out);
}

/* What the game makes of a stick's two bytes: Pad_StickToFloat and Pad_Update's steps (src/sys/pad.c), done again
   here in the same single-precision arithmetic. (The game's own function cannot be called from this side: its
   floats are not passed as the host's are. BT3_STICK_TEST prints this beside what the game itself then has.) */
static float game_axis(unsigned char raw) {
    float value = (float)raw - 127.5f;

    if (0.0f < value) {
        value -= 50.0f;
        if (value < 0.0f) {
            value = 0.0f;
        }
    } else {
        value += 50.0f;
        if (0.0f < value) {
            value = 0.0f;
        }
    }
    return value / (127.5f - 50.0f);
}

static void game_stick(const unsigned char b[2], float out[2], int *dir) {
    float len;

    out[0] = game_axis(b[0]);
    out[1] = game_axis(b[1]);
    len = out[0] * out[0] + out[1] * out[1];
    if (len > 1.0f) {
        len = 1.0f / sqrtf(len);
        out[0] *= len;
        out[1] *= len;
    }
    if (fabsf(out[0]) > fabsf(out[1])) {
        *dir = out[0] > 0.5f ? 4 : out[0] < -0.5f ? 3 : 0;
    } else {
        *dir = out[1] > 0.5f ? 2 : out[1] < -0.5f ? 1 : 0;
    }
}

/* For the settings window: the sticks and triggers of a player's controller now, and what the game would get. */
void PortInput_StickView(int player, PortStickView *out) {
    static const SDL_GamepadAxis axes[2][2] = {{SDL_GAMEPAD_AXIS_LEFTX, SDL_GAMEPAD_AXIS_LEFTY}, {SDL_GAMEPAD_AXIS_RIGHTX, SDL_GAMEPAD_AXIS_RIGHTY}};
    SDL_Gamepad *g;
    int s, i;

    pthread_once(&sLoadOnce, load);
    memset(out, 0, sizeof(*out));
    g = pad_of(player);
    out->connected = g != NULL;
    out->canVibrate = g != NULL && SDL_GetBooleanProperty(SDL_GetGamepadProperties(g), SDL_PROP_GAMEPAD_CAP_RUMBLE_BOOLEAN, false);
    for (s = 0; s < 2; s++) {
        int v[2] = {0, 0};
        for (i = 0; i < 2 && g != NULL; i++) {
            v[i] = SDL_GetGamepadAxis(g, axes[s][i]);
            out->raw[s][i] = v[i] < -32767 ? -1.0f : (float)v[i] / 32767.0f;
        }
        stick_bytes(sDeadzone[player][s], v[0], v[1], &out->bytes[s][0], &out->bytes[s][1]);
        game_stick(out->bytes[s], out->game[s], &out->dir[s]);
        if (g != NULL) {
            int t = SDL_GetGamepadAxis(g, s == 0 ? SDL_GAMEPAD_AXIS_LEFT_TRIGGER : SDL_GAMEPAD_AXIS_RIGHT_TRIGGER);
            int held = trigger_pressed(g, s);
            out->trigger[s] = held && t <= PORT_TRIGGER_AT ? 1.0f : (float)t / 32767.0f;
            out->triggerHeld[s] = held;
        }
    }
}

/* Physical local input only. Never read a replayed or remote fighter's pad. */
void PortInput_Spectator(float *axes) {
    const bool *keys;SDL_Gamepad *pad;SDL_Window *window;int i;
    for(i=0;i<7;i++)axes[i]=0;
    if(getenv("BT4_RENDER_TEST") || gPortOverlayOpen || gPortInputCapture ||
       gPortChatTyping || gPortTboTyping || sKeySwallow)return;
    window=GsDraw_Window();
    if(!window || !(SDL_GetWindowFlags(window)&SDL_WINDOW_INPUT_FOCUS))return;
    keys=SDL_GetKeyboardState(NULL);
    axes[0]=(float)keys[SDL_SCANCODE_D]-keys[SDL_SCANCODE_A];
    axes[1]=(float)keys[SDL_SCANCODE_W]-keys[SDL_SCANCODE_S];
    axes[2]=(float)keys[SDL_SCANCODE_E]-keys[SDL_SCANCODE_Q];
    axes[3]=(float)keys[SDL_SCANCODE_RIGHT]-keys[SDL_SCANCODE_LEFT];
    axes[4]=(float)keys[SDL_SCANCODE_UP]-keys[SDL_SCANCODE_DOWN];
    axes[5]=(float)(keys[SDL_SCANCODE_EQUALS]||keys[SDL_SCANCODE_KP_PLUS])-
                  (keys[SDL_SCANCODE_MINUS]||keys[SDL_SCANCODE_KP_MINUS]);
    axes[6]=keys[SDL_SCANCODE_LSHIFT]||keys[SDL_SCANCODE_RSHIFT];
    pthread_once(&sLoadOnce,load);pad=pad_of(0);
    if(pad && !sSwallow) {
        PortStickView sticks;PortInput_StickView(0,&sticks);
        axes[0]+=sticks.game[0][0];axes[1]-=sticks.game[0][1];
        axes[3]+=sticks.game[1][0];axes[4]-=sticks.game[1][1];
        axes[2]+=(float)SDL_GetGamepadButton(pad,SDL_GAMEPAD_BUTTON_RIGHT_SHOULDER)-SDL_GetGamepadButton(pad,SDL_GAMEPAD_BUTTON_LEFT_SHOULDER);
        axes[5]+=sticks.trigger[1]-sticks.trigger[0];
        axes[6]=axes[6] || SDL_GetGamepadButton(pad,SDL_GAMEPAD_BUTTON_LEFT_STICK);
    }
}

/* Vibration.
 *
 * The game drives the DualShock 2's two motors itself: every frame Pad_Update (src/sys/pad.c) ends with
 * Pad_SendActuator for each port, which calls sceVibSetActParam with two bytes: bit 0 = the small motor (on / off),
 * bits 1..7 = the large motor's power (0..127). What it sends is what the fight asked for in that frame
 * (BtlChar_UpdateVibration -> Pad_AddVibration: hits taken and given, clashes, charging; nothing in a replay, for a
 * CPU side, or with the game's own Options > Controller > Vibration off for that player), and zero otherwise:
 * a motor stops by the game sending zero. That call comes here (plat_stub.c).
 *
 * The large motor is SDL's low-frequency one (its power, of 127, becomes SDL's, of 65535), the small motor the
 * high-frequency one (all or nothing), each times the player's strength. The game runs 30 steps a second and
 * sends a new command with every one for as long as an effect lasts: the large motor's power swings between 50%
 * and 100% of what was asked, six times a second, and the small motor is on in every other step. That is passed on
 * as it comes; a command that only repeats the last one is not sent again until half its time is over.
 * Nothing is sent while the settings window is open or the game's window is not the one being used, with the
 * player's setting off, or in a frame that is only being re-run (online play's rollback). Every command is given
 * RUMBLE_MS to live, so a controller is never left humming by a game that stopped coming here; and the
 * controllers are stopped as the program ends.
 *
 * A command is sent on the game's frame, and some controllers keep the caller waiting for it (generic pads through
 * DirectInput, some Bluetooth links): 30 of them a second of 50 ms each and the game stands still. Each call is
 * timed: a controller that takes RUMBLE_SLOW_NS or more is sent at most one command per ten times its longest call
 * (each living long enough to reach the next), and one that takes RUMBLE_OFF_NS or more twice (once could be the
 * system's own pause) is not sent any more until another controller is this player's, with a notice and a line in
 * the log.
 *
 * Nothing here is seen by the game: two bytes are read, nothing is written and the result is the constant it
 * always was. A fight, a recording of one and both sides of an online match are the same with it on or off. Online,
 * both ports' commands are computed on both sides: only this side's (Port_NetMe) are felt, on player 1's
 * controller, which is the one that plays there.
 */
#define RUMBLE_MS 250
#define RUMBLE_SLOW_NS 4000000ull /* 4 ms */
#define RUMBLE_OFF_NS 50000000ull /* 50 ms */
static struct {
    SDL_Gamepad *pad;
    Uint16 low, high;
    Uint64 at;
    int lastLarge, lastSmall;
    Uint64 cost; /* the controller's longest call, ns (0: never slow) */
    int stalls;  /* its calls of RUMBLE_OFF_NS or more */
    int off;     /* the controller held the game up: nothing more is sent to it */
    int offTold; /* (the notice for it said, on the game's thread) */
} sRumble[4];

/* The commands are sent by a thread of their own. A Sony controller on a phone's Bluetooth took 9-13 ms for each
   (2026-11-02/03 logs, "fewer are sent"): on the game's thread that was a stall every few frames. The game's frame
   only leaves the newest command in its player's box; the thread sends it. sPadLock keeps a controller from being
   closed (pads_refresh) while the thread is sending to it. */
static SDL_Semaphore *sRumbleSem;
static SDL_SpinLock sRumbleBoxLock;
static struct { SDL_JoystickID id; Uint16 low, high; Uint32 ms; int pending; } sRumbleBox[4];
static int SDLCALL rumble_thread(void *unused) {
    (void)unused;
    for (;;) {
        int p;
        SDL_WaitSemaphore(sRumbleSem);
        for (p = 0; p < 4; p++) {
            SDL_JoystickID id;
            Uint16 low, high;
            Uint32 ms;
            int have;
            SDL_LockSpinlock(&sRumbleBoxLock);
            have = sRumbleBox[p].pending;
            id = sRumbleBox[p].id;
            low = sRumbleBox[p].low;
            high = sRumbleBox[p].high;
            ms = sRumbleBox[p].ms;
            sRumbleBox[p].pending = 0;
            SDL_UnlockSpinlock(&sRumbleBoxLock);
            if (!have) {
                continue;
            }
            SDL_LockMutex(sPadLock);
            {
                SDL_Gamepad *g = SDL_GetGamepadFromID(id);
                if (g != NULL) {
                    Uint64 took = SDL_GetTicksNS();
                    SDL_RumbleGamepad(g, low, high, ms);
                    took = SDL_GetTicksNS() - took;
                    if (took >= RUMBLE_OFF_NS && __atomic_add_fetch(&sRumble[p].stalls, 1, __ATOMIC_RELAXED) >= 2) {
                        fprintf(stderr, "rumble: player %d's controller (%s) took %llu ms for a vibration command: vibration is off for it\n",
                                p + 1, SDL_GetGamepadName(g) != NULL ? SDL_GetGamepadName(g) : "?", (unsigned long long)(took / 1000000));
                        __atomic_store_n(&sRumble[p].off, 1, __ATOMIC_RELAXED);
                    } else if (took >= RUMBLE_SLOW_NS && took > __atomic_load_n(&sRumble[p].cost, __ATOMIC_RELAXED)) {
                        if (__atomic_load_n(&sRumble[p].cost, __ATOMIC_RELAXED) == 0) {
                            fprintf(stderr, "rumble: player %d's controller (%s) took %.1f ms for a vibration command: fewer are sent "
                                            "(by the vibration's own thread: the game does not wait)\n",
                                    p + 1, SDL_GetGamepadName(g) != NULL ? SDL_GetGamepadName(g) : "?", (double)took / 1e6);
                        }
                        __atomic_store_n(&sRumble[p].cost, took, __ATOMIC_RELAXED);
                    }
                }
            }
            SDL_UnlockMutex(sPadLock);
        }
    }
    return 0;
}

/* A Sony controller (PS4, PS5) without a cable: every command becomes output reports over Bluetooth (one per motor
   on Android, each carrying the light bar too, and one more when its time runs out). Players' DualShock 4s switched
   themselves off in matches while the phone still listed them as connected, a known way such links fail under many
   reports; so these get one command per RUMBLE_SONY_MS at most, with the strength in four steps (the game's 50-100%
   swing six times a second no longer makes a new command each time). */
#define RUMBLE_SONY_MS 200
static int rumble_sony_wireless(SDL_Gamepad *g) {
    SDL_JoystickConnectionState c = SDL_GetGamepadConnectionState(g);
    return SDL_GetGamepadVendor(g) == 0x054C && c != SDL_JOYSTICK_CONNECTION_WIRED;
}

static void rumble_send(int player, SDL_Gamepad *g, Uint16 low, Uint16 high, int why) {
    Uint64 now = SDL_GetTicks(), gap;
    int ms = RUMBLE_MS;

    if (sRumble[player].pad != g && sRumble[player].pad != NULL && (sRumble[player].low | sRumble[player].high) != 0) {
        int k; /* another controller became this player's: the old one, if it is still there, is stopped */
        for (k = 0; k < MAX_PADS; k++) {
            if (sOpen[k].pad == sRumble[player].pad) {
                SDL_RumbleGamepad(sOpen[k].pad, 0, 0, 0);
            }
        }
        sRumble[player].low = sRumble[player].high = 0;
    }
    if (sRumble[player].pad != g) {
        sRumble[player].cost = 0;
        sRumble[player].stalls = 0;
        sRumble[player].off = 0;
    }
    sRumble[player].pad = g;
    if (__atomic_load_n(&sRumble[player].off, __ATOMIC_RELAXED)) {
        if (!sRumble[player].offTold) {
            extern void Port_UiNotice(const char *text);
            sRumble[player].offTold = 1;
            Port_UiNotice("Vibration turned off: the controller held the game up");
        }
        return;
    }
    if (g != NULL && rumble_sony_wireless(g)) {
        low = (Uint16)(low >> 14 << 14 | (low >> 14 ? 0x3FFF : 0)); /* (four steps: 0, 1/4, 1/2, 3/4, full) */
        if ((low | high) != 0 && (sRumble[player].low | sRumble[player].high) != 0 && now - sRumble[player].at < RUMBLE_SONY_MS) {
            return;
        }
        ms = RUMBLE_SONY_MS + RUMBLE_MS;
    }
    if (sRumble[player].cost >= RUMBLE_SLOW_NS) { /* a slow controller: one command per ten times its longest call */
        gap = sRumble[player].cost * 10 / 1000000;
        if (gap < RUMBLE_MS / 2) {
            gap = RUMBLE_MS / 2;
        }
        if (now - sRumble[player].at < gap) {
            return;
        }
        ms = (int)gap + RUMBLE_MS;
    }
    if (low == sRumble[player].low && high == sRumble[player].high && ((low | high) == 0 || now - sRumble[player].at < (Uint64)ms / 2)) {
        return; /* (the same again: only said again before it would run out) */
    }
    if (getenv("BT3_RUMBLE_LOG") != NULL) {
        extern unsigned gPortVBlanks;
        static const char *const whys[] = {"", " (the settings window is open)", " (the window is not in use)", " (vibration is off)"};
        fprintf(stderr, "rumble: vblank %u, player %d: small %d, large %d/127 -> %s(low %u, high %u, %d ms)%s\n", gPortVBlanks, player + 1,
                sRumble[player].lastSmall, sRumble[player].lastLarge, g != NULL ? "SDL_RumbleGamepad" : "no controller", low, high,
                (low | high) != 0 ? ms : 0, whys[why]);
    }
    if (g != NULL) {
        static SDL_Thread *thread;
        if (thread == NULL && sRumbleSem == NULL) {
            sRumbleSem = SDL_CreateSemaphore(0);
            thread = sRumbleSem != NULL && sPadLock != NULL ? SDL_CreateThread(rumble_thread, "bt3-rumble", NULL) : NULL;
            if (thread != NULL) {
                SDL_DetachThread(thread);
            }
        }
        if (thread != NULL) {
            SDL_LockSpinlock(&sRumbleBoxLock);
            sRumbleBox[player].id = SDL_GetGamepadID(g);
            sRumbleBox[player].low = low;
            sRumbleBox[player].high = high;
            sRumbleBox[player].ms = (low | high) != 0 ? (Uint32)ms : 0;
            sRumbleBox[player].pending = 1;
            SDL_UnlockSpinlock(&sRumbleBoxLock);
            SDL_SignalSemaphore(sRumbleSem);
        } else {
            SDL_RumbleGamepad(g, low, high, (low | high) != 0 ? ms : 0); /* (no thread: as before, on this one) */
        }
    }
    sRumble[player].low = low;
    sRumble[player].high = high;
    sRumble[player].at = now;
}

static void rumble_stop(void) {
    int k;
    for (k = 0; k < MAX_PADS; k++) {
        if (sOpen[k].pad != NULL) {
            SDL_RumbleGamepad(sOpen[k].pad, 0, 0, 0);
        }
    }
}

/* The game's motor command for a port: `small` 0 / 1, `large` 0..127. Once per port and frame. */
void Port_PadVibrate(int socket, int small, int large) {
    extern int Port_NetActive(void), Port_NetMe(void);
    extern int gPortResim;
    static int atExit;
    SDL_Window *w;
    int player = socket, why = 0;
    unsigned low, high;

    if (getenv("BT4_RENDER_TEST") != NULL || !sInit || gPortResim || socket < 0 || socket > 1) {
        return;
    }
    if (Port_NetActive()) {
        extern int Port_NetSpectating(void);
        if (socket != Port_NetMe() || Port_NetSpectating()) { /* (a spectator's controller plays nobody) */
            return;
        }
        player = 0;
    }
    if(player>3)return;
    if (!atExit) {
        atExit = 1;
        atexit(rumble_stop);
    }
    sRumble[player].lastLarge = large;
    sRumble[player].lastSmall = small;
    low = (unsigned)large * 65535u / 127u * (unsigned)sVib[player][1] / 100u;
    high = small ? 65535u * (unsigned)sVib[player][1] / 100u : 0;
    w = GsDraw_Window();
    if (gPortOverlayOpen || gPortInputCapture) {
        why = 1;
    } else if (w != NULL && !(SDL_GetWindowFlags(w) & SDL_WINDOW_INPUT_FOCUS) && getenv("BT3_RUMBLE_LOG") == NULL) {
        why = 2; /* (the test's window, which nobody sees, never is) */
    } else if (!sVib[player][0]) {
        why = 3;
    }
    if (why != 0) {
        low = high = 0;
    }
    rumble_send(player, pad_of(player), (Uint16)low, (Uint16)high, why);
}

/* 1 with BT3_RUMBLE_TEST set: the game's rule "no vibration in a replay" is lifted (src/battle/btl_char_get.c). */
int Port_RumbleTest(void) {
    static int on = -1;
    if (on < 0) {
        on = getenv("BT3_RUMBLE_TEST") != NULL;
    }
    return on;
}

/* The settings window's "Test": half a second of both motors at the player's strength (the one thing that is felt
   while that window is open). */
void PortInput_VibrationTest(int player) {
    SDL_Gamepad *g = pad_of(player);
    Uint16 s = (Uint16)(65535u * (unsigned)sVib[player][1] / 100u);

    if (getenv("BT3_RUMBLE_LOG") != NULL) {
        fprintf(stderr, "rumble: test, player %d -> %s(low %u, high %u, 500 ms)\n", player + 1, g != NULL ? "SDL_RumbleGamepad" : "no controller", s, s);
    }
    if (g != NULL) {
        SDL_RumbleGamepad(g, s, s, 500);
    }
}

/* The controllers' and the keyboard's state as it is at this moment (plat_stub.c, "Low input lag": the pads are
   read long after the window's events were last taken). The events themselves stay queued for the window. */
void PortInput_Fresh(void) {
    if (Gs_RenderThreaded() && !Gs_OnRenderThread()) {
        return; /* (the window is the render thread's: it takes the events, every millisecond it waits: PortInput_Pump) */
    }
    SDL_PumpEvents();
    const bool *keys = SDL_GetKeyboardState(NULL);
    window_key(keys, SDL_SCANCODE_RETURN);
    window_key(keys, SDL_SCANCODE_KP_ENTER);
}

/* The pads without this renderer (Budokai Tenkaichi 4 drawn by another one: port/bt4/host/bt4_main.cpp). */
int gPortPadAlways;
/* The render thread (BT3_GS_THREAD): the window's events, taken while it waits for work or for a picture's time.
   The controllers' and the keys' state the game's thread reads is then never more than a millisecond old. */
void PortInput_Pump(void) {
    SDL_PumpEvents();
}

/* BT3_LAG_LOG (plat_stub.c, Port_LagMark): how old a press is when the game first reads it. An event watch notes
   when each button or key press arrived (the event's own time: the system's or SDL's reading of the controller);
   the read that first has a new press logs "lag P <time> <frame> <microseconds since the press arrived>". */
static uint64_t sPressNs; /* the latest press's arrival, SDL_GetTicksNS's clock */
static bool SDLCALL press_watch(void *unused, SDL_Event *ev) {
    (void)unused;
    if (ev->type == SDL_EVENT_GAMEPAD_BUTTON_DOWN || (ev->type == SDL_EVENT_KEY_DOWN && !ev->key.repeat)) {
        __atomic_store_n(&sPressNs, ev->common.timestamp, __ATOMIC_RELEASE);
    }
    return true;
}
static void press_age(int socket, unsigned btn) {
    static unsigned prev[4];
    static int on = -1;
    if (on < 0) {
        on = getenv("BT3_LAG_LOG") != NULL;
        if (on) {
            SDL_AddEventWatch(press_watch, NULL);
        }
    }
    if (on && (btn & ~prev[socket]) != 0) {
        /* (each press counted once: a direction from a stick is a new bit without a press of its own, and was given
           the age of the last button press, seconds old) */
        static uint64_t used;
        uint64_t at = __atomic_load_n(&sPressNs, __ATOMIC_ACQUIRE), now = SDL_GetTicksNS();
        extern void Port_LagNote(int what, unsigned long long value);
        if (at != 0 && at != used && now >= at && now - at < 1000000000ull) {
            used = at;
            Port_LagNote('P', (unsigned long long)((now - at) / 1000ull));
        }
    }
    prev[socket] = btn;
}

int Port_PadRead(int socket, unsigned char *data) {
    unsigned btn = 0;
    unsigned char rx = 0x80, ry = 0x80, lx = 0x80, ly = 0x80;
    SDL_Gamepad *g;
    int a;

    if (getenv("BT4_RENDER_TEST") != NULL || (!GsGpu_Enabled() && !gPortPadAlways) || socket < 0 || socket > 1) {
        return 0;
    }
    pthread_once(&sLoadOnce, load);
    pads_refresh();
    checkin_test();
    if (sSwallow) { /* the buttons that opened or closed the settings window are not the game's (START would pause) */
        int k, b, held = 0;
        if (sSwallowUntil != 0 && SDL_GetTicks() >= sSwallowUntil) {
            sSwallow = 0;
            sSwallowUntil = 0;
        } else {
            for (k = 0; k < MAX_PADS && sSwallow == 2; k++) { /* (2: whichever button it was) */
                for (b = 0; sOpen[k].pad != NULL && b < SDL_GAMEPAD_BUTTON_COUNT; b++) {
                    if (SDL_GetGamepadButton(sOpen[k].pad, (SDL_GamepadButton)b)) {
                        held = 2;
                    }
                }
            }
            for (k = 0; k < MAX_PADS; k++) {
                if (sOpen[k].pad != NULL &&
                    (SDL_GetGamepadButton(sOpen[k].pad, SDL_GAMEPAD_BUTTON_START) || SDL_GetGamepadButton(sOpen[k].pad, SDL_GAMEPAD_BUTTON_BACK) ||
                     (sOverlayPad >= 0 && sOverlayPad < SDL_GAMEPAD_BUTTON_COUNT && SDL_GetGamepadButton(sOpen[k].pad, (SDL_GamepadButton)sOverlayPad)))) {
                    held = held != 0 ? held : 1;
                }
            }
            sSwallow = held;
            if (!held) sSwallowUntil = 0;
        }
    }
    /* (the settings window is worked with the controller too while it is open: nothing of it for the game) */
    g = gPortInputCapture || gPortOverlayOpen || sSwallow ? NULL : pad_of(socket);
    if (g != NULL) {
        for (a = 0; a < PORT_PAD_BUTTONS; a++) {
            int src = sPadBtn[socket][a];
            if (src == PORT_PAD_LT ? trigger_pressed(g, 0) :
                src == PORT_PAD_RT ? trigger_pressed(g, 1) :
                src >= 0 && SDL_GetGamepadButton(g, (SDL_GamepadButton)src)) {
                btn |= kActions[a].bit;
            }
        }
        stick_bytes(sDeadzone[socket][0], SDL_GetGamepadAxis(g, SDL_GAMEPAD_AXIS_LEFTX), SDL_GetGamepadAxis(g, SDL_GAMEPAD_AXIS_LEFTY), &lx, &ly);
        stick_bytes(sDeadzone[socket][1], SDL_GetGamepadAxis(g, SDL_GAMEPAD_AXIS_RIGHTX), SDL_GetGamepadAxis(g, SDL_GAMEPAD_AXIS_RIGHTY), &rx, &ry);
    }
    /* Smart Player-1 active-controller latch: ONLY when P1's assigned slot is missing or a dummy Consumer Control
       endpoint (quality < 50), NEVER in Touch-P1+Pad-P2 mode, NEVER when P1 explicitly chose Touch-only (-1),
       and NEVER stealing any slot owned by P2..P4! */
    if (socket == 0 && !sSeatsActive && !sSecondController && sPadSlot[0] >= 0 &&
        (g == NULL || pad_quality_score(g) < 50) &&
        !gPortInputCapture && !gPortOverlayOpen && !sSwallow &&
        btn == 0 && lx == 0x80 && ly == 0x80 && rx == 0x80 && ry == 0x80 && sIdCount > 1) {
        int slot, k, p;
        for (slot = 0; slot < sIdCount; slot++) {
            SDL_Gamepad *alt = NULL;
            int ownedByOther = 0;
            if (slot == sPadSlot[0]) continue;
            for (p = 1; p < 4; p++) {
                if (sPadSlot[p] == slot) { ownedByOther = 1; break; }
            }
            if (ownedByOther) continue;
            for (k = 0; k < MAX_PADS; k++) {
                if (sOpen[k].pad != NULL && sOpen[k].id == sIds[slot]) { alt = sOpen[k].pad; break; }
            }
            if (alt == NULL) continue;
            unsigned altBtn = 0;
            unsigned char alx = 0x80, aly = 0x80, arx = 0x80, ary = 0x80;
            for (a = 0; a < PORT_PAD_BUTTONS; a++) {
                int src = sPadBtn[0][a];
                if (src == PORT_PAD_LT ? trigger_pressed(alt, 0) :
                    src == PORT_PAD_RT ? trigger_pressed(alt, 1) :
                    src >= 0 && SDL_GetGamepadButton(alt, (SDL_GamepadButton)src)) {
                    altBtn |= kActions[a].bit;
                }
            }
            stick_bytes(sDeadzone[0][0], SDL_GetGamepadAxis(alt, SDL_GAMEPAD_AXIS_LEFTX), SDL_GetGamepadAxis(alt, SDL_GAMEPAD_AXIS_LEFTY), &alx, &aly);
            stick_bytes(sDeadzone[0][1], SDL_GetGamepadAxis(alt, SDL_GAMEPAD_AXIS_RIGHTX), SDL_GetGamepadAxis(alt, SDL_GAMEPAD_AXIS_RIGHTY), &arx, &ary);
            if (altBtn != 0 || abs((int)alx - 0x80) > 48 || abs((int)aly - 0x80) > 48) {
                sPadSlot[0] = slot;
                sSlotId[0] = sIds[slot];
                btn = altBtn; lx = alx; ly = aly; rx = arx; ry = ary;
                g = alt;
                fprintf(stderr, "bt4: player 1 switched to active controller slot %d: %s\n",
                        slot, SDL_GetGamepadName(alt) ? SDL_GetGamepadName(alt) : "?");
                break;
            }
        }
    }
    if (sKeySwallow) {
        if (sKeySwallowUntil != 0 && SDL_GetTicks() >= sKeySwallowUntil) {
            sKeySwallow = 0;
            sKeySwallowUntil = 0;
        } else {
            const bool *ks = SDL_GetKeyboardState(NULL);
            int p, held = 0;
            for (p = 0; p < 4; p++) {
                for (a = 0; a < PORT_ACTIONS; a++) {
                    held = held || (sKeys[p][a] > 0 && sKeys[p][a] < SDL_SCANCODE_COUNT && ks[sKeys[p][a]]);
                }
            }
            sKeySwallow = held;
            if (!held) sKeySwallowUntil = 0;
        }
    }
    /* the settings window takes the keyboard while it is open, and the online chat while a line is typed (the
       controller still plays then) */
    if (!gPortOverlayOpen && !gPortChatTyping && !sKeySwallow) {
        const bool *ks = SDL_GetKeyboardState(NULL);
        int keyProfile=sSeatsActive?sSeats.device[socket]<0&&sSeats.device[socket]>=-4?-sSeats.device[socket]-1:-1:socket;
        static const int noKeys[PORT_ACTIONS]={0};
        const int *k = keyProfile>=0?sKeys[keyProfile]:noKeys;
        for (a = 0; a < PORT_PAD_BUTTONS; a++) {
            if (k[a] > 0 && k[a] < SDL_SCANCODE_COUNT && !window_key(ks, k[a]) && ks[k[a]] && !(gPortTboTyping && typing_key(k[a]))) {
                btn |= kActions[a].bit;
            }
        }
#define HELD(n) (k[n] > 0 && k[n] < SDL_SCANCODE_COUNT && !window_key(ks, k[n]) && ks[k[n]] && !(gPortTboTyping && typing_key(k[n])))
        if (HELD(16)) { ly = 0x00; }
        if (HELD(17)) { ly = 0xFF; }
        if (HELD(18)) { lx = 0x00; }
        if (HELD(19)) { lx = 0xFF; }
        if (HELD(20)) { ry = 0x00; }
        if (HELD(21)) { ry = 0xFF; }
        if (HELD(22)) { rx = 0x00; }
        if (HELD(23)) { rx = 0xFF; }
#undef HELD
    }
    btn |= script_buttons(socket);
    if (socket == touch_socket()) {
        unsigned touch = sTouchButtons | __atomic_exchange_n(&sTouchTapped, 0u, __ATOMIC_ACQ_REL); /* (taken even when unused) */
        if (!gPortInputCapture) {
            btn |= sTouchSwallow ? (touch & ~0x0009u) : touch;
            if (sTouchStick[0] != 0x80 || sTouchStick[1] != 0x80) {
                lx = sTouchStick[0];
                ly = sTouchStick[1];
            }
            if (sTouchStick[2] != 0x80 || sTouchStick[3] != 0x80) {
                rx = sTouchStick[2];
                ry = sTouchStick[3];
            }
        }
    }
    SDL_LockSpinlock(&sQuickPressLock);
    if (!gPortOverlayOpen && !gPortChatTyping && !sKeySwallow) btn |= sQuickPress[socket];
    sQuickPress[socket] = 0;
    SDL_UnlockSpinlock(&sQuickPressLock);
    if (sChecking) btn &= ~(B_START | B_SELECT);
    if (socket == 0 && getenv("BT3_STICK_TEST") != NULL) { /* the numbers, once: what was read, what was passed, what the game has */
        static const char *const dirs[5] = {"-", "up", "down", "left", "right"};
        static unsigned char gNativePad[0x150]; /* (BT3's pad copy, include/sys/pad.h, is not in this build: zeros) */
        static int reads;
        if (++reads == 40 && g != NULL) {
            PortStickView v;
            int s;
            PortInput_StickView(0, &v);
            for (s = 0; s < 2; s++) {
                fprintf(stderr, "sticks: %s: raw %6d %6d (%+.3f %+.3f), deadzone %d -> bytes %3u %3u -> game %+.4f %+.4f, direction %s\n",
                        s == 0 ? "left " : "right", SDL_GetGamepadAxis(g, s == 0 ? SDL_GAMEPAD_AXIS_LEFTX : SDL_GAMEPAD_AXIS_RIGHTX),
                        SDL_GetGamepadAxis(g, s == 0 ? SDL_GAMEPAD_AXIS_LEFTY : SDL_GAMEPAD_AXIS_RIGHTY), v.raw[s][0], v.raw[s][1],
                        sDeadzone[0][s], v.bytes[s][0], v.bytes[s][1], v.game[s][0], v.game[s][1], dirs[v.dir[s]]);
            }
        } else if (reads == 44) {
            float f[4];
            unsigned held;
            memcpy(f, gNativePad + 0x130, sizeof(f));
            memcpy(&held, gNativePad + 0x148, sizeof(held));
            fprintf(stderr, "sticks: the game's pad 1 has left %+.4f %+.4f, right %+.4f %+.4f, held %08X\n", f[0], f[1], f[2], f[3], held);
        }
    }
    clash_stick(socket, &btn, lx, ly);
    clash_square(socket, &btn, &lx, &ly);
    press_age(socket, btn);
    /* Filter captured local input before it is sent or recorded. Applying this
       to gPad inside the simulation would make network peers disagree. */
    if(socket==0 && PortSpectator_ConsumesInput()) {
        btn=PortSpectator_FilterButtons(btn);rx=ry=lx=ly=0x80;
    }
    {   /* A stick held still is read with a tremor (a finger on the touch stick moves a pixel or two, a controller's
           stick a step): a value is kept until it moves by 4 of 255 (1.5%), or reaches the centre or an edge. Online
           every tiny change was a new input the other players' copies had not guessed, so they went back and ran
           those frames again (a 2026-11-02 log: 311 rollbacks in 2 minutes). The same in every mode. */
        static unsigned char kept[4][4] = {{0x80, 0x80, 0x80, 0x80}, {0x80, 0x80, 0x80, 0x80}, {0x80, 0x80, 0x80, 0x80}, {0x80, 0x80, 0x80, 0x80}};
        unsigned char *v[4] = {&rx, &ry, &lx, &ly};
        int k;
        for (k = 0; k < 4; k++) {
            int d = (int)*v[k] - (int)kept[socket][k];
            if (*v[k] == 0x80 || *v[k] == 0x00 || *v[k] == 0xFF || d >= 4 || d <= -4) {
                kept[socket][k] = *v[k];
            } else {
                *v[k] = kept[socket][k];
            }
        }
    }
    memset(data, 0, 18);
    data[0] = (unsigned char)(~btn & 0xFF);       /* active low */
    data[1] = (unsigned char)(~(btn >> 8) & 0xFF);
    data[2] = rx; data[3] = ry; data[4] = lx; data[5] = ly;
    {
        extern int PortMods_InBattle(void);
        if (sTargetStick[socket] && PortMods_InBattle() && !PortSpectator_ConsumesInput()) {
            float axes[2]; int dir;
            unsigned char b[2]={rx,ry};
            game_stick(b,axes,&dir);
            /* Byte 17 is otherwise unused by this port. It travels with the
               original pad report, including rollback input history. */
            data[17]=(unsigned char)(0x80 | (dir && !sTargetLatch[socket] ? dir : 0));
            sTargetLatch[socket]=dir!=0;
            data[2]=data[3]=0x80;
        } else sTargetLatch[socket]=0;
    }
    return 18;
}

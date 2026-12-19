#include "common.h"
#include "menu/menu_e.h"
#include "sys/pad.h"
#include "sys/save.h"
#include <stdio.h>

#ifdef PORT
extern void *memset(void *dst, s32 c, u32 n);
/*
 * PC only: "Tenkaichi Budokai Online", the main menu's item 11 (menu_a.c). The port's screen mode (port_screen.c)
 * runs this screen. Its own look for online play, after the mockups of online_design: every picture, piece,
 * letter and button is its own (tbo/ui/*.png, drawn by the renderer at full resolution; see "the pictures" below).
 *
 * The hub lists nine modes. What runs today is what the netcode of port/src/gs/net.c and net_lobby.c can do (the same
 * as the Dragon Net Battle window, without the window):
 *   Quick Match   a stranger from the matchmaking service's queue; the search shows a Dragon Radar; square: "Train
 *                 While Waiting" leaves for the Ultimate Training menu with the search still on (net.c polls it each
 *                 blank and starts the match from wherever the game is when the rival comes);
 *   Lobby         a lobby of up to eight (net_lobby.c): Open Lobby gets a code for the others, Host by Address opens
 *                 it on this PC's port (setting net_port) instead. Playing a friend is a lobby of two: its page has
 *                 the rules, rematches, spectators' places and tournaments (0.1.39: lobbies replaced the rooms of two);
 *   Join          a pad keypad (the PC keyboard types too) for a lobby's code; its second row, By Address, joins a
 *                 lobby by its owner's address and port (Join by Address, without the matchmaking service). A
 *                 spectator is a lobby's member in a spectator's place: there is no Watch of its own;
 *   Profile       the name the others see.
 * Everything the Dragon Net Battle window does is here; the window itself is only in F1 > Online > Advanced.
 * Ranked Match, Friends, Tournament, Replays and Leaderboard need the matchmaking service to do more (player ids,
 * ratings): they are listed, marked SOON, and say what they will be.
 * Once both players are there the session is the game's own versus mode (character select, the fight, results).
 */

/* The PC keyboard (port/src/gs/gs_input.c): on a keypad it types (a character at a time: 8 backspace, 13 enter,
   27 escape (back), 0 none) and the arrow keys and the controller move on it. On the other screens it is the pad,
   and Esc asks to close the game, as everywhere. */
extern void PortTbo_TextMode(int on);
extern int PortTbo_TextRead(void);
extern void PortTbo_Copy(const char *text); /* onto the clipboard ("Copy Code") */
extern void PortTbo_Paste(void);            /* the clipboard's code, typed (Join's PASTE) */
extern void PortTbo_PasteText(void);        /* the clipboard's plain characters, typed (Join by Address's PASTE) */

/* The game's windows of every menu (battle/view_a_b.c, view_a_c.c), made from the Duel menu's data as
   DuelMenu_Init makes them: the heading's window (IconWin: the cloud swirls in the corners and the line under the
   heading) and the message window (MsgWin: the teal box with the meander corners). */
extern void MsgWin_SetText(void *text); /* (the rest: menu/menu_a.h) */
extern void IconWin_PortHideWords(void);
extern void MsgWin_PortDrawString(u16 *str); /* (battle/view_a_b.c) the box with a line of ours, in the game's font */
extern s32 MsgWin_PortLineRoom(s32 right);
extern void MsgWin_PortSameTop(void);
extern s32 Font_GetWidth(u16 *str); /* (battle/col_c.c) a line's width in the game's font */
#define Port_TextMode PortTbo_TextMode
#define Port_TextRead PortTbo_TextRead
static void Port_EscQuit(s32 on) {
    (void)on;
}
static s32 Port_EscTake(void) {
    return 0;
}

/* The fighters' names (Train While Waiting's choice), by character id. */
static const char *const sTbNames[] = {
    "Goku (Early)",
    "Goku (Med)",
    "Goku (Med) Super Saiyan",
    "Goku (End)",
    "Goku (End) Super Saiyan",
    "Goku (End) Super Saiyan 2",
    "Goku (End) Super Saiyan 3",
    "Goku (GT)",
    "Goku (GT) Super Saiyan",
    "Goku (GT) Super Saiyan 3",
    "Goku (GT) Super Saiyan 4",
    "Kid Goku",
    "Great Ape",
    "Kid Gohan",
    "Teen Gohan",
    "Teen Gohan Super Saiyan",
    "Teen Gohan Super Saiyan 2",
    "Gohan",
    "Gohan Super Saiyan",
    "Gohan Super Saiyan 2",
    "Great Saiyaman",
    "Ultimate Gohan",
    "Piccolo (Early)",
    "Piccolo (End)",
    "Nail",
    "Krillin",
    "Yamcha",
    "Tien",
    "Chiaotzu",
    "Vegeta (Scouter)",
    "Vegeta (Scouter) Great Ape",
    "Vegeta",
    "Vegeta Super Saiyan",
    "Super Vegeta",
    "Vegeta (2nd Form)",
    "Vegeta (2nd Form) Super Saiyan",
    "Vegeta (2nd Form) Super Saiyan 2",
    "Majin Vegeta",
    "Vegeta (2nd Form) Super Saiyan 4",
    "Trunks (Sword)",
    "Trunks (Sword) Super Saiyan",
    "Trunks",
    "Trunks Super Saiyan",
    "Super Trunks",
    "Kid Trunks",
    "Kid Trunks Super Saiyan",
    "Goten",
    "Goten Super Saiyan",
    "Gotenks",
    "Gotenks Super Saiyan",
    "Gotenks Super Saiyan 3",
    "Vegito",
    "Super Vegito",
    "Super Gogeta",
    "Gogeta Super Saiyan 4",
    "Mr Satan",
    "Videl",
    "Great Saiyaman 2",
    "Supreme Kai",
    "Kibito Kai",
    "Yajirobe",
    "Paikuhan",
    "Tapion",
    "Pan",
    "Uub",
    "Majuub",
    "Master Roshi",
    "Master Roshi Full Power",
    "Grandpa Gohan",
    "Namu",
    "Hatchan",
    "King Vegeta",
    "King Vegeta Great Ape",
    "Bardock",
    "Bardock Great Ape",
    "Celipa",
    "Celipa Great Ape",
    "Raditz",
    "Raditz Great Ape",
    "Saibamen",
    "Nappa",
    "Nappa Great Ape",
    "Zarbon",
    "Zarbon Transformed",
    "Dodoria",
    "Cui",
    "Ginyu",
    "Recoome",
    "Burter",
    "Jeice",
    "Guldo",
    "Frieza 1st Form",
    "Frieza 2nd Form",
    "Frieza 3rd Form",
    "Frieza Final Form",
    "Frieza 100% Power",
    "Mecha Frieza",
    "King Cold",
    "Appule",
    "Frieza Soldier",
    "Android 16",
    "Android 17",
    "Android 18",
    "Android 19",
    "Android 2",
    "Cell 1st Form",
    "Cell 2nd Form",
    "Perfect Cell",
    "Super Perfect Cell",
    "Cell Jr",
    "Babidi",
    "Dabura",
    "Majin Buu",
    "Evil Buu",
    "Super Buu",
    "Super Buu Gotenks Absorbed",
    "Super Buu Gohan Absorbed",
    "Kid Buu",
    "Garlic Jr",
    "Super Garlic Jr",
    "Wheelo",
    "Turles",
    "Turles Great Ape",
    "Slug",
    "Slug Giant",
    "Sauza",
    "Cooler",
    "Cooler Final Form",
    "Metal Cooler",
    "Android 13",
    "Android 13 Fusion",
    "Broly",
    "Broly Super Saiyan",
    "Broly Legendary Super Saiyan",
    "Zangya",
    "Bojack",
    "Bojack 100% Power",
    "Janemba",
    "Super Janemba",
    "Hildegarn",
    "Baby Vegeta",
    "Super Baby 1",
    "Super Baby 2",
    "Super Baby Great Ape",
    "Super 17",
    "Nuova Shenron",
    "Shin Shenron",
    "Omega Shenron",
    "Taopaipai",
    "Cyborg Tao",
    "General Blue",
    "Akuman",
    "Pilaf Machine",
    "Pilaf Machine Fusion",
    "Tambourine",
    "Demon King Piccolo",
    "Arale",
    "Chichi",
    "Spopovich",
    "Future Gohan",
    "Future Gohan Super Saiyan",
};
#include "menu/tbo_art.h"
#include "menu/tbo_sizes.h"
#include "menu/port_screen.h"

extern void Job_Run(void);
extern void Gfx_BeginFrame(void);
extern void Gfx_EndFrame(s32 arg);
extern void Dma_Flush(void);
extern void Dma_ResetBuffers(void);
extern void File_Stub264D90(void);
extern void ColorFade_StartIn(s32 r, s32 g, s32 b, s32 frames);
extern void ColorFade_StartOut(s32 r, s32 g, s32 b, s32 frames);
extern void ColorFade_Update(void);
extern void ColorFade_Draw(void);
extern s32 ColorFade_IsInDone(void);
extern s32 ColorFade_IsOutDone(void);
extern s32 sceGsSyncPath(s32 mode, u16 timeout);

/* port/src/gs/net.c, state.c, plat_settings.c */
extern void Port_NetOptions(int rollback, int delay);
extern void Port_NetRulesSet(int type, int dp, int time);
extern const char *Port_NetNameGet(void);
extern void Port_NetNameSave(const char *name);
extern int Port_LobbyStartCode(int host, const char *code);
extern const char *Port_NetLanAddress(void);                        /* this PC's address on its own network, "" not known */
extern void Port_SettingText(const char *name, const char *def, char *out, int size);
extern void Port_SettingTextSave(const char *name, const char *value);
extern int Port_LobbyPoll(void);
extern void Port_LobbyCancel(void);
extern void Port_LobbyLaunch(void);
extern int Port_NetSessionsEnded(void); /* gs/net.c */
extern const char *Port_LobbyCode(void);
extern const char *Port_LobbyError(void);
extern const char *Port_OnlineBlocked(void); /* (gs/net.c) the line that says why, while an update is under way; NULL: online is on */
extern int Port_LobbyOther(void);
extern void Port_LobbyBackground(int on);
extern int Port_LobbyInBackground(void);
extern int Port_RollCan(void);
extern void Port_LobbyHelloAsk(void);              /* asks the matchmaking service whether this release is new enough */
extern int Port_LobbyRelease(int *min, int *latest); /* this release's number; the oldest let in (0: not known) */
extern int Port_LobbyStartQuick(int queue);   /* a quick match: 0 one on one, 1 teams (the service's queues S, T) */
extern void Port_LobbyQueuesAsk(void);        /* asks how many wait in each queue */
extern void Port_LobbyQuickArea(const char *area); /* what the next quick match looks for: "auto", "any" or a region */
extern int Port_LobbyWiden(void);             /* a quick match that waits (Auto): seconds after which it looks everywhere, 0 not said */
extern const char *Port_LobbyRivalRegion(void); /* the rival's region's name, "" not known */
extern int Port_LobbyQueueWaiting(int queue); /* ... as last heard, -1 if not known */
extern void Port_NetSpeedSet(int percent);
extern int Port_NetSpeedStandard(void);
extern void Port_NetNameSet(const char *name);
extern void Battle_ClearWork(void);
extern void BattleSetup_SetRule(s32 screenMode, s32 mode, s32 bgm, s32 timeLimit, s32 announcer, s32 stage, s32 unk10);
extern void BattleSetup_SetSide(s32 sideNo, s32 control, s32 pad, s32 memberCount, s32 unk1FC, s32 unk200, s32 lead, void *unk);
extern void BattleSetup_SetMember(s32 sideNo, s32 idx, s32 chara, s32 costume, s32 variant, s32 cpuLevel, f32 health, void *items);
extern void BattleSetup_Finish(void);
extern int Port_DataFingerprint(unsigned long long *out); /* plat_fprint.c: 1 known, 0 being worked out, -1 not done */
extern int Port_DataFingerprintNeed(void);               /* the same, and started if this run had not */
extern void GsDraw_ScreenScaleCap(int cap4);             /* port/src/gs/gs_draw.c: the online screens' resolution cap */
extern void GsDraw_ScreenScaleFloor(int floor4);         /* and their floor */
extern int Port_DataFingerprintOriginal(void);           /* 1 the data the game computes with is the original disc's */
extern const char *Port_DataFingerprintText(void);
extern int Port_Setting(const char *name, int def);
extern void Port_SettingSave(const char *name, int value);
extern void Port_SettingsWrite(void);
#include "../../port/src/gs/net_lobby.h" /* the lobby (Port_LobbyView, Port_LobbyDo ...): plain C, its view has no pointers */
#include "../../port/src/gs/tag_link.h" /* the quick 2 vs 2 (TagQuick_*) */
#include "../../port/src/gs/net_dragon.h" /* Dragon Net: against whom (DrNet_Mode), Ranked (DrRanked_*), players online */
#include "../../port/src/gs/net_bt3.h" /* community profile and world leaderboard, serviced off-thread */

/* the screens */
#define TB_HUB 0
#define TB_CREATE 1 /* New Lobby: Open Lobby (with a code) or Host by Address (on this PC's port) */
#define TB_JOIN 2
#define TB_WAIT 3
#define TB_PROFILE 4
#define TB_NAME 5
#define TB_QUICK 6
#define TB_SPAR 7 /* Train While Waiting: the fighters of the sparring fight */
#define TB_BLOCK 8 /* "No Quick Match": this game's data is not the disc's (quick match only) */
#define TB_LOBBY 9 /* a lobby of up to eight (port/src/gs/net_lobby.c): its places, its rules, its talk */
#define TB_BRACKET 10 /* a lobby's tournament: its bracket */
#define TB_ADDR 11 /* Join by Address: a lobby owner's address and port, typed on a keypad, then Join */
#define TB_RANKED 12 /* Ranked (Dragon Net only): the profile, the battle, search, the ranking, update */
#define TB_RKWAIT 13 /* Ranked: searching for a rival, then the room the service pairs the two in */
#define TB_BOARD 14  /* Ranked: the best fighters */
#define TB_Q22 15  /* 2 vs 2: the quick search's settings (tag_link.c TagQuick_*) */
#define TB_Q22L 16 /* 2 vs 2: the line (four places, two teams) until the room is found */
#define TB_CROSS 17 /* CrossPlay: Android against the PC, on the PC port's service (net_match.c Match_SetCrossPlay) */
#define TB_ROOM 18  /* Create Room: a room of two with a code, for one friend (Lobby is the room of up to eight) */
#define TB_SUBMENU 19 /* legacy submenu: Friendly / Tag / Ranked */
#define TB_FLAGS 20 /* choose the flag shown to rivals */
#define TB_MODES 21
#define TB_FIGHTERS 161
#define TB_TOURNAMENT_STAGE 4 /* the World Tournament Stage, at noon */

/* the hub's modes, in the order of the list */
#define HUB_QUICK 0
#define HUB_RANKED 1
#define HUB_LOBBY 2
#define HUB_JOIN 3
#define HUB_FRIENDS 4
#define HUB_TOURNAMENT 5
#define HUB_REPLAYS 6
#define HUB_LEADERBOARD 7
#define HUB_PROFILE 8
#define HUB_COUNT 9
#define HUB_LANG 9  /* the language of these screens: a small row above the list */
#define HUB_VS 10   /* against whom: Android + Switch (Dragon Net's service) or the PC (the PC port's) */
#define HUB_2V2 11  /* a quick 2 vs 2 of drawn pairs (the Tag Team's rooms, tag_link.c) */
#define HUB_ROOM 12 /* Create Room: two players, a code (TB_ROOM) */
#define HUB_CROSS 13 /* CrossPlay: against PC players only (TB_CROSS) */
#define HUB_FRIENDLY 14 /* legacy submenu item */
#define HUB_TAG 15      /* legacy submenu item */
#define HUB_ITEMS 16

/* Ranked's rows */
/* (Ranked is always a DP battle of 20, best of 3: no battle row to choose single or team any more) */
#define RK_BATTLE -1
#define RK_SEARCH 0
#define RK_BOARD 1
#define RK_UPDATE 2
#define RK_COUNT 3

/* New Lobby's rows (the rules are the lobby page's: its owner sets them there) */
#define CR_OPEN 0 /* Open Lobby: a code from the matchmaking service, for Join */
#define CR_ADDR 1 /* Host by Address: the lobby on this PC's port (setting net_port), for Join by Address */
#define CR_COUNT 2
#define CR_Y 110.0f  /* the first row's top */
#define CR_STEP 42.0f /* from row to row (TB_ROW) */

/* Profile's rows */
/* (the input delay and the rollback are the lobby's: its owner sets them; a quick match has its own) */
#define PR_NAME 0
#define PR_COUNT 1

#define TB_CHAT_MAX 60 /* a line of the lobby's chat */
#define KEY_COLS 9
#define KEY_ROWS 4
#define CODE_LEN 6
#define ADDR_LEN 47 /* an address and its port as typed ("192.168.1.20:7000", a host name) */
#define ADDR_ROWS 5
#define ADDR_PORT 7000 /* the port when none is typed (Dragon Net Battle's, and Host by Address's to begin with) */

typedef struct TboScreen {
    s32 frames;
    s32 mode;
    s32 modeT;
    s32 leaving;
    s32 train;          /* it is left for the Ultimate Training, the search still on */
    s32 note;
    char noteLine[96];
    s32 say;            /* frames left of a longer line in the hosts' box (why a search failed: Tb_Say) */
    s32 oldTold;        /* the hosts said that this release is below the service's minimum */
    char sayLine[256];
    s32 hubCur;         /* the item under the cursor (HUB_*) */
    s32 hubAction;      /* the choice inside the selected tab */
    s32 subCur;         /* selected row in the active tab's page */
    s32 subTab;         /* tab whose page is open */
    s32 flagTop;        /* first visible row in the flag picker */
    s32 tagAvailable;   /* re-read from the launcher switch when the hub opens */
    f32 hubY;           /* where the hub's cursor plate is drawn: it glides */
    s32 lang;           /* the screens' language: 0 English, 1 Portuguese, 2 Spanish (setting tbo_lang) */
    /* the rules a new lobby begins with: the last ones its owner set on a lobby's page (kept in the settings) */
    s32 battle;         /* 0 one on one, 1 teams of up to five, 2..4 DP battle of 10 / 15 / 20 DP (the lobby's order) */
    s32 speed;          /* the game's speed in percent (setting net_speed_host, as the lobby's) */
    s32 port;           /* Host by Address's port (setting net_port) */
    s32 time;           /* 0..4: 60, 90, 180, 240 seconds, no limit */
    s32 delay;          /* -1 automatic, else frames */
    s32 roll;           /* 0 off, else frames (2..8) */
    s32 crCur;
    s32 prCur;
    /* the keypad */
    char code[CODE_LEN + 1];
    s32 codeLen;
    s32 keyCol;
    s32 keyRow;         /* KEY_ROWS and on: the rows of buttons (DELETE / JOIN ...) */
    /* Join by Address */
    char addr[ADDR_LEN + 1];
    s32 addrLen;
    /* the search */
    s32 host;           /* this side joins a lobby's code (0), a quick match (2) */
    s32 waitFrom;       /* frames when the search began */
    s32 found;          /* the other player is there: the match is starting */
    s32 launchIn;       /* ... in this many frames (the page says so first: the session holds the last picture shown) */
    s32 ended;          /* Port_NetSessionsEnded when it started: a change says the match has been played */
    s32 waitBack;       /* the screen a cancelled search goes back to */
    s32 rkLobbyFrom;    /* frames when the current ranked lobby attempt began */
    /* Quick Match */
    s32 queue;          /* 0 one on one, 1 teams */
    s32 region;         /* where to look: 0 Auto (the nearest first), 1..7 only that region, 8 Anywhere (QK_REGIONS) */
    s32 qkCur;
    s32 asked;          /* frames when the queues were last asked about */
    /* Train While Waiting */
    s32 spMe;           /* your fighter */
    s32 spFoe;          /* your sparring partner */
    s32 spCur;
    s32 blockBack;      /* the screen "No Quick Match" goes back to */
    s32 typing;         /* the PC keyboard types (circle on a keypad); else its keys are the pad's, as everywhere */
    s32 lower;          /* the name pad shows small letters */
    /* typing the name */
    char typed[20];
    s32 typedLen;
    /* the lobby (TB_LOBBY) */
    s32 lbCol;          /* 0 the places, 1 the right side (the rules, the buttons) */
    s32 lbPlace;        /* the place under the cursor */
    s32 lbRight;        /* the right side's item under the cursor: a rule 0..4, a button 5..8 */
    s32 lbPicked;       /* the owner: the place whose member is being moved (Move), -1 none */
    s32 lbPop;          /* a window over the page: 0 none, LB_POP_ */
    s32 lbPopCur;
    s32 lbPopPlace;     /* (the place the owner's window is about) */
    s32 lbChat;         /* the keypad for a line of chat is up */
    s32 lbPopT;         /* frames since the window over the page opened */
    s32 lbPopClose;     /* frames left of its going (it slides out, then is gone) */
    s32 lbHostPose;     /* the hosts of the page the lobby's came from, who leave as it comes in (-1 none) */
    f32 lbHostX;
    f32 lbHostH;
    s32 lbHostT;        /* frames since they began to go */
    s32 lbSeenState;    /* the lobby's state last frame (reached: the page's windows come in then) */
    u32 lbTourSeen;     /* the lobby's tournaments so far, as this page last saw (a new one: its bracket is shown) */
    s32 brCur;          /* the bracket page's button under the cursor */
    char chat[TB_CHAT_MAX + 1];
    s32 chatLen;
    /* Ranked */
    s32 rkCur;
    s32 rkMode;         /* 0 single, 1 team */
    s32 rkLobby;        /* paired: the room of the two is being opened / joined (the search's own, as a room's) */
} TboScreen;

static TboScreen *sTb;
static DrRanked sTbRk; /* (what Ranked says this frame) */
static char sTbRkJoinCode[8], sTbRkOpenedCode[8], sTbRkLobbyMatch[33], sTbRkCurrentMatch[33];
static int sTbRkHostReopened, sTbRkLobbyStartFailed;
static void Tb_RankedResetLocal(void);
static void Tb_RankedResetForNewSearch(void);
static void Tb_RankedExit(const char *reason);
static void Tb_RankedExitForSearch(const char *fallback);
static Bt3Profile sTbCommunity;
static s32 sTbCommunityBoard;
static s32 sTbCommunityFlag;
static const char sTbFlags[][3] = {"", "PE", "MX", "AR", "CL", "CO", "VE", "EC", "BO", "PY", "UY", "ES", "US", "BR", "CR", "PA", "GT", "HN", "SV", "NI", "CU", "DO", "PR", "CA", "GB", "FR", "DE", "IT", "PT", "JP", "IQ", "PH"};
static const char sTbLegacyFlags[][3] = {"BR", "AR", "CL", "MX", "US", "JP", "ES", "PT", "PE"};
/* 2 vs 2: what the quick search says this frame, the page's cursor, the frames since a room was found, and the room taken when the screens close */
static TagQuickState sQ2;
static s32 sQ2Cur, sQ2Found, sQ2Frames;
static s32 sBoardFromProfile; /* the ranking was opened from the profile: back to it */
static s32 sQk2v2;      /* Quick Match's mode is 2 vs 2 */
/* CrossPlay (TB_CROSS): Android against the PC only, on the PC port's service; its rows */
extern void Match_SetCrossPlay(int on);   /* port/src/gs/net_match.c */
extern int Match_CrossPlay(void);
extern int Match_CrossPlayKey(void);
static s32 sCxCur;       /* 0 the battle, 1 quick match (PC players only), 2 create room, 3 join room (rooms: everyone) */
#define CX_ROWS 4
static s32 sTbJoinBack;  /* where Join Room's Back goes: the hub, or CrossPlay's page */
static s32 sCxQueue;     /* 0 one on one, 1 teams */
static s32 sCxOn;        /* the PC's service is in use for CrossPlay's page */
/* Create Room (TB_ROOM): a room of two with a code */
static s32 sRmCur;       /* 0 the battle, 1 the time, 2 create */
static s32 sRmBattle;    /* 0 one on one, 1 teams */
static s32 sRmTime = 2;  /* sTbTime's: 180 seconds to begin with */
static s32 sTbWaitCross; /* the waiting page is CrossPlay's search */

/* CrossPlay's service, for its page and its search only (DrNet_UseMode: not kept in the settings) */
static void Tb_CrossOn(void) {
    if (!sCxOn) {
        sCxOn = 1;
        DrNet_UseMode(1);
        Match_SetCrossPlay(1);
        DrNet_PresenceActive(0);
        Port_LobbyHelloAsk(); /* (the PC service's minimum release, and its clock for the key) */
    }
}

static void Tb_CrossOff(void) {
    if (sCxOn || DrNet_Mode() != 0) {
        sCxOn = 0;
        sTbWaitCross = 0;
        Match_SetCrossPlay(0);
        DrNet_UseMode(0);
        DrNet_PresenceActive(1);
        Port_LobbyHelloAsk();
    }
}
static s32 sQ2At[4];    /* the frame each of the line's places was first taken (it comes in sliding) */
static s32 sTbPop;      /* the chosen plate's jump, frames left */
static s32 sTbRadT;     /* the same since the screen was OPENED: Raditz comes in once, not at every page */
static s32 sTbAnimT;    /* frames since the page came to be SEEN (not while the screen is still black, coming in) */
extern void Ps_SetAnim(s32 cascade, s32 glint, s32 pop); /* port_screen.c */
static TagQuickState sQ2Take;
static s32 sQ2Taken;
static PortLobbyView sTbLv; /* (the lobby's page: what it shows this frame) */
static s32 sTbBgKind;  /* what the search left open for "Train While Waiting" is: 0 joining a code, 2 a quick match */
static s32 sTbBgQueue;
static s32 sTbBgFrames; /* how long it had been searching when the sparring fight began; the sign counts on from it */
s32 gPortTboSpar;       /* the battle that runs is Train While Waiting's sparring fight (its sign, its pause menu) */
static char sTbBgCode[CODE_LEN + 1];
/* A format with a number in it ("%d FRAME") in the chosen language, for sprintf (the translation file's line keeps
   its %d slots, or it is not used: port/src/gs/menu_translation.c). */
static char *Tb_Fmt(char *format) {
    static char buf[16][160];
    static s32 k;
    extern int Port_TrLine(const char *original, char *out, int size);

    k = (k + 1) & 15;
    return Port_TrLine(format, buf[k], 160) ? buf[k] : format;
}

static char *Tb_Tri(char *en, char *pt, char *es) {
    if (sTb->lang == 1) return pt;
    if (sTb->lang == 2) return es;
    return en;
}

static const char *Tb_FlagName(s32 flag) {
    switch (flag) {
    case 0: return "No flag";
    case 1: return "Peru";
    case 2: return "Mexico";
    case 3: return "Argentina";
    case 4: return "Chile";
    case 5: return "Colombia";
    case 6: return "Venezuela";
    case 7: return "Ecuador";
    case 8: return "Bolivia";
    case 9: return "Paraguay";
    case 10: return "Uruguay";
    case 11: return "Spain";
    case 12: return "United States";
    case 13: return "Brazil";
    case 14: return "Costa Rica";
    case 15: return "Panama";
    case 16: return "Guatemala";
    case 17: return "Honduras";
    case 18: return "El Salvador";
    case 19: return "Nicaragua";
    case 20: return "Cuba";
    case 21: return "Dominican Republic";
    case 22: return "Puerto Rico";
    case 23: return "Canada";
    case 24: return "United Kingdom";
    case 25: return "France";
    case 26: return "Germany";
    case 27: return "Italy";
    case 28: return "Portugal";
    case 29: return "Japan";
    case 30: return "Iraq";
    default: return "Philippines";
    }
}

static s32 Tb_FlagLegacyIndex(s32 flag) {
    s32 i;
    for (i = 0; i < (s32)(sizeof(sTbLegacyFlags) / sizeof(sTbLegacyFlags[0])); i++) {
        if (sTbFlags[flag][0] == sTbLegacyFlags[i][0] && sTbFlags[flag][1] == sTbLegacyFlags[i][1]) return i;
    }
    return 0;
}

static char sTbHubName[HUB_ITEMS][40] = {"Quick Match", "Ranked Match", "Lobby", "Join Room", "Friends", "Tournament", "Replays", "Leaderboard", "Profile",
                                         "Language", "Play Against", "2 vs 2", "Create Room", "CrossPlay", "Friendly Match", "Tag Team Match"};
static const s32 sTbHubReady[HUB_ITEMS] = {1, 1, 1, 1, 0, 0, 0, 1, 1, 1, 1, 1, 1, 1, 1, 1};
/* What the hub lists, top to bottom: the language, then what can be played (Regulus approved templates + CrossPlay + Create Room). */
static const s32 sTbHubOrder[] = {HUB_LANG, HUB_QUICK, HUB_RANKED, HUB_ROOM, HUB_JOIN, HUB_LOBBY, HUB_CROSS, HUB_PROFILE}; /* (2 vs 2: a mode of Quick Match) */
#define HUB_SMALL 1 /* the row above the list (the language): small, changed with left / right */
#define HUB_ROWS ((s32)(sizeof(sTbHubOrder) / sizeof(sTbHubOrder[0])))
static s32 Tb_HubRow(s32 item) {
    s32 i;

    for (i = 0; i < HUB_ROWS; i++) {
        if (sTbHubOrder[i] == item) {
            return i;
        }
    }
    return HUB_SMALL;
}
/* the languages of the language row, in their own words (not translated) */
static char sTbLangName[3][16] = {"ENGLISH", "PORTUGU\xC3\x8AS", "ESPA\xC3\x91OL"}; /* (UTF-8 in escapes: the build reads the file as ASCII) */
static char sTbLangCode[3][3] = {"en", "pt", "es"};
static char sTbHubSay[HUB_ITEMS][80] = {
    "Fight whoever is searching right now! No time limit, and you can train while you wait.",
    "Matches worth ranking points against Android and Switch players. Climb the ladder!",
    "A lobby for your friends: up to eight, your rules, rematches, spectators and tournaments!",
    "Got a room's or a lobby's code? Type it in to play or to watch! By Address joins by the owner's address.",
    "Your rivals, who is online, and invites. That one is coming soon!",
    "The Tenkaichi Budokai itself: brackets of 4 to 16 players. That one is coming soon!",
    "Your last matches, saved to watch again. That one is coming soon!",
    "Top 10 mundial. Tu posicion aparecera aqui.",
    "The name your rivals see.",
    "Choose the language of these screens. Left and right change it.",
    "Choose who you play against: Android and Switch, or the PC.",
    "Pairs are drawn: you and a partner against two rivals, 2 vs 2 as in the Tag Team.",
    "A room with a code for one friend: give it to them, they type it on Join Room.",
    "Android and PC together: quick match only against PC players, rooms open to everyone.",
    "Friendly 1v1 or Team Battle: quick match, create a lobby, or join with a code.",
    "2v2 Tag Team online: enable the Tag Team mod in the launcher first.",
};
/* against whom, as the row writes it (not translated: names) */
static char *sTbVsName[2] = {"ANDROID + SWITCH", "PC"};
static const char *Tb_Locked(void) {
    return sTb->lang == 1 ? "Bloqueado" : sTb->lang == 2 ? "Bloqueado" : "Locked";
}
static const char *Tb_Soon(void) {
    return sTb->lang == 1 ? "Em breve" : sTb->lang == 2 ? "Pr\xC3\xB3ximamente" : "Coming soon";
}
static const char *Tb_HubLabel(s32 item) {
    switch (item) {
    case HUB_FRIENDLY: return sTb->lang == 0 ? "Friendly Match" : "Combate amistoso";
    case HUB_TAG:      return sTb->lang == 0 ? "Tag Team Match" : "Combate Tag Team";
    case HUB_RANKED:   return sTb->lang == 1 ? "Combate classificat\xC3\xB3rio" : sTb->lang == 2 ? "Combate clasificatorio" : "Ranked Match";
    case HUB_LEADERBOARD: return sTb->lang == 0 ? "World Ranking" : "Top mundial";
    default: return sTbHubName[item];
    }
}
static void Tb_LobbyOpen(void);
static void Tb_LobbyCreate(s32 byCode);
/* Quick Match's Region: what the player chooses, and what the matchmaking service is told (port/matchmaking/worker.js:
   Auto takes the nearest first and everyone after 25 seconds; a region players placed in it first and everyone
   after 40; Anywhere whoever waits longest). */
#define QK_REGIONS 9
#define QK_REGION_WIDEN 40 /* a region's search takes everyone after this many seconds (the service's REGION_WIDEN_SECONDS) */
static char sTbRegionName[QK_REGIONS][20] = {"AUTO", "NORTH AMERICA", "SOUTH AMERICA", "EUROPE", "MIDDLE EAST", "AFRICA", "ASIA", "OCEANIA", "ANYWHERE"};
static char sTbRegionArea[QK_REGIONS][5] = {"auto", "NA", "SA", "EU", "ME", "AF", "AS", "OC", "any"};
static char sTbTime[5][16] = {"60 SECONDS", "90 SECONDS", "180 SECONDS", "240 SECONDS", "NO LIMIT"};
static char sTbKeys[KEY_ROWS][KEY_COLS + 1] = {"ABCDEFGHI", "JKLMNOPQR", "STUVWXYZ0", "123456789"};

/* ---------------------------------------------------------------------------------------------- small things */
/* 0..1..0 over `period` frames (a glow that comes and goes: the bracket's next match) */
static f32 Tb_Beat(s32 period) {
    s32 k = sTb->frames % period;

    return (f32)(k * 2 < period ? k * 2 : (period - k) * 2) / (f32)period;
}

static f32 Tb_In(s32 delay) {
    f32 t = (f32)(sTb->modeT - delay) / 16.0f;

    if (t < 0.0f) {
        t = 0.0f;
    }
    if (t > 1.0f) {
        t = 1.0f;
    }
    t = 1.0f - t;
    return 1.0f - t * t * t;
}

static void Tb_Note(char *line) {
    Ps_Copy(sTb->noteLine, line, 96);
    sTb->note = 150;
}

/* A line too long for a note (the network's reasons, gs/net.c): the hosts say it in their box for ten seconds. */
static void Tb_Say(const char *line) {
    Ps_Copy(sTb->sayLine, line, 256);
    sTb->say = line[0] != 0 ? 600 : 0;
}

static void Tb_SetMode(s32 mode) {
    if (mode == TB_HUB) {
        extern s32 Port_TagAvailable(void);
        sTb->tagAvailable = Port_TagAvailable();
        sTb->subTab = -1; /* a hub visit forgets the submenu we came from */
    }
    sTb->typing = mode == TB_JOIN || mode == TB_NAME || mode == TB_ADDR; /* the keyboard types on a keypad (elsewhere I is triangle ...) */
    Port_TextMode(sTb->typing);
    if (sTb->mode != mode) { /* (the page that is up again, as when the rival comes on the search: it does not come in anew) */
        sTb->modeT = 0;
        sTbAnimT = 0;
    }
    sTb->mode = mode;
}

static void Tb_ReturnToMenu(void) {
    s32 tab = sTb->subTab;

    if (tab == HUB_FRIENDLY || tab == HUB_TAG || tab == HUB_RANKED) {
        Tb_SetMode(TB_SUBMENU);
    } else {
        Tb_SetMode(TB_HUB);
    }
}

static void Tb_SaveChoices(void) {
    Port_SettingSave("tbo_battle", sTb->battle);
    Port_SettingSave("tbo_time", sTb->time);
    Port_SettingSave("net_speed_host", sTb->speed);
    Port_SettingSave("net_port", sTb->port);
    Port_SettingSave("net_delay2", sTb->delay);
    Port_SettingSave("net_rollback2", sTb->roll);
    Port_SettingsWrite();
}

/* The screens' language: the one chosen here before, else the launcher's (dr_lang: 0 English, 1 Portuguese,
   2 Spanish), else English. */
extern int Port_TboLanguage(const char *locale); /* port/src/gs/menu_translation.c */
static void Tb_LangSet(s32 lang) {
    sTb->lang = lang >= 0 && lang <= 2 ? lang : 0;
    Port_TboLanguage(sTbLangCode[sTb->lang]);
}

static void Tb_LoadChoices(void) {
    s32 lang = Port_Setting("tbo_lang", -1);

    Tb_LangSet(lang >= 0 ? lang : Port_Setting("dr_lang", 0));
    sTb->battle = Port_Setting("tbo_battle", 0);
    sTbCommunityFlag = Port_Setting("tbo_flag_index", -1);
    if (sTbCommunityFlag < 0 || sTbCommunityFlag >= 32) {
        s32 legacy = Port_Setting("bt3_flag", -1);
        s32 i;
        sTbCommunityFlag = 0;
        if (legacy >= 0 && legacy < 9) {
            for (i = 0; i < 32; i++) {
                if (sTbFlags[i][0] == sTbLegacyFlags[legacy][0] && sTbFlags[i][1] == sTbLegacyFlags[legacy][1]) {
                    sTbCommunityFlag = i;
                    break;
                }
            }
        }
    }
    sTb->rkMode = Port_Setting("tbo_rank_mode", 0) != 0;
    sTb->time = Port_Setting("tbo_time", 3);
    sTb->delay = Port_Setting("net_delay2", -1);
    sTb->roll = Port_RollCan() ? Port_Setting("net_rollback2", 8) : 0;
    sTb->speed = Port_Setting("net_speed_host", Port_NetSpeedStandard());
    sTb->port = Port_Setting("net_port", ADDR_PORT);
    if (sTb->battle < 0 || sTb->battle > 4) {
        sTb->battle = 0;
    }
    if (sTb->speed < 100 || sTb->speed > 150) {
        sTb->speed = Port_NetSpeedStandard();
    }
    if (sTb->port < 1024 || sTb->port > 65535) {
        sTb->port = ADDR_PORT;
    }
    Port_SettingText("net_join_addr", "", sTb->addr, ADDR_LEN + 1);
    sTb->addrLen = Ps_Len(sTb->addr);
    if (sTb->time < 0 || sTb->time > 4) {
        sTb->time = 3;
    }
    if (sTb->delay < -1 || sTb->delay > 6) {
        sTb->delay = -1;
    }
    if (sTb->roll < 0 || sTb->roll > 8) {
        sTb->roll = 8;
    }
    sTb->roll &= ~1;
    sTb->queue = Port_Setting("tbo_queue", 0) == 1;
    sTb->region = Port_Setting("tbo_region", 0);
    if (sTb->region < 0 || sTb->region >= QK_REGIONS) {
        sTb->region = 0;
    }
    sTb->spMe = Port_Setting("tbo_spar_me", 0);
    sTb->spFoe = Port_Setting("tbo_spar_foe", 31);
    if (sTb->spMe < 0 || sTb->spMe >= TB_FIGHTERS) {
        sTb->spMe = 0;
    }
    if (sTb->spFoe < 0 || sTb->spFoe >= TB_FIGHTERS) {
        sTb->spFoe = 31;
    }
}

static void Tb_DelayText(char *out, s32 delay) {
    if (delay < 0) {
        sprintf(out, "AUTOMATIC");
    } else {
        sprintf(out, delay == 1 ? Tb_Fmt("%d FRAME") : Tb_Fmt("%d FRAMES"), (int)delay); /* (two lines to translate: not every language adds an S) */
    }
}

/* ---------------------------------------------------------------------------------------------- the rule */
/* Whose data may meet online (gs/net.c, which enforces it for every way in; docs/port/README.md, "Online: whose data
   may meet"): a quick match is with strangers and needs the original disc's data; with friends (a lobby, by its
   code or its owner's address) both games need the same data, modified or not, which the two compare when they connect. Fighter
   mods are switched off by themselves while a session runs (plat_mods.c); what is checked is the rest of the data the
   game computes with (the gameplay fingerprint, plat_fprint.c: files added under gamedata/mods count). No game goes
   online before its own fingerprint is known, nor while an update is under way (port/src/gs/net_update.c). Returns 1
   when the search may start; else the note or the "No Quick Match" window says why. */
static s32 Tb_Vanilla(s32 quick) {
    s32 state = Port_DataFingerprintNeed();
    const char *off = Port_OnlineBlocked(); /* an update is under way (port/src/gs/net_update.c): no new session */

    if (off != NULL) {
        Snd_PlaySe(1, 2);
        Tb_Note((char *)off);
        return 0;
    }
    if (state != 1) {
        Tb_Note("CHECKING YOUR GAME DATA AGAINST THE DISC... TRY AGAIN IN A MOMENT");
        return 0;
    }
    if (!quick || Port_DataFingerprintOriginal() == 1) {
        return 1;
    }
    sTb->blockBack = sTb->mode;
    Snd_PlaySe(1, 2);
    Tb_SetMode(TB_BLOCK);
    return 0;
}

static void Tb_BlockUpdate(s32 live) {
    Pad *pad = &gPad[0];

    Ps_Prompt(0, "Back");
    if (live && (pad->gamePressed & (PADG_CROSS | PADG_CIRCLE | PADG_TRIANGLE))) {
        Snd_PlaySe(1, 2);
        Tb_SetMode(sTb->blockBack);
    }
}

/* ---------------------------------------------------------------------------------------------- the search */
/* The waiting page, for whatever was begun. */
static void Tb_Searching(s32 host) {
    sTb->host = host;
    sTb->waitFrom = sTb->frames;
    sTb->found = 0;
    sTb->say = 0;
    sTb->waitBack = sTb->mode;
    Tb_SetMode(TB_WAIT);
}

/* Join: the code typed is looked up at the matchmaking service. A lobby's (every code since 0.1.39) makes this game
   its member (Port_LobbyPoll's 5: the lobby's page); a code of a game of two from a release before is refused by
   the service as another version. */
static void Tb_BeginSearch(void) {
    s32 state;

    if (!Tb_Vanilla(0)) {
        return;
    }
    Port_NetOptions(-1, -1); /* (a match of two would take the host's choices from its answer) */
    Port_NetNameGet(); /* (the saved name is the one sent) */
    state = Port_LobbyStartCode(0, sTb->code);
    if (state < 0) {
        Tb_Note("THE NETWORK COULD NOT BE OPENED ON THIS PC");
        return;
    }
    Tb_Searching(0);
}

/* Join by Address's text: the address, and the port after its last colon (ADDR_PORT when none is typed). 0, with a
   note, when it cannot be used. */
static s32 Tb_AddrSplit(char *where, s32 *port) {
    s32 colon = -1;
    s32 k;

    for (k = 0; k < sTb->addrLen; k++) {
        if (sTb->addr[k] == ':') {
            colon = k;
        }
    }
    Ps_Copy(where, sTb->addr, ADDR_LEN + 1);
    *port = ADDR_PORT;
    if (colon >= 0) {
        s32 n = 0;

        where[colon] = 0;
        for (k = colon + 1; k < sTb->addrLen; k++) {
            if (sTb->addr[k] < '0' || sTb->addr[k] > '9' || n > 65535) {
                n = 0;
                break;
            }
            n = n * 10 + (sTb->addr[k] - '0');
        }
        if (n < 1 || n > 65535) {
            Snd_PlaySe(1, 2);
            Tb_Note("THE PORT AFTER THE COLON IS A NUMBER FROM 1 TO 65535");
            return 0;
        }
        *port = n;
    }
    if (where[0] == 0) {
        Snd_PlaySe(1, 2);
        Tb_Note("TYPE THE OWNER'S ADDRESS FIRST, AS 192.168.1.20 OR 192.168.1.20:7000");
        return 0;
    }
    Port_SettingTextSave("net_join_addr", sTb->addr); /* (offered again next time) */
    Port_SettingsWrite();
    return 1;
}

/* Join by Address: the lobby whose owner hosts on that address and port (New Lobby's Host by Address there), without
   the matchmaking service (Port_LobbyJoin). Its page opens at once: "Joining the Lobby" until the owner answers. A
   game of another release says so (net_lobby.c: the owner's refusal; a 0.1.38 game of two answers a spectator's
   question, which says it). */
static void Tb_AddrJoin(void) {
    static char where[ADDR_LEN + 1]; /* (static: handed to the network's side) */
    s32 port;

    if (!Tb_Vanilla(0) || !Tb_AddrSplit(where, &port)) {
        return;
    }
    Snd_PlaySe(1, 1);
    Port_LobbyCancel();
    Port_NetNameSet(Port_NetNameGet());
    Port_LobbyJoin(where, port);
    Port_LobbyView(&sTbLv);
    Tb_LobbyOpen();
}

/* What the search says (each frame on the screens that wait): the rival came (the match starts), or it failed.
   Returns 1 when the screen that called has nothing more to do this frame. */
static s32 Tb_SearchNews(void) {
    s32 state;

    /* The session is over: the game is back as it was when it was asked for (the rival had just come), so these
       screens are again where they were then. The match has been played: back to the first page. */
    if (sTb->found && Port_NetSessionsEnded() != sTb->ended) {
        sTb->found = 0;
        if (sTb->rkLobby) { /* a ranked match: back to Ranked, where its result shows */
            sTb->rkLobby = 0;
            DrRanked_Open(Port_NetNameGet());
            Tb_SetMode(TB_RANKED);
        } else {
            Tb_SetMode(TB_HUB);
        }
        return 1;
    }
    if (sTb->found && sTb->launchIn > 0) {
        /* The session begins at the game's next blank, from the game's first moment, and holds the picture that
           was shown last while it starts: a few frames of "YOUR RIVAL IS HERE!" first, so that is the picture
           (launched at once, it was the search's, "SEARCHING..."). */
        if (--sTb->launchIn == 0) {
            Port_LobbyLaunch();
        }
        return 1;
    }
    state = sTb->found ? 2 : Port_LobbyPoll();
    if (state == 2 && !sTb->found) {
        if (sTb->rkLobby) {
            DrRanked_Connection(1); /* (flow:2: tell service connection is ready & write dragonnet-flow.txt) */
            DrRanked_Handover();    /* (the service is told the result of this one) */
        }
        sTb->found = 1;
        sTb->launchIn = 4;
        sTb->ended = Port_NetSessionsEnded();
        Snd_PlaySe(1, 1);
        Tb_SetMode(TB_WAIT);
        return 1;
    }
    if (state == 5 && !sTb->found) { /* the code was a lobby's: this game is its member now (gs/net_lobby.c) */
        Snd_PlaySe(1, 1);
        Tb_LobbyOpen();
        return 1;
    }
    if (state <= 0 && !sTb->found) {
        int ranked = sTb->rkLobby;
        int oldRoom = sTbRk.room_kept_old || sTbRk.server_code_burned;
        if (state == -3) {
            Tb_Say(Port_LobbyError()); /* (in the box: the network's reasons are long; whole lines of the catalog, sTbNetLines) */
            Tb_Note("THE CONNECTION WAS REFUSED");
        } else if (state == -4) {
            Tb_Note("THE TWO GAMES COULD NOT REACH EACH OTHER, EVEN THROUGH THE RELAY");
        } else if (state == -2) {
            Tb_Note("THE OTHER GAME IS ANOTHER VERSION: BOTH NEED THE SAME RELEASE");
        } else if (state < 0) {
            Tb_Note("THE SEARCH COULD NOT BE STARTED");
        }
        if (ranked) {
            Tb_RankedExitForSearch(sTbRkLobbyStartFailed ? "lobby local não abriu" :
                                   state == -3 ? "lobby recusado" :
                                   state == -4 ? "lobby sem conexão" :
                                   state == -2 ? "versão incompatível" : "lobby abortado");
            Tb_RankedResetForNewSearch();
            if (oldRoom) Tb_Note("O servidor ainda devolve a sala antiga");
        } else {
            Port_LobbyCancel();
        }
        Tb_SetMode(sTb->waitBack == TB_WAIT || sTb->waitBack == TB_SPAR ? TB_HUB : sTb->waitBack);
        return 1;
    }
    return sTb->found;
}

/* Host by Address: what the others type (this PC's address on its network and the lobby's port), "" while not
   known. */
static char *Tb_HostAddr(s32 port) {
    static char text[64];
    const char *lan = Port_NetLanAddress();

    char num[16];

    text[0] = 0;
    if (lan[0] != 0) { /* (no %s of the network's text through sprintf: the 32-bit pointers) */
        sprintf(num, ":%d", (int)port);
        Ps_Copy(text, lan, 48);
        Ps_Cat(text, num, 64);
    }
    return text;
}

static void Tb_WaitUpdate(s32 live) {
    Pad *pad = &gPad[0];

    if (!sTb->found) {
        Ps_Prompt(1, "Train While Waiting");
        Ps_Prompt(4, "Cancel");
    }
    if (Tb_SearchNews()) {
        return;
    }
    if (!live || sTb->found) {
        return;
    }
    if (pad->gamePressed & PADG_SQUARE) { /* the fighters of the sparring fight first; the search goes on */
        Snd_PlaySe(1, 1);
        sTb->spCur = 2;
        Tb_SetMode(TB_SPAR);
    } else if (pad->gamePressed & (PADG_CIRCLE | PADG_TRIANGLE)) {
        Snd_PlaySe(1, 2);
        Port_LobbyCancel();
        sTb->say = 0;
        Tb_SetMode(sTb->waitBack == TB_WAIT ? TB_HUB : sTb->waitBack);
    }
}

/* ---------------------------------------------------------------------------------------------- Train While Waiting */
static char *Tb_Fighter(s32 chara) {
    static char name[TB_FIGHTERS][48];
    static u8 got[TB_FIGHTERS];

    if (chara < 0 || chara >= TB_FIGHTERS) {
        return "-";
    }
    if (!got[chara]) {
        /* (not `?:` between the table's entry and a literal: the 32-bit pointer build read the entry as 8 bytes) */
        if (chara < (s32)(sizeof(sTbNames) / sizeof(sTbNames[0]))) {
            Ps_Copy(name[chara], sTbNames[chara], 48);
        } else {
            Ps_Copy(name[chara], "?", 48);
        }
        got[chara] = 1;
    }
    return name[chara];
}

/* Left / right on a row of choices, and cross too: cross changes the choice (one step on), as on the language row; it
   does not walk down to the next row (only the last row's cross starts). */
static s32 Tb_Side(void) {
    s32 side = Ps_Side();

    return side == 0 && (gPad[0].gamePressed & PADG_CROSS) ? 1 : side;
}

static void Tb_SparUpdate(s32 live) {
    Pad *pad = &gPad[0];
    s32 *who;

    Ps_Prompt(0, sTb->spCur == 2 ? "Start Training" : "Change");
    Ps_Prompt(2, "Back");
    if (Tb_SearchNews()) {
        return;
    }
    if (!live) {
        return;
    }
    Ps_Move(&sTb->spCur, 3);
    who = sTb->spCur == 0 ? &sTb->spMe : sTb->spCur == 1 ? &sTb->spFoe : NULL;
    if (who != NULL) {
        s32 step = Tb_Side();

        if (pad->gameRepeat & PADG_R1) {
            step = 10;
        } else if (pad->gameRepeat & PADG_L1) {
            step = -10;
        }
        if (step != 0) {
            *who = (*who + step + TB_FIGHTERS * 4) % TB_FIGHTERS;
            Snd_PlaySe(1, 0);
        }
    }
    if (pad->gamePressed & (PADG_CROSS | PADG_START)) {
        if (sTb->spCur == 2 || (pad->gamePressed & PADG_START)) { /* the search stays open: net.c polls it from here on */
            Snd_PlaySe(1, 1);
            Port_SettingSave("tbo_spar_me", sTb->spMe);
            Port_SettingSave("tbo_spar_foe", sTb->spFoe);
            Port_SettingsWrite();
            Port_LobbyBackground(1);
            sTbBgKind = sTb->host;
            sTbBgQueue = sTb->queue;
            sTbBgFrames = sTb->frames - sTb->waitFrom;
            Ps_Copy(sTbBgCode, sTb->code, CODE_LEN + 1);
            sTb->train = 1;
            sTb->leaving = 1;
            ColorFade_StartOut(0, 0, 0, 0x14);
        }
    } else if (pad->gamePressed & PADG_TRIANGLE) {
        Snd_PlaySe(1, 2);
        Tb_SetMode(TB_WAIT);
    }
}

/* ---------------------------------------------------------------------------------------------- Quick Match */
static void Tb_QuickStart(void) {
    s32 state;

    if (!Tb_Vanilla(1)) {
        return;
    }
    Port_NetSpeedSet(Port_NetSpeedStandard());
    Port_NetRulesSet(sTb->queue, 0, 4); /* (a queue's rules: its battle type, no time limit, the standard speed) */
    Port_NetOptions(Port_RollCan() ? 8 : 0, -2);
    Port_NetNameSet(Port_NetNameGet());
    Port_SettingSave("tbo_queue", sTb->queue);
    Port_SettingSave("tbo_region", sTb->region);
    Port_SettingsWrite();
    Port_LobbyQuickArea(sTbRegionArea[sTb->region]);
    state = Port_LobbyStartQuick(sTb->queue);
    if (state < 0) {
        Tb_Note("THE NETWORK COULD NOT BE OPENED ON THIS PC");
        return;
    }
    sTb->host = 2;
    sTb->waitFrom = sTb->frames;
    sTb->found = 0;
    sTb->waitBack = TB_QUICK;
    sTbWaitCross = 0;
    Tb_SetMode(TB_WAIT);
}

/* CrossPlay's search: a quick match on the PC port's service, in a room a PC player has opened (net_match.c). The
   game data must be the disc's, as for any quick match: the PC's are. */
static void Tb_CrossStart(void) {
    s32 state;

    if (!Match_CrossPlayKey()) {
        Snd_PlaySe(1, 2);
        Tb_Note("CROSSPLAY NEEDS THE OFFICIAL BUILD OF THE GAME");
        return;
    }
    if (!Tb_Vanilla(1)) {
        return;
    }
    Tb_CrossOn();
    Port_NetSpeedSet(Port_NetSpeedStandard());
    Port_NetRulesSet(sCxQueue, 0, 4); /* (as the PC's queues: the battle type, no time limit, the standard speed) */
    Port_NetOptions(Port_RollCan() ? 8 : 0, -2);
    Port_NetNameSet(Port_NetNameGet());
    Port_LobbyQuickArea("auto");
    state = Port_LobbyStartQuick(sCxQueue);
    if (state < 0) {
        Tb_Note("THE NETWORK COULD NOT BE OPENED ON THIS PC");
        return;
    }
    sTb->queue = sCxQueue;
    sTb->region = 0;
    sTb->host = 2;
    sTb->waitFrom = sTb->frames;
    sTb->found = 0;
    sTb->waitBack = TB_CROSS;
    sTbWaitCross = 1;
    Tb_SetMode(TB_WAIT);
}

/* CrossPlay's Create Room: a room with a code on the PC service, open to everyone (PC and Android); the friend types
   the code on CrossPlay's Join Room, or on the PC port's own Join. Only its quick match is PC players alone. */
static void Tb_CrossRoom(void) {
    if (!Match_CrossPlayKey()) {
        Snd_PlaySe(1, 2);
        Tb_Note("CROSSPLAY NEEDS THE OFFICIAL BUILD OF THE GAME");
        return;
    }
    if (!Tb_Vanilla(0)) {
        return;
    }
    Tb_CrossOn();
    Port_NetNameSet(Port_NetNameGet());
    Port_NetOptions(Port_RollCan() ? 8 : 0, -2);
    Port_NetSpeedSet(Port_NetSpeedStandard());
    Port_NetRulesSet(sCxQueue, 0, sRmTime);
    if (Port_LobbyStartCode(1, "") < 0) {
        Tb_Note("THE NETWORK COULD NOT BE OPENED ON THIS PC");
        return;
    }
    sTbWaitCross = 0;
    Tb_Searching(1);
}

static void Tb_CrossUpdate(s32 live) {
    Pad *pad = &gPad[0];

    Tb_CrossOn();
    Ps_Prompt(0, sCxCur == 0 ? "Change" : sCxCur == 1 ? "Search" : sCxCur == 2 ? "Create" : "Enter");
    Ps_Prompt(2, "Back");
    if (sTb->frames - sTb->asked > 900) { /* how many PC players wait, asked again every quarter of a minute */
        sTb->asked = sTb->frames;
        Port_LobbyQueuesAsk();
    }
    if (!live) {
        return;
    }
    Ps_Move(&sCxCur, CX_ROWS);
    if (sCxCur == 0 && Tb_Side() != 0) {
        sCxQueue = !sCxQueue;
        Snd_PlaySe(1, 0);
    }
    if (pad->gamePressed & (PADG_CROSS | PADG_START)) {
        if (sCxCur == 0) {
            sCxQueue = !sCxQueue;
            Snd_PlaySe(1, 0);
        } else if (sCxCur == 1) {
            Snd_PlaySe(1, 1);
            Tb_CrossStart();
        } else if (sCxCur == 2) {
            Snd_PlaySe(1, 1);
            Tb_CrossRoom();
        } else { /* Join Room's keyboard, on the PC service: its Back comes here */
            Snd_PlaySe(1, 1);
            sTbJoinBack = TB_CROSS;
            sTb->code[0] = 0;
            sTb->codeLen = 0;
            sTb->keyCol = 0;
            sTb->keyRow = 0;
            Tb_SetMode(TB_JOIN);
        }
    } else if (pad->gamePressed & PADG_TRIANGLE) {
        Snd_PlaySe(1, 2);
        Tb_CrossOff();
        Tb_SetMode(TB_HUB);
    }
}

/* Create Room: a room of two on Dragon Net with a code from the service (as Ranked's rooms are made); the friend types
   it on Join Room. Its rules go with the host's answer. */
static void Tb_RoomStart(void) {
    if (!Tb_Vanilla(0)) {
        return;
    }
    Port_NetNameSet(Port_NetNameGet());
    Port_NetOptions(Port_RollCan() ? 8 : 0, -2);
    Port_NetSpeedSet(Port_NetSpeedStandard());
    Port_NetRulesSet(sRmBattle, 0, sRmTime);
    Port_SettingsWrite();
    if (Port_LobbyStartCode(1, "") < 0) {
        Tb_Note("THE NETWORK COULD NOT BE OPENED ON THIS PC");
        return;
    }
    sTbWaitCross = 0;
    Tb_Searching(1);
}

static void Tb_RoomUpdate(s32 live) {
    Pad *pad = &gPad[0];
    s32 side;

    Ps_Prompt(0, sRmCur == 2 ? "Create" : "Change");
    Ps_Prompt(2, "Back");
    if (!live) {
        return;
    }
    Ps_Move(&sRmCur, 3);
    side = Tb_Side();
    if (sRmCur == 0 && side != 0) {
        sRmBattle = !sRmBattle;
        Snd_PlaySe(1, 0);
    } else if (sRmCur == 1 && side != 0) {
        sRmTime = (sRmTime + side + 5) % 5;
        Snd_PlaySe(1, 0);
    }
    if (pad->gamePressed & (PADG_CROSS | PADG_START)) {
        if (sRmCur == 2 || (pad->gamePressed & PADG_START)) {
            Snd_PlaySe(1, 1);
            Tb_RoomStart();
        } else if (sRmCur == 0) {
            sRmBattle = !sRmBattle;
            Snd_PlaySe(1, 0);
        } else {
            sRmTime = (sRmTime + 1) % 5;
            Snd_PlaySe(1, 0);
        }
    } else if (pad->gamePressed & PADG_TRIANGLE) {
        Snd_PlaySe(1, 2);
        Tb_SetMode(TB_HUB);
    }
}

static void Tb_Q22Search(void);

static void Tb_QuickUpdate(s32 live) {
    Pad *pad = &gPad[0];
    s32 side;

    Ps_Prompt(0, sTb->qkCur == 2 ? "Search" : "Change");
    Ps_Prompt(2, "Back");
    if (sTb->frames - sTb->asked > 1800) { /* how many wait in each queue, asked again every half minute */
        sTb->asked = sTb->frames;
        Port_LobbyQueuesAsk();
    }
    if (!live) {
        return;
    }
    Ps_Move(&sTb->qkCur, 3);
    side = Tb_Side();
    if (sTb->qkCur == 0 && side != 0) {
        s32 mode = ((sQk2v2 ? 2 : sTb->queue) + side + 3) % 3;

        sQk2v2 = mode == 2;
        if (!sQk2v2) {
            sTb->queue = mode;
        }
        Snd_PlaySe(1, 0);
    } else if (sTb->qkCur == 1 && side != 0) {
        sTb->region = (sTb->region + side + QK_REGIONS) % QK_REGIONS;
        Snd_PlaySe(1, 0);
    }
    if (pad->gamePressed & (PADG_CROSS | PADG_START)) {
        if (sTb->qkCur == 2 || (pad->gamePressed & PADG_START)) {
            Snd_PlaySe(1, 1);
            if (sQk2v2) {
                Tb_Q22Search();
            } else {
                Tb_QuickStart();
            }
        }
    } else if (pad->gamePressed & PADG_TRIANGLE) {
        Snd_PlaySe(1, 2);
        Tb_ReturnToMenu();
    }
}

/* ---------------------------------------------------------------------------------------------- 2 vs 2 */
/* The quick 2 vs 2: four players are drawn into two teams of two, in a room the service makes (port/tagnet-worker, /v1/quick); the room is
   then the Tag Team's own (tag_net.c TagNet_QuickRoom), 2 against 2, each player at the place the draw gave. The page is a search (the
   settings, then Search) and the line (the four places) until the room is found; the screens then close and the room opens. */
extern int TagNet_Protocol(void);

static void Tb_Q22Search(void) {
    extern const char *Port_NetNameGet(void);

    if (Port_OnlineBlocked() != NULL) {
        Snd_PlaySe(1, 2);
        Tb_Note((char *)Port_OnlineBlocked());
        return;
    }
    memset(&sQ2, 0, sizeof(sQ2));
    sQ2Found = 0;
    sQ2Frames = 0;
    memset(sQ2At, 0, sizeof(sQ2At));
    if (!TagQuick_Start(Port_NetNameGet(), TagNet_Protocol())) {
        TagQuick_Poll(&sQ2);
        Tb_Say(sQ2.error[0] ? sQ2.error : "The 2 vs 2 search could not start.");
        return;
    }
    Tb_SetMode(TB_Q22L);
}

static void Tb_Q22Update(s32 live) {
    Pad *pad = &gPad[0];

    Ps_Prompt(0, sQ2Cur == 2 ? "Search" : "Change");
    Ps_Prompt(2, "Back");
    if (!live) {
        return;
    }
    Ps_Move(&sQ2Cur, 3);
    if (pad->gamePressed & (PADG_CROSS | PADG_START)) {
        if (sQ2Cur == 2 || (pad->gamePressed & PADG_START)) {
            Snd_PlaySe(1, 1);
            Tb_Q22Search();
        }
    } else if (pad->gamePressed & PADG_TRIANGLE) {
        Snd_PlaySe(1, 2);
        Tb_ReturnToMenu();
    }
}

/* The line: the service's answers each frame; a room found is shown for a moment (the four names), then the screens close and it opens. */
static void Tb_Q22LUpdate(s32 live) {
    Pad *pad = &gPad[0];

    sQ2Frames++;
    TagQuick_Poll(&sQ2);
    if (sQ2.phase == 3) { /* (could not be, or dropped: why, and the page of the search again) */
        Tb_Say(sQ2.error[0] ? sQ2.error : "The 2 vs 2 search ended.");
        Snd_PlaySe(1, 2);
        TagQuick_Cancel();
        Tb_SetMode(TB_QUICK);
        return;
    }
    if (sQ2.phase == 2) {
        sQ2Found++;
        Ps_Prompt(2, "");
        if (sQ2Found > 150 && !sTb->leaving) { /* (two and a half seconds on the four names; the fade started once:
                                                   ColorFade_StartOut begins it again from nothing, and called each frame it
                                                   never ended, so both players stayed on "opening the room") */
            sQ2Take = sQ2;
            sQ2Taken = 1;
            sTb->leaving = 1;
            ColorFade_StartOut(0, 0, 0, 0x14);
        }
        return;
    }
    Ps_Prompt(2, "Leave the line");
    if (live && (pad->gamePressed & PADG_TRIANGLE)) {
        Snd_PlaySe(1, 2);
        TagQuick_Cancel();
        Tb_SetMode(TB_QUICK);
    }
}

/* The screens have closed on a room found: it is taken (port_screen.c runs the Tag Team's room next). 1: there is one. */
s32 PortTbo_QuickTake(void) {
    extern void TagNet_QuickRoom(int role, const char *code, const char *roomKey, int id, int slot, int port);

    if (!sQ2Taken) {
        return 0;
    }
    sQ2Taken = 0;
    TagNet_QuickRoom(sQ2Take.role, sQ2Take.code, sQ2Take.roomKey, sQ2Take.id, sQ2Take.role, 7001);
    TagQuick_Clear();
    return 1;
}

/* ---------------------------------------------------------------------------------------------- Ranked */
/* Ranked is Dragon Net's (port/src/gs/net_dragon.c): an Elo profile per player, a search that pairs two of a level,
   then a room of the two (the first opens it and tells the service its code, the other joins with it), and the
   result, counted when both sides report the same one. These pages are its face; the work is net_dragon.c's. */
static void Tb_RankedResetLocal(void) {
    memset(&sTbRk, 0, sizeof(sTbRk));
    sTbRkJoinCode[0] = sTbRkOpenedCode[0] = sTbRkLobbyMatch[0] = sTbRkCurrentMatch[0] = '\0';
    sTbRkHostReopened = sTbRkLobbyStartFailed = 0;
    if (sTb != NULL) {
        sTb->rkLobby = 0;
        sTb->rkLobbyFrom = 0;
        sTb->found = 0;
    }
}

static void Tb_RankedResetForNewSearch(void) {
    DrRanked_ResetForNewSearch();
    Tb_RankedResetLocal();
}

static void Tb_RankedExit(const char *reason) {
    char local[8] = "";
    char event[384];
    if (sTbRkJoinCode[0]) Ps_Copy(local, sTbRkJoinCode, sizeof(local));
    else if (sTbRkOpenedCode[0]) Ps_Copy(local, sTbRkOpenedCode, sizeof(local));
    else if (sTbRk.code[0]) Ps_Copy(local, sTbRk.code, sizeof(local));
    sprintf(sTb->sayLine,
            "Busca encerrada: %.42s; match=%.8s local=%.6s pub=%.6s@%.8s resp=%.6s q=%d/p=%d/r=%d",
            reason, sTbRk.match, local, sTbRk.room_published_code, sTbRk.room_published_match,
            sTbRk.room_response_code, sTbRk.route_http[0], sTbRk.route_http[1], sTbRk.route_http[2]);
    sTb->say = 600;
    sprintf(event, "ranked/search-exit reason=%.42s match=%s local=%s opened=%s published=%s@%s room_response=%s http=%d/%d/%d",
            reason, sTbRk.match, local, sTbRkOpenedCode, sTbRk.room_published_code,
            sTbRk.room_published_match, sTbRk.room_response_code,
            sTbRk.route_http[0], sTbRk.route_http[1], sTbRk.route_http[2]);
    DrRanked_DebugLog(event);
}

static void Tb_RankedExitForSearch(const char *fallback) {
    char reason[64];
    int http = 0;
    if (sTbRk.room_kept_old || sTbRk.server_code_burned) {
        Tb_RankedExit("o servidor ainda devolve a sala antiga");
        return;
    }
    if (sTbRk.cancel_unconfirmed) {
        Tb_RankedExit("cancel sem confirmação do servidor");
        return;
    }
    if (sTbRk.cancel_pending) {
        Tb_RankedExit("cancelamento pendente no servidor");
        return;
    }
    if (sTbRk.msg == DRMSG_FINISH_FIRST) {
        Tb_RankedExit("resultado ranked anterior pendente");
        return;
    }
    if (sTbRk.msg == DRMSG_VERSION) {
        Tb_RankedExit("versão incompatível com o servidor");
        return;
    }
    if (sTbRk.msg == DRMSG_LIMIT) {
        Tb_RankedExit("limite temporário do servidor");
        return;
    }
    if (sTbRk.msg == DRMSG_NO_RIVAL) {
        Tb_RankedExit("busca encerrada sem rival");
        return;
    }
    if (sTbRk.msg == DRMSG_BACKGROUND_TIMEOUT) {
        Tb_RankedExit("tempo de busca em segundo plano esgotado");
        return;
    }
    if (sTbRk.msg == DRMSG_ENDED_NO_POINTS) {
        Tb_RankedExit("servidor encerrou a busca sem resultado");
        return;
    }
    if (sTbRk.route_http[2] && sTbRk.route_http[2] != 200) http = sTbRk.route_http[2];
    else if (sTbRk.route_http[1] && sTbRk.route_http[1] != 200) http = sTbRk.route_http[1];
    else if (sTbRk.route_http[0] && sTbRk.route_http[0] != 200) http = sTbRk.route_http[0];
    if (http) {
        sprintf(reason, "erro de rede http=%d", http);
        Tb_RankedExit(reason);
    } else if (sTbRk.msg == DRMSG_NO_CONNECTION || sTbRk.msg == DRMSG_NO_ANSWER) {
        Tb_RankedExit("erro de rede sem resposta");
    } else {
        Tb_RankedExit(fallback);
    }
}

/* A message of Ranked (DRMSG_), in English: the screens' line, translated as the others. "" none. */
static char *Tb_RkMsg(s32 m) {
    switch (m) {
    case DRMSG_SEARCHING: return "Searching for a rival...";
    case DRMSG_SEARCHING_LEVEL: return "Searching for a rival of your level...";
    case DRMSG_FOUND: return "Rival found. Connecting...";
    case DRMSG_CONFIRMED: return "Result confirmed.";
    case DRMSG_ENDED_NO_POINTS: return "Search over. No points.";
    case DRMSG_WAIT_RIVAL: return "Waiting for your rival's result.";
    case DRMSG_DISPUTED: return "The two results differ: no points.";
    case DRMSG_VOID: return "Match void: no points.";
    case DRMSG_NO_ANSWER: return "Ranked did not answer. Trying again...";
    case DRMSG_REGISTER_FAILED: return "The Ranked profile could not be made.";
    case DRMSG_PROFILE_FAILED: return "The ranking could not be updated.";
    case DRMSG_ROOM_FAILED: return "The ranked room could not be published.";
    case DRMSG_FINISH_FIRST: return "Your last ranked match is still being confirmed.";
    case DRMSG_VERSION: return "The Dragon Net service does not take this version yet.";
    case DRMSG_UPDATED: return "Profile updated.";
    case DRMSG_BUSY: return "Too many requests: wait a moment.";
    case DRMSG_LIMIT: return "Server busy (daily limit), try again later.";
    }
    return "";
}

/* The service names the tiers in Spanish (Bronce .. Maestro): in English here, then translated as the others. */
static char *Tb_RkTier(const char *server) {
    static char other[24];

    if (strcmp(server, "Bronce") == 0) {
        return "Bronze";
    }
    if (strcmp(server, "Plata") == 0) {
        return "Silver";
    }
    if (strcmp(server, "Oro") == 0) {
        return "Gold";
    }
    if (strcmp(server, "Platino") == 0) {
        return "Platinum";
    }
    if (strcmp(server, "Diamante") == 0) {
        return "Diamond";
    }
    if (strcmp(server, "Maestro") == 0) {
        return "Master";
    }
    Ps_Copy(other, server, 24);
    return other;
}

static void Tb_RankedUpdate(s32 live) {
    Pad *pad = &gPad[0];
    s32 side;

    Ps_Prompt(0, sTb->rkCur == RK_BATTLE ? "Change" : "Enter");
    Ps_Prompt(2, "Back");
    if (!live) {
        return;
    }
    Ps_Move(&sTb->rkCur, RK_COUNT);
    side = sTb->rkCur == RK_BATTLE ? Tb_Side() : 0;
    if (side != 0) {
        Snd_PlaySe(1, 0);
        sTb->rkMode = !sTb->rkMode;
        Port_SettingSave("tbo_rank_mode", sTb->rkMode);
        Port_SettingsWrite();
    } else if (pad->gamePressed & PADG_CROSS) {
        switch (sTb->rkCur) {
        case RK_SEARCH:
            if (!Tb_Vanilla(1)) { /* (strangers: the original disc's data, as a quick match) */
                break;
            }
            Snd_PlaySe(1, 1);
            Tb_RankedResetForNewSearch();
            DrRanked_Search(Port_NetNameGet(), 0); /* (teams of 3: the one ranked queue) */
            sTb->waitFrom = sTb->frames;
            Tb_SetMode(TB_RKWAIT);
            break;
        case RK_BOARD:
            Snd_PlaySe(1, 1);
            DrRanked_Board();
            Tb_SetMode(TB_BOARD);
            break;
        case RK_UPDATE:
            Snd_PlaySe(1, 1);
            DrRanked_Open(Port_NetNameGet());
            break;
        }
    } else if (pad->gamePressed & PADG_TRIANGLE) {
        Snd_PlaySe(1, 2);
        Tb_ReturnToMenu();
    }
}

/* Searching: the service pairs two players; then the first opens the room of the two (its code goes to the service)
   and the other joins with that code, as a room's search (Tb_SearchNews: the rival comes, the match starts). */
static void Tb_RankedWaitUpdate(s32 live) {
    Pad *pad = &gPad[0];

    if (sTbRk.match[0] && sTbRkCurrentMatch[0] && strcmp(sTbRk.match, sTbRkCurrentMatch) != 0) {
        if (sTb->rkLobby) Port_LobbyCancel();
        sTb->rkLobby = 0;
        sTb->rkLobbyFrom = 0;
        sTbRkJoinCode[0] = sTbRkOpenedCode[0] = sTbRkLobbyMatch[0] = '\0';
        sTbRkLobbyStartFailed = 0;
    }
    if (sTbRk.match[0]) Ps_Copy(sTbRkCurrentMatch, sTbRk.match, sizeof(sTbRkCurrentMatch));

    if (sTbRk.state == 3 && sTb->rkLobbyFrom == 0) sTb->rkLobbyFrom = sTb->frames;
    if (sTbRk.state == 3 && !sTb->found && sTb->rkLobbyFrom != 0 && sTb->frames - sTb->rkLobbyFrom >= 30 * 60) {
        int oldRoom = sTbRk.room_kept_old || sTbRk.server_code_burned;
        Tb_RankedExitForSearch(sTbRkLobbyStartFailed ? "lobby local não abriu" : "o adversário não conectou");
        Tb_RankedResetForNewSearch();
        Tb_Note(oldRoom ? "O servidor ainda devolve a sala antiga" : "O adversário não conectou");
        Tb_SetMode(TB_RANKED);
        return;
    }

    if (!sTb->found) {
        Ps_Prompt(4, "Cancel");
    }
    if (sTb->rkLobby && sTbRk.role == 2 &&
        (sTbRk.server_code_burned || (sTbRk.code[0] && Ps_Len(sTbRk.code) == CODE_LEN &&
                                      sTbRkJoinCode[0] && strcmp(sTbRk.code, sTbRkJoinCode) != 0))) {
        if (sTbRkJoinCode[0]) DrRanked_BurnLobbyCode(sTbRk.match, sTbRkJoinCode);
        Port_LobbyCancel();
        sTb->rkLobby = 0;
        sTbRkJoinCode[0] = '\0';
    }
    if (sTb->rkLobby) {
        if (sTbRk.role == 1 && sTbRkLobbyMatch[0] && strcmp(sTbRkLobbyMatch, sTbRk.match) == 0 && Port_LobbyCode()[0] != 0) {
            const char *opened = Port_LobbyCode();
            if (strcmp(opened, sTbRkOpenedCode) != 0) {
                char event[128];
                Ps_Copy(sTbRkOpenedCode, opened, sizeof(sTbRkOpenedCode));
                DrRanked_RecordLobbyCode(sTbRkLobbyMatch, opened, 1);
                DrRanked_SetRoomForMatch(sTbRkLobbyMatch, opened);
                sprintf(event, "ranked/lobby host-code match=%.32s code=%.6s", sTbRkLobbyMatch, opened);
                DrRanked_DebugLog(event);
            }
        }
        if (Tb_SearchNews()) {
            return;
        }
    } else if (sTbRk.state == 3) { /* paired */
        if (sTbRk.role == 1) {
            if (sTbRkOpenedCode[0]) {
                sTbRkHostReopened = 1;
                fprintf(stderr, "bt3: ranked host reabriu lobby match=%s previous_code=%s\n", sTbRk.match, sTbRkOpenedCode);
            }
            Ps_Copy(sTbRkLobbyMatch, sTbRk.match, sizeof(sTbRkLobbyMatch));
            Port_NetNameSet(Port_NetNameGet());
            Port_NetOptions(Port_RollCan() ? 8 : 0, -2); /* rollback when the build has it, the delay from the line */
            Port_NetSpeedSet(Port_NetSpeedStandard());
            Port_NetRulesSet(1, 1, 4); /* team3-bo3-v1: a team battle of three (DP row 1: the mark), no time limit */
            Port_SettingsWrite();
            {
                char event[96];
                sprintf(event, "ranked/lobby host-open match=%.32s", sTbRk.match);
                DrRanked_DebugLog(event);
            }
            if (Port_LobbyStartCode(1, "") >= 0) {
                sTbRkLobbyStartFailed = 0;
                sTb->rkLobby = 1;
                sTb->host = 1;
                sTb->rkLobbyFrom = sTb->frames;
            } else {
                sTbRkLobbyStartFailed = 1;
            }
        } else if (sTbRk.role == 2 && Ps_Len(sTbRk.code) == CODE_LEN) {
            Ps_Copy(sTbRkLobbyMatch, sTbRk.match, sizeof(sTbRkLobbyMatch));
            Port_NetNameSet(Port_NetNameGet());
            Port_NetOptions(-1, -1); /* joining: the host's choices arrive with its answer */
            {
                char event[128];
                sprintf(event, "ranked/lobby guest-join match=%.32s code=%.6s", sTbRk.match, sTbRk.code);
                DrRanked_DebugLog(event);
            }
            if (Port_LobbyStartCode(0, sTbRk.code) >= 0) {
                sTbRkLobbyStartFailed = 0;
                sTb->rkLobby = 1;
                sTb->host = 0;
                sTb->rkLobbyFrom = sTb->frames;
                Ps_Copy(sTbRkJoinCode, sTbRk.code, sizeof(sTbRkJoinCode));
                DrRanked_RecordLobbyCode(sTbRk.match, sTbRk.code, 0);
            } else {
                sTbRkLobbyStartFailed = 1;
            }
        }
        if (sTb->rkLobby) {
            sTb->waitBack = TB_RANKED;
            sTb->ended = Port_NetSessionsEnded();
        }
    } else if (sTb->modeT > 30 && (sTbRk.state < 0 || (sTbRk.state == 0 && !sTbRk.searching))) { /* the search ended */
        int oldRoom = sTbRk.room_kept_old || sTbRk.server_code_burned;
        Tb_RankedExitForSearch("busca encerrada pelo servidor");
        Tb_RankedResetForNewSearch();
        if (oldRoom) Tb_Note("O servidor ainda devolve a sala antiga");
        Tb_SetMode(TB_RANKED);
        return;
    }
    if (!live || sTb->found) {
        return;
    }
    if (pad->gamePressed & (PADG_CIRCLE | PADG_TRIANGLE)) {
        Snd_PlaySe(1, 2);
        Tb_RankedExit("cancelamento pendente no servidor");
        Tb_RankedResetForNewSearch();
        Tb_ReturnToMenu();
    }
}

static void Tb_BoardUpdate(s32 live) {
    Pad *pad = &gPad[0];

    Ps_Prompt(0, "Update");
    Ps_Prompt(2, "Back");
    if (!live) {
        return;
    }
    if (pad->gamePressed & PADG_CROSS) {
        Snd_PlaySe(1, 1);
        if (sTbCommunityBoard) Bt3Profile_Board(); else DrRanked_Board();
    } else if (pad->gamePressed & PADG_TRIANGLE) {
        Snd_PlaySe(1, 2);
        if (sTbCommunityBoard) {
            sTbCommunityBoard = 0;
            Tb_ReturnToMenu();
        } else {
            Tb_SetMode(sBoardFromProfile ? TB_PROFILE : TB_RANKED);
        }
        sBoardFromProfile = 0;
    }
}

/* ---------------------------------------------------------------------------------------------- the hub */
static void Tb_HubUpdate(s32 live) {
    Pad *pad = &gPad[0];

    s32 row = Tb_HubRow(sTb->hubCur), side;
    s32 small = sTb->hubCur == HUB_LANG;
    int min = 0;
    int latest = 0;

    if (!sTb->oldTold && Port_LobbyRelease(&min, &latest) < min) { /* (the service's answer to hello: PortTbo_Run) */
        sTb->oldTold = 1;
        Tb_Say("Update available. Online servers are unreachable until you update.");
    }

    Ps_Prompt(0, small ? "Change" : "Choose");
    Ps_Prompt(2, "Back");
    if (!live) {
        return;
    }
    Tb_CrossOff(); /* (CrossPlay's service is its page's alone) */
    if (Ps_Move(&row, HUB_ROWS)) {
        sTb->hubCur = sTbHubOrder[row];
        if (sTb->hubCur >= 0 && sTb->hubCur < HUB_ITEMS) sTb->hubAction = 0;
        small = sTb->hubCur == HUB_LANG;
    }
    side = small ? Tb_Side() : 0;
    if (side != 0 && sTb->hubCur == HUB_LANG) {
        Snd_PlaySe(1, 0);
        Tb_LangSet((sTb->lang + side + 3) % 3);
        Port_SettingSave("tbo_lang", sTb->lang);
        Port_SettingsWrite();
    } else if (small) {
        if (pad->gamePressed & PADG_TRIANGLE) {
            Snd_PlaySe(1, 2);
            sTb->leaving = 1;
            ColorFade_StartOut(0, 0, 0, 0x14);
        }
    } else if (pad->gamePressed & PADG_CROSS) {
        switch (sTb->hubCur) {
        case HUB_FRIENDLY:
        case HUB_TAG:
            if (sTb->hubCur == HUB_TAG && !sTb->tagAvailable) {
                Snd_PlaySe(1, 2);
                Tb_Note(sTb->lang == 1 ? "Ative o mod Tag Team no launcher" : sTb->lang == 2 ? "Activa el mod Tag Team en el launcher" : "Enable the Tag Team mod in the launcher");
            } else {
                sTb->subTab = sTb->hubCur;
                sTb->subCur = 0;
                Snd_PlaySe(1, 1);
                Tb_SetMode(TB_SUBMENU);
            }
            break;
        case HUB_RANKED:
            Snd_PlaySe(1, 1);
            DrRanked_Open(Port_NetNameGet());
            sTb->rkCur = RK_SEARCH;
            Tb_SetMode(TB_RANKED);
            break;
        case HUB_LEADERBOARD:
            sTb->subTab = -1;
            sTbCommunityBoard = 1;
            Snd_PlaySe(1, 1);
            Bt3Profile_Save(Port_NetNameGet(), sTbFlags[sTbCommunityFlag]);
            Bt3Profile_Board();
            Tb_SetMode(TB_BOARD);
            break;
        case HUB_QUICK:
            Snd_PlaySe(1, 1);
            sTb->qkCur = 2;
            sTb->asked = sTb->frames - 100000;
            Tb_SetMode(TB_QUICK);
            break;
        case HUB_LOBBY:
            Snd_PlaySe(1, 1);
            sTb->crCur = CR_OPEN;
            Tb_SetMode(TB_CREATE);
            break;
        case HUB_2V2:
            Snd_PlaySe(1, 1);
            sQ2Cur = 0;
            Tb_SetMode(TB_Q22);
            break;
        case HUB_ROOM:
            Snd_PlaySe(1, 1);
            sRmCur = 2;
            Tb_SetMode(TB_ROOM);
            break;
        case HUB_CROSS:
            Snd_PlaySe(1, 1);
            sCxCur = 1;
            Tb_CrossOn();
            sTb->asked = sTb->frames - 100000;
            Tb_SetMode(TB_CROSS);
            break;
        case HUB_JOIN:
            Snd_PlaySe(1, 1);
            sTbJoinBack = TB_HUB;
            sTb->code[0] = 0;
            sTb->codeLen = 0;
            sTb->keyCol = 0;
            sTb->keyRow = 0;
            Tb_SetMode(TB_JOIN);
            break;
        case HUB_PROFILE:
            Snd_PlaySe(1, 1);
            sTb->prCur = 0;
            sBoardFromProfile = 0;
            if (DrNet_Mode() == 0) { /* (the card and the three best, asked once as the page opens) */
                DrRanked_Open(Port_NetNameGet());
                DrRanked_Board();
            }
            Tb_SetMode(TB_PROFILE);
            break;
        default:
            Snd_PlaySe(1, 2);
            Tb_Note("NOT OPEN YET: IT NEEDS MORE FROM THE MATCHMAKING SERVICE");
            break;
        }
    } else if (pad->gamePressed & PADG_TRIANGLE) {
        Snd_PlaySe(1, 2);
        sTb->leaving = 1;
        ColorFade_StartOut(0, 0, 0, 0x14);
    }
}

static void Tb_SubmenuUpdate(s32 live) {
    Pad *pad = &gPad[0];
    s32 count = sTb->subTab == HUB_FRIENDLY || sTb->subTab == HUB_TAG ? 3 : 1;
    Ps_Prompt(0, Tb_Tri("Select", "Selecionar", "Elegir")); Ps_Prompt(2, "Back");
    if (!live) return;
    Ps_Move(&sTb->subCur, count);
    if (pad->gamePressed & PADG_TRIANGLE) {
        Snd_PlaySe(1, 2); Tb_SetMode(TB_HUB); return;
    }
    if (!(pad->gamePressed & PADG_CROSS)) return;
    Snd_PlaySe(1, 1);
    if (sTb->subTab == HUB_FRIENDLY || sTb->subTab == HUB_TAG) {
        if (sTb->subTab == HUB_TAG) sTb->battle = 1;
        if (sTb->subCur == 0) {
            sTb->queue = sTb->subTab == HUB_TAG ? 1 : 0;
            sTb->qkCur = 2; sTb->asked = sTb->frames - 100000;
            Tb_SetMode(TB_QUICK);
        } else if (sTb->subCur == 1) {
            Tb_LobbyCreate(1);
        } else {
            sTb->code[0] = 0; sTb->codeLen = 0;
            sTb->keyCol = 0; sTb->keyRow = 0;
            Tb_SetMode(TB_JOIN);
        }
    } else if (sTb->subTab == HUB_RANKED) {
        sTb->rkCur = RK_SEARCH;
        sTb->rkLobby = 0;
        sTb->found = 0;
        sTb->waitFrom = sTb->frames;
        Tb_SetMode(TB_RANKED);
    } else if (sTb->subTab == HUB_LEADERBOARD) {
        sTbCommunityBoard = 1;
        Bt3Profile_Save(Port_NetNameGet(), sTbFlags[sTbCommunityFlag]);
        Bt3Profile_Board();
        Tb_SetMode(TB_BOARD);
    }
}

static void Tb_FlagUpdate(s32 live) {
    Pad *pad = &gPad[0];
    Ps_Prompt(0, Tb_Tri("Select", "Selecionar", "Elegir")); Ps_Prompt(2, "Back");
    if (!live) return;
    if (Ps_Move(&sTb->subCur, 32)) Snd_PlaySe(1, 0);
    if (sTb->subCur < sTb->flagTop) sTb->flagTop = sTb->subCur;
    if (sTb->subCur >= sTb->flagTop + 7) sTb->flagTop = sTb->subCur - 6;
    if (pad->gamePressed & PADG_TRIANGLE) {
        Snd_PlaySe(1, 2);
        Tb_SetMode(TB_PROFILE);
        return;
    }
    if (!(pad->gamePressed & PADG_CROSS)) return;
    Snd_PlaySe(1, 1);
    sTbCommunityFlag = sTb->subCur;
    Port_SettingSave("tbo_flag_index", sTbCommunityFlag);
    Port_SettingSave("bt3_flag", Tb_FlagLegacyIndex(sTbCommunityFlag));
    Port_SettingsWrite();
    Bt3Profile_Save(Port_NetNameGet(), sTbFlags[sTbCommunityFlag]);
    Tb_SetMode(TB_PROFILE);
}

/* ---------------------------------------------------------------------------------------------- New Lobby */
/* Two ways to open a lobby: Open Lobby (a code from the matchmaking service, for the others' Join) and Host by
   Address (on this PC's port, for their Join by Address). Its rules are set on its page; it begins with the last
   ones its owner set there. */
static void Tb_CreateUpdate(s32 live) {
    Pad *pad = &gPad[0];
    s32 side;

    Ps_Prompt(3, "Change");
    Ps_Prompt(0, sTb->crCur == CR_OPEN ? "Open Lobby" : "Host by Address");
    Ps_Prompt(2, "Back");
    if (!live) {
        return;
    }
    Ps_Move(&sTb->crCur, CR_COUNT);
    side = Ps_Side();
    if (sTb->crCur == CR_ADDR && (pad->gameRepeat & (PADG_R1 | PADG_L1))) { /* the port in hundreds */
        side = (pad->gameRepeat & PADG_R1) ? 100 : -100;
    }
    if (side != 0 && sTb->crCur == CR_ADDR) {
        sTb->port = Ps_Wrap(sTb->port + side, 1024, 65535);
        Snd_PlaySe(1, 0);
    }
    if (pad->gamePressed & (PADG_CROSS | PADG_START)) {
        Tb_LobbyCreate(sTb->crCur == CR_OPEN);
    } else if (pad->gamePressed & PADG_TRIANGLE) {
        Snd_PlaySe(1, 2);
        Tb_SaveChoices();
        Tb_ReturnToMenu();
    }
}

/* ---------------------------------------------------------------------------------------------- the keypads */
/* A pad keypad: rows of nine keys and, under them, a row or two of wide buttons, each over a run of the columns. Up /
   down / left / right move, cross presses; circle switches the PC keyboard to typing and back. A blank key (' ') is
   not there: drawn as nothing, and the cursor does not stop on it. */
typedef struct TbKeyBtn {
    char *label;
    s32 c0;
    s32 c1;
    s32 act; /* TB_KEY_ */
    s32 row; /* 0 the first row of buttons, 1 the second */
} TbKeyBtn;
#define TB_KEY_DELETE 1
#define TB_KEY_OK 2
#define TB_KEY_CASE 3
#define TB_KEY_SPACE 4
#define TB_KEY_PASTE 5
#define TB_KEY_ADDR 7

#define JOIN_BTN_OK 2 /* (sTbJoinBtn's JOIN: where the cursor goes once the code is full) */
/* Join's keys as the template lays them out (port_tbo_look.inc): four rows, DELETE and JOIN on the last */
#define TL_JOIN_ROWS 4
#define TL_JOIN_DELETE 6
#define TL_JOIN_OK 8
static s32 Tl_JoinPad(void);
static const TbKeyBtn sTbJoinBtn[4] = {{"DELETE", 0, 2, TB_KEY_DELETE, 0}, {"PASTE", 3, 5, TB_KEY_PASTE, 0}, {"JOIN", 6, 8, TB_KEY_OK, 0},
                                       {"BY ADDRESS", 0, 8, TB_KEY_ADDR, 1}};
static const TbKeyBtn sTbNameBtn[4] = {{"Aa", 0, 1, TB_KEY_CASE}, {"SPACE", 2, 4, TB_KEY_SPACE}, {"DELETE", 5, 6, TB_KEY_DELETE}, {"DONE", 7, 8, TB_KEY_OK}};
#define ADDR_BTN_OK 2
static const TbKeyBtn sTbAddrBtn[3] = {{"DELETE", 0, 2, TB_KEY_DELETE}, {"PASTE", 3, 5, TB_KEY_PASTE}, {"JOIN", 6, 8, TB_KEY_OK}};
#define NAME_ROWS 5
static char sTbNameKeys[2][NAME_ROWS][KEY_COLS + 1] = {{"ABCDEFGHI", "JKLMNOPQR", "STUVWXYZ0", "123456789", "-_.!?#&*+"},
                                                     {"abcdefghi", "jklmnopqr", "stuvwxyz0", "123456789", "-_.!?#&*+"}};
/* Join by Address: the digits, the dot and the colon first (an address and its port, "192.168.1.20:7000"), then the
   letters of a host name. */
static char sTbAddrKeys[ADDR_ROWS][KEY_COLS + 1] = {"123456789", "0.:-abcde", "fghijklmn", "opqrstuvw", "xyz      "};

/* The rows of buttons a keypad has. */
static s32 Tb_BtnRows(const TbKeyBtn *b, s32 nb) {
    s32 rows = 1;
    s32 k;

    for (k = 0; k < nb; k++) {
        if (b[k].row + 1 > rows) {
            rows = b[k].row + 1;
        }
    }
    return rows;
}

/* The button of row `row` over column `col` (the row's first if none is). */
static s32 Tb_BtnAt(const TbKeyBtn *b, s32 nb, s32 row, s32 col) {
    s32 first = -1;
    s32 k;

    for (k = 0; k < nb; k++) {
        if (b[k].row != row) {
            continue;
        }
        if (first < 0) {
            first = k;
        }
        if (col >= b[k].c0 && col <= b[k].c1) {
            return k;
        }
    }
    return first < 0 ? 0 : first;
}

/* The next (dir 1) or the one before (-1) button of the same row. */
static s32 Tb_BtnStep(const TbKeyBtn *b, s32 nb, s32 k, s32 dir) {
    s32 j = k;

    do {
        j = (j + dir + nb) % nb;
    } while (b[j].row != b[k].row);
    return j;
}

/* The cursor's moves. Returns 0, a key's letter, or -(TB_KEY_) for a button, when cross is pressed. */
static s32 Tb_PadUpdate(s32 rows, char (*keys)[KEY_COLS + 1], const TbKeyBtn *b, s32 nb) {
    Pad *pad = &gPad[0];
    s32 all = rows + Tb_BtnRows(b, nb);
    s32 dir = 0;

    if (sTb->keyRow >= rows) { /* a row of buttons: a step goes to the next button */
        s32 k = Tb_BtnAt(b, nb, sTb->keyRow - rows, sTb->keyCol);

        if (pad->gameRepeat & (PADG_RIGHT | PADG_RIGHT2)) {
            sTb->keyCol = b[Tb_BtnStep(b, nb, k, 1)].c0;
            Snd_PlaySe(1, 0);
        } else if (pad->gameRepeat & (PADG_LEFT | PADG_LEFT2)) {
            sTb->keyCol = b[Tb_BtnStep(b, nb, k, -1)].c0;
            Snd_PlaySe(1, 0);
        }
    } else if (pad->gameRepeat & (PADG_RIGHT | PADG_RIGHT2)) {
        sTb->keyCol = (sTb->keyCol + 1) % KEY_COLS;
        dir = 1;
        Snd_PlaySe(1, 0);
    } else if (pad->gameRepeat & (PADG_LEFT | PADG_LEFT2)) {
        sTb->keyCol = (sTb->keyCol + KEY_COLS - 1) % KEY_COLS;
        dir = -1;
        Snd_PlaySe(1, 0);
    }
    if (pad->gameRepeat & (PADG_DOWN | PADG_DOWN2)) {
        sTb->keyRow = (sTb->keyRow + 1) % all;
        Snd_PlaySe(1, 0);
    } else if (pad->gameRepeat & (PADG_UP | PADG_UP2)) {
        sTb->keyRow = (sTb->keyRow + all - 1) % all;
        Snd_PlaySe(1, 0);
    }
    if (sTb->keyRow >= rows) {
        sTb->keyCol = b[Tb_BtnAt(b, nb, sTb->keyRow - rows, sTb->keyCol)].c0;
    } else {
        s32 n;

        for (n = 0; n < KEY_COLS && keys[sTb->keyRow][sTb->keyCol] == ' '; n++) { /* (off a blank key: on along a step, else back) */
            sTb->keyCol = dir > 0 ? (sTb->keyCol + 1) % KEY_COLS : sTb->keyCol > 0 ? sTb->keyCol - 1 : KEY_COLS - 1;
        }
    }
    if (pad->gamePressed & PADG_CROSS) {
        return sTb->keyRow < rows ? (u8)keys[sTb->keyRow][sTb->keyCol] : -b[Tb_BtnAt(b, nb, sTb->keyRow - rows, sTb->keyCol)].act;
    }
    return 0;
}

/* Draws a keypad at (x, y), `step` from row to row: its keys, the cursor and the buttons' rows. */
static void Tb_Keypad(f32 x, f32 y, s32 rows, char (*keys)[KEY_COLS + 1], const TbKeyBtn *b, s32 nb, f32 step) {
    char one[2] = {0, 0};
    s32 r;
    s32 c;
    s32 k;
    f32 by = y + step * (f32)rows + 4.0f;

    for (r = 0; r < rows; r++) {
        for (c = 0; c < KEY_COLS; c++) {
            f32 kx = x + 36.0f * (f32)c;
            f32 ky = y + step * (f32)r;
            s32 on = r == sTb->keyRow && c == sTb->keyCol;

            if (keys[r][c] == ' ') {
                continue;
            }
            if (on) {
                Ps_Pill(TBO_KIT_SEL, kx - 2.0f, ky - 2.0f, kx + 34.0f, ky + 30.0f, 0x80);
            } else {
                Ps_Pill(TBO_KIT_BAR, kx, ky, kx + 32.0f, ky + 28.0f, 0x80);
            }
            one[0] = keys[r][c];
            Ps_Align(1);
            Ps_Text(kx + 16.0f, Ps_TextTop(ky + 14.0f, 0.72f), one, 0.72f, 0.0f, on ? 1 : 0);
            Ps_Align(0);
        }
    }
    for (k = 0; k < nb; k++) {
        f32 x0 = x + 36.0f * (f32)b[k].c0;
        f32 x1 = x + 36.0f * (f32)b[k].c1 + 32.0f;
        f32 y0 = by + step * (f32)b[k].row;
        s32 on = sTb->keyRow == rows + b[k].row && sTb->keyCol >= b[k].c0 && sTb->keyCol <= b[k].c1;

        /* (JOIN and DONE as the others: gold is the one the cursor is on) */
        Ps_Pill(on ? TBO_KIT_SEL : TBO_KIT_BAR, x0, y0, x1, y0 + 28.0f, 0x80);
        Ps_Align(1);
        Ps_Text((x0 + x1) * 0.5f, Ps_TextTop(y0 + 14.0f, 0.6f), b[k].label, 0.6f, x1 - x0 - 12.0f, on ? 1 : 0);
        Ps_Align(0);
    }
}

/* ---------------------------------------------------------------------------------------------- Join */
static void Tb_CodeAdd(s32 c) {
    if (c >= 'a' && c <= 'z') {
        c -= 'a' - 'A';
    }
    if (((c >= 'A' && c <= 'Z') || (c >= '0' && c <= '9')) && sTb->codeLen < CODE_LEN) {
        sTb->code[sTb->codeLen++] = (char)c;
        sTb->code[sTb->codeLen] = 0;
        Snd_PlaySe(1, 0);
    }
}

static void Tb_CodeBack(void) {
    if (sTb->codeLen > 0) {
        sTb->code[--sTb->codeLen] = 0;
        Snd_PlaySe(1, 2);
    }
}

static void Tb_JoinTry(void) {
    if (sTb->codeLen == CODE_LEN) {
        Snd_PlaySe(1, 1);
        Tb_BeginSearch();
    } else {
        Snd_PlaySe(1, 2);
        Tb_Note("A LOBBY'S CODE HAS SIX LETTERS AND NUMBERS");
    }
}

static void Tb_AddrOpen(void) {
    Snd_PlaySe(1, 1);
    sTb->keyRow = 0;
    sTb->keyCol = 0;
    if (sTb->addrLen > 0) { /* (the address of last time is there: the cursor on JOIN) */
        sTb->keyRow = ADDR_ROWS;
        sTb->keyCol = sTbAddrBtn[ADDR_BTN_OK].c0;
    }
    Tb_SetMode(TB_ADDR);
}

static void Tb_JoinUpdate(s32 live) {
    Pad *pad = &gPad[0];
    s32 c;

    Ps_Prompt(0, "Type");
    Ps_Prompt(1, "Delete");
    Ps_Prompt(2, "Back");
    if (!live) {
        return;
    }
    while (sTb->typing && (c = Port_TextRead()) != 0) { /* the PC keyboard: letters, backspace, enter, escape */
        if (c == 13) {
            Tb_JoinTry();
            return;
        } else if (c == 27) { /* Esc: back, as triangle */
            Snd_PlaySe(1, 2);
            Tb_SetMode(sTbJoinBack);
            return;
        } else if (c == 8) {
            Tb_CodeBack();
        } else {
            Tb_CodeAdd(c);
            if (sTb->codeLen == CODE_LEN) { /* full (typed or pasted): the cursor goes to JOIN */
                sTb->keyRow = TL_JOIN_ROWS - 1;
                sTb->keyCol = TL_JOIN_OK;
            }
        }
    }
    c = Tl_JoinPad(); /* (the template's keys; R1 pastes, L1 By Address) */
    if (c > 0) {
        Tb_CodeAdd(c);
        if (sTb->codeLen == CODE_LEN) { /* full: the cursor goes to JOIN */
            sTb->keyRow = TL_JOIN_ROWS - 1;
            sTb->keyCol = TL_JOIN_OK;
        }
    } else if (c == -TB_KEY_PASTE) { /* the copied code in place of what is typed (it comes with the next frames) */
        sTb->codeLen = 0;
        sTb->code[0] = 0;
        Snd_PlaySe(1, 1);
        PortTbo_Paste();
    } else if (c == -TB_KEY_DELETE) {
        Tb_CodeBack();
    } else if (c == -TB_KEY_ADDR) {
        Tb_AddrOpen();
    } else if (c == -TB_KEY_OK || (pad->gamePressed & PADG_START)) {
        Tb_JoinTry();
    } else if (pad->gamePressed & PADG_SQUARE) {
        Tb_CodeBack();
    } else if (pad->gamePressed & PADG_TRIANGLE) {
        Snd_PlaySe(1, 2);
        Tb_SetMode(sTbJoinBack);
    }
}

/* ---------------------------------------------------------------------------------------------- Join by Address */
/* The lobby owner's address and port, as Dragon Net Battle's Join tab took them: typed on the keypad (or the PC
   keyboard, or pasted), then JOIN (Tb_AddrJoin). The owner opens it with New Lobby's Host by Address. */
static void Tb_AddrAdd(s32 c) {
    if (c >= 'A' && c <= 'Z') {
        c += 'a' - 'A';
    }
    if (((c >= 'a' && c <= 'z') || (c >= '0' && c <= '9') || c == '.' || c == ':' || c == '-') && sTb->addrLen < ADDR_LEN) {
        sTb->addr[sTb->addrLen++] = (char)c;
        sTb->addr[sTb->addrLen] = 0;
        Snd_PlaySe(1, 0);
    }
}

static void Tb_AddrBack(void) {
    if (sTb->addrLen > 0) {
        sTb->addr[--sTb->addrLen] = 0;
        Snd_PlaySe(1, 2);
    }
}

static void Tb_AddrUpdate(s32 live) {
    Pad *pad = &gPad[0];
    s32 c;

    Ps_Prompt(0, "Enter");
    Ps_Prompt(1, "Delete");
    Ps_Prompt(2, "Back");
    if (!live) {
        return;
    }
    while (sTb->typing && (c = Port_TextRead()) != 0) { /* the PC keyboard: an address, backspace, enter, escape */
        if (c == 13) {
            Tb_AddrJoin();
            return;
        } else if (c == 27) {
            Snd_PlaySe(1, 2);
            Tb_SetMode(TB_JOIN);
            return;
        } else if (c == 8) {
            Tb_AddrBack();
        } else {
            Tb_AddrAdd(c);
        }
    }
    c = Tb_PadUpdate(ADDR_ROWS, sTbAddrKeys, sTbAddrBtn, 3);
    if (c > 0) {
        Tb_AddrAdd(c);
    } else if (c == -TB_KEY_PASTE) { /* the copied address in place of what is typed (it comes with the next frames) */
        sTb->addrLen = 0;
        sTb->addr[0] = 0;
        Snd_PlaySe(1, 1);
        PortTbo_PasteText();
    } else if (c == -TB_KEY_DELETE) {
        Tb_AddrBack();
    } else if (c == -TB_KEY_OK || (pad->gamePressed & PADG_START)) {
        Tb_AddrJoin();
    } else if (pad->gamePressed & PADG_SQUARE) {
        Tb_AddrBack();
    } else if (pad->gamePressed & PADG_TRIANGLE) {
        Snd_PlaySe(1, 2);
        Tb_SetMode(TB_JOIN);
    }
}

/* ---------------------------------------------------------------------------------------------- Profile */
static void Tb_ProfileUpdate(s32 live) {
    static char sFlagPrompt[32];
    Pad *pad = &gPad[0];

    Ps_Copy(sFlagPrompt, Tb_Fmt("Flag"), sizeof(sFlagPrompt));
    Ps_Prompt(0, "Type Name");
    Ps_Prompt(4, sFlagPrompt);
    if (DrNet_Mode() == 0) { /* the card's numbers are Ranked's (Android + Switch) */
        DrRanked_Poll(&sTbRk);
        Ps_Prompt(1, "Full Ranking");
    }
    Ps_Prompt(2, "Back");
    if (!live) {
        return;
    }
    if (DrNet_Mode() == 0 && (pad->gamePressed & PADG_SQUARE)) {
        Snd_PlaySe(1, 1);
        DrRanked_Board();
        sBoardFromProfile = 1;
        Tb_SetMode(TB_BOARD);
        return;
    }
    Ps_Move(&sTb->prCur, PR_COUNT);
    if ((pad->gamePressed & PADG_CROSS) && sTb->prCur == PR_NAME) {
        Snd_PlaySe(1, 1);
        Ps_Copy(sTb->typed, Port_NetNameGet(), 20);
        sTb->typedLen = Ps_Len(sTb->typed);
        Tb_SetMode(TB_NAME);
        sTb->keyRow = 0;
        sTb->keyCol = 0;
    } else if (pad->gamePressed & PADG_CIRCLE) {
        Snd_PlaySe(1, 1);
        sTb->subCur = sTbCommunityFlag;
        sTb->flagTop = sTbCommunityFlag > 6 ? sTbCommunityFlag - 6 : 0;
        Tb_SetMode(TB_FLAGS);
    } else if (pad->gamePressed & PADG_TRIANGLE) {
        Snd_PlaySe(1, 2);
        Tb_SaveChoices();
        Tb_SetMode(TB_HUB);
    }
}

/* Whether a character is one of the name keypad's (or a space): what the keyboard types into a name too, so a name
   has only letters the game's font has, and the two ways of typing give the same names. */
static s32 Tb_NameKey(s32 c) {
    s32 r;
    s32 k;

    if (c == ' ') {
        return 1;
    }
    for (r = 0; r < NAME_ROWS; r++) {
        for (k = 0; k < KEY_COLS; k++) {
            if (sTbNameKeys[0][r][k] == c || sTbNameKeys[1][r][k] == c) {
                return 1;
            }
        }
    }
    return 0;
}

static void Tb_NameAdd(s32 c) {
    if (Tb_NameKey(c) && sTb->typedLen < 16) {
        sTb->typed[sTb->typedLen++] = (char)c;
        sTb->typed[sTb->typedLen] = 0;
        Snd_PlaySe(1, 0);
    }
}

static void Tb_NameBack(void) {
    if (sTb->typedLen > 0) {
        sTb->typed[--sTb->typedLen] = 0;
        Snd_PlaySe(1, 2);
    }
}

static void Tb_NameUpdate(s32 live) {
    Pad *pad = &gPad[0];
    s32 c;
    s32 done = 0;

    Ps_Prompt(0, "Enter");
    Ps_Prompt(1, "Delete");
    Ps_Prompt(2, "Cancel");
    if (!live) {
        return;
    }
    while (sTb->typing && (c = Port_TextRead()) != 0) {
        if (c == 13) {
            done = 1;
        } else if (c == 27) { /* Esc: cancel, as triangle */
            done = -1;
            break;
        } else if (c == 8) {
            Tb_NameBack();
        } else {
            Tb_NameAdd(c);
        }
    }
    if (!done) {
        c = Tb_PadUpdate(NAME_ROWS, sTbNameKeys[sTb->lower], sTbNameBtn, 4);
        if (c > 0) {
            Tb_NameAdd(c);
        } else if (c == -TB_KEY_SPACE) {
            Tb_NameAdd(' ');
        } else if (c == -TB_KEY_CASE) {
            sTb->lower = !sTb->lower;
            Snd_PlaySe(1, 0);
        } else if (c == -TB_KEY_DELETE || (pad->gamePressed & PADG_SQUARE)) {
            Tb_NameBack();
        } else if (c == -TB_KEY_OK || (pad->gamePressed & PADG_START)) {
            done = 1;
        } else if (pad->gamePressed & PADG_TRIANGLE) {
            done = -1;
        }
    }
    if (done == 1) {
        while (sTb->typedLen > 0 && sTb->typed[sTb->typedLen - 1] == ' ') {
            sTb->typed[--sTb->typedLen] = 0;
        }
        if (sTb->typedLen > 0) {
            Port_NetNameSave(sTb->typed);
            Tb_Note("SAVED: YOUR RIVALS WILL SEE THIS NAME");
        }
        Snd_PlaySe(1, 1);
        Tb_SetMode(TB_PROFILE);
    } else if (done == -1) {
        Snd_PlaySe(1, 2);
        Tb_SetMode(TB_PROFILE);
    }
}

/* ---------------------------------------------------------------------------------------------- what is drawn */
/* ---------------------------------------------------------------------------------------------- the pictures */
/* (how a screen draws: menu/port_screen.c) */


/* The left of the crest and the title: in line with the bars, but on the screen. */
static f32 Tb_TitleLeft(void) {
    return Ps_Left() + 14.0f; /* (by the window's left edge: on a wide phone the list keeps to the left, beside Raditz) */
}

/* The tournament grounds over the whole window: the middle of the 16:9 picture, as wide as the window is. */
static void Tb_Backdrop(void) {
    f32 aspect = (f32)Port_PageAspectMilli() / 1000.0f;
    f32 pic = Ps_PicW(TBO_BG) / Ps_PicH(TBO_BG);
    f32 u = aspect < pic ? aspect / pic : 1.0f;
    f32 v = aspect < pic ? 1.0f : pic / aspect;

    Ps_SpriteScreen(TBO_BG, 0.0f, 0.0f, 512.0f, 448.0f, 0.5f - u * 0.5f, 0.5f - v * 0.5f, 0.5f + u * 0.5f, 0.5f + v * 0.5f, PS_PLAIN, 0x80);
}

/* Raditz, from the waist up (a film: gs_draw.c), large, on the right, always in the same place: his waist at the foot of the screen,
   floating a little (a slow rise and fall, as the title's). `dx` moves him right (a page going off). */
#define TB_TALK_TOP 320.0f    /* the talk box (Tb_DrawTalk): its top edge, */
#define TB_TALK_BOTTOM 408.0f /* its bottom (the buttons under it, at 425), */
#define TB_TALK_WIDE 400.0f   /* its width, from the list's left */
#define TB_ABOVE_TALK (TB_TALK_TOP - 4.0f) /* where a window beside it ends */
#define TB_RADITZ_X 420.0f    /* his middle, at the least */
#define TB_RADITZ_RIGHT 157.0f /* his middle, this far from the window's right edge (the approved previews, 04/12: the
                                  fighter of tbo/ui/raditz.mpg down to the knees, the whole height of the screen) */
#define TB_RADITZ_TOP 4.0f    /* the top of his picture (his hair starts a little lower) */
static void Tb_RaditzBust(f32 dx) {
    f32 h = 452.0f - TB_RADITZ_TOP; /* (down to the foot of the screen, and a little under it: he floats up and down) */
    f32 w = h * Ps_PicW(TBO_RADITZ_BUST) / Ps_PicH(TBO_RADITZ_BUST) * 0.857f;
    f32 in = sTbRadT >= 40 ? 0.0f : 1.0f - (f32)sTbRadT / 40.0f; /* (from the right, as the rows come from the left) */
    f32 mid = 512.0f - Ps_Left() - TB_RADITZ_RIGHT; /* (by the right edge: between the windows and the edge on a wide phone) */
    f32 x = (mid > TB_RADITZ_X ? mid : TB_RADITZ_X) + dx + 420.0f * in * in * in;
    f32 y = TB_RADITZ_TOP + 3.0f * sinf((f32)sTb->frames * 0.04f);

    Ps_Sprite(TBO_RADITZ_BUST, x - w * 0.5f, y, x + w * 0.5f, y + h, 0.0f, 0.0f, 1.0f, 1.0f, PS_PLAIN, 0x80); /* (moving: raditz.mpg) */
}

/* The host of a page: Raditz, whatever the page asked for (the announcer's poses: hosts_*.png, kept for the PC's look).
   The pages' hosts stand on the box's line (feet 350): there he is the bust, in his one place; one page has him small
   in its window (Tb_DrawBlock). */
static void Tb_Hosts(s32 pose, f32 cx, f32 feet, f32 height) {
    (void)pose;
    if (feet >= 300.0f) {
        Tb_RaditzBust(0.0f);
    } else {
        Ps_Stand(TBO_RADITZ, cx, feet, height, 0x80);
    }
}

/* The Dragon Radar of the search: its glass, its grid, the sweeping line, a few dragon balls blinking. */
static void Tb_Radar(f32 cx, f32 cy, f32 r) {
    f32 rx = r * 0.857f;
    f32 sweep = (f32)sTb->frames * 0.06f;
    s32 k;

    Ps_Disc(cx, cy, r + 10.0f, Ps_Rgba(0xD8, 0xDC, 0xE4, 0x80), Ps_Rgba(0x70, 0x78, 0x88, 0x80)); /* the casing */
    Ps_Disc(cx, cy, r + 3.0f, Ps_Rgba(0x20, 0x30, 0x28, 0x80), Ps_Rgba(0x10, 0x18, 0x14, 0x80));
    Ps_Disc(cx, cy, r, Ps_Rgba(0x40, 0xC8, 0x60, 0x80), Ps_Rgba(0x10, 0x60, 0x28, 0x80));    /* the glass */
    for (k = -3; k <= 3; k++) {                                                                  /* the grid */
        f32 t = (f32)k / 3.5f;
        f32 half = sqrtf(1.0f - t * t);

        Ps_Rect(cx + t * rx - 0.6f, cy - half * r, cx + t * rx + 0.6f, cy + half * r, Ps_Rgba(0x90, 0xFF, 0xA0, 0x50), Ps_Rgba(0x90, 0xFF, 0xA0, 0x50));
        Ps_Rect(cx - half * rx, cy + t * r - 0.6f, cx + half * rx, cy + t * r + 0.6f, Ps_Rgba(0x90, 0xFF, 0xA0, 0x50), Ps_Rgba(0x90, 0xFF, 0xA0, 0x50));
    }
    for (k = 0; k < 10; k++) { /* the sweep: a wedge that fades behind the line */
        f32 a0 = sweep - (f32)(k + 1) * 0.07f;
        f32 a1 = sweep - (f32)k * 0.07f;
        s32 al = 0x60 - k * 6;

        Ps_Quad(cx, cy, cx, cy, cx + cosf(a0) * rx, cy + sinf(a0) * r, cx + cosf(a1) * rx, cy + sinf(a1) * r, Ps_Rgba(0xD0, 0xFF, 0xC0, al),
                Ps_Rgba(0xD0, 0xFF, 0xC0, al), Ps_Rgba(0xD0, 0xFF, 0xC0, al / 2), Ps_Rgba(0xD0, 0xFF, 0xC0, al / 2));
    }
    {
        static const f32 ball[5][2] = {{0.35f, -0.4f}, {-0.5f, 0.2f}, {0.15f, 0.55f}, {-0.2f, -0.65f}, {0.62f, 0.25f}};

        for (k = 0; k < 5; k++) {
            f32 bx = cx + ball[k][0] * rx;
            f32 by = cy + ball[k][1] * r;
            s32 al = ((sTb->frames + k * 17) / 20) % 3 == 0 ? 0x40 : 0x80;

            Ps_Disc(bx, by, 4.0f, Ps_Rgba(0xFF, 0xF8, 0x80, al), Ps_Rgba(0xFF, 0xA0, 0x20, al));
        }
    }
    Ps_Disc(cx, cy, 3.0f, Ps_Rgba(0xFF, 0x50, 0x40, 0x80), Ps_Rgba(0xA0, 0x10, 0x10, 0x80)); /* you */
}

/* The hub: two small rows under the title (the language, against whom), then the list, a plate each, large enough
   for a phone's screen. The plates lean like the main menu's (kit_bar, kit_sel: the slant is in their ends); the one
   under the cursor is longer, gold, and glides to where the cursor is. */
#define TB_HUB_SMALL_Y 50.0f  /* the small row (the language), under the title */
#define TB_HUB_SMALL_H 22.0f  /* its height */
#define TB_HUB_LIST_Y 80.0f   /* the first plate of the list */
#define TB_HUB_PITCH 33.0f    /* from plate to plate: the seventh ends above the talk box (TB_TALK_TOP) */
#define TB_HUB_PLATE 29.0f    /* a plate's height */
#define TB_HUB_LONG 300.0f    /* how long a plate is (from the list's left); under the cursor: longer */
#define TB_HUB_SHORT 256.0f   /* ... a small row */
static f32 Tb_HubRowY(s32 row) {
    return row < HUB_SMALL ? TB_HUB_SMALL_Y + 26.0f * (f32)row : TB_HUB_LIST_Y + TB_HUB_PITCH * (f32)(row - HUB_SMALL);
}

static f32 Tb_HubRowH(s32 row) {
    return row < HUB_SMALL ? TB_HUB_SMALL_H : TB_HUB_PLATE;
}

static void Tb_DrawHub(void) {
    s32 i, cur = Tb_HubRow(sTb->hubCur);
    f32 slide = 0.0f; /* (its rows come in one after another: Ps_Cascade) */
    f32 left = Tb_TitleLeft() - 8.0f + slide;

    Tb_RaditzBust(0.0f);
    sTb->hubY += (Tb_HubRowY(cur) - sTb->hubY) * 0.6f; /* (quick: the gold plate is where the cursor is in a few frames) */
    for (i = 0; i < HUB_ROWS; i++) {
        f32 y = Tb_HubRowY(i);
        f32 end = left + (i < HUB_SMALL ? TB_HUB_SHORT : TB_HUB_LONG - 4.0f * (f32)(i - HUB_SMALL)) - slide;

        if (i != cur) {
            Ps_Pill(TBO_KIT_BAR, left + 12.0f, y, end + slide, y + Tb_HubRowH(i), 0x80);
        }
    }
    {   /* the cursor's plate, gliding between the rows (its height follows: the small rows are lower) */
        f32 h = Tb_HubRowH(cur);
        f32 end = left + (cur < HUB_SMALL ? TB_HUB_SHORT + 20.0f : TB_HUB_LONG + 26.0f) - slide;

        Ps_Pill(TBO_KIT_SEL, left, sTb->hubY - 2.0f, end + slide, sTb->hubY + h + 2.0f, 0x80);
        if (cur < HUB_SMALL) {
            Ps_Button(3, left + 266.0f, sTb->hubY + h * 0.5f, 18.0f);
        }
    }
    if (sTb->hubCur == HUB_TAG && !sTb->tagAvailable) {
        /* A small closed shackle and body, drawn with the existing TBO primitives. */
        f32 y = sTb->hubY;
        Ps_Rect(left + 275.0f, y + 8.0f, left + 291.0f, y + 22.0f,
                Ps_Rgba(0xB8, 0xA8, 0x80, 0x80), Ps_Rgba(0xB8, 0xA8, 0x80, 0x80));
        Ps_Rect(left + 279.0f, y + 2.0f, left + 287.0f, y + 12.0f,
                Ps_Rgba(0xB8, 0xA8, 0x80, 0x80), Ps_Rgba(0xB8, 0xA8, 0x80, 0x80));
    }
}

static void Tb_DrawHubText(void) {
    s32 i, cur = Tb_HubRow(sTb->hubCur);
    f32 slide = 0.0f;
    f32 x = Tb_TitleLeft() + 38.0f + slide;

    for (i = 0; i < HUB_ROWS; i++) {
        s32 item = sTbHubOrder[i];
        f32 y = i == cur ? sTb->hubY : Tb_HubRowY(i);
        f32 mid = y + Tb_HubRowH(i) * 0.5f;

        if (i < HUB_SMALL) { /* "Language   PORTUGUES": the label, then the choice */
            char *value = sTbLangName[sTb->lang];

            Ps_Text(x - 10.0f, Ps_TextTop(mid, 0.62f), sTbHubName[item], 0.62f, 96.0f, i == cur ? 1 : 0);
            Ps_Align(1);
            Ps_Text(x + 152.0f, Ps_TextTop(mid, 0.66f), value, 0.66f, 112.0f, i == cur ? 1 : 3);
            Ps_Align(0);
        } else if (i == cur) {
            Ps_Text(x, Ps_TextTop(mid, 1.06f), sTbHubName[item], 1.06f, 210.0f, 1);
        } else {
            Ps_Text(x + 12.0f, Ps_TextTop(mid, 0.9f), sTbHubName[item], 0.9f, 196.0f, 0);
        }
        if (item == HUB_CROSS) { /* (the new mode: its tag at the plate's end, pulsing) */
            f32 k = 0.5f * (1.0f + 0.07f * sinf((f32)sTb->frames * 0.083f));

            Ps_Align(2);
            Ps_Text(x + (i == cur ? 252.0f : 238.0f), Ps_TextTop(mid, k), Tb_Fmt("NEW"), k, 60.0f, 5);
            Ps_Align(0);
        }
    }
}

/* rows of label / value, as New Lobby, Ranked and Profile have them: `step` apart, TB_ROW_H high (a finger's size) */
#define TB_ROW 42.0f
#define TB_ROW_H 36.0f
#define TB_ROW_LABEL 0.9f /* the label's scale, */
#define TB_ROW_VALUE 0.72f /* the value's */
static void Tb_DrawRowsAt(s32 count, s32 cur, f32 y0, f32 step) {
    s32 i;

    Ps_Panel(TBO_KIT_WINDOW, 8.0f, y0 - 12.0f, 306.0f, y0 + step * (f32)(count - 1) + TB_ROW_H + 10.0f, 0x80);
    for (i = 0; i < count; i++) {
        f32 y = y0 + step * (f32)i;

        if (i == cur) {
            Ps_Pill(TBO_KIT_SEL, 14.0f, y - 2.0f, 300.0f, y + TB_ROW_H + 2.0f, 0x80);
            Ps_Button(3, 282.0f, y + TB_ROW_H * 0.5f, 22.0f);
        } else {
            Ps_Pill(TBO_KIT_BAR, 18.0f, y, 296.0f, y + TB_ROW_H, 0x80);
        }
    }
}

static void Tb_DrawRows(s32 count, s32 cur, f32 y0) {
    Tb_DrawRowsAt(count, cur, y0, TB_ROW);
}

static const char *Tb_SubmenuLabel(s32 tab, s32 row) {
    static const char labels[3][3][3][24] = {
        {{"Quick Match", "Partida rápida", "Partida rápida"}, {"Create Room", "Criar sala", "Crear sala"}, {"Join with Code", "Entrar com código", "Unirse con código"}},
        {{"Find Rival", "Buscar rival", "Buscar rival"}, {"", "", ""}, {"", "", ""}},
        {{"Username", "Nome de usuário", "Nombre de usuario"}, {"Flag", "Bandeira", "Bandera"}, {"", "", ""}}
    };
    s32 group = tab == HUB_FRIENDLY || tab == HUB_TAG ? 0 : tab == HUB_RANKED ? 1 : 2;
    return labels[group][row][sTb->lang];
}

static void Tb_DrawSubmenu(void) {
    s32 count = sTb->subTab == HUB_FRIENDLY || sTb->subTab == HUB_TAG ? 3 : 1;
    f32 y0 = count == 1 ? 156.0f : count == 2 ? 132.0f : 108.0f;
    Tb_DrawRows(count, sTb->subCur, y0);
    if (sTb->subTab == HUB_TAG && !sTb->tagAvailable) {
        Ps_Align(2);
        Ps_Text(278.0f, Ps_TextTop(y0 + TB_ROW_H * 0.5f, 0.64f), (char *)Tb_Locked(), 0.64f, 96.0f, 4);
        Ps_Align(0);
    }
}

static void Tb_DrawCreate(void) {
    Tb_Hosts(TBO_HOSTS_ARMS_CROSSED, 408.0f, 350.0f, 250.0f);
    Tb_DrawRowsAt(CR_COUNT, sTb->crCur, CR_Y, CR_STEP);
}

static void Tb_DrawSubmenuText(void) {
    s32 count = sTb->subTab == HUB_FRIENDLY || sTb->subTab == HUB_TAG ? 3 : 1;
    f32 y0 = count == 1 ? 156.0f : count == 2 ? 132.0f : 108.0f;
    s32 i;
    Ps_Align(1);
    Ps_Text(157.0f, Ps_TextTop(y0 - 20.0f, 0.64f), (char *)Tb_HubLabel(sTb->subTab), 0.64f, 280.0f, 2);
    Ps_Align(0);
    for (i = 0; i < count; i++) {
        f32 y = y0 + (f32)i * TB_ROW + TB_ROW_H * 0.5f;
        Ps_Text(34.0f, Ps_TextTop(y, 0.9f), (char *)Tb_SubmenuLabel(sTb->subTab, i), 0.9f, 236.0f, i == sTb->subCur ? 1 : 0);
    }
}

static void Tb_DrawFlags(void) {
    s32 i;
    Ps_Panel(TBO_KIT_WINDOW, 8.0f, 82.0f, 306.0f, 300.0f, 0x80);
    for (i = 0; i < 7; i++) {
        s32 flag = sTb->flagTop + i;
        f32 y = 106.0f + (f32)i * 26.0f;
        char line[64];
        if (flag >= 32) break;
        sprintf(line, "%s  %s%s", sTbFlags[flag][0] ? sTbFlags[flag] : "--", Tb_Fmt((char *)Tb_FlagName(flag)), flag == sTbCommunityFlag ? "  *" : "");
        Ps_Text(28.0f, Ps_TextTop(y, 0.68f), line, 0.68f, 258.0f, flag == sTb->subCur ? 1 : flag == sTbCommunityFlag ? 5 : 0);
    }
    {
        char pos[24];
        sprintf(pos, "%d / 32", (int)sTb->subCur + 1);
        Ps_Text(296.0f, Ps_TextTop(294.0f, 0.48f), pos, 0.48f, 60.0f, 3);
    }
}

static void Tb_DrawFlagsText(void) {
    Ps_Align(1);
    Ps_Text(157.0f, Ps_TextTop(68.0f, 0.64f), Tb_Fmt("Choose a flag"), 0.64f, 280.0f, 2);
    Ps_Align(0);
}

static char *sTbCreateLabel[CR_COUNT] = {"Open Lobby", "Host by Address"};

/* The value of New Lobby's row i ("" none). */
static void Tb_CreateValue(char *out, s32 i) {
    out[0] = 0;
    if (i == CR_ADDR) {
        sprintf(out, Tb_Fmt("PORT %d"), (int)sTb->port);
    } else {
        Ps_Copy(out, "WITH A CODE", 32);
    }
}

static void Tb_DrawCreateText(void) {
    static char value[CR_COUNT][32];
    char **label = sTbCreateLabel;
    s32 i;

    for (i = 0; i < CR_COUNT; i++) {
        Tb_CreateValue(value[i], i);
    }
    Ps_Align(1);
    Ps_Text(157.0f, Ps_TextTop(CR_Y - 22.0f, 0.7f), "A NEW LOBBY", 0.7f, 0.0f, 2);
    Ps_Align(0);
    for (i = 0; i < CR_COUNT; i++) {
        f32 y = CR_Y + CR_STEP * (f32)i + TB_ROW_H * 0.5f;

        Ps_Text(36.0f, Ps_TextTop(y, TB_ROW_LABEL), label[i], TB_ROW_LABEL, 150.0f, i == sTb->crCur ? 1 : 0);
        Ps_Align(2);
        Ps_Text(266.0f, Ps_TextTop(y, TB_ROW_VALUE), value[i], TB_ROW_VALUE, 110.0f, i == sTb->crCur ? 1 : 3);
        Ps_Align(0);
    }
}

/* Ranked: the profile's window (the tier, the points, wins and losses, the place), then the rows. */
#define TB_RK_ROWS_Y 146.0f
static void Tb_DrawRanked(void) {
    Tb_RaditzBust(0.0f);
    Ps_Panel(TBO_KIT_WINDOW, 8.0f, 60.0f, 306.0f, 126.0f, 0x80);
    Tb_DrawRows(RK_COUNT, sTb->rkCur, TB_RK_ROWS_Y);
}

static void Tb_DrawRankedText(void) {
    static char line[64];
    static char *label[RK_COUNT] = {"Search for a Rival", "Ranking", "Update Profile"};
    s32 i;

    if (!sTbRk.profile) {
        Ps_Text(26.0f, Ps_TextTop(93.0f, 0.8f), "Loading profile...", 0.8f, 270.0f, 0);
    } else {
        Ps_Text(26.0f, Ps_TextTop(80.0f, 0.86f), Tb_RkTier(sTbRk.rank), 0.86f, 150.0f, 2);
        sprintf(line, "%d ELO", sTbRk.rating);
        Ps_Align(2);
        Ps_Text(290.0f, Ps_TextTop(80.0f, 0.86f), line, 0.86f, 120.0f, 3);
        Ps_Align(0);
        sprintf(line, Tb_Fmt("%d W / %d L"), sTbRk.wins, sTbRk.losses);
        Ps_Text(26.0f, Ps_TextTop(108.0f, 0.66f), line, 0.66f, 150.0f, 0);
        sprintf(line, Tb_Fmt("Position %d"), sTbRk.position);
        Ps_Align(2);
        Ps_Text(290.0f, Ps_TextTop(108.0f, 0.66f), line, 0.66f, 120.0f, 0);
        Ps_Align(0);
    }
    for (i = 0; i < RK_COUNT; i++) {
        f32 y = TB_RK_ROWS_Y + TB_ROW * (f32)i + TB_ROW_H * 0.5f;

        Ps_Text(36.0f, Ps_TextTop(y, TB_ROW_LABEL), label[i], TB_ROW_LABEL, 170.0f, i == sTb->rkCur ? 1 : 0);
        if (i == RK_BATTLE) {
            Ps_Align(2);
            Ps_Text(266.0f, Ps_TextTop(y, TB_ROW_VALUE), sTb->rkMode ? "TEAM" : "SINGLE", TB_ROW_VALUE, 90.0f, i == sTb->rkCur ? 1 : 3);
            Ps_Align(0);
        }
    }
}

/* Ranked's search: the radar, and a window with the battle and what the service says. */
static void Tb_DrawRankedWait(void) {
    Tb_RaditzBust(0.0f);
    Tb_Radar(264.0f, 188.0f, 80.0f);
    Ps_Panel(TBO_KIT_WINDOW, 10.0f, 84.0f, 180.0f, 246.0f, 0x80);
}

static void Tb_DrawRankedWaitText(void) {
    static char line[48];
    s32 secs = (sTb->frames - sTb->waitFrom) / 60;

    Ps_Text(22.0f, 94.0f, "RANKED", 0.56f, 0.0f, 0);
    Ps_Text(22.0f, 116.0f, "3 VS 3", 0.8f, 150.0f, 2);
    if (sTbRk.state == 3 && sTbRk.peer[0] != 0) {
        Ps_Text(22.0f, 150.0f, "RIVAL", 0.56f, 0.0f, 0);
        Ps_Text(22.0f, 170.0f, sTbRk.peer, 0.8f, 150.0f, 3);
    }
    sprintf(line, "%d:%02d", (int)(secs / 60), (int)(secs % 60));
    Ps_Text(22.0f, 214.0f, line, 0.8f, 150.0f, 0);
}

/* Ranked's table: the top 10 (community) or 9 (ranked) best, sized cleanly above the bottom legend box (TB_TALK_TOP = 320). */
#define TB_BOARD_Y 56.0f
#define TB_BOARD_ROW 22.0f
static void Tb_DrawBoard(void) {
    s32 i;
    f32 panelBottom = sTbCommunityBoard ? 310.0f : TB_BOARD_Y + TB_BOARD_ROW * 9.0f + 8.0f;

    Tb_RaditzBust(0.0f);
    Ps_Panel(TBO_KIT_WINDOW, 8.0f, TB_BOARD_Y - 6.0f, 306.0f, panelBottom, 0x80);
    for (i = 0; i < (sTbCommunityBoard ? 10 : 9); i++) {
        f32 y = TB_BOARD_Y + TB_BOARD_ROW * (f32)i;

        Ps_Pill(TBO_KIT_BAR, 18.0f, y, 296.0f, y + TB_BOARD_ROW - 2.5f, i % 2 ? 0x60 : 0x80);
    }
}

static void Tb_DrawBoardText(void) {
    static char line[96];
    s32 i;

    if (sTbCommunityBoard && sTbCommunity.board_state != 2) {
        if (sTbCommunity.board_http_status || sTbCommunity.board_error_field[0]) sprintf(line, "http=%d error=%s", sTbCommunity.board_http_status, sTbCommunity.board_error_field);
        else if (sTbCommunity.http_status || sTbCommunity.error_field[0]) sprintf(line, "http=%d error=%s", sTbCommunity.http_status, sTbCommunity.error_field);
        else Ps_Copy(line, sTbCommunity.board_state == 1 ? "Updating the ranking..." : "The ranking did not answer: X tries again.", sizeof(line));
        Ps_Text(30.0f, Ps_TextTop(TB_BOARD_Y + TB_BOARD_ROW * 0.5f - 1.0f, 0.62f), line, 0.62f, 260.0f, 0);
        return;
    }
    if (!sTbCommunityBoard && sTbRk.board != 2) {
        Ps_Text(30.0f, Ps_TextTop(TB_BOARD_Y + TB_BOARD_ROW * 0.5f - 1.0f, 0.62f), sTbRk.board == 1 ? "Updating the ranking..." : "The ranking did not answer: X tries again.",
                0.62f, 260.0f, 0);
        return;
    }
    if (sTbCommunityBoard) {
        for (i = 0; i < 10 && i < sTbCommunity.board_count; i++) {
            f32 mid = TB_BOARD_Y + TB_BOARD_ROW * (f32)i + (TB_BOARD_ROW - 2.5f) * 0.5f;
            sprintf(line, "%d.", sTbCommunity.board_position[i] ? sTbCommunity.board_position[i] : i + 1);
            Ps_Text(24.0f, Ps_TextTop(mid, 0.58f), line, 0.58f, 28.0f, i == 0 ? 2 : 0);
            Ps_Text(52.0f, Ps_TextTop(mid, 0.54f), sTbCommunity.board_flag[i], 0.54f, 32.0f, i == 0 ? 2 : 0);
            Ps_Text(84.0f, Ps_TextTop(mid, 0.58f), sTbCommunity.board_name[i], 0.58f, 114.0f, i == 0 ? 2 : 0);
            sprintf(line, Tb_Fmt("%d %dW/%dL"), sTbCommunity.board_rating[i], sTbCommunity.board_wins[i], sTbCommunity.board_losses[i]);
            Ps_Align(2); Ps_Text(290.0f, Ps_TextTop(mid, 0.52f), line, 0.52f, 94.0f, 3); Ps_Align(0);
        }
        sprintf(line, Tb_Fmt("Your position: %d  %dW / %dL"), sTbCommunity.position, sTbCommunity.wins, sTbCommunity.losses);
        Ps_Text(24.0f, Ps_TextTop(294.0f, 0.56f), line, 0.56f, 270.0f, 2);
        return;
    }
    for (i = 0; i < 9 && i < sTbRk.boardCount; i++) {
        f32 mid = TB_BOARD_Y + TB_BOARD_ROW * (f32)i + (TB_BOARD_ROW - 2.5f) * 0.5f;

        sprintf(line, "%d.", i + 1);
        Ps_Text(28.0f, Ps_TextTop(mid, 0.60f), line, 0.60f, 30.0f, i == 0 ? 2 : 0);
        Ps_Text(60.0f, Ps_TextTop(mid, 0.60f), sTbRk.boardName[i], 0.60f, 150.0f, i == 0 ? 2 : 0);
        sprintf(line, "%d", sTbRk.boardRating[i]);
        Ps_Align(2);
        Ps_Text(284.0f, Ps_TextTop(mid, 0.60f), line, 0.60f, 70.0f, 3);
        Ps_Align(0);
    }
}

static void Tb_DrawJoin(void) {
    s32 c;

    Tb_Hosts(TBO_HOSTS_PUZZLED, 432.0f, 350.0f, 200.0f);
    for (c = 0; c < CODE_LEN; c++) { /* the code's six boxes */
        f32 x = 34.0f + 50.0f * (f32)c;

        Ps_Pill(c == sTb->codeLen ? TBO_KIT_SEL : TBO_KIT_BAR, x, 68.0f, x + 44.0f, 104.0f, 0x80);
    }
    Ps_Panel(TBO_KIT_WINDOW, 14.0f, 112.0f, 352.0f, TB_ABOVE_TALK, 0x80);
}

static void Tb_DrawJoinText(void) {
    char one[2] = {0, 0};
    s32 c;

    Ps_Align(1);
    for (c = 0; c < CODE_LEN; c++) {
        f32 x = 56.0f + 50.0f * (f32)c;

        one[0] = c < sTb->codeLen ? sTb->code[c] : (c == sTb->codeLen && (sTb->frames / 16) & 1 ? '_' : ' ');
        Ps_Text(x, Ps_TextTop(86.0f, 1.0f), one, 1.0f, 0.0f, c < sTb->codeLen ? 3 : 0); /* (what is typed: a value) */
    }
    Ps_Align(0);
    Tb_Keypad(24.0f, 122.0f, KEY_ROWS, sTbKeys, sTbJoinBtn, 4, 31.0f);
}

/* Join by Address: the line typed, the hint under it, the keypad. */
static void Tb_DrawAddr(void) {
    Tb_Hosts(TBO_HOSTS_PUZZLED, 432.0f, 350.0f, 200.0f);
    Ps_Pill(TBO_KIT_BAR, 24.0f, 66.0f, 342.0f, 98.0f, 0x80);
    Ps_Panel(TBO_KIT_WINDOW, 14.0f, 110.0f, 352.0f, TB_ABOVE_TALK, 0x80);
}

static void Tb_DrawAddrText(void) {
    static char line[ADDR_LEN + 2];

    Ps_Copy(line, sTb->addr, ADDR_LEN + 2);
    Ps_Cat(line, (sTb->frames / 16) & 1 ? "_" : " ", ADDR_LEN + 2);
    if (sTb->addrLen == 0 && (sTb->frames / 16) & 1) {
        Ps_Text(38.0f, Ps_TextTop(82.0f, 0.5f), "THE OWNER'S ADDRESS:PORT", 0.5f, 290.0f, 4);
    } else {
        Ps_Text(38.0f, Ps_TextTop(82.0f, 0.78f), line, 0.78f, 290.0f, 3);
    }
    Ps_Text(26.0f, Ps_TextTop(104.0f, 0.4f), "NO :PORT TYPED: PORT 7000", 0.4f, 300.0f, 0);
    Tb_Keypad(24.0f, 122.0f, ADDR_ROWS, sTbAddrKeys, sTbAddrBtn, 3, 31.0f);
}

static void Tb_DrawWait(void) {
    if (sTb->found) {
        Tb_Hosts(TBO_HOSTS_CHEER, 426.0f, 350.0f, 180.0f);
    } else {
        Tb_Hosts(TBO_HOSTS_BINOCULARS, 434.0f, 350.0f, 210.0f);
    }
    Tb_Radar(264.0f, 188.0f, 80.0f);
    Ps_Panel(TBO_KIT_WINDOW, 10.0f, 84.0f, 180.0f, 246.0f, 0x80);
    Ps_Panel(TBO_KIT_WINDOW, 176.0f, 280.0f, 348.0f, TB_ABOVE_TALK, 0x80); /* the search's clock (a window, not a bar to choose) */
}

/* A name in capitals, as these pages write theirs (the letters A to Z only: a translation's others stay). */
static void Tb_Upper(char *out, const char *text, s32 size) {
    s32 i;

    for (i = 0; text[i] != 0 && i < size - 1; i++) {
        out[i] = text[i] >= 'a' && text[i] <= 'z' ? (char)(text[i] - 'a' + 'A') : text[i];
    }
    out[i] = 0;
}

static void Tb_DrawWaitText(void) {
    static char line[96], region[64];
    s32 secs = (sTb->frames - sTb->waitFrom) / 60;
    if (sTb->host == 1) { /* Create Room: its code, for the friend */
        static char code[16];

        Ps_Copy(code, (char *)Port_LobbyCode(), sizeof(code)); /* (the port's string, copied: as Ps_Text's own) */
        if (code[0] == 0) {
            Ps_Copy(code, "...", sizeof(code));
        }
        Ps_Text(22.0f, 94.0f, "YOUR ROOM", 0.56f, 0.0f, 0);
        Ps_Align(1);
        Ps_Text(95.0f, 120.0f, code, 1.2f, 156.0f, 2);
        Ps_Align(0);
        Ps_Text(22.0f, 172.0f, "GIVE THIS CODE", 0.46f, 150.0f, 0);
        Ps_Text(22.0f, 190.0f, "TO YOUR FRIEND", 0.46f, 150.0f, 0);
        Ps_Text(22.0f, 214.0f, "THEY TYPE IT ON JOIN ROOM", 0.4f, 150.0f, 3);
    } else if (sTb->host == 2 && sTbWaitCross) { /* CrossPlay: a PC player's room */
        s32 n = Port_LobbyQueueWaiting(sTb->queue);

        Ps_Text(22.0f, 94.0f, "CROSSPLAY", 0.56f, 0.0f, 0);
        Ps_Align(1);
        Ps_Text(95.0f, 124.0f, sTb->queue ? "TEAMS" : "ONE ON ONE", 0.86f, 156.0f, 1);
        Ps_Align(0);
        Ps_Text(22.0f, 172.0f, n > 0 ? "A PC PLAYER IS WAITING:" : "WAITING FOR A", 0.46f, 150.0f, 0);
        Ps_Text(22.0f, 190.0f, n > 0 ? "JOINING THEIR ROOM" : "PC PLAYER TO OPEN A ROOM", 0.46f, 150.0f, 5);
        Ps_Text(22.0f, 214.0f, "ONLY PC RIVALS HERE", 0.4f, 150.0f, 3);
    } else if (sTb->host == 2) {
        s32 n = Port_LobbyQueueWaiting(sTb->queue);

        Ps_Text(22.0f, 94.0f, "QUICK MATCH", 0.56f, 0.0f, 0);
        Ps_Align(1);
        Ps_Text(95.0f, 124.0f, sTb->queue ? "TEAMS" : "ONE ON ONE", 0.86f, 156.0f, 1);
        Ps_Align(0);
        s32 widen = Port_LobbyWiden(), y = 214;
        const char *from = Port_LobbyRivalRegion();

        if (sTb->found && from[0] != 0) { /* where the matchmaking service placed the rival */
            Tb_Upper(region, from, sizeof(region));
            Ps_Text(22.0f, 172.0f, "YOUR RIVAL IS FROM", 0.46f, 150.0f, 0);
            Ps_Text(22.0f, 190.0f, region, 0.46f, 150.0f, 5);
        } else if (sTb->region > 0 && sTb->region < QK_REGIONS - 1 && widen > 0 && secs >= widen) {
            Ps_Text(22.0f, 172.0f, "NO ONE THERE:", 0.46f, 150.0f, 0); /* (a region's search takes everyone now) */
            Ps_Text(22.0f, 190.0f, "SEARCHING EVERYWHERE", 0.46f, 150.0f, 0);
        } else if (sTb->region > 0 && sTb->region < QK_REGIONS - 1) {
            Ps_Text(22.0f, 172.0f, "PLAYERS IN", 0.46f, 150.0f, 0);
            Ps_Text(22.0f, 190.0f, sTbRegionName[sTb->region], 0.46f, 150.0f, 5);
            sprintf(line, Tb_Fmt("FIRST, EVERYONE AFTER %d S"), (int)(widen > 0 ? widen : QK_REGION_WIDEN));
            Ps_Text(22.0f, 210.0f, line, 0.4f, 150.0f, 3);
            y = 230;
        } else if (sTb->region == 0 && widen > 0 && secs >= widen) {
            Ps_Text(22.0f, 172.0f, "NO ONE NEARBY:", 0.46f, 150.0f, 0);
            Ps_Text(22.0f, 190.0f, "SEARCHING EVERYWHERE", 0.46f, 150.0f, 0);
        } else if (sTb->region == 0 && widen > 0) {
            Ps_Text(22.0f, 172.0f, "LOOKING FOR A RIVAL", 0.46f, 150.0f, 0);
            Ps_Text(22.0f, 190.0f, "NEAR YOU FIRST", 0.46f, 150.0f, 0);
        } else {
            Ps_Text(22.0f, 172.0f, "THE SERVICE PAIRS YOU", 0.46f, 150.0f, 0);
            Ps_Text(22.0f, 190.0f, "WITH THE NEXT RIVAL", 0.46f, 150.0f, 0);
        }
        if (n > 0) {
            sprintf(line, Tb_Fmt("%d IN THIS QUEUE"), (int)n);
            Ps_Text(22.0f, (f32)y, line, 0.42f, 150.0f, 5);
        }
    } else {
        Ps_Text(22.0f, 94.0f, "JOINING LOBBY", 0.56f, 0.0f, 0);
        Ps_Align(1);
        Ps_Text(95.0f, 120.0f, sTb->code, 1.2f, 156.0f, 0);
        Ps_Align(0);
        Ps_Text(22.0f, 172.0f, "LOOKING FOR", 0.46f, 150.0f, 0);
        Ps_Text(22.0f, 190.0f, "THE LOBBY...", 0.46f, 150.0f, 0);
    }
    Ps_Align(1);
    if (sTb->found) {
        Ps_Text(262.0f, 290.0f, "YOUR RIVAL IS HERE!", 0.56f, 164.0f, 5);
    } else {
        sprintf(line, Tb_Fmt("SEARCHING...  %d:%02d"), (int)(secs / 60), (int)(secs % 60));
        Ps_Text(262.0f, 290.0f, line, 0.52f, 164.0f, 0);
    }
    Ps_Align(0);
}

static void Tb_DrawBlock(void) {
    Ps_Panel(TBO_KIT_WINDOW, 60.0f, 96.0f, 452.0f, 316.0f, 0x80);
    Tb_Hosts(TBO_HOSTS_PUZZLED, 404.0f, 120.0f, 92.0f);
    Ps_Pill(TBO_KIT_GOLD, 206.0f, 282.0f, 306.0f, 306.0f, 0x80);
}

static void Tb_DrawBlockText(void) {
    static char parts[96];
    const char *t = Port_DataFingerprintText();
    const char *m = t;
    s32 n;

    Ps_Heading(80.0f, 108.0f, "No Quick Match", 0.9f, 250.0f, 0x80);
    Ps_Msg(80.0f, 146.0f, "Quick match needs the original disc's data.", 1.0f, 0x80);
    Ps_Msg(80.0f, 166.0f, "In a lobby with friends, both need the same data.", 1.0f, 0x80);
    while (*m != 0 && strncmp(m, "modified:", 9) != 0) {
        m++;
    }
    if (*m != 0) { /* which parts differ, as the data check says it */
        Ps_Copy(parts, "Changed: ", 96);
        Ps_Cat(parts, m + 10, 9 + 81);
    } else if (Port_DataFingerprint(NULL) == 1) {
        sprintf(parts, "Your game data is not the disc's.");
    } else {
        sprintf(parts, "Your game data could not be checked.");
    }
    for (n = 0; parts[n] != 0; n++) {
        if (parts[n] == ',') {
            parts[n] = ' ';
        }
    }
    Ps_Msg(80.0f, 196.0f, parts, 1.0f, 0x80);
    Ps_Msg(80.0f, 226.0f, "Take out what you added in gamedata/mods.", 1.0f, 0x80);
    Ps_Msg(80.0f, 246.0f, "(Fighter mods switch off by themselves online.)", 1.0f, 0x70);
    Ps_Align(1);
    Ps_Text(256.0f, 285.0f, "BACK", 0.56f, 0.0f, 1);
    Ps_Align(0);
}

/* The name's window: over everything else on the screen (drawn last). */
static void Tb_DrawName(void) {
    static char line[40];

    Ps_Panel(TBO_KIT_WINDOW, 64.0f, 62.0f, 448.0f, 340.0f, 0x80);
    Ps_Text(84.0f, 70.0f, "TYPE YOUR NAME", 0.6f, 0.0f, 2);
    Ps_Pill(TBO_KIT_BAR, 84.0f, 94.0f, 428.0f, 124.0f, 0x80);
    Ps_Copy(line, sTb->typed, 40);
    Ps_Cat(line, (sTb->frames / 16) & 1 ? "_" : " ", 40);
    Ps_Text(100.0f, 97.0f, line, 0.86f, 310.0f, 1);
    Tb_Keypad(94.0f, 134.0f, NAME_ROWS, sTbNameKeys[sTb->lower], sTbNameBtn, 4, 34.0f);
}

static void Tb_DrawSpar(void) {
    Tb_Hosts(TBO_HOSTS_CHEER, 406.0f, 350.0f, 200.0f);
    Tb_DrawRows(3, sTb->spCur, 96.0f);
    Ps_Panel(TBO_KIT_WINDOW, 8.0f, 230.0f, 306.0f, TB_ABOVE_TALK, 0x80);
}

static void Tb_DrawSparText(void) {
    static char line[64];
    s32 secs = (sTb->frames - sTb->waitFrom) / 60;
#define SP_MID(i) (96.0f + TB_ROW * (f32)(i) + TB_ROW_H * 0.5f)

    Ps_Text(22.0f, Ps_TextTop(70.0f, 0.7f), "SPARRING AT THE TOURNAMENT", 0.7f, 280.0f, 2);
    Ps_Text(36.0f, Ps_TextTop(SP_MID(0), TB_ROW_LABEL), "You", TB_ROW_LABEL, 70.0f, sTb->spCur == 0 ? 1 : 0);
    Ps_Text(36.0f, Ps_TextTop(SP_MID(1), TB_ROW_LABEL), "Partner", TB_ROW_LABEL, 90.0f, sTb->spCur == 1 ? 1 : 0);
    Ps_Text(36.0f, Ps_TextTop(SP_MID(2), TB_ROW_LABEL), "Start Training", TB_ROW_LABEL, 220.0f, sTb->spCur == 2 ? 1 : 0);
    Ps_Align(2);
    Ps_Text(266.0f, Ps_TextTop(SP_MID(0), TB_ROW_VALUE), Tb_Fighter(sTb->spMe), TB_ROW_VALUE, 160.0f, sTb->spCur == 0 ? 1 : 3);
    Ps_Text(266.0f, Ps_TextTop(SP_MID(1), TB_ROW_VALUE), Tb_Fighter(sTb->spFoe), TB_ROW_VALUE, 160.0f, sTb->spCur == 1 ? 1 : 3);
    Ps_Align(0);
#undef SP_MID
    Ps_Text(22.0f, Ps_TextTop(246.0f, 0.62f), sTb->host == 2 ? "QUICK MATCH SEARCH" : "JOINING A LOBBY", 0.62f, 276.0f, 2);
    sprintf(line, Tb_Fmt("SEARCHING  %d:%02d"), (int)(secs / 60), (int)(secs % 60));
    Ps_Text(22.0f, Ps_TextTop(267.0f, 0.66f), line, 0.66f, 276.0f, 5);
    Ps_Text(22.0f, Ps_TextTop(288.0f, 0.5f), "THE MATCH STARTS THE MOMENT", 0.5f, 276.0f, 0);
    Ps_Text(22.0f, Ps_TextTop(302.0f, 0.5f), "YOUR RIVAL ARRIVES", 0.5f, 276.0f, 0);
}

/* ---- CrossPlay: the two machines face to face (a card each, VS between), then its rows ---- */
#define CX_CARD_Y0 62.0f
#define CX_CARD_Y1 132.0f
#define CX_ROWS_Y 160.0f /* its four rows, CX_STEP apart: the last ends above the talk box (TB_TALK_TOP) */
#define CX_STEP 38.0f
static void Tb_CxFrame(f32 x0, f32 y0, f32 x1, f32 y1, u32 edge) {
    Ps_Rect(x0, y0, x1, y0 + 2.0f, edge, edge);
    Ps_Rect(x0, y1 - 2.0f, x1, y1, edge, edge);
    Ps_Rect(x0, y0, x0 + 2.0f, y1, edge, edge);
    Ps_Rect(x1 - 2.0f, y0, x1, y1, edge, edge);
}

static void Tb_CxCard(f32 x0, f32 x1, s32 pc) {
    f32 cx = (x0 + x1) * 0.5f, y = CX_CARD_Y0 + 7.0f + 2.0f * sinf((f32)sTb->frames * 0.05f + (pc ? 1.6f : 0.0f));
    u32 white = Ps_Rgba(0xF4, 0xF8, 0xFF, 0x80), glass = Ps_Rgba(0x60, 0xB8, 0xFF, 0x80), glass2 = Ps_Rgba(0x28, 0x70, 0xE0, 0x80);

    Ps_Rect(x0, CX_CARD_Y0, x1, CX_CARD_Y1, Ps_Rgba(0x1C, 0x34, 0x8C, 0x70), Ps_Rgba(0x0C, 0x18, 0x50, 0x78));
    Tb_CxFrame(x0, CX_CARD_Y0, x1, CX_CARD_Y1, pc ? Ps_Rgba(0x70, 0xB0, 0xFF, 0x80) : Ps_Rgba(0x60, 0xE0, 0x80, 0x80));
    if (pc) { /* a monitor on its stand */
        Ps_Rect(cx - 24.0f, y, cx + 24.0f, y + 31.0f, white, white);
        Ps_Rect(cx - 21.0f, y + 3.0f, cx + 21.0f, y + 28.0f, glass, glass2);
        Ps_Quad(cx - 4.0f, y + 31.0f, cx + 4.0f, y + 31.0f, cx - 9.0f, y + 39.0f, cx + 9.0f, y + 39.0f, white, white, white, white);
        Ps_Rect(cx - 13.0f, y + 38.0f, cx + 13.0f, y + 41.0f, white, white);
    } else { /* a phone */
        Ps_Rect(cx - 11.0f, y, cx + 11.0f, y + 41.0f, white, white);
        Ps_Rect(cx - 9.0f, y + 3.0f, cx + 9.0f, y + 33.0f, glass, glass2);
        Ps_Disc(cx, y + 37.0f, 2.0f, Ps_Rgba(0x30, 0x48, 0x90, 0x80), Ps_Rgba(0x30, 0x48, 0x90, 0x80));
    }
}

static void Tb_DrawCross(void) {
    Tb_Hosts(TBO_HOSTS_MIC_WAVE, 404.0f, 350.0f, 240.0f);
    Ps_Panel(TBO_KIT_WINDOW, 8.0f, CX_CARD_Y0 - 10.0f, 306.0f, CX_CARD_Y1 + 10.0f, 0x80);
    Tb_CxCard(20.0f, 134.0f, 0);
    Tb_CxCard(180.0f, 294.0f, 1);
    Tb_DrawRowsAt(CX_ROWS, sCxCur, CX_ROWS_Y, CX_STEP);
}

static void Tb_DrawCrossText(void) {
    static char line[64];
    static char *label[CX_ROWS] = {"Battle", "Quick Match", "Create Room", "Join Room"};
    s32 n = Port_LobbyQueueWaiting(sCxQueue);
    f32 k = 1.2f + 0.06f * sinf((f32)sTb->frames * 0.09f);
    s32 i;

    Ps_Align(1);
    Ps_Text(77.0f, Ps_TextTop(CX_CARD_Y1 - 12.0f, 0.6f), "ANDROID", 0.6f, 110.0f, 0);
    Ps_Text(237.0f, Ps_TextTop(CX_CARD_Y1 - 12.0f, 0.6f), "PC", 0.6f, 110.0f, 0);
    Ps_Text(157.0f, Ps_TextTop((CX_CARD_Y0 + CX_CARD_Y1) * 0.5f, k), "VS", k, 60.0f, 2);
    Ps_Align(0);
    for (i = 0; i < CX_ROWS; i++) {
        f32 mid = CX_ROWS_Y + CX_STEP * (f32)i + TB_ROW_H * 0.5f;
        char *value = NULL;
        s32 style = sCxCur == i ? 1 : 3;

        Ps_Text(36.0f, Ps_TextTop(mid, TB_ROW_LABEL), label[i], TB_ROW_LABEL, 130.0f, sCxCur == i ? 1 : 0);
        if (i == 0) {
            value = sCxQueue ? "TEAMS (UP TO 5)" : "ONE ON ONE";
        } else if (!Match_CrossPlayKey()) {
            value = "OFFICIAL BUILD ONLY";
            style = 4;
        } else if (i == 1) {
            if (n < 0) {
                value = "PC ONLY";
            } else {
                sprintf(line, Tb_Fmt("%d PC WAITING"), (int)n);
                value = line;
                style = n > 0 ? 5 : style;
            }
        } else {
            value = "ANDROID + PC";
        }
        Ps_Align(2);
        Ps_Text(266.0f, Ps_TextTop(mid, TB_ROW_VALUE), value, TB_ROW_VALUE, 120.0f, style);
        Ps_Align(0);
    }
}

/* ---- Create Room: its rows, and a window saying what it is ---- */
#define RM_ROWS_Y 96.0f
static void Tb_DrawRoom(void) {
    Tb_Hosts(TBO_HOSTS_ARMS_CROSSED, 404.0f, 350.0f, 240.0f);
    Tb_DrawRows(3, sRmCur, RM_ROWS_Y);
    Ps_Panel(TBO_KIT_WINDOW, 8.0f, 232.0f, 306.0f, 312.0f, 0x80);
}

static void Tb_DrawRoomText(void) {
#define RM_ROW(i) Ps_TextTop(RM_ROWS_Y + TB_ROW * (f32)(i) + TB_ROW_H * 0.5f, TB_ROW_LABEL)
#define RM_VAL(i) Ps_TextTop(RM_ROWS_Y + TB_ROW * (f32)(i) + TB_ROW_H * 0.5f, TB_ROW_VALUE)
    Ps_Text(22.0f, Ps_TextTop(70.0f, 0.7f), "ROOM SETTINGS", 0.7f, 0.0f, 2);
    Ps_Text(36.0f, RM_ROW(0), "Battle", TB_ROW_LABEL, 100.0f, sRmCur == 0 ? 1 : 0);
    Ps_Align(2);
    Ps_Text(266.0f, RM_VAL(0), sRmBattle ? "TEAMS (UP TO 5)" : "ONE ON ONE", TB_ROW_VALUE, 140.0f, sRmCur == 0 ? 1 : 3);
    Ps_Align(0);
    Ps_Text(36.0f, RM_ROW(1), "Time", TB_ROW_LABEL, 100.0f, sRmCur == 1 ? 1 : 0);
    Ps_Align(2);
    Ps_Text(266.0f, RM_VAL(1), sTbTime[sRmTime], TB_ROW_VALUE, 140.0f, sRmCur == 1 ? 1 : 3);
    Ps_Align(0);
    Ps_Text(36.0f, RM_ROW(2), "Create Room", TB_ROW_LABEL, 160.0f, sRmCur == 2 ? 1 : 0);
    Ps_Text(22.0f, Ps_TextTop(250.0f, 0.62f), "A CODE FOR ONE FRIEND", 0.62f, 0.0f, 2);
    Ps_Text(36.0f, Ps_TextTop(271.0f, 0.56f), "They type it on Join Room.", 0.56f, 260.0f, 0);
    Ps_Text(36.0f, Ps_TextTop(291.0f, 0.56f), "Up to eight players: Lobby.", 0.56f, 260.0f, 3);
}

static void Tb_DrawQuick(void) {
    Tb_Hosts(TBO_HOSTS_MIC_WAVE, 404.0f, 350.0f, 240.0f);
    Tb_DrawRows(3, sTb->qkCur, 96.0f);
    Ps_Panel(TBO_KIT_WINDOW, 8.0f, 230.0f, 306.0f, TB_ABOVE_TALK, 0x80);
}

static void Tb_DrawQuickText(void) {
    static char line[128];
    s32 q;

#define QK_ROW(i) Ps_TextTop(96.0f + TB_ROW * (f32)(i) + TB_ROW_H * 0.5f, TB_ROW_LABEL)
#define QK_VAL(i) Ps_TextTop(96.0f + TB_ROW * (f32)(i) + TB_ROW_H * 0.5f, TB_ROW_VALUE)
    Ps_Text(22.0f, Ps_TextTop(70.0f, 0.7f), "PICK YOUR BATTLE", 0.7f, 0.0f, 2);
    Ps_Text(36.0f, QK_ROW(0), "Battle", TB_ROW_LABEL, 100.0f, sTb->qkCur == 0 ? 1 : 0);
    Ps_Align(2);
    Ps_Text(266.0f, QK_VAL(0), sQk2v2 ? "2 VS 2" : sTb->queue ? "TEAMS (UP TO 5)" : "ONE ON ONE", TB_ROW_VALUE, 140.0f, sTb->qkCur == 0 ? 1 : 3);
    Ps_Align(0);
    Ps_Text(36.0f, QK_ROW(1), "Region", TB_ROW_LABEL, 100.0f, sTb->qkCur == 1 ? 1 : 0);
    Ps_Align(2);
    Ps_Text(266.0f, QK_VAL(1), sTbRegionName[sTb->region], TB_ROW_VALUE, 150.0f, sTb->qkCur == 1 ? 1 : 3);
    Ps_Align(0);
    Ps_Text(36.0f, QK_ROW(2), "Search", TB_ROW_LABEL, 100.0f, sTb->qkCur == 2 ? 1 : 0);
    Ps_Text(22.0f, Ps_TextTop(246.0f, 0.62f), "WAITING RIGHT NOW", 0.62f, 0.0f, 2);
    for (q = 0; q < 2; q++) {
        s32 n = Port_LobbyQueueWaiting(q);

        Ps_Text(36.0f, Ps_TextTop(262.0f + 15.0f * (f32)q, 0.62f), q ? "Teams" : "One on One", 0.62f, 130.0f, !sQk2v2 && q == sTb->queue ? 1 : 0);
        if (n < 0) {
            sprintf(line, "...");
        } else {
            sprintf(line, Tb_Fmt("%d WAITING"), (int)n);
        }
        Ps_Align(2);
        Ps_Text(290.0f, Ps_TextTop(262.0f + 15.0f * (f32)q, 0.56f), line, 0.56f, 120.0f, n > 0 ? 5 : 3);
        Ps_Align(0);
    }
    Ps_Text(36.0f, Ps_TextTop(292.0f, 0.62f), "2 VS 2", 0.62f, 130.0f, sQk2v2 ? 1 : 0);
    Ps_Align(2);
    Ps_Text(290.0f, Ps_TextTop(292.0f, 0.56f * (1.0f + 0.07f * sinf((f32)sTb->frames * 0.083f))), Tb_Fmt("NEW"),
            0.56f * (1.0f + 0.07f * sinf((f32)sTb->frames * 0.083f)), 120.0f, 5);
    Ps_Align(0);
    /* (the queues count everyone; what the region choice means instead of the rules, which the hosts' line says) */
    sprintf(line, Tb_Fmt("PLAYERS THERE FIRST, EVERYONE AFTER %d S"), (int)QK_REGION_WIDEN);
    Ps_Text(22.0f, Ps_TextTop(306.0f, 0.46f), sTb->region == 0 ? "RIVALS NEAR YOU FIRST, THEN ANYWHERE" : sTb->region == QK_REGIONS - 1 ? "THE NEXT RIVAL, WHEREVER: THE FASTEST" : line,
            0.5f, 276.0f, 3);
#undef QK_ROW
#undef QK_VAL
}

/* 2 vs 2: the search's settings (the rows of Quick Match's page), then the line: two windows of two places, a lightning between. */
static void Tb_DrawQ22(void) {
    Tb_Hosts(TBO_HOSTS_MIC_WAVE, 404.0f, 350.0f, 240.0f);
    Tb_DrawRows(3, sQ2Cur, 96.0f);
    Ps_Panel(TBO_KIT_WINDOW, 8.0f, 230.0f, 306.0f, TB_ABOVE_TALK, 0x80);
}

#define Q2_TEAM_X0 18.0f
#define Q2_TEAM_X1 238.0f
#define Q2_RIVAL_X0 274.0f
#define Q2_RIVAL_X1 494.0f
#define Q2_PLACE_Y 118.0f
#define Q2_PLACE_PITCH 54.0f
#define Q2_PLACE_H 44.0f

/* How far a place of the line still is from where it stands: it slides in from its side when first taken. */
static f32 Tb_Q22Slide(s32 side, s32 place) {
    s32 at = sQ2At[side * 2 + place];
    f32 t = at == 0 ? 1.0f : (f32)(sTb->frames - at) / 14.0f;

    t = t > 1.0f ? 1.0f : t;
    t = 1.0f - t;
    return (side ? 150.0f : -150.0f) * t * t * t;
}

static void Tb_DrawQ22L(void) {
    s32 i;

    Ps_Panel(TBO_KIT_WINDOW, 8.0f, 62.0f, 504.0f, 300.0f, 0x80);
    for (i = 0; i < 2; i++) {
        f32 y = Q2_PLACE_Y + Q2_PLACE_PITCH * (f32)i;
        s32 found = sQ2.phase == 2, myTeam = found ? sQ2.team : 0, side;

        for (side = 0; side < 2; side++) {
            s32 role = (side == 0 ? myTeam : 1 - myTeam) * 2 + i;

            if (found && sQ2.have[role] && sQ2At[side * 2 + i] == 0) {
                sQ2At[side * 2 + i] = sTb->frames + 1 + 8 * (side * 2 + i); /* (one after another) */
            }
        }
        Ps_SetShift(Tb_Q22Slide(0, i));
        Ps_Pill(i == 0 ? TBO_KIT_SEL : TBO_KIT_BAR, Q2_TEAM_X0, y, Q2_TEAM_X1, y + Q2_PLACE_H, 0x80);
        Ps_SetShift(Tb_Q22Slide(1, i));
        Ps_Pill(TBO_KIT_BAR, Q2_RIVAL_X0, y, Q2_RIVAL_X1, y + Q2_PLACE_H, 0x80);
        Ps_SetShift(0.0f);
    }
}

static void Tb_DrawQ22Text(void) {
    static char line[96];

#define QK_ROW(i) Ps_TextTop(96.0f + TB_ROW * (f32)(i) + TB_ROW_H * 0.5f, TB_ROW_LABEL)
#define QK_VAL(i) Ps_TextTop(96.0f + TB_ROW * (f32)(i) + TB_ROW_H * 0.5f, TB_ROW_VALUE)
    Ps_Text(22.0f, Ps_TextTop(70.0f, 0.7f), "PICK YOUR BATTLE", 0.7f, 0.0f, 2);
    Ps_Text(36.0f, QK_ROW(0), "Battle", TB_ROW_LABEL, 100.0f, sQ2Cur == 0 ? 1 : 0);
    Ps_Align(2);
    Ps_Text(266.0f, QK_VAL(0), "2 VS 2", TB_ROW_VALUE, 140.0f, sQ2Cur == 0 ? 1 : 3);
    Ps_Align(0);
    Ps_Text(36.0f, QK_ROW(1), "Region", TB_ROW_LABEL, 100.0f, sQ2Cur == 1 ? 1 : 0);
    Ps_Align(2);
    Ps_Text(266.0f, QK_VAL(1), sTbRegionName[0], TB_ROW_VALUE, 150.0f, sQ2Cur == 1 ? 1 : 3);
    Ps_Align(0);
    Ps_Text(36.0f, QK_ROW(2), "Search", TB_ROW_LABEL, 100.0f, sQ2Cur == 2 ? 1 : 0);
    Ps_Text(22.0f, Ps_TextTop(246.0f, 0.62f), "HOW IT WORKS", 0.62f, 0.0f, 2);
    Ps_Text(36.0f, Ps_TextTop(265.0f, 0.62f), "FOUR PLAYERS FORM THE LINE", 0.62f, 262.0f, 0);
    Ps_Text(36.0f, Ps_TextTop(284.0f, 0.62f), "PARTNER AND RIVALS ARE DRAWN", 0.62f, 262.0f, 0);
    Ps_Text(36.0f, Ps_TextTop(303.0f, 0.5f), "THEN THE TAG TEAM ROOM OPENS", 0.5f, 262.0f, 3);
    (void)line;
#undef QK_ROW
#undef QK_VAL
}

static void Tb_DrawQ22LText(void) {
    static char line[96];
    s32 found = sQ2.phase == 2, myTeam = found ? sQ2.team : 0, side, place;

    Ps_Text(22.0f, Ps_TextTop(76.0f, 0.7f), "2 VS 2 LOBBY", 0.7f, 0.0f, 2);
    Ps_Text(Q2_TEAM_X0 + 10.0f, Ps_TextTop(98.0f, 0.66f), "YOUR TEAM", 0.66f, 200.0f, 2);
    Ps_Text(Q2_RIVAL_X0 + 10.0f, Ps_TextTop(98.0f, 0.66f), "RIVAL TEAM", 0.66f, 200.0f, 2);
    for (side = 0; side < 2; side++) { /* 0 this player's team (the left), 1 the rivals' (the right) */
        for (place = 0; place < 2; place++) {
            s32 role = (side == 0 ? myTeam : 1 - myTeam) * 2 + place;
            f32 x = (side == 0 ? Q2_TEAM_X0 : Q2_RIVAL_X0) + 14.0f;
            f32 mid = Q2_PLACE_Y + Q2_PLACE_PITCH * (f32)place + Q2_PLACE_H * 0.5f;
            char *who = NULL;
            char *what = "";
            s32 me = found && role == sQ2.role;

            s32 shown = 0;

            if (found && sQ2.have[role]) {
                who = sQ2.names[role];
                shown = 1;
                what = Tb_Fmt("RIVAL");
                if (side == 0) { /* (not `?:` between pointers: the 32-bit ones) */
                    what = Tb_Fmt("PARTNER");
                }
                if (me) {
                    what = Tb_Fmt("YOU");
                }
            } else if (!found && side == 0 && place == 0) {
                who = (char *)Port_NetNameGet();
                shown = 1;
                what = Tb_Fmt("YOU");
            }
            if (!shown) {
                who = Tb_Fmt("SEARCHING...");
            }
            Ps_SetShift(Tb_Q22Slide(side, place));
            Ps_Text(x, Ps_TextTop(mid - 8.0f, 0.9f), who, 0.9f, 170.0f, shown && (me || !found) ? 1 : 0);
            Ps_Text(x, Ps_TextTop(mid + 10.0f, 0.5f), what, 0.5f, 120.0f, 3);
            Ps_SetShift(0.0f);
        }
    }
    if (sQ2Found == 0) { /* the VS drops into its place */
        f32 t = sTb->modeT >= 18 ? 1.0f : (f32)sTb->modeT / 18.0f;
        f32 k = 1.1f * (1.0f + 1.8f * (1.0f - t) * (1.0f - t));

        Ps_Align(1);
        Ps_Text(256.0f, Ps_TextTop(168.0f, k), "VS", k, 0.0f, 2);
        Ps_Align(0);
    }
    Ps_Align(1);
    if (found) { /* 3, 2, 1: each large, settling, while the room is shown before it opens */
        static char *kNum[3] = {"3", "2", "1"};
        s32 n = sQ2Found / 50 > 2 ? 2 : sQ2Found / 50;
        s32 in = sQ2Found % 50;
        f32 t = in >= 12 ? 1.0f : (f32)in / 12.0f;
        f32 k = 2.8f * (1.0f + 0.9f * (1.0f - t) * (1.0f - t));

        Ps_Text(256.0f, Ps_TextTop(170.0f, k), kNum[n], k, 0.0f, 2);
        Ps_Text(256.0f, Ps_TextTop(250.0f, 0.7f), Tb_Fmt("MATCH FOUND! OPENING THE ROOM..."), 0.7f, 440.0f, 5);
    } else {
        sprintf(line, Tb_Fmt("%d OF 4 PLAYERS"), (int)(sQ2.waiting > 0 ? sQ2.waiting : 1));
        Ps_Text(256.0f, Ps_TextTop(250.0f, 0.7f), line, 0.7f, 440.0f, 5);
        Ps_Text(256.0f, Ps_TextTop(274.0f, 0.55f), Tb_Fmt("THE FIGHT STARTS WHEN THE TWO TEAMS ARE FULL"), 0.55f, 440.0f, 3);
    }
    Ps_Align(0);
}

/* The profile as the approved template (previas-bt4/dragonnet-2v2/07-perfil.png): its 2000 x 900 laid over the window. */
#define PF_X(v) (Ps_Left() + (f32)(v) * (512.0f - 2.0f * Ps_Left()) / 2000.0f)
#define PF_Y(v) ((f32)(v) * 448.0f / 900.0f)
static void Tb_PfPanel(f32 x0, f32 y0, f32 x1, f32 y1) {
    Ps_Panel(TBO_KIT_WINDOW, PF_X(x0), PF_Y(y0), PF_X(x1), PF_Y(y1), 0x80);
}
/* A bar: its track and how far it is filled (of 100). */
static void Tb_PfBar(f32 x0, f32 x1, f32 y, s32 pct) {
    Ps_Pill(TBO_KIT_STEEL, PF_X(x0), PF_Y(y - 9.0f), PF_X(x1), PF_Y(y + 9.0f), 0x80);
    if (pct > 2) {
        Ps_Pill(TBO_KIT_GOLD, PF_X(x0), PF_Y(y - 9.0f), PF_X(x0 + (x1 - x0) * (f32)pct / 100.0f), PF_Y(y + 9.0f), 0x80);
    }
}
static s32 Tb_PfKnown(void) {
    return DrNet_Mode() == 0 && sTbRk.profile;
}
static s32 Tb_PfWinPct(void) {
    s32 all = sTbRk.wins + sTbRk.losses + sTbRk.draws;

    return Tb_PfKnown() && all > 0 ? (sTbRk.wins * 100 + all / 2) / all : 0;
}
static void Tb_DrawProfile(void) {
    Tb_RaditzBust(0.0f);
    Tb_PfPanel(30.0f, 140.0f, 1000.0f, 354.0f);
    Ps_Pill(TBO_KIT_SEL, PF_X(46.0f), PF_Y(204.0f), PF_X(984.0f), PF_Y(276.0f), 0x80);
    Tb_PfPanel(30.0f, 370.0f, 420.0f, 616.0f);
    Tb_PfPanel(438.0f, 370.0f, 1000.0f, 616.0f);
    Tb_PfBar(478.0f, 960.0f, 558.0f, Tb_PfWinPct());
    Tb_PfPanel(30.0f, 632.0f, 1000.0f, 822.0f);
}
static void Tb_PfText(f32 x, f32 y, char *s, f32 scale, f32 width, s32 style, s32 align) {
    Ps_Align(align);
    Ps_Text(PF_X(x), Ps_TextTop(PF_Y(y), scale), s, scale, width, style);
    Ps_Align(0);
}
static void Tb_DrawProfileText(void) {
    static char name[32], pos[48], rating[16], wins[16], losses[16], draws[16], all[32], pct[32], bn[3][24], br[3][16];
    static char *kMedal[3] = {"1.", "2.", "3."};
    static char *kDash = "-";
    s32 known = Tb_PfKnown(), i;

    Ps_Copy(name, Port_NetNameGet(), 32);
    Tb_PfText(70.0f, 178.0f, "PLAYER CARD", 0.7f, 0.0f, 2, 0);
    if (sTbCommunityFlag > 0 && sTbCommunityFlag < 32 && sTbFlags[sTbCommunityFlag][0] != 0) {
        static char flg[48];
        sprintf(flg, "%s  %s", sTbFlags[sTbCommunityFlag], Tb_Fmt((char *)Tb_FlagName(sTbCommunityFlag)));
        Tb_PfText(960.0f, 178.0f, flg, 0.56f, 120.0f, 3, 2);
    }
    Tb_PfText(124.0f, 240.0f, "Name", 0.96f, 100.0f, 1, 0);
    Tb_PfText(915.0f, 240.0f, name, 0.72f, 140.0f, 1, 2);
    if (known) {
        Tb_PfText(80.0f, 318.0f, Tb_RkTier(sTbRk.rank), 0.86f, 150.0f, 3, 0);
        sprintf(pos, Tb_Fmt("Position %d"), (int)sTbRk.position);
        Tb_PfText(960.0f, 318.0f, pos, 0.72f, 130.0f, 0, 2);
        sprintf(rating, "%d", (int)sTbRk.rating);
        sprintf(wins, "%d", (int)sTbRk.wins);
        sprintf(losses, "%d", (int)sTbRk.losses);
        sprintf(draws, "%d", (int)sTbRk.draws);
        sprintf(all, Tb_Fmt("%d MATCHES"), (int)(sTbRk.wins + sTbRk.losses + sTbRk.draws));
        sprintf(pct, Tb_Fmt("%d%% WINS"), (int)Tb_PfWinPct());
    } else {
        Tb_PfText(80.0f, 318.0f, DrNet_Mode() != 0 ? "ONLY AGAINST ANDROID + SWITCH" : "LOADING...", 0.6f, 220.0f, 3, 0);
        Ps_Copy(rating, kDash, 4), Ps_Copy(wins, kDash, 4), Ps_Copy(losses, kDash, 4), Ps_Copy(draws, kDash, 4);
        all[0] = pct[0] = 0;
    }
    Tb_PfText(225.0f, 408.0f, "RATING", 0.66f, 0.0f, 2, 1);
    Tb_PfText(225.0f, 492.0f, rating, 2.2f, 90.0f, 0, 1);
    if (all[0] != 0) {
        Tb_PfText(225.0f, 574.0f, all, 0.62f, 90.0f, 3, 1);
    }
    Tb_PfText(478.0f, 408.0f, "RECORD", 0.66f, 0.0f, 2, 0);
    Tb_PfText(525.0f, 468.0f, wins, 1.5f, 44.0f, 5, 1);
    Tb_PfText(715.0f, 468.0f, losses, 1.5f, 44.0f, 2, 1);
    Tb_PfText(905.0f, 468.0f, draws, 1.5f, 44.0f, 3, 1);
    Tb_PfText(525.0f, 516.0f, "WINS", 0.5f, 46.0f, 0, 1);
    Tb_PfText(715.0f, 516.0f, "LOSSES", 0.5f, 46.0f, 0, 1);
    Tb_PfText(905.0f, 516.0f, "DRAWS", 0.5f, 46.0f, 0, 1);
    if (pct[0] != 0) {
        Tb_PfText(719.0f, 592.0f, pct, 0.56f, 130.0f, 3, 1);
    }
    Tb_PfText(70.0f, 668.0f, "TOP FIGHTERS", 0.66f, 0.0f, 2, 0);
    if (DrNet_Mode() != 0 || sTbRk.board != 2) {
        Tb_PfText(70.0f, 738.0f, DrNet_Mode() != 0 ? "ONLY AGAINST ANDROID + SWITCH" : sTbRk.board == 1 ? "Updating the ranking..." : "-", 0.62f, 220.0f, 0, 0);
        return;
    }
    for (i = 0; i < 3 && i < sTbRk.boardCount; i++) {
        f32 y = 710.0f + 38.0f * (f32)i;

        Ps_Copy(bn[i], sTbRk.boardName[i], 24);
        sprintf(br[i], "%d", (int)sTbRk.boardRating[i]);
        Tb_PfText(76.0f, y, kMedal[i], 0.66f, 24.0f, 2, 0);
        Tb_PfText(126.0f, y, bn[i], 0.7f, 150.0f, 0, 0);
        Tb_PfText(960.0f, y, br[i], 0.7f, 70.0f, 3, 2);
    }
}



/* ---------------------------------------------------------------------------------------------- the lobby */
#define TB_BOX_LINE 224 /* (a line of the box, in the game's 16-bit letters) */
/* A lobby of up to eight (port/src/gs/net_lobby.c; docs/port/README.md, "Lobbies"): the owner's game keeps it, this
   page shows the copy every member has (Port_LobbyView) and leaves its wishes with Port_LobbyDo. On the left the
   eight places (1P and 2P play, the six others watch), on the right the code, the rules and the buttons; the box at
   the foot of the screen has what happened last (who came and went, the matches, the chat). The owner moves people
   (a name, Move, then the place: the two swap), removes them, and changes the rules with left / right. When the
   owner starts a match every copy goes into it from here, and comes back here when it ends (the game is put back to
   this moment: gs/state.c). */
#define LB_ROWS 8
#define LB_RULES 6
#define LB_BTN 6 /* the right side's items: the rules 0..5 (the mode first), then the buttons 6..9 (two rows of two) */
#define LB_RIGHT_COUNT 10
#define LB_POP_MEMBER 1
#define LB_POP_LEAVE 2
#define LB_POP_CALLOFF 3 /* the owner switches a lobby with a tournament on back to Versus: called off first */
#define LB_ACT_START 1
#define LB_ACT_READY 2
#define LB_ACT_CHAT 3
#define LB_ACT_LEAVE 4
#define LB_ACT_BRACKET 5


static char *sTbBattleName[5] = {"SINGLE BATTLE", "TEAM BATTLE", "DP BATTLE: 10 DP", "DP BATTLE: 15 DP", "DP BATTLE: 20 DP"};
static char *sTbRuleName[LB_RULES] = {"Mode", "Battle", "Time Limit", "Game Speed", "Rollback", "Input Delay"};
/* The rule of the page's row i (the mode first, then the lobby's own in their order: LOBBY_RULE_). In Tournament
   the battle's row is the Entrants rule (a tournament's matches are single battles). */
static s32 Tb_LbRule(s32 i) {
    return i == 0 ? LOBBY_RULE_MODE : i == 1 && sTbLv.mode ? LOBBY_RULE_ENTRANTS : i - 1;
}

static char *Tb_RuleName(s32 i) {
    return Tb_LbRule(i) == LOBBY_RULE_ENTRANTS ? "Entrants" : sTbRuleName[i];
}

/* A rule row that cannot change now (the owner's): the entrants while a tournament is on. */
static s32 Tb_RuleFixed(s32 i) {
    return Tb_LbRule(i) == LOBBY_RULE_ENTRANTS && sTbLv.tour == 1;
}
/* What the lobby says, written by port/src/gs/net_lobby.c in English: here so that the translation file has them
   (a whole line is looked up where it is drawn; a line with a name in it is matched by its end, Tb_LobbyLine). */
static char *sTbLobbyLines[] = {
    "The owner went back to the lobby.",
    "The two players could not connect to each other.",
    "The lobby was closed by its owner.",
    "The lobby's owner removed you from the lobby.",
    "The connection to the lobby's owner was lost: the lobby is closed.",
    "This lobby is full (8 places).",
    "The lobby owner's game is a different version: joining needs the same release.",
    "The game at that address is a different version: joining needs the same release.",
    "Someone with another version of the game tried to join.",
    "The lobby owner's game data are not the same as yours (a modified disc image or mods on one side): you cannot join.",
    "That address is not known.",
    "No socket could be opened.",
    "Lobbies need the game's state list (the .mem file beside the program): copy all the files of the release.",
    "The tournament was called off.",
    "The match will be played again.",
    "No winner: the match will be played again.",
    "The players' results differ: the match will be played again.",
    "Only one player's result came: the match will be played again.",
    "The two games disagree on this match: the owner chooses the winner.",
};
/* What the network says when a join or a Watch fails (port/src/gs/net.c, net_match.c, in English: here so that the
   translation file has them; the hosts say them in their box, Tb_Say, which looks the whole line up). */
static char *sTbNetLines[] = {
    "CrossPlay only puts you against PC players: that rival was on Android. Search again!",
    "CrossPlay needs the official build of the game.",
    "The PC service refused this build's key: CrossPlay needs the newest official release.",
    "The host's game data are not the same as yours (a modified disc image or mods on one side): you cannot watch this match.",
    "This match already has as many spectators as it can take (6).",
    "The host does not let anyone watch its matches.",
    "This match cannot be watched (it was not started from the online menus).",
    "That is the address of the player who joined, not of the host: spectators connect to the host.",
    "This match is a lobby's: join the lobby (its code, or its owner's address) to watch it.",
    "The host's game is a different version: watching needs the same release as the host's.",
    "No answer from the host. Check the address and port. Watching a match needs a release newer than 0.1.38.7 on the host as well (an older host does not answer spectators).",
    "Your game data and the other player's are not the same (a modified disc image or mods on one side): an online match needs the same on both.",
    "Too many have asked to watch that room in the last two minutes; try again soon.",
    "No room with that code, or the matchmaking service does not take spectators yet. (Codes last ten minutes; a host on 0.1.38.7 or older gives its room up when the match begins.)",
    "The matchmaking service could not be reached (is the network up?).",
    "Too many wrong codes from this address; try again in an hour.",
    "There is no room with that code on Dragon Net. Check the code (it lasts ten minutes). A room made in PC mode does not show here: both players need the same service.",
    "There is no room with that code on the PC service. Check the code (it lasts ten minutes). A room made on Dragon Net does not show here: both players need the same service.",
};
#define TB_LOBBY_NAMED 11
static char *sTbLobbyNamed[TB_LOBBY_NAMED] = {"%s joined the lobby", "%s left the lobby", "%s was removed from the lobby", "%s lost the connection to the lobby",
                                              "%s won the match", "%s won by walkover", "%s is the champion!",
                                              "%s lost the connection: the place is held for 90 s", "%s is back in the tournament",
                                              "%s did not come back in time", "%s won the match (the owner's choice)"};

/* `fmt` (in the chosen language: Tb_Fmt) with its %s parts the names a, b and its %d the number. */
static void Tb_Subst(char *out, s32 size, char *fmt, const char *a, const char *b, s32 num) {
    char *f = Tb_Fmt(fmt);
    s32 n = 0;
    s32 names = 0;

    while (*f != 0 && n < size - 1) {
        if (f[0] == '%' && f[1] == 's') {
            const char *v = names++ == 0 ? a : b;

            while (v != NULL && *v != 0 && n < size - 1) {
                out[n++] = *v++;
            }
            f += 2;
        } else if (f[0] == '%' && f[1] == 'd') {
            char digits[16];
            s32 k = 0;

            sprintf(digits, "%d", (int)num);
            while (digits[k] != 0 && n < size - 1) {
                out[n++] = digits[k++];
            }
            f += 2;
        } else if (f[0] == '%' && f[1] == '%') {
            out[n++] = '%';
            f += 2;
        } else {
            out[n++] = *f++;
        }
    }
    out[n] = 0;
}

/* A line of the lobby's (a note or an error) in the chosen language: a whole line by the translation file, a line
   with a name in it by its end, "Match N: A vs B" by its parts; anything else as it is. */
static void Tb_LobbyLine(char *out, s32 size, const char *in) {
    s32 len = Ps_Len(in);
    s32 k;

    for (k = 0; k < TB_LOBBY_NAMED; k++) {
        char *end = sTbLobbyNamed[k] + 2; /* (what follows the name) */
        s32 e = Ps_Len(end);

        if (len > e && strcmp(in + len - e, end) == 0) {
            char name[24];
            s32 i;

            for (i = 0; i < len - e && i < 23; i++) {
                name[i] = in[i];
            }
            name[i] = 0;
            Tb_Subst(out, size, sTbLobbyNamed[k], name, NULL, 0);
            return;
        }
    }
    if (strncmp(in, "Tournament: ", 12) == 0) { /* "Tournament: N entrants" */
        const char *p = in + 12;
        s32 num = 0;

        while (*p >= '0' && *p <= '9') {
            num = num * 10 + (*p++ - '0');
        }
        if (strcmp(p, " entrants") == 0) {
            Tb_Subst(out, size, "Tournament: %d entrants", NULL, NULL, num);
            return;
        }
    }
    if (strncmp(in, "Match ", 6) == 0) {
        const char *p = in + 6;
        s32 num = 0;

        while (*p >= '0' && *p <= '9') {
            num = num * 10 + (*p++ - '0');
        }
        if (p[0] == ':' && p[1] == ' ') {
            char a[24];
            char b[24];
            s32 i = 0;

            p += 2;
            while (*p != 0 && strncmp(p, " vs ", 4) != 0 && i < 23) {
                a[i++] = *p++;
            }
            a[i] = 0;
            if (strncmp(p, " vs ", 4) == 0) {
                Ps_Copy(b, p + 4, 24);
                Tb_Subst(out, size, "Match %d: %s vs %s", a, b, num);
                return;
            }
        }
    }
    (void)sTbLobbyLines; /* (they are translated as whole lines, by Ps_Copy) */
    (void)sTbNetLines;
    Ps_Copy(out, in, size); /* (a whole line of the file in its language, as it is otherwise) */
}

/* The value of the page's rule row i. */
static void Tb_RuleValue(char *out, s32 i) {
    PortLobbyView *v = &sTbLv;

    switch (Tb_LbRule(i)) {
    case LOBBY_RULE_MODE:
        Ps_Copy(out, v->mode ? "TOURNAMENT" : "VERSUS", 32);
        break;
    case LOBBY_RULE_ENTRANTS:
        sprintf(out, Tb_Fmt("%d PLAYERS"), (int)v->entrants);
        break;
    case LOBBY_RULE_BATTLE:
        Ps_Copy(out, sTbBattleName[v->battle % 5], 32);
        break;
    case LOBBY_RULE_TIME:
        Ps_Copy(out, sTbTime[v->time % 5], 32);
        break;
    case LOBBY_RULE_SPEED:
        sprintf(out, v->speed == Port_NetSpeedStandard() ? Tb_Fmt("%d%% (STANDARD)") : Tb_Fmt("%d%%"), (int)v->speed);
        break;
    case LOBBY_RULE_ROLLBACK:
        if (v->rollback <= 0) {
            Ps_Copy(out, "OFF", 32);
        } else {
            sprintf(out, Tb_Fmt("UP TO %d FRAMES"), (int)v->rollback);
        }
        break;
    default:
        Tb_DelayText(out, v->delay - 1); /* (the lobby's 0 is automatic, else the frames + 1) */
        break;
    }
}

/* The page opens (from New Lobby, Join with a lobby's code, Join by Address, or the screens opened with a lobby on). */
static void Tb_LobbyOpen(void) {
    /* the hosts of the page it comes from go off to the right while the lobby's windows come in from the left (the
       lobby's page has no room for them) */
    s32 join = sTb->mode == TB_JOIN || sTb->mode == TB_ADDR;

    sTb->lbHostPose = sTb->mode == TB_HUB ? TBO_HOSTS_MIC_WAVE : sTb->mode == TB_CREATE ? TBO_HOSTS_ARMS_CROSSED : join ? TBO_HOSTS_PUZZLED
                    : sTb->mode == TB_WAIT ? (sTb->found ? TBO_HOSTS_CHEER : TBO_HOSTS_BINOCULARS) : -1;
    sTb->lbHostX = sTb->mode == TB_HUB ? 396.0f : sTb->mode == TB_CREATE ? 408.0f : join ? 432.0f : sTb->found ? 426.0f : 434.0f;
    sTb->lbHostH = sTb->mode == TB_HUB ? 262.0f : sTb->mode == TB_CREATE ? 250.0f : join ? 200.0f : sTb->found ? 180.0f : 210.0f;
    sTb->lbPopClose = 0;
    sTb->lbHostT = 0;
    sTb->lbSeenState = sTbLv.state;
    sTb->lbTourSeen = sTbLv.tourGen;
    sTb->lbCol = 0;
    sTb->lbPlace = 0;
    sTb->lbRight = LB_BTN;
    sTb->lbPicked = -1;
    sTb->lbPop = 0;
    sTb->lbChat = 0;
    sTb->ended = Port_NetSessionsEnded();
    Port_LobbyCancel(); /* (the search that found it: the lobby has its socket now) */
    Tb_SetMode(TB_LOBBY);
}

/* New Lobby: a lobby owned by this game, with a code (byCode) or on this PC's port (Host by Address); the rules to
   begin with are the last ones set on a lobby's page (Tb_LobbyKeepRules). */
static void Tb_LobbyCreate(s32 byCode) {
    if (!Tb_Vanilla(0)) {
        return;
    }
    Snd_PlaySe(1, 1);
    Tb_SaveChoices(); /* (the port) */
    Port_LobbyCancel();
    Port_NetNameSet(Port_NetNameGet());
    Port_LobbyCreate(byCode, byCode ? 0 : sTb->port, sTb->battle, sTb->time, sTb->speed, sTb->roll, sTb->delay + 1);
    Port_LobbyView(&sTbLv);
    Tb_LobbyOpen();
}

/* The owner's rules, kept for the next lobby when they change (they were Create Room's choices before 0.1.39). */
static void Tb_LobbyKeepRules(void) {
    PortLobbyView *v = &sTbLv;

    if (!v->owner || v->state != 2) {
        return;
    }
    if (v->battle != sTb->battle || v->time != sTb->time || v->speed != sTb->speed || v->rollback != sTb->roll || v->delay - 1 != sTb->delay) {
        sTb->battle = v->battle;
        sTb->time = v->time;
        sTb->speed = v->speed;
        sTb->roll = v->rollback;
        sTb->delay = v->delay - 1;
        Tb_SaveChoices();
    }
}

/* The buttons on the right, by place (0 top left, 1 top right, 2 bottom left, 3 bottom right): LB_ACT_, 0 none. The
   owner has Start, Ready and Chat, and Bracket beside Chat while a tournament has one; a member Ready and Chat, and
   Bracket across the bottom row. */
static s32 Tb_LobbyAct(s32 k) {
    static const s32 own[4] = {LB_ACT_START, LB_ACT_READY, LB_ACT_CHAT, LB_ACT_BRACKET};
    static const s32 member[4] = {LB_ACT_READY, LB_ACT_CHAT, LB_ACT_BRACKET, 0}; /* (leaving: triangle, with its yes / no) */
    static const s32 ownTour[4] = {LB_ACT_START, LB_ACT_CHAT, LB_ACT_BRACKET, 0}; /* (Tournament: no Ready, the places say who plays) */
    static const s32 memberTour[4] = {LB_ACT_CHAT, LB_ACT_BRACKET, 0, 0};
    s32 act = sTbLv.mode ? (sTbLv.owner ? ownTour[k & 3] : memberTour[k & 3]) : sTbLv.owner ? own[k & 3] : member[k & 3];

    return act == LB_ACT_BRACKET && sTbLv.tour == 0 ? 0 : act;
}

static char *Tb_LobbyActName(s32 act) {
    PortLobbyView *v = &sTbLv;

    switch (act) {
    case LB_ACT_START:
        if (v->phase) {
            return "Match On";
        }
        if (v->mode) {
            return v->tour == 1 ? "Start Next Match" : v->tour == 2 ? "New Tournament" : "Start Tournament";
        }
        return "Start Match";
    case LB_ACT_BRACKET:
        return "Bracket";
    case LB_ACT_READY:
        return v->me >= 0 && v->ready[v->me] ? "Not Ready" : "Ready";
    case LB_ACT_CHAT:
        return "Chat";
    case LB_ACT_LEAVE:
        return v->owner ? "Close Lobby" : "Leave Lobby";
    }
    return "";
}

/* A tournament's next match can begin: there is one, and neither of its two is away (a held place). */
static s32 Tb_TourNextReady(void) {
    PortLobbyView *v = &sTbLv;
    s32 m = v->tourCur;

    return m >= 0 && v->tourChoose < 0 && v->tourA[m] >= 0 && v->tourB[m] >= 0 && v->tourDrop[v->tourA[m]] == 0 && v->tourDrop[v->tourB[m]] == 0;
}

static s32 Tb_LobbyCanStart(void) {
    PortLobbyView *v = &sTbLv;

    if (!v->owner || v->phase) {
        return 0;
    }
    if (v->mode) { /* a tournament: its next match; or a new one, of those in the player places */
        return v->tour == 1 ? Tb_TourNextReady() : v->entrantCount >= 2;
    }
    return v->taken[0] && v->taken[1];
}

static void Tb_BracketOpen(void);
static void Tb_LobbyStart(void) {
    PortLobbyView *v = &sTbLv;

    if (Tb_LobbyCanStart()) {
        Snd_PlaySe(1, 1);
        Port_LobbyDo(v->mode && v->tour != 1 ? LOBBY_TOUR_NEW : LOBBY_START, 0, 0);
    } else {
        Snd_PlaySe(1, 2);
        Tb_Note(v->phase ? "A MATCH IS ON ALREADY"
                : !v->mode ? "TWO PLAYERS ARE NEEDED: ONE IN 1P, ONE IN 2P"
                : v->tour == 1 ? (v->tourChoose >= 0 ? "CHOOSE THE WINNER OF THE DISPUTED MATCH ON THE BRACKET" : v->tourCur >= 0 ? "WAITING FOR A PLAYER WHO LOST THE CONNECTION" : "NO MATCH LEFT TO PLAY")
                               : "PUT AT LEAST TWO PLAYERS IN THE PLAYER PLACES");
    }
}

static void Tb_LobbyAction(s32 act) {
    PortLobbyView *v = &sTbLv;

    switch (act) {
    case LB_ACT_START:
        Tb_LobbyStart();
        break;
    case LB_ACT_READY:
        if (v->me >= 0) {
            Snd_PlaySe(1, 1);
            Port_LobbyDo(LOBBY_READY, v->ready[v->me] ? 0 : 1, 0);
        }
        break;
    case LB_ACT_CHAT:
        Snd_PlaySe(1, 1);
        sTb->lbChat = 1;
        sTb->chatLen = 0;
        sTb->chat[0] = 0;
        sTb->keyRow = 0;
        sTb->keyCol = 0;
        sTb->typing = 1;
        Port_TextMode(1);
        break;
    case LB_ACT_BRACKET:
        Snd_PlaySe(1, 1);
        Tb_BracketOpen();
        break;
    case LB_ACT_LEAVE:
        Snd_PlaySe(1, 0);
        sTb->lbPop = LB_POP_LEAVE;
        sTb->lbPopT = 0;
        sTb->lbPopClose = 0;
        sTb->lbPopCur = 1; /* (on No) */
        break;
    }
}

/* What the chat's keypad types: the name keypad's letters, and from the PC keyboard any plain character but the
   one that starts a tag of the game's text box. */
static void Tb_ChatAdd(s32 c, s32 any) {
    if (sTb->chatLen < TB_CHAT_MAX && (any ? c >= 32 && c < 127 && c != '<' && c != '>' : Tb_NameKey(c))) {
        sTb->chat[sTb->chatLen++] = (char)c;
        sTb->chat[sTb->chatLen] = 0;
        Snd_PlaySe(1, 0);
    }
}

static void Tb_ChatClose(void) {
    sTb->lbChat = 0;
    sTb->typing = 0;
    Port_TextMode(0);
}

static void Tb_ChatUpdate(void) {
    Pad *pad = &gPad[0];
    s32 c;
    s32 done = 0;

    Ps_Prompt(0, "Enter");
    Ps_Prompt(1, "Delete");
    Ps_Prompt(7, "Send");
    Ps_Prompt(2, "Cancel");
    while ((c = Port_TextRead()) != 0) {
        if (c == 13) {
            done = 1;
        } else if (c == 27) {
            done = -1;
            break;
        } else if (c == 8) {
            if (sTb->chatLen > 0) {
                sTb->chat[--sTb->chatLen] = 0;
                Snd_PlaySe(1, 2);
            }
        } else {
            Tb_ChatAdd(c, 1);
        }
    }
    if (!done) {
        c = Tb_PadUpdate(NAME_ROWS, sTbNameKeys[sTb->lower], sTbNameBtn, 4);
        if (c > 0) {
            Tb_ChatAdd(c, 0);
        } else if (c == -TB_KEY_SPACE) {
            Tb_ChatAdd(' ', 0);
        } else if (c == -TB_KEY_CASE) {
            sTb->lower = !sTb->lower;
            Snd_PlaySe(1, 0);
        } else if (c == -TB_KEY_DELETE || (pad->gamePressed & PADG_SQUARE)) {
            if (sTb->chatLen > 0) {
                sTb->chat[--sTb->chatLen] = 0;
                Snd_PlaySe(1, 2);
            }
        } else if (c == -TB_KEY_OK || (pad->gamePressed & PADG_START)) {
            done = 1;
        } else if (pad->gamePressed & PADG_TRIANGLE) {
            done = -1;
        }
    }
    if (done == 1) {
        while (sTb->chatLen > 0 && sTb->chat[sTb->chatLen - 1] == ' ') {
            sTb->chat[--sTb->chatLen] = 0;
        }
        if (sTb->chatLen > 0) {
            Port_LobbySay(sTb->chat);
        }
        Snd_PlaySe(1, 1);
        Tb_ChatClose();
    } else if (done == -1) {
        Snd_PlaySe(1, 2);
        Tb_ChatClose();
    }
}

/* The owner's window over a place: Move, Remove from the Lobby (not for the owner's own place), Back. */
static s32 Tb_LobbyPopCount(void) {
    return sTb->lbPop == LB_POP_MEMBER ? (sTbLv.isOwner[sTb->lbPopPlace] ? 2 : 3) : 2;
}

static char *Tb_LobbyPopItem(s32 i) {
    if (sTb->lbPop == LB_POP_LEAVE || sTb->lbPop == LB_POP_CALLOFF) {
        return i == 0 ? "Yes" : "No";
    }
    if (i == 0) {
        return "Move";
    }
    return i == 1 && !sTbLv.isOwner[sTb->lbPopPlace] ? "Remove from the Lobby" : "Back";
}

#define TB_POP_IN 10  /* frames a window over the lobby's page takes to come in */
#define TB_POP_OUT 8  /* ... and to go */

/* How far in a window over the page is, 0..1 (eased as the pages' slide, Tb_In). */
static f32 Tb_LobbyPopIn(void) {
    f32 t = sTb->lbPopClose > 0 ? (f32)sTb->lbPopClose / (f32)TB_POP_OUT : (f32)sTb->lbPopT / (f32)TB_POP_IN;

    if (t > 1.0f) {
        t = 1.0f;
    }
    t = 1.0f - t;
    return 1.0f - t * t * t;
}

static void Tb_LobbyPopUpdate(void) {
    Pad *pad = &gPad[0];
    s32 count = Tb_LobbyPopCount();
    char *item;

    Ps_Prompt(0, "Enter");
    Ps_Prompt(2, "Back");
    Ps_Move(&sTb->lbPopCur, count);
    if (pad->gamePressed & (PADG_TRIANGLE | PADG_CIRCLE)) {
        Snd_PlaySe(1, 2);
        sTb->lbPopClose = TB_POP_OUT; /* (it slides out first) */
        return;
    }
    if (!(pad->gamePressed & PADG_CROSS)) {
        return;
    }
    item = Tb_LobbyPopItem(sTb->lbPopCur);
    if (sTb->lbPop == LB_POP_LEAVE || sTb->lbPop == LB_POP_CALLOFF) {
        if (sTb->lbPopCur == 0) {
            Snd_PlaySe(1, 1);
            if (sTb->lbPop == LB_POP_CALLOFF) { /* (called off, then the lobby back to Versus) */
                Port_LobbyDo(LOBBY_TOUR_CALLOFF, 0, 0);
                Port_LobbyDo(LOBBY_RULE, LOBBY_RULE_MODE, 1);
            } else {
                Port_LobbyDo(LOBBY_LEAVE, 0, 0);
            }
        } else {
            Snd_PlaySe(1, 2);
        }
        sTb->lbPopClose = TB_POP_OUT; /* (it slides out first) */
        return;
    }
    if (strcmp(item, "Move") == 0) {
        Snd_PlaySe(1, 1);
        sTb->lbPicked = sTb->lbPopPlace;
        sTb->lbCol = 0;
    } else if (strcmp(item, "Back") == 0) {
        Snd_PlaySe(1, 2);
    } else {
        Snd_PlaySe(1, 1);
        Port_LobbyDo(LOBBY_KICK, sTb->lbPopPlace, 0);
    }
    sTb->lbPopClose = TB_POP_OUT; /* (it slides out first) */
}

/* Up (-1) and down (1) on the right side: the rules (the owner's), then the two rows of buttons, and round. */
static s32 Tb_LobbyNext(s32 r, s32 dir) {
    s32 owner = sTbLv.owner;
    s32 row1 = Tb_LobbyAct(2) != 0; /* (a second row of buttons) */

    if (dir > 0) {
        if (r < LB_BTN) {
            return r + 1; /* (the last rule: to the first button) */
        }
        if (r < LB_BTN + 2) {
            return row1 ? (Tb_LobbyAct(r - LB_BTN + 2) != 0 ? r + 2 : LB_BTN + 2) : owner ? 0 : r;
        }
        return owner ? 0 : r - 2;
    }
    if (r == 0) {
        return row1 ? LB_BTN + 2 : LB_BTN;
    }
    if (r < LB_BTN) {
        return r - 1;
    }
    if (r < LB_BTN + 2) {
        return owner ? LB_BTN - 1 : row1 ? LB_BTN + 2 : r;
    }
    return LB_BTN;
}

/* Back from a match (the game was put back to the moment it was asked for): the page as it was, a tournament's
   bracket shown; and a tournament just drawn shows its bracket. 1: the bracket was opened. */
static s32 Tb_LobbyNews(void) {
    PortLobbyView *v = &sTbLv;
    s32 back = sTb->ended != Port_NetSessionsEnded();

    if (back) {
        sTb->ended = Port_NetSessionsEnded();
        sTb->lbPop = 0;
        sTb->lbPicked = -1;
        if (sTb->lbChat) {
            Tb_ChatClose();
        }
    }
    if (v->state == 2 && v->tour != 0 && (back || (v->tourGen != sTb->lbTourSeen && v->tour == 1))) {
        sTb->lbTourSeen = v->tourGen;
        if (sTb->mode != TB_BRACKET) {
            Tb_BracketOpen();
        }
        return 1;
    }
    sTb->lbTourSeen = v->tourGen;
    return 0;
}

static void Tb_LobbyUpdate(s32 live) {
    Pad *pad = &gPad[0];
    PortLobbyView *v = &sTbLv;
    s32 own;

    if (Tb_LobbyNews()) {
        return;
    }
    sTb->lbHostT++;
    if (v->state == 2 && sTb->lbSeenState == 1) {
        sTb->modeT = 0; /* reached (joined, or the code came): the page's windows come in now, as a page's do */
    }
    sTb->lbSeenState = v->state;
    if (v->state == 0) { /* left, or closed and read */
        if (sTb->lbChat) {
            Tb_ChatClose();
        }
        Tb_SetMode(TB_HUB);
        return;
    }
    own = v->owner && v->phase == 0;
    Tb_LobbyKeepRules();
    if (v->state != 2) { /* under way, or closed: the window says it (Tb_DrawLobbyWin) */
        if (sTb->lbChat) {
            Tb_ChatClose();
        }
        sTb->lbPop = 0;
        Ps_Prompt(v->state == 3 ? 0 : 2, v->state == 3 ? "OK" : "Cancel");
        if (!live) {
            return;
        }
        if (v->state == 3 && (pad->gamePressed & (PADG_CROSS | PADG_CIRCLE | PADG_TRIANGLE))) {
            Snd_PlaySe(1, 1);
            Port_LobbyDo(LOBBY_OK, 0, 0);
        } else if (v->state == 1 && (pad->gamePressed & (PADG_CIRCLE | PADG_TRIANGLE))) {
            Snd_PlaySe(1, 2);
            Port_LobbyDo(LOBBY_LEAVE, 0, 0);
        }
        return;
    }
    if (!own) {
        sTb->lbPicked = -1;
        if (sTb->lbPop == LB_POP_MEMBER) {
            sTb->lbPop = 0;
        }
    }
    if (sTb->lbChat) {
        if (live) {
            Tb_ChatUpdate();
        }
        return;
    }
    if (sTb->lbPop != 0) {
        sTb->lbPopT++;
        if (sTb->lbPopClose > 0) { /* going: no input meanwhile */
            if (--sTb->lbPopClose == 0) {
                sTb->lbPop = 0;
            }
        } else if (live) {
            Tb_LobbyPopUpdate();
        }
        return;
    }
    if (sTb->lbPicked >= 0) {
        Ps_Prompt(0, "Move Here");
        Ps_Prompt(2, "Cancel");
    } else {
        if (sTb->lbCol == 1 && sTb->lbRight < LB_BTN && own) {
            Ps_Prompt(3, "Change");
        }
        Ps_Prompt(0, "Enter");
        if (v->code[0] != 0) {
            Ps_Prompt(1, "Copy Code");
        } else if (v->owner && v->port > 0 && Tb_HostAddr(v->port)[0] != 0) {
            Ps_Prompt(1, "Copy Address");
        }
        if (Tb_LobbyCanStart() && !(sTb->lbCol == 1 && sTb->lbRight < LB_BTN)) {
            Ps_Prompt(7, Tb_LobbyActName(LB_ACT_START));
        }
        Ps_Prompt(2, v->owner ? "Close Lobby" : "Leave Lobby");
    }
    if (!live) {
        return;
    }
    if (!v->owner && sTb->lbRight < LB_BTN) {
        sTb->lbRight = LB_BTN;
    }
    if (pad->gamePressed & (PADG_L1 | PADG_R1)) { /* the shoulder buttons: the other side of the page */
        sTb->lbCol = !sTb->lbCol;
        Snd_PlaySe(1, 0);
    } else if (sTb->lbCol == 0) {
        s32 side = Ps_Side();

        Ps_Move(&sTb->lbPlace, LB_ROWS);
        if (side != 0 && sTb->lbPicked < 0) {
            sTb->lbCol = 1;
            Snd_PlaySe(1, 0);
        }
    } else {
        s32 r = sTb->lbRight;
        s32 side = Ps_Side();

        if (pad->gameRepeat & (PADG_DOWN | PADG_DOWN2)) {
            r = Tb_LobbyNext(r, 1);
            Snd_PlaySe(1, 0);
        } else if (pad->gameRepeat & (PADG_UP | PADG_UP2)) {
            r = Tb_LobbyNext(r, -1);
            Snd_PlaySe(1, 0);
        }
        sTb->lbRight = r;
        if (side != 0 && r < LB_BTN) {
            if (own && Tb_LbRule(r) == LOBBY_RULE_MODE && v->tour == 1) { /* (a tournament on: called off first, if so) */
                Snd_PlaySe(1, 0);
                sTb->lbPop = LB_POP_CALLOFF;
                sTb->lbPopT = 0;
                sTb->lbPopClose = 0;
                sTb->lbPopCur = 1; /* (on No) */
            } else if (own && Tb_RuleFixed(r)) {
                Snd_PlaySe(1, 2);
                Tb_Note("THE ENTRANTS CANNOT CHANGE DURING A TOURNAMENT");
            } else if (own) {
                Port_LobbyDo(LOBBY_RULE, Tb_LbRule(r), side);
                Snd_PlaySe(1, 0);
            } else if (v->owner) {
                Snd_PlaySe(1, 2);
                Tb_Note("THE RULES CANNOT CHANGE DURING A MATCH");
            }
        } else if (side != 0) {
            s32 k = r - LB_BTN;

            if (side < 0 && (k & 1) == 0) {
                sTb->lbCol = 0;
            } else if (side > 0 && (k & 1) == 0 && Tb_LobbyAct(k + 1) != 0) {
                sTb->lbRight = r + 1;
            } else if (side < 0) {
                sTb->lbRight = r - 1;
            }
            Snd_PlaySe(1, 0);
        }
    }
    if (pad->gamePressed & PADG_CROSS) {
        if (sTb->lbCol == 0) {
            s32 i = sTb->lbPlace;

            if (sTb->lbPicked >= 0) {
                if (i != sTb->lbPicked && own) {
                    Snd_PlaySe(1, 1);
                    Port_LobbyDo(LOBBY_MOVE, sTb->lbPicked, i);
                } else {
                    Snd_PlaySe(1, 2);
                }
                sTb->lbPicked = -1;
            } else if (own && v->taken[i]) {
                Snd_PlaySe(1, 1);
                sTb->lbPop = LB_POP_MEMBER;
                sTb->lbPopT = 0;
                sTb->lbPopClose = 0;
                sTb->lbPopPlace = i;
                sTb->lbPopCur = 0;
            } else if (v->owner && v->phase) {
                Snd_PlaySe(1, 2);
                Tb_Note("NOT DURING A MATCH: THE PLACES CHANGE BETWEEN MATCHES");
            } else if (!v->owner) {
                Snd_PlaySe(1, 2);
                Tb_Note("THE LOBBY'S OWNER CHOOSES WHO PLAYS");
            }
        } else if (sTb->lbRight < LB_BTN) {
            Snd_PlaySe(1, 0);
            sTb->lbRight++;
        } else {
            Tb_LobbyAction(Tb_LobbyAct(sTb->lbRight - LB_BTN));
        }
    } else if ((pad->gamePressed & PADG_SQUARE) && v->code[0] != 0 && sTb->lbPicked < 0) {
        PortTbo_Copy(v->code);
        Snd_PlaySe(1, 1);
        Tb_Note("COPIED: PASTE THE CODE TO THE OTHERS");
    } else if ((pad->gamePressed & PADG_SQUARE) && v->owner && v->port > 0 && Tb_HostAddr(v->port)[0] != 0 && sTb->lbPicked < 0) {
        PortTbo_Copy(Tb_HostAddr(v->port)); /* (this PC's address on its network and the port: over the internet the
                                                public address, which this game does not know) */
        Snd_PlaySe(1, 1);
        Tb_Note("COPIED: PASTE THE ADDRESS TO THE OTHERS");
    } else if ((pad->gamePressed & PADG_START) && v->owner && sTb->lbPicked < 0) {
        Tb_LobbyStart();
    } else if (pad->gamePressed & PADG_TRIANGLE) {
        if (sTb->lbPicked >= 0) {
            Snd_PlaySe(1, 2);
            sTb->lbPicked = -1;
        } else {
            Tb_LobbyAction(LB_ACT_LEAVE);
        }
    }
}

/* ---- the lobby's drawing ---- */
#define LB_L0 12.0f   /* the places' window */
#define LB_L1 250.0f
#define LB_R0 258.0f  /* the code, the rules, the buttons */
#define LB_R1 502.0f

/* The places: the players' first (1P and 2P; a tournament's Entrants rule makes 2 to 8 of them), then the
   spectators' under their heading. */
static f32 Tb_LobbyRowY(s32 i) {
    return 76.0f + 25.0f * (f32)i + (i >= sTbLv.entrants ? 24.0f : 0.0f);
}

static f32 Tb_LobbyRuleY(s32 i) {
    return 124.0f + 21.5f * (f32)i;
}

static void Tb_LobbyBtnBox(s32 k, f32 *x0, f32 *y0, f32 *x1, f32 *y1) {
    s32 wide = (k & 1) == 0 && Tb_LobbyAct(k + 1) == 0; /* (a button alone in its row: across it) */

    *x0 = (k & 1) ? (LB_R0 + LB_R1) * 0.5f + 3.0f : LB_R0;
    *x1 = (k & 1) || wide ? LB_R1 : (LB_R0 + LB_R1) * 0.5f - 3.0f;
    *y0 = Tb_LobbyAct(2) == 0 ? 274.0f : k < 2 ? 260.0f : 290.0f; /* (one row: in the middle of the place for two) */
    *y1 = *y0 + 24.0f;
}

static void Tb_PageIn(s32 on);
/* The last page's hosts, going off to the right in front of the page's windows and behind the box (16 frames, as a
   page comes in). */
static void Tb_LobbyHostsOut(void) {
    if (sTb->lbHostPose >= 0 && sTb->lbHostT < 16) {
        f32 t = (f32)sTb->lbHostT / 16.0f;

        Ps_SetShift(0.0f);
        Tb_RaditzBust(t * t * 320.0f);
        Tb_PageIn(1);
    }
}

static void Tb_DrawLobby(void) {
    PortLobbyView *v = &sTbLv;
    s32 i;
    s32 k;

    if (v->state != 2) {
        if (v->state == 3) { /* (closed: the window says why, the hosts are puzzled) */
            Tb_Hosts(TBO_HOSTS_PUZZLED, 400.0f, 350.0f, 230.0f);
        }
        Tb_LobbyHostsOut();
        return;
    }
    Ps_Panel(TBO_KIT_WINDOW, LB_L0, 52.0f, LB_L1, 316.0f, 0x80);
    for (i = 0; i < LB_ROWS; i++) {
        f32 y = Tb_LobbyRowY(i);
        s32 on = sTb->lbCol == 0 && i == sTb->lbPlace && !sTb->lbChat;

        if (on) {
            Ps_Pill(TBO_KIT_SEL, LB_L0 + 6.0f, y - 2.0f, LB_L1 - 6.0f, y + 24.0f, 0x80);
        } else if (i == sTb->lbPicked) {
            Ps_Pill(TBO_KIT_GOLD, LB_L0 + 8.0f, y, LB_L1 - 8.0f, y + 22.0f, 0x80);
        } else {
            Ps_Pill(TBO_KIT_BAR, LB_L0 + 8.0f, y, LB_L1 - 8.0f, y + 22.0f, v->taken[i] ? 0x80 : 0x58);
        }
        if (v->taken[i] && (v->isOwner[i] || i == v->me)) { /* the owner's mark, and this game's own place */
            Ps_Pill(TBO_KIT_STEEL, 160.0f, y + 5.0f, 200.0f, y + 17.0f, 0x80);
        }
    }
    Ps_Panel(TBO_KIT_WINDOW, LB_R0, 52.0f, LB_R1, 98.0f, 0x80);
    Ps_Panel(TBO_KIT_WINDOW, LB_R0, 101.0f, LB_R1, 255.0f, 0x80);
    for (i = 0; i < LB_RULES; i++) {
        f32 y = Tb_LobbyRuleY(i);
        s32 on = sTb->lbCol == 1 && sTb->lbRight == i && !sTb->lbChat;

        if (on) {
            Ps_Pill(TBO_KIT_SEL, LB_R0 + 6.0f, y - 2.0f, LB_R1 - 6.0f, y + 22.0f, 0x80);
            if (v->owner && v->phase == 0 && !Tb_RuleFixed(i)) {
                Ps_Button(3, LB_R1 - 20.0f, y + 10.0f, 18.0f);
            }
        } else {
            Ps_Pill(TBO_KIT_BAR, LB_R0 + 8.0f, y, LB_R1 - 8.0f, y + 20.0f, 0x80);
        }
    }
    for (k = 0; k < 4; k++) {
        f32 x0;
        f32 y0;
        f32 x1;
        f32 y1;
        s32 act = Tb_LobbyAct(k);
        s32 on = sTb->lbCol == 1 && sTb->lbRight == LB_BTN + k && !sTb->lbChat;

        if (act == 0) {
            continue;
        }
        Tb_LobbyBtnBox(k, &x0, &y0, &x1, &y1);
        if (on) {
            Ps_Pill(TBO_KIT_SEL, x0 - 2.0f, y0 - 2.0f, x1 + 2.0f, y1 + 2.0f, 0x80);
        } else {
            Ps_Pill(TBO_KIT_BAR, x0, y0, x1, y1, act == LB_ACT_START && !Tb_LobbyCanStart() ? 0x58 : 0x80);
        }
    }
    Tb_LobbyHostsOut();
}

static void Tb_DrawLobbyText(void) {
    static char line[96];
    PortLobbyView *v = &sTbLv;
    s32 i;
    s32 k;
    s32 watch = 0;

    if (v->state != 2) {
        return; /* (Tb_DrawLobbyWin) */
    }
    for (i = v->entrants; i < LB_ROWS; i++) {
        watch += v->taken[i];
    }
    if (v->mode) {
        sprintf(line, Tb_Fmt("PLAYERS  %d / %d"), (int)v->entrantCount, (int)v->entrants);
        Ps_Text(26.0f, Ps_TextTop(64.0f, 0.5f), line, 0.5f, 210.0f, 2);
    } else {
        Ps_Text(26.0f, Ps_TextTop(64.0f, 0.5f), "PLAYERS", 0.5f, 0.0f, 2);
    }
    if (v->entrants < LB_ROWS) {
        sprintf(line, Tb_Fmt("SPECTATORS  %d / %d"), (int)watch, (int)(LB_ROWS - v->entrants));
        Ps_Text(26.0f, Ps_TextTop(Tb_LobbyRowY(v->entrants) - 12.0f, 0.5f), line, 0.5f, 210.0f, 2);
    }
    for (i = 0; i < LB_ROWS; i++) {
        f32 y = Tb_LobbyRowY(i);
        f32 mid = y + 11.0f;
        s32 on = sTb->lbCol == 0 && i == sTb->lbPlace && !sTb->lbChat;
        char tag[4];

        if (i < v->entrants) {
            sprintf(tag, v->mode ? "%d" : "%dP", (int)(i + 1)); /* (a tournament's places: 1..N) */
        } else {
            sprintf(tag, "%d", (int)(i - v->entrants + 1));
        }
        Ps_Align(1);
        Ps_Text(37.0f, Ps_TextTop(mid, 0.5f), tag, 0.5f, 0.0f, on ? 1 : 4);
        Ps_Align(0);
        if (v->taken[i]) {
            Ps_Text(54.0f, Ps_TextTop(mid, 0.6f), v->name[i], 0.6f, v->isOwner[i] || i == v->me ? 102.0f : 140.0f, on ? 1 : i == v->me ? 3 : 0);
            if (v->isOwner[i] || i == v->me) {
                Ps_Align(1);
                Ps_Text(180.0f, Ps_TextTop(mid, 0.34f), v->isOwner[i] ? "OWNER" : "YOU", 0.34f, 36.0f, 0);
                Ps_Align(0);
            }
            if (v->ready[i] && !v->mode) { /* (Tournament: the places say who plays) */
                Ps_Align(2);
                Ps_Text(228.0f, Ps_TextTop(mid, 0.42f), "READY", 0.42f, 36.0f, 5); /* (inside the bar's round end) */
                Ps_Align(0);
            }
        } else {
            Ps_Text(54.0f, Ps_TextTop(mid, 0.5f), i == sTb->lbPicked ? "" : "EMPTY", 0.5f, 0.0f, 4);
        }
    }
    /* the code */
    if (v->code[0] != 0) {
        Ps_Text(270.0f, Ps_TextTop(65.0f, 0.46f), "LOBBY CODE", 0.46f, 0.0f, 2);
        Ps_Text(270.0f, Ps_TextTop(83.0f, 0.95f), v->code, 0.95f, 120.0f, 0);
        Ps_Align(2);
        Ps_Text(490.0f, Ps_TextTop(65.0f, 0.4f), v->owner ? "GIVE IT TO THE OTHERS" : "THE OTHERS JOIN WITH IT", 0.4f, 120.0f, 4);
        Ps_Align(0);
    } else if (v->owner && v->port > 0) { /* Host by Address: the port, and this PC's address on its network */
        const char *lan = Port_NetLanAddress();

        Ps_Text(270.0f, Ps_TextTop(65.0f, 0.46f), "PORT", 0.46f, 0.0f, 2);
        sprintf(line, "%d", (int)v->port);
        Ps_Text(270.0f, Ps_TextTop(83.0f, 0.8f), line, 0.8f, 80.0f, 0);
        Ps_Align(2);
        Ps_Text(490.0f, Ps_TextTop(65.0f, 0.4f), "ON YOUR NETWORK", 0.4f, 130.0f, 4);
        if (lan[0] != 0) { /* (not `?:` between the network's text and a literal: the 32-bit pointers) */
            Ps_Text(490.0f, Ps_TextTop(83.0f, 0.5f), (char *)lan, 0.5f, 136.0f, 5);
        } else {
            Ps_Text(490.0f, Ps_TextTop(83.0f, 0.5f), "-", 0.5f, 136.0f, 5);
        }
        Ps_Align(0);
    } else {
        Ps_Text(270.0f, Ps_TextTop(65.0f, 0.46f), "LOBBY", 0.46f, 0.0f, 2);
        Ps_Text(270.0f, Ps_TextTop(83.0f, 0.6f), "JOINED BY ADDRESS", 0.6f, 220.0f, 0);
    }
    if (v->phase || v->tour != 0) {
        Ps_Align(2);
        Ps_Text(490.0f, Ps_TextTop(84.0f, 0.46f), v->phase ? "A MATCH IS ON" : v->tour == 1 ? "TOURNAMENT ON" : "TOURNAMENT OVER", 0.46f, 110.0f, v->tour == 2 && !v->phase ? 4 : 5);
        Ps_Align(0);
    }
    /* the rules */
    Ps_Text(270.0f, Ps_TextTop(112.5f, 0.46f), v->owner ? "RULES" : "RULES (THE OWNER'S)", 0.46f, 220.0f, 2);
    for (i = 0; i < LB_RULES; i++) {
        f32 mid = Tb_LobbyRuleY(i) + 10.0f;
        s32 on = sTb->lbCol == 1 && sTb->lbRight == i && !sTb->lbChat;

        Ps_Text(282.0f, Ps_TextTop(mid, 0.54f), Tb_RuleName(i), 0.54f, 92.0f, on ? 1 : 0); /* (inside its bar as the places' names are) */
        Tb_RuleValue(line, i);
        Ps_Align(2);
        Ps_Text(on && v->owner && v->phase == 0 && !Tb_RuleFixed(i) ? 456.0f : 482.0f, Ps_TextTop(mid, 0.46f), line, 0.46f, 124.0f, i == 0 && v->mode ? 1 : 3);
        Ps_Align(0);
    }
    /* the buttons */
    for (k = 0; k < 4; k++) {
        f32 x0;
        f32 y0;
        f32 x1;
        f32 y1;
        s32 act = Tb_LobbyAct(k);
        s32 on = sTb->lbCol == 1 && sTb->lbRight == LB_BTN + k && !sTb->lbChat;

        if (act == 0) {
            continue;
        }
        Tb_LobbyBtnBox(k, &x0, &y0, &x1, &y1);
        Ps_Align(1);
        Ps_Text((x0 + x1) * 0.5f, Ps_TextTop((y0 + y1) * 0.5f, 0.56f), Tb_LobbyActName(act), 0.56f, x1 - x0 - 14.0f,
                on ? 1 : act == LB_ACT_START && !Tb_LobbyCanStart() ? 4 : 0);
        Ps_Align(0);
    }
}

/* The windows over the page (drawn last): the lobby under way or closed, the owner's choices over a place, leaving,
   and the chat's keypad. */
#define TB_MSG_NOTE 0.88f /* a window's explanation, smaller than its heading (Ps_Heading 0.9) */
static void Tb_MsgLines(f32 x, f32 y, f32 width, const char *text, s32 maxLines) {
    static char part[160];
    s32 at = 0;
    s32 lines = 0;

    while (text[at] != 0 && lines < maxLines) {
        s32 n = 0;
        s32 lastSpace = -1;

        while (text[at + n] != 0 && n < 158) {
            part[n] = text[at + n];
            part[n + 1] = 0;
            if (text[at + n] == ' ') {
                lastSpace = n;
            }
            if (Ps_MsgWidth(part, TB_MSG_NOTE) > width && lastSpace > 0) {
                n = lastSpace;
                break;
            }
            n++;
        }
        part[n] = 0;
        Ps_Msg(x, y + 18.0f * (f32)lines, part, TB_MSG_NOTE, 0x80);
        at += n;
        while (text[at] == ' ') {
            at++;
        }
        lines++;
    }
}

static void Tb_DrawLobbyWin(void) {
    PortLobbyView *v = &sTbLv;
    static char line[256];
    s32 i;


    if (v->state == 1 || v->state == 3) {
        Ps_Panel(TBO_KIT_WINDOW, 40.0f, 110.0f, 330.0f, 250.0f, 0x80);
        if (v->state == 1) {
            Ps_Heading(60.0f, 118.0f, v->owner ? "Opening the Lobby" : "Joining the Lobby", 0.9f, 250.0f, 0x80);
            Ps_Msg(60.0f, 160.0f, !v->owner ? "Looking for the lobby's owner..." : v->port > 0 ? "Opening the port..." : "Asking the matchmaking service for a code...", 0.88f, 0x80);
        } else {
            Ps_Heading(60.0f, 118.0f, "No Longer in the Lobby", 0.9f, 250.0f, 0x80);
            if (v->error[0] != 0) { /* (not `?:` between the view's line and a literal: the 32-bit pointers) */
                Tb_LobbyLine(line, 256, v->error);
            } else {
                Tb_LobbyLine(line, 256, "The lobby is closed.");
            }
            Tb_MsgLines(60.0f, 158.0f, 254.0f, line, 4);
        }
        return;
    }
    if (sTb->lbPop == LB_POP_MEMBER || sTb->lbPop == LB_POP_LEAVE || sTb->lbPop == LB_POP_CALLOFF) {
        s32 count = Tb_LobbyPopCount();
        s32 ask = sTb->lbPop != LB_POP_MEMBER; /* (a yes / no window in the middle) */

        Ps_SetShift((1.0f - Tb_LobbyPopIn()) * -200.0f); /* (it slides in from the left, and out the same way) */
        f32 y0 = ask ? 120.0f : Tb_LobbyRowY(sTb->lbPopPlace) - 8.0f;
        f32 x0 = ask ? 126.0f : 150.0f;
        f32 x1 = ask ? 386.0f : 350.0f;
        f32 top = ask ? 60.0f : 34.0f;

        if (y0 + top + 28.0f * (f32)count + 10.0f > 318.0f) {
            y0 = 318.0f - top - 28.0f * (f32)count - 10.0f;
        }
        Ps_Panel(TBO_KIT_WINDOW, x0, y0, x1, y0 + top + 28.0f * (f32)count + 10.0f, 0x80);
        if (sTb->lbPop == LB_POP_CALLOFF) {
            Ps_Heading(x0 + 16.0f, y0 + 6.0f, "Call Off the Tournament?", 0.9f, x1 - x0 - 32.0f, 0x80);
            Ps_Msg(x0 + 16.0f, y0 + 36.0f, "Its bracket is lost; the lobby is Versus again.", TB_MSG_NOTE, 0x80);
        } else if (sTb->lbPop == LB_POP_LEAVE) {
            Ps_Heading(x0 + 16.0f, y0 + 6.0f, v->owner ? "Close the Lobby?" : "Leave the Lobby?", 0.9f, x1 - x0 - 32.0f, 0x80);
            Ps_Msg(x0 + 16.0f, y0 + 36.0f, v->owner ? "Everyone in it goes back to the menus." : "You go back to the online menu.", TB_MSG_NOTE, 0x80);
        } else {
            Ps_Text(x0 + 16.0f, y0 + 8.0f, v->name[sTb->lbPopPlace], 0.6f, x1 - x0 - 32.0f, 3);
        }
        for (i = 0; i < count; i++) {
            f32 y = y0 + top + 28.0f * (f32)i;
            s32 on = i == sTb->lbPopCur;

            if (on) {
                Ps_Pill(TBO_KIT_SEL, x0 + 10.0f, y - 2.0f, x1 - 10.0f, y + 24.0f, 0x80);
            } else {
                Ps_Pill(TBO_KIT_BAR, x0 + 12.0f, y, x1 - 12.0f, y + 22.0f, 0x80);
            }
            Ps_Text(x0 + 28.0f, Ps_TextTop(y + 11.0f, 0.6f), Tb_LobbyPopItem(i), 0.6f, x1 - x0 - 56.0f, on ? 1 : 0);
        }
        Ps_SetShift(0.0f);
    }
    if (sTb->lbChat) { /* the name's keypad, for a line to everyone */
        static char typed[TB_CHAT_MAX + 2];
        s32 from = 0;

        Ps_Panel(TBO_KIT_WINDOW, 64.0f, 62.0f, 448.0f, 340.0f, 0x80);
        Ps_Text(84.0f, 70.0f, "SAY SOMETHING TO THE LOBBY", 0.6f, 340.0f, 2);
        Ps_Pill(TBO_KIT_BAR, 84.0f, 94.0f, 428.0f, 124.0f, 0x80);
        Ps_Copy(typed, sTb->chat, TB_CHAT_MAX + 2);
        Ps_Cat(typed, (sTb->frames / 16) & 1 ? "_" : " ", TB_CHAT_MAX + 2);
        while (typed[from] != 0 && Ps_TextWidth(typed + from, 0.66f) > 312.0f) { /* (the end of a long line) */
            from++;
        }
        Ps_Text(100.0f, Ps_TextTop(109.0f, 0.66f), typed + from, 0.66f, 0.0f, 1);
        Tb_Keypad(94.0f, 134.0f, NAME_ROWS, sTbNameKeys[sTb->lower], sTbNameBtn, 4, 34.0f);
    }
}

/* The box at the foot of the screen on this page: the last three things that happened (notes and chat), newest
   at the bottom, each cut to one line. NULL while nothing has (the hosts' hint then: Tb_Help). In the game's text,
   as Tb_BoxLine makes it; another buffer for another content (the screen reader tells lines apart by that). */
static u16 *Tb_LobbyBox(void) {
    static u16 buf[2][TB_BOX_LINE];
    static unsigned saidTotal = 0xFFFFFFFF;
    static s32 cur;
    PortLobbyView *v = &sTbLv;
    s32 n = 1;
    s32 room = MsgWin_PortLineRoom(400);
    s32 e;
    u16 *out;

    if (v->state != 2 || v->logCount == 0) {
        saidTotal = 0xFFFFFFFF;
        return NULL;
    }
    if (v->logTotal == saidTotal) {
        return buf[cur];
    }
    saidTotal = v->logTotal;
    cur = !cur;
    out = buf[cur];
    out[0] = 0xFEFF;
    out[1] = 0;
    for (e = v->logCount > 3 ? v->logCount - 3 : 0; e < v->logCount; e++) {
        static char text[224];
        s32 start;
        s32 k;

        if (v->logName[e][0] != 0) { /* a line of chat, "Name: what was said" (what a player wrote is not translated) */
            s32 t;

            Ps_Copy(text, v->logName[e], 224);
            Ps_Cat(text, ": ", 224);
            t = Ps_Len(text);
            for (k = 0; v->logText[e][k] != 0 && t < 222; k++) {
                text[t++] = v->logText[e][k];
            }
            text[t] = 0;
        } else {
            Tb_LobbyLine(text, 224, v->logText[e]);
        }
        if (n > 1) {
            out[n++] = '\n';
        }
        start = n;
        for (k = 0; text[k] != 0 && n < TB_BOX_LINE - 5; k++) { /* (UTF-8 to the box's 16-bit letters) */
            u32 c = (u8)text[k];

            if (c >= 0xC0 && c < 0xE0 && text[k + 1] != 0) {
                c = ((c & 0x1F) << 6) | ((u8)text[k + 1] & 0x3F);
                k += 1;
            } else if (c >= 0xE0 && c < 0xF0 && text[k + 1] != 0 && text[k + 2] != 0) {
                c = ((c & 0x0F) << 12) | (((u8)text[k + 1] & 0x3F) << 6) | ((u8)text[k + 2] & 0x3F);
                k += 2;
            }
            out[n++] = (u16)(c == '<' ? '(' : c == '>' ? ')' : c); /* (a < would start a tag of the box) */
            out[n] = 0;
            if (Font_GetWidth(out + start) > room) { /* one line each: the end cut off */
                do {
                    out[--n] = 0;
                } while (n > start + 1 && Font_GetWidth(out + start) > room - 20);
                out[n++] = '.';
                out[n++] = '.';
                out[n++] = '.';
                out[n] = 0;
                break;
            }
        }
        out[n] = 0;
    }
    return out;
}

static void Tb_KeyFocus(char *out, s32 rows, char (*keys)[KEY_COLS + 1], const TbKeyBtn *b, s32 nb);
/* What the screen reader says the lobby's cursor is on (Tb_Speak). */
static void Tb_LobbyFocus(char *focus, char *now) {
    static char part[64];
    PortLobbyView *v = &sTbLv;
    s32 i = sTb->lbPlace;

    if (v->state == 1) {
        Ps_Copy(focus, v->owner ? "Opening the lobby" : "Joining the lobby", 160);
    } else if (v->state == 3) {
        if (v->error[0] != 0) {
            Tb_LobbyLine(focus, 160, v->error);
        } else {
            Tb_LobbyLine(focus, 160, "The lobby is closed.");
        }
    } else if (sTb->lbChat) {
        Tb_KeyFocus(focus, NAME_ROWS, sTbNameKeys[sTb->lower], sTbNameBtn, 4);
        Ps_Copy(now, sTb->chat, 40);
    } else if (sTb->lbPop == LB_POP_LEAVE) {
        Ps_Copy(focus, v->owner ? "Close the lobby? " : "Leave the lobby? ", 160);
        Ps_Cat(focus, Tb_LobbyPopItem(sTb->lbPopCur), 160);
    } else if (sTb->lbPop == LB_POP_CALLOFF) {
        Ps_Copy(focus, "Call off the tournament? ", 160);
        Ps_Cat(focus, Tb_LobbyPopItem(sTb->lbPopCur), 160);
    } else if (sTb->lbPop == LB_POP_MEMBER) {
        Ps_Copy(focus, v->name[sTb->lbPopPlace], 160);
        Ps_Cat(focus, ": ", 160);
        Ps_Cat(focus, Tb_LobbyPopItem(sTb->lbPopCur), 160);
    } else if (sTb->lbCol == 0) {
        if (i < v->entrants) {
            sprintf(part, Tb_Fmt("Player %d"), (int)(i + 1));
        } else {
            sprintf(part, Tb_Fmt("Spectator %d"), (int)(i - v->entrants + 1));
        }
        Ps_Copy(focus, sTb->lbPicked >= 0 ? "Move to " : "", 160);
        Ps_Cat(focus, part, 160);
        Ps_Cat(focus, ": ", 160);
        if (v->taken[i]) {
            Ps_Cat(focus, v->name[i], 160);
        } else {
            Ps_Cat(focus, "empty", 160);
        }
        if (v->taken[i] && v->isOwner[i]) {
            Ps_Cat(focus, ", owner", 160);
        }
        if (v->taken[i] && v->ready[i]) {
            Ps_Cat(focus, ", ready", 160);
        }
    } else if (sTb->lbRight < LB_BTN) {
        Ps_Copy(focus, Tb_RuleName(sTb->lbRight), 160); /* (the row's: Tb_RuleValue takes the row too) */
        Ps_Cat(focus, ": ", 160);
        Tb_RuleValue(part, sTb->lbRight);
        Ps_Cat(focus, part, 160);
    } else {
        Ps_Copy(focus, Tb_LobbyActName(Tb_LobbyAct(sTb->lbRight - LB_BTN)), 160);
    }
}

/* ---------------------------------------------------------------------------------------------- the bracket */
/* A lobby's tournament (port/src/gs/net_lobby.c; docs/port/README.md, "Tournaments"): the bracket the owner's game
   keeps, as every member has it. Two halves meet at the final in the middle, as the game's own tournament draws its
   tree: the entrants' boxes on the outer edges (byes greyed), the lines of each match turning inwards, gold up to
   where an entrant has got, the match to play (or being played) glowing, the champion's box over the final. Under
   it the owner's buttons (Start Next Match or New Tournament, Back to the Lobby), a member's Back to the Lobby; the
   box at the foot says which match is next. Shown by itself when a tournament is drawn and after each of its
   matches; the lobby's page has a Bracket button while there is one. */
#define BR_TOP 86.0f      /* the leaves' span (the halves' first-round entrants), */
#define BR_BOTTOM 266.0f  /* ... whose middle is the final's line */
#define BR_LEAF_X0 22.0f  /* a left leaf's box (the right's: mirrored) */
#define BR_LEAF_X1 128.0f
#define BR_MID_X 200.0f   /* where the halves' lines end, at the champion's box */
#define BR_CH_Y0 114.0f   /* the champion's box */
#define BR_CH_Y1 142.0f
#define BR_BTN_Y 280.0f
#define BR_ACT_START 1
#define BR_ACT_BACK 2
#define BR_ACT_PICK_A 3 /* the owner's choice of a match's winner (its two games disagreed twice): its first, */
#define BR_ACT_PICK_B 4 /* ... its second */

static char *sTbRoundName[3] = {"Final", "Semifinal", "Quarterfinal"};

static f32 Tb_BrMid(void) {
    return (BR_TOP + BR_BOTTOM) * 0.5f;
}

static s32 Tb_BrRounds(void) {
    return sTbLv.tourSize >= 8 ? 3 : sTbLv.tourSize >= 4 ? 2 : 1;
}

static s32 Tb_BrRound(s32 m) {
    s32 r = 0;

    while (r < 2 && m >= sTbLv.tourSize - (sTbLv.tourSize >> (r + 1))) {
        r++;
    }
    return r;
}

/* Match m's round by its name: the final, a semifinal, a quarterfinal (by how many its round has). */
static char *Tb_BrRoundName(s32 m) {
    s32 count = sTbLv.tourSize >> (Tb_BrRound(m) + 1);

    return sTbRoundName[count >= 4 ? 2 : count >= 2 ? 1 : 0];
}

static f32 Tb_BrLeafY(s32 j) { /* the j-th leaf of a half, from the top */
    s32 per = sTbLv.tourSize / 2;

    return BR_TOP + ((f32)j + 0.5f) * (BR_BOTTOM - BR_TOP) / (f32)(per > 0 ? per : 1);
}

/* Where match m's lines meet (its node): x, y. The final's is in the middle. */
static void Tb_BrNode(s32 m, f32 *x, f32 *y) {
    s32 size = sTbLv.tourSize;
    s32 rounds = Tb_BrRounds();
    s32 r = Tb_BrRound(m);
    s32 i = m - (size - (size >> r));
    s32 per = (size >> (r + 1)) / 2; /* (the round's matches in each half) */
    s32 half;
    s32 span;

    if (r == rounds - 1) {
        *x = 256.0f;
        *y = Tb_BrMid();
        return;
    }
    half = i >= per;
    i -= half * per;
    span = 2 << r; /* (the leaves under it) */
    *y = (Tb_BrLeafY(i * span) + Tb_BrLeafY(i * span + span - 1)) * 0.5f;
    *x = BR_LEAF_X1 + (BR_MID_X - BR_LEAF_X1) * (f32)(r + 1) / (f32)rounds;
    if (half) {
        *x = 512.0f - *x;
    }
}

/* Where match m's side s comes from: a leaf's box edge, or the node of the match before. */
static void Tb_BrFrom(s32 m, s32 s, f32 *x, f32 *y) {
    s32 size = sTbLv.tourSize;
    s32 r = Tb_BrRound(m);
    s32 i = m - (size - (size >> r));

    if (r == 0) {
        s32 leaf = 2 * i + s;
        s32 half = leaf >= size / 2;

        *y = Tb_BrLeafY(leaf - half * (size / 2));
        *x = half ? 512.0f - BR_LEAF_X1 : BR_LEAF_X1;
        return;
    }
    Tb_BrNode(size - (size >> (r - 1)) + 2 * i + s, x, y);
}

static s32 Tb_BrPart(s32 m, s32 s) {
    return s == 0 ? sTbLv.tourA[m] : sTbLv.tourB[m];
}

/* Entrant e has lost a match (out of the tournament). */
static s32 Tb_BrOut(s32 e) {
    s32 m;

    for (m = 0; m < sTbLv.tourSize - 1; m++) {
        if (sTbLv.tourWin[m] >= 0 && sTbLv.tourWin[m] != e && (sTbLv.tourA[m] == e || sTbLv.tourB[m] == e)) {
            return 1;
        }
    }
    return 0;
}

/* The match the box and the glow are about: the one being played, else the next. */
static s32 Tb_BrFocusMatch(void) {
    return sTbLv.tourOn >= 0 ? sTbLv.tourOn : sTbLv.tourChoose >= 0 ? sTbLv.tourChoose : sTbLv.tourCur;
}

/* The owner chooses a match's winner now (the bracket's buttons are the two names). */
static s32 Tb_BrChoosing(void) {
    s32 m = sTbLv.tourChoose;

    return sTbLv.owner && !sTbLv.phase && m >= 0 && sTbLv.tourA[m] >= 0 && sTbLv.tourB[m] >= 0;
}

static s32 Tb_BracketCount(void) {
    return Tb_BrChoosing() ? 3 : sTbLv.owner ? 2 : 1;
}

static s32 Tb_BracketAct(s32 k) {
    if (Tb_BrChoosing()) {
        return k == 0 ? BR_ACT_PICK_A : k == 1 ? BR_ACT_PICK_B : BR_ACT_BACK;
    }
    return sTbLv.owner && k == 0 ? BR_ACT_START : BR_ACT_BACK;
}

static char *Tb_BracketActName(s32 act) {
    PortLobbyView *v = &sTbLv;

    if (act == BR_ACT_PICK_A || act == BR_ACT_PICK_B) { /* (a name: not translated) */
        s32 m = v->tourChoose;

        return v->tourName[act == BR_ACT_PICK_A ? v->tourA[m] : v->tourB[m]];
    }
    if (act == BR_ACT_START) {
        return v->phase ? "Match On" : v->tour == 2 ? "New Tournament" : "Start Next Match";
    }
    return "Back to the Lobby";
}

static s32 Tb_BracketCanStart(void) {
    PortLobbyView *v = &sTbLv;

    return v->owner && !v->phase && (v->tour == 1 ? Tb_TourNextReady() : v->mode && v->entrantCount >= 2);
}

static void Tb_BracketOpen(void) {
    sTb->brCur = 0;
    sTb->lbPop = 0;
    sTb->lbPicked = -1;
    if (sTb->lbChat) {
        Tb_ChatClose();
    }
    Tb_SetMode(TB_BRACKET);
}

static void Tb_BracketStart(void) {
    PortLobbyView *v = &sTbLv;

    if (Tb_BracketCanStart()) {
        Snd_PlaySe(1, 1);
        Port_LobbyDo(v->tour == 1 ? LOBBY_START : LOBBY_TOUR_NEW, 0, 0);
    } else {
        Snd_PlaySe(1, 2);
        Tb_Note(v->phase ? "A MATCH IS ON ALREADY" : v->tour == 1 ? (v->tourChoose >= 0 ? "CHOOSE THE WINNER OF THE DISPUTED MATCH ON THE BRACKET" : v->tourCur >= 0 ? "WAITING FOR A PLAYER WHO LOST THE CONNECTION" : "NO MATCH LEFT TO PLAY") : "PUT AT LEAST TWO PLAYERS IN THE PLAYER PLACES");
    }
}

static void Tb_BracketUpdate(s32 live) {
    Pad *pad = &gPad[0];
    PortLobbyView *v = &sTbLv;
    s32 count = Tb_BracketCount();

    Tb_LobbyNews(); /* (back from a match: the bracket stays up) */
    if (v->state != 2 || v->tour == 0) { /* closed, left, called off: the lobby's page says what there is to say */
        sTb->lbHostPose = -1;
        Tb_SetMode(TB_LOBBY);
        return;
    }
    if (sTb->brCur >= count) {
        sTb->brCur = 0;
    }
    Ps_Prompt(0, "Enter");
    Ps_Prompt(2, "Back");
    if (Tb_BracketCanStart()) {
        Ps_Prompt(7, Tb_BracketActName(BR_ACT_START));
    }
    if (!live) {
        return;
    }
    if (Ps_Side() != 0 && count > 1) {
        sTb->brCur = (sTb->brCur + Ps_Side() + count) % count;
        Snd_PlaySe(1, 0);
    }
    if (pad->gamePressed & PADG_CROSS) {
        if (Tb_BracketAct(sTb->brCur) == BR_ACT_START) {
            Tb_BracketStart();
        } else if (Tb_BracketAct(sTb->brCur) != BR_ACT_BACK) { /* the owner's choice of the winner: final */
            Snd_PlaySe(1, 1);
            Port_LobbyDo(LOBBY_TOUR_CHOOSE, Tb_BracketAct(sTb->brCur) == BR_ACT_PICK_A ? 0 : 1, 0);
            sTb->brCur = 0;
        } else {
            Snd_PlaySe(1, 2);
            sTb->lbHostPose = -1;
            Tb_SetMode(TB_LOBBY);
        }
    } else if (pad->gamePressed & (PADG_TRIANGLE | PADG_CIRCLE)) {
        Snd_PlaySe(1, 2);
        sTb->lbHostPose = -1;
        Tb_SetMode(TB_LOBBY);
    } else if ((pad->gamePressed & PADG_START) && v->owner) {
        Tb_BracketStart();
    }
}

/* A line of the bracket, from (x0, y0) along to x1, then up or down to y1 (a match's side: from where its entrant
   comes to the match's node). */
static void Tb_BrLine(f32 x0, f32 y0, f32 x1, f32 y1, u32 c) {
    f32 a = x0 < x1 ? x0 : x1;
    f32 b = x0 < x1 ? x1 : x0;

    Ps_Rect(a - 1.0f, y0 - 1.0f, b + 1.0f, y0 + 1.0f, c, c);
    if (y1 != y0) {
        Ps_Rect(x1 - 1.0f, (y0 < y1 ? y0 : y1) - 1.0f, x1 + 1.0f, (y0 < y1 ? y1 : y0) + 1.0f, c, c);
    }
}

static void Tb_BrBtnBox(s32 k, f32 *x0, f32 *x1) {
    if (Tb_BracketCount() == 3) { /* (the two names, then Back to the Lobby) */
        *x0 = 52.0f + 140.0f * (f32)k;
        *x1 = *x0 + 128.0f;
    } else if (Tb_BracketCount() == 1) {
        *x0 = 186.0f;
        *x1 = 326.0f;
    } else {
        *x0 = k == 0 ? 120.0f : 262.0f;
        *x1 = k == 0 ? 250.0f : 392.0f;
    }
}

static void Tb_DrawBracket(void) {
    PortLobbyView *v = &sTbLv;
    s32 size = v->tourSize;
    s32 focus = Tb_BrFocusMatch();
    u32 dim = Ps_Rgba(0x78, 0x80, 0xB0, 0x70);
    u32 bye = Ps_Rgba(0x50, 0x50, 0x60, 0x40);
    u32 gold = Ps_Rgba(0xFF, 0xD0, 0x48, 0x80);
    u32 glow = Ps_Mix(Ps_Rgba(0x58, 0xD8, 0xFF, 0x80), Ps_Rgba(0xE8, 0xFF, 0xFF, 0x80), Tb_Beat(48)) | 0x80000000u; /* (Ps_Mix: the colour alone) */
    s32 m;
    s32 l;
    s32 k;

    if (v->state != 2 || size < 2) {
        return;
    }
    Ps_Panel(TBO_KIT_WINDOW, 12.0f, 52.0f, 500.0f, 316.0f, 0x80);
    /* the lines: each match's two sides, from where they come to where they meet */
    for (m = 0; m < size - 1; m++) {
        f32 nx;
        f32 ny;
        s32 s;

        Tb_BrNode(m, &nx, &ny);
        for (s = 0; s < 2; s++) {
            s32 p = Tb_BrPart(m, s);
            f32 fx;
            f32 fy;
            u32 c = dim;

            Tb_BrFrom(m, s, &fx, &fy);
            if (p == -2) {
                c = bye;
            } else if (p >= 0 && v->tourWin[m] == p) {
                c = gold;
            } else if (m == focus && p >= 0) {
                c = glow;
            }
            Tb_BrLine(fx, fy, nx, ny, c);
        }
    }
    /* the final up to the champion */
    Ps_Rect(255.0f, BR_CH_Y1, 257.0f, Tb_BrMid() + 1.0f, v->tourChamp >= 0 ? gold : dim, v->tourChamp >= 0 ? gold : dim);
    /* the entrants' boxes */
    for (l = 0; l < size; l++) {
        s32 half = l >= size / 2;
        f32 y = Tb_BrLeafY(l - half * (size / 2));
        f32 x0 = half ? 512.0f - BR_LEAF_X1 : BR_LEAF_X0;
        f32 x1 = half ? 512.0f - BR_LEAF_X0 : BR_LEAF_X1;
        s32 e = v->tourLeaf[l];

        if (e < 0) {
            Ps_Pill(TBO_KIT_BAR, x0, y - 11.0f, x1, y + 11.0f, 0x40);
        } else if (e == v->tourChamp) {
            Ps_Pill(TBO_KIT_GOLD, x0, y - 11.0f, x1, y + 11.0f, 0x80);
        } else if (v->tourDrop[e] > 0) { /* (away: its place held) */
            Ps_Pill(TBO_KIT_BAR, x0, y - 11.0f, x1, y + 11.0f, 0x58);
        } else if (focus >= 0 && (v->tourA[focus] == e || v->tourB[focus] == e)) {
            Ps_Pill(TBO_KIT_SEL, x0 - 2.0f, y - 13.0f, x1 + 2.0f, y + 13.0f, 0x80);
        } else {
            Ps_Pill(TBO_KIT_BAR, x0, y - 11.0f, x1, y + 11.0f, v->tourGone[e] || Tb_BrOut(e) ? 0x58 : 0x80);
        }
    }
    /* the champion's box */
    if (v->tourChamp >= 0) {
        Ps_Pill(TBO_KIT_GOLD, 186.0f, BR_CH_Y0, 326.0f, BR_CH_Y1, 0x80);
    } else {
        Ps_Pill(TBO_KIT_BAR, 196.0f, BR_CH_Y0 + 2.0f, 316.0f, BR_CH_Y1 - 2.0f, 0x58);
    }
    /* the buttons */
    for (k = 0; k < Tb_BracketCount(); k++) {
        f32 x0;
        f32 x1;
        s32 act = Tb_BracketAct(k);

        Tb_BrBtnBox(k, &x0, &x1);
        if (k == sTb->brCur) {
            Ps_Pill(TBO_KIT_SEL, x0 - 2.0f, BR_BTN_Y - 2.0f, x1 + 2.0f, BR_BTN_Y + 26.0f, 0x80);
        } else {
            Ps_Pill(TBO_KIT_BAR, x0, BR_BTN_Y, x1, BR_BTN_Y + 24.0f, act == BR_ACT_START && !Tb_BracketCanStart() ? 0x58 : 0x80);
        }
    }
}

static void Tb_DrawBracketText(void) {
    static char line[96];
    PortLobbyView *v = &sTbLv;
    s32 size = v->tourSize;
    s32 focus = Tb_BrFocusMatch();
    s32 l;
    s32 k;

    if (v->state != 2 || size < 2) {
        return;
    }
    sprintf(line, Tb_Fmt("%d ENTRANTS"), (int)v->tourCount);
    Ps_Text(26.0f, Ps_TextTop(66.0f, 0.46f), line, 0.46f, 160.0f, 2);
    Ps_Align(2);
    Ps_Text(486.0f, Ps_TextTop(66.0f, 0.46f), v->tourOn >= 0 ? "A MATCH IS ON" : v->tour == 2 ? "TOURNAMENT OVER" : "TOURNAMENT ON", 0.46f, 160.0f, v->tour == 2 ? 4 : 5);
    Ps_Align(0);
    for (l = 0; l < size; l++) {
        s32 half = l >= size / 2;
        f32 y = Tb_BrLeafY(l - half * (size / 2));
        f32 x0 = half ? 512.0f - BR_LEAF_X1 : BR_LEAF_X0;
        f32 x1 = half ? 512.0f - BR_LEAF_X0 : BR_LEAF_X1;
        s32 e = v->tourLeaf[l];
        s32 on = e >= 0 && focus >= 0 && (v->tourA[focus] == e || v->tourB[focus] == e) && e != v->tourChamp;
        s32 tag = e >= 0 && v->tourDrop[e] == 0 && (v->tourGone[e] || e == v->tourMe);
        f32 room = x1 - x0 - (tag ? 50.0f : 24.0f);

        Ps_Align(half ? 2 : 0);
        if (e < 0) {
            Ps_Text(half ? x1 - 12.0f : x0 + 12.0f, Ps_TextTop(y, 0.5f), "BYE", 0.5f, 0.0f, 4);
        } else if (v->tourDrop[e] > 0) { /* its game fell silent: the place is held, the time left under the name */
            static char away[48];

            sprintf(away, Tb_Fmt("DISCONNECTED %d:%02d"), (int)(v->tourDrop[e] / 60), (int)(v->tourDrop[e] % 60));
            Ps_Text(half ? x1 - 12.0f : x0 + 12.0f, Ps_TextTop(y - 5.0f, 0.44f), v->tourName[e], 0.44f, x1 - x0 - 24.0f, 4);
            Ps_Text(half ? x1 - 12.0f : x0 + 12.0f, Ps_TextTop(y + 6.0f, 0.38f), away, 0.38f, x1 - x0 - 24.0f, 1);
        } else {
            Ps_Text(half ? x1 - 12.0f : x0 + 12.0f, Ps_TextTop(y, 0.54f), v->tourName[e], 0.54f, room,
                    on ? 1 : v->tourGone[e] || Tb_BrOut(e) ? 4 : e == v->tourMe ? 3 : 0);
        }
        Ps_Align(0);
        if (tag) {
            Ps_Align(1);
            Ps_Text(half ? x0 + 22.0f : x1 - 22.0f, Ps_TextTop(y, 0.34f), v->tourGone[e] ? "LEFT" : "YOU", 0.34f, 30.0f, v->tourGone[e] ? 4 : 0);
            Ps_Align(0);
        }
    }
    Ps_Align(1);
    Ps_Text(256.0f, Ps_TextTop(BR_CH_Y0 - 11.0f, 0.46f), "CHAMPION", 0.46f, 160.0f, 2);
    if (v->tourChamp >= 0) {
        Ps_Text(256.0f, Ps_TextTop((BR_CH_Y0 + BR_CH_Y1) * 0.5f, 0.7f), v->tourName[v->tourChamp], 0.7f, 124.0f, 0);
    } else {
        Ps_Text(256.0f, Ps_TextTop((BR_CH_Y0 + BR_CH_Y1) * 0.5f, 0.6f), "?", 0.6f, 0.0f, 4);
    }
    Ps_Text(256.0f, Ps_TextTop(Tb_BrMid() + 15.0f, 0.42f), "FINAL", 0.42f, 80.0f, focus == size - 2 && v->tour == 1 ? 1 : 4);
    if (v->tourChoose >= 0 && !v->phase) {
        Ps_Text(256.0f, Ps_TextTop(BR_BTN_Y - 9.0f, 0.42f), v->owner ? "THE TWO GAMES DISAGREE ON THIS MATCH: CHOOSE THE WINNER" : "THE OWNER IS CHOOSING THE WINNER",
                0.42f, 440.0f, 1);
    }
    for (k = 0; k < Tb_BracketCount(); k++) {
        f32 x0;
        f32 x1;
        s32 act = Tb_BracketAct(k);

        Tb_BrBtnBox(k, &x0, &x1);
        Ps_Text((x0 + x1) * 0.5f, Ps_TextTop(BR_BTN_Y + 12.0f, 0.54f), Tb_BracketActName(act), 0.54f, x1 - x0 - 14.0f,
                k == sTb->brCur ? 1 : act == BR_ACT_START && !Tb_BracketCanStart() ? 4 : 0);
    }
    Ps_Align(0);
}

/* The box's line on the bracket page: the match on or next, and its round; the champion. */
static char *Tb_BracketHelp(void) {
    static char line[224];
    PortLobbyView *v = &sTbLv;
    s32 m = Tb_BrFocusMatch();

    if (v->tour == 2) {
        if (v->tourChamp >= 0) {
            Tb_Subst(line, 224, "%s is the champion! Congratulations!", v->tourName[v->tourChamp], NULL, 0);
        } else {
            Ps_Copy(line, Tb_Fmt("The tournament is over."), 224);
        }
        if (v->owner) {
            Ps_Cat(line, " ", 224);
            Ps_Cat(line, Tb_Fmt("New Tournament draws another of the player places."), 224);
        }
        return line;
    }
    if (m < 0 || v->tourA[m] < 0 || v->tourB[m] < 0) {
        return "Waiting for the next match...";
    }
    if (v->tourChoose >= 0 && v->tourOn < 0) { /* the two games disagreed twice: the owner's choice */
        Tb_Subst(line, 224, "%s vs %s", v->tourName[v->tourA[m]], v->tourName[v->tourB[m]], 0);
        Ps_Cat(line, ": ", 224);
        Ps_Cat(line, Tb_Fmt(v->owner ? "The two games disagree on this match: choose the winner." : "The owner is choosing the winner."), 224);
        return line;
    }
    Tb_Subst(line, 224, v->tourOn >= 0 ? "Now: %s vs %s" : "Next: %s vs %s", v->tourName[v->tourA[m]], v->tourName[v->tourB[m]], 0);
    Ps_Cat(line, " (", 224);
    Ps_Cat(line, Tb_Fmt(Tb_BrRoundName(m)), 224);
    Ps_Cat(line, ").", 224);
    if (v->tourOn < 0 && (v->tourDrop[v->tourA[m]] > 0 || v->tourDrop[v->tourB[m]] > 0)) {
        static char wait[96];

        Tb_Subst(wait, 96, "Waiting for %s to come back.", v->tourName[v->tourDrop[v->tourA[m]] > 0 ? v->tourA[m] : v->tourB[m]], NULL, 0);
        Ps_Cat(line, " ", 224);
        Ps_Cat(line, wait, 224);
    } else if (v->tourOn < 0) {
        Ps_Cat(line, " ", 224);
        Ps_Cat(line, Tb_Fmt(v->owner ? "Start it when both are here!" : "The owner starts it."), 224);
    }
    return line;
}

/* What the screen reader says the bracket page's cursor is on. */
static void Tb_BracketFocus(char *focus) {
    s32 act = Tb_BracketAct(sTb->brCur);

    Ps_Copy(focus, act == BR_ACT_PICK_A || act == BR_ACT_PICK_B ? "Choose the winner: " : "", 160);
    Ps_Cat(focus, Tb_BracketActName(act), 160);
}

/* What the hosts say in the box at the foot of the screen (two lines at most). */
static char *Tb_Help(void) {
    static char rankedDiagnostic[700];
    static char loggedHub[700];
    char finishDiag[384], requestDiag[384];
    extern void DrNet_FinishDiagCopy(char *out, size_t size);
    extern void DrRanked_DiagnosticCopy(char *out, size_t size);
    DrNet_FinishDiagCopy(finishDiag, sizeof(finishDiag));
    DrRanked_DiagnosticCopy(requestDiag, sizeof(requestDiag));
    /* Keep full ranked/postfight diagnostics in stderr logs without replacing the player's help text. */
    if (finishDiag[0] || requestDiag[0]) {
        Ps_Copy(rankedDiagnostic, requestDiag, sizeof(rankedDiagnostic));
        if (finishDiag[0]) {
            if (rankedDiagnostic[0]) Ps_Cat(rankedDiagnostic, " | ", sizeof(rankedDiagnostic));
            Ps_Cat(rankedDiagnostic, finishDiag, sizeof(rankedDiagnostic));
        }
        if (strcmp(loggedHub, rankedDiagnostic) != 0) {
            fprintf(stderr, "bt3: ranked state: %s\n", rankedDiagnostic);
            Ps_Copy(loggedHub, rankedDiagnostic, sizeof(loggedHub));
        }
    }
    if (sTb->mode == TB_RKWAIT) {
        static char rankedLines[700];
        static char logged[700];
        int lobby = Port_LobbyPoll();
        int n;
        n = sprintf(rankedLines, "r=%d m=%.4s igual=%s q=%d poll=%d room=%d lobby=%d ",
                    sTbRk.role, sTbRk.match, sTbRk.queue_same_previous ? "sim" : "nao",
                    sTbRk.route_http[0], sTbRk.route_http[1], sTbRk.route_http[2], lobby);
        n += sprintf(rankedLines + n, "join=%.6s srv=%.6s abriu=%.6s ",
                     sTbRkJoinCode, sTbRk.server_code, sTbRkOpenedCode);
        n += sprintf(rankedLines + n, "pub=%.6s@%.4s resp=%.6s muda=%d%s%s",
                     sTbRk.room_published_code, sTbRk.room_published_match,
                     sTbRk.room_response_code, sTbRk.code_change_count,
                     sTbRk.room_kept_old ? " servidor manteve a sala antiga" : "",
                     sTbRkHostReopened && !sTbRk.room_kept_old ? " host reabriu lobby" : "");
        if (strcmp(logged, rankedLines) != 0) {
            fprintf(stderr, "bt3: ranked diagnostic: %s\n", rankedLines);
            Ps_Copy(logged, rankedLines, sizeof(logged));
        }
        if (Tb_RkMsg(sTbRk.msg)[0] != 0) {
            return Tb_RkMsg(sTbRk.msg);
        }
        return Tb_Tri("Searching for a rival of your level...",
                      "Buscando um rival do seu nível...",
                      "Buscando un rival de tu nivel...");
    }
    if (sTb->say > 0 && (sTb->mode == TB_HUB || sTb->mode == TB_RANKED)) {
        return sTb->sayLine;
    }
    if (sTb->mode == TB_RANKED && (sTbRk.http_status >= 400 || sTbRk.error_field[0])) {
        sprintf(rankedDiagnostic, "http=%d error=%s", sTbRk.http_status, sTbRk.error_field);
        return rankedDiagnostic;
    }
    if (sTb->mode == TB_BOARD && sTbCommunityBoard) {
        if (sTbCommunity.board_http_status >= 400 || sTbCommunity.board_error_field[0]) {
            sprintf(rankedDiagnostic, "http=%d error=%s", sTbCommunity.board_http_status, sTbCommunity.board_error_field);
            return rankedDiagnostic;
        }
        if (sTbCommunity.http_status >= 400 || sTbCommunity.error_field[0]) {
            sprintf(rankedDiagnostic, "http=%d error=%s", sTbCommunity.http_status, sTbCommunity.error_field);
            return rankedDiagnostic;
        }
    }
    if (sTb->say > 0) { /* (why a search failed: Tb_Say) */
        return sTb->sayLine;
    }
    switch (sTb->mode) {
    case TB_HUB:
        return sTbHubSay[sTb->hubCur];
    case TB_CROSS:
        if (!Match_CrossPlayKey()) {
            return "CrossPlay needs the official build of the game: this one cannot search the PC service.";
        }
        return sCxCur == 0 ? "One on one or teams, as on the PC."
               : sCxCur == 1 ? "Only PC players: you join a room a PC player has opened. Another Android is never your rival here."
               : sCxCur == 2 ? "A room with a code on the PC service: PC and Android friends can all join it."
                             : "Type the code of a CrossPlay room, made on a PC or on an Android.";
    case TB_ROOM:
        return sRmCur == 0 ? "One on one or teams of up to five." : sRmCur == 1 ? "How long a round lasts." : "Your room gets a code: give it to your friend, they type it on Join Room.";
    case TB_SUBMENU:
        return Tb_Tri("Choose an option to continue.", "Escolha uma opção para continuar.", "Elige una opción para continuar.");
    case TB_FLAGS:
        return Tb_Tri("Choose the country flag shown beside your name in rankings and online matches.",
                      "Escolha a bandeira exibida ao lado do seu nome no ranking e nas partidas online.",
                      "Elige la bandera mostrada junto a tu nombre en el ranking y partidas en línea.");
    case TB_CREATE:
        return sTb->crCur == CR_ADDR ? "No code: the others type your address and this port on Join by Address. Left / right, L1 / R1 change it."
                                     : "Your lobby gets a code: give it to your friends, they type it on Join. Set the rules on its page!";
    case TB_JOIN:
        return "Enter the lobby's code, or Paste the one they sent you! Then Join: to play, or to watch from the stands.";
    case TB_ADDR:
        return "Type the lobby owner's address, and :port if it is not 7000. Then Join!";
    case TB_WAIT:
        return sTb->found ? "Here we go! The match is starting!" : "Looking for a worthy challenger... Warm up in Training meanwhile!";
    case TB_BLOCK:
        if (sTb->lang == 1) return "Busca rápida exige os dados originais do disco. Com modificações, jogue com amigos numa sala.";
        if (sTb->lang == 2) return "La búsqueda rápida exige los datos originales del disco. Con modificaciones, juega con amigos en una sala.";
        return "Quick match requires the original disc data. With modifications, play friends in a lobby.";
    case TB_SPAR:
        return "Warm up at the tournament while we search! Pick yourself and a sparring partner.";
    case TB_QUICK:
        return sTb->qkCur == 1 ? "Auto: rivals near you first. A region: players there first, everyone after 40 s. Anywhere: the fastest."
                               : "Pick a battle and we'll find you a rival! No time limit, and the game runs a little faster.";
    case TB_Q22:
        return "Four players, two teams of two: your partner and your rivals are drawn. The Tag Team room opens when the line is full.";
    case TB_Q22L:
        return sQ2.phase == 2 ? "Here we go! The room is opening." : "Waiting for four players. Triangle leaves the line.";
    case TB_NAME:
        return "Pick your letters, then Done! Square deletes, Start finishes.";
    case TB_PROFILE:
        return "Show everyone who you are! This is the name your rivals see.";
    case TB_RANKED:
        if (sTbRk.state < 0 || sTbRk.msg == DRMSG_CONFIRMED || sTbRk.msg == DRMSG_UPDATED || sTbRk.msg == DRMSG_WAIT_RIVAL ||
            sTbRk.msg == DRMSG_DISPUTED || sTbRk.msg == DRMSG_VOID || sTbRk.msg == DRMSG_ENDED_NO_POINTS) {
            if (Tb_RkMsg(sTbRk.msg)[0] != 0) {
                return Tb_RkMsg(sTbRk.msg);
            }
        }
        return sTb->rkCur == RK_BATTLE ? "Single or team fights. No time limit, at the standard speed."
               : sTb->rkCur == RK_SEARCH ? "Find a rival of your level! Points change when both results agree."
               : sTb->rkCur == RK_BOARD ? "The best fighters of the community, by their Elo points."
                                        : "Load your profile again from the service.";
    case TB_RKWAIT:
        if (Tb_RkMsg(sTbRk.msg)[0] != 0) {
            return Tb_RkMsg(sTbRk.msg);
        }
        return "Searching for a rival of your level...";
    case TB_BOARD:
        return Tb_Tri("Top 10 world fighters by Elo points. Press X to refresh.",
                      "Top 10 mundial dos melhores guerreiros por pontos Elo. Aperte X para atualizar.",
                      "Top 10 mundial de los mejores guerreros por puntos Elo. Pulsa X para actualizar.");
    case TB_LOBBY:
        if (sTbLv.state == 1) {
            return !sTbLv.owner ? "Knocking at the lobby's door..." : sTbLv.port > 0 ? "Opening your lobby! The others join it with your address." : "Opening your lobby! The others join it with its code.";
        }
        if (sTbLv.state == 3) {
            return "You are out of that lobby. OK takes you back to the online menu.";
        }
        if (sTb->lbChat) {
            return "Type a line for everyone in the lobby, then Done! Start sends it too.";
        }
        if (!sTbLv.owner) {
            return "Welcome to the lobby! Its owner picks who plays and starts the match. Chat while you wait!";
        }
        if (sTbLv.mode && sTbLv.tour != 1) {
            return "Tournament: Entrants sets the player places. Move people into them (you too, to play), then Start Tournament!";
        }
        return sTbLv.code[0] != 0 ? "Your lobby is open! Give the others its code: they type it on Join. Then put two of you in 1P and 2P."
                                  : "Your lobby is open! The others join with your address and port (Join by Address). Then 1P and 2P.";
    case TB_BRACKET:
        return Tb_BracketHelp();
    }
    return "";
}

/* Each page's title (by TB_ mode), as its heading shows it and the screen reader says it. */
static char *sTbTitle[TB_MODES] = {"Tenkaichi Budokai Online", "New Lobby", "Join", "Searching", "Profile", "Profile", "Quick Match",
                                   "Train While Waiting", "Dragon Net Online", "Lobby", "Tournament", "Join by Address", "Ranked", "Searching",
                                   "Ranking", "2 vs 2", "2 vs 2 Lobby", "CrossPlay", "Create Room", "Online", "Flag"};

#include "port_tbo_look.inc" /* the screens as their approved templates: header, box, prompts and the main pages */

/* ---- the screen reader (port/src/gs/a11y.c; silent unless the player has it on). The game's own screens are read
   from their state by port/src/a11y_game.c; these pages say what they show themselves: the page's title as it opens,
   then what the cursor is on (and its value), the code or the name typed so far, and the notes. The hosts' line is
   the box's, which the reader reads as it reads the game's. ---- */
extern void PortA11y_Say(const char *text, int flags);
#define TB_SAY_INTERRUPT 1

/* A lobby's code letter by letter ("J D Y 2 T E"). */
static void Tb_Spell(char *out, const char *code, s32 max) {
    s32 n = 0;
    s32 i;

    for (i = 0; code[i] != 0 && n < max - 3; i++) {
        if (n > 0) {
            out[n++] = ' ';
        }
        out[n++] = code[i];
    }
    out[n] = 0;
}

/* What a keypad's cursor is on: a key's character, or a button's label. */
static void Tb_KeyFocus(char *out, s32 rows, char (*keys)[KEY_COLS + 1], const TbKeyBtn *b, s32 nb) {
    s32 k;

    out[0] = 0;
    if (sTb->keyRow < rows) {
        out[0] = keys[sTb->keyRow][sTb->keyCol];
        out[1] = 0;
        return;
    }
    for (k = 0; k < nb; k++) {
        if (sTb->keyRow == rows + b[k].row && sTb->keyCol >= b[k].c0 && sTb->keyCol <= b[k].c1) {
            Ps_Copy(out, b[k].label, 32);
        }
    }
}

/* Once a frame, after the page's update. */
static void Tb_Speak(void) {
    static s32 mode = -1;
    static char said[160];
    static char typed[40];
    static s32 noted;
    char focus[160];
    char part[64];
    char now[40];

    if (sTb->frames == 0) { /* (the screens opened again) */
        mode = -1;
        typed[0] = 0;
    }
    focus[0] = 0;
    now[0] = 0;
    switch (sTb->mode) {
    case TB_HUB:
        Ps_Copy(focus, sTbHubName[sTb->hubCur], 160);
        if (!sTbHubReady[sTb->hubCur]) {
            Ps_Cat(focus, ", soon", 160);
        }
        break;
    case TB_CROSS:
        Ps_Copy(focus, sCxCur == 0 ? (sCxQueue ? "Battle: TEAMS (UP TO 5)" : "Battle: ONE ON ONE") : sCxCur == 1 ? "Quick Match" : sCxCur == 2 ? "Create Room" : "Join Room", 160);
        break;
    case TB_ROOM:
        Ps_Copy(focus, sRmCur == 0 ? (sRmBattle ? "Battle: TEAMS (UP TO 5)" : "Battle: ONE ON ONE") : sRmCur == 1 ? "Time" : "Create Room", 160);
        if (sRmCur == 1) {
            Ps_Cat(focus, ": ", 160);
            Ps_Cat(focus, sTbTime[sRmTime], 160);
        }
        break;
    case TB_CREATE: {
        Ps_Copy(focus, sTbCreateLabel[sTb->crCur], 160);
        Tb_CreateValue(part, sTb->crCur);
        if (part[0] != 0) {
            Ps_Cat(focus, ": ", 160);
            Ps_Cat(focus, part, 160);
        }
        break;
    }
    case TB_JOIN:
        Tl_JoinFix(); /* (the template's keys: port_tbo_look.inc) */
        if (sTb->keyRow == TL_JOIN_ROWS - 1 && sTb->keyCol == TL_JOIN_DELETE) {
            Ps_Copy(focus, "DELETE", 160);
        } else if (sTb->keyRow == TL_JOIN_ROWS - 1 && sTb->keyCol == TL_JOIN_OK) {
            Ps_Copy(focus, "JOIN", 160);
        } else {
            focus[0] = kTlJoinKeys[sTb->keyRow][sTb->keyCol];
            focus[1] = 0;
        }
        Ps_Copy(now, sTb->code, 40);
        break;
    case TB_ADDR:
        Tb_KeyFocus(focus, ADDR_ROWS, sTbAddrKeys, sTbAddrBtn, 3);
        Ps_Copy(now, sTb->addr, 40);
        break;
    case TB_NAME:
        Tb_KeyFocus(focus, NAME_ROWS, sTbNameKeys[sTb->lower], sTbNameBtn, 4);
        Ps_Copy(now, sTb->typed, 40);
        break;
    case TB_WAIT:
        if (sTb->found) {
            Ps_Copy(focus, "Your rival is here! The match begins.", 160);
            if (Port_LobbyRivalRegion()[0] != 0) {
                Ps_Cat(focus, " Your rival is from ", 160);
                Ps_Cat(focus, (char *)Port_LobbyRivalRegion(), 160);
            }
        } else if (sTb->host == 2) {
            Ps_Copy(focus, sTb->queue ? "Quick match, teams: searching" : "Quick match, one on one: searching", 160);
        } else {
            Ps_Copy(focus, "Joining lobby ", 160);
            Tb_Spell(part, sTb->code, 64);
            Ps_Cat(focus, part, 160);
        }
        break;
    case TB_QUICK:
        if (sTb->qkCur == 0) {
            Ps_Copy(focus, sTb->queue ? "Battle: teams" : "Battle: one on one", 160);
        } else if (sTb->qkCur == 1) {
            Ps_Copy(focus, "Region: ", 160);
            Ps_Cat(focus, sTbRegionName[sTb->region], 160);
        } else {
            Ps_Copy(focus, "Search", 160);
        }
        break;
    case TB_SPAR:
        if (sTb->spCur == 0) {
            Ps_Copy(focus, "You: ", 160);
            Ps_Cat(focus, Tb_Fighter(sTb->spMe), 160);
        } else if (sTb->spCur == 1) {
            Ps_Copy(focus, "Partner: ", 160);
            Ps_Cat(focus, Tb_Fighter(sTb->spFoe), 160);
        } else {
            Ps_Copy(focus, "Start training", 160);
        }
        break;
    case TB_BLOCK:
        Ps_Copy(focus, "No quick match. Quick match needs the original disc's data; with friends, both need the same data.", 160);
        break;
    case TB_LOBBY:
        Tb_LobbyFocus(focus, now);
        break;
    case TB_RANKED: {
        static char *label[RK_COUNT] = {"Search for a Rival", "Ranking", "Update Profile"};

        Ps_Copy(focus, label[sTb->rkCur], 160);
        if (sTb->rkCur == RK_BATTLE) {
            Ps_Cat(focus, sTb->rkMode ? ": team" : ": single", 160);
        }
        break;
    }
    case TB_RKWAIT:
        Ps_Copy(focus, sTbRk.state == 3 ? "Rival found. Connecting" : "Ranked: searching for a rival", 160);
        break;
    case TB_BOARD:
        Ps_Copy(focus, sTbRk.board == 2 && sTbRk.boardCount > 0 ? "First: " : "Ranking", 160);
        if (sTbRk.board == 2 && sTbRk.boardCount > 0) {
            Ps_Cat(focus, sTbRk.boardName[0], 160);
        }
        break;
    case TB_BRACKET:
        Tb_BracketFocus(focus);
        break;
    default:
        Ps_Copy(focus, "Name: ", 160);
        Ps_Cat(focus, (char *)Port_NetNameGet(), 160);
        break;
    }
    if (sTb->mode != mode) {
        static char line[224];

        mode = sTb->mode;
        Ps_Copy(line, sTbTitle[mode], 224);
        Ps_Cat(line, ". ", 224);
        Ps_Cat(line, focus, 224);
        PortA11y_Say(line, TB_SAY_INTERRUPT);
        Ps_Copy(said, focus, 160);
        Ps_Copy(typed, now, 40);
    } else { /* what was typed, then where the cursor went (one line: two in one blank, the second cuts the first) */
        static char line[256];
        s32 k;

        line[0] = 0;
        for (k = 0; now[k] == typed[k] && now[k] != 0; k++) {
        }
        if (now[k] != typed[k]) { /* the code or the name typed so far */
            Ps_Copy(typed, now, 40);
            Ps_Copy(line, sTb->mode == TB_JOIN ? "Code: " : sTb->mode == TB_ADDR ? "Address: " : sTb->mode == TB_LOBBY ? "Chat: " : "Name: ", 256);
            if (sTb->mode == TB_JOIN) {
                Tb_Spell(part, now, 64);
                Ps_Cat(line, now[0] != 0 ? part : "empty", 256);
            } else {
                Ps_Cat(line, now[0] != 0 ? now : "empty", 256);
            }
        }
        for (k = 0; focus[k] == said[k] && focus[k] != 0; k++) {
        }
        if (focus[k] != said[k]) {
            Ps_Copy(said, focus, 160);
            if (line[0] != 0) {
                Ps_Cat(line, ". ", 256);
            }
            Ps_Cat(line, focus, 256);
        }
        if (line[0] != 0) {
            PortA11y_Say(line, TB_SAY_INTERRUPT);
        }
    }
    if (sTb->note > 0 && !noted) { /* a note (copied, a code that did not work ...) */
        PortA11y_Say(sTb->noteLine, 0);
    }
    {   /* the lobby: what happened (who came, the chat) as it comes */
        static unsigned heard;
        static char line[200];

        if (sTb->mode == TB_LOBBY && sTbLv.state == 2 && sTbLv.logCount > 0 && sTbLv.logTotal != heard) {
            s32 e = sTbLv.logCount - 1;

            if (sTbLv.logName[e][0] != 0) {
                Ps_Copy(line, sTbLv.logName[e], 200);
                Ps_Cat(line, ": ", 200);
                Ps_Cat(line, sTbLv.logText[e], 200);
            } else {
                Tb_LobbyLine(line, 200, sTbLv.logText[e]);
            }
            PortA11y_Say(line, 0);
        }
        heard = sTbLv.logTotal;
    }
    noted = sTb->note > 0;
}

/* The hosts' line (Tl_Say, else Tb_Help) in the templates' box across the foot of the screen (Tl_Box, Tl_BoxText):
   sTbTalk says whether it is up. */
static s32 sTbTalk;

/* What a page draws comes in from the left as it opens, as the hub's bars do (the hub moves its own: Tb_DrawHub);
   the title, the player card and the box stay where they are. The name's keypad comes in over the profile, which
   stays (on: 2 for the keypad). */
static void Tb_PageIn(s32 on) {
    Ps_SetShift(0.0f);
    /* (every page's pieces come in one after another; the light and the jump of the chosen plate always) */
    Ps_SetAnim(on && sTb->mode != TB_BLOCK && sTb->mode != TB_NAME && sTbAnimT < 100 ? sTbAnimT : -1, sTb->frames, sTbPop);
}

static void Tb_Draw(void) {
    if (Tl_Laid()) { /* (the templates' pages: their pieces come in from the left one after another, Tl_In) */
        Tb_PageIn(0);
        Tb_RaditzBust(0.0f);
        Tb_PageIn(1);
        Tl_Page();
        Tb_PageIn(0);
    } else {
    Tb_PageIn(1);
    switch (sTb->mode) {
    case TB_HUB:
        Tb_DrawHub();
        break;
    case TB_SUBMENU:
        Tb_DrawSubmenu();
        break;
    case TB_FLAGS:
        Tb_DrawFlags();
        break;
    case TB_CREATE:
        Tb_DrawCreate();
        break;
    case TB_JOIN:
        Tb_DrawJoin();
        break;
    case TB_ADDR:
        Tb_DrawAddr();
        break;
    case TB_WAIT:
        Tb_DrawWait();
        break;
    case TB_QUICK:
        Tb_DrawQuick();
        break;
    case TB_Q22:
        Tb_DrawQ22();
        break;
    case TB_Q22L:
        Tb_DrawQ22L();
        break;
    case TB_SPAR:
        Tb_DrawSpar();
        break;
    case TB_BLOCK:
        break; /* (drawn last, over the rest) */
    case TB_LOBBY:
        Tb_DrawLobby();
        break;
    case TB_RANKED:
        Tb_DrawRanked();
        break;
    case TB_RKWAIT:
        Tb_DrawRankedWait();
        break;
    case TB_BOARD:
        Tb_DrawBoard();
        break;
    case TB_CROSS:
        Tb_DrawCross();
        break;
    case TB_ROOM:
        Tb_DrawRoom();
        break;
    case TB_BRACKET:
        Tb_DrawBracket();
        break;
    default:
        Tb_DrawProfile();
        break;
    }
    Tb_PageIn(0);
    }
    {   /* the game's box with the hosts' line (the buttons under it: Tb_DrawText); in a lobby what happened last */
        u16 *box = NULL;

        if (sTb->mode == TB_LOBBY && !sTb->lbChat && sTb->say <= 0) {
            box = Tb_LobbyBox();
        }
        sTbTalk = box == NULL && sTb->mode != TB_PROFILE; /* (the profile\'s own windows fill that side) */
        if (box != NULL) { /* (a lobby's last happenings: three lines, the game's box) */
            MsgWin_PortDrawString(box);
        } else if (sTb->mode != TB_PROFILE) {
            Tl_Box(); /* (the templates' box: across the foot of the screen) */
        }
    }
    if (sTb->mode == TB_BLOCK) {
        Tb_DrawBlock();
    }
}

static void Tb_DrawText(void) {
    char **title = sTbTitle;

    /* its capitals centred on the crest beside it (y 32); up to the player card */
    /* (it floats: a slow rise and fall of a few units) */
    (void)title;
    Tl_Header(); /* (the templates' header: the menu's name over the page's title) */
    Tb_PageIn(1);
    switch (Tl_Laid() ? -1 : sTb->mode) {
    case -1: /* (the templates' pages: their words are drawn with them, Tl_Page) */
        break;
    case TB_HUB:
        Tb_DrawHubText();
        break;
    case TB_SUBMENU:
        Tb_DrawSubmenuText();
        break;
    case TB_FLAGS:
        Tb_DrawFlagsText();
        break;
    case TB_CREATE:
        Tb_DrawCreateText();
        break;
    case TB_JOIN:
        Tb_DrawJoinText();
        break;
    case TB_ADDR:
        Tb_DrawAddrText();
        break;
    case TB_WAIT:
        Tb_DrawWaitText();
        break;
    case TB_QUICK:
        Tb_DrawQuickText();
        break;
    case TB_Q22:
        Tb_DrawQ22Text();
        break;
    case TB_Q22L:
        Tb_DrawQ22LText();
        break;
    case TB_SPAR:
        Tb_DrawSparText();
        break;
    case TB_BLOCK:
        break;
    case TB_LOBBY:
        Tb_DrawLobbyText();
        break;
    case TB_RANKED:
        Tb_DrawRankedText();
        break;
    case TB_RKWAIT:
        Tb_DrawRankedWaitText();
        break;
    case TB_BOARD:
        Tb_DrawBoardText();
        break;
    case TB_CROSS:
        Tb_DrawCrossText();
        break;
    case TB_ROOM:
        Tb_DrawRoomText();
        break;
    case TB_BRACKET:
        Tb_DrawBracketText();
        break;
    default:
        Tb_DrawProfileText();
        break;
    }
    Tb_PageIn(0);
    if (sTbTalk) { /* (the calls straight in: a local pointer here is the game's 4-byte kind) */
        if (Tl_Say()[0] != 0) {
            Tl_BoxText(Tl_Say());
        } else {
            Tl_BoxText(Tb_Help());
        }
    }
    if (sTb->mode == TB_LOBBY) {
        Tb_DrawLobbyWin();
    }
    /* (no status and no title under it: "ONLINE" was not whether the game is connected, and the title is the
       screen's heading) */
    if (sTb->mode == TB_BLOCK) {
        Tb_DrawBlockText();
    }
    if (sTb->mode == TB_NAME) {
        Tb_PageIn(2);
        Tb_DrawName();
        Tb_PageIn(0);
    }
    if (sTb->note > 0) {
        s32 a = sTb->note > 16 ? 0x80 : sTb->note * 8;

        Ps_Align(1);
        Ps_TextEx(256.0f, 330.0f, sTb->noteLine, 0.52f, 480.0f, Ps_Rgba(0xFF, 0xF8, 0xB0, a), Ps_Rgba(0xFF, 0xC8, 0x30, a), Ps_Rgba(0x5C, 0x24, 0x08, a));
        Ps_Align(0);
    }
}

/* ----------------------------------------------------------------------------------------------- the frame loop */
/* From the main menu's item until triangle on the hub. Returns 1 when it was left for "Train While Waiting" (the
   search is still on; Duel_Main goes on to the Ultimate Training menu), 0 back to the main menu. */
/* The Duel menu's screen unpacked (the windows' data), while the screens run. */
static void *sTbWinRes;

static void Tb_WinInit(void) {
    void *icons;

    sTbWinRes = Sprite_Unpack(MPACK_AT(gMenuArc5, 1), NULL, NULL); /* (Duel_Main: DuelMenu_Run(1)) */
    icons = MPACK_AT(sTbWinRes, 24);
    Res_RelocateOffsets(&icons, icons, icons);
    IconWin_Init(MPACK_AT(sTbWinRes, 23), icons);
    IconWin_PortHideWords(); /* "Versus Menu" and its emblem: the screens' own title is written there */
    IconWin_Open();
    MsgWin_Init(MPACK_AT(sTbWinRes, 22), MPACK_AT(sTbWinRes, 21), 1, 0);
    MsgWin_SetText(NULL); /* the box only: the hosts' lines are the screens' own (Tb_BoxLine) */
    MsgWin_PortSameTop();
    MsgWin_Open();
}

static void Tb_WinTerm(void) {
    if (sTbWinRes == NULL) {
        return;
    }
    MsgWin_Term();
    IconWin_Term();
    Heap_Free(sTbWinRes);
    sTbWinRes = NULL;
}

/* ---- touch: a finger on an option chooses it and presses it ---- */
extern s32 Ps_Tap(f32 *x, f32 *y);
extern s32 Ps_Scroll(f32 *ox, f32 *oy, f32 *dx, f32 *dy);
extern u32 Ps_PromptTap(f32 x, f32 y);

static void Tb_TouchRows(f32 x, f32 y, s32 *cur, s32 count, f32 y0, f32 step, f32 h) {
    s32 i;

    for (i = 0; i < count; i++) {
        f32 top = y0 + step * (f32)i;

        if (x >= 8.0f && x <= 306.0f && y >= top - 3.0f && y < top + h + 3.0f) {
            *cur = i;
            gPad[0].gamePressed |= PADG_CROSS;
        }
    }
}

static void Tb_TouchKeys(f32 x, f32 y, s32 rows, char (*keys)[KEY_COLS + 1], const TbKeyBtn *b, s32 nb, f32 left, f32 top, f32 step) {
    f32 by = top + step * (f32)rows + 4.0f;
    s32 r, c, k;

    for (r = 0; r < rows; r++) {
        for (c = 0; c < KEY_COLS; c++) {
            f32 kx = left + 36.0f * (f32)c;
            f32 ky = top + step * (f32)r;

            if (keys[r][c] != ' ' && x >= kx - 2.0f && x < kx + 32.0f + 2.0f && y >= ky && y < ky + step) {
                sTb->keyRow = r;
                sTb->keyCol = c;
                gPad[0].gamePressed |= PADG_CROSS;
                return;
            }
        }
    }
    for (k = 0; k < nb; k++) {
        f32 y0 = by + step * (f32)b[k].row;

        if (x >= left + 36.0f * (f32)b[k].c0 && x <= left + 36.0f * (f32)b[k].c1 + 32.0f && y >= y0 && y < y0 + step) {
            sTb->keyRow = rows + b[k].row;
            sTb->keyCol = b[k].c0;
            gPad[0].gamePressed |= PADG_CROSS;
            return;
        }
    }
}

static void Tb_Touch(void) {
    static f32 sTbDragY;
    f32 x, y, ox, oy, dx, dy;
    s32 i;

    if (Ps_Scroll(&ox, &oy, &dx, &dy)) {
        /* Direct vertical drag-scroll ONLY when finger drags inside the left menu list column. */
        if (ox >= 8.0f && ox <= 310.0f && oy >= 72.0f && oy <= 400.0f &&
            (sTb->mode == TB_HUB || sTb->mode == TB_FLAGS || sTb->mode == TB_RANKED ||
             sTb->mode == TB_CREATE || sTb->mode == TB_PROFILE || sTb->mode == TB_ROOM)) {
            sTbDragY += dy;
            if (sTbDragY <= -24.0f) {
                gPad[0].gameRepeat |= PADG_DOWN;
                sTbDragY += 24.0f;
            } else if (sTbDragY >= 24.0f) {
                gPad[0].gameRepeat |= PADG_UP;
                sTbDragY -= 24.0f;
            }
        } else {
            sTbDragY = 0.0f;
        }
    }
    if (!Ps_Tap(&x, &y)) {
        return;
    }
    sTbDragY = 0.0f;
    if (Tl_Touch(x, y)) { /* (the templates' pages) */
        return;
    }
    {
        u32 btn = Ps_PromptTap(x, y);
        if (btn != 0) {
            gPad[0].gamePressed |= btn;
            return;
        }
    }
    switch (sTb->mode) {
    case TB_HUB:
        for (i = 0; i < HUB_ROWS; i++) {
            f32 y0 = Tb_HubRowY(i);

            if (x < Ps_Left() + 300.0f && y >= y0 - 2.0f && y < y0 + Tb_HubRowH(i) + 2.0f) {
                sTb->hubCur = sTbHubOrder[i];
                gPad[0].gamePressed |= PADG_CROSS;
            }
        }
        break;
    case TB_RANKED:
        Tb_TouchRows(x, y, &sTb->rkCur, RK_COUNT, TB_RK_ROWS_Y, TB_ROW, TB_ROW_H);
        break;
    case TB_CREATE:
        Tb_TouchRows(x, y, &sTb->crCur, CR_COUNT, CR_Y, CR_STEP, 36.0f);
        break;
    case TB_CROSS:
        Tb_TouchRows(x, y, &sCxCur, CX_ROWS, CX_ROWS_Y, CX_STEP, TB_ROW_H);
        break;
    case TB_ROOM:
        Tb_TouchRows(x, y, &sRmCur, 3, RM_ROWS_Y, TB_ROW, TB_ROW_H);
        break;
    case TB_SPAR:
        Tb_TouchRows(x, y, &sTb->spCur, 3, 96.0f, 42.0f, TB_ROW_H);
        break;
    case TB_QUICK:
        Tb_TouchRows(x, y, &sTb->qkCur, 3, 96.0f, 42.0f, TB_ROW_H);
        break;
    case TB_PROFILE:
        Tb_TouchRows(x, y, &sTb->prCur, PR_COUNT, 102.0f, 42.0f, TB_ROW_H);
        break;
    case TB_FLAGS:
        for (i = 0; i < 7; i++) {
            s32 flag = sTb->flagTop + i;
            f32 cy = 106.0f + (f32)i * 26.0f;
            if (flag < 32 && x >= 8.0f && x <= 306.0f && y >= cy - 13.0f && y < cy + 13.0f) {
                sTb->subCur = flag;
                gPad[0].gamePressed |= PADG_CROSS;
                break;
            }
        }
        break;
    case TB_JOIN:
        Tb_TouchKeys(x, y, KEY_ROWS, sTbKeys, sTbJoinBtn, 4, 24.0f, 122.0f, 31.0f);
        break;
    case TB_ADDR:
        Tb_TouchKeys(x, y, ADDR_ROWS, sTbAddrKeys, sTbAddrBtn, 3, 24.0f, 122.0f, 31.0f);
        break;
    case TB_NAME:
        Tb_TouchKeys(x, y, NAME_ROWS, sTbNameKeys[sTb->lower], sTbNameBtn, 4, 94.0f, 134.0f, 34.0f);
        break;
    default:
        break;
    }
}

s32 PortTbo_Run(void) {
    s32 train;
    s32 crossSearch = 0; /* back with CrossPlay's search still on */

    sTb = Heap_Alloc(sizeof(TboScreen), 0x20, 0, 2);
    memset(sTb, 0, sizeof(TboScreen));
    sTb->hubCur = HUB_FRIENDLY;
    sTb->subTab = -1;
    sTb->tagAvailable = 0;
    sTb->hubY = Tb_HubRowY(Tb_HubRow(HUB_FRIENDLY));
    Tb_LoadChoices();
    { extern s32 Port_TagAvailable(void); sTb->tagAvailable = Port_TagAvailable(); }
    Port_NetNameGet();
    Port_LobbyHelloAsk(); /* (once per opening, as Dragon Net Battle's window did: is this release still let in; the
                             service's clock for the signed requests) */
    Port_DataFingerprintNeed(); /* (computed now if the data check did not: Android has none; ready by the time a search
                                   asks for it) */
    gPortTboSpar = 0;
    if (Port_LobbyWantsScreen()) { /* in a lobby (joined from Dragon Net Battle, or the screens left meanwhile): its page */
        Port_LobbyView(&sTbLv);
        Tb_LobbyOpen();
    } else if (Port_LobbyInBackground()) { /* back with a search on (from the main menu after training): its page again */
        Port_LobbyBackground(0);
        sTb->host = sTbBgKind;
        sTb->queue = sTbBgQueue;
        Ps_Copy(sTb->code, sTbBgCode, CODE_LEN + 1);
        sTb->waitBack = TB_HUB;
        if (Match_CrossPlay()) { /* CrossPlay's search or room: still on the PC's service, and back to its page */
            sCxOn = 1;
            crossSearch = 1;
            sTb->waitBack = TB_CROSS;
            sTbWaitCross = sTb->host == 2;
        }
        Tb_SetMode(TB_WAIT);
    }
    if (!crossSearch) {
        sCxOn = 1;
        Tb_CrossOff(); /* (the screens open on Dragon Net: CrossPlay's service is its page's alone) */
    }
    DrNet_PresenceActive(DrNet_Mode() == 0); /* the players online: counted while these screens are up (Dragon Net) */
    GsDraw_ScreenScaleCap(16);   /* (at most 4x here: gs_draw.c; the player's own after; and in a session, gs_draw.c sScreenAside) */
    GsDraw_ScreenScaleFloor(12); /* (at least 3x: keeps Raditz and letters sharp without tanking mobile GPUs to 30 FPS) */
    Port_EscQuit(0);
    Tb_WinInit();
    ColorFade_StartIn(0, 0, 0, 0x14);
    sTbAnimT = sTbRadT = 0;
    while (1) {
        s32 live;

        Job_Run();
        Gfx_BeginFrame();
        Pad_Update();
        if (Port_EscTake() && !sTb->typing) {
            gPad[0].gamePressed |= PADG_TRIANGLE;
        }
        if (gPad[0].gamePressed & PADG_CIRCLE) { /* (circle is Back, as the templates show it; triangle still is) */
            gPad[0].gamePressed |= PADG_TRIANGLE;
        }
        Snd_Update();
        ColorFade_Update();
        live = !sTb->leaving && ColorFade_IsInDone();
        sTbAnimT = ColorFade_IsInDone() || sTb->leaving ? (sTbAnimT < 1000 ? sTbAnimT + 1 : sTbAnimT) : 0;
        if (ColorFade_IsInDone() && sTbRadT < 1000) {
            sTbRadT++;
        }
        Ps_PromptsClear();
        Port_LobbyView(&sTbLv);
        if (live) {
            Tb_Touch();
        }
        if (sTb->mode >= TB_RANKED || sTb->rkLobby) {
            DrRanked_Poll(&sTbRk);
        }
        Bt3Profile_Poll(&sTbCommunity);
        switch (sTb->mode) {
        case TB_HUB:
            Tb_HubUpdate(live);
            break;
        case TB_SUBMENU:
            Tb_SubmenuUpdate(live);
            break;
        case TB_FLAGS:
            Tb_FlagUpdate(live);
            break;
        case TB_RANKED:
            Tb_RankedUpdate(live);
            break;
        case TB_RKWAIT:
            Tb_RankedWaitUpdate(live);
            break;
        case TB_BOARD:
            Tb_BoardUpdate(live);
            break;
        case TB_CROSS:
            Tb_CrossUpdate(live);
            break;
        case TB_ROOM:
            Tb_RoomUpdate(live);
            break;
        case TB_CREATE:
            Tb_CreateUpdate(live);
            break;
        case TB_JOIN:
            Tb_JoinUpdate(live);
            break;
        case TB_ADDR:
            Tb_AddrUpdate(live);
            break;
        case TB_WAIT:
            Tb_WaitUpdate(live);
            break;
        case TB_PROFILE:
            Tb_ProfileUpdate(live);
            break;
        case TB_NAME:
            Tb_NameUpdate(live);
            break;
        case TB_QUICK:
            Tb_QuickUpdate(live);
            break;
        case TB_Q22:
            Tb_Q22Update(live);
            break;
        case TB_Q22L:
            Tb_Q22LUpdate(live);
            break;
        case TB_SPAR:
            Tb_SparUpdate(live);
            break;
        case TB_BLOCK:
            Tb_BlockUpdate(live);
            break;
        case TB_LOBBY:
            Tb_LobbyUpdate(live);
            break;
        case TB_BRACKET:
            Tb_BracketUpdate(live);
            break;
        }
        Tb_Speak();
        Ps_PageSet();
        Tb_Backdrop();
        Tb_Draw(); /* (no clouds, emblem or line under the title: the templates have none) */
        Tb_DrawText();
        Ps_PromptsTemplate(sTb->mode == TB_PROFILE ? 856.0f : TL_BOX_Y);
        Ps_PromptsDraw();
        Ps_PromptsTemplate(0.0f);
        ColorFade_Draw();
        File_Stub264D90();
        Gfx_EndFrame(1);
        Dma_Flush();
        sTb->frames++;
        sTb->modeT++;
        if (gPad[0].gamePressed & PADG_CROSS) {
            sTbPop = 12;
        } else if (sTbPop > 0) {
            sTbPop--;
        }
        if (sTb->note > 0) {
            sTb->note--;
        }
        if (sTb->say > 0) {
            sTb->say--;
        }
        if (sTb->leaving && ColorFade_IsOutDone()) {
            break;
        }
    }
    Ps_SetAnim(-1, -1, 0); /* (no other screen has these) */
    sceGsSyncPath(0, 0);
    Port_EscQuit(1);
    Port_TextMode(0);
    Tb_WinTerm();
    if (!sTb->train && (sTb->mode == TB_WAIT || sTb->mode == TB_SPAR)) {
        Port_LobbyCancel();
    }
    if (!sTb->train && (sTb->mode == TB_RKWAIT || (sTb->rkLobby && !sTb->found))) {
        Tb_RankedResetForNewSearch();
    }
    if (sTb->mode == TB_Q22L && !sQ2Taken) { /* (the screens close on a line: the search is given up) */
        TagQuick_Cancel();
    }
    DrNet_PresenceActive(0);
    GsDraw_ScreenScaleFloor(0);
    GsDraw_ScreenScaleCap(0);
    { extern void Port_TboFilmFreeOnline(void); Port_TboFilmFreeOnline(); }
    train = sTb->train;
    if (train) {
        static u8 noItems[0x10]; /* an empty set of Z items */
        s32 me = sTb->spMe;
        s32 foe = sTb->spFoe;

        Heap_Free(sTb);
        sTb = NULL;
        Dma_ResetBuffers();
        Battle_ClearWork();
        BattleSetup_SetRule(0, 6, 8, 0, 1, TB_TOURNAMENT_STAGE, 0); /* training: no time limit, a partner who stands */
        BattleSetup_SetSide(0, 0, 0, 1, 1, 1, 0, NULL);
        BattleSetup_SetSide(1, 2, 1, 1, 1, 1, 0, NULL);
        BattleSetup_SetMember(0, 0, me, 0, 0, -1, 100.0f, noItems);
        BattleSetup_SetMember(1, 0, foe, 0, 0, -1, 100.0f, noItems);
        BattleSetup_Finish();
        gPortTboSpar = 1;
        return 1;
    }
    Heap_Free(sTb);
    sTb = NULL;
    Dma_ResetBuffers();
    return train;
}
/* The sign over the sparring fight (battle/hud_a.c, Hud_Draw, every frame): how long it has searched, what for, and
   how to go back. Nothing when the fight is not Train While Waiting's or the search is over. */
static s32 sTbSignFrames;

void PortTbo_SparSign(void) {
    static char line[64];
    s32 secs;

    if (!gPortTboSpar || !Port_LobbyInBackground()) {
        return;
    }
    sTbSignFrames++;
    secs = (sTbBgFrames + sTbSignFrames) / 60;
    Ps_PageSet();
    Ps_Panel(TBO_KIT_DIALOG, 128.0f, 66.0f, 384.0f, 124.0f, 0x70); /* (as much room under the lines as over them) */
    sprintf(line, Tb_Fmt("Searching for a rival...  %d:%02d"), (int)(secs / 60), (int)(secs % 60));
    Ps_Msg(146.0f, 72.0f, line, 1.0f, 0x80);
    if (sTbBgKind == 2) {
        Ps_Copy(line, "Quick Match: ", 64);
        Ps_Cat(line, sTbBgQueue ? "Teams" : "One on One", 64);
    } else {
        Ps_Copy(line, "Joining lobby ", 64);
        Ps_Cat(line, sTbBgCode, 64);
    }
    Ps_Msg(146.0f, 93.0f, line, 1.0f, 0x80);
}
/* ----------------------------------------------------------------------------------------------- the spectator */
/* Watching a match (port/src/gs/net.c, "Spectators"): the line over the match, drawn over every screen of the match
   (character select, fights) from Gfx_EndFrame (sys/gfx.c). The spectator's own pause menu (START or Esc) is the
   game's animated window, as the PC's exit question (port/src/spec_menu.c); while it is up the line is not drawn. */
extern int Port_NetSpectating(void);
extern const char *Port_NetName(int player);
extern int Port_NetSpecView(void);
extern int Port_NetSpecStatus(int *out);
extern int Port_SpecLineShown(void);  /* headless.c: BT3_SPEC_LINE=0, the line left out (tests) */
extern int PortSpecMenu_Frame(int vsyncs); /* port/src/spec_menu.c: the pause menu; 1 while its window is up */

static char *sTbViewName[3] = {"PLAYER 1", "PLAYER 2", "SPLIT SCREEN"};

/* The line over the match: who plays, the view, and how to change it and open the menu; catching up, and a
   desync, when they are. At the foot of the screen, between the two gauges. */
static void Tb_SpecLine(void) {
    static char line[128];
    int st[3] = {-1, 0, 0};
    s32 known = Port_NetSpecStatus(st) != 0;
    f32 y = 382.0f;

    Ps_Panel(TBO_KIT_DIALOG, 136.0f, y, 376.0f, y + 52.0f, 0x60);
    Tb_Subst(line, 128, "Spectating %s vs %s", Port_NetName(0), Port_NetName(1), 0);
    Ps_Align(1);
    Ps_Text(256.0f, y + 4.0f, line, 0.56f, 220.0f, 1);
    if (known && st[0] >= 0) {
        sprintf(line, Tb_Fmt("CATCHING UP WITH THE MATCH... %d%%"), (int)st[0]);
        Ps_Text(256.0f, y + 26.0f, line, 0.46f, 220.0f, 5);
    } else if (known && st[2] != 0) {
        sprintf(line, Tb_Fmt("NO LONGER THE PLAYERS' FIGHT (SINCE FRAME %d)"), (int)st[2]);
        Ps_Text(256.0f, y + 26.0f, line, 0.42f, 220.0f, 4);
    } else {
        Ps_Copy(line, "VIEW: ", 128);
        Ps_Cat(line, sTbViewName[Port_NetSpecView() % 3], 128);
        Ps_Cat(line, "   R1: CHANGE   START: MENU", 128);
        Ps_Text(256.0f, y + 27.0f, line, 0.42f, 224.0f, 0);
    }
    Ps_Align(0);
}

/* Every frame of every screen (sys/gfx.c, Gfx_EndFrame): nothing of the game's touched unless this copy watches a
   match (and shows the line). */
void PortTbo_SpecDraw(s32 vsyncs) {
    if (PortSpecMenu_Frame(vsyncs) || !Port_NetSpectating() || !Port_SpecLineShown()) {
        return;
    }
    Ps_PageSet();
    Ps_SetShift(0.0f);
    Ps_Align(0);
    Tb_SpecLine();
}
#endif

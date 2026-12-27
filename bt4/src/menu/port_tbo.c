#include <stdio.h>
extern int Port_TagTeams(int,int),Port_TagSlot(int,int,int),Port_TagSlots(void),Port_TagTeam(int),Port_TagTeamIndex(int),Port_TagTeamCount(int),Port_TagTeamSlots(int),Port_TagCanStart(void);
#include "common.h"
#include "../../port/src/gs/online_language.h"
#include "../../port/src/gs/match_supabase.h"
#include "menu/menu_e.h"
#include "sys/pad.h"
#include "sys/save.h"

#ifdef PORT
#include <stdlib.h>
#include <strings.h> /* strcasecmp (CrossPlay nickname) */
/*
 * PC only: "Tenkaichi Budokai Online", the main menu's item 11 (menu_a.c). The port's screen mode (port_screen.c)
 * runs this screen. Its own look for online play, after the mockups of online_design: every picture, piece,
 * letter and button is its own (tbo/ui/*.png, drawn by the renderer at full resolution; see "the pictures" below).
 *
 * The hub lists seven modes. What runs today is what the netcode of port/src/gs/net.c and net_lobby.c can do (the same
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
 * Ranked uses separate individual/native-team queues and agreeing authenticated
 * result reports. Its Top is weekly; rating points persist between weeks.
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
extern void PortTbo_CommunityBounds(int active, float left, float top, float right, float bottom);
extern int PortTbo_CommunityTake(void);
extern void PortTbo_OpenCommunity(void);

/* The game's windows of every menu (battle/view_a_b.c, view_a_c.c), made from the Duel menu's data as
   DuelMenu_Init makes them: the heading's window (IconWin: the cloud swirls in the corners and the line under the
   heading) and the message window (MsgWin: the teal box with the meander corners). */
extern void MsgWin_SetText(void *text); /* (the rest: menu/menu_a.h) */
extern void IconWin_PortHideWords(void);
extern void MsgWin_PortDrawString(u16 *str); /* (battle/view_a_b.c) the box with a line of ours, in the game's font */
extern void MsgWin_PortDrawStringHd(u16 *str);
extern void MsgWin_PortSkipDraw(s32 on); /* (battle/view_a_b.c) the box keeps its line, the screens draw their own */
extern unsigned PortTbo_TextGeneration(void);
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
extern void Port_MenuPage(int screen); /* port/src/gs_marker.c: widescreen menus */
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
extern int Port_OnlinePresence(int active);
extern void Port_TagModeOptions(int,int);
extern int Port_TagFreeForAll(void),Port_TagQueueWaiting(int);
extern int Port_TagLocalSquads(int teams,int size),Port_TagSquad(int seat); /* (gs/tag_team_net.c: a Local Room's Free for All in teams) */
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
#ifdef __ANDROID__
#include "../../port/src/gs/bt4_profile.h"
#define TB_RANKED_QUEUE 4 /* Dragon Net's "D20": Ranked's own queue on Android (gs/net.c, gs/bt4_profile.c) */
#define TB_RANKED_WAITING Port_LobbyQueueWaiting(TB_RANKED_QUEUE)
#else
#define TB_RANKED_WAITING 0
#endif
#ifdef __ANDROID__
#define TB_NAME_MAX 16 /* (Android: the profile service's nicknames are 16 letters at most: port/bt4online-worker/profile.js) */
#else
#define TB_NAME_MAX 19
#endif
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
extern int Port_DataFingerprintOriginal(void);           /* 1 the data the game computes with is the original disc's */
extern const char *Port_DataFingerprintText(void);
extern int Port_Setting(const char *name, int def);
extern void Port_SettingSave(const char *name, int value);
extern void Port_SettingsWrite(void);
#include "../../port/src/gs/net_lobby.h" /* the lobby (Port_LobbyView, Port_LobbyDo ...): plain C, its view has no pointers */

/* TAG TEAM has its own transport. It never joins the existing two-peer pool. */
extern int Port_TagConnect(const char *server),Port_TagNetwork(void),Port_TagChatCount(void);
extern int Port_TagCopyCode(void),Port_TagJoinCode(const char *code);
extern int Port_TagMovePlayer(int from,int to);
extern int Port_TagDataFingerprint(unsigned long long *out);
extern const char *Port_TagEndpoint(void),*Port_TagChatLine(int i);
extern void Port_TagInitialTeams(int,int),Port_TagChatSend(const char *);
extern void Port_TagClose(void), Port_TagPoll(void);
extern void Port_TagOpen(int size, int time, int delay, const char *name, unsigned long long content);
/* Dragon Rage: TAG TEAM's rooms through Dragon Net (gs/dragonnet_tag.cpp; Android always): its menu has a fourth entry,
   "Local Room", the room on this device with CPU fighters that needs no network (Create Room is online there) */
extern int TagSignal_DragonNet(void);
static s32 Tb_TagEntries(void) { return TagSignal_DragonNet() ? 4 : 3; }
extern void Port_TagCPUOptions(int fill, int difficulty);
extern int Port_TagHumans(void), Port_TagCPU(int seat), Port_TagDifficulty(int seat);
extern void Port_TagJoin(const char *code, const char *name, unsigned long long content);
extern void Port_TagCommand(int command, int a, int b);
extern int Port_TagPhase(void), Port_TagCount(void), Port_TagCapacity(void), Port_TagSeat(void), Port_TagTurn(void), Port_TagHost(void);
extern int Port_TagDraftPending(void);
extern const char *Port_TagPlayerName(int seat), *Port_TagCode(void), *Port_TagError(void);
/* the screens */
#define TB_HUB 0
#define TB_CREATE 1
#define TB_JOIN 2
#define TB_WAIT 3
#define TB_PROFILE 4
#define TB_NAME 5
#define TB_QUICK 6
#define TB_SPAR 7 /* Train While Waiting: the fighters of the sparring fight */
#define TB_BLOCK 8 /* "Cannot Go Online": this game's data is not the disc's */
#define TB_TAG 9
#define TB_TAG_ROOM 10
#define TB_LOBBY 11 /* native online lobby; Tag Team retains its own two screens */
#define TB_ADDR 12 /* Join by Address: keep its mode separate from Tag Team and lobby screens */
#define TB_BRACKET 13 /* native lobby tournament bracket */
#define TB_RANKED 14
#define TB_CROSSPLAY 15 /* CrossPlay hub: Mobile vs PC dedicated worker (bt4-crossplay) */
#define TB_FIGHTERS 161
#define TB_TOURNAMENT_STAGE 4 /* the World Tournament Stage, at noon */

/* the hub's modes, in the order of the list */
#define HUB_QUICK 0
#define HUB_CROSSPLAY 1
#define HUB_RANKED 2
#define HUB_CREATE 3
#define HUB_JOIN 4
#define HUB_TAG 5
#define HUB_TOURNAMENT 6
#define HUB_PROFILE 7
#define HUB_COUNT 8

/* Create Room's rows */
#define CR_METHOD 0
#define CR_BATTLE 1
#define CR_TIME 2
#define CR_SPEED 3
#define CR_ROLL 4
#define CR_DELAY 5
#define CR_ADDR 6
#define CR_OPEN 7
#define CR_COUNT 8
#define CR_Y 78.0f
#define CR_STEP 29.0f

/* Profile's rows */
/* (the input delay and the rollback are the room's: Create Room sets them; a joiner gets the host's, a quick match
   has its own) */
#define PR_NAME 0
#define PR_LANG 1 /* the online screens' own language (port/src/gs/menu_translation.c: tbo_lang) */
#define PR_COUNT 2

#define TB_CHAT_MAX 60 /* a line of the lobby's chat */
#define KEY_COLS 9
#define KEY_ROWS 4
#define CODE_LEN 6
#define ADDR_LEN 47
#define ADDR_ROWS 5
#define ADDR_PORT 7000

typedef struct TbKeyBtn {
    char *label;
    s32 c0;
    s32 c1;
    s32 act;
    s32 row;
} TbKeyBtn;
#define TB_KEY_DELETE 1
#define TB_KEY_OK 2
#define TB_KEY_CASE 3
#define TB_KEY_SPACE 4
#define TB_KEY_PASTE 5
#define TB_KEY_ADDR 7
#define TB_KEY_RECOVER 8 /* the name screen: type the account's recovery code (Android) */
#define TB_KEY_NAME 9    /* ... and back to the nickname */
#define JOIN_BTN_OK 2
#define ADDR_BTN_OK 2
static const TbKeyBtn sTbAddrBtn[3] = {{"DELETE", 0, 2, TB_KEY_DELETE}, {"PASTE", 3, 5, TB_KEY_PASTE}, {"JOIN", 6, 8, TB_KEY_OK}};
static char sTbAddrKeys[ADDR_ROWS][KEY_COLS + 1] = {"123456789", "0.:-abcde", "fghijklmn", "opqrstuvw", "xyz      "};
static s32 Tb_PadUpdate(s32 rows, char (*keys)[KEY_COLS + 1], const TbKeyBtn *b, s32 nb);

typedef struct TboScreen {
    s32 createAddress;
    s32 tagFreeForAll,tagQuick,tagQuickStarted,quickFromTag,tagSetup,tagPreset;
    s32 tagLeft,tagRight,tagRoomCur,tagRoomAction;
    s32 tagCur, tagSize, tagJoin, tagTestSent, tagCPU, tagDifficulty, tagAttacks,tagDelay;
    s32 tagChatTyping,tagChatLen,tagMoving;char tagChat[160];
    s32 tagLocal; /* (Dragon Rage: the room being set up is the local one, "Local Room") */
    s32 tagTeams,tagTeamSize; /* (the Local Room's Free for All: how many teams, of how many fighters; 1: each alone) */
    s32 frames;
    s32 mode;
    s32 modeT;
    s32 leaving;
    s32 train;          /* it is left for the Ultimate Training, the room still open */
    s32 note;
    char noteLine[96];
    s32 say;
    s32 oldTold;
    char sayLine[256];
    s32 hubCur;
    s32 rankedCur, rankedPage;
    s32 nicknameState, nicknameRequired, nicknameSaving;
    f32 hubY;           /* where the hub's cursor plate is drawn: it glides */
    /* the host's choices (kept in the settings) */
    s32 battle;         /* 0 one on one, 1 teams of up to five */
    s32 speed;          /* online game speed, saved with the lobby rules */
    s32 port;           /* Host by Address's listening port */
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
    s32 recovering;     /* the name pad types the account's recovery code (Android: R1 on the name screen) */
    char recoverName[20]; /* ... for this nickname */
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
    s32 lbTournamentRequest;
    s32 warp;           /* the hub's Time Machine: frames since a mode was chosen (0: none; the jump, then the mode opens) */
    s32 flash;          /* frames of the jump's white flash left over the page that opened */
    s32 tmInit;         /* the Time Machine's cursor and needle have been placed */
    f32 tmRow;          /* where its cursor is drawn on the green screen (glides to hubCur) */
    f32 tmNeedle;       /* where the dial's needle points, in degrees from the top (turns to hubCur's) */
    s32 brCur;          /* the bracket page's button under the cursor */
    s32 crossplay;      /* 1 while navigating/queuing/hosting/joining inside CrossPlay (dedicated bt4-crossplay worker) */
    s32 cxCur;          /* CrossPlay hub 2x2 card cursor (0 quick, 1 create room, 2 lobby, 3 join) */
    char chat[TB_CHAT_MAX + 1];
    s32 chatLen;
} TboScreen;

static TboScreen *sTb;
static PortLobbyView sTbLv; /* (the lobby's page: what it shows this frame) */
static s32 sTbBgKind;  /* what the search left open for "Train While Waiting" is: 0 joining a code, 2 a quick match */
static s32 sTbBgQueue;
static s32 sTbBgFrames; /* how long it had been searching when the sparring fight began; the sign counts on from it */
s32 gPortTboSpar;       /* the battle that runs is Train While Waiting's sparring fight (its sign, its pause menu) */
static char sTbBgCode[CODE_LEN + 1];
static f32 Tb_Beat(s32 period);
/* A format with a number in it ("%d FRAME") in the chosen language, for sprintf (the translation file's line keeps
   its %d slots, or it is not used: port/src/gs/menu_translation.c). */
static char *Tb_Fmt(char *format) {
    static char buf[4][160];
    static s32 k;
    extern int Port_TrLine(const char *original, char *out, int size);

    format=(char *)PortOnline_Text(format);
    k = (k + 1) & 3;
    return Port_TrLine(format, buf[k], 160) ? buf[k] : format;
}

static char *sTbHubName[HUB_COUNT]={"Quick Match","CrossPlay","Ranked","Create Match","Join","Tag Team","Tournament","Profile"};
static const s32 sTbHubReady[HUB_COUNT]={1,1,1,1,1,1,1,1};
static char *sTbHubSay[HUB_COUNT]={
    "Search for an opponent in a public queue.",
    "Mobile vs PC in Quick Match, plus open CrossPlay rooms and lobbies on a dedicated server.",
    "View your competitive season, rating and the global leaderboard.",
    "Open a lobby, choose the rules and invite players or spectators.",
    "Join a lobby with its code or the host address.",
    "Build two teams for simultaneous battles with players and CPU fighters.",
    "Create an online tournament for 2 to 8 players. Follow the bracket and watch each match.",
    "Set the name other players see."
};
extern void Match_SetCrossPlay(int on); /* port/src/gs/net_match.c */
extern int Match_CrossPlay(void);
static void Tb_LobbyOpen(void);
static void Tb_LobbyCreate(s32 byCode);
/* Quick Match's Region: what the player chooses, and what the matchmaking service is told (port/matchmaking/worker.js:
   Auto takes the nearest first and everyone after 25 seconds; a region players placed in it first and everyone
   after 40; Anywhere whoever waits longest). */
#define QK_REGIONS 9
#define QK_REGION_WIDEN 40 /* a region's search takes everyone after this many seconds (the service's REGION_WIDEN_SECONDS) */
static char *sTbRegionName[QK_REGIONS] = {"AUTO", "NORTH AMERICA", "SOUTH AMERICA", "EUROPE", "MIDDLE EAST", "AFRICA", "ASIA", "OCEANIA", "ANYWHERE"};
static char *sTbRegionArea[QK_REGIONS] = {"auto", "NA", "SA", "EU", "ME", "AF", "AS", "OC", "any"};
static char *sTbTime[5] = {"60 seconds", "90 seconds", "180 seconds", "240 seconds", "No limit"};
static char *sTagDifficulty[5]={"Very easy","Easy","Normal","Hard","Very hard"};
static char *sTagTime[5]={"60 s","90 s","180 s","240 s","No limit"};
static char *sTbDifficulty[5] = {"VERY EASY", "EASY", "NORMAL", "HARD", "VERY HARD"};
static char sTbKeys[KEY_ROWS][KEY_COLS + 1] = {"ABCDEFGHI", "JKLMNOPQR", "STUVWXYZ0", "123456789"};

/* ---------------------------------------------------------------------------------------------- small things */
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
    sTb->typing = mode == TB_JOIN || mode == TB_NAME || mode == TB_ADDR; /* the keyboard types on a keypad (elsewhere I is triangle ...) */
    Port_TextMode(sTb->typing);
    if (sTb->mode != mode) { /* (the page that is up again, as when the rival comes on the search: it does not come in anew) */
        if (sTb->mode == TB_HUB) PortTbo_CommunityBounds(0, 0, 0, 0, 0);
        sTb->modeT = 0;
        if(mode==TB_TAG_ROOM){sTb->note=0;sTb->noteLine[0]=0;}
    }
    sTb->mode = mode;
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

static void Tb_LoadChoices(void) {
    sTb->tagSize = Port_Setting("tag_team_size", 2);
    sTb->tagAttacks=1;
    sTb->tagCPU = Port_Setting("tag_team_cpu", 1) == 1;
    sTb->tagDifficulty = Port_Setting("tag_team_difficulty", 2);
    if (sTb->tagDifficulty < 0 || sTb->tagDifficulty > 4) sTb->tagDifficulty = 2;
    if (sTb->tagSize < 2 || sTb->tagSize > 5) sTb->tagSize = 2;
    sTb->tagLeft=Port_Setting("tag_team_left",sTb->tagSize);sTb->tagRight=Port_Setting("tag_team_right",sTb->tagSize);
    if(sTb->tagLeft<1||sTb->tagRight<1||sTb->tagLeft+sTb->tagRight>10)sTb->tagLeft=sTb->tagRight=2;
    sTb->battle = Port_Setting("tbo_battle", 0);
    sTb->time = Port_Setting("tbo_time", 3);
    sTb->delay = Port_Setting("net_delay2", -1);
    sTb->roll = Port_RollCan() ? Port_Setting("net_rollback2", 4) : 0;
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
    sTb->queue = Port_Setting("bt4_quick_mode", 0);
    if(sTb->queue<0||sTb->queue>3)sTb->queue=0;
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
        sprintf(out, "Automatic");
    } else {
        sprintf(out, delay == 1 ? Tb_Fmt("%d FRAME") : Tb_Fmt("%d FRAMES"), (int)delay); /* (two lines to translate: not every language adds an S) */
    }
}

static void Tb_RollText(char *out, s32 roll) {
    if (!Port_RollCan()) {
        sprintf(out, "Unavailable");
    } else if (roll <= 0) {
        sprintf(out, "Off");
    } else {
        sprintf(out, Tb_Fmt("UP TO %d FRAMES"), (int)roll);
    }
}

/* ---------------------------------------------------------------------------------------------- the rule */
/* Online matches are only between two matching BT4 B14 Rev2 builds. Fighter mods are switched off by themselves while a session
   runs (plat_mods.c); what is checked here is the rest of the data the game computes with, against the original
   disc (the gameplay fingerprint, plat_fprint.c: files added under gamedata/mods count). Returns 1 when a search may
   start; else the note or the "Cannot Go Online" window says why. */
static s32 Tb_Vanilla(s32 quick) {
    s32 state = Port_DataFingerprintNeed();
    const char *off = Port_OnlineBlocked();

    if (off != NULL) {
        Snd_PlaySe(1, 2);
        Tb_Note((char *)off);
        return 0;
    }
    if (state < 0) {
        sTb->blockBack=sTb->mode;Snd_PlaySe(1,2);Tb_SetMode(TB_BLOCK);return 0;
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

    Ps_Prompt(0, sTb->blockBack==TB_TAG||(sTb->blockBack==TB_JOIN&&sTb->tagJoin)?"Back":"Back");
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
        Tb_SetMode(TB_HUB);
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
        Port_LobbyCancel();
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

static void Tb_SparUpdate(s32 live) {
    Pad *pad = &gPad[0];
    s32 *who;

    Ps_Prompt(3, "Change");
    Ps_Prompt(0, sTb->spCur == 2 ? "Start Training" : "Next");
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
        s32 step = Ps_Side();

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
        } else {
            Snd_PlaySe(1, 0);
            sTb->spCur++;
        }
    } else if (pad->gamePressed & PADG_TRIANGLE) {
        Snd_PlaySe(1, 2);
        Tb_SetMode(TB_WAIT);
    }
}

/* ---------------------------------------------------------------------------------------------- Quick Match */
static void Tb_QuickStart(void) {
    s32 state;

    Port_RankedSearch(0);
    if (!Tb_Vanilla(1)) {
        return;
    }
    if(!sTb->quickFromTag){
        Port_SettingSave("tbo_queue",sTb->queue);
        Port_SettingSave("tbo_region",sTb->region);
        Port_SettingsWrite();
    }
    if(sTb->quickFromTag){
        unsigned long long content=0;
        s32 tagQueue=sTb->queue;
        s32 size;
        if(tagQueue<1||tagQueue>3)tagQueue=2;
        sTb->queue=tagQueue;Port_SettingSave("bt4_quick_mode",sTb->queue);
        size=tagQueue==1?3:tagQueue==2?2:5;
        if(Port_TagDataFingerprint(&content)!=1)return;
        Port_TagCPUOptions(0,2);
        if(!Port_TagConnect(Port_TagEndpoint())){Tb_Note((char*)Port_TagError());return;}
        Port_TagModeOptions(tagQueue==1,1);
        sTb->tagQuick=size*2;sTb->tagQuickStarted=0;sTb->tagJoin=0;
        Port_TagOpen(size,4,0,Port_NetNameGet(),content);
        Tb_SetMode(TB_TAG_ROOM);return;
    }
    Port_NetSpeedSet(Port_NetSpeedStandard());
    Port_NetRulesSet(sTb->queue, 0, 4); /* (a queue's rules: its battle type, no time limit, the standard speed) */
    Port_NetOptions(Port_RollCan() ? 4 : 0, -2);
    Port_NetNameSet(Port_NetNameGet());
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
    Tb_SetMode(TB_WAIT);
}

static void Tb_QuickUpdate(s32 live) {
    Pad *pad = &gPad[0];

    /* (as the template: the battle's cards and the region chosen with left / right, up / down between them, Cross
       searches from either) */
    Ps_Prompt(0, "Search");
    Ps_Prompt(3, "Change");
    Ps_Prompt(2, "Back");
    if (sTb->frames - sTb->asked > 1800) { /* how many wait in each queue, asked again every half minute */
        sTb->asked = sTb->frames;
        Port_LobbyQueuesAsk();
    }
    if (!live) {
        return;
    }
    if (sTb->qkCur > 1 || (sTb->quickFromTag && sTb->qkCur > 0)) {
        sTb->qkCur = 0;
    }
    if (!sTb->quickFromTag) {
        Ps_Move(&sTb->qkCur, 2);
    }
    if (sTb->qkCur == 0 && Ps_Side() != 0) {
        if(sTb->quickFromTag)sTb->queue = 1+(sTb->queue-1 + Ps_Side() + 3) % 3;
        else sTb->queue = !sTb->queue;
        Snd_PlaySe(1, 0);
    } else if (sTb->qkCur == 1 && Ps_Side() != 0 && !sTb->quickFromTag) {
        sTb->region = (sTb->region + Ps_Side() + QK_REGIONS) % QK_REGIONS;
        Snd_PlaySe(1, 0);
    }
    if (pad->gamePressed & (PADG_CROSS | PADG_START)) {
        Snd_PlaySe(1, 1);
        Tb_QuickStart();
    } else if (pad->gamePressed & PADG_TRIANGLE) {
        Snd_PlaySe(1, 2);
        Tb_SetMode(sTb->quickFromTag ? TB_TAG : sTb->crossplay ? TB_CROSSPLAY : TB_HUB);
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

/* TAG TEAM room setup and live membership. The battle handoff remains gated
 * until the multi-actor loader, cameras and collision pass have been validated. */
/* Lists the redesign lays out in two columns (tbo_look.inc): up and down go down a column as it is seen, and from its
   last on to the top of the next (the order: the left column, then the right); left and right stay the values'. */
static s32 Tb_ColumnMove(s32 *cur, const s32 *item, const s32 *col, const s32 *row, s32 n) {
    Pad *pad = &gPad[0];
    s32 order[16], i, j, at = -1;

    for (i = 0; i < n && i < 16; i++) {
        order[i] = i;
    }
    for (i = 1; i < n; i++) { /* (by column, then by row) */
        for (j = i; j > 0 && (col[order[j - 1]] > col[order[j]] || (col[order[j - 1]] == col[order[j]] && row[order[j - 1]] > row[order[j]])); j--) {
            s32 t = order[j];
            order[j] = order[j - 1];
            order[j - 1] = t;
        }
    }
    for (i = 0; i < n; i++) {
        if (item[order[i]] == *cur) {
            at = i;
        }
    }
    if (at < 0 || n <= 1) {
        return 0;
    }
    if (pad->gameRepeat & (PADG_DOWN | PADG_DOWN2)) {
        at = (at + 1) % n;
    } else if (pad->gameRepeat & (PADG_UP | PADG_UP2)) {
        at = (at + n - 1) % n;
    } else {
        return 0;
    }
    *cur = item[order[at]];
    Snd_PlaySe(1, 0);
    return 1;
}

/* Cards in a grid of two across (the Tag Team's ways in): up and down a column, left and right a row. */
static s32 Tb_GridMove(s32 *cur, s32 count) {
    Pad *pad = &gPad[0];
    s32 was = *cur, c = *cur % 2, r = *cur / 2, rows = (count + 1) / 2;

    if (pad->gameRepeat & (PADG_DOWN | PADG_DOWN2)) {
        r = (r + 1) % rows;
    } else if (pad->gameRepeat & (PADG_UP | PADG_UP2)) {
        r = (r + rows - 1) % rows;
    } else if (pad->gameRepeat & (PADG_RIGHT | PADG_RIGHT2 | PADG_LEFT | PADG_LEFT2)) {
        c = !c;
    } else {
        return 0;
    }
    if (r * 2 + c >= count) { /* (an odd last row: its one card) */
        if (pad->gameRepeat & (PADG_RIGHT | PADG_RIGHT2 | PADG_LEFT | PADG_LEFT2)) {
            return 0;
        }
        c = 0;
    }
    *cur = r * 2 + c;
    if (*cur != was) {
        Snd_PlaySe(1, 0);
    }
    return *cur != was;
}

/* The main menu's TAG TEAM (menu/port_screen.c PortTag_Run, as the PC's): this screen opens on its Tag Team page, the
   local room's setup first (1, 3) or the online cards (2), and its Back goes to the main menu. 0: the online hub. */
static s32 sTagHomeEntry, sTagOfflineMode = 1;
void PortTbo_TagEntry(s32 entry) { sTagHomeEntry = entry; }
void PortTbo_TagOfflineMode(s32 mode) { sTagOfflineMode = mode >= 1 && mode <= 4 ? mode : 1; }
static void Tb_TagHomeLeave(void) { sTb->leaving = 1; ColorFade_StartOut(0, 0, 0, 0x14); }
/* A Local Room's Free for All can be fought in teams (Port_TagLocalSquads): its options "Teams" and "Team Size" take
   the places of Custom Teams' "Team 1" and "Team 2". Up to ten fighters; at least three teams of one, or two teams.
   Online rooms keep their Free for All of six fighters alone (the room's wire format has no teams for it). */
static s32 Tb_TagSquads(void){return sTb->tagLocal&&sTb->tagPreset==2;}
static s32 Tb_TagTeamsMin(void){return sTb->tagTeamSize>1?2:3;}
static s32 Tb_TagTeamsMax(void){return 10/sTb->tagTeamSize;}

static void Tb_TagUpdate(s32 live){
    Pad *pad=&gPad[0];s32 dir;
    if(!sTb->tagSetup){
        Ps_Prompt(0,"Confirm");Ps_Prompt(2,"Back");if(!live)return;
        Tb_GridMove(&sTb->tagCur,Tb_TagEntries()); /* (the cards two across: tbo_look.inc) */
        if(pad->gamePressed&PADG_TRIANGLE){if(sTagHomeEntry)Tb_TagHomeLeave();else Tb_SetMode(TB_HUB);return;}
        if(!(pad->gamePressed&PADG_CROSS))return;
        if(sTb->tagCur==0){sTb->quickFromTag=1;sTb->queue=2;Tb_QuickStart();return;}
        if(sTb->tagCur==1||sTb->tagCur==3){sTb->tagLocal=sTb->tagCur==3;sTb->tagSetup=1;sTb->tagCur=0;return;}
        sTb->tagJoin=1;sTb->code[0]=0;sTb->codeLen=sTb->keyCol=sTb->keyRow=0;Tb_SetMode(TB_JOIN);return;
    }
    Ps_Prompt(3,"Change");Ps_Prompt(0,"Confirm");Ps_Prompt(2,"Back");if(!live)return;
    {   /* clean single-column vertical navigation matching the widescreen Tag setup layout */
        static const s32 shown[8]={0,1,2,3,4,5,7,6};
        s32 item[8],n=0,k,idx=0;
        for(k=0;k<8;++k){
            if(sTb->tagPreset!=3&&!Tb_TagSquads()&&(shown[k]==1||shown[k]==2))continue;
            if(shown[k]==sTb->tagCur)idx=n;
            item[n++]=shown[k];
        }
        Ps_Move(&idx,n);
        sTb->tagCur=item[idx];
    }
    dir=Ps_Side();
    if(sTb->tagPreset!=3&&!Tb_TagSquads()&&(sTb->tagCur==1||sTb->tagCur==2))sTb->tagCur=(pad->gameRepeat&PADG_UP)?0:3;
    if(dir){
        if(sTb->tagCur==0){sTb->tagPreset=Ps_Wrap(sTb->tagPreset+dir,0,3);sTb->tagFreeForAll=sTb->tagPreset==2;if(sTb->tagPreset<3)sTb->tagLeft=sTb->tagRight=sTb->tagPreset==0?2:sTb->tagPreset==1?5:3;}
        if(sTb->tagCur==1&&sTb->tagPreset==3)sTb->tagLeft=Ps_Wrap(sTb->tagLeft+dir,1,10-sTb->tagRight);
        if(sTb->tagCur==2&&sTb->tagPreset==3)sTb->tagRight=Ps_Wrap(sTb->tagRight+dir,1,10-sTb->tagLeft);
        if(sTb->tagCur==1&&Tb_TagSquads())sTb->tagTeams=Ps_Wrap(sTb->tagTeams+dir,Tb_TagTeamsMin(),Tb_TagTeamsMax());
        if(sTb->tagCur==2&&Tb_TagSquads()){
            sTb->tagTeamSize=Ps_Wrap(sTb->tagTeamSize+dir,1,5);
            /* (the number of teams kept where it can be, else the nearest the ten fighters allow) */
            if(sTb->tagTeams>Tb_TagTeamsMax())sTb->tagTeams=Tb_TagTeamsMax();
            if(sTb->tagTeams<Tb_TagTeamsMin())sTb->tagTeams=Tb_TagTeamsMin();
        }
        if(sTb->tagCur==3)sTb->time=Ps_Wrap(sTb->time+dir,0,4);
        if(sTb->tagCur==4)sTb->tagCPU=!sTb->tagCPU;
        if(sTb->tagCur==5)sTb->tagDifficulty=Ps_Wrap(sTb->tagDifficulty+dir,0,4);
        Snd_PlaySe(1,0);
    }
    if(pad->gamePressed&PADG_TRIANGLE){if(sTagHomeEntry&&sTagHomeEntry!=2&&sTb->tagLocal){Tb_TagHomeLeave();return;}sTb->tagSetup=0;sTb->tagCur=sTb->tagLocal?3:1;return;}
    if(!(pad->gamePressed&PADG_CROSS))return;
    if(sTb->tagCur<6){++sTb->tagCur;if(sTb->tagPreset!=3&&!Tb_TagSquads()&&sTb->tagCur==1)sTb->tagCur=3;return;}
    if(sTb->tagCur==7){sTb->tagJoin=1;sTb->code[0]=0;sTb->codeLen=sTb->keyCol=sTb->keyRow=0;Tb_SetMode(TB_JOIN);return;}
    {unsigned long long content=0;s32 offline=(getenv("BT4_RENDER_TEST")&&!getenv("BT4_TAG_ONLINE_TEST"))||sTb->tagLocal;
        if(!offline&&(!Tb_Vanilla(0)||Port_TagDataFingerprint(&content)!=1))return;
        Port_TagCPUOptions(sTb->tagCPU,sTb->tagDifficulty);
        if(!Port_TagConnect(offline?NULL:Port_TagEndpoint())){Tb_Note((char*)Port_TagError());return;}
        Port_TagModeOptions(sTb->tagFreeForAll,0);sTb->tagQuick=0;sTb->tagQuickStarted=0;
        if(!offline)Port_TagInitialTeams(sTb->tagLeft,sTb->tagRight);
        Port_TagOpen(sTb->tagFreeForAll?3:offline?2:5,sTb->time,0,Port_NetNameGet(),content);
        if(offline){
            if(!Tb_TagSquads()||!Port_TagLocalSquads(sTb->tagTeams,sTb->tagTeamSize))Port_TagTeams(sTb->tagLeft,sTb->tagRight);
            if(sTb->tagCPU){s32 i;for(i=1;i<Port_TagSlots();++i)Port_TagSlot(i,1,sTb->tagDifficulty);}}
    }
    if(getenv("BT4_RENDER_TEST")&&getenv("BT4_TAG_TEST_EMPTY")){s32 i=atoi(getenv("BT4_TAG_TEST_EMPTY"));Port_TagSlot(i,0,sTb->tagDifficulty);}
    Port_SettingSave("tag_team_delay",0);Port_SettingSave("tag_team_left",sTb->tagLeft);Port_SettingSave("tag_team_right",sTb->tagRight);
    Port_SettingSave("tag_team_attacks",sTb->tagAttacks);Port_SettingSave("tag_team_cpu",sTb->tagCPU);
    Port_SettingSave("tag_team_difficulty",sTb->tagDifficulty);Port_SettingsWrite();sTb->tagRoomCur=0;
    Tb_SetMode(TB_TAG_ROOM);
}
static void Tb_TagRoomUpdate(s32 live){
    Pad *pad=&gPad[0];s32 dir,local=!strcmp(Port_TagCode(),"LOCAL0");
    Port_TagPoll();
    if(Port_TagError()[0]&&(Port_TagSeat()<0||Port_TagPhase()==6)){
        char why[128];Ps_Copy(why,(char*)Port_TagError(),128);Port_TagClose();
        sTb->tagSetup=0;sTb->tagCur=0;Tb_SetMode(sTb->tagJoin?TB_JOIN:TB_TAG);Tb_Note(why);return;
    }
    if(sTb->tagQuick&&Port_TagPhase()<1){
        Ps_Prompt(2,"Cancel");
        if(live&&(pad->gamePressed&PADG_TRIANGLE)){
            Port_TagClose();sTb->tagSetup=0;sTb->tagCur=0;Tb_SetMode(TB_TAG);
        }
        return;
    }
    if(sTb->tagQuick&&!sTb->tagQuickStarted&&Port_TagHost()&&Port_TagCanStart()&&Port_TagHumans()==sTb->tagQuick){
        Port_TagCommand(3,0,0);sTb->tagQuickStarted=1;
    }
    if(sTb->tagQuick&&Port_TagPhase()==1){
        /* Quick Match fixes the four human seats. Room editing is reserved
         * for Create Room and cannot replace an admitted entrant with a CPU. */
        Ps_Prompt(2,"Cancel");
        if(live&&(pad->gamePressed&PADG_TRIANGLE)){
            Port_TagClose();sTb->tagSetup=0;sTb->tagCur=0;Tb_SetMode(TB_TAG);
        }
        return;
    }
    if(getenv("BT4_RENDER_TEST")&&getenv("BT4_TAG_ONLINE_MOVE_TEST")&&Port_TagHost()&&Port_TagPhase()==1&&Port_TagHumans()==2){
        static s32 moved;if(!moved){Port_TagMovePlayer(0,2);moved=1;return;}if(Port_TagSeat()!=2)return;
    }
    if(!sTb->tagQuick&&getenv("BT4_TAG_DRAFT_TEST")&&(!getenv("BT4_TAG_ONLINE_TEST")||Port_TagHumans()>=(getenv("BT4_RENDER_TEST")&&getenv("BT4_TAG_TEST_MIN_HUMANS")?atoi(getenv("BT4_TAG_TEST_MIN_HUMANS")):2))&&!getenv("BT4_TAG_VIDEO_TEST")&&!getenv("BT4_TAG_LOBBY_PREVIEW")&&!getenv("BT4_TAG_LOBBY_TEST")&&!sTb->tagTestSent&&Port_TagHost()&&Port_TagCanStart()){
        Port_TagCommand(3,0,0);sTb->tagTestSent=1;}
    Ps_Prompt(0,Port_TagHost()?(sTb->tagRoomAction?"Confirm":Port_TagCPU(sTb->tagRoomCur)?"Remove CPU":Port_TagPlayerName(sTb->tagRoomCur)[0]?"Move player":"Add CPU"):"Copy code");
    if(!local)Ps_Prompt(4,"Chat");Ps_Prompt(2,"Back");
    if(Port_TagHost()&&Port_TagCanStart())Ps_Prompt(1,"Start");
    if(!live)return;
    if(getenv("BT4_RENDER_TEST")&&getenv("BT4_TAG_LOBBY_TEST")&&Port_TagPhase()==1){
        static s32 tick;++tick;
        if(tick==20)pad->gameRepeat=PADG_DOWN;
        if(tick==40)pad->gamePressed=PADG_CROSS;
        if(tick==60)pad->gameRepeat=PADG_RIGHT;
        if(tick==80)pad->gamePressed=PADG_R1;
        if(tick==100){fprintf(stderr,"tag lobby fixture: count=%d slot2cpu=%d slot3difficulty=%d selected=%d\n",Port_TagCount(),Port_TagCPU(2),Port_TagDifficulty(3),sTb->tagRoomCur);pad->gamePressed=PADG_SQUARE;}
    }
    if(Port_TagPhase()==2&&Port_TagSeat()>=0&&!Port_TagDraftPending()){sTb->train=2;sTb->leaving=1;ColorFade_StartOut(0,0,0,0x14);return;}
    if(!local&&(pad->gamePressed&PADG_CIRCLE)&&!sTb->tagChatTyping){sTb->tagChatTyping=1;sTb->tagChatLen=0;sTb->tagChat[0]=0;Port_TextMode(1);return;}
    if(sTb->tagChatTyping){s32 c;Ps_PromptsClear();Ps_Prompt(2,"Close");while((c=Port_TextRead())!=0){
        if(c==13){Port_TagChatSend(sTb->tagChat);sTb->tagChatTyping=0;Port_TextMode(0);}
        else if(c==27){sTb->tagChatTyping=0;Port_TextMode(0);}
        else if(c==8){if(sTb->tagChatLen)sTb->tagChat[--sTb->tagChatLen]=0;}
        else if(c>=32&&c<127&&sTb->tagChatLen<150){sTb->tagChat[sTb->tagChatLen++]=c;sTb->tagChat[sTb->tagChatLen]=0;}}
        if(pad->gamePressed&PADG_TRIANGLE){sTb->tagChatTyping=0;Port_TextMode(0);}return;
    }
    if(Port_TagHost()){
        if(sTb->tagRoomAction){
            if(pad->gamePressed&PADG_CROSS){
                if(Port_TagCanStart())Port_TagCommand(3,0,0);else Tb_Note("EACH TEAM NEEDS AT LEAST ONE FIGHTER.");
                return;
            }
            if(pad->gameRepeat&(PADG_UP|PADG_DOWN)){sTb->tagRoomAction=0;Snd_PlaySe(1,0);return;}
        }else if(sTb->tagMoving<0&&(pad->gameRepeat&PADG_DOWN)&&Port_TagTeamIndex(sTb->tagRoomCur)==Port_TagTeamSlots(Port_TagTeam(sTb->tagRoomCur))-1){
            sTb->tagRoomAction=1;Snd_PlaySe(1,0);return;
        }
        s32 old=sTb->tagRoomCur,team=Port_TagTeam(old),row=Port_TagTeamIndex(old),i,next=old;
        if(pad->gameRepeat&(PADG_UP|PADG_DOWN)){
            s32 rows=Port_TagTeamSlots(team),wanted=Ps_Wrap(row+((pad->gameRepeat&PADG_UP)?-1:1),0,rows-1);
            for(i=0;i<Port_TagSlots();++i)if(Port_TagTeam(i)==team&&Port_TagTeamIndex(i)==wanted)next=i;
        }
        if(pad->gameRepeat&(PADG_LEFT|PADG_RIGHT)){
            s32 rows=Port_TagTeamSlots(1-team),wanted=row<rows?row:rows-1;
            for(i=0;i<Port_TagSlots();++i)if(Port_TagTeam(i)!=team&&Port_TagTeamIndex(i)==wanted)next=i;
        }
        sTb->tagRoomCur=next;if(next!=old)Snd_PlaySe(1,0);
        if(pad->gamePressed&PADG_CROSS){
            if(sTb->tagMoving>=0){if(Port_TagMovePlayer(sTb->tagMoving,next))Snd_PlaySe(1,1);sTb->tagMoving=-1;}
            else if(Port_TagPlayerName(next)[0]&&!Port_TagCPU(next)){sTb->tagMoving=next;Tb_Note("CHOOSE A DESTINATION SLOT. TRIANGLE CANCELS.");}
            else if(Port_TagSlot(next,!Port_TagCPU(next),sTb->tagDifficulty))Snd_PlaySe(1,1);
        }
        dir=(pad->gamePressed&PADG_R1)?1:(pad->gamePressed&PADG_L1)?-1:0;
        if(dir&&Port_TagCPU(next)){Port_TagSlot(next,1,Ps_Wrap(Port_TagDifficulty(next)+dir,0,4));Snd_PlaySe(1,0);}
    }else if(pad->gamePressed&PADG_CROSS){if(Port_TagCopyCode())Tb_Note("ROOM CODE COPIED.");}
    if(!local&&(pad->gamePressed&PADG_SELECT)){if(Port_TagCopyCode())Tb_Note("ROOM CODE COPIED.");}
    if(Port_TagError()[0])Tb_Note((char*)Port_TagError());
    if((pad->gamePressed&(PADG_SQUARE|PADG_START))&&Port_TagHost()){
        if(Port_TagCanStart())Port_TagCommand(3,0,0);else Tb_Note("EACH TEAM NEEDS AT LEAST ONE FIGHTER.");}
    if(pad->gamePressed&PADG_TRIANGLE){if(sTb->tagMoving>=0){sTb->tagMoving=-1;return;}Port_TagClose();sTb->tagSetup=0;sTb->tagCur=0;Tb_SetMode(TB_TAG);}
}
/* ---------------------------------------------------------------------------------------------- the hub */
static void Tb_OpenName(s32 required) {
    const char *current = Port_NetNameGet();
    Ps_Copy(sTb->typed, required && !strcmp(current,"Player") ? "" : current, 20);
    sTb->typedLen = Ps_Len(sTb->typed);
    if (sTb->typedLen > TB_NAME_MAX) { /* (a longer name kept from before: cut to what can be saved) */
        sTb->typedLen = TB_NAME_MAX;
        sTb->typed[TB_NAME_MAX] = 0;
    }
    sTb->nicknameRequired = required;
    sTb->nicknameSaving = 0;
    sTb->recovering = 0;
    sTb->keyRow = sTb->keyCol = 0;
    Tb_SetMode(TB_NAME);
}

static s32 Tb_NicknameCanPlay(void) {
#ifdef __ANDROID__
    return 1; /* (Android: Dragon Net has no nickname service; the player's name is the one set in the game) */
#else
    if (getenv("BT3_MATCH_URL") != NULL && getenv("BT3_MATCH_URL")[0] != '\0') return 1; /* (the legacy HTTP adapter: no nickname service either) */
#endif
    if (getenv("BT4_RENDER_TEST") || sTb->nicknameState == BT4_NICKNAME_READY ||
        sTb->nicknameState == BT4_NICKNAME_DISABLED || sTb->nicknameState == BT4_NICKNAME_OPTIONAL) return 1;
    if (sTb->nicknameState == BT4_NICKNAME_UNAVAILABLE) {
        Port_OnlineNicknameBegin();
        Tb_Note("Could not verify your nickname. Try again.");
    } else {
        Tb_Note("Checking your online nickname...");
    }
    return 0;
}

/* The hub's Time Machine: how long its jump lasts before the mode opens, and its white flash after (menu frames, 60 a
   second). */
#define TB_WARP_FRAMES 42
#define TB_FLASH_FRAMES 18
static void Tb_HubEnter(void);
static void Tb_HubUpdate(s32 live) {
    Pad *pad = &gPad[0];
    int min = 0;
    int latest = 0;

    if (!sTb->oldTold && Port_LobbyRelease(&min, &latest) < min) { /* (the service's answer to hello: PortTbo_Run) */
        sTb->oldTold = 1;
        Tb_Say("Update available. Online servers are unreachable until you update.");
    }

    if (sTb->warp > 0) { /* the Time Machine's jump: nothing answers until the mode opens */
        if (live && ++sTb->warp > TB_WARP_FRAMES) {
            sTb->warp = 0;
            sTb->flash = TB_FLASH_FRAMES;
            Tb_HubEnter();
        }
        return;
    }
    Ps_Prompt(0, "Enter");
    Ps_Prompt(2, "Back");
    if (!live) {
        return;
    }
    Ps_Move(&sTb->hubCur, HUB_COUNT);
    if (pad->gamePressed & PADG_CROSS) {
        if (sTb->hubCur != HUB_RANKED && sTb->hubCur != HUB_PROFILE &&
#ifdef __ANDROID__
            sTb->hubCur != HUB_TAG && /* (Android: TAG TEAM's local room needs no online nickname, and no service can check one) */
#endif
            !Tb_NicknameCanPlay()) return;
        Snd_PlaySe(1, 1);
        sTb->warp = 1; /* (the mode opens when the jump is over: Tb_HubEnter) */
    } else if (pad->gamePressed & PADG_TRIANGLE) {
        Snd_PlaySe(1, 2);
        sTb->leaving = 1;
        ColorFade_StartOut(0, 0, 0, 0x14);
    }
}

#ifdef __ANDROID__
/* CrossPlay with the PC: the PC's service (gs/match_supabase.cpp) wants a nickname of every player before a room, a
   lobby or a search. Android gives it the game's own name, by itself while the CrossPlay page is open, with a number
   after it when another player has that name. 1 = ready. */
static s32 sCxNameTries, sCxNameAfter;
static s32 Tb_CrossPlayName(s32 asked) {
    char name[20], clean[16], want[20];
    const char *base = Port_NetNameGet();
    s32 i, n = 0, state = Port_OnlineNicknameView(name);

    if (getenv("BT4_RENDER_TEST") || state == BT4_NICKNAME_READY || state == BT4_NICKNAME_OPTIONAL ||
        state == BT4_NICKNAME_DISABLED) {
        sCxNameTries = 0;
        return 1;
    }
    if (asked) {
        sCxNameTries = sCxNameTries >= 8 ? 0 : sCxNameTries; /* (a press tries again after the tries ran out) */
        Tb_Note(state == BT4_NICKNAME_BANNED ? "THIS ACCOUNT CANNOT PLAY ONLINE."
              : state == BT4_NICKNAME_UNAVAILABLE ? "COULD NOT REACH THE PC SERVER. TRY AGAIN."
              : "CONNECTING TO THE PC SERVER...");
        if (state == BT4_NICKNAME_UNAVAILABLE && !sCxNameTries) Port_OnlineNicknameBegin();
    }
    if (state == BT4_NICKNAME_BANNED || state == BT4_NICKNAME_LOADING || state == BT4_NICKNAME_SAVING ||
        (state == BT4_NICKNAME_UNAVAILABLE && !sCxNameTries) || sCxNameTries >= 8 || (sTb->frames < sCxNameAfter && sCxNameAfter - sTb->frames <= 30)) { /* (frames start again at 0 with the screen) */
        return 0;
    }
    /* REQUIRED, TAKEN or INVALID (or the service missed the last one): the game's name, printable and short */
    for (i = 0; base != NULL && base[i] != 0 && n < 14; i++) {
        if (base[i] >= 0x20 && base[i] < 0x7F && (n || base[i] != ' ')) clean[n++] = base[i];
    }
    while (n > 0 && clean[n - 1] == ' ') n--;
    clean[n] = 0;
    if (!n || state == BT4_NICKNAME_INVALID || !strcasecmp(clean, "player")) Ps_Copy(clean, "Fighter", sizeof(clean));
    if (sCxNameTries > 0 && state != BT4_NICKNAME_UNAVAILABLE)
        snprintf(want, sizeof(want), "%s%d", clean, 10 + (s32)((unsigned)(sTb->frames * 2654435761u) >> 8) % 9990);
    else
        snprintf(want, sizeof(want), "%s", clean);
    if (Port_OnlineNicknameSubmit(want)) sCxNameTries++;
    sCxNameAfter = sTb->frames + 30;
    return 0;
}
#endif

static void Tb_CrossPlayUpdate(s32 live) {
    Pad *pad = &gPad[0];

    Ps_Prompt(3, "Move");
    Ps_Prompt(0, "Select");
    Ps_Prompt(2, "Back");
    if (!live) {
        return;
    }
    if (pad->gameRepeat & (PADG_LEFT | PADG_RIGHT)) {
        sTb->cxCur ^= 1;
        Snd_PlaySe(1, 0);
    } else if (pad->gameRepeat & (PADG_UP | PADG_DOWN)) {
        sTb->cxCur ^= 2;
        Snd_PlaySe(1, 0);
    }
#ifdef __ANDROID__
    Tb_CrossPlayName(0); /* (the nickname is set while the page is open, before a choice wants it) */
#endif
    if (pad->gamePressed & (PADG_CROSS | PADG_START)) {
#ifdef __ANDROID__
        if (!Tb_CrossPlayName(1)) {
            Snd_PlaySe(1, 2);
            return;
        }
#endif
        Snd_PlaySe(1, 1);
        sTb->crossplay = 1;
        Match_SetCrossPlay(1);
        switch (sTb->cxCur) {
        case 0: /* Partida Rapida: Celular vs PC */
            sTb->quickFromTag = 0;
            sTb->queue = Port_Setting("tbo_queue", 0) == 1;
            sTb->qkCur = 0;
            sTb->asked = sTb->frames - 100000;
            Tb_SetMode(TB_QUICK);
            break;
        case 1: /* Criar Sala Privada (X code) */
            sTb->crCur = CR_OPEN;
            sTb->createAddress = 0;
            Tb_SetMode(TB_CREATE);
            break;
        case 2: /* Criar Lobby CrossPlay (ate 8 jogadores) */
            sTb->lbTournamentRequest = 0;
            Tb_LobbyCreate(1);
            break;
        default: /* Entrar por Codigo X */
            sTb->tagJoin = 0;
            sTb->code[0] = 0;
            sTb->codeLen = 0;
            sTb->keyCol = 0;
            sTb->keyRow = 0;
            Tb_SetMode(TB_JOIN);
            break;
        }
    } else if (pad->gamePressed & PADG_TRIANGLE) {
        Snd_PlaySe(1, 2);
        sTb->crossplay = 0;
        Match_SetCrossPlay(0);
        Tb_SetMode(TB_HUB);
    }
}

/* The hub's chosen mode, once the Time Machine has jumped (its sound was played when it was chosen). */
static void Tb_HubEnter(void) {
    {
        if (sTb->hubCur != HUB_CROSSPLAY) {
            sTb->crossplay = 0;
            Match_SetCrossPlay(0);
        }
        switch (sTb->hubCur) {
        case HUB_QUICK:
            sTb->quickFromTag=0;sTb->queue=Port_Setting("tbo_queue",0)==1;
            sTb->qkCur = 0; /* (the battles first: Cross searches from either row) */
            sTb->asked = sTb->frames - 100000;
            Tb_SetMode(TB_QUICK);
            break;
        case HUB_CROSSPLAY:
            sTb->crossplay = 1;
            sTb->cxCur = 0;
            Match_SetCrossPlay(1);
#ifdef __ANDROID__
            sCxNameTries = 0;
            sCxNameAfter = 0;
            Port_OnlineNicknameBegin(); /* (now the PC's service: its nickname is asked for at once) */
#endif
            Tb_SetMode(TB_CROSSPLAY);
            break;
        case HUB_CREATE:
            sTb->crCur = CR_OPEN;
            Tb_SetMode(TB_CREATE);
            break;
        case HUB_RANKED:
            sTb->rankedCur = 0;
            sTb->rankedPage = 0;
            if(!getenv("BT4_RENDER_TEST"))Port_RankedRefresh(1);
            Tb_SetMode(TB_RANKED);
            break;
        case HUB_JOIN:
            sTb->tagJoin = 0;
            sTb->code[0] = 0;
            sTb->codeLen = 0;
            sTb->keyCol = 0;
            sTb->keyRow = 0;
            Tb_SetMode(TB_JOIN);
            break;
        case HUB_TAG:
            sTb->tagCur = 0; sTb->tagJoin = 0;sTb->tagSetup=0;
            Tb_SetMode(TB_TAG);
            break;
        case HUB_TOURNAMENT:
            sTb->lbTournamentRequest=1;Tb_LobbyCreate(1);break;
        case HUB_PROFILE:
            sTb->prCur = 0;
            Tb_SetMode(TB_PROFILE);
            break;
        default:
            Snd_PlaySe(1, 2);
            Tb_Note("THIS ONLINE OPTION IS UNAVAILABLE.");
            break;
        }
    }
}

/* Ranked uses one scored battle per individual match. */
static char *sTbRankedActions[3] = {"Find Ranked Match", "Global Top", "How Ranked Works"};
static void Tb_RankedStart(void){
    Bt4RankedView view={0};s32 state;
    Port_RankedView(&view);
    if(!Tb_NicknameCanPlay())return;
#ifdef __ANDROID__
    /* (Android: Ranked's points and medals are the profile service's (gs/bt4_profile.c): a nickname of its first) */
    if(!Bt4Profile_HasAccount()){Tb_Note("Choose a nickname to play Ranked.");Tb_OpenName(0);return;}
    if(view.state<0)Port_RankedRefresh(1);
#endif
    if(!view.state){Tb_Say("Loading Ranked status...");return;}
    if(view.state!=1){Tb_Say("Ranked is temporarily unavailable. Please try again later.");return;}
    if(!Tb_Vanilla(1))return;
    Port_NetSpeedSet(Port_NetSpeedStandard());
    Port_NetRulesSet(0,0,3); // 240-second individual matches
    Port_NetOptions(Port_RollCan()?4:0,-2);
    Port_LobbyQuickArea("auto");Port_RankedSearch(1);
#ifdef __ANDROID__
    state=Port_LobbyStartQuick(TB_RANKED_QUEUE); /* (Ranked's own queue: only Ranked players meet there) */
#else
    state=Port_LobbyStartQuick(0);
#endif
    if(state<0){Port_RankedSearch(0);Tb_Note("THE NETWORK COULD NOT BE OPENED ON THIS PC");return;}
    sTb->host=2;sTb->waitFrom=sTb->frames;sTb->found=0;sTb->waitBack=TB_RANKED;
    Tb_SetMode(TB_WAIT);
}
static void Tb_RankedUpdate(s32 live) {
    Pad *pad = &gPad[0];
    Ps_Prompt(0, "Enter");
    Ps_Prompt(2, "Back");
    if (!live) return;
    if (pad->gamePressed & (PADG_TRIANGLE | PADG_CIRCLE)) {
        Snd_PlaySe(1, 2);
        if (sTb->rankedPage) sTb->rankedPage = 0;
        else Tb_SetMode(TB_HUB);
        return;
    }
    if (sTb->rankedPage) {
        if(sTb->rankedPage==1){
            Ps_Prompt(3,"Change");
            if(Ps_Side()) {Port_RankedPage(Ps_Side());Snd_PlaySe(1,0);}
        }
        return;
    }
    Ps_Move(&sTb->rankedCur, 3);
    if (pad->gamePressed & PADG_CROSS) {
        if (!sTb->rankedCur) {
            Snd_PlaySe(1, 1);
            Tb_RankedStart();
        } else {
            Snd_PlaySe(1, 1);
            sTb->rankedPage = sTb->rankedCur;
            if(sTb->rankedPage==1){
                Port_RankedPage(0);
                if(!getenv("BT4_RENDER_TEST"))Port_RankedRefresh(0);
            }
        }
    }
}

/* ---------------------------------------------------------------------------------------------- New Lobby */
/* Two ways to open a lobby: Open Lobby (a code from the matchmaking service, for the others' Join) and Host by
   Address (on this PC's port, for their Join by Address). Its rules are set on its page; it begins with the last
   ones its owner set there. */
static void Tb_CreateUpdate(s32 live) {
    Pad *pad = &gPad[0];
    s32 side;

    Ps_Prompt(3, "Change");
    Ps_Prompt(0, sTb->crCur == CR_OPEN ? "Create Room" : "Next");
    Ps_Prompt(2, "Back");
    if (!live) {
        return;
    }
    Ps_Move(&sTb->crCur, CR_COUNT); /* (the rules one under the other, as tbo_look.inc lays them out; Create Room last) */
    side = Ps_Side();
    if (sTb->crCur == CR_ADDR && (pad->gameRepeat & (PADG_R1 | PADG_L1))) { /* the port in hundreds */
        side = (pad->gameRepeat & PADG_R1) ? 100 : -100;
    }
    if (side != 0 && sTb->crCur == CR_ADDR) {
        sTb->port = Ps_Wrap(sTb->port + side, 1024, 65535);
        Snd_PlaySe(1, 0);
    } else if(side) {
        switch(sTb->crCur){
        case CR_METHOD:sTb->createAddress=!sTb->createAddress;break;
        case CR_BATTLE:sTb->battle=Ps_Wrap(sTb->battle+side,0,4);break;
        case CR_TIME:sTb->time=Ps_Wrap(sTb->time+side,0,4);break;
        case CR_SPEED:sTb->speed=Ps_Wrap(sTb->speed+side,100,150);break;
        case CR_ROLL:if(Port_RollCan())sTb->roll=Ps_Wrap(sTb->roll+side*2,0,8);break;
        case CR_DELAY:sTb->delay=Ps_Wrap(sTb->delay+side,-1,6);break;
        }
        Snd_PlaySe(1,0);
    }
    if (pad->gamePressed & (PADG_CROSS | PADG_START)) {
        if(sTb->crCur==CR_OPEN || (pad->gamePressed&PADG_START))Tb_LobbyCreate(!sTb->createAddress);
        else {sTb->crCur=(sTb->crCur+1)%CR_COUNT;Snd_PlaySe(1,0);}
    } else if (pad->gamePressed & PADG_TRIANGLE) {
        Snd_PlaySe(1, 2);
        Tb_SaveChoices();
        Tb_SetMode(sTb->crossplay ? TB_CROSSPLAY : TB_HUB);
    }
}

/* ---------------------------------------------------------------------------------------------- the keypads */
/* A pad keypad: rows of nine keys and, under them, a row of wide buttons, each over a run of the columns. Up / down
   / left / right move, cross presses; circle switches the PC keyboard to typing and back. */
static const TbKeyBtn sTagJoinBtn[3]={{"DELETE",0,2,TB_KEY_DELETE},{"PASTE",3,5,TB_KEY_PASTE},{"JOIN",6,8,TB_KEY_OK}};
static const TbKeyBtn sTbJoinBtn[4] = {{"DELETE", 0, 2, TB_KEY_DELETE, 0}, {"PASTE", 3, 5, TB_KEY_PASTE, 0}, {"JOIN", 6, 8, TB_KEY_OK, 0}, {"BY ADDRESS", 0, 8, TB_KEY_ADDR, 1}};
static const TbKeyBtn sTbNameBtn[4] = {{"Aa", 0, 1, TB_KEY_CASE}, {"SPACE", 2, 4, TB_KEY_SPACE}, {"DELETE", 5, 6, TB_KEY_DELETE}, {"DONE", 7, 8, TB_KEY_OK}};
/* The name screen's own (the chat keeps sTbNameBtn): on Android a RECOVER button, and the pad typing a recovery code. */
#ifdef __ANDROID__
static const TbKeyBtn sTbNickBtn[5] = {{"Aa", 0, 0, TB_KEY_CASE}, {"SPACE", 1, 2, TB_KEY_SPACE}, {"DELETE", 3, 4, TB_KEY_DELETE}, {"RECOVER", 5, 6, TB_KEY_RECOVER}, {"DONE", 7, 8, TB_KEY_OK}};
#define NICK_BTNS 5
#else
#define sTbNickBtn sTbNameBtn
#define NICK_BTNS 4
#endif
static const TbKeyBtn sTbCodeBtn[3] = {{"BACK", 0, 2, TB_KEY_NAME}, {"DELETE", 3, 5, TB_KEY_DELETE}, {"DONE", 6, 8, TB_KEY_OK}};
#define NAME_PAD_KEYS (sTb->recovering ? sTbNameKeys[0] : sTbNameKeys[sTb->lower])
#define NAME_PAD_BTNS (sTb->recovering ? sTbCodeBtn : sTbNickBtn)
#define NAME_PAD_NB (sTb->recovering ? 3 : NICK_BTNS)
#define NAME_ROWS 5
static char sTbNameKeys[2][NAME_ROWS][KEY_COLS + 1] = {{"ABCDEFGHI", "JKLMNOPQR", "STUVWXYZ0", "123456789", "-_.!?#&*+"},
                                                     {"abcdefghi", "jklmnopqr", "stuvwxyz0", "123456789", "-_.!?#&*+"}};

/* A keypad can have more than one row of buttons. */
static s32 Tb_BtnRows(const TbKeyBtn *b, s32 nb) {
    s32 rows = 1, k;
    for (k = 0; k < nb; k++) if (b[k].row + 1 > rows) rows = b[k].row + 1;
    return rows;
}
static s32 Tb_BtnAt(const TbKeyBtn *b, s32 nb, s32 row, s32 col) {
    s32 first = -1, k;
    for (k = 0; k < nb; k++) {
        if (b[k].row != row) continue;
        if (first < 0) first = k;
        if (col >= b[k].c0 && col <= b[k].c1) return k;
    }
    return first < 0 ? 0 : first;
}
static s32 Tb_BtnStep(const TbKeyBtn *b, s32 nb, s32 k, s32 dir) {
    s32 j = k;
    do { j = (j + dir + nb) % nb; } while (b[j].row != b[k].row);
    return j;
}
/* Returns 0, a key's letter, or -(TB_KEY_) for a button. */
static s32 Tb_PadUpdate(s32 rows, char (*keys)[KEY_COLS + 1], const TbKeyBtn *b, s32 nb) {
    Pad *pad = &gPad[0];
    s32 all = rows + Tb_BtnRows(b, nb), dir = 0;
    if (sTb->keyRow >= rows) {
        s32 k = Tb_BtnAt(b, nb, sTb->keyRow - rows, sTb->keyCol);
        if (pad->gameRepeat & (PADG_RIGHT | PADG_RIGHT2)) {
            sTb->keyCol = b[Tb_BtnStep(b, nb, k, 1)].c0; Snd_PlaySe(1, 0);
        } else if (pad->gameRepeat & (PADG_LEFT | PADG_LEFT2)) {
            sTb->keyCol = b[Tb_BtnStep(b, nb, k, -1)].c0; Snd_PlaySe(1, 0);
        }
    } else if (pad->gameRepeat & (PADG_RIGHT | PADG_RIGHT2)) {
        sTb->keyCol = (sTb->keyCol + 1) % KEY_COLS; dir = 1; Snd_PlaySe(1, 0);
    } else if (pad->gameRepeat & (PADG_LEFT | PADG_LEFT2)) {
        sTb->keyCol = (sTb->keyCol + KEY_COLS - 1) % KEY_COLS; dir = -1; Snd_PlaySe(1, 0);
    }
    if (pad->gameRepeat & (PADG_DOWN | PADG_DOWN2)) {
        sTb->keyRow = (sTb->keyRow + 1) % all; Snd_PlaySe(1, 0);
    } else if (pad->gameRepeat & (PADG_UP | PADG_UP2)) {
        sTb->keyRow = (sTb->keyRow + all - 1) % all; Snd_PlaySe(1, 0);
    }
    if (sTb->keyRow >= rows) sTb->keyCol = b[Tb_BtnAt(b, nb, sTb->keyRow - rows, sTb->keyCol)].c0;
    else {
        s32 n;
        for (n = 0; n < KEY_COLS && keys[sTb->keyRow][sTb->keyCol] == ' '; n++)
            sTb->keyCol = dir > 0 ? (sTb->keyCol + 1) % KEY_COLS : sTb->keyCol > 0 ? sTb->keyCol - 1 : KEY_COLS - 1;
    }
    if (pad->gamePressed & PADG_CROSS)
        return sTb->keyRow < rows ? (u8)keys[sTb->keyRow][sTb->keyCol] : -b[Tb_BtnAt(b, nb, sTb->keyRow - rows, sTb->keyCol)].act;
    return 0;
}

/* Draws a keypad at (x, y): its keys, the cursor and the buttons' row. */
#define TB_KEY_PITCH 44.0f /* a keypad's columns, from one key's left to the next one's */
#define TB_KEY_W 40.0f
#define TB_KEYPAD_W (TB_KEY_PITCH * (f32)(KEY_COLS - 1) + TB_KEY_W)
/* A key: a box in the machine's look, the one under the cursor glowing orange (its picture has room for the glow) */
static void Tb_Key(f32 x0, f32 y0, f32 x1, f32 y1, s32 on) {
    if (on) {
        f32 gx = 8.0f * 0.22f * 0.857f, gy = 8.0f * 0.22f; /* (the picture's glow round the key, in its corners' scale) */
        Ps_Panel(TBO_TM_KEY_ON, x0 - gx, y0 - gy, x1 + gx, y1 + gy, 0x80);
    } else {
        Ps_Panel(TBO_TM_KEY, x0, y0, x1, y1, 0x80);
    }
}

static void Tb_Keypad(f32 x, f32 y, s32 rows, char (*keys)[KEY_COLS + 1], const TbKeyBtn *b, s32 nb, f32 step) {
    char one[2] = {0, 0};
    s32 r;
    s32 c;
    s32 k;
    f32 by = y + step * (f32)rows + 4.0f;
    f32 kh = step - 4.0f;

    for (r = 0; r < rows; r++) {
        for (c = 0; c < KEY_COLS; c++) {
            f32 kx = x + TB_KEY_PITCH * (f32)c;
            f32 ky = y + step * (f32)r;
            s32 on = r == sTb->keyRow && c == sTb->keyCol;

            if (keys[r][c] == ' ') {
                continue; /* (no key there) */
            }
            Tb_Key(kx, ky, kx + TB_KEY_W, ky + kh, on);
            one[0] = keys[r][c];
            Ps_Align(1);
            if (on) {
                Ps_TextEx(kx + TB_KEY_W * 0.5f, Ps_TextTop(ky + kh * 0.5f, 0.86f), one, 0.86f, 0.0f, Ps_Rgba(0xFF, 0xFF, 0xF0, 0x80),
                          Ps_Rgba(0xFF, 0xE8, 0xB0, 0x80), Ps_Rgba(0x5C, 0x1C, 0x00, 0x80));
            } else {
                Ps_TextEx(kx + TB_KEY_W * 0.5f, Ps_TextTop(ky + kh * 0.5f, 0.86f), one, 0.86f, 0.0f, Ps_Rgba(0xE4, 0xFF, 0xE8, 0x80),
                          Ps_Rgba(0x9C, 0xF4, 0xB4, 0x80), Ps_Rgba(0x02, 0x20, 0x0C, 0x80));
            }
            Ps_Align(0);
        }
    }
    for (k = 0; k < nb; k++) {
        f32 x0 = x + TB_KEY_PITCH * (f32)b[k].c0;
        f32 x1 = x + TB_KEY_PITCH * (f32)b[k].c1 + TB_KEY_W;
        f32 y0 = by + step * (f32)b[k].row;
        s32 on = sTb->keyRow == rows + b[k].row && sTb->keyCol >= b[k].c0 && sTb->keyCol <= b[k].c1;

        /* (JOIN and DONE as the others: orange is the one the cursor is on) */
        Tb_Key(x0, y0, x1, y0 + kh, on);
        Ps_Align(1);
        Ps_Text((x0 + x1) * 0.5f, Ps_TextTop(y0 + kh * 0.5f, 0.66f), b[k].label, 0.66f, x1 - x0 - 12.0f, on ? 1 : 0);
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
        if (sTb->tagJoin) {
            if (!Port_TagJoinCode(sTb->code)) { Tb_Note((char *)Port_TagError()); return; }
            sTb->tagRoomCur=0;sTb->tagMoving=-1;sTb->tagChatTyping=0;
            Tb_SetMode(TB_TAG_ROOM);
        } else Tb_BeginSearch();
    } else {
        Snd_PlaySe(1, 2);
        Tb_Note(sTb->tagJoin?"ROOM CODES HAVE SIX CHARACTERS.":"A ROOM CODE HAS SIX LETTERS AND NUMBERS");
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

    Ps_Prompt(0, sTb->tagJoin?"Confirm":"Enter");
    Ps_Prompt(1, sTb->tagJoin?"Delete":"Delete");
    Ps_Prompt(2, sTb->tagJoin?"Back":"Back");
    if (!live) {
        return;
    }
    while (sTb->typing && (c = Port_TextRead()) != 0) { /* the PC keyboard: letters, backspace, enter, escape */
        if (c == 13) {
            Tb_JoinTry();
            return;
        } else if (c == 27) { /* Esc: back, as triangle */
            Snd_PlaySe(1, 2);
            Tb_SetMode(sTb->tagJoin ? TB_TAG : sTb->crossplay ? TB_CROSSPLAY : TB_HUB);
            return;
        } else if (c == 8) {
            Tb_CodeBack();
        } else {
            Tb_CodeAdd(c);
            if (sTb->codeLen == CODE_LEN) { /* full (typed or pasted): the cursor goes to JOIN */
                sTb->keyRow = KEY_ROWS;
                sTb->keyCol = sTbJoinBtn[JOIN_BTN_OK].c0;
            }
        }
    }
    c = Tb_PadUpdate(KEY_ROWS, sTbKeys, sTbJoinBtn, 4);
    if (c > 0) {
        Tb_CodeAdd(c);
        if (sTb->codeLen == CODE_LEN) { /* full: the cursor goes to JOIN */
            sTb->keyRow = KEY_ROWS;
            sTb->keyCol = sTbJoinBtn[JOIN_BTN_OK].c0;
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
        Tb_SetMode(sTb->tagJoin ? TB_TAG : sTb->crossplay ? TB_CROSSPLAY : TB_HUB);
    }
}

/* ---------------------------------------------------------------------------------------------- Profile */
static s32 sTbAllAch; /* the profile showing "All achievements" (tbo_look.inc) */
static s32 sTbShowCode; /* 1 while the player explicitly revealed their recovery code on the Profile screen */
static s32 sTbProfTab; /* 0: Overview, 1: Trophies & Medals, 2: Achievements */

static void Tb_ProfileUpdate(s32 live) {
    extern int MenuTranslation_TboLanguage(void);
    extern void MenuTranslation_SetTboLanguage(int language);
    Pad *pad = &gPad[0];
    s32 side;

    if (sTbAllAch) {
        Ps_Prompt(2, "Back");
        if (live && (pad->gamePressed & (PADG_TRIANGLE | PADG_SQUARE))) {
            Snd_PlaySe(1, 2);
            sTbAllAch = 0;
        }
        return;
    }
    Ps_Prompt(1, "All achievements");
    if (sTb->prCur == PR_LANG) {
        Ps_Prompt(3, "Change");
    } else {
        Ps_Prompt(0, "Type Name");
    }
    Ps_Prompt(2, "Back");
    if (!live) {
        return;
    }
    if (pad->gamePressed & PADG_L1) {
        Snd_PlaySe(1, 0);
        sTbProfTab = (sTbProfTab + 2) % 3;
        return;
    }
    if (pad->gamePressed & PADG_R1) {
        Snd_PlaySe(1, 0);
        sTbProfTab = (sTbProfTab + 1) % 3;
        return;
    }
    if (pad->gamePressed & PADG_SELECT) {
        Snd_PlaySe(1, 0);
        sTbShowCode = !sTbShowCode;
        return;
    }
    if (pad->gamePressed & PADG_SQUARE) {
        Snd_PlaySe(1, 1);
        sTbAllAch = 1;
        return;
    }
    Ps_Move(&sTb->prCur, PR_COUNT);
    side = Ps_Side();
    if (sTb->prCur == PR_LANG && (side != 0 || (pad->gamePressed & PADG_CROSS))) { /* (it changes at once, and is kept) */
        s32 language = Ps_Wrap(MenuTranslation_TboLanguage() + (side != 0 ? side : 1), 0, 3);
        MenuTranslation_SetTboLanguage(language);
        Port_SettingSave("tbo_lang", language);
        Port_SettingsWrite();
        Snd_PlaySe(1, 0);
    } else if ((pad->gamePressed & PADG_CROSS) && sTb->prCur == PR_NAME) {
        Snd_PlaySe(1, 1);
        sTbShowCode = 0;
        Tb_OpenName(0);
    } else if (pad->gamePressed & PADG_TRIANGLE) {
        Snd_PlaySe(1, 2);
        sTbShowCode = 0;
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
    if (sTb->recovering) { /* a recovery code: its 16 letters and digits (the dashes are left out) */
        if (c >= 'a' && c <= 'z') c -= 32;
        if (((c >= 'A' && c <= 'Z') || (c >= '0' && c <= '9')) && sTb->typedLen < 16) {
            sTb->typed[sTb->typedLen++] = (char)c;
            sTb->typed[sTb->typedLen] = 0;
            Snd_PlaySe(1, 0);
        }
        return;
    }
    if (Tb_NameKey(c) && sTb->typedLen < TB_NAME_MAX) {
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

    if(sTb->nicknameSaving)return;
    Ps_Prompt(0, "Enter");
    Ps_Prompt(1, "Delete");
    Ps_Prompt(2, sTb->recovering ? "Back" : "Cancel");
    if (!live) {
        return;
    }
#ifdef __ANDROID__
    if (!sTb->recovering && (pad->gamePressed & PADG_R1) && !getenv("BT4_RENDER_TEST")) {
        /* (R1, a controller's RECOVER) the account of the nickname typed, back with its recovery code (bt4_profile.c Port_OnlineRecover) */
        while (sTb->typedLen > 0 && sTb->typed[sTb->typedLen - 1] == ' ') sTb->typed[--sTb->typedLen] = 0;
        if (sTb->typedLen == 0) {
            Tb_Note("Type the nickname of your account first, then press RECOVER.");
        } else {
            Ps_Copy(sTb->recoverName, sTb->typed, 20);
            sTb->recovering = 1;
            sTb->typed[0] = 0;
            sTb->typedLen = 0;
            sTb->lower = 0;
            Tb_Note("Type the recovery code shown in the Profile of your old installation.");
        }
        Snd_PlaySe(1, 1);
        return;
    }
#endif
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
        c = Tb_PadUpdate(NAME_ROWS, NAME_PAD_KEYS, NAME_PAD_BTNS, NAME_PAD_NB);
        if (c == -TB_KEY_RECOVER) { /* RECOVER (or R1): the nickname typed, then its recovery code */
            while (sTb->typedLen > 0 && sTb->typed[sTb->typedLen - 1] == ' ') sTb->typed[--sTb->typedLen] = 0;
            if (sTb->typedLen == 0) {
                Tb_Note("Type the nickname of your account first, then press RECOVER.");
            } else {
                Ps_Copy(sTb->recoverName, sTb->typed, 20);
                sTb->recovering = 1;
                sTb->typed[0] = 0;
                sTb->typedLen = 0;
                sTb->lower = 0;
                sTb->keyRow = sTb->keyCol = 0;
                Tb_Note("Type the recovery code shown in the Profile of your old installation.");
            }
            Snd_PlaySe(1, 1);
            return;
        } else if (c == -TB_KEY_NAME) {
            done = -1;
        } else if (c > 0) {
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
    if (sTb->recovering && done == 1) {
        if (sTb->typedLen != 16) {
            Tb_Note("A recovery code has 16 letters and digits.");
        } else if (Port_OnlineRecover(sTb->recoverName, sTb->typed)) {
            sTb->nicknameSaving = 1;
            Tb_Note("Recovering your account...");
        } else {
            Tb_Note("Checking your online nickname...");
        }
        Snd_PlaySe(1, 1);
        return;
    }
    if (sTb->recovering && done == -1) { /* back to the nickname */
        Ps_Copy(sTb->typed, sTb->recoverName, 20);
        sTb->typedLen = Ps_Len(sTb->typed);
        sTb->recovering = 0;
        Snd_PlaySe(1, 2);
        return;
    }
    if (done == 1) {
        while (sTb->typedLen > 0 && sTb->typed[sTb->typedLen - 1] == ' ') {
            sTb->typed[--sTb->typedLen] = 0;
        }
        if (sTb->typedLen == 0) {
            Tb_Note("Choose a nickname before playing online.");
            return;
        }
        if (getenv("BT4_RENDER_TEST") || sTb->nicknameState == BT4_NICKNAME_DISABLED) {
            Port_NetNameSave(sTb->typed);
            Tb_Note("SAVED: YOUR RIVALS WILL SEE THIS NAME");
            Tb_SetMode(TB_PROFILE);
        } else if (Port_OnlineNicknameSubmit(sTb->typed)) {
            sTb->nicknameSaving = 1;
            Tb_Note("Reserving your nickname...");
        } else if (Port_OnlineNicknameView(NULL) != BT4_NICKNAME_UNAVAILABLE) {
            /* (the service is still answering an earlier question: before, the press was lost without a word) */
            Tb_Note("Checking your online nickname...");
        } else if (!sTb->nicknameRequired) {
            /* (the nickname service cannot be reached: the name is kept on this device, as before nicknames were
               reserved; the service's own name, once it answers, is the one the lobbies use) */
            Port_NetNameSave(sTb->typed);
            Tb_Note("SAVED: YOUR RIVALS WILL SEE THIS NAME");
            Tb_SetMode(TB_PROFILE);
        } else {
            Tb_Note("Could not verify your nickname. Try again.");
        }
        Snd_PlaySe(1, 1);
    } else if (done == -1) {
        Snd_PlaySe(1, 2);
        if(sTb->nicknameRequired){sTb->leaving=1;ColorFade_StartOut(0,0,0,0x14);}
        else {Port_OnlineNicknameBegin();Tb_SetMode(TB_PROFILE);}
    }
}

static void Tb_NicknameUpdate(s32 live) {
    char name[20];
    s32 previous=sTb->nicknameState;
    sTb->nicknameState=Port_OnlineNicknameView(name);
    if(sTb->nicknameSaving&&sTb->nicknameState!=BT4_NICKNAME_SAVING&&sTb->nicknameState!=BT4_NICKNAME_LOADING){
        sTb->nicknameSaving=0;
        if(sTb->nicknameState==BT4_NICKNAME_READY){
            Port_NetNameSave(name);
            Tb_Note(sTb->recovering?"ACCOUNT RECOVERED: YOUR MEDALS ARE BACK":"SAVED: YOUR RIVALS WILL SEE THIS NAME");
            sTb->recovering=0;
            Tb_SetMode(sTb->nicknameRequired?TB_HUB:TB_PROFILE);
            sTb->nicknameRequired=0;
        }else if(sTb->nicknameState==BT4_NICKNAME_UNAVAILABLE&&!sTb->nicknameRequired&&sTb->mode==TB_NAME){
            /* (the service did not answer: the name is kept on this device, as when it cannot be reached) */
            Port_NetNameSave(sTb->typed);
            Tb_Note("SAVED: YOUR RIVALS WILL SEE THIS NAME");
            Tb_SetMode(TB_PROFILE);
        }else{
            Tb_Note(sTb->nicknameState==BT4_NICKNAME_TAKEN?"That nickname is taken. If it is yours, press RECOVER and type its recovery code.":
                    sTb->nicknameState==BT4_NICKNAME_WRONG_CODE?"Wrong nickname or recovery code.":
                    sTb->nicknameState==BT4_NICKNAME_INVALID?"Choose a valid nickname.":"Could not verify your nickname. Try again.");
        }
    }else if(sTb->nicknameState==BT4_NICKNAME_READY&&previous!=BT4_NICKNAME_READY){
        Port_NetNameSet(name);
    }
    if(sTb->mode==TB_NAME&&sTb->nicknameRequired&&
       (sTb->nicknameState==BT4_NICKNAME_OPTIONAL||sTb->nicknameState==BT4_NICKNAME_DISABLED)){
        sTb->nicknameRequired=0;Tb_SetMode(TB_HUB);
    }
    if(live&&sTb->nicknameState==BT4_NICKNAME_REQUIRED&&(sTb->mode==TB_HUB||sTb->mode==TB_RANKED)){
        Tb_OpenName(1);
        Tb_Note("Choose a nickname before playing online.");
    }
}

/* ---------------------------------------------------------------------------------------------- what is drawn */
/* ---------------------------------------------------------------------------------------------- the pictures */
/* (how a screen draws: menu/port_screen.c) */
#define TB_BAR_LEFT -30.0f /* the hub's bars start here (off the page: on a 4:3 screen, off its edge) */

/* Port-drawn Tag panels share the native selector's viewport. Expand their
 * bodies between the edges; do not scale glyphs, portraits or end caps. */
static f32 Tb_TagWideLeft(void){
    extern int Port_MenusWide(void);
    return Port_MenusWide()?Ps_Left():0.0f;
}
static f32 Tb_TagCardShift(void){
    return sTb->mode==TB_TAG||sTb->mode==TB_TAG_ROOM?-Tb_TagWideLeft():0.0f;
}


/* The left of the crest and the title: in line with the bars, but on the screen. */
static f32 Tb_TitleLeft(void) {
    f32 l = Ps_Left() + 6.0f;

    if(sTb->mode==TB_TAG||sTb->mode==TB_TAG_ROOM)return Tb_TagWideLeft()+6.0f;
    return l > TB_BAR_LEFT ? l : TB_BAR_LEFT;
}

/* The tournament grounds over the whole window: the middle of the 16:9 picture, as wide as the window is. */
static void Tb_Backdrop(void) {
    f32 aspect = (f32)Port_PageAspectMilli() / 1000.0f;
    f32 pic = Ps_PicW(TBO_BG) / Ps_PicH(TBO_BG);
    f32 u = aspect < pic ? aspect / pic : 1.0f;
    f32 v = aspect < pic ? 1.0f : pic / aspect;

    Ps_SpriteScreen(TBO_BG, 0.0f, 0.0f, 512.0f, 448.0f, 0.5f - u * 0.5f, 0.5f - v * 0.5f, 0.5f + u * 0.5f, 0.5f + v * 0.5f, PS_PLAIN, 0x80);
}

/* The host in a pose (TBO_HOSTS_*), standing on `feet` around `cx`, `height` units tall; they breathe. The ones that
   stand on the message box's line are drawn half behind it (the box is drawn over them, and is see-through): their
   pictures run down to the foot of the screen. */
#define TB_PAGE_TEXT 1.25f /* the pages' letters, larger than they were laid out (Ps_SetTextBoost); */
#define TB_PAGE_TEXT_DENSE 1.15f /* a lobby's and a bracket's, whose lines are closer */
#define TB_BOX_TOP 354.0f    /* the box at the foot of the page (Tb_Draw: kit_dialog) */
#define TB_BOX_BOTTOM 446.0f
#define TB_HOSTS_HEIGHT 236.0f /* Gohan standing on the box: no taller than this (the film is him from his hair to his knees) */
static void Tb_Hosts(s32 pose, f32 cx, f32 feet, f32 height) {
    /* (no host on BT4's pages: the redesign's screens have their own pictures, tbo_look.inc) */
    (void)pose;
    (void)cx;
    (void)feet;
    (void)height;
}

/* The Dragon Radar of the search: an animated picture (tbo/ui/radar.png: 118 frames of 220 x 248, 11 a row, every second
   frame of the original at 25 a second, so 12.5 a second here), its glass centred on (cx, cy), r its radius. The glass
   is 466 pixels across in the 549 x 618 original, centred at (274, 345) (its knob above). */
#define TB_RADAR_FRAMES 118
#define TB_RADAR_COLS 11
static void Tb_Radar(f32 cx, f32 cy, f32 r) {
    s32 f = (sTb->frames * 5 / 24) % TB_RADAR_FRAMES; /* (60 menu frames a second, 12.5 radar frames) */
    f32 h = r * 2.0f * 618.0f / 466.0f;               /* the picture's height, the glass 2r across */
    f32 w = h * 549.0f / 618.0f * 0.857f;             /* (x units are narrower than y units: Tb_Radar's old rx) */
    f32 x0 = cx - w * 274.0f / 549.0f;
    f32 y0 = cy - h * 345.0f / 618.0f;
    f32 u = 1.0f / (f32)TB_RADAR_COLS;
    f32 v = 248.0f / 2728.0f;
    f32 cu = (f32)(f % TB_RADAR_COLS) * u;
    f32 cv = (f32)(f / TB_RADAR_COLS) * v;

    Ps_Sprite(TBO_RADAR, x0, y0, x0 + w, y0 + h, cu, cv, cu + u, cv + v, PS_PLAIN, 0x80);
}

static f32 Tb_HubRowY(s32 i) {
    return 68.0f + 24.5f * (f32)i; /* the last bar (under the cursor: to +27) ends above the box (y 326) */
}

static f32 Tb_HubRowEnd(s32 i) {
    return 270.0f - 6.5f * (f32)i; /* the bars cascade: each a little shorter than the one above */
}

static f32 Tb_HubBadgeWidth(void){
    f32 width=Ps_TextWidth("SOON",0.34f)+12.0f;
    return width<40?40:width>90?90:width;
}
/* rows of label / value, as New Lobby and Profile have them, `step` apart */
static void Tb_DrawRowsAt(s32 count, s32 cur, f32 y0, f32 step) {
    s32 i;

    Ps_Panel(TBO_KIT_WINDOW, 14.0f, y0 - 14.0f, 300.0f, y0 + step * (f32)count + 6.0f, 0x80);
    for (i = 0; i < count; i++) {
        f32 y = y0 + step * (f32)i;

        if (i == cur) {
            Ps_Pill(TBO_KIT_SEL, 20.0f, y - 2.0f, 294.0f, y + 28.0f, 0x80);
            Ps_Button(3, 278.0f, y + 13.0f, 20.0f);
        } else {
            Ps_Pill(TBO_KIT_BAR, 24.0f, y, 290.0f, y + 26.0f, 0x80);
        }
    }
}

static void Tb_DrawRows(s32 count, s32 cur, f32 y0) {
    Tb_DrawRowsAt(count, cur, y0, 34.0f);
}

static void Tb_DrawRanked(void) {
    Tb_Hosts(TBO_HOSTS_ARMS_CROSSED, 408.0f, 350.0f, 250.0f);
    if (!sTb->rankedPage) {
        s32 i;
        Ps_Panel(TBO_KIT_WINDOW, 14, 62, 300, 164, 0x80);
        Ps_Panel(TBO_KIT_WINDOW, 14, 182, 300, 304, 0x80);
        for(i=0;i<3;++i){
            f32 y=196.0f+34.0f*i;
            Ps_Pill(i==sTb->rankedCur?TBO_KIT_SEL:TBO_KIT_BAR,24,y,290,y+26.0f,0x80);
        }
    } else {
        Ps_Panel(TBO_KIT_WINDOW, 14, 62, 300, 318, 0x80);
    }
}

/* Wrap the translated guide as one paragraph. Cache its lines so menu frames
 * do not create new text measurements or textures for every word. */
static void Tb_RankedParagraph(const char *text) {
    extern int Port_TrLine(const char *,char *,int);
    static char localized[1024];
    static char previous[1024], lines[16][160];
    static s32 count, aspect;
    s32 i, pageAspect=Port_PageAspectMilli();
    if(Port_TrLine(text,localized,sizeof(localized)))text=localized;
    if(strcmp(previous,text)||aspect!=pageAspect){
        const char *cursor=text;
        Ps_Copy(previous,text,sizeof(previous));aspect=pageAspect;count=0;
        PortOnline_Raw(1);
        Ps_SetDisplayFont(0);
        while(*cursor && count<16){
            s32 n=0,lastSpace=-1;
            char *part=lines[count];
            while(cursor[n] && n<158){
                part[n]=cursor[n];part[n+1]=0;
                if(lastSpace>0 && (n>=62 || ((cursor[n]==' '||!cursor[n+1]) && Ps_TextWidth(part,.62f)>210.0f))){n=lastSpace;break;}
                if(cursor[n]==' ')lastSpace=n;
                n++;
            }
            part[n]=0;cursor+=n;while(*cursor==' ')cursor++;count++;
        }
        Ps_SetDisplayFont(1);
        PortOnline_Raw(0);
    }
    Ps_SetTextBoost(1.0f); /* (a paragraph 18 units a line: as it was laid out, in the Menu font) */
    Ps_SetDisplayFont(0);
    for(i=0;i<count;i++)Ps_TextRaw(28,116+18*i,lines[i],.62f,258,0);
    Ps_SetDisplayFont(1);
    Ps_SetTextBoost(TB_PAGE_TEXT);
}

static void Tb_DrawRankedText(void) {
    s32 i;
    Bt4RankedView ranked={0};char line[96];
    if(!getenv("BT4_RENDER_TEST"))Port_RankedView(&ranked);
    if (!sTb->rankedPage) {
        Ps_Text(28, 76, "COMPETITIVE SEASON", .72f, 258, 2);
        Ps_Text(28, 134, "Battle", .62f, 90, 0);
        Ps_Align(2);Ps_Text(282,134,"One on One",.62f,160,3);Ps_Align(0);
        if(ranked.state==1){
            sprintf(line,Tb_Fmt("Rating: %d"),ranked.rating);
            Ps_Text(28,105,line,.62f,258,3);
        }else Ps_Text(28,105,ranked.state<0?"Ranked service unavailable":"Loading Ranked status...",.62f,258,3);
        for (i=0; i<3; ++i) {
            Ps_Text(36, Ps_TextTop(209.0f+34.0f*i, .72f),
                    sTbRankedActions[i], .72f, 228, i==sTb->rankedCur?1:0);
        }
    } else if (sTb->rankedPage==1) {
        Ps_Text(28, 78, "Global Top", .92f, 258, 2);
        if(ranked.count){
            for(i=0;i<ranked.count;++i){
                sprintf(line,"%d. %s",ranked.page*5+i+1,ranked.top[i].name);
                Ps_TextRaw(28,112+30*i,line,.62f,190,0);
                sprintf(line,"%d",ranked.top[i].rating);
                Ps_Align(2);Ps_TextRaw(282,112+30*i,line,.62f,58,1);Ps_Align(0);
            }
            sprintf(line,Tb_Fmt("Page %d/%d"),ranked.page+1,ranked.pages);
            Ps_Text(28,274,line,.60f,258,0);
            Ps_Text(28,296,"Updates every 10 minutes.",.56f,258,3);
            return;
        }
        Ps_Text(28,124,ranked.topState==0?"Loading Global Top...":ranked.topState<0?"Global Top unavailable":"No ranking published yet.",.64f,258,0);
        Ps_Text(28, 164, "Updates every 10 minutes.", .64f, 258, 3);
        Ps_Text(28, 202, "Weekly reset: Sunday 23:59", .60f, 258, 0);
        Ps_Text(28, 228, "Argentina time (UTC-3)", .60f, 258, 3);
    } else {
        Ps_Text(28, 78, "How Ranked Works", .76f, 258, 2);
        Tb_RankedParagraph(PortOnline_Text("Ranked is a one-on-one competition that starts you at 1000 points. Winning earns points and losing costs points based on both players' ratings. The Global Top refreshes every 10 minutes. The weekly standings renew on Sundays at 23:59 Argentina time (UTC-3), and you carry your points into the next week."));
    }
}

static void Tb_DrawCreate(void) {
    Tb_Hosts(TBO_HOSTS_ARMS_CROSSED, 408.0f, 350.0f, 250.0f);
    Tb_DrawRowsAt(CR_COUNT, sTb->crCur, CR_Y, CR_STEP);
}

static char *sTbCreateLabel[CR_COUNT]={"Connection","Battle","Time Limit","Game Speed","Rollback","Input Delay","Port","Create Room"};
static void Tb_CreateValue(char *out, s32 i) {
    out[0] = 0;
    switch(i){
    case CR_METHOD:Ps_Copy(out,sTb->createAddress?"By Address":"Room Code",32);break;
    case CR_BATTLE:{static char *names[5]={"One on One","Teams","10 DP","15 DP","20 DP"};Ps_Copy(out,names[sTb->battle],32);break;}
    case CR_TIME:Ps_Copy(out,sTbTime[sTb->time],32);break;
    case CR_SPEED:sprintf(out,"%d%%",sTb->speed);break;
    case CR_ROLL:sprintf(out,Tb_Fmt("UP TO %d FRAMES"),sTb->roll);break;
    case CR_DELAY:Tb_DelayText(out,sTb->delay);break;
    case CR_ADDR:if(sTb->createAddress)sprintf(out,"%d",sTb->port);else Ps_Copy(out,"Automatic",32);break;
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
    Ps_Text(157.0f, Ps_TextTop(CR_Y - 20.0f, 0.56f), "CREATE MATCH", 0.56f, 0.0f, 2);
    Ps_Align(0);
    for (i = 0; i < CR_COUNT; i++) {
        f32 y = CR_Y + CR_STEP * (f32)i;

        Ps_Text(36.0f, Ps_TextTop(y + 13.0f, 0.66f), label[i], 0.66f, 130.0f, i == sTb->crCur ? 1 : 0);
        Ps_Align(2);
        Ps_Text(266.0f, Ps_TextTop(y + 13.0f, 0.54f), value[i], 0.54f, 110.0f, 3);
        Ps_Align(0);
    }
}

static s32 Tb_TagSetupRow(s32 i){return i-((sTb->tagPreset!=3&&i>=3)?2:0);}
static void Tb_DrawTag(void){
    s32 i;f32 left=Tb_TagWideLeft();Tb_Hosts(TBO_HOSTS_ARMS_CROSSED,408-left,350,250);
    if(!sTb->tagSetup){
        Ps_Panel(TBO_KIT_WINDOW,14+left,96,300,222+34.0f*(Tb_TagEntries()-3),0x80);
        for(i=0;i<Tb_TagEntries();++i){f32 y=110+34.0f*i;Ps_Pill(i==sTb->tagCur?TBO_KIT_SEL:TBO_KIT_BAR,22+left,y,292,y+26,0x80);}
        return;
    }
    Ps_Panel(TBO_KIT_WINDOW,14+left,78,300,321,0x80);
    for(i=0;i<8;++i){f32 y=82+29.0f*Tb_TagSetupRow(i);if(sTb->tagPreset!=3&&(i==1||i==2))continue;
        Ps_Pill(i==sTb->tagCur?TBO_KIT_SEL:TBO_KIT_BAR,22+left,y,292,y+23,0x80);}
}
static void Tb_DrawTagText(void){
    char value[48];s32 i;f32 left=Tb_TagWideLeft();
    static char *labels[8]={"Mode","Team 1","Team 2","Time Limit","Empty Slots","CPU Difficulty","Create Room","Join Room"};
    if(!sTb->tagSetup){
        static char *entry[4]={"Quick Match","Create Room","Join Room","Local Room"};
        for(i=0;i<Tb_TagEntries();++i)Ps_Text(36+left,Ps_TextTop(123+34.0f*i,.66f),entry[i],.66f,240-left,i==sTb->tagCur?1:0);
        return;
    }
    Ps_Text(26+left,65,sTb->tagLocal?"LOCAL MATCH":"CREATE MATCH",.47f,274-left,2);
    for(i=0;i<8;++i){f32 y=82+29.0f*Tb_TagSetupRow(i);if(sTb->tagPreset!=3&&(i==1||i==2))continue;
        Ps_Text(36+left,Ps_TextTop(y+11,.56f),labels[i],.56f,126-left,i==sTb->tagCur?1:0);value[0]=0;
        if(i==0){static char *modes[4]={"2 vs 2","5 vs 5","Free for All","Custom Teams"};Ps_Copy(value,modes[sTb->tagPreset],48);}
        if(i==1||i==2)sprintf(value,(char*)PortOnline_Text("%d slots"),i==1?sTb->tagLeft:sTb->tagRight);
        if(i==3)Ps_Copy(value,sTagTime[sTb->time],48);
        if(i==4)Ps_Copy(value,sTb->tagCPU?"CPU":"Open",48);if(i==5)Ps_Copy(value,sTagDifficulty[sTb->tagDifficulty],48);
        Ps_Align(2);Ps_Text(278,Ps_TextTop(y+11,.51f),value,.51f,104,3);Ps_Align(0);
    }
}
static f32 Tb_TagRowStep(void){
    s32 a=Port_TagTeamSlots(0),b=Port_TagTeamSlots(1),rows=a>b?a:b;
    return rows<=3?34.0f:30.0f;
}
static f32 Tb_TagBottom(void){
    s32 a=Port_TagTeamSlots(0),b=Port_TagTeamSlots(1);
    return 116.0f+Tb_TagRowStep()*(f32)(a>b?a:b);
}
static void Tb_DrawTagRoom(void){
    s32 i,team,local=!strcmp(Port_TagCode(),"LOCAL0");f32 bottom=Tb_TagBottom(),step=Tb_TagRowStep();
    f32 left=Tb_TagWideLeft(),right=512-left;
    if(sTb->tagQuick&&Port_TagPhase()<2){Ps_Panel(TBO_KIT_WINDOW,left+14,108,right-14,246,0x80);return;}
    if(sTb->tagChatTyping){Ps_Panel(TBO_KIT_WINDOW,28,94,484,322,0x80);Ps_Pill(TBO_KIT_BAR,40,276,472,305,0x80);return;}
    for(team=0;team<2;++team){
        f32 x=team?262.0f:14.0f+left;
        Ps_Panel(TBO_KIT_WINDOW,x,78.0f,team?right-14.0f:250.0f,bottom+1.0f,0x80);
    }
    for(i=0;i<Port_TagSlots();++i){
        f32 x=Port_TagTeam(i)?269.0f:21.0f+left,y=116.0f+step*(f32)Port_TagTeamIndex(i);
        s32 occupied=Port_TagPlayerName(i)[0]!=0;
        Ps_Pill(!sTb->tagRoomAction&&i==sTb->tagRoomCur?TBO_KIT_SEL:i==sTb->tagMoving?TBO_KIT_GOLD:TBO_KIT_BAR,
                x,y,Port_TagTeam(i)?right-21.0f:243.0f,y+step-8.0f,occupied?0x80:0x58);
    }
    if(bottom+48.0f<=320.0f){
        if(strcmp(Port_TagCode(),"LOCAL0"))Ps_Panel(TBO_KIT_WINDOW,14+left,bottom+9,282,bottom+47,0x80);
        Ps_Pill(sTb->tagRoomAction?TBO_KIT_SEL:TBO_KIT_BAR,local?152+left:292,bottom+14,local?360-left:498-left,bottom+43,Port_TagCanStart()?0x80:0x58);
    }
}
static void Tb_DrawTagRoomText(void){
    char line[128];s32 i,team,local=!strcmp(Port_TagCode(),"LOCAL0");
    f32 step=Tb_TagRowStep(),bottom=Tb_TagBottom();
    f32 left=Tb_TagWideLeft(),right=512-left;
    if(sTb->tagQuick&&Port_TagPhase()<2){
        s32 seconds=sTb->modeT/60;
        Ps_Align(1);Ps_Text(256,145,Port_TagPhase()?"Connecting players...":"Searching for players...",.90f,430-2*left,1);
        sprintf(line,"%d:%02d",seconds/60,seconds%60);Ps_TextRaw(256,194,line,.74f,120,0);Ps_Align(0);
        return;
    }
    if(sTb->tagChatTyping){
        Ps_Text(44,107,"ROOM CHAT",.65f,410,3);
        for(i=0;i<Port_TagChatCount();++i)Ps_TextRaw(44,141+i*20,(char*)Port_TagChatLine(i),.43f,420,0);
        if(sTb->tagChatLen)Ps_TextRaw(48,284,sTb->tagChat,.46f,410,0);else Ps_Text(48,284,"Type a message...",.46f,410,4);
        Ps_Text(44,309,"Enter to send. Esc to close.",.35f,410,3);return;
    }
    for(team=0;team<2;++team){
        f32 x=team?279.0f:31.0f+left;
        Ps_Text(x,94,Port_TagFreeForAll()?"FIGHTERS":team?"TEAM 2":"TEAM 1",.66f,130,team?1:3);
        sprintf(line,Tb_Fmt(Port_TagTeamCount(team)==1?"%d fighter":"%d fighters"),Port_TagTeamCount(team));
        Ps_Align(2);Ps_TextRaw(team?right-31:233,97,line,.40f,76,0);Ps_Align(0);
    }
    for(i=0;i<Port_TagSlots();++i){
        const char *name=Port_TagPlayerName(i);f32 x=Port_TagTeam(i)?281.0f:33.0f+left,y=116.0f+step*(f32)Port_TagTeamIndex(i);
        f32 centre=y+(step-8.0f)*.5f;
        if(Port_TagCPU(i))sprintf(line,Tb_Fmt("CPU %02d"),Port_TagTeamIndex(i)+1);
        else Ps_Copy(line,name[0]?name:(char*)PortOnline_Text("Empty"),sizeof(line));
        Ps_TextRaw(x,Ps_TextTop(centre,.60f),line,.60f,142-left,!sTb->tagRoomAction&&i==sTb->tagRoomCur?1:name[0]?0:4);
        if(Port_TagCPU(i)){Ps_Align(2);Ps_Text(Port_TagTeam(i)?right-33:231,Ps_TextTop(centre,.40f),sTagDifficulty[Port_TagDifficulty(i)],.40f,76,3);Ps_Align(0);}
    }
    if(!local){
        if(bottom+48.0f<=320.0f){Ps_Text(28+left,bottom+18,"ROOM CODE",.38f,120,3);Ps_TextRaw(28+left,bottom+32,(char*)Port_TagCode(),.64f,240,1);}
        else {Ps_Align(1);Ps_TextRaw(256,66,(char*)Port_TagCode(),.58f,180,1);Ps_Align(0);}
    }
    if(bottom+48.0f<=320.0f){Ps_Align(1);Ps_Text(local?256:395-left*.5f,Ps_TextTop(bottom+28.0f,.62f),Port_TagHost()?"Choose Fighters":"Waiting for host",.62f,188-left,sTb->tagRoomAction?1:0);Ps_Align(0);}
}
#define TB_CODE_X 34.0f     /* the room code's six boxes */
#define TB_CODE_PITCH 62.0f
static void Tb_DrawJoin(void) {
    s32 c;

    Tb_Hosts(TBO_HOSTS_PUZZLED, 432.0f, 350.0f, 200.0f);
    for (c = 0; c < CODE_LEN; c++) { /* the code's six boxes */
        f32 x = TB_CODE_X + TB_CODE_PITCH * (f32)c;

        Tb_Key(x, 64.0f, x + TB_CODE_PITCH - 8.0f, 106.0f, c == sTb->codeLen);
    }
    Ps_Panel(TBO_KIT_WINDOW, 14.0f, 114.0f, 34.0f + TB_KEYPAD_W, sTb->tagJoin?324.0f:350.0f, 0x80);
}

static void Tb_DrawJoinText(void) {
    char one[2] = {0, 0};
    s32 c;

    Ps_Align(1);
    for (c = 0; c < CODE_LEN; c++) {
        f32 x = TB_CODE_X + TB_CODE_PITCH * (f32)c + (TB_CODE_PITCH - 8.0f) * 0.5f;

        one[0] = c < sTb->codeLen ? sTb->code[c] : (c == sTb->codeLen && (sTb->frames / 16) & 1 ? '_' : ' ');
        Ps_TextRaw(x, Ps_TextTop(85.0f, 1.15f), one, 1.15f, 40.0f, c < sTb->codeLen ? 3 : 0); /* (what is typed: a value) */
    }
    Ps_Align(0);
    Tb_Keypad(24.0f, 124.0f, KEY_ROWS, sTbKeys, sTb->tagJoin?sTagJoinBtn:sTbJoinBtn, sTb->tagJoin ? 3 : 4, 35.0f);
}

static void Tb_DrawAddr(void) {
    Tb_Hosts(TBO_HOSTS_PUZZLED, 432.0f, 350.0f, 200.0f);
    Ps_Pill(TBO_KIT_BAR, 24.0f, 64.0f, 24.0f + TB_KEYPAD_W, 98.0f, 0x80);
    Ps_Panel(TBO_KIT_WINDOW, 14.0f, 112.0f, 34.0f + TB_KEYPAD_W, 336.0f, 0x80);
}

static void Tb_DrawAddrText(void) {
    static char line[ADDR_LEN + 2];

    Ps_Copy(line, sTb->addr, ADDR_LEN + 2);
    Ps_Cat(line, (sTb->frames / 16) & 1 ? "_" : " ", ADDR_LEN + 2);
    if (sTb->addrLen == 0 && (sTb->frames / 16) & 1) {
        Ps_Text(40.0f, Ps_TextTop(81.0f, 0.6f), "THE OWNER'S ADDRESS:PORT", 0.6f, TB_KEYPAD_W - 30.0f, 4);
    } else {
        Ps_Text(40.0f, Ps_TextTop(81.0f, 0.86f), line, 0.86f, TB_KEYPAD_W - 30.0f, 3);
    }
    Ps_Text(26.0f, Ps_TextTop(106.0f, 0.42f), "NO :PORT TYPED: PORT 7000", 0.42f, TB_KEYPAD_W, 0);
    Tb_Keypad(24.0f, 120.0f, ADDR_ROWS, sTbAddrKeys, sTbAddrBtn, 3, 33.0f);
}

static void Tb_DrawWait(void) {
    if (sTb->found) {
        Tb_Hosts(TBO_HOSTS_CHEER, 426.0f, 350.0f, 180.0f);
    } else {
        Tb_Hosts(TBO_HOSTS_BINOCULARS, 434.0f, 350.0f, 210.0f);
    }
    Tb_Radar(264.0f, 188.0f, 80.0f);
    Ps_Panel(TBO_KIT_WINDOW, 10.0f, 84.0f, 180.0f, 246.0f, 0x80);
    Ps_Panel(TBO_KIT_WINDOW, 176.0f, 292.0f, 348.0f, 328.0f, 0x80); /* the search's clock (a window, not a bar to choose) */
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
    const char *code = getenv("BT4_RENDER_TBO") != NULL ? "YUH9JP" : Port_LobbyCode();

    if (sTb->host == 2) {
        s32 n = sTb->waitBack==TB_RANKED?TB_RANKED_WAITING:Port_LobbyQueueWaiting(sTb->queue);

        Ps_Text(22.0f, 94.0f, sTb->waitBack==TB_RANKED?"Ranked":"QUICK MATCH", 0.56f, 0.0f, 0);
        Ps_Align(1);
        Ps_Text(95.0f, 124.0f, sTb->waitBack!=TB_RANKED&&sTb->queue ? "TEAMS" : "ONE ON ONE", 0.86f, 156.0f, 1);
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
    } else if (sTb->host) {
        Ps_Text(22.0f, 94.0f, "ROOM CODE", 0.56f, 0.0f, 0);
        Ps_Align(1);
        if (code[0] != 0) {
            Ps_TextRaw(95.0f, 120.0f, (char *)code, 1.2f, 156.0f, 0);
        } else {
            Ps_Text(95.0f, 130.0f, "GETTING A CODE...", 0.5f, 156.0f, 0);
        }
        Ps_Align(0);
        Ps_Text(22.0f, 172.0f, code[0] != 0 ? "GIVE THIS CODE TO" : "ASKING THE", 0.46f, 150.0f, 0);
        Ps_Text(22.0f, 190.0f, code[0] != 0 ? "YOUR RIVAL" : "MATCHMAKING SERVICE", 0.46f, 150.0f, 0);
        if (Port_LobbyOther()) {
            Ps_Text(22.0f, 214.0f, "ANOTHER VERSION TRIED", 0.42f, 150.0f, 3);
        }
    } else {
        Ps_Text(22.0f, 94.0f, "JOINING ROOM", 0.56f, 0.0f, 0);
        Ps_Align(1);
        Ps_TextRaw(95.0f, 120.0f, sTb->code, 1.2f, 156.0f, 0);
        Ps_Align(0);
        Ps_Text(22.0f, 172.0f, "LOOKING FOR", 0.46f, 150.0f, 0);
        Ps_Text(22.0f, 190.0f, "THE HOST...", 0.46f, 150.0f, 0);
    }
    Ps_Align(1);
    if (sTb->found) {
        Ps_Text(262.0f, 302.0f, "YOUR RIVAL IS HERE!", 0.56f, 164.0f, 5);
    } else {
        sprintf(line, Tb_Fmt(sTb->host==2?"SEARCHING...  %d:%02d":"WAITING...  %d:%02d"), (int)(secs / 60), (int)(secs % 60));
        Ps_Text(262.0f, 302.0f, line, 0.52f, 164.0f, 0);
    }
    Ps_Align(0);
}

static void Tb_DrawBlock(void) {
    f32 gx = 512.0f - Ps_Left() - 82.0f;

    Tb_Hosts(TBO_HOSTS_PUZZLED, gx > 530.0f ? 530.0f : gx, 350.0f, 236.0f); /* (beside the window; on a 4:3 screen behind it) */
    Ps_Panel(TBO_KIT_WINDOW, 60.0f, 96.0f, 452.0f, 316.0f, 0x80);
    Ps_Pill(TBO_KIT_GOLD, 206.0f, 282.0f, 306.0f, 306.0f, 0x80);
}

static void Tb_DrawBlockText(void) {
    static char parts[96];
    const char *t = Port_DataFingerprintText();
    const char *m = t;
    s32 n;

    if(sTb->blockBack==TB_TAG||(sTb->blockBack==TB_JOIN&&sTb->tagJoin)){
        Ps_Heading(80,108,"Unable to Connect",.9f,250,0x80);
        Ps_Text(80,150,"Tag Team requires matching BT4 builds",.52f,275,0);
        Ps_Text(80,172,"and the same B14 Rev2 data on every computer.",.52f,275,0);
        Ps_Text(80,207,"Game data verification has not passed.",.48f,275,3);
        Ps_Text(80,232,"Check your game files, then try again.",.48f,275,0);
        Ps_Align(1);Ps_Text(256,285,"BACK",.56f,90,1);Ps_Align(0);return;
    }

    Ps_Heading(80.0f, 108.0f, "Cannot Go Online", 0.9f, 250.0f, 0x80);
    Ps_Msg(80.0f, 146.0f, "Online matches are only between", 1.0f, 0x80);
    Ps_Msg(80.0f, 166.0f, "two matching BT4 B14 Rev2 builds.", 1.0f, 0x80);
    while (*m != 0 && strncmp(m, "modified:", 9) != 0) {
        m++;
    }
    if (*m != 0) { /* which parts differ, as the data check says it */
        Ps_Copy(parts, "Changed: ", 96);
        Ps_Cat(parts, m + 10, 9 + 81);
    } else if (Port_DataFingerprint(NULL) == 1) {
        sprintf(parts, "Your data differs from BT4 B14 Rev2.");
    } else {
        sprintf(parts, "BT4 data verification has not passed.");
    }
    for (n = 0; parts[n] != 0; n++) {
        if (parts[n] == ',') {
            parts[n] = ' ';
        }
    }
    Ps_Msg(80.0f, 196.0f, parts, 1.0f, 0x80);
    Ps_Msg(80.0f, 226.0f, "Use this BT4 build on both computers.", 1.0f, 0x80);
    Ps_Msg(80.0f, 246.0f, "(Original BT3 and other mods use different data.)", 1.0f, 0x70);
    Ps_Align(1);
    Ps_Text(256.0f, 285.0f, "BACK", 0.56f, 0.0f, 1);
    Ps_Align(0);
}

/* The name's window: over everything else on the screen (drawn last). */
static void Tb_DrawName(void) {
    static char line[40];

    f32 x = 256.0f - TB_KEYPAD_W * 0.5f; /* (the keypad in the page's middle, its window round it) */

    Ps_Panel(TBO_KIT_WINDOW, x - 20.0f, 60.0f, x + TB_KEYPAD_W + 20.0f, 348.0f, 0x80);
    Ps_Text(x, 68.0f, "TYPE YOUR NAME", 0.66f, 0.0f, 2);
    Ps_Pill(TBO_KIT_BAR, x, 92.0f, x + TB_KEYPAD_W, 124.0f, 0x80);
    Ps_Copy(line, sTb->typed, 40);
    Ps_Cat(line, (sTb->frames / 16) & 1 ? "_" : " ", 40);
    Ps_TextRaw(x + 16.0f, Ps_TextTop(108.0f, 0.9f), line, 0.9f, TB_KEYPAD_W - 32.0f, 1);
    Tb_Keypad(x, 132.0f, NAME_ROWS, NAME_PAD_KEYS, NAME_PAD_BTNS, NAME_PAD_NB, 34.0f);
}

static void Tb_DrawSpar(void) {
    Tb_Hosts(TBO_HOSTS_CHEER, 406.0f, 350.0f, 200.0f);
    Tb_DrawRows(3, sTb->spCur, 110.0f);
    Ps_Panel(TBO_KIT_WINDOW, 14.0f, 230.0f, 300.0f, 326.0f, 0x80);
}

static void Tb_DrawSparText(void) {
    static char line[64];
    s32 secs = (sTb->frames - sTb->waitFrom) / 60;

    Ps_Text(26.0f, 76.0f, "SPARRING AT THE TOURNAMENT", 0.6f, 270.0f, 2);
    Ps_Text(36.0f, 115.0f, "You", 0.66f, 70.0f, sTb->spCur == 0 ? 1 : 0);
    Ps_Text(36.0f, 149.0f, "Partner", 0.66f, 80.0f, sTb->spCur == 1 ? 1 : 0);
    Ps_Text(36.0f, 183.0f, "Start Training", 0.66f, 200.0f, sTb->spCur == 2 ? 1 : 0);
    Ps_Align(2);
    Ps_Text(266.0f, 117.0f, Tb_Fighter(sTb->spMe), 0.54f, 170.0f, 3);
    Ps_Text(266.0f, 151.0f, Tb_Fighter(sTb->spFoe), 0.54f, 170.0f, 3);
    Ps_Align(0);
    Ps_Text(28.0f, 240.0f, sTb->host == 2 ? "QUICK MATCH SEARCH" : "JOINING A LOBBY", 0.5f, 260.0f, 2);
    sprintf(line, Tb_Fmt("SEARCHING  %d:%02d"), (int)(secs / 60), (int)(secs % 60));
    Ps_Text(28.0f, 264.0f, line, 0.52f, 260.0f, 5);
    Ps_Text(28.0f, 292.0f, "THE MATCH STARTS THE MOMENT", 0.42f, 260.0f, 0);
    Ps_Text(28.0f, 308.0f, "YOUR RIVAL ARRIVES", 0.42f, 260.0f, 0);
}

static void Tb_DrawQuick(void) {
    Tb_Hosts(TBO_HOSTS_MIC_WAVE, 404.0f, 350.0f, 240.0f);
    Tb_DrawRows(3, sTb->qkCur, 110.0f);
    Ps_Panel(TBO_KIT_WINDOW, 14.0f, 230.0f, 300.0f, 330.0f, 0x80);
}

static void Tb_DrawQuickText(void) {
    static char line[128];
    static char *tagModes[] = {"One on One","Free for All","2 vs 2","5 vs 5"};
    s32 q;

    Ps_Text(26.0f, 76.0f, "PICK YOUR BATTLE", 0.62f, 0.0f, 2);
    Ps_Text(36.0f, 115.0f, "Battle", 0.66f, 110.0f, sTb->qkCur == 0 ? 1 : 0);
    Ps_Align(2);
    Ps_Text(266.0f, 117.0f, sTb->quickFromTag ? (char*[]){"ONE ON ONE","FREE FOR ALL (6)","2 VS 2","5 VS 5"}[sTb->queue] : (sTb->queue ? "TEAMS (UP TO 5)" : "ONE ON ONE"), 0.54f, 140.0f, 3);
    Ps_Align(0);
    Ps_Text(36.0f, 149.0f, "Region", 0.66f, 110.0f, sTb->qkCur == 1 ? 1 : 0);
    Ps_Align(2);
    Ps_Text(266.0f, 151.0f, sTbRegionName[sTb->region], 0.54f, 150.0f, 3);
    Ps_Align(0);
    Ps_Text(36.0f, 183.0f, "Search", 0.66f, 110.0f, sTb->qkCur == 2 ? 1 : 0);
    Ps_Text(28.0f, 238.0f, "WAITING RIGHT NOW", 0.52f, 0.0f, 2);
    for (q = sTb->quickFromTag?1:0; q < (sTb->quickFromTag?4:2); q++) {
        s32 row=q-(sTb->quickFromTag?1:0);
        s32 n = getenv("BT4_RENDER_TEST")?-1:sTb->quickFromTag?Port_TagQueueWaiting(q-1):Port_LobbyQueueWaiting(q);
        f32 y=sTb->quickFromTag?255.0f+17.0f*(f32)row:262.0f+22.0f*(f32)row;
        char *label=sTb->quickFromTag?tagModes[q]:(q?"Teams":"One on One");

        Ps_Text(36.0f, y, label, 0.56f, 120.0f, q == sTb->queue ? 1 : 0);
        if (n < 0) {
            sprintf(line, "...");
        } else {
            sprintf(line, Tb_Fmt("%d WAITING"), (int)n);
        }
        Ps_Align(2);
        Ps_Text(286.0f, y, line, 0.5f, 120.0f, n > 0 ? 5 : 3);
        Ps_Align(0);
    }
    /* (the queues count everyone; what the region choice means instead of the rules, which the hosts' line says) */
    sprintf(line, Tb_Fmt("PLAYERS THERE FIRST, EVERYONE AFTER %d S"), (int)QK_REGION_WIDEN);
    Ps_Text(28.0f, 317.0f, sTb->queue?"NO TIME LIMIT - 114% SPEED":sTb->region == 0 ? "RIVALS NEAR YOU FIRST, THEN ANYWHERE" : sTb->region == QK_REGIONS - 1 ? "THE NEXT RIVAL, WHEREVER: THE FASTEST" : line,
            0.42f, 264.0f, 3);
}

static void Tb_DrawProfile(void) {
    Tb_Hosts(TBO_HOSTS_THUMBS_UP, 408.0f, 350.0f, 250.0f);
    Tb_DrawRows(PR_COUNT, sTb->prCur, 110.0f);
}

static void Tb_DrawProfileText(void) {
    extern int MenuTranslation_TboLanguage(void);
    static char value[PR_COUNT][32];
    static char *label[PR_COUNT] = {"Name", "Language"};
    /* (each language by its own name; the game's: "Automatic", in the language of the screens) */
    static char *languages[4] = {"Automatic", "English", "Portugu\xC3\xAAs", "Espa\xC3\xB1ol"};
    s32 i, language = MenuTranslation_TboLanguage();

    Ps_Copy(value[PR_NAME], Port_NetNameGet(), 32);
    if (language == 0) {
        Ps_Copy(value[PR_LANG], (char *)PortOnline_Text("Automatic"), 32);
    } else {
        PortOnline_Raw(1);
        Ps_Copy(value[PR_LANG], languages[language], 32);
        PortOnline_Raw(0);
    }
    Ps_Text(26.0f, 76.0f, "PLAYER CARD", 0.62f, 0.0f, 2);
    for (i = 0; i < PR_COUNT; i++) {
        f32 y = 110.0f + 34.0f * (f32)i;

        Ps_Text(36.0f, Ps_TextTop(y + 13.0f, 0.66f), label[i], 0.66f, 110.0f, i == sTb->prCur ? 1 : 0);
        Ps_Align(2);
        Ps_TextRaw(252.0f, Ps_TextTop(y + 13.0f, 0.54f), value[i], 0.54f, 126.0f, 3);
        Ps_Align(0);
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

/* Up (-1) and down (1) on the rules + vertical stack of up to 4 action buttons. */
static s32 Tb_LobbyNext(s32 r, s32 dir) {
    s32 owner = sTbLv.owner;
    s32 lastBtn = LB_BTN, k;
    for (k = 0; k < 4; k++) {
        if (Tb_LobbyAct(k) != 0) lastBtn = LB_BTN + k;
    }
    if (dir > 0) {
        if (r < LB_BTN) return r + 1;
        for (k = r - LB_BTN + 1; k < 4; k++) {
            if (Tb_LobbyAct(k) != 0) return LB_BTN + k;
        }
        return owner ? 0 : LB_BTN;
    }
    if (r == 0) return lastBtn;
    if (r < LB_BTN) return r - 1;
    for (k = r - LB_BTN - 1; k >= 0; k--) {
        if (Tb_LobbyAct(k) != 0) return LB_BTN + k;
    }
    return owner ? LB_BTN - 1 : lastBtn;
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

    if(sTb->lbTournamentRequest&&v->state==2&&v->owner){
        if(!v->mode)Port_LobbyDo(LOBBY_RULE,LOBBY_RULE_MODE,1);
        sTb->lbTournamentRequest=0;
    }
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
            if (side < 0) {
                sTb->lbCol = 0;
                Snd_PlaySe(1, 0);
            }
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
        Tb_Hosts(sTb->lbHostPose, sTb->lbHostX + t * t * 320.0f, 350.0f, sTb->lbHostH);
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
            Ps_TextRaw(54.0f, Ps_TextTop(mid, 0.6f), v->name[i], 0.6f, v->isOwner[i] || i == v->me ? 102.0f : 140.0f, on ? 1 : i == v->me ? 3 : 0);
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
            Ps_TextRaw(x0 + 16.0f, y0 + 8.0f, v->name[sTb->lbPopPlace], 0.6f, x1 - x0 - 32.0f, 3);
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
    switch (sTb->mode) {
    case TB_HUB:
        return sTbHubSay[sTb->hubCur];
    case TB_TAG:{
        if(!sTb->tagSetup)return sTb->tagCur==0?"Search for a simultaneous 2 vs 2 battle.":sTb->tagCur==1?"Create a room for 2 vs 2, 5 vs 5 or six-player Free for All.":sTb->tagCur==3?"Play a room on this device with CPU fighters. No network is needed.":"Join a room with its code.";
        static char *help[9]={
            "Choose team battles or a six-player free-for-all.",
            "Set the number of slots on Team 1. Both teams can have up to ten fighters in total.",
            "Set the number of slots on Team 2. The teams can have different numbers of fighters.",
            "Choose a time limit or play until one team is defeated.",
            "Fill empty slots with CPU fighters or leave them open. You can also edit each slot in the room.",
            "Set the starting CPU difficulty. Each CPU slot can have its own difficulty in the room.",
            "Create a room and share its code. You can start with empty slots if both teams have a fighter.",
            "Join your friends with a six-character room code. Everyone must use the same BT4 build.",
            "Find players for Free for All, 2 vs 2 or 5 vs 5."};
        if(Tb_TagSquads()&&sTb->tagCur==1)return "Set how many teams fight each other in the Free for All. Up to ten fighters in total.";
        if(Tb_TagSquads()&&sTb->tagCur==2)return "Set how many fighters each team has. With one, every fighter fights alone.";
        return help[sTb->tagCur>=0&&sTb->tagCur<9?sTb->tagCur:0];}
    case TB_TAG_ROOM:
        if(sTb->tagQuick&&Port_TagPhase()<2)return "Waiting for four players to join the 2 vs 2 battle.";
        if(sTb->tagChatTyping)return "Type your message with the keyboard. ENTER sends it and ESC closes the chat.";
        if(!Port_TagHost())return "SELECT copies the room code. The host arranges the teams and starts character selection.";
        if(sTb->tagMoving>=0)return "Choose a destination with X. TRIANGLE cancels. SELECT copies the room code.";
        if(Port_TagCPU(sTb->tagRoomCur))return "L1/R1: Change difficulty.";
        return "Arrange the teams and choose your fighters.";
    case TB_CREATE:
        return sTb->createAddress?"Host a lobby by address. Share your address and port with the other players.":"Choose the match rules, create a room and share its code.";
    case TB_ADDR:
        return "Enter the host address and port, then choose Join.";
    case TB_BRACKET:
        return Tb_BracketHelp();
    case TB_JOIN:
        return sTb->tagJoin?"Enter the six-character room code or paste it from the clipboard, then confirm to join.":"Enter the six-character room code or paste it from the clipboard, then confirm to join.";
    case TB_WAIT:
        if(sTb->found)return "Here we go! The match is starting!";
        if(sTb->host==2)return "Quick Match searches its public queue. It only matches players using the same battle type. To enter a room code, choose Join Room.";
        if(sTb->host)return "Your private room is open. Share its code; your rival must choose Join Room and enter it. Quick Match does not use room codes.";
        return "Joining the private room with this code. Wait for the host to connect.";
    case TB_BLOCK:
        return sTb->blockBack==TB_TAG||(sTb->blockBack==TB_JOIN&&sTb->tagJoin)?"Every player needs the same BT4 B14 Rev2 build and verified game data.":"Online fights require the same BT4 B14 Rev2 build and verified data on both computers.";
    case TB_SPAR:
        return "Warm up at the tournament while we search! Pick yourself and a sparring partner.";
    case TB_QUICK:
        return sTb->qkCur == 1 ? "Auto: rivals near you first. A region: players there first, everyone after 40 s. Anywhere: the fastest."
                               : "Press Search to enter the public queue. It only matches players searching the same battle type. To use a room code, choose Join Room.";
    case TB_NAME:
        return "Enter your player name, then choose Done. SQUARE deletes a character; START confirms.";
    case TB_RANKED:
        return "Choose individual or native team battles to earn ranking points.";
    case TB_CROSSPLAY:
        return sTb->cxCur == 0 ? "Quick Match pairs Mobile vs PC only on the dedicated CrossPlay server."
             : sTb->cxCur == 1 ? "Create a private CrossPlay room (X code). Any platform can join."
             : sTb->cxCur == 2 ? "Open a multiplatform CrossPlay lobby for up to 8 players and spectators."
                               : "Enter a CrossPlay X code to join a room or lobby on PC or Android.";
    case TB_PROFILE:
        if (sTb->prCur == PR_LANG) {
            return "Choose the language of the online screens. It changes at once.";
        }
        return "Choose the player name shown to opponents and other players in your rooms.";
    case TB_LOBBY:
        if (sTbLv.state == 1) {
            return sTbLv.owner ? "Opening your lobby! The others join it with its code." : "Knocking at the lobby's door...";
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
        return sTbLv.code[0] != 0 ? "Your lobby is open! Give the others its code: they join with Join Room. Then put two of you in 1P and 2P."
                                  : "Your lobby is open! The others join with your address and port. Then put two of you in 1P and 2P.";
    }
    return "";
}

/* Each page's title (by TB_ mode), as its heading shows it and the screen reader says it. */
static char *sTbTitle[16] = {"Tenkaichi Budokai Online","New Lobby","Join","Searching","Profile","Profile","Quick Match","Train While Waiting","Tenkaichi Budokai Online","Tag Team","Tag Team Room","Lobby","Join by Address","Tournament","Ranked","CrossPlay"};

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
    case TB_RANKED:
        Ps_Copy(focus, sTbRankedActions[sTb->rankedPage ? sTb->rankedPage : sTb->rankedCur], 160);
        break;
    case TB_TAG:
        Ps_Copy(focus, "Tag Team Settings", 160); break;
    case TB_TAG_ROOM:
        sprintf(focus, Tb_Fmt("Tag Team Room, %d of %d fighters"), Port_TagCount(), Port_TagCapacity()); break;
    case TB_CREATE:
        Ps_Copy(focus,sTbCreateLabel[sTb->crCur],160);
        break;
    case TB_ADDR:
        Ps_Copy(focus,"Join by Address",160);
        break;
    case TB_BRACKET:
        Tb_BracketFocus(focus);
        break;
    case TB_JOIN:
        Tb_KeyFocus(focus, KEY_ROWS, sTbKeys, sTb->tagJoin?sTagJoinBtn:sTbJoinBtn, 3);
        Ps_Copy(now, sTb->code, 40);
        break;
    case TB_NAME:
        Tb_KeyFocus(focus, NAME_ROWS, NAME_PAD_KEYS, NAME_PAD_BTNS, NAME_PAD_NB);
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
        Ps_Copy(focus, "Cannot go online. Online matches are only between two matching BT4 B14 Rev2 builds.", 160);
        break;
    case TB_LOBBY:
        Tb_LobbyFocus(focus, now);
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
            Ps_Copy(line, sTb->mode == TB_JOIN ? "Code: " : sTb->mode == TB_LOBBY ? "Chat: " : "Name: ", 256);
            if (sTb->mode == TB_JOIN) {
                Tb_Spell(part, now, 64);
                Ps_Cat(line, now[0] != 0 ? part : (sTb->tagJoin?"empty":"empty"), 256);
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

/* The hosts' line (Tb_Help) for the game's box, in the game's text: 16-bit, 0xFEFF first, cut at spaces into lines of
   what fits (three at most) up to the step of the box's top right corner (at about 410 of the screen's 512: the box
   is the game's movie, over the whole screen). Another buffer for another line (the screen reader tells them apart by
   that). NULL: no line. */
static u16 *Tb_BoxLine(void) {
    static u16 buf[2][TB_BOX_LINE];
    static char said[TB_BOX_LINE];
    static s32 cur = -1;
    char *say = (char *)PortOnline_Text(sTb->say > 0 ? sTb->sayLine : Tb_Help());
    u16 *out;
    s32 room;
    s32 n;
    s32 start;
    s32 lines;
    s32 at;
    s32 k;

    if (say == NULL || say[0] == 0) {
        return NULL;
    }
    {   /* in the chosen language (its file's line for this one), as the rest of the menu */
        static char tr[512];
        extern int Port_TrLine(const char *original, char *out, int size);

        if (Port_TrLine(say, tr, sizeof(tr))) {
            say = tr;
        }
    }
    for (k = 0; cur >= 0 && say[k] == said[k] && say[k] != 0; k++) {
    }
    if (cur >= 0 && say[k] == said[k]) {
        return buf[cur];
    }
    Ps_Copy(said, say, TB_BOX_LINE);
    cur = cur == 0 ? 1 : 0;
    out = buf[cur];
    room = MsgWin_PortLineRoom(400);
    out[0] = 0xFEFF;
    n = 1;
    start = 1;
    lines = 1;
    at = 0;
    while (say[at] == ' ') {
        at++;
    }
    while (say[at] != 0 && n < TB_BOX_LINE - 2) {
        s32 end = at;
        s32 mark = n;

        while (say[end] != 0 && say[end] != ' ') {
            end++;
        }
        if (n > start) {
            out[n++] = ' ';
        }
        for (k = at; k < end && n < TB_BOX_LINE - 1; k++) { /* (UTF-8 to the box's 16-bit letters: a translation's accents) */
            u32 c = (u8)say[k];

            if (c >= 0xC0 && c < 0xE0 && k + 1 < end) {
                c = ((c & 0x1F) << 6) | ((u8)say[k + 1] & 0x3F);
                k += 1;
            } else if (c >= 0xE0 && c < 0xF0 && k + 2 < end) {
                c = ((c & 0x0F) << 12) | (((u8)say[k + 1] & 0x3F) << 6) | ((u8)say[k + 2] & 0x3F);
                k += 2;
            }
            out[n++] = (u16)c;
        }
        out[n] = 0;
        if (mark > start && lines < 3 && Font_GetWidth(out + start) > room) { /* the word goes to the next line */
            out[mark] = '\n';
            start = mark + 1;
            lines++;
        }
        at = end;
        while (say[at] == ' ') {
            at++;
        }
    }
    out[n] = 0;
    return out;
}

/* Captions use the same proportional font pipeline as the menu labels. Their
 * original message record remains attached for screen readers. */
static s32 Tb_HelpWrap(char *text,char lines[3][128],f32 scale,f32 width){
    s32 at=0,row=0,used=0;char trial[128];
    memset(lines,0,3*128);
    while(text[at]){
        s32 end=at,k,n=used;
        while(text[at]==' ')++at;if(!text[at])break;end=at;
        while(text[end]&&text[end]!=' ')++end;
        if(end-at+used+(used!=0)>=128){
            if(!used||++row>=3)return 4;used=0;continue;
        }
        for(k=0;k<used;++k)trial[k]=lines[row][k];trial[used]=0;
        if(n&&n<127)trial[n++]=' ';
        for(k=at;k<end&&n<127;++k)trial[n++]=text[k];trial[n]=0;
        if(used&&Ps_MsgWidthLiteral(trial,scale)>width){
            if(++row>=3)return 4;used=0;continue;
        }
        for(k=0;k<=n;++k)lines[row][k]=trial[k];used=n;at=end;
    }
    return row+1;
}
static void Tb_DrawHelpCaption(void){
    static char previous[TB_BOX_LINE],lines[3][128];
    static unsigned generation;
    static s32 count;
    static f32 scale,lastWidth;
    char *text=(char *)PortOnline_Text(Tb_Help());static char translated[TB_BOX_LINE];
    extern int Port_TrLine(const char *,char *,int);
    if(Port_TrLine(text,translated,sizeof(translated)))text=translated;
    f32 width=(512.0f-2.0f*Ps_Left())-64.0f;
    unsigned current=PortTbo_TextGeneration();s32 i,same=1;
    for(i=0;text[i]||previous[i];++i)if(text[i]!=previous[i]){same=0;break;}
    if(!same||current!=generation||width!=lastWidth||!count){
        for(i=0;text[i]&&i<TB_BOX_LINE-1;++i)previous[i]=text[i];previous[i]=0;
        generation=current;lastWidth=width;
        /* two lines at most over the buttons' row, as large as they fit; three smaller if it takes three */
        for(scale=1.52f;scale>.86f;scale-=.04f){count=Tb_HelpWrap(text,lines,scale,width);if(count<=(scale>1.34f?1:2))break;}
        if(count>2)for(scale=.86f;scale>.70f;scale-=.04f){count=Tb_HelpWrap(text,lines,scale,width);if(count<=3)break;}
        if(count>3)count=3;
        if(getenv("BT4_RENDER_TEST")&&getenv("BT4_TBO_TEXT_CAPTURE"))
            fprintf(stderr,"tag typography caption: lines=%d scale=%.2f width=%.1f\n",count,scale,width);
    }
    {   /* the lines' capitals centred on these heights (the buttons' row: y 425) */
        static const f32 mid[3][3]={{384.0f},{371.0f,398.0f},{368.0f,386.0f,404.0f}};
        for(i=0;i<count;++i)Ps_MsgLiteral(Ps_Left()+32.0f,mid[count-1][i]-(PS_MSG_BASE-PS_MSG_CAP*.5f)*scale,lines[i],scale,0x80);
    }
}

/* What a page draws comes in from the left as it opens, as the hub's bars do (the hub moves its own: Td_Hub);
   the title, the player card and the box stay where they are. The name's keypad comes in over the profile, which
   stays (on: 2 for the keypad). */
static void Tb_PageIn(s32 on) {
    s32 page = on == 2 || (on == 1 && sTb->mode != TB_HUB && sTb->mode != TB_BLOCK && sTb->mode != TB_NAME);

    Ps_SetShift(page ? (1.0f - Tb_In(0)) * -160.0f : 0.0f);
}

/* The screen's title at the top left: large capitals, gold to orange in a dark edge, on a band of light that fades to the
   right, floating a little; up to the name plate. */
#define TB_TITLE_SCALE 1.65f
#define TB_TITLE_ROOM 196.0f /* (on a phone, between the touch pad's L1 and its pause button) */
static void Tb_Title(const char *heading) {
    char *text = (char *)PortOnline_Text(heading);
    f32 x = Tb_TitleLeft() + 40.0f;
    f32 room = 300.0f + Tb_TagCardShift() - 12.0f - x;
    extern int Port_MenusWide(void);
    f32 w = Ps_TextWidth(text, TB_TITLE_SCALE) * (Port_MenusWide() && Port_PageAspectMilli() >= 2000 ? 1.2f : 1.0f); /* (as Ps_TextExOuterXY) */
    f32 y = 30.0f + sinf((f32)sTb->frames * 0.05f) * 1.2f;
    f32 end;

    if (room > TB_TITLE_ROOM) {
        room = TB_TITLE_ROOM;
    }
    if (w > room) {
        w = room;
    }
    end = x + w + 34.0f;
    Ps_Quad(Ps_Left(), 6.0f, end, 6.0f, Ps_Left(), 54.0f, end - 10.0f, 54.0f, Ps_Rgba(0x14, 0x08, 0x3C, 0x60), Ps_Rgba(0x14, 0x08, 0x3C, 0),
            Ps_Rgba(0x0A, 0x04, 0x20, 0x68), Ps_Rgba(0x0A, 0x04, 0x20, 0));
    Ps_Quad(Ps_Left(), 53.0f, end - 10.0f, 53.0f, Ps_Left(), 55.0f, end - 10.0f, 55.0f, Ps_Rgba(0xFF, 0xC8, 0x50, 0x80), Ps_Rgba(0xFF, 0xC8, 0x50, 0),
            Ps_Rgba(0xC0, 0x80, 0x20, 0x80), Ps_Rgba(0xC0, 0x80, 0x20, 0));
    Ps_TextExOuter(x, Ps_TextTop(y, TB_TITLE_SCALE), text, TB_TITLE_SCALE, room, Ps_Rgba(0xFF, 0xF8, 0xC8, 0x80), Ps_Rgba(0xFF, 0x98, 0x18, 0x80),
                   Ps_Rgba(0x6A, 0x18, 0x00, 0x80), Ps_Rgba(0x10, 0x04, 0x28, 0x80), 1.6f);
}

static s32 sTbLive; /* (the frame's `live`, for the redesign's touch places) */
static s32 sTdDrew; /* the redesign drew this frame's page (tbo_look.inc): the old drawing is skipped */
#include "tbo_look.inc"

static void Tb_Draw(void) {
    sTdDrew = Td_Draw(sTbLive);
    if (sTdDrew) { /* (the game's box keeps the hosts' line for the screen reader, undrawn) */
        u16 *box = NULL;

        if (sTb->mode == TB_LOBBY && !sTb->lbChat && sTb->say <= 0) {
            box = Tb_LobbyBox();
        }
        if (box == NULL) {
            box = Tb_BoxLine();
        }
        MsgWin_PortSkipDraw(1);
        MsgWin_PortDrawStringHd(box);
        MsgWin_PortSkipDraw(0);
        if (sTb->flash > 0) {
            u32 c = Ps_Rgba(0xFF, 0xFF, 0xFF, sTb->flash * 0x80 / TB_FLASH_FRAMES);
            Ps_Rect(Ps_Left(), 0.0f, 512.0f - Ps_Left(), 448.0f, c, c);
        }
        return;
    }
    Tb_PageIn(1);
    switch (sTb->mode) {
    case TB_HUB:
        /* (the main screen is the redesign's: Td_Hub, tbo_look.inc) */
        break;
    case TB_RANKED:
        Tb_DrawRanked();
        break;
    case TB_TAG:
        Tb_DrawTag(); break;
    case TB_TAG_ROOM:
        Tb_DrawTagRoom(); break;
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
    case TB_SPAR:
        Tb_DrawSpar();
        break;
    case TB_BLOCK:
        break; /* (drawn last, over the rest) */
    case TB_LOBBY:
        Tb_DrawLobby();
        break;
    case TB_BRACKET:
        Tb_DrawBracket();
        break;
    default:
        Tb_DrawProfile();
        break;
    }
    Tb_PageIn(0);
    {   /* the player's name plate: a gold frame round a green screen, the Capsule Corp. seal (the name: Tb_DrawText) */
        f32 x0 = 300.0f + Tb_TagCardShift(), x1 = 504.0f + Tb_TagCardShift();
        Ps_Panel(TBO_TM_NAME, x0, 8.0f, x1, 50.0f, 0x80);
        Ps_Disc(x0 + 21.0f, 29.0f, 12.0f, Ps_Rgba(0xFF, 0xFF, 0xFF, 0x80), Ps_Rgba(0xFF, 0xFF, 0xFF, 0x80));
        Ps_Disc(x0 + 21.0f, 29.0f, 10.2f, Ps_Rgba(0x3C, 0x78, 0xE6, 0x80), Ps_Rgba(0x1E, 0x50, 0xB4, 0x80));
    }
    {   /* the box at the foot with the hosts' line (the buttons in it: Tb_DrawText); in a lobby what happened last. The
           game's box keeps the line (the screen reader's) but this one is drawn: slimmer, in the machine's look */
        u16 *box = NULL;

        if (sTb->mode == TB_LOBBY && !sTb->lbChat && sTb->say <= 0) {
            box = Tb_LobbyBox();
        }
        if (box == NULL) { /* (not `?:`: the 32-bit pointers) */
            box = Tb_BoxLine();
        }
        Ps_Panel(TBO_KIT_DIALOG, Ps_Left() + 8.0f, TB_BOX_TOP, 512.0f - Ps_Left() - 8.0f, TB_BOX_BOTTOM, 0x80);
        MsgWin_PortSkipDraw(1);
        MsgWin_PortDrawStringHd(box);
        MsgWin_PortSkipDraw(0);
    }
    Tb_DrawHelpCaption();
    if (sTb->mode == TB_BLOCK) {
        Tb_DrawBlock();
    }
}

static void Tb_DrawText(void) {
    char **title = sTbTitle;
    if (sTdDrew) {
        return; /* (the redesign wrote its own) */
    }
    const char *heading=title[sTb->mode];
    if(sTb->mode==TB_WAIT&&!sTb->found&&sTb->host!=2)heading=sTb->host?"Room Open":"Joining Room";
    if(sTb->mode==TB_TAG_ROOM&&sTb->tagQuick&&Port_TagPhase()<2)heading="Quick Match";

    Tb_Title((sTb->mode==TB_JOIN&&sTb->tagJoin)?"Join Room":heading);
    Tb_PageIn(1);
    if (sTb->mode != TB_HUB) {
        Ps_SetTextBoost(sTb->mode == TB_LOBBY || sTb->mode == TB_BRACKET ? TB_PAGE_TEXT_DENSE : TB_PAGE_TEXT); /* (the hub sizes its own) */
    }
    switch (sTb->mode) {
    case TB_HUB:
        /* (drawn whole by Td_Hub) */
        break;
    case TB_RANKED:
        Tb_DrawRankedText();
        break;
    case TB_TAG:
        Tb_DrawTagText(); break;
    case TB_TAG_ROOM:
        Tb_DrawTagRoomText(); break;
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
    case TB_SPAR:
        Tb_DrawSparText();
        break;
    case TB_BLOCK:
        break;
    case TB_LOBBY:
        Tb_DrawLobbyText();
        break;
    case TB_BRACKET:
        Tb_DrawBracketText();
        break;
    default:
        Tb_DrawProfileText();
        break;
    }
    Tb_PageIn(0);
    if (sTb->mode == TB_LOBBY) {
        Tb_DrawLobbyWin();
    }
    Ps_SetTextBoost(1.0f);
    /* (no status and no title under it: "ONLINE" was not whether the game is connected, and the title is the
       screen's heading) */
    {   /* the name plate's words: "1P" on its seal, the name on its screen */
        f32 x0 = 300.0f + Tb_TagCardShift();
        PortOnline_Raw(1);
        Ps_Align(1);
        Ps_TextEx(x0 + 21.0f, Ps_TextTop(29.5f, 0.52f), "1P", 0.52f, 18.0f, Ps_Rgba(0xFF, 0xFF, 0xFF, 0x80), Ps_Rgba(0xE0, 0xEC, 0xFF, 0x80),
                  Ps_Rgba(0x10, 0x28, 0x60, 0x80));
        Ps_Align(0);
        Ps_TextEx(x0 + 40.0f, Ps_TextTop(29.5f, 0.86f), (char *)Port_NetNameGet(), 0.86f, 154.0f, Ps_Rgba(0xF0, 0xFF, 0xF2, 0x80),
                  Ps_Rgba(0x9C, 0xF4, 0xB4, 0x80), Ps_Rgba(0x02, 0x20, 0x0C, 0x80));
        PortOnline_Raw(0);
    }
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
        Ps_TextEx(256.0f, 334.0f, sTb->noteLine, 0.60f, 480.0f, Ps_Rgba(0xFF, 0xF8, 0xB0, a), Ps_Rgba(0xFF, 0xC8, 0x30, a), Ps_Rgba(0x5C, 0x24, 0x08, a));
        Ps_Align(0);
    }
    if (sTb->flash > 0) { /* the Time Machine's jump ending: its white flash fades over the page that opened */
        u32 c = Ps_Rgba(0xFF, 0xFF, 0xFF, sTb->flash * 0x80 / TB_FLASH_FRAMES);
        Ps_Rect(Ps_Left(), 0.0f, 512.0f - Ps_Left(), 448.0f, c, c);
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

/* The pages are the redesign's (tbo_look.inc): the places below are in its design units (2712 x 1220), as it draws. */
static s32 Tb_TouchIn(f32 x, f32 y, f32 x0, f32 y0, f32 x1, f32 y1) {
    return x >= Td_X(x0) && x <= Td_X(x1) && y >= Td_Y(y0) && y <= Td_Y(y1);
}

static void Tb_TouchPick(s32 *cur, s32 i) {
    *cur = i;
    gPad[0].gamePressed |= PADG_CROSS;
}

static void Tb_TouchKeys(f32 x, f32 y, s32 rows, char (*keys)[KEY_COLS + 1], const TbKeyBtn *b, s32 nb, f32 x0, f32 y0, f32 kw, f32 kh, f32 gap, s32 skipRow) {
    f32 by = y0 + (f32)rows * (kh + gap) + 6.0f;
    s32 r, c, k;

    for (r = 0; r < rows; r++) {
        for (c = 0; c < KEY_COLS; c++) {
            f32 kx = x0 + (f32)c * (kw + gap), ky = y0 + (f32)r * (kh + gap);

            if (keys[r][c] != ' ' && Tb_TouchIn(x, y, kx, ky, kx + kw, ky + kh)) {
                sTb->keyRow = r;
                sTb->keyCol = c;
                gPad[0].gamePressed |= PADG_CROSS;
                return;
            }
        }
    }
    for (k = 0; k < nb; k++) {
        f32 kx = x0 + (f32)b[k].c0 * (kw + gap), xe = x0 + (f32)b[k].c1 * (kw + gap) + kw, ky = by + (f32)b[k].row * (kh + gap);

        if (b[k].row != skipRow && Tb_TouchIn(x, y, kx, ky, xe, ky + kh)) {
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
        /* Direct vertical drag-scroll ONLY when finger drags inside the menu list column. */
        if (Tb_TouchIn(ox, oy, 40.0f, 180.0f, 1280.0f, 1100.0f) &&
            (sTb->mode == TB_HUB || sTb->mode == TB_RANKED ||
             sTb->mode == TB_CREATE || sTb->mode == TB_TAG || sTb->mode == TB_TAG_ROOM ||
             sTb->mode == TB_LOBBY || sTb->mode == TB_PROFILE)) {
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
    sTdBody = 0;
    /* Global footer Back prompt tap (bottom-right corner) works across all inner screens */
    if (sTb->mode != TB_HUB && Tb_TouchIn(x, y, 2380.0f, 1110.0f, 2700.0f, 1218.0f)) {
        gPad[0].gamePressed |= PADG_TRIANGLE;
        return;
    }
    switch (sTb->mode) {
    case TB_PROFILE: /* (the clean profile, tbo_look.inc Td_Profile: the tabs, Name, Language, the code, the achievements) */
        if (sTbAllAch) {
            gPad[0].gamePressed |= PADG_TRIANGLE;
        } else if (Tb_TouchIn(x, y, 129.0f, 732.0f, 713.0f, 828.0f)) {
            Tb_TouchPick(&sTb->prCur, PR_NAME);
        } else if (Tb_TouchIn(x, y, 129.0f, 854.0f, 713.0f, 950.0f)) {
            Tb_TouchPick(&sTb->prCur, PR_LANG);
        } else if (Tb_TouchIn(x, y, 900.0f, 30.0f, 1240.0f, 126.0f)) {
            sTbProfTab = 0;
            Snd_PlaySe(1, 0);
        } else if (Tb_TouchIn(x, y, 1250.0f, 30.0f, 1820.0f, 126.0f)) {
            sTbProfTab = 1;
            Snd_PlaySe(1, 0);
        } else if (Tb_TouchIn(x, y, 1830.0f, 30.0f, 2260.0f, 126.0f)) {
            sTbProfTab = 2;
            Snd_PlaySe(1, 0);
        } else if (Tb_TouchIn(x, y, 100.0f, 985.0f, 745.0f, 1095.0f)) {
            gPad[0].gamePressed |= PADG_SELECT;
        } else if (sTbProfTab == 2 && Tb_TouchIn(x, y, 800.0f, 150.0f, 2617.0f, 1105.0f)) {
            gPad[0].gamePressed |= PADG_SQUARE;
        }
        break;
    case TB_HUB: /* (Td_Hub: the eight rows beside Trunks) */
        for (i = 0; i < HUB_COUNT; i++) {
            if (Tb_TouchIn(x, y, 40.0f, 248.0f + 108.0f * (f32)i, 1180.0f, 356.0f + 108.0f * (f32)i)) {
                Tb_TouchPick(&sTb->hubCur, i);
            }
        }
        break;
    case TB_CROSSPLAY: /* 2x2 Dual Dimension cards */
        if (Tb_TouchIn(x, y, 80.0f, 350.0f, 1320.0f, 680.0f)) {
            Tb_TouchPick(&sTb->cxCur, 0);
        } else if (Tb_TouchIn(x, y, 1392.0f, 350.0f, 2632.0f, 680.0f)) {
            Tb_TouchPick(&sTb->cxCur, 1);
        } else if (Tb_TouchIn(x, y, 80.0f, 715.0f, 1320.0f, 1045.0f)) {
            Tb_TouchPick(&sTb->cxCur, 2);
        } else if (Tb_TouchIn(x, y, 1392.0f, 715.0f, 2632.0f, 1045.0f)) {
            Tb_TouchPick(&sTb->cxCur, 3);
        }
        break;
    case TB_RANKED:
        if (!sTb->rankedPage) {
            for (i = 0; i < 3; i++) {
                if (Tb_TouchIn(x, y, 1260.0f, 380.0f + 125.0f * (f32)i, 2630.0f, 490.0f + 125.0f * (f32)i)) {
                    Tb_TouchPick(&sTb->rankedCur, i);
                }
            }
        } else if (sTb->rankedPage == 1 && Tb_TouchIn(x, y, 80.0f, 344.0f, 2632.0f, 1064.0f)) {
            gPad[0].gameRepeat |= (x < Td_X(1356.0f) ? PADG_LEFT : PADG_RIGHT);
        }
        break;
    case TB_CREATE:
        for (i = 0; i < CR_OPEN; i++) {
            if (Tb_TouchIn(x, y, 80.0f, 360.0f + 96.0f * (f32)i, 1560.0f, 444.0f + 96.0f * (f32)i)) {
                sTb->crCur = i;
                if (i != CR_ADDR || sTb->createAddress) {
                    gPad[0].gameRepeat |= (x < Td_X(1180.0f) ? PADG_LEFT : PADG_RIGHT);
                }
            }
        }
        if (Tb_TouchIn(x, y, 1700.0f, 740.0f, 2570.0f, 852.0f)) {
            Tb_TouchPick(&sTb->crCur, CR_OPEN);
        }
        break;
    case TB_WAIT:
        if (!sTb->found && Tb_TouchIn(x, y, 1560.0f, 360.0f, 2632.0f, 1040.0f)) {
            gPad[0].gamePressed |= PADG_SQUARE;
        }
        break;
    case TB_SPAR:
        if (Tb_TouchIn(x, y, 130.0f, 476.0f, 1430.0f, 586.0f)) {
            sTb->spCur = 0;
            gPad[0].gameRepeat |= (x < Td_X(980.0f) ? PADG_LEFT : PADG_RIGHT);
        } else if (Tb_TouchIn(x, y, 130.0f, 616.0f, 1430.0f, 726.0f)) {
            sTb->spCur = 1;
            gPad[0].gameRepeat |= (x < Td_X(980.0f) ? PADG_LEFT : PADG_RIGHT);
        } else if (Tb_TouchIn(x, y, 130.0f, 780.0f, 1430.0f, 896.0f)) {
            Tb_TouchPick(&sTb->spCur, 2);
        }
        break;
    case TB_TAG:
        if (!sTb->tagSetup) {
            for (i = 0; i < Tb_TagEntries(); i++) {
                f32 x0 = 80.0f + 1304.0f * (f32)(i % 2), y0 = 364.0f + 356.0f * (f32)(i / 2);
                if (Tb_TouchIn(x, y, x0, y0, x0 + 1248.0f, y0 + 316.0f)) {
                    Tb_TouchPick(&sTb->tagCur, i);
                }
            }
        } else {
            s32 slot = 0;
            for (i = 0; i < 8; i++) {
                if (i == 6) continue;
                if (sTb->tagPreset != 3 && (i == 1 || i == 2)) continue;
                if (Tb_TouchIn(x, y, 80.0f, 360.0f + 96.0f * (f32)slot, 1560.0f, 444.0f + 96.0f * (f32)slot)) {
                    if (i == 7) {
                        Tb_TouchPick(&sTb->tagCur, i);
                    } else {
                        sTb->tagCur = i;
                        gPad[0].gameRepeat |= (x < Td_X(1180.0f) ? PADG_LEFT : PADG_RIGHT);
                    }
                }
                slot++;
            }
            if (Tb_TouchIn(x, y, 1696.0f, 740.0f, 2576.0f, 852.0f)) {
                Tb_TouchPick(&sTb->tagCur, 6);
            }
        }
        break;
    case TB_TAG_ROOM:
        if (!(sTb->tagQuick && Port_TagPhase() < 2) && !sTb->tagChatTyping) {
            s32 local = !strcmp(Port_TagCode(), "LOCAL0");
            for (i = 0; i < Port_TagSlots(); i++) {
                s32 t = Port_TagTeam(i), k = Port_TagTeamIndex(i);
                f32 x0 = t ? 1392.0f : 80.0f, y0 = 442.0f + sTdTagStep * (f32)k;
                if (Tb_TouchIn(x, y, x0 + 40.0f, y0, x0 + 1200.0f, y0 + sTdTagStep - 12.0f)) {
                    sTb->tagRoomAction = 0;
                    Tb_TouchPick(&sTb->tagRoomCur, i);
                }
            }
            if (Tb_TouchIn(x, y, local ? 740.0f : 1392.0f, 928.0f, local ? 1972.0f : 2632.0f, 1040.0f)) {
                sTb->tagRoomAction = 1;
                gPad[0].gamePressed |= PADG_CROSS;
            }
        }
        break;
    case TB_LOBBY:
        if (sTbLv.state == 3) {
            gPad[0].gamePressed |= PADG_CROSS;
        } else if (sTb->lbChat) {
            Tb_TouchKeys(x, y, NAME_ROWS, sTbNameKeys[sTb->lower], sTbNameBtn, 4, 340.0f, 420.0f, 212.0f, 70.0f, 16.0f, -1);
        } else if (sTb->lbPop == LB_POP_MEMBER || sTb->lbPop == LB_POP_LEAVE || sTb->lbPop == LB_POP_CALLOFF) {
            s32 count = Tb_LobbyPopCount();
            for (i = 0; i < count; i++) {
                f32 py = 510.0f + 122.0f * (f32)i;
                if (Tb_TouchIn(x, y, 696.0f, py, 2016.0f, py + 100.0f)) {
                    Tb_TouchPick(&sTb->lbPopCur, i);
                }
            }
        } else if (sTbLv.state == 2) {
            for (i = 0; i < LB_RULES; i++) {
                if (Tb_TouchIn(x, y, 112.0f, 436.0f + 98.0f * (f32)i, 948.0f, 520.0f + 98.0f * (f32)i)) {
                    if (sTbLv.owner && sTbLv.phase == 0) {
                        sTb->lbCol = 1;
                        sTb->lbRight = i;
                        gPad[0].gameRepeat |= (x < Td_X(680.0f) ? PADG_LEFT : PADG_RIGHT);
                    }
                }
            }
            for (i = 0; i < LB_ROWS; i++) {
                if (Tb_TouchIn(x, y, 1052.0f, 436.0f + 72.0f * (f32)i, 1952.0f, 496.0f + 72.0f * (f32)i)) {
                    sTb->lbCol = 0;
                    Tb_TouchPick(&sTb->lbPlace, i);
                }
            }
            for (i = 0; i < 4; i++) {
                if (Tb_LobbyAct(i) != 0 && Tb_TouchIn(x, y, 2024.0f, 572.0f + 122.0f * (f32)i, 2632.0f, 676.0f + 122.0f * (f32)i)) {
                    sTb->lbCol = 1;
                    Tb_TouchPick(&sTb->lbRight, LB_BTN + i);
                }
            }
        }
        break;
    case TB_BLOCK:
        if (Tb_TouchIn(x, y, 996.0f, 804.0f, 1716.0f, 916.0f)) {
            gPad[0].gamePressed |= PADG_CROSS;
        }
        break;
    case TB_QUICK: { /* tap an unselected card to select it, tap the selected card to search; tap region to cycle */
        s32 n = sTb->quickFromTag ? 3 : 2;
        f32 cw = n == 3 ? 453.0f : 680.0f, gap = n == 3 ? 20.0f : 40.0f;

        for (i = 0; i < n; i++) {
            f32 left = 80.0f + (f32)i * (cw + gap);

            if (Tb_TouchIn(x, y, left, 380.0f, left + cw, 860.0f)) {
                s32 want = sTb->quickFromTag ? i + 1 : i;
                sTb->qkCur = 0;
                if (want == sTb->queue) {
                    gPad[0].gamePressed |= PADG_START;
                } else {
                    sTb->queue = want;
                    Snd_PlaySe(1, 0);
                }
            }
        }
        if (!sTb->quickFromTag && Tb_TouchIn(x, y, 1700.0f, 940.0f, 2490.0f, 1020.0f)) {
            sTb->qkCur = 1;
            gPad[0].gameRepeat |= (x < Td_X(2095.0f) ? PADG_LEFT : PADG_RIGHT);
        }
        break;
    }
    case TB_JOIN:
        if (!sTb->tagJoin && Tb_TouchIn(x, y, 1800.0f, 480.0f, 2590.0f, 630.0f)) {
            sTb->keyRow = KEY_ROWS + 1;
            sTb->keyCol = 0;
            gPad[0].gamePressed |= PADG_CROSS;
        } else {
            Tb_TouchKeys(x, y, KEY_ROWS, sTbKeys, sTb->tagJoin ? sTagJoinBtn : sTbJoinBtn, sTb->tagJoin ? 3 : 4, 80.0f, 580.0f, 164.0f, 80.0f, 16.0f, 1);
        }
        break;
    case TB_ADDR:
        Tb_TouchKeys(x, y, ADDR_ROWS, sTbAddrKeys, sTbAddrBtn, 3, 204.0f, 544.0f, 240.0f, 70.0f, 16.0f, -1);
        break;
    case TB_NAME:
        Tb_TouchKeys(x, y, NAME_ROWS, NAME_PAD_KEYS, NAME_PAD_BTNS, NAME_PAD_NB, 340.0f, 420.0f, 212.0f, 70.0f, 16.0f, -1);
        break;
    default:
        break;
    }
}

s32 PortTbo_Run(void) {
    const s32 communityTest = getenv("BT4_RENDER_TEST") && getenv("BT4_TBO_COMMUNITY_INPUT_TEST");
    s32 train;
    static s32 returnTestRuns;
    s32 returnedTest=getenv("BT4_RENDER_TEST")&&getenv("BT4_TAG_RETURN_TEST")&&returnTestRuns++;

    { extern void GsDraw_ScreenScaleFloor(int floor4); GsDraw_ScreenScaleFloor(16); } /* (sharp: at the phone's own pixels, 4x) */
    sTb = Heap_Alloc(sizeof(TboScreen), 0x20, 0, 2);
    memset(sTb, 0, sizeof(TboScreen));
    sTb->tagMoving=-1;
    sTb->hubCur = HUB_CREATE;
    sTb->hubY = Tb_HubRowY(HUB_CREATE);
    Tb_LoadChoices();
    sTb->tagDelay=0;sTb->tagPreset=(sTb->tagLeft==2&&sTb->tagRight==2)?0:(sTb->tagLeft==5&&sTb->tagRight==5)?1:3;
    sTb->tagTeams=6;sTb->tagTeamSize=1; /* (the Local Room's Free for All starts as the classic one: six fighters alone) */
    if(getenv("BT4_RENDER_TEST")&&getenv("BT4_TAG_FFA_TEST")){sTb->tagFreeForAll=1;sTb->tagPreset=2;sTb->tagSetup=1;sTb->tagLeft=sTb->tagRight=3;}
    if (getenv("BT4_TAG_PREVIEW") != NULL) { sTb->hubCur = HUB_TAG; sTb->hubY = Tb_HubRowY(HUB_TAG); }
    if (Port_TagCapacity() > 0) Tb_SetMode(TB_TAG_ROOM);
    else if (sTagHomeEntry) { /* (the main menu's TAG TEAM: its page at once) */
        sTb->tagJoin = 0;
        sTb->tagLocal = sTagHomeEntry != 2;
        sTb->tagSetup = sTb->tagLocal;
        sTb->tagCur = 0;
        Tb_SetMode(TB_TAG);
    }
    sTb->crossplay = Match_CrossPlay(); /* (back from training with a CrossPlay room open: still that mode) */
    Port_NetNameGet();
    if(!getenv("BT4_RENDER_TEST"))Port_OnlineNicknameBegin();
    gPortTboSpar = 0;
    if (Port_LobbyWantsScreen()) { /* in a lobby (joined from Dragon Net Battle, or the screens left meanwhile): its page */
        Port_LobbyView(&sTbLv);
        Tb_LobbyOpen();
    } else if (Port_LobbyInBackground()) { /* back with a room open (from the main menu after training): its search again */
        Port_LobbyBackground(0);
        sTb->host = sTbBgKind;
        sTb->queue = sTbBgQueue;
        Ps_Copy(sTb->code, sTbBgCode, CODE_LEN + 1);
        sTb->waitBack = TB_HUB;
        Tb_SetMode(TB_WAIT);
    }
    Port_EscQuit(0);
    Tb_WinInit();
    if (getenv("BT4_RENDER_TBO") != NULL) {
        const char *which = getenv("BT4_RENDER_TBO");
        if(!strcmp(which,"tag-quick-wait")&&getenv("BT4_RENDER_TEST")){sTb->tagQuick=4;Tb_SetMode(TB_TAG_ROOM);}
        else if (!strncmp(which,"ranked",6) && getenv("BT4_RENDER_TEST")) {
            sTb->rankedCur=0;
            sTb->rankedPage=!strcmp(which,"ranked-top")?1:!strcmp(which,"ranked-rules")?2:0;
            Tb_SetMode(TB_RANKED);
        }
        else if (which[0] == 't') Tb_SetMode(TB_TAG);
        else if (which[0] == 'c' && getenv("BT4_RENDER_TEST")) Tb_SetMode(TB_CREATE);
        else if (which[0] == 'j' && getenv("BT4_RENDER_TEST")) {sTb->tagJoin=1;Tb_SetMode(TB_JOIN);}
        else if (which[0] == 'p' && getenv("BT4_RENDER_TEST")) Tb_SetMode(TB_PROFILE);
        else if (which[0] == 'n' && getenv("BT4_RENDER_TEST")) Tb_SetMode(TB_NAME);
        else if (which[0] == 'q' && getenv("BT4_RENDER_TEST")) Tb_SetMode(TB_QUICK);
        else if (which[0] == 'h') { sTb->hubCur = HUB_TAG; sTb->hubY = Tb_HubRowY(HUB_TAG); }
        else { sTb->host = 1; Tb_SetMode(TB_WAIT); }
    }
    if(getenv("BT4_RENDER_TEST")&&getenv("BT4_UI_TEST_CODE")&&sTb->mode==TB_JOIN) {
        if(getenv("BT4_UI_TEST_JOIN_NORMAL"))sTb->tagJoin=0;
        const char *code=getenv("BT4_UI_TEST_CODE");s32 i;
        for(i=0;code[i]&&i<CODE_LEN;++i)sTb->code[i]=code[i];
        sTb->code[i]=0;sTb->codeLen=i;
    }
    if (!returnedTest && getenv("BT4_TAG_CREATE_TEST") && !getenv("BT4_TAG_VIDEO_TEST")) {
        sTb->tagCPU=1; sTb->tagCur=6;sTb->tagSetup=1;
        sTb->tagSize=getenv("BT4_TAG_TEST_SIZE")?atoi(getenv("BT4_TAG_TEST_SIZE")):5;
        sTb->tagLeft=getenv("BT4_TAG_TEST_LEFT")?atoi(getenv("BT4_TAG_TEST_LEFT")):sTb->tagSize;
        sTb->tagRight=getenv("BT4_TAG_TEST_RIGHT")?atoi(getenv("BT4_TAG_TEST_RIGHT")):sTb->tagSize;
        sTb->tagDifficulty=getenv("BT4_TAG_TEST_DIFFICULTY")?atoi(getenv("BT4_TAG_TEST_DIFFICULTY")):2;
        Tb_SetMode(TB_TAG);
    }
    if (getenv("BT4_TAG_DRAFT_TEST") != NULL && !getenv("BT4_TAG_CREATE_TEST") && !getenv("BT4_TAG_VIDEO_TEST") && !getenv("BT4_TAG_JOIN_UI_TEST")) {
        Port_TagCPUOptions(getenv("BT4_TAG_CPU_TEST") != NULL, getenv("BT4_TAG_TEST_DIFFICULTY")?atoi(getenv("BT4_TAG_TEST_DIFFICULTY")):2);
        if (Port_TagConnect(getenv("BT4_TAG_SERVER"))) {
            const char *size = getenv("BT4_TAG_TEST_SIZE");
            const char *join = getenv("BT4_TAG_DRAFT_JOIN");
            Port_TagCPUOptions(getenv("BT4_TAG_CPU_TEST") != NULL, getenv("BT4_TAG_TEST_DIFFICULTY")?atoi(getenv("BT4_TAG_TEST_DIFFICULTY")):2);
            if (join) Port_TagJoin(join, Port_NetNameGet(), 0x123456789ABCDEF0ULL);
            else Port_TagOpen(size ? atoi(size) : 2, 4, 2, Port_NetNameGet(), 0x123456789ABCDEF0ULL);
            Tb_SetMode(TB_TAG_ROOM);
        }
    }
    if(getenv("BT4_RENDER_TEST")&&getenv("BT4_TAG_VIDEO_TEST")){
        sTb->hubCur=HUB_TAG;sTb->hubY=Tb_HubRowY(HUB_TAG);sTb->tagLeft=sTb->tagRight=2;sTb->tagCPU=1;sTb->tagDifficulty=3;sTb->tagCur=6;
        if(getenv("BT4_TAG_LONG_VIDEO")){sTb->tagLeft=getenv("BT4_TAG_TEST_LEFT")?atoi(getenv("BT4_TAG_TEST_LEFT")):5;sTb->tagRight=getenv("BT4_TAG_TEST_RIGHT")?atoi(getenv("BT4_TAG_TEST_RIGHT")):5;sTb->tagAttacks=1;}
    }
    /* Render test of a Local Room's Free for All in teams: BT4_TAG_SQUADS_TEST=<teams>, BT4_TAG_SQUAD_SIZE_TEST=<size>
       (5 and 2: five teams of two; 6 and 1: the classic one). (Numbers only: the strings go straight to atoi.) */
    if(getenv("BT4_RENDER_TEST")&&getenv("BT4_TAG_SQUADS_TEST")){
        sTb->tagLocal=sTb->tagFreeForAll=1;sTb->tagPreset=2;sTb->tagLeft=sTb->tagRight=3;
        sTb->tagTeams=atoi(getenv("BT4_TAG_SQUADS_TEST"));
        sTb->tagTeamSize=getenv("BT4_TAG_SQUAD_SIZE_TEST")?atoi(getenv("BT4_TAG_SQUAD_SIZE_TEST")):1;
    }
    if(!returnedTest&&getenv("BT4_RENDER_TEST")&&getenv("BT4_TAG_JOIN_UI_TEST")){sTb->tagJoin=1;sTb->tagSetup=1;sTb->tagCur=7;Tb_SetMode(TB_TAG);}
    if(getenv("BT4_RENDER_TEST")&&getenv("BT4_TOURNAMENT_PREVIEW")){
        extern void Port_LobbyReviewFixture(int);
        Port_LobbyReviewFixture(6);Port_LobbyView(&sTbLv);Tb_BracketOpen();
        if(getenv("BT4_TOURNAMENT_SELFTEST"))exit(0);
    }
    if(getenv("BT4_RENDER_TEST")&&getenv("BT4_TAG_QUICK_TEST")){
        sTb->tagCur=0;sTb->tagSetup=0;Tb_SetMode(TB_TAG);
    }
    ColorFade_StartIn(0, 0, 0, 0x14);
    while (1) {
        s32 live;

        Job_Run();
        Gfx_BeginFrame();
        Pad_Update();
        if (Port_EscTake() && !sTb->typing) {
            gPad[0].gamePressed |= PADG_TRIANGLE;
        }
        Snd_Update();
        ColorFade_Update();
        if(!getenv("BT4_RENDER_TEST"))Port_OnlinePresence(1);
        live = !sTb->leaving && ColorFade_IsInDone();
        if (communityTest && live && sTb->mode == TB_HUB && sTb->frames == 45)
            gPad[0].gamePressed |= PADG_SQUARE;
        if(live&&getenv("BT4_RENDER_TEST")&&getenv("BT4_TBO_TOP_INPUT_TEST")&&sTb->mode==TB_RANKED){
            if(sTb->frames==45)gPad[0].gameRepeat|=PADG_DOWN;
            if(sTb->frames==50)gPad[0].gamePressed|=PADG_CROSS;
            if(sTb->frames==100){
                fprintf(stderr,"ranked top input: page=%d\n",sTb->rankedPage);
                exit(sTb->rankedPage!=1);
            }
        }
        if(!getenv("BT4_RENDER_TEST")){
            if(sTb->mode==TB_HUB||sTb->mode==TB_NAME||sTb->mode==TB_PROFILE||sTb->mode==TB_RANKED)Tb_NicknameUpdate(live);
            if(sTb->mode==TB_HUB||sTb->mode==TB_RANKED)Port_RankedRefresh(sTb->mode==TB_RANKED&&!sTb->rankedPage);
        }
        if(getenv("BT4_RENDER_TEST")&&getenv("BT4_TBO_TEXT_CAPTURE")&&sTb->frames==90){
            extern void Port_TagUiCapture(int);Port_TagUiCapture(1);
            fprintf(stderr,"tag typography preview: page=%d menu-ready=1\n",sTb->mode);
        }
        if (getenv("BT4_TAG_CREATE_TEST") && sTb->mode==TB_TAG && live) {
            gPad[0].gamePressed |= PADG_CROSS;
        }
        if(getenv("BT4_RENDER_TEST")&&getenv("BT4_TAG_CHAT_PREVIEW")&&sTb->mode==TB_TAG_ROOM&&live&&!sTb->tagChatTyping)
            gPad[0].gamePressed=PADG_CIRCLE;
        if(getenv("BT4_RENDER_TEST")&&getenv("BT4_TAG_LOBBY_PREVIEW")&&sTb->mode==TB_TAG_ROOM&&live&&Port_TagPhase()==1){
            static s32 previewTick;
            if(++previewTick==60){extern void Port_TagCapture(void);Port_TagCapture();
                fprintf(stderr,"tag text preview: room=1 chat=%d slots=%d\n",sTb->tagChatTyping,Port_TagSlots());}
        }
        if(getenv("BT4_RENDER_TEST")&&getenv("BT4_TAG_VIDEO_TEST")&&live){
            static s32 videoMode=-1,videoTick;
            if(videoMode!=sTb->mode){videoMode=sTb->mode;videoTick=0;fprintf(stderr,"tag video: online menu page=%d\n",videoMode);}
            ++videoTick;
            if(sTb->mode==TB_HUB&&videoTick==100)gPad[0].gamePressed=PADG_CROSS;
            if(sTb->mode==TB_TAG&&videoTick>=60&&videoTick%18==0){
                if(sTb->tagCur!=6)gPad[0].gameRepeat=PADG_DOWN;
                else if(videoTick>=216)gPad[0].gamePressed=PADG_CROSS;
            }
            if(sTb->mode==TB_TAG_ROOM&&videoTick==140)gPad[0].gamePressed=PADG_SQUARE;
        }
        if(getenv("BT4_RENDER_TEST")&&getenv("BT4_TAG_JOIN_UI_TEST")&&live){
            if(sTb->mode==TB_TAG)gPad[0].gamePressed=PADG_CROSS;
            else if(sTb->mode==TB_JOIN){const char *code=getenv("BT4_TAG_DRAFT_JOIN");s32 j,k;
                if(sTb->codeLen<6&&getenv("BT4_TAG_JOIN_PASTE_TEST")){
                    static s32 pasted;
                    if(!pasted){sTb->keyRow=KEY_ROWS;sTb->keyCol=3;gPad[0].gamePressed=PADG_CROSS;pasted=1;}
                }else if(sTb->codeLen<6){for(j=0;j<KEY_ROWS;++j)for(k=0;k<KEY_COLS;++k)if(code&&sTbKeys[j][k]==code[sTb->codeLen]){sTb->keyRow=j;sTb->keyCol=k;}
                    gPad[0].gamePressed=PADG_CROSS;
                }else{gPad[0].gamePressed=PADG_START;fprintf(stderr,"tag join fixture: original keypad submitted code %s\n",sTb->code);}
            }
        }
        Ps_PromptsClear();
        Port_LobbyView(&sTbLv);
        if (live) {
            Tb_Touch();
        }
        if (getenv("BT4_RENDER_TBO") == NULL || communityTest || (getenv("BT4_RENDER_TEST")&&getenv("BT4_TBO_TOP_INPUT_TEST"))) switch (sTb->mode) {
        case TB_HUB:
            Tb_HubUpdate(live);
            break;
        case TB_RANKED:
            Tb_RankedUpdate(live);
            break;
        case TB_CROSSPLAY:
            Tb_CrossPlayUpdate(live);
            break;
        case TB_TAG:
            Tb_TagUpdate(live); break;
        case TB_TAG_ROOM:
            Tb_TagRoomUpdate(live); break;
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
        Port_MenuPage(52); /* widescreen menus: the page stretched as before, the message window's text from its left at
                              its true shape (port/src/gs_marker.c) */
        Tb_Speak();
#ifdef __ANDROID__
        Bt4Profile_Pump(); /* (a medal whose answer came after the session ended: shown here, not at the next match's start) */
#endif
        Ps_PageSet();
        Tb_Backdrop();
        /* (not the game's heading window, IconWin: its clouds in the corners; the title is the screens' own, Tb_Title) */
        Ps_SetDisplayFont(1); /* (their titles, menus and windows' headings in the comic capitals; the box's lines as they were) */
        sTbLive = live;
        Tb_Draw();
        Tb_DrawText();
        Ps_SetDisplayFont(0);
        if (!sTdDrew) {
            Ps_PromptsDraw();
        }
        ColorFade_Draw();
        Port_MenuPage(0);
        File_Stub264D90();
        Gfx_EndFrame(1);
        Dma_Flush();
        sTb->frames++;
        if(returnedTest&&sTb->frames==60){extern void Port_TagUiCapture(int);Port_TagUiCapture(9);}
        if(returnedTest&&sTb->frames==65){fprintf(stderr,"tag return verified: online-hub=%d room-phase=%d\n",sTb->mode==TB_HUB,Port_TagPhase());fflush(NULL);exit(sTb->mode==TB_HUB?0:3);}
        sTb->modeT++;
        if (sTb->note > 0) {
            sTb->note--;
        }
        if (sTb->flash > 0) {
            sTb->flash--;
        }
        if (sTb->say > 0) {
            sTb->say--;
        }
        if (sTb->leaving && ColorFade_IsOutDone()) {
            break;
        }
    }
    PortTbo_CommunityBounds(0, 0, 0, 0, 0);
    sceGsSyncPath(0, 0);
    { extern void GsDraw_ScreenScaleFloor(int floor4); GsDraw_ScreenScaleFloor(0); } /* (the player's own resolution again) */
    { extern void Port_TboFilmFreeOnline(void); Port_TboFilmFreeOnline(); }
    Port_EscQuit(1);
    Port_TextMode(0);
    Tb_WinTerm();
    Port_OnlinePresence(0);
    if (sTb->train != 2) Port_TagClose();
    if (!sTb->train && (sTb->mode == TB_WAIT || sTb->mode == TB_SPAR)) {
        Port_LobbyCancel();
    }
    if (!sTb->train) {
        Match_SetCrossPlay(0);
    }
    train = sTb->train;
    if (train == 2) { Heap_Free(sTb); sTb = NULL; Dma_ResetBuffers(); return 2; }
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

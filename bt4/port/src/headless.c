/*
 * Headless harness: stands in for the menu overlay. The game's own main loop is
 *     for (;;) { Overlay_Load(0); Progress_Main(0); Battle_Main(0); }
 * and Progress_Main is the menu's entry point: it returns when a battle has been set up. Here it sets one up
 * without any menu:
 *     BT3_REPLAY=<file>   a replay save file (0x1AC00 bytes: 0x38 header + the replay block)
 *     otherwise           the game's own attract-demo battle (CPU against CPU, one of nine fixed pairings)
 * and the second time it is called (the battle is over) it ends the program.
 */
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include "port_host.h"
#include "plat_stages.h"
#include "plat_songs.h"
#include "port_addr.h"
/* (Dragon Rage's Tag Team mod online, gs/tag_net.h: not in this BT4 build) */
#define TagNet_Enabled() 0
#define TagNet_Room() 0
#include "../../include/battle/emotes.h"
#include "../include/bt4_dios_tube.h"

extern void Battle_ClearWork(void);
extern int BattleReplay_Load(void *buf, int size);
extern void Demo_SetupBattle(void);
extern void TagTeam_Enable(int enabled);
extern void TagTeam_SetupDemo(int human, int team0, int team1);
extern void TagTeam_Configure(int players, int views, int coop);

#define REPLAY_FILE_SIZE 0x1AC00
#define REPLAY_HEADER 0x38
#define REPLAY_BLOCK 0x1ABA8

static int sBattles;
static int sFromMenu;

#if (defined(__x86_64__) || defined(__aarch64__)) && defined(__clang__) /* (the 64-bit builds: game pointers are 4 bytes) */
#undef __ptr32 /* the Windows headers of mingw define these two away */
#undef __uptr
#define GAME_PTR *__ptr32 __uptr
#else
#define GAME_PTR *
#endif


/* Linked with --wrap=Progress_Main: the game's call in Game_Main comes here. BT3_REPLAY or BT3_DEMO: the battle is
   set up without menus (below); otherwise the real menus run (the overlay's Progress_Main, src/menu/menu_a_b.c). */
extern int __real_Progress_Main(int arg);
int gPortMenuMode;
int gPortInMenus; /* 1 while the menus run (Progress_Main), whatever they show: the Android controller's automatic layout */
/* A menu screen that is a 3D scene (the character reference's model viewer) asks, every frame, to be shown as a
   fight is while it runs: the wide projection, 2D kept in proportion. Only between the two lines of Progress_Main
   below that set and clear the menu mode. */
static int sMenuScene3D;
void Port_MenuScene3D(int on) {
    on = on != 0;
    if (on != sMenuScene3D) {
        sMenuScene3D = on;
        gPortMenuMode = !on;
    }
}

volatile int gPortUnlockAll, gPortUnlockDone;
volatile int gPortOpenOnlineRequest, gPortSkipBootOnce;
extern int Port_Setting(const char *name, int def); /* plat_settings.c */
extern void Port_SettingSave(const char *name, int value);
extern void Port_SettingsWrite(void);
extern struct SaveData GAME_PTR gSaveData;
extern void Save_UnlockAll(void *opt);
extern int Port_NetSession(void); /* gs/net.c */
extern int Port_NetWarp(void);
extern void Port_NetArrived(void);
extern struct { int unk0[2]; int loadPack, loadRes, loadSprites; int flags; int mode,prevMode,reserved[5],subMenu,subMenuItem; } GAME_PTR gProgress; /* include/menu/menu_a.h */
static int sNetEntered;
/* The vertical blank at which the session's start-up was over (0: not yet). Part of the game's state like the rest
   of this file's variables, so it goes back with a rollback: it is always what the blanks as they were last run
   say, which gs/net.c's own note of the same moment (sArrived, for the picture) is not. */
static unsigned sNetArrivedAt;
/* Extra stage ids (BT3_STAGE_REPLACE="0x1b=0x24,0x23=0x25"): the menus swap the id in a stage-list slot for a
   map added from outside the disc. Parsed here, in a port file where pointers are the host's; the game code reads
   the result from these globals. (A getenv result cannot be used inside the game code: its 64-bit pointer would
   be truncated to the game's 32-bit ones.) The grid is a fixed 6x6, so the list cannot grow: a slot is reused. */
int gPortStageReplaceCount;
int gPortReplaceOld[16];
int gPortReplaceNew[16];

static void port_stage_replace_init(void) {
    static int done;
    const char *p;
    if (done) {
        return;
    }
    done = 1;
    p = getenv("BT3_STAGE_REPLACE");
    while (p != NULL && *p != '\0' && gPortStageReplaceCount < 16) {
        char *end;
        long old = strtol(p, &end, 0);
        long nw;
        if (end == p) {
            break;
        }
        p = end;
        while (*p == ' ') {
            p++;
        }
        if (*p == '=') {
            p++;
        }
        while (*p == ' ') {
            p++;
        }
        nw = strtol(p, &end, 0);
        if (end == p) {
            break;
        }
        p = end;
        gPortReplaceOld[gPortStageReplaceCount] = (int)old;
        gPortReplaceNew[gPortStageReplaceCount] = (int)nw;
        gPortStageReplaceCount++;
        while (*p == ',' || *p == ' ') {
            p++;
        }
    }
}

extern void Port_NetRules(int *type, int *dp, int *time); /* gs/net.c */

int __wrap_Progress_Main(int arg) {
    if(getenv("BT4_RENDER_TEST")&&getenv("BT4_VOICE_SELFTEST")){extern int PortVoice_TestRun(void);exit(PortVoice_TestRun());}
    const char *path;
    PortStages_Init();
    PortSongs_Init();
    {
        extern void Port_VerifyStart(void); /* plat_verify.c: is the data the original disc's (in the background) */
        Port_VerifyStart();
    }
    port_stage_replace_init();
    if(TagNet_Enabled()) {
        extern void Port_TagOnlineSetup(void);
        extern void File_LoadPartitionNw(int),TagSession_Leave(void),TagLobby_LeavePractice(void),BattleResult_Clear(void);
        extern int File_WaitPartition(int);
        File_LoadPartitionNw(2);File_WaitPartition(2);
        gPortMenuMode=1;
        {int result=TagNet_Room();
         if(result==1){gPortMenuMode=0;Port_TagOnlineSetup();sFromMenu=1;sBattles++;return 0;}
         if(!result && getenv("BT3_TAG_AUTO_READY"))exit(0);}

        /* The connected host returns to the normal mode menu, not the
           previous battle's character select or tournament bracket. */
        TagSession_Leave();TagLobby_LeavePractice();BattleResult_Clear();
        {extern void TagMenu_Request(int);TagMenu_Request(1);}
        gProgress->flags&=~0x40;gProgress->mode=4;
        gPortMenuMode=0;
    }
    /* Explicit native experiment; never silently enable it in upstream netplay. */
    path = getenv("BT3_REPLAY");
    if(path!=NULL || getenv("BT3_DEMO")!=NULL)
        TagTeam_Enable(getenv("BT3_TAG_TEAM") != NULL && !Port_NetSession());

    if (path == NULL && getenv("BT3_DEMO") == NULL) {
        {
            int r;
            /* Local regression hook: open a real menu through the normal boot path. */
            if (!Port_NetSession() && gProgress != NULL && gSaveData != NULL && getenv("BT4_TEST_MODE") != NULL) {
                static int testEntered;
                if (!testEntered) {
                    gProgress->mode = atoi(getenv("BT4_TEST_MODE"));
                    if(getenv("BT4_RENDER_TEST") && getenv("BT4_TEST_SUBMENU")) {
                        Save_UnlockAll(gSaveData);
                        gProgress->subMenu=atoi(getenv("BT4_TEST_SUBMENU"));
                        gProgress->subMenuItem=0;
                    }
                    if (!getenv("BT4_TAG_VIDEO_TEST") && (getenv("BT4_RENDER_TBO") != NULL || getenv("BT4_TAG_DRAFT_TEST") != NULL || getenv("BT4_TAG_PREVIEW") != NULL)) {
                        extern int gPortScreen;
                        gProgress->mode=80;gPortScreen=1;
                    }
                    testEntered = 1;
                    fprintf(stderr, "bt4: test menu mode %d\n", gProgress->mode);
                }
            }
            /* An online session (gs/net.c) goes straight to the versus mode's character select, with the game's
               default save and everything in it unlocked: the same on both sides. (The overlay's first-run part, the
               logos and the memory card check, still runs first; without picture: Port_NetWarp.) */
            if (Port_NetSession() && !sNetEntered && gProgress != NULL && gSaveData != NULL) {
                sNetEntered = 1;
                /* Mode 39 is the versus mode's character select. The versus menu in front of it (mode 38) only
                   leaves three choices behind, in this same record (DuelProgress, include/menu/menu_g.h): who
                   plays (+0x620: 1 = 1P vs 2P), the battle type (+0x624: 0 = single) and the DP limit (+0x630).
                   They are set here, so the session opens on the character select itself. Going back from it
                   leads to the versus menu, where the host can change the battle type; back from there ends the
                   session. (After a battle the game itself returns to mode 39.) */
                /* Since 0.1.15 the host chooses the battle type, the DP limit and the time limit in the lobby window
                   (gs/net.c: Port_NetRules, the same on both sides). The versus menu is not shown at all: a team
                   or DP battle opens on the team select (mode 40), and going back from either select ends the
                   session (Duel_Main). The time limit is rule 0 of the battle settings in the save (+0xC34). */
                {
                    int type, dp, time;
                    Port_NetRules(&type, &dp, &time);
                    gProgress->mode = type != 0 ? 40 : 39;
                    *(int *)((char *)gProgress + 0x620) = 1;
                    *(int *)((char *)gProgress + 0x624) = type;
                    *(int *)((char *)gProgress + 0x630) = dp;
                    Save_UnlockAll(gSaveData);
                    *(int *)((char *)gSaveData + 0xC34) = time;
                    {
                        /* the match's seed, the host's draw (gs/net.c): the same on both copies, at the same point */
                        /* Both of the game's generators, the way Rand_Init (src/sys/rand.c) seeds them at start-up:
                           the C library's, then the twister from four of its numbers. "Random" at the character
                           select, the random stage and song draw from the twister (Rand_Range). */
                        extern unsigned Port_NetSeed(void);
                        extern void Port_Srand(unsigned seed);
                        extern int Port_Rand(void);
                        extern void Rand_SeedByArray(unsigned *key, int keyLen);
                        if (Port_NetSeed() != 0) {
                            unsigned key[4];
                            int k;
                            Port_Srand(Port_NetSeed());
                            for (k = 0; k < 4; k++) {
                                key[k] = (unsigned)Port_Rand();
                            }
                            Rand_SeedByArray(key, 4);
                        }
                    }
                    fprintf(stderr, "bt3: net: rules: %s%s, time limit %s\n", type == 0 ? "single battle" : type == 1 ? "team battle" : "DP battle",
                            type == 2 ? (dp == 0 ? " (10)" : dp == 1 ? " (15)" : " (20)") : "",
                            time == 0 ? "60" : time == 1 ? "90" : time == 2 ? "180" : time == 3 ? "240" : "none");
                }
            }
            {   /* BT3_MENU_MODE=<n> (testing): the menus start at progress mode n instead of the title (src/menu/menu_a_b.c:
                   6 Dragon History, 13 Ultimate Battle, 33 World Tournament, 38 the versus menu, 44 Training, 48 Evolution Z,
                   53 the disc fusion, 60 Character Reference, 62 Options, 70 Shenron): its screens, seen without the way
                   there being pressed */
                static int modeEntered;

                if (!modeEntered && getenv("BT3_MENU_MODE") != NULL && !Port_NetSession() && gProgress != NULL && gSaveData != NULL) {
                    modeEntered = 1;
                    gProgress->mode = atoi(getenv("BT3_MENU_MODE"));
                }
            }
            {   /* BT3_TBO=1 (Launcher "Jogar Online" direct boot): skip logos/intro/Press Start and enter
                   Tenkaichi Budokai Online directly. Consumed one-shot so pressing Back returns cleanly to Main Menu. */
                static int sTboBootConsumed;
                extern int gPortScreen; /* src/menu/port_screen.c */

                if (!sTboBootConsumed && getenv("BT3_TBO") != NULL && !Port_NetSession() && gProgress != NULL && gSaveData != NULL) {
                    sTboBootConsumed = 1;
                    gPortSkipBootOnce = 1;
                    unsetenv("BT3_TBO");
                    gPortScreen = 1; /* PORT_SCREEN_TBO */
                    gProgress->mode = 80; /* MPROG_MODE_PORT_SCREEN */
                }
            }
            gPortMenuMode = 1; /* the renderer treats all 2D as one centred 4:3 page while the menus run */
            gPortInMenus = 1;
            r = __real_Progress_Main(arg);
            gPortInMenus = 0;
            gPortMenuMode = 0;
            sFromMenu = 1; /* a battle set up by the real menus follows: the traces apply to it too */
            return r;
        }
    }
    if (sBattles++ > 0 && !(getenv("BT4_RENDER_TEST") && getenv("BT4_MEMORY_BATTLES") && sBattles<=atoi(getenv("BT4_MEMORY_BATTLES")))) {
        printf("bt3: battle finished\n");
#ifdef __ANDROID__
        /* (not exit(): its destructors ran while the system's audio thread still used a lock they took down, and
           Android aborted the app, "pthread_mutex_lock called on a destroyed mutex": every test fight's end on a
           Xiaomi phone, 2026-11-02. As the window's own quit in gs_gpu.c: the log is flushed, nothing else to write.) */
        {
            extern void _exit(int) __attribute__((noreturn)); /* (unistd.h: not included here) */
            fflush(NULL);
            _exit(0);
        }
#else
        exit(0);
#endif
    }
    /* The regular first-run menu opens the streamed-audio archive. A direct
     * match skips that menu, but still needs its music and every fighter's
     * spoken lines; loading the sample banks alone is not enough. */
    {
        extern void File_LoadPartitionNw(int);
        extern int File_WaitPartition(int);
        File_LoadPartitionNw(2);
        File_WaitPartition(2);
    }
    if (getenv("BT4_RENDER_TEST") && getenv("BT4_DIOS_TUBE_VIEWER_TEST")) {
        static Bt4DiosReplay replay;
        extern int Bt4_DiosTubePrepareReplay(const Bt4DiosReplay *);
        replay.stage=4;replay.fighters[0][0]=3;replay.fighters[1][0]=31;
        replay.frames=240;replay.trackFrames[0]=240;replay.trackFrames[1]=240;replay.time=4;
        for(int side=0;side<2;++side)
            memset(replay.inputs+side*replay.frames*6,0x7f,replay.frames*2);
        if(!Bt4_DiosTubePrepareReplay(&replay)){
            fprintf(stderr,"Dios Tube test: replay rejected\n");
            exit(2);
        }
        fprintf(stderr,"Dios Tube test: replay prepared (stage 4, fighters 3/31)\n");
    } else if (path != NULL) {
        static uint8_t buf[REPLAY_FILE_SIZE] __attribute__((aligned(16)));
        FILE *fp = fopen(path, "rb");

        if (fp == NULL || fread(buf, 1, sizeof(buf), fp) != sizeof(buf)) {
            fprintf(stderr, "bt3: cannot read replay %s (0x%X bytes expected)\n", path, REPLAY_FILE_SIZE);
            exit(2);
        }
        fclose(fp);
        Battle_ClearWork();
        if (!BattleReplay_Load(buf + REPLAY_HEADER, REPLAY_BLOCK)) {
            fprintf(stderr, "bt3: %s is not a replay this version accepts\n", path);
            exit(2);
        }
        printf("bt3: replay %s\n", path);
    } else {
        Demo_SetupBattle();
        if(getenv("BT4_STORY_BATTLE_TEST")) {
            extern void BattleSetup_Clear(void);
            extern void BattleSetup_SetScript(int script);
            BattleSetup_Clear();BattleSetup_SetScript(atoi(getenv("BT4_STORY_BATTLE_TEST")));
        }
        if (getenv("BT4_TEST_TECH") != NULL || getenv("BT4_HUD_TEST") != NULL) {
            extern unsigned char GAME_PTR Battle_GetSetup(void);
            unsigned char GAME_PTR setup = Battle_GetSetup();
            *(int GAME_PTR)(setup + 8) = 0;
            *(int GAME_PTR)(setup + 0xC0 + 0x208) = 0;
            *(int GAME_PTR)(setup + 0xC0 + 0x270 + 0x208) = 0;
        }
        printf("bt3: attract-demo battle\n");
        if(getenv("BT4_RENDER_TEST")&&getenv("BT4_NATIVE_DUEL_TEST")) {
            extern unsigned char GAME_PTR Battle_GetSetup(void);
            *(int GAME_PTR)(Battle_GetSetup()+8)=0;
        }
        if(getenv("BT4_RENDER_TEST")&&getenv("BT4_HUD_TEAM_TEST")) {
            extern void BattleSetup_SetRule(int,int,int,int,int,int,int);
            extern void BattleSetup_SetSide(int,int,int,int,int,int,int,void GAME_PTR);
            extern void BattleSetup_SetMember(int,int,int,int,int,int,float,void GAME_PTR);
            extern void BattleSetup_Finish(void);
            int side,member;
            BattleSetup_SetRule(0,0,54,0,7,0,0);
            for(side=0;side<2;++side) {
                BattleSetup_SetSide(side,side?2:0,side? -1:0,5,0,0,0,NULL);
                for(member=0;member<5;++member)
                    BattleSetup_SetMember(side,member,(side*5+member)*2,0,0,1,100.0f,NULL);
            }
            BattleSetup_Finish();
        }
        /* BT3_CHARA=<id> (and BT3_COSTUME=<n>, BT3_VARIANT=1 for the damaged model): side 0's fighter of the demo
           battle, for looking at one character's model without going through the menus */
        extern struct { int chara, costume, variant; } GAME_PTR BattleSide_GetMember(int side, int index);
        if (getenv("BT4_RENDER_TEST") && getenv("BT4_ZW_TEST_FUSION")) {
            extern void BattleSetup_SetSide(int,int,int,int,int,int,int,void GAME_PTR);
            extern void BattleSetup_SetMember(int,int,int,int,int,int,float,void GAME_PTR);
            const char *partner = getenv("BT4_ZW_TEST_PARTNER");
            if (!partner) exit(4);
            BattleSetup_SetSide(0,0,0,2,1,1,0,NULL);
            BattleSetup_SetMember(0,1,atoi(partner),0,0,1,100.0f,NULL);
        }
        if (getenv("BT3_CHARA") != NULL) {
            BattleSide_GetMember(0, 0)->chara = atoi(getenv("BT3_CHARA"));
            BattleSide_GetMember(0, 0)->costume = getenv("BT3_COSTUME") != NULL ? atoi(getenv("BT3_COSTUME")) : 0;
            BattleSide_GetMember(0, 0)->variant = getenv("BT3_VARIANT") != NULL;
            if (getenv("BT4_RENDER_TEST") && BattleSide_GetMember(0, 0)->chara == -1 && BattleSide_GetMember(0, 0)->costume >= 8) {
                extern int Port_SkinChara(int skin), Port_SkinIsWarrior(int skin);
                int skin = (BattleSide_GetMember(0, 0)->costume - 8) / 4;
                if (!Port_SkinIsWarrior(skin)) exit(4);
                BattleSide_GetMember(0, 0)->chara = Port_SkinChara(skin);
            }
            /* Rebuild startForm too: the loader reads that snapshot, not members[]. */
            { extern void BattleSetup_Finish(void); BattleSetup_Finish(); }
            printf("bt3: side 0 is character %d, costume %d\n", BattleSide_GetMember(0, 0)->chara, BattleSide_GetMember(0, 0)->costume);
        }
        if(getenv("BT4_RENDER_TEST")&&getenv("BT4_TEST_OPP_CHARA")){
            extern void BattleSetup_Finish(void);
            extern int Port_SkinChara(int skin), Port_SkinIsWarrior(int skin);
            const char *opponentCostume = getenv("BT4_TEST_OPP_COSTUME");
            int costume = opponentCostume ? atoi(opponentCostume) : 0;
            int chara = atoi(getenv("BT4_TEST_OPP_CHARA"));
            if (chara == -1 && costume >= 8) {
                const int skin = (costume - 8) / 4;
                if (!Port_SkinIsWarrior(skin)) exit(4);
                chara = Port_SkinChara(skin);
            }
            BattleSide_GetMember(1, 0)->chara = chara;
            BattleSide_GetMember(1, 0)->costume = costume;
            BattleSide_GetMember(1, 0)->variant = 0;
            BattleSetup_Finish();
        }
        if(getenv("BT4_RENDER_TEST")&&getenv("BT4_TRAINING_MAP_TEST")){
            extern unsigned char GAME_PTR Battle_GetSetup(void);
            extern void BattleSetup_SetRule(int,int,int,int,int,int,int),BattleSetup_Finish(void);
            unsigned char GAME_PTR setup=Battle_GetSetup();int stage=atoi(getenv("BT4_TRAINING_MAP_TEST"));
            /* The real training rule and inert opponent, not the demo sequence.
             * This opt-in fixture does not run in ordinary player sessions. */
            BattleSetup_SetRule(0,6,54,0,7,stage,0);
            *(int GAME_PTR)(setup+0xC0+0x208)=0;
            *(int GAME_PTR)(setup+0xC0+0x270+0x208)=2;
            *(int GAME_PTR)(setup+0xC0+0x270+0x10)=-1;
            BattleSetup_Finish();
            {extern int Battle_GetMode(void);
             fprintf(stderr,"training map fixture: mode=%d stage=%d opponent-level=-1\n",Battle_GetMode(),stage);}
        }
    }
    fflush(stdout);
    return 0;
}

/* Overlay_Load reads the menu overlay to its PS2 address: there is nothing to read on PC (size 0). */
int sceOpen(char *name, int flags) { (void)name; (void)flags; return 3; }
int sceLseek(int fd, int offset, int whence) { (void)fd; (void)offset; (void)whence; return 0; }
int sceRead(int fd, void *buf, int size) { (void)fd; (void)buf; return size; }
int sceClose(int fd) { (void)fd; return 0; }

/*
 * BT3_TRACE=<n>: every n vertical blanks, print the state of the fight (sequence state, battle clock words, health
 * and position of the two fighters). Read-only; called from the vertical blank (plat_stub.c).
 */
/* A pointer variable of the game: 4 bytes wide in the 64-bit build too (port/tools/ptr32.py does this for the game's
   own files; a declaration written in a port file has to say it itself). */
extern struct { int state; } GAME_PTR gBtlSeq;
extern int *BtlSeq_GetClock(void);
extern int BtlCharApi_GetHp(int objId);
extern void BtlCharApi_GetPos(int objId, float *out);



/* For the lobby's tests (gs/net_lobby.c, BT3_LOBBY_DO "waitseq"): the battle sequence's state, -1 outside a battle. */
int Port_BattleSeqState(void) {
    return gBtlSeq != NULL ? gBtlSeq->state : -1;
}

/* For the lobby's tournaments (gs/net_lobby.c, result_watch): the battle sequence's state (-1 outside a battle) and,
   once the fight is decided (states 4 to 6), the result's winner bits (include/battle/battle.h, BTL_RESULT_*: 1 side
   0 won, 2 side 1 won, 4 a draw, 8 left without a finish); 0 before. Read only. */
int Port_BattleOutcome(int *winner) {
    extern struct { int winner, reason; } GAME_PTR Battle_GetResult(void);
    *winner = 0;
    if (gBtlSeq == NULL) {
        return -1;
    }
    if (gBtlSeq->state >= 4 && gBtlSeq->state <= 6) {
        *winner = Battle_GetResult()->winner;
    }
    return gBtlSeq->state;
}

/* The characters of side `side`'s team in the battle being fought (Battle_GetSetup()->sides[side].members[i].chara,
   include/battle/battle.h: sides at 0xC0, 0x270 bytes each, the team's size first, then members of 0x64 bytes): their
   number (0 outside a battle). For the online profile's most used character (gs/bt4_profile.c). Read only. */
int Port_BattleTeam(int side, int out[5]) {
    extern unsigned char GAME_PTR Battle_GetSetup(void);
    unsigned char GAME_PTR s;
    int n, i;

    if (gBtlSeq == NULL || side < 0 || side > 1 || (s = Battle_GetSetup()) == NULL) {
        return 0;
    }
    s += 0xC0 + side * 0x270;
    n = *(int GAME_PTR)s;
    n = n < 0 ? 0 : n > 5 ? 5 : n;
    for (i = 0; i < n; i++) {
        out[i] = *(int GAME_PTR)(s + 4 + i * 0x64);
    }
    return n;
}

int Port_BattleRoster(int side,int *ids,int capacity) {
    extern int BattleSide_GetMemberCount(int side);
    extern int BattleSide_GetMemberChara(int side,int index);
    int i,n;if(!gBtlSeq||side<0||side>1||!ids)return 0;
    n=BattleSide_GetMemberCount(side);if(n<1||n>capacity)return 0;
    for(i=0;i<n;++i)ids[i]=BattleSide_GetMemberChara(side,i);
    return n;
}

/* Main-menu item 4, Dragon Net Battle, was confirmed (src/menu/menu_a.c): the settings code opens the online
   screen when it sees the request (port/src/gs/ui.cpp). Without a window nothing does. */
volatile int gPortNetMenuRequest;
void Port_NetMenuOpen(void) {
    gPortNetMenuRequest = 1;
}
/* BT3_SPEC_LINE=0 (testing): a spectator's line over the match is not drawn (src/menu/port_tbo.c). It is drawn with
   the game's own lists, so a spectator's whole state differs from its host's by what it draws; without it (and with
   its pause menu shut) the two are the same, blank for blank, as the spectator tests compare them. */
int Port_SpecLineShown(void) {
    PORT_HOST static int shown = -1; /* (not the game's state) */
    if (shown < 0) {
        shown = getenv("BT3_SPEC_LINE") == NULL || atoi(getenv("BT3_SPEC_LINE")) != 0;
    }
    return shown;
}

/* (asked here and not in the game's file: there a pointer is 4 bytes wide in the 64-bit build, and getenv's is not)
   Dragon Net Battle is listed only when the player asks for it: F1 > Online > Advanced, "List Dragon Net Battle in the
   main menu" (setting net_dnb_menu, off by default; Tenkaichi Budokai Online's screens do everything it does).
   BT3_MENU_ITEM4=0 / 1 (testing) hides or lists it whatever the setting says. */
int Port_NetMenuListed(void) {
    extern int Port_Setting(const char *name, int def);
    const char *e = getenv("BT3_MENU_ITEM4");
    if (e != NULL) {
        return atoi(e) != 0;
    }
#ifdef __ANDROID__
    return Port_Setting("net_dnb_menu", 1) != 0; /* (Android: Dragon Net Battle is the way in, to the online screens: menu_a.c) */
#else
    return Port_Setting("net_dnb_menu", 0) != 0;
#endif
}

/* "Unlock everything" on the Cheats tab of the settings window (port/src/gs/ui.cpp): the game's own leftover debug
   function Save_UnlockAll (0x266088, no caller in the game): every character, stage, music track and item, the
   unlock flags, and the largest amount of Zenni. It changes the save in memory (the records list is emptied too);
   the game writes it to the card the next time it saves. The window only sets the request; it is carried out
   here, on the game's side, at a vertical blank. */


/* For gs/net.c's check that the two copies of an online match still compute the same game: 1v1 keeps its original
   two-fighter digest. Tag Team online uses a separate branch that hashes every active actor, since its roster can
   contain ten fighters. */
unsigned long long Port_NetDigest(void) {
    if(TagNet_Enabled()) {extern unsigned long long TagOnline_Digest(void);return TagOnline_Digest();}
    struct { unsigned arrived; int mode, first, battle, seq, clock, hp[2]; unsigned pos[2][3]; } d;
    float q[4] __attribute__((aligned(16)));
    unsigned long long h = 0xCBF29CE484222325ull;
    const unsigned char *b = (const unsigned char *)&d;
    unsigned i;
    int k;

    /* Tag Team's lockstep roster can contain up to ten actors. Keep its
       synchronization identity separate from the two-fighter 1v1 digest. */
    {
        extern int TagBattle_Network(void), TagBattle_Count(void), TagBattle_Team(int), TagBattle_Target(int);
        if (TagBattle_Network() && gBtlSeq != NULL && gBtlSeq->state >= 2) {
            struct TagActorDigest {
                int hp, ki, chara, costume, action, target, team;
                int pos[3];
            };
            struct TagDigest {
                int mode, first, seq, clock, count;
                struct TagActorDigest actors[10];
            } tag;
            extern unsigned char GAME_PTR BtlChar_Get(int);
            extern int BtlSide_GetKi(int), BtlCharApi_GetChara(int), BtlCharApi_GetCostume(int);
            extern int BtlAct_GetCurrent(void *);
            int count = TagBattle_Count();
            int actor, axis;

            memset(&tag, 0, sizeof(tag));
            tag.mode = gProgress != NULL ? gProgress->mode : 0;
            tag.first = gProgress != NULL && (gProgress->flags & 0x40) != 0;
            tag.seq = gBtlSeq->state;
            tag.clock = BtlSeq_GetClock()[0];
            if (count < 0) count = 0;
            if (count > 10) count = 10;
            tag.count = count;
            for (actor = 0; actor < count; ++actor) {
                float pos[4] __attribute__((aligned(16)));
                struct TagActorDigest *d = &tag.actors[actor];
                d->hp = BtlCharApi_GetHp(actor);
                d->ki = BtlSide_GetKi(actor);
                d->chara = BtlCharApi_GetChara(actor);
                d->costume = BtlCharApi_GetCostume(actor);
                d->action = BtlAct_GetCurrent(BtlChar_Get(actor));
                d->target = TagBattle_Target(actor);
                d->team = TagBattle_Team(actor);
                BtlCharApi_GetPos(actor, pos);
                for (axis = 0; axis < 3; ++axis) {
                    float scaled = pos[axis] * 16.0f;
                    d->pos[axis] = (int)(scaled + (scaled >= 0.0f ? 0.5f : -0.5f));
                }
            }
            b = (const unsigned char *)&tag;
            for (i = 0; i < sizeof(tag); ++i) {
                h = (h ^ b[i]) * 0x100000001B3ull;
            }
            return h;
        }
    }

    memset(&d, 0, sizeof(d));
    d.arrived = sNetArrivedAt;
    if (gProgress != NULL) {
        d.mode = gProgress->mode;
        d.first = (gProgress->flags & 0x40) != 0;
    }
    if ((sBattles != 0 || sFromMenu) && gBtlSeq != NULL && gBtlSeq->state >= 2) {
        d.battle = 1;
        d.seq = gBtlSeq->state;
        d.clock = BtlSeq_GetClock()[0];
        for (k = 0; k < 2; k++) {
            d.hp[k] = BtlCharApi_GetHp(k);
            BtlCharApi_GetPos(k, q);
            memcpy(d.pos[k], q, 12);
        }
    }
    for (i = 0; i < sizeof(d); i++) { /* FNV-1a */
        h = (h ^ b[i]) * 0x100000001B3ull;
    }
    return h;
}

void Port_Trace(unsigned vblanks) {
    if (getenv("BT4_RENDER_TEST") && getenv("BT4_RUINS_GROUND_AUDIT") &&
        gBtlSeq && gBtlSeq->state == 3) {
        extern int Battle_GetStage(void);
        extern int BtlStage_GetStartPlace(int, float *, float *, int);
        extern int BtlStage_ProbeGround(int, float *, float *);
        const int craters = strcmp(getenv("BT4_RUINS_GROUND_AUDIT"), "craters") == 0;
        const int radius = craters ? 250 : strcmp(getenv("BT4_RUINS_GROUND_AUDIT"), "near") == 0 ? 96 : 288;
        const float spacing = craters ? 1.0f : .25f;
        int side, x, z;
        if (Battle_GetStage() != 76) exit(4);
        for (side = 0; side < 2; ++side) {
            float start[4], rot[4];
            int missing = 0, nearMissing = 0, recovered = 0, slopes = 0, slopeMiss = 0, otherPlane = 0;
            BtlStage_GetStartPlace(side, start, rot, 0);
            for (x = -radius; x <= radius; ++x) {
                for (z = -radius; z <= radius; ++z) {
                    float p[4] = {start[0] + x * spacing, start[1] - (craters ? 200.f : 40.f), start[2] + z * spacing, 1.f};
                    float hit[12];
                    BtlStage_ProbeGround(-1, p, hit);
                    if (hit[1] > 1e20f) {
                        ++missing;
                        nearMissing += x * x + z * z <= 96 * 96;
                    } else if (craters && hit[5] < -0.50f && hit[5] > -0.99f) {
                        const float ground = hit[1];
                        ++slopes;
                        p[1] = ground + 3.5f;
                        BtlStage_ProbeGround(-1, p, hit);
                        slopeMiss += hit[1] > 1e20f;
                        otherPlane += hit[1] <= 1e20f && (hit[1] < ground - 0.25f || hit[1] > ground + 0.25f);
                    } else if (x * x + z * z <= 96 * 96) {
                        const float ground = hit[1];
                        p[1] = ground + 2.5f;
                        BtlStage_ProbeGround(-1, p, hit);
                        recovered += hit[1] >= ground - 0.1f && hit[1] <= ground + 0.1f;
                    }
                }
            }
            fprintf(stderr, "Ruins ground: spawn %d, samples without contact %d\n", side, missing);
            if (!craters) fprintf(stderr, "Ruins ground: spawn %d, within 24 units missed %d, shallow contacts recovered %d\n",
                    side, nearMissing, recovered);
            if (craters)
                fprintf(stderr, "Ruins slopes: side %d, %d samples, %d without contact, %d on another plane\n", side, slopes, slopeMiss, otherPlane);
        }
        exit(0);
    }
    if(getenv("BT4_RENDER_TEST")&&getenv("BT4_TEST_CAMERA_GEOMETRY")&&gBtlSeq&&gBtlSeq->state==3&&BtlSeq_GetClock()[0]>=150){
        extern int ChrCam_TagRegression(void);
        int failed=ChrCam_TagRegression();fflush(stdout);exit(failed?3:0);
    }
    if(getenv("BT4_RENDER_TEST")&&getenv("BT4_TEST_CAPTURE_ATTACK")&&gBtlSeq&&gBtlSeq->state==3){
        static unsigned captured;extern void Port_TagCapture(void);
        if(BtlSeq_GetClock()[0]>=140 && vblanks%12==0 && captured<60){Port_TagCapture();++captured;}
    }
    if(getenv("BT4_RENDER_TEST")&&getenv("BT4_TAG_OWNERSHIP_TEST")&&gBtlSeq&&gBtlSeq->state==3){
        extern int TagBattle_Count(void),TagBattle_LocalActor(void),TagBattle_ViewActor(void),TagBattle_CameraActor(int),TagBattle_Pair(int);
        extern unsigned char GAME_PTR BtlChar_Get(int);
        extern unsigned char GAME_PTR BtlObj_Get(int);
        extern int GAME_PTR BtlMember_GetActive(void *);
        extern int BattleSide_GetObjId(int);
        int a,view=TagBattle_ViewActor();
        if(vblanks%30==0){
            extern void BtlCharApi_GetCamPose(int,float *,float *);
            float camera[4],rotation[4];int owner=TagBattle_CameraActor(view);
            float GAME_PTR pos=(float GAME_PTR)(BtlChar_Get(owner)+0x10);
            BtlCharApi_GetCamPose(BattleSide_GetObjId(owner),camera,rotation);
            float dx=camera[0]-pos[0],dy=camera[1]-pos[1],dz=camera[2]-pos[2];
            fprintf(stderr,"tag camera distance: frame=%u view=%d owner=%d distance=%.2f action=%x\n",vblanks,view,owner,sqrtf(dx*dx+dy*dy+dz*dz),*(int GAME_PTR)(BtlChar_Get(owner)+0x948));
        }
        if(vblanks%30==0)for(a=0;a<TagBattle_Count();++a){
            int GAME_PTR member=BtlMember_GetActive(BtlChar_Get(a));
            unsigned char GAME_PTR obj=BtlObj_Get(BattleSide_GetObjId(a));
            fprintf(stderr,"tag ownership: frame=%u local=%d view=%d actor=%d chara=%d hp=%d pair=%d camera=%d model=%d\n",vblanks,TagBattle_LocalActor(),view,a,member[0],BtlCharApi_GetHp(a),TagBattle_Pair(a),TagBattle_CameraActor(view),*(int GAME_PTR)(obj+0xC));
        }
    }
    /* Snapshot positions for audio outside the rollback heap. Lobby voice
     * keeps its normal level. */
    {
        extern int Port_NetActive(void),Port_NetView(void),TagBattle_Active(void),TagBattle_Count(void),TagBattle_ViewActor(void);
        extern int Battle_IsSplitScreen(void);
        extern void PortVoice_World(int,int,int,const float *);
        extern int BattleSide_GetObjId(int);
        extern void BtlCharApi_GetBasePos(int,float *);
        extern void PortAudio_World(int,int,int,int,const float *,const int *);
        extern void PortAudio_Emotes(int,const int *,const float *,const float *,int,int);
        float positions[40]={0};int alive[10]={0};int count=0,mode=0,listener=0,secondListener=-1,a;
        int emoteIds[10];
        float emoteFrames[10];
        const int emotesActive=gBtlSeq&&gBtlSeq->state==3&&BtlEmote_AudioActive();
        extern void PortInput_EmoteWheelSeats(int);
        PortInput_EmoteWheelSeats(emotesActive ? BtlEmote_WheelSeats() : 0);
        if(gBtlSeq&&gBtlSeq->state==3){
            if(TagBattle_Active()){mode=2;count=TagBattle_Count();listener=TagBattle_ViewActor();}
            else if(Port_NetActive()){mode=1;count=2;listener=Port_NetView();}
            else if(emotesActive){count=2;secondListener=Battle_IsSplitScreen()?1:-1;}
#ifdef BT4_TAG_TEAM_EXPANDED
            if(mode==2){
                extern int Port_TagOfflineMode(void),TagBattle_SplitViewActor(int);
                if(Port_TagOfflineMode()==2&&Battle_IsSplitScreen()){
                    listener=TagBattle_SplitViewActor(0);
                    secondListener=TagBattle_SplitViewActor(1);
                }
            }
#endif
            for(a=0;a<count;++a){int object=BattleSide_GetObjId(a);BtlCharApi_GetBasePos(object,positions+a*4);alive[a]=BtlCharApi_GetHp(object)>0;}
        }
        PortVoice_World(mode,listener,mode?count:0,positions);
        PortAudio_World(mode==2,listener,secondListener,count,positions,alive);
        if (!emotesActive) {
            PortAudio_Emotes(0,NULL,NULL,NULL,0,-1);
        } else {
            for (a=0;a<count;++a) {
                float frame;
                int emote=alive[a]?BtlEmote_Pose(BattleSide_GetObjId(a),&frame):0;
                emoteIds[a]=emote;
                emoteFrames[a]=emote?frame:-1.f;
            }
            PortAudio_Emotes(count,emoteIds,emoteFrames,positions,listener,secondListener);
        }
    }
    if ((getenv("BT4_TAG_ACTOR_TEST") != NULL || getenv("BT4_TAG_LOCAL_TEST") != NULL) && gBtlSeq != NULL && gBtlSeq->state >= 2 && vblanks % 120 == 0) {
        extern int TagBattle_Count(void),TagBattle_Team(int),TagBattle_Target(int), BtlAiMgr_GetLevel(int side);
        extern unsigned char GAME_PTR BtlChar_Get(int side);
        int actor;
        if(getenv("BT4_TAG_LONG_VIDEO")){
            extern unsigned char GAME_PTR Battle_GetWork(void);
            extern int BtlChars_IsTimeStopped(void),BtlChange_GetPlayer(void),BtlStage_IsReady(void);
            fprintf(stderr,"tag live: vb=%u flags=%llx stage-ready=%d stop=%d loader-owner=%d clock=%d\n",vblanks,*(unsigned long long GAME_PTR)(Battle_GetWork()+0x19F0),BtlStage_IsReady(),BtlChars_IsTimeStopped(),BtlChange_GetPlayer(),BtlSeq_GetClock()[0]);
        }
        for (actor=0;actor<TagBattle_Count();++actor) {
            float q[4];unsigned char GAME_PTR chr=BtlChar_Get(actor);
            BtlCharApi_GetPos(actor,q);
            fprintf(stderr,"tag actor vb=%u id=%d pos=%.2f,%.2f,%.2f hp=%d action=%x ai=%d level=%d team=%d target=%d\n",vblanks,actor,q[0],q[1],q[2],BtlCharApi_GetHp(actor),*(int GAME_PTR)(chr+0x948),*(int GAME_PTR)(chr+0x1278),BtlAiMgr_GetLevel(actor),TagBattle_Team(actor),TagBattle_Target(actor));
            if(getenv("BT4_TAG_RUSH_SCENE")){
                extern int TagBattle_IsActorLoading(int);
                extern float BtlAnim_GetFrame(void *);
                fprintf(stderr,"tag rush motion: actor=%d freeze=%d loading=%d frame=%.2f\n",actor,*(int GAME_PTR)(chr+0x1320),TagBattle_IsActorLoading(actor),BtlAnim_GetFrame(chr));
            }
        }
    }
    static int every = -1;
    static int testLimit = -1, testTicks;
    static unsigned testClock = ~0u;
    float p[2][4] __attribute__((aligned(16)));
    unsigned u[2][3];
    int *clock;
    int i;

    if (getenv("BT4_RENDER_TEST") && getenv("BT4_ZW_TEST_FUSION") &&
        !Port_NetSession() && gBtlSeq != NULL && gBtlSeq->state == 3) {
        extern unsigned char GAME_PTR BtlChar_Get(int side);
        extern int GAME_PTR BtlMember_GetActive(void *chr);
        extern int GAME_PTR BtlMember_GetActiveGauge(void *chr);
        extern int BtlAct_CanFuse(void *chr, int index, int need, int allowed, int *partner);
        extern int BtlAct_QueueFusion(void *chr, int index, int partner);
        extern int BtlAct_GetQueued(void *chr);
        extern void BtlAct_Request(void *chr, int action);
        extern unsigned char GAME_PTR BtlParam_Block(void *chr);
        extern int Port_FormSkin(uint32_t param, int kind, int index);
        extern int Port_SkinChara(int skin);
        static unsigned began;
        static int target, costume;
        unsigned char GAME_PTR chr = BtlChar_Get(0);
        int GAME_PTR member = BtlMember_GetActive(chr);
        int action = *(int GAME_PTR)(chr + 0x948);
        *(int GAME_PTR)(chr + 0x1278) = 0;
        *(int GAME_PTR)(BtlChar_Get(1) + 0x1278) = 0;
        if (began == 0 && BtlSeq_GetClock()[0] >= 150) {
            int index = atoi(getenv("BT4_ZW_TEST_FUSION"));
            int partner, skin = Port_FormSkin((uint32_t)(uintptr_t)BtlParam_Block(chr), 1, index);
            BtlMember_GetActiveGauge(chr)[3] = 100000;
            if (skin < 0 || !BtlAct_CanFuse(chr,index,1,1,&partner) || !BtlAct_QueueFusion(chr,index,partner)) {
                fprintf(stderr,"ZW fusion unavailable: slot=%d skin=%d\n",index,skin);
                exit(4);
            }
            target = Port_SkinChara(skin);
            costume = 8 + 4 * skin;
            fprintf(stderr,"ZW fusion start: slot=%d partner=%d target=%d costume=%d action=%x\n",
                    index,partner,target,costume,BtlAct_GetQueued(chr));
            BtlAct_Request(chr,BtlAct_GetQueued(chr));
            began = vblanks;
        }
        if (began && vblanks-began > 180 && member[0] == target && member[1] == costume &&
            action != 0xF1 && action != 0xF2) {
            fprintf(stderr,"ZW fusion PASS: fighter=%d costume=%d action=%x\n",member[0],member[1],action);
            exit(0);
        }
        if (began && vblanks-began > 1500) {
            fprintf(stderr,"ZW fusion FAIL: fighter=%d costume=%d action=%x\n",member[0],member[1],action);
            exit(3);
        }
    }
    if (getenv("BT4_TEST_TRANSFORM") != NULL &&
        (!Port_NetSession() || (getenv("BT4_RENDER_TEST") && getenv("BT4_NET_TEST_LOOPBACK"))) &&
        gBtlSeq != NULL && gBtlSeq->state == 3) {
        extern unsigned char GAME_PTR BtlChar_Get(int side);
        extern int GAME_PTR BtlMember_GetActive(void *chr);
        extern int GAME_PTR BtlMember_GetActiveGauge(void *chr);
        extern int BtlParam_GetSlotId(void *chr, int slot);
        extern int BtlAct_CanTransform(void *chr, int slot, int need, int allowed);
        extern int BtlAct_QueueTransform(void *chr, int slot);
        extern int BtlAct_GetQueued(void *chr);
        extern void BtlAct_Request(void *chr, int action);
        extern int Bt4_HasRecoveryVariant(void *chr);
        static int started, target, origin, completed, damaged;
        static unsigned began, captureDone;
        if (captureDone != 0) {
            if (vblanks >= captureDone) exit(0);
            return;
        }
        int actor=getenv("BT4_TEST_TECH_ACTOR")?atoi(getenv("BT4_TEST_TECH_ACTOR")):0;
        unsigned char GAME_PTR chr = BtlChar_Get(actor);
        int GAME_PTR member = BtlMember_GetActive(chr);
        int action=*(int GAME_PTR)(chr+0x948);
        if(getenv("BT4_RENDER_TEST")){
            extern int TagBattle_Count(void);int n;
            for(n=0;n<TagBattle_Count();++n)*(int GAME_PTR)(BtlChar_Get(n)+0x1278)=0;
        }
        extern unsigned char GAME_PTR BtlObj_Get(int);extern int BattleSide_GetObjId(int);
        int model=*(int GAME_PTR)(BtlObj_Get(BattleSide_GetObjId(actor))+12);
        if (!started && BtlSeq_GetClock()[0] >= 150) {
            int slot=atoi(getenv("BT4_TEST_TRANSFORM"));
            int GAME_PTR gauge=BtlMember_GetActiveGauge(chr);
            gauge[3]=100000;gauge[5]=0;*(int GAME_PTR)(chr+0x1300)=1;
            const char *scenario = getenv("BT4_RENDER_TEST") ? getenv("BT4_TEST_TRANSFORM_SEQUENCE") : NULL;
            if (scenario != NULL) {
                /* A sequence can trigger the clothing-damage action with 'd'. */
                size_t count = strlen(scenario);
                if ((size_t)completed >= count) exit(4);
                if (scenario[completed] == 'd') {
                    if (Bt4_HasRecoveryVariant(chr)) exit(4);
                    target = member[0];
                    damaged = 1;
                    began = vblanks;
                    started = 1;
                    BtlAct_Request(chr, 0x104);
                    fprintf(stderr, "bt4-transform: damage source=%d\n", target);
                    return;
                }
                if (scenario[completed] < '0' || scenario[completed] > '3') exit(4);
                gauge[0] = gauge[1] * 3 / 10;
                slot = scenario[completed] - '0';
            } else if(completed&&getenv("BT4_TEST_TRANSFORM_STEPS")){
                int n;for(n=0;n<4;++n)if(BtlParam_GetSlotId(chr,n)!=255&&BtlAct_CanTransform(chr,n,1,1)){slot=n;break;}
            }
            target=BtlParam_GetSlotId(chr,slot);origin=member[0];
            if(target==255 || !BtlAct_CanTransform(chr,slot,1,1)) {
                fprintf(stderr,"bt4-transform: unavailable source=%d slot=%d target=%d\n",origin,slot,target);exit(4);
            }
            BtlAct_QueueTransform(chr,slot);
            BtlAct_Request(chr,BtlAct_GetQueued(chr));
            began=vblanks;started=1;
            fprintf(stderr,"bt4-transform: begin source=%d slot=%d target=%d\n",origin,slot,target);
        }
        if(started && vblanks-began>180 && member[0]==target && model==target && (action<0xEC || action>0xF0) &&
           (!damaged || (action != 0x104 && Bt4_HasRecoveryVariant(chr)))) {
            fprintf(stderr,"bt4-transform: PASS target=%d model=%d action=%x elapsed=%u\n",member[0],model,action,vblanks-began);
            ++completed;
            if(getenv("BT4_TEST_TRANSFORM_STEPS")&&completed<atoi(getenv("BT4_TEST_TRANSFORM_STEPS"))){started=0;return;}
            if (getenv("BT4_RENDER_TEST") && getenv("BT4_TAG_ONLINE_CAPTURE")) {
                extern void Port_TagCapture(void);
                Port_TagCapture();
                captureDone = vblanks + 15;
                return;
            }
            exit(0);
        }
        if(started && vblanks-began>1500) {
            fprintf(stderr,"bt4-transform: FAIL target=%d actual=%d model=%d action=%x\n",target,member[0],model,action);exit(3);
        }
    }

    if (getenv("BT4_HUD_TEST") != NULL && !Port_NetSession() && gBtlSeq != NULL && gBtlSeq->state == 3) {
        extern unsigned char GAME_PTR BtlChar_Get(int side);
        extern int GAME_PTR BtlMember_GetActiveGauge(void *chr);
        int side;
        for(side=0;side<2;++side) {
            int GAME_PTR gauge=BtlMember_GetActiveGauge(BtlChar_Get(side));
            const char *health=getenv("BT4_TEST_HEALTH");
            gauge[0]=getenv("BT4_RENDER_TEST") && health ? atoi(health) : side ? 5000 : 42000;
            if(getenv("BT4_RENDER_TEST")&&getenv("BT4_HEALTH_SWEEP")) {
                static const int hp[]={50000,48000,45000,42000,40000,35000,30000,20000,10000,5000};
                gauge[0]=hp[(BtlSeq_GetClock()[0]/90)%10];
            }
            gauge[3]=side ? 60000 : 0;
            gauge[5]=side ? 400000 : 0;
        }
    }
    if(getenv("BT4_RENDER_TEST")&&getenv("BT4_WALL_SCENE_TEST")&&!Port_NetSession()&&gBtlSeq&&gBtlSeq->state==3) {
        extern float BtlStage_GetInnerRadius(void);
        extern unsigned char GAME_PTR BtlChar_Get(int);
        extern void BtlChar_Place(void *,const float *,const float *,int);
        extern int BtlStage_FindZoneNear(int,const float *);
        int tick=BtlSeq_GetClock()[0],side;
        float radius=BtlStage_GetInnerRadius()-8.f;
        for(side=0;side<2;++side){
            float a=tick*.002f+side*.015f;
            float pos[4]={radius*cosf(a),-100.f,radius*sinf(a),1.f};
            float rot[4]={0.f,1.5707963f-a+side*3.14159265f,0.f,0.f};
            BtlChar_Place(BtlChar_Get(side),pos,rot,BtlStage_FindZoneNear(0,pos));
        }
    }
    if (getenv("BT4_TEST_RULES") != NULL && !Port_NetSession() && gBtlSeq != NULL &&
        gBtlSeq->state == 3 && BtlSeq_GetClock()[0] >= 150) {
        extern int Bt4_RunRulesRegression(void);
        int failed = Bt4_RunRulesRegression();
        fflush(stdout);
        exit(failed ? 3 : 0);
    }
    if(getenv("BT4_RENDER_TEST")&&getenv("BT4_TAG_CLASH_SCENE_TEST")&&!Port_NetSession()&&gBtlSeq&&gBtlSeq->state==3&&BtlSeq_GetClock()[0]>=180){
        extern int TagClash_SceneStep(int);int result=TagClash_SceneStep(atoi(getenv("BT4_TAG_CLASH_SCENE_TEST")));
        if(result>=0){fflush(stdout);exit(result);}
    }
    if (getenv("BT4_TAG_CLASH_REGRESSION") && gBtlSeq && gBtlSeq->state==3 && BtlSeq_GetClock()[0]>=150) {
        extern int TagClash_RunRegression(void);
        int failed=TagClash_RunRegression();fflush(stdout);exit(failed?3:0);
    }
    if(getenv("BT4_RENDER_TEST")&&getenv("BT4_CLASH_ANSWER_TEST")&&gBtlSeq&&gBtlSeq->state==3&&BtlSeq_GetClock()[0]>=60){
        extern int ClashAnswers_RunRegression(void);int failed=ClashAnswers_RunRegression();fflush(stdout);exit(failed?3:0);
    }
    if(getenv("BT4_RENDER_TEST")&&getenv("BT4_MISSION_TEST")&&gBtlSeq&&gBtlSeq->state==3){
        static int checked;
        if(!checked){int a=BtlCharApi_GetHp(0),b=BtlCharApi_GetHp(1);checked=1;
            fprintf(stderr,"mission-start index=%s hp=%d,%d %s\n",getenv("BT4_MISSION_TEST"),a,b,a>0&&b>0?"PASS":"FAIL");
            if(a<=0||b<=0)exit(3);
        }
        if(BtlSeq_GetClock()[0]>=60){fprintf(stderr,"mission-play index=%s tick=%d PASS\n",getenv("BT4_MISSION_TEST"),BtlSeq_GetClock()[0]);exit(0);}
    }

    if(getenv("BT4_RENDER_TEST")&&getenv("BT4_TAG_STICK_AUDIT")&&gBtlSeq&&gBtlSeq->state==3&&BtlSeq_GetClock()[0]>=60){
        extern int TagBattle_RunTargetAudit(void);int failed=TagBattle_RunTargetAudit();fflush(stdout);exit(failed?3:0);
    }
    if(getenv("BT4_TAG_COMBAT_AUDIT") && gBtlSeq && gBtlSeq->state==3 && BtlSeq_GetClock()[0]>=60){
        extern int TagBattle_RunCombatAudit(void);int failed=TagBattle_RunCombatAudit();fflush(stdout);exit(failed?3:0);
    }
    if(getenv("BT4_RENDER_TEST") && getenv("BT4_TAG_TEST_FINISH") && gBtlSeq && gBtlSeq->state==3 && BtlSeq_GetClock()[0]>=180){
        extern int TagBattle_Count(void);
        extern unsigned char GAME_PTR BtlChar_Get(int side);
        extern int GAME_PTR BtlMember_GetActiveGauge(void *chr);
        int a;for(a=1;a<TagBattle_Count();a+=2)BtlMember_GetActiveGauge(BtlChar_Get(a))[0]=0;
    }
    if(getenv("BT4_RENDER_TEST") && getenv("BT4_STORY_LOSS_TEST") && gBtlSeq && gBtlSeq->state==3 && BtlSeq_GetClock()[0]>=180){
        extern unsigned char GAME_PTR BtlChar_Get(int actor);
        extern int BtlMember_Damage(void *chr,int damage,int flags);
        static int injected;
        if(!injected){
            /* Use normal damage bookkeeping so the story receives KO events. */
            BtlMember_Damage(BtlChar_Get(0),1000000,0x3C1);injected=1;
            fprintf(stderr,"story-loss damage injected with KO events\n");
        }
    }
    if(getenv("BT4_RENDER_TEST") && getenv("BT4_STORY_TOPPO_CLASH_TEST") && gBtlSeq && gBtlSeq->state>=3){
        extern void BtlScript_AddEvent(int,int);
        extern int BtlScript_IsEventRunning(void), EftStruggle_IsActive(void);
        static unsigned start, clashStarted;
        if(!start && gBtlSeq->state==3 && BtlSeq_GetClock()[0]>=80 && !BtlScript_IsEventRunning()){
            BtlScript_AddEvent(0xffff,10014);
            fprintf(stderr,"story Toppo: opening clash event requested at vb=%u\n",vblanks);
            start=vblanks;
        }
        if(start && !clashStarted && EftStruggle_IsActive()){
            clashStarted=vblanks;
            fprintf(stderr,"story Toppo: beam clash started vb=%u\n",vblanks);
        }
        if(clashStarted && !EftStruggle_IsActive()){
            fprintf(stderr,"story Toppo: beam clash resolved after %u vblanks\n",vblanks-clashStarted);
            exit(0);
        }
        if(start && vblanks-start>=5000){
            fprintf(stderr,"story Toppo: clash did not resolve after %u vblanks\n",vblanks-start);
            exit(3);
        }
    }
    if(getenv("BT4_STORY_BATTLE_TEST") && !getenv("BT4_STORY_CONTINUE_TEST") && gBtlSeq && gBtlSeq->state==3 && BtlSeq_GetClock()[0]>=60) {
        extern int BattleSide_GetObjId(int), BtlCharApi_GetChara(int);
        fprintf(stderr,"story-play script=%s state=3 tick=%d actors=%d,%d PASS\n",
                getenv("BT4_STORY_BATTLE_TEST"),BtlSeq_GetClock()[0],
                BtlCharApi_GetChara(BattleSide_GetObjId(0)),BtlCharApi_GetChara(BattleSide_GetObjId(1)));
        exit(0);
    }
    if (getenv("BT4_RENDER_TEST") && getenv("BT4_ZW_DEMO_CAMERA_AUDIT") &&
        gBtlSeq && gBtlSeq->state == 3 && BtlSeq_GetClock()[0] >= 60) {
        extern unsigned char GAME_PTR BtlChar_Get(int side);
        extern int BtlMember_Damage(void *chr, int damage, int flags);
        static int defeated;
        if (!defeated) {
            defeated = 1;
            BtlMember_Damage(BtlChar_Get(1), 1000000, 0x3C1);
        }
    }
    if (getenv("BT4_RENDER_TEST") && getenv("BT4_BALANCE_AUDIT") && gBtlSeq && gBtlSeq->state == 3) {
        extern int Bt4_RunBalanceAudit(void);
        exit(Bt4_RunBalanceAudit());
    }
    if (getenv("BT4_TEST_TECH") != NULL && gBtlSeq != NULL && gBtlSeq->state == 3) {
        extern unsigned char GAME_PTR BtlChar_Get(int side);
        extern int GAME_PTR BtlMember_GetActiveGauge(void *chr);
        extern int BtlAct_GetTechniqueAction(void *chr, int slot);
        extern void BtlAct_Request(void *chr, int action);
        static int started;
        static unsigned began;
        static int entered;
        static unsigned recovered;
        int actor=getenv("BT4_TEST_TECH_ACTOR")?atoi(getenv("BT4_TEST_TECH_ACTOR")):0;
        int simultaneous=getenv("BT4_TEST_TECH_SIMULTANEOUS")!=NULL;
        int victim=getenv("BT4_TEST_TARGET")?atoi(getenv("BT4_TEST_TARGET")):(actor^1);
        unsigned char GAME_PTR chr = BtlChar_Get(actor);
        int support=getenv("BT4_RENDER_TEST")&&getenv("BT4_TEST_SUPPORT_ACTOR")?atoi(getenv("BT4_TEST_SUPPORT_ACTOR")):(actor==0?2:0);
        unsigned char GAME_PTR other = simultaneous?BtlChar_Get(support):chr;
        int tick = BtlSeq_GetClock()[0];
        const int bodyTest = getenv("BT4_RENDER_TEST") && getenv("BT4_BODY_CHANGE_TRACE");
        const int kaiokenTest = getenv("BT4_RENDER_TEST") && getenv("BT4_ZW_KAIOKEN_AUDIT");
        extern int Bt4BodyChange_Active(int), Port_NetActive(void);
        extern int BtlCharApi_GetChara(int), BattleSide_GetObjId(int);
        if (kaiokenTest) {
            extern int BtlChar_WarriorKaioken(int);
            extern int BtlMember_SpendKi(void *, int, int);
            static int last = -1;
            static int drained;
            const int active = BtlChar_WarriorKaioken(BattleSide_GetObjId(actor));
            if (active != last) {
                fprintf(stderr, "Z Warriors Kaioken: active=%d tick=%d\n", active, tick);
                if (last == 1 && active == 0) exit(0);
                last = active;
            }
            if (active && tick >= 700 && !drained) {
                BtlMember_SpendKi(chr, BtlMember_GetActiveGauge(chr)[3], 1);
                drained = 1;
            }
            if (tick > 1000) exit(7);
        }
        if (getenv("BT4_RENDER_TEST") && getenv("BT4_ZW_DAMAGE_STATUS_AUDIT")) {
            extern void *BtlChar_GetObj(void *);
            extern void BtlObj_SetColorMode(void *, int, int);
            extern int BtlObj_GetColorMode(void *);
            extern int BtlMember_Damage(void *, int, int);
            extern int PortWarrior_IsBound(const void *);
            static int phase;
            void *obj = BtlChar_GetObj(chr);
            if (obj && tick >= 240 && phase == 0) {
                int objId = BattleSide_GetObjId(actor);
                if (PortWarrior_IsBound(obj)) {
                    int hp = BtlCharApi_GetHp(objId);
                    if (hp > 8000) BtlMember_Damage(chr, hp - 8000, 0x3C1);
                    fprintf(stderr, "Z Warriors damage audit: low HP=%d\n", BtlCharApi_GetHp(objId));
                }
                BtlObj_SetColorMode(obj, 2, 1);
                fprintf(stderr, "Z Warriors damage audit: special lighting mode=%d\n", BtlObj_GetColorMode(obj));
                phase = 1;
            } else if (obj && tick >= 480 && phase == 1) {
                BtlObj_SetColorMode(obj, 2, 0);
                BtlObj_SetColorMode(obj, 3, 1);
                fprintf(stderr, "Z Warriors damage audit: status color mode=%d\n", BtlObj_GetColorMode(obj));
                phase = 2;
            } else if (obj && tick >= 720 && phase == 2) {
                BtlObj_SetColorMode(obj, 3, 0);
                fprintf(stderr, "Z Warriors damage audit: restored color mode=%d\n", BtlObj_GetColorMode(obj));
                phase = 3;
            }
        }
        if (getenv("BT4_RENDER_TEST") && getenv("BT4_ZW_CINEMATIC_AUDIT") && tick >= 30) {
            extern int BtlSuper_GetThrowChara(void *, int), BtlSuper_GetThrowCostume(void *, int);
            extern int Port_SkinFile(int, int, int, int), Port_ZwIsCostume(int);
            extern void BtlChange_RequestObject(int, int, int, int, int);
            extern int BtlChange_IsLoadedFor(int);
            extern void BtlChange_SetReady(int), BtlChange_SetDone(int);
            extern int BtlPartner_IsActive(void *), BtlPartner_TechniqueModelVisible(void *);
            extern void BtlPartner_PlayTechniqueAnim(void *, int, int);
            static int submitted, ready;
            if (!submitted) {
                const int who = BtlSuper_GetThrowChara(chr, 4);
                const int costume = BtlSuper_GetThrowCostume(chr, 4);
                if (who != BtlCharApi_GetChara(actor) || !Port_ZwIsCostume(costume) ||
                    Port_SkinFile(who, costume, 0, 0) < 0x100000) exit(5);
                BtlChange_RequestObject(actor, who, costume, 0, 0);
                submitted = tick;
            } else if (!ready && BtlChange_IsLoadedFor(actor)) {
                BtlChange_SetReady(actor);
                ready = 1;
            } else if (ready && BtlPartner_IsActive(chr)) {
                BtlChange_SetDone(actor);
                BtlPartner_PlayTechniqueAnim(chr, 0x19E, 2);
                const int visible = BtlPartner_TechniqueModelVisible(chr);
                fprintf(stderr, "Z Warriors cinematic: custom actor animation visible=%d in %d ticks\n",
                        visible, tick - submitted);
                exit(visible ? 0 : 7);
            } else if (tick - submitted > 120) exit(6);
            return;
        }
        if (bodyTest && started && Bt4BodyChange_Active(actor) &&
            BtlCharApi_GetChara(BattleSide_GetObjId(0)) == BtlCharApi_GetChara(BattleSide_GetObjId(1))) {
            static int interrupted;
            if (getenv("BT4_BODY_CHANGE_INTERRUPT") && !interrupted) {
                /* Reproduce a native transition cutting the waiting actor's
                   action after the first model has already been published. */
                interrupted = 1;
                BtlAct_Request(BtlChar_Get(1),0x0B);
                fprintf(stderr,"body exchange fixture: interrupted second actor\n");
            }
        }
        if(getenv("BT4_RENDER_TEST")&&getenv("BT4_TEST_CONTACT")&&!started&&tick>=100){
            extern void BtlChar_Place(void *,const float *,const float *,int);
            extern int BtlStage_FindZoneNear(int,const float *);
            extern int TagBattle_Count(void),TagBattle_SetTarget(int,int);
            static int placed;int n;
            for(n=0;n<TagBattle_Count();++n){
                float pos[4]={350.f,-150.f,350.f+n*40.f,1.f};
                float rot[4]={0.f,0.f,0.f,0.f};
                *(int GAME_PTR)(BtlChar_Get(n)+0x1278)=0;
                if(!placed)BtlAct_Request(BtlChar_Get(n),0xB);
                if(n==actor){pos[0]=0.f;pos[2]=getenv("BT4_TEST_BEAM_SCENE")?-800.f:-40.f;}
                if(n==victim){pos[0]=0.f;pos[2]=0.f;rot[1]=3.14159265f;}
                if (getenv("BT4_ZW_TEST_GROUND_CONTACT") && (n == actor || n == victim)) {
                    pos[1] = 0.0f;
                    pos[2] = n == actor ? -18.0f : 0.0f;
                    if (getenv("BT4_GRAB_TEST_STAGE_SPAWN")) {
                        extern int BtlStage_GetStartPlace(int, float *, float *, int);
                        extern int BtlStage_ProbeGround(int, float *, float *);
                        float start[4], startRot[4], hit[12];
                        BtlStage_GetStartPlace(0, start, startRot, 0);
                        pos[0] += start[0];
                        pos[1] = start[1] - 10.0f;
                        pos[2] += start[2];
                        BtlStage_ProbeGround(-1, pos, hit);
                        if (!(hit[1] >= pos[1] && hit[1] <= pos[1] + 22.0f)) exit(5);
                        pos[1] = hit[1];
                    }
                }
                if (getenv("BT4_TEST_BEAM_DEFENSE") && (n == actor || n == victim)) {
                    pos[1] = -30.f;
                    pos[2] = n == actor ? -200.f : 0.f;
                }
                BtlChar_Place(BtlChar_Get(n),pos,rot,BtlStage_FindZoneNear(-1,pos));
            }
            TagBattle_SetTarget(actor,victim);TagBattle_SetTarget(victim,actor);
            placed=1;
        }
        if(getenv("BT4_RENDER_TEST")){
            extern int TagBattle_Count(void);
            int fixtureActor;
            for(fixtureActor=0;fixtureActor<TagBattle_Count();++fixtureActor)
                *(int GAME_PTR)(BtlChar_Get(fixtureActor)+0x1278)=((!getenv("BT4_TEST_CONTACT")||(started&&getenv("BT4_TEST_OUTSIDERS_AI")))&&getenv("BT4_TAG_RUSH_SCENE")&&fixtureActor!=actor&&fixtureActor!=victim)?1:0;
        }
        if (!started && tick >= 150) {
            int slot = atoi(getenv("BT4_TEST_TECH"));
            int GAME_PTR gauge = BtlMember_GetActiveGauge(chr);
            int act = getenv("BT4_RENDER_TEST")&&getenv("BT4_TEST_ACTION")?(int)strtol(getenv("BT4_TEST_ACTION"),NULL,0):BtlAct_GetTechniqueAction(chr, slot);
            if (bodyTest) {
                gauge[0]=8000;
                BtlMember_GetActiveGauge(BtlChar_Get(victim))[0]=32000;
            }
            gauge[3] = gauge[4];
            if (getenv("BT4_RENDER_TEST") && getenv("BT4_TEST_BEAM_DEFENSE")) {
                int GAME_PTR defense = BtlMember_GetActiveGauge(BtlChar_Get(victim));
                defense[5] = 100000 * atoi(getenv("BT4_TEST_BEAM_DEFENSE"));
                fprintf(stderr, "beam fixture: start hp=%d blast=%d\n", defense[0], defense[5]);
            }
            if(getenv("BT4_TAG_RUSH_SCENE")){
                extern int TagBattle_SetTarget(int,int);
                TagBattle_SetTarget(2,3);TagBattle_SetTarget(3,2);
            }
            if (getenv("BT4_RENDER_TEST") && getenv("BT4_ZW_TEST_ULTIMATE_QUEUE") && slot == 4) {
                extern void BtlAct_SetQueue(void *, unsigned, int);
                BtlAct_SetQueue(chr, 0, 0x105);
                BtlAct_SetQueue(chr, 1, act);
                BtlAct_Request(chr, 0x105);
            } else {
                BtlAct_Request(chr, act);
            }
            if(simultaneous){
                extern int TagBattle_ReservePair(int,int);
                int GAME_PTR extraGauge=BtlMember_GetActiveGauge(other);
                extraGauge[3]=extraGauge[4];
                TagBattle_ReservePair(0,1);TagBattle_ReservePair(2,3);
                int otherSlot=getenv("BT4_TEST_SUPPORT_TECH")?atoi(getenv("BT4_TEST_SUPPORT_TECH")):slot;
                BtlAct_Request(other,BtlAct_GetTechniqueAction(other,otherSlot));
                fprintf(stderr,"bt4: concurrent tech start actors=%d,%d slot=%d\n",actor,support,slot);
            }
            fprintf(stderr,"bt4: requested tech actor=%d\n",actor);
            started = 1; began = vblanks;
            fprintf(stderr, "bt4: tech start slot=%d action=%x tick=%d vb=%u\n", slot, act, tick, vblanks);
        }
        if (started && getenv("BT4_RENDER_TEST") && getenv("BT4_ZW_GRAB_AUDIT")) {
            static int lastAction = -1;
            unsigned char GAME_PTR target = BtlChar_Get(victim);
            int action = *(int GAME_PTR)(chr + 0x948);
            if (action != lastAction) {
                lastAction = action;
                fprintf(stderr, "zw grab action=%x victim=%x hp=%d tick=%d\n", action,
                        *(int GAME_PTR)(target + 0x948), BtlMember_GetActiveGauge(target)[0], tick);
                if (getenv("BT4_GRAB_TEST_STAGE_SPAWN")) {
                    extern int Battle_GetStage(void);
                    extern int BtlStage_ProbeGround(int, float *, float *);
                    float pos[4], floor[12];
                    BtlCharApi_GetPos(actor, pos);
                    fprintf(stderr, "zw grab stage=%d attacker=%.2f,%.2f,%.2f",
                            Battle_GetStage(), pos[0], pos[1], pos[2]);
                    BtlCharApi_GetPos(victim, pos);
                    {
                        float probe[4] = {pos[0], pos[1] - 2.0f, pos[2], 1.0f};
                        BtlStage_ProbeGround(-1, probe, floor);
                    }
                    if (floor[1] < 1e20f)
                        fprintf(stderr, " victim=%.2f,%.2f,%.2f floor=%.2f\n",
                                pos[0], pos[1], pos[2], floor[1]);
                    else
                        fprintf(stderr, " victim=%.2f,%.2f,%.2f floor=none at probe height\n",
                                pos[0], pos[1], pos[2]);
                }
            }
        }
        if (started && *(int GAME_PTR)(chr+0x948) >= 0x106 && *(int GAME_PTR)(chr+0x948) <= 0x126) entered = 1;
        if(started&&getenv("BT4_TEST_ACTION")&&*(int GAME_PTR)(chr+0x948)>=0xB4&&*(int GAME_PTR)(chr+0x948)<=0xBF)entered=1;
        if (entered && !Bt4BodyChange_Active(actor) && !Bt4BodyChange_Active(victim) && vblanks-began > 180 && *(int GAME_PTR)(chr+0x948) < 0xFD && *(int GAME_PTR)(other+0x948) < 0xFD && (!getenv("BT4_TEST_ACTION")||*(int GAME_PTR)(chr+0x948)<0xB4||*(int GAME_PTR)(chr+0x948)>0xBF)) {
            if(!recovered){recovered=vblanks;fprintf(stderr,"bt4: tech recovered vb=%u\n",vblanks);}
            if(getenv("BT4_TAG_OWNERSHIP_TEST")&&vblanks-recovered<120)return;
            if (getenv("BT4_RENDER_TEST") && getenv("BT4_TEST_BEAM_DEFENSE")) {
                int GAME_PTR defense = BtlMember_GetActiveGauge(BtlChar_Get(victim));
                if (vblanks - recovered < 90) return;
                fprintf(stderr, "beam fixture: end hp=%d blast=%d\n", defense[0], defense[5]);
            }
            if (bodyTest) {
                if (vblanks - recovered < 30) return;
                int a=BattleSide_GetObjId(actor), b=BattleSide_GetObjId(victim);
                static int targetHp, loggedHit;
                if (!targetHp) {
                    const int ca=BtlCharApi_GetChara(a), cb=BtlCharApi_GetChara(b);
                    extern int BtlChar_IsFree(void *);
                    const int freeA=BtlChar_IsFree(chr), freeB=BtlChar_IsFree(BtlChar_Get(victim));
                    fprintf(stderr,"body exchange fixture: characters=%d,%d hp=%d,%d actionable=%d,%d\n",
                            ca,cb,BtlCharApi_GetHp(a),BtlCharApi_GetHp(b),freeA,freeB);
                    if (ca!=31||cb!=86||!freeA||!freeB) exit(3);
                    targetHp=BtlCharApi_GetHp(b);
                    extern void BtlChar_Place(void *,const float *,const float *,int);
                    extern int BtlStage_FindZoneNear(int,const float *);
                    float from[4]={0,-12,-5,1}, to[4]={0,-12,5,1}, forward[4]={0}, backward[4]={0,3.14159265f};
                    BtlChar_Place(chr,from,forward,BtlStage_FindZoneNear(-1,from));
                    BtlChar_Place(BtlChar_Get(victim),to,backward,BtlStage_FindZoneNear(-1,to));
                    BtlAct_Request(chr,0x44);
                } else if (BtlCharApi_GetHp(b)<targetHp) {
                    if (!loggedHit) fprintf(stderr,"body exchange fixture: post-exchange hit=%d\n",targetHp-BtlCharApi_GetHp(b));
                    loggedHit=1;
                } else if (vblanks-recovered>180) {
                    exit(3);
                }
                if (Port_NetActive() || !loggedHit) return;
            }
            fprintf(stderr,"bt4: tech end action=%x tick=%d\n",*(int GAME_PTR)(chr+0x948),tick);
            if(simultaneous)fprintf(stderr,"bt4: concurrent tech complete actors=0,2\n");
            if (!kaiokenTest) exit(0);
        }
        if (started && (vblanks-began)%120 == 0) {
            unsigned char GAME_PTR opp=BtlChar_Get(victim);
            extern float BtlAnim_GetFrame(void *),BtlAnim_GetLength(void *),BtlAnim_GetStep(void *);
            extern int TagBattle_IsActorLoading(int);
            fprintf(stderr,"bt4: tech state actor=%d freeze=%d loading=%d anim-frame=%.2f/%.2f step=%.3f\n",actor,*(int GAME_PTR)(chr+0x1320),TagBattle_IsActorLoading(actor),BtlAnim_GetFrame(chr),BtlAnim_GetLength(chr),BtlAnim_GetStep(chr));
            fprintf(stderr, "bt4: tech trace vb=%u tick=%d action=%x anim=%x opponent=%x/%x\n",vblanks,tick,*(int GAME_PTR)(chr+0x948),*(int GAME_PTR)(chr+0x974),*(int GAME_PTR)(opp+0x948),*(int GAME_PTR)(opp+0x974));
        }
        if(started && !kaiokenTest && vblanks-began>1800) {
            int action=*(int GAME_PTR)(chr+0x948);
            fprintf(stderr,"bt4: tech end action=%x tick=%d\n",action,tick);
            exit((action>=0xFD && action<=0x13B) || (simultaneous && *(int GAME_PTR)(other+0x948)>=0xFD && *(int GAME_PTR)(other+0x948)<=0x13B) ? 3 : 0);
        }
    }
    if(testLimit<0) testLimit=getenv("BT3_TEST_FRAMES")?atoi(getenv("BT3_TEST_FRAMES")):0;
    if(testLimit>0 && sBattles && gBtlSeq && gBtlSeq->state==3) {
        unsigned now=(unsigned)BtlSeq_GetClock()[0];
        if(now!=testClock) {
            testClock=now;
            if(++testTicks>=testLimit) {
                printf("bt3: test frames complete: %d\n",testTicks);fflush(stdout);exit(0);
            }
        }
    }

    {
        /* gs/state.c: BT3_HASH. With it, during a fight, the fight's own values: both fighters' health and
           position, the battle clock and the C library generator's state. Two players' machines differ in much
           (each has its own view, its own picture shape); these have to be the same on both. */
        extern void Port_StateLog(unsigned vblank, const void *fight, unsigned fightSize);
        extern unsigned long long gPortRandNext;
        struct { int hp[2]; unsigned pos[2][3]; int clock; unsigned long long rnd; } f;
        int battle = (sBattles != 0 || sFromMenu) && gBtlSeq != NULL && gBtlSeq->state >= 2;

        if (battle && getenv("BT3_HASH") != NULL) {
            float q[4] __attribute__((aligned(16)));
            int k;
            memset(&f, 0, sizeof(f));
            for (k = 0; k < 2; k++) {
                f.hp[k] = BtlCharApi_GetHp(k);
                BtlCharApi_GetPos(k, q);
                memcpy(f.pos[k], q, 12);
            }
            f.clock = BtlSeq_GetClock()[0];
            f.rnd = gPortRandNext;
            Port_StateLog(vblanks, &f, sizeof(f));
        } else {
            Port_StateLog(vblanks, NULL, 0);
        }
    }
    if (sNetEntered && sNetArrivedAt == 0 && gProgress != NULL && !(gProgress->flags & 0x40)) {
        sNetArrivedAt = vblanks;
    }
    if (Port_NetWarp() && sNetEntered && gProgress != NULL && !(gProgress->flags & 0x40)) {
        Port_NetArrived(); /* the logos and the card check are over: the character select is next, with picture and sound */
    }
#ifdef __ANDROID__
    {   /* The app's "Unlock everything" (dr_unlock_all=1 in bt3_settings.txt). The memory card is read some time after
           the start and replaces the save in memory, so the unlock is done every 10 seconds for the first two minutes
           (it only sets things: doing it again changes nothing), then the setting is cleared. */
        static int asked = -1, times = 0;
        if (asked < 0) {
            asked = Port_Setting("dr_unlock_all", 0) != 0;
        }
        if (asked && gSaveData != NULL && vblanks % 600 == 0) {
            gPortUnlockAll = 1;
            if (++times == 12) {
                asked = 0;
                Port_SettingSave("dr_unlock_all", 0);
                Port_SettingsWrite();
            }
        }
    }
#endif
    if (gPortUnlockAll) {
        gPortUnlockAll = 0;
        if (gSaveData != NULL) {
            Save_UnlockAll(gSaveData);
            gPortUnlockDone = 1;
            printf("bt3: everything unlocked (Save_UnlockAll)\n");
            fflush(stdout);
        }
    }
    if (every < 0) {
        every = getenv("BT3_TRACE") != NULL ? atoi(getenv("BT3_TRACE")) : 0;
    }
    /* BT3_AT=<tick>[,<tick>...]: when the battle clock first shows one of these tick counts, print the fight state
       and write the heap to port/build/heap_<tick>.bin (to compare with console save states made at those ticks). */
    if ((sBattles != 0 || sFromMenu) && gBtlSeq != NULL && gBtlSeq->state >= 2 && getenv("BT3_AT") != NULL) {
        static unsigned last = 0xFFFFFFFFu;
        unsigned now = (unsigned)BtlSeq_GetClock()[0];

        if (now != last) {
            const char *t = getenv("BT3_AT");

            last = now;
            while (*t != '\0') {
                if ((unsigned)strtoul(t, (char **)&t, 0) == now) {
                    char name[64];
                    FILE *fp;

                    snprintf(name, sizeof(name), "port/build/heap_%u.bin", now);
                    fp = fopen(name, "wb"); /* a developer's dump: skipped where port/build does not exist */
                    if (fp != NULL) {
                        fwrite(Port_Ptr(0x3BE730), 1, 0x1EFB014 - 0x3BE730, fp);
                        fclose(fp);
                    }
#if !defined(_WIN32) && !defined(__APPLE__) /* the linker symbols of an ELF program */
                    {   /* the game's global variables too: [__data_start, _end), base address first */
                        extern char __data_start[], _end[];
                        uint32_t base = (uint32_t)(uintptr_t)__data_start;

                        snprintf(name, sizeof(name), "port/build/glob_%u.bin", now);
                        fp = fopen(name, "wb");
                        if (fp != NULL) {
                            fwrite(&base, 4, 1, fp);
                            fwrite(__data_start, 1, (size_t)(_end - __data_start), fp);
                            fclose(fp);
                        }
                        snprintf(name, sizeof(name), "port/build/heap_%u.bin", now);
                    }
#endif
                    printf("bt3: tick %u (vblank %u, seq %d): hp %d %d; %s\n", now, vblanks, gBtlSeq->state,
                           BtlCharApi_GetHp(0), BtlCharApi_GetHp(1), name);
                    fflush(stdout);
                }
                if (*t == ',') {
                    t++;
                }
            }
        }
    }
    /* BT3_DUMP=<file>: 600 vertical blanks after the battle sequence reaches its last state, write the game heap
       (PS2 addresses 0x3BE730..0x1EFB014) to the file and stop: to be compared with a console memory dump. */
    if ((sBattles != 0 || sFromMenu) && gBtlSeq != NULL && gBtlSeq->state == 6 && getenv("BT3_DUMP") != NULL) {
        static unsigned since;

        if (since == 0) {
            since = vblanks;
        } else if (vblanks - since == 600) {
            FILE *fp = fopen(getenv("BT3_DUMP"), "wb");

            if (fp != NULL) {
                fwrite(Port_Ptr(0x3BE730), 1, 0x1EFB014 - 0x3BE730, fp);
                fclose(fp);
            }
            clock = BtlSeq_GetClock();
            printf("bt3: end of battle: gBtlSeq %p clock %08x %08x %08x %08x hp %d %d; heap dumped\n", (void *)gBtlSeq,
                   clock[0], clock[1], clock[2], clock[3], BtlCharApi_GetHp(0), BtlCharApi_GetHp(1));
            exit(0);
        }
    }
    if(getenv("BT4_RENDER_TEST") && getenv("BT4_TAUNT_AUDIT") && gBtlSeq && gBtlSeq->state==3){
        extern unsigned char GAME_PTR BtlChar_Get(int);
        static int lastAction[2]={-1,-1};int i;
        for(i=0;i<2;++i){unsigned char GAME_PTR chr=BtlChar_Get(i);int action=*(int GAME_PTR)(chr+0x948);
            if(action!=lastAction[i]){lastAction[i]=action;fprintf(stderr,"BT4 action audit: vb=%u actor=%d action=%X animation=%X\n",vblanks,i,action,*(int GAME_PTR)(chr+0x974));}
        }
    }
    if ((sBattles != 0 || sFromMenu) && gBtlSeq != NULL && getenv("BT3_TRACE_SEQ") != NULL) { /* when the battle sequence changes state */
        static int last = -1;
        if (gBtlSeq->state != last) {
            printf("seq: state %d begins at vertical blank %u\n", gBtlSeq->state, vblanks);
            fflush(stdout);
            last = gBtlSeq->state;
        }
    }
    if (every <= 0 || vblanks % (unsigned)every != 0 || sBattles == 0 || gBtlSeq == NULL || gBtlSeq->state < 2) {
        return;
    }
    clock = BtlSeq_GetClock();
    for (i = 0; i < 2; i++) {
        BtlCharApi_GetPos(i, p[i]);
        memcpy(u[i], p[i], 12);
    }
    /* BT3_CAMCHECK=<vblank>: test the pad fighter's line of sight (camera eye -> camera target) against EVERY
       triangle of the stage collision mesh, and say what the game's own sweep answers for the same segment. */
    if (getenv("BT3_CAMCHECK") != NULL && vblanks == (unsigned)atoi(getenv("BT3_CAMCHECK"))) {
        extern void *BtlChar_FindByObjId(int objId);
        extern struct { int nodeCount, unk4, unk8, nodeOfs, polyOfs, vtxOfs; } *gStgColMesh;
        extern void *ColMesh_GetPoly(void *mesh, int idx);
        extern void ColMesh_GetPolyVerts(void *mesh, void *poly, float *v0, float *v1, float *v2);
        extern int BtlCam_TraceStage(float *out, float *from, float *to, float *frac, int *hitObj);
        char *chr = BtlChar_FindByObjId(0);
        float *eye = (float *)(chr + 0x420), *tgt = (float *)(chr + 0x450);
        float v0[4] __attribute__((aligned(16))), v1[4] __attribute__((aligned(16))), v2[4] __attribute__((aligned(16)));
        float out[4] __attribute__((aligned(16))), frac = -1.0f;
        int n = gStgColMesh->unk4, hits = 0, obj = -1, k, r; /* unk4: taken as the polygon count */
        double d[3] = {tgt[0] - eye[0], tgt[1] - eye[1], tgt[2] - eye[2]};

        printf("camcheck: vblank %u, eye (%.2f %.2f %.2f) target (%.2f %.2f %.2f), %d polygons (counts in the header: %d, %d)\n", vblanks,
               (double)eye[0], (double)eye[1], (double)eye[2], (double)tgt[0], (double)tgt[1], (double)tgt[2], n, gStgColMesh->unk4,
               gStgColMesh->unk8);
        for (k = 0; k < n; k++) {
            double e1[3], e2[3], pv[3], tv[3], qv[3], det, u, v, t;
            int j;
            ColMesh_GetPolyVerts(gStgColMesh, ColMesh_GetPoly(gStgColMesh, k), v0, v1, v2);
            for (j = 0; j < 3; j++) { e1[j] = v1[j] - v0[j]; e2[j] = v2[j] - v0[j]; tv[j] = eye[j] - v0[j]; }
            pv[0] = d[1] * e2[2] - d[2] * e2[1]; pv[1] = d[2] * e2[0] - d[0] * e2[2]; pv[2] = d[0] * e2[1] - d[1] * e2[0];
            det = e1[0] * pv[0] + e1[1] * pv[1] + e1[2] * pv[2];
            if (det > -1e-9 && det < 1e-9) { continue; }
            u = (tv[0] * pv[0] + tv[1] * pv[1] + tv[2] * pv[2]) / det;
            qv[0] = tv[1] * e1[2] - tv[2] * e1[1]; qv[1] = tv[2] * e1[0] - tv[0] * e1[2]; qv[2] = tv[0] * e1[1] - tv[1] * e1[0];
            v = (d[0] * qv[0] + d[1] * qv[1] + d[2] * qv[2]) / det;
            t = (e2[0] * qv[0] + e2[1] * qv[1] + e2[2] * qv[2]) / det;
            if (u >= 0 && v >= 0 && u + v <= 1 && t >= 0 && t <= 1) {
                unsigned flags;
                memcpy(&flags, ColMesh_GetPoly(gStgColMesh, k), 4);
                if (hits++ < 6) {
                    printf("camcheck:   polygon %d crosses the line of sight at %.3f of the way (first word %08x)\n", k, t, flags);
                }
            }
        }
        r = BtlCam_TraceStage(out, eye, tgt, &frac, &obj);
        printf("camcheck: %d polygons cross the line of sight; the game's sweep (eye -> target) returns %d, fraction %.3f, zone %d\n", hits, r,
               (double)frac, obj);
        r = BtlCam_TraceStage(out, tgt, eye, &frac, &obj);
        printf("camcheck: the game's sweep the other way (target -> eye) returns %d, fraction %.3f, zone %d\n", r, (double)frac, obj);
        fflush(stdout);
    }
    {   /* the pad fighter's camera: eye position (fighter block + 0x420) against the ground height under the fighter */
        extern float BtlCharApi_GetGroundY(int objId);
        extern void *BtlChar_FindByObjId(int objId);
        float *chr = BtlChar_FindByObjId(0);
        if (chr != NULL && getenv("BT3_TRACE_CAM") != NULL) {
            float *eye = (float *)((char *)chr + 0x420), g = BtlCharApi_GetGroundY(0);
            unsigned ue[3], ug;
            memcpy(ue, eye, 12);
            memcpy(&ug, &g, 4);
            printf("cam tick %u eye %08x %08x %08x ground %08x\n", (unsigned)clock[0], ue[0], ue[1], ue[2], ug);
        }
    }
    printf("vb %7u seq %d clock %08x %08x %08x %08x | hp %6d %6d | p0 %08x %08x %08x | p1 %08x %08x %08x\n", vblanks,
           gBtlSeq->state, clock[0], clock[1], clock[2], clock[3], BtlCharApi_GetHp(0), BtlCharApi_GetHp(1),
           u[0][0], u[0][1], u[0][2], u[1][0], u[1][1], u[1][2]);
    fflush(stdout);
}

/* BT3_SONG_DEBUG=1: where the stage select asks for an added song's name to be drawn, whenever that changes
   (the menu's state, the song, the name clip's parent position and its own offset, in the game's 512 x 448). */
void Port_SongDebug(int state, int idx, int px, int py, int cx, int cy) {
    static int last[6] = {-99, -99, -99, -99, -99, -99};
    int now[6];
    now[0] = state; now[1] = idx; now[2] = px; now[3] = py; now[4] = cx; now[5] = cy;
    if (getenv("BT3_SONG_DEBUG") != NULL && memcmp(now, last, sizeof(now)) != 0) {
        memcpy(last, now, sizeof(now));
        fprintf(stderr, "song name: menu state %d, added song %d, parent at %d,%d, clip offset %d,%d -> drawn at %d,%d\n", state, idx, px, py, cx, cy,
                px + cx, py + cy);
    }
}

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
#include "gs/tag_net.h"
#ifdef DRAGONRAGE_BTBR
#include "btbr_patches.h"
#endif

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

typedef struct DemoMemberForm { int chara, costume, variant; } DemoMemberForm;
extern DemoMemberForm GAME_PTR BattleSide_GetMember(int side,int index);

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
extern struct { int unk0[2]; int loadPack, loadRes, loadSprites; int flags; int mode; } GAME_PTR gProgress; /* include/menu/menu_a.h */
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
    const char *path;
#ifdef DRAGONRAGE_BTBR
    Btbr_Init();
    Btbr_HookMenuDragon(arg, (void *)(uintptr_t)gProgress);
#endif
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
            /* Bounded menu integration runs skip only first-boot/card dialogs.
             * Character selection, stages, battle loading and return menus are
             * the real game screens, with an isolated save directory. */
            static int tagMenuEntered;
            if(getenv("BT3_TAG_MENU_TEST") && !tagMenuEntered && !Port_NetSession()) {
                extern void File_LoadPartitionNw(int), TagSession_Open(void);
                extern int File_WaitPartition(int);
                tagMenuEntered=1;
                File_LoadPartitionNw(2); File_WaitPartition(2);
                Save_UnlockAll(gSaveData);
                gProgress->flags&=~0x40;
                if(strcmp(getenv("BT3_TAG_MENU_TEST"),"main")==0) gProgress->mode=4;
                else if(strncmp(getenv("BT3_TAG_MENU_TEST"),"screen:",7)==0)
                    gProgress->mode=atoi(getenv("BT3_TAG_MENU_TEST")+7);
                else TagSession_Open();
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
            {   /* BT3_TBO=1 (Launcher "Jogar Online" direct boot): skip logos/intro/Press Start and enter
                   Dragon Net / TBO directly. Consumed one-shot so pressing Back returns cleanly to Main Menu. */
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
    if (sBattles++ > 0) {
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
    if (path != NULL) {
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
        if (getenv("BT3_TAG_TEAM") != NULL) {
            const char *roster = getenv("BT3_TAG_ROSTER");
            int a = 2, b = 2;
            if (roster != NULL && (sscanf(roster, "%d,%d", &a, &b) != 2 || a < 1 || b < 1 || a > 5 || b > 5)) {
                fprintf(stderr, "Native Tag Team: use BT3_TAG_ROSTER=A,B with one to five fighters on each team\n");
                exit(2);
            }
            int players = getenv("BT3_TAG_PLAY") ? atoi(getenv("BT3_TAG_PLAY")) : 0;
            TagTeam_Configure(players, getenv("BT3_TAG_VIEWS") ? atoi(getenv("BT3_TAG_VIEWS")) : 0,
                              getenv("BT3_TAG_COOP") != NULL);
            TagTeam_SetupDemo(players > 0, a, b);
            if (getenv("BT3_TAG_TEST_BEAMS") != NULL && a == 2 && b == 2) {
                /* Matching 10x Kamehamehas exercise the real hit-record collision
                 * without a warp-beam moving one participant behind the other. */
                BattleSide_GetMember(1,1)->chara=10;
            }
        }
        printf("bt3: attract-demo battle\n");
        /* BT3_CHARA=<id> (and BT3_COSTUME=<n>, BT3_VARIANT=1 for the damaged model): side 0's fighter of the demo
           battle, for looking at one character's model without going through the menus */
        if (getenv("BT3_CHARA") != NULL) {
            BattleSide_GetMember(0, 0)->chara = atoi(getenv("BT3_CHARA"));
            BattleSide_GetMember(0, 0)->costume = getenv("BT3_COSTUME") != NULL ? atoi(getenv("BT3_COSTUME")) : 0;
            BattleSide_GetMember(0, 0)->variant = getenv("BT3_VARIANT") != NULL;
            /* The demo already cached its starting form. Rebuild it after
               an override so model/animation and member data name the same
               fighter, just as they do after real character selection. */
            { extern void BattleSetup_Finish(void); BattleSetup_Finish(); }
            printf("bt3: side 0 is character %d, costume %d\n", BattleSide_GetMember(0, 0)->chara, BattleSide_GetMember(0, 0)->costume);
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


/* For gs/net.c's check that the two copies of an online match still compute the same game: a number made of what
   has to be the same on both at a vertical blank whatever each player's settings, view and system are. Where the
   game is (the start-up's end, the menu mode, whether the first-run part still runs) and, in a fight, the values
   BT3_HASH logs as the fight's own without the generator: both fighters' health and position, the sequence's
   state and the battle clock. (Not the whole state: each copy shows its own view, and two systems' programs keep
   other addresses in the game's memory.) */
unsigned long long Port_NetDigest(void) {
    if(TagNet_Enabled()) {extern unsigned long long TagOnline_Digest(void);return TagOnline_Digest();}
    struct { unsigned arrived; int mode, first, battle, seq, clock, hp[2]; unsigned pos[2][3]; } d;
    float q[4] __attribute__((aligned(16)));
    unsigned long long h = 0xCBF29CE484222325ull;
    const unsigned char *b = (const unsigned char *)&d;
    unsigned i;
    int k;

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
    static int every = -1;
    static int testLimit = -1, testTicks;
    static unsigned testClock = ~0u;
    float p[2][4] __attribute__((aligned(16)));
    unsigned u[2][3];
    int *clock;
    int i;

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

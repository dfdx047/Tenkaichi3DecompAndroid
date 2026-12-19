#ifndef MENU_PORT_STAGESEL_H
#define MENU_PORT_STAGESEL_H
#ifdef PORT
/*
 * PC only: the stage and music choice drawn as the approved Scouter screen (src/menu/port_stagesel.c). The choice
 * itself is the select's own (menu_c_e.c): this reads it once a frame and draws it.
 */
enum { SS_ROLE_P1, SS_ROLE_P2, SS_ROLE_CPU, SS_ROLE_FOE, SS_ROLE_TEAM1, SS_ROLE_TEAM2 };

typedef struct SsFighter {
    s32 file;      /* its portrait's file, as the select loads it; -1: not known (random) */
    char name[48]; /* UTF-8 */
} SsFighter;

typedef struct SsView {
    s32 *ids;      /* the stage grid, six a row (CharSel.stageIds) */
    s32 count;     /* its cells */
    s32 col, row;  /* the cursor; col 6 is the music entry */
    s32 stage;     /* the stage under the cursor */
    s32 inMusic;   /* the music list is open */
    s32 *bgmIds;   /* the music list */
    s32 bgmCount;
    s32 bgm;       /* its cursor */
    s32 bgmPlaying;
    s32 leaving;   /* the stage is confirmed */
    s32 online;    /* the game's own keys (no Square, up and down a row) */
    s32 noMusic;   /* the mode fixes the music */
    SsFighter team[2][5]; /* the fighters chosen, the leader first */
    s32 teamCount[2];
    s32 role[2];   /* SS_ROLE_* */
} SsView;

s32 PortStageSel_UsesNew(void);          /* BT3, and not turned off (stage_select_classic = 1) */
void PortStageSel_Frame(const SsView *v); /* once a frame while the choice is up */
void PortStageSel_Off(void);             /* the choice is not up (or the screen ends) */
s32 PortStageSel_Shown(void);            /* this frame the screen is drawn instead of the game's */
void PortStageSel_Draw(void);
void PortStageSel_Touch(void);
#endif
#endif

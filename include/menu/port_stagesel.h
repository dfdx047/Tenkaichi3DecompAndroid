#ifndef MENU_PORT_STAGESEL_H
#define MENU_PORT_STAGESEL_H
#ifdef PORT
/*
 * PC only: the stage and music choice drawn as the approved Scouter screen (src/menu/port_stagesel.c). The choice
 * itself is the select's own (menu_c_e.c): this reads it once a frame and draws it.
 */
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
} SsView;

s32 PortStageSel_UsesNew(void);          /* BT3, and not turned off (stage_select_classic = 1) */
void PortStageSel_Frame(const SsView *v); /* once a frame while the choice is up */
void PortStageSel_Off(void);             /* the choice is not up (or the screen ends) */
s32 PortStageSel_Shown(void);            /* this frame the screen is drawn instead of the game's */
void PortStageSel_Draw(void);
#endif
#endif

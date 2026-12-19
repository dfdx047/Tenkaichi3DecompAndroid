#ifndef MENU_PORT_CHARSEL_H
#define MENU_PORT_CHARSEL_H

#include "common.h"

#ifdef PORT
/* What the character selects (menu_c_e.c, menu_e_b.c) tell the screen of src/menu/port_charsel.c each frame. */
#define CS_TEAM_MAX 5

typedef struct CsCell { /* MChrCell, TsCell */
    s32 id;
    s32 formCount;
    s32 form[7];
} CsCell;

typedef struct CsView {
    void *chipPack;
    void *nameText;
    void *formText;
    CsCell *cells;
    CsCell *custom;
    MTexRes *face;
    s32 cellCount, customCount;
    s32 side, players;
    s32 col, row, customCol, customRow;
    s32 chara, color, plate;
    s32 colorCount, plateCount;
    s32 showCustom;              /* the list of saved characters instead of the grid */
    s32 tabWant;                 /* the step is one of the personalization tab's */
    s32 plateActive, colorActive, formActive;
    s32 faceReady;
    f32 faceAlpha;
    s32 isTeam;
    s32 teamChara[CS_TEAM_MAX];  /* -1: none */
    s32 teamColor[CS_TEAM_MAX];  /* each member's costume */
    s32 cur, teamActive, cost, dpMax;
    s32 done;                    /* this side has finished choosing */
} CsView;

void PortCharSel_Begin(s32 allow);
void PortCharSel_End(void);
void PortCharSel_Abandon(void);
s32 PortCharSel_Shown(s32 stagePhase);
s32 PortCharSel_On(void);
void PortCharSel_SetStage(s32 stage);
s32 PortCharSel_CinemaStart(s32 oppChara, s32 oppCostume, s32 leadChara, s32 leadCostume);
s32 PortCharSel_InCinema(void);
void PortCharSel_CinemaSkip(void);
void PortCharSel_CineBlank(void); /* one blank of the way to the battle (the screens' loops, once a blank) */
s32 PortCharSel_CinemaDone(void);
void PortCharSel_MuteOn(void);
void PortCharSel_MuteOff(void);
/* The last frame of the way to the battle, held over its loading (src/battle/stg_b.c) */
void PortHold_Capture(void);
s32 PortHold_Active(void);
void PortHold_Release(void); /* (the map first's hold: its end, when the new screen did not draw to end it) */
/* view[0] alone, or with split the two sides, view[side]: two people choosing, both seen as they choose */
void PortCharSel_Frame(const CsView *view, s32 split, s32 stagePhase);
void PortCharSel_Draw(void);
void PortCharSel_DrawItems(void);
void PortCharSel_DrawEnd(void);
void PortCharSel_Touch(void);
s32 PortCharSel_NetSide(s32 fallback);
/* How many forms a row of the list holds. It decides what the pad does, so it may depend only on what is the same on
   every machine of an online match: never on the window's shape or a setting. */
s32 PortCharSel_FormRowSize(s32 count, s32 split, s32 team);
/* The form above or below this one in that list; -1 if the list has one row. */
s32 PortCharSel_FormOtherRow(s32 count, s32 form, s32 split, s32 team);
#endif
#endif

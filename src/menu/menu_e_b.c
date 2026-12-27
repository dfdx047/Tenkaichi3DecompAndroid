#ifdef PORT
#define GRID_REAL_CHAR(id) PortGame_IsCharacter(id)
#else
#define GRID_REAL_CHAR(id) ((id) < TS_RANDOM)
#endif
#include "common.h"
#include "menu/menu_e.h"
#include "menu/menu_f.h"
#include "sys/pad.h"
#include "sys/save.h"
#ifdef PORT
#include "battle/tag_session.h"
#include "menu/tag_tournament.h"
#include "battle/tag_challenge.h"
#include "battle/tag_options.h"
#include "menu/tag_outfit.h"
#include "menu/port_screen.h"
#include "../../port/src/gs/tag_net.h"
static TsTeam tagRemembered[2];
static s32 tagRememberedCount[2], tagSelector, tagSelectionCommitted;
extern int Port_NetSession(void); /* port/src/gs/net.c */
static s32 onlinePick,onlinePickCpu,onlinePickLevel;
static s32 practicePick,practicePickHidden,practicePickOwn,practicePickDone;
static TsProgress practiceSaved;
static s32 cpuPrompt=-1,cpuPromptLevel,cpuApproved=-1;
/* Shared by offline and online character picking; cancelling or starting a
   new roster must not replace the last difficulty the player confirmed. */
static s32 cpuLastConfirmed=-1;
extern void Port_TagCpuPromptTrace(s32 event,s32 slot,s32 level);
static void TeamSel_DrawCpuPrompt(void) {
    extern const char *CpuLevel_SettingName(s32);
    s32 j;f32 x=150,y=123,w=212;
    if(cpuPrompt<0)return;
    Ps_PageSet();Ps_SetShift(0);Ps_Align(1);
    Ps_Rect(0,0,512,448,Ps_Rgba(0,0,0,65),Ps_Rgba(0,0,0,65));
    Ps_Heading(256,82,"CPU DIFFICULTY",1.15f,270,128);
    for(j=0;j<5;j++) {
        s32 lit=j==cpuPromptLevel;
        Ps_Quad(x+6,y+j*35,x+w,y+j*35,x,y+j*35+30,x+w-6,y+j*35+30,
            Ps_Rgba(66,27,93,128),Ps_Rgba(66,27,93,128),Ps_Rgba(66,27,93,128),Ps_Rgba(66,27,93,128));
        Ps_Quad(x+8,y+j*35+2,x+w-3,y+j*35+2,x+3,y+j*35+28,x+w-8,y+j*35+28,
            lit?Ps_Rgba(255,245,170,128):Ps_Rgba(210,229,248,128),lit?Ps_Rgba(255,245,170,128):Ps_Rgba(210,229,248,128),
            lit?Ps_Rgba(236,167,50,128):Ps_Rgba(103,146,191,128),lit?Ps_Rgba(236,167,50,128):Ps_Rgba(103,146,191,128));
        Ps_Text(256,y+j*35+5,CpuLevel_SettingName(j),0.85f,190,lit?1:0);
    }
    Ps_PromptsClear();Ps_Prompt(0,"Confirm");Ps_Prompt(2,"Back");Ps_PromptsDraw();
}
void TeamSel_ResetTagRoster(void) {
    memset(tagRemembered,0,sizeof(tagRemembered));
    memset(tagRememberedCount,0,sizeof(tagRememberedCount));
    tagSelector=tagSelectionCommitted=0;
    cpuPrompt=cpuApproved=-1;
}
#include "battle/col_c.h" /* FontStyle / FONT_ALIGN_* / FONT_SHADOW_*, for the names of added songs */
#include "plat_songs.h"   /* the songs added from outside the disc (the music select) */
/* The port's song-name overlay (port/src/gs/ui.cpp / gs_draw.c), as the duel's select uses it (menu_c_e.c). */
extern volatile int gUiSongX, gUiSongY, gUiSongW, gUiSongH;
extern volatile int gUiSongIdx, gUiSongReady, gUiSongLit;
static s32 sPortSongNameHidden;
#include "plat_stages.h" /* the stages added from outside the disc: their ids and names */
#ifdef PORT
extern int Port_RankedTeamLimit(void); /* gs/net.c: 3 in a ranked team battle (DBT-NX's mark), else 5 */
extern int Port_RankedTeamMin(void);   /* gs/net.c: 3 there (3 vs 3: a team is complete only with three), else 1 */
#endif
/* The port's stage-name overlay, as the duel's select uses it. */
extern volatile int gUiNameX, gUiNameY, gUiNameW, gUiNameH;
extern volatile int gUiNameIdx, gUiNameReady;
static s32 sPortStageNameHidden;
static s32 sPortStagesAdded; /* this stage select shows stages from outside the disc */
static s32 sPortSongsAdded;  /* ... and its music list songs from outside the disc */
static s32 sPortStageRows = TS_STAGE_COLS; /* rows of the stage reel: the game's 6, more with stages added */
/* The picture behind the reel: a disc stage's own (0x39D + id); an added stage borrows one (its id past 0x23
   would fall on the loading screens' files), as in the duel's select. */
#ifdef DRAGONRAGE_BTBR
extern int Btbr_StageFile(int kind, int stage);
#define TS_STAGE_PICTURE(id) Btbr_StageFile(3, (id))
#define STGGRID_ID_LOCKED 0x24
#define STGGRID_ID_EMPTY 0x25
#else
#ifdef DRAGONRAGE_BTBR
extern int Btbr_StageFile(int kind, int stage);
#define TS_STAGE_PICTURE(id) Btbr_StageFile(3, (id))
#else
#define TS_STAGE_PICTURE(id) (TS_STAGE_FILE + ((id) < 0x24 || PortGame_IsBT4() ? (id) : (id) - 0x24))
#endif
/* include/battle/view_a.h holds these; repeated here (pulling it in clashes with the menu headers). The PC build
   moves the locked / empty markers up so added stages keep their own ids. */
#define STGGRID_ID_LOCKED (PortGame_IsBT4() ? 0xFE : 0x3E)
#define STGGRID_ID_EMPTY (PortGame_IsBT4() ? 0xFF : 0x3F)
#endif
#endif
#ifdef PORT
extern void Port_MenuPage(int screen); /* port/src/gs_marker.c: widescreen menus */
static s32 sTsMemberSkin[2][5] = {{-1, -1, -1, -1, -1}, {-1, -1, -1, -1, -1}}; /* each member's warrior, -1 a fighter */
extern void Port_MenuMovie(int index);
extern void Port_MenuFill(int on);
#endif

/*
 * TeamSel: the team character / stage / music select of the versus modes, 0x348D78..0x351C38. One object,
 * written as two chunks (menu_e_b.c 0x348D78..0x34D368: helpers, loaders, Init, Term, Draw; menu_f.c
 * 0x34D368..0x351C38: Update, Input, Run) and merged here. Two sides choose up to five fighters each from the
 * character grid (form reel, custom-character list, item-set plates, costume plates), optionally under a DP
 * limit (battleType 2: each character has a cost and the team total may not exceed 10 / 15 / 20), then the
 * stage and the music; TeamSel_Run, the frame loop, ends by writing the battle setup. It is the team version
 * of CharSel (0x342190..0x348D78) and shares its movies, grids and loaders. Called by Duel_Main (0x352CB8,
 * progress modes 38..41).
 */

TeamSel *gTeamSel = NULL;

extern s32 ChrTbl_GetCost(s32 chara);
extern s32 ChrTbl_IsRelated(s32 a, s32 b);
extern void TextBox_Init(MTextBox *box, void *text, u32 preset);
extern void TextBox_SetUnk80(MTextBox *box, s32 value);
extern void TextBox_AttachLine(MFlash *flash, MFlashRef *ref, s32 x, s32 y, s32 line, MTextBox *box);
extern void Flash_ClipSetOffset(MFlash *flash, MFlashRef *ref, s32 x, s32 y);
extern void Num_Draw(MFlash *flash, char *fmt, s32 first, s32 count, s32 value, s32 w, s32 h, s32 mode);
extern s32 ChrGrid_IsSelectable(TsCell *cells, s32 index);
extern s32 StgGrid_IsSelectable(s32 *ids, s32 index);
extern void ChrGrid_Build(s32 *outCount, TsCell *out, s32 *inCount, TsCell *in, s32 *customCount, TsCell *custom);
extern void StgGrid_ApplyUnlocks(s32 *count, s32 *ids);
extern void BgmList_ApplyUnlocks(s32 *count, s32 *ids);

/* First word of a section of a pack (the count of a list section, whose entries start at +0x10). */
#define TS_PACK_WORD(pack, n) (*(s32 *)(((((u32 *)(pack))[n] >> 2) << 2) + (u32)(pack)))

/* The common resources of the main executable (include/sys/common.h). */
typedef struct TsCommonRes {
    /* 0x00 */ void *boot;
    /* 0x04 */ u32 *data[3]; /* files 2, 3, 4 */
} TsCommonRes;
extern TsCommonRes *gCommonRes;

/* Neighbours in the overlay: the item panel of a side (0x351C38.., names from config/symbols/menu_g.txt) and the
   item help window (0x399240.., not named yet). */
extern void ItemPanel_Init(void *data, s32 side);
extern void ItemPanel_Term(s32 side);
extern void ItemPanel_Draw(s32 side);
extern void ItemHelp_Init(void *data);
extern void ItemHelp_Term(void);
extern void ItemHelp_Draw(s32 arg);

/* DP battle: adds up the cost of a side's members; with skipCur the member being chosen is left out. */
void TeamSel_SumCost(s32 side, s32 skipCur) {
    s32 i;

    if (gTeamSel->battleType == 2) {
        gTeamSel->side[side]->cost = 0;
        for (i = 0; i < gTeamSel->side[side]->memberCount; i++) {
            if (i != gTeamSel->side[side]->cur || !skipCur) {
                gTeamSel->side[side]->cost += ChrTbl_GetCost(gTeamSel->side[side]->member[i].chara);
            }
        }
    }
}

/* Returns 0 if another member of the side's team is the same person as `chara` (a form of the same character). */
s32 TeamSel_IsCharaFree(s32 side, s32 chara) {
    s32 ok = 1;
    s32 i;
#ifdef PORT
    if(onlinePick || TagSession_Selected()) return 1;
#endif

    for (i = 0; i < gTeamSel->side[side]->memberCount; i++) {
        if (i != gTeamSel->side[side]->cur) {
            if (ChrTbl_IsRelated(chara, gTeamSel->side[side]->member[i].chara)) {
                ok = 0;
            }
        }
    }
    return ok;
}

/* DP battle: whether the side's team can still afford `chara`. Always 1 otherwise and for the special cells. */
s32 TeamSel_FitsDp(s32 side, s32 chara) {
    TeamSel *w = gTeamSel;

    if (w->battleType != 2) {
        return 1;
    }
    if (chara == TS_RANDOM || chara == TS_CUSTOM) {
        return 1;
    }
    return gTeamSel->side[side]->cost + ChrTbl_GetCost(chara) <= w->dpMax;
}

/* Takes member `idx` out of a side's team: the members behind it move up and the last slot is emptied. */
void TeamSel_RemoveMember(s32 side, s32 idx) {
    s32 i;

    memset(&gTeamSel->side[side]->member[idx], 0, sizeof(TsMember));
    gTeamSel->side[side]->member[idx].chara = -1;
#ifdef PORT
    if (idx >= 0 && idx < 5) {
        sTsMemberSkin[side][idx] = -1;
    }
#endif
    if (idx < gTeamSel->side[side]->memberCount) {
        for (i = idx; i < gTeamSel->side[side]->memberCount - 1; i++) {
            gTeamSel->side[side]->member[i] = gTeamSel->side[side]->member[i + 1];
#ifdef PORT
            if(TagSession_Selected()) TagSession_SetCpuSetting(side,i,TagSession_CpuSetting(side,i+1));
            sTsMemberSkin[side][i] = i + 1 < 5 ? sTsMemberSkin[side][i + 1] : -1;
#endif
        }
#ifdef PORT
        if (gTeamSel->side[side]->memberCount - 1 >= 0 && gTeamSel->side[side]->memberCount - 1 < 5) {
            sTsMemberSkin[side][gTeamSel->side[side]->memberCount - 1] = -1;
        }
#endif
        memset(&gTeamSel->side[side]->member[gTeamSel->side[side]->memberCount - 1], 0, sizeof(TsMember));
        gTeamSel->side[side]->member[gTeamSel->side[side]->memberCount - 1].chara = -1;
    }
}

/* The six stage chips show the cursor's row of the stage grid. */
void TeamSel_SetStageChips(void) {
    s32 slot[6] = { 8, 11, 12, 13, 14, 15 };
    s32 i;

    for (i = 0; i < 6; i++) {
        s32 id = gTeamSel->stageIds[gTeamSel->stage->row * TS_STAGE_COLS + i];
        MTexRes *res;

        gTeamSel->stage->chip[1][i] = gTeamSel->stage->chip[0][i];
        gTeamSel->stage->chip[0][i] = id;
#ifdef DRAGONRAGE_BTBR
        {
            u32 stgN = gTeamSel->stagePack[0];
            s32 icon;
            if (id == STGGRID_ID_LOCKED) icon = stgN > 37 ? 37 : 1;
            else if (id == STGGRID_ID_EMPTY) icon = stgN > 38 ? 38 : 1;
            else if (id >= 0 && (u32)(id + 1) < stgN) icon = id + 1;
            else icon = stgN > 1 ? 1 + (id >= 0 ? id : 0) % (s32)(stgN > 36 ? 36 : stgN - 1) : 1;
            res = (MTexRes *)MPACK_AT(gTeamSel->stagePack, icon);
        }
#elif defined(PORT)
        /* PC build: the markers moved up, so they keep the locked / empty icons (37, 38). */
        {
            /* (a stage added from outside the disc, id 0x24 on, borrows an icon as in the duel's select) */
            s32 icon = id == STGGRID_ID_LOCKED ? 37 : (id == STGGRID_ID_EMPTY ? 38 : (id >= 0x24 && !PortGame_IsBT4() ? 1 + (id - 0x24) % 36 : id + 1));
            res = (MTexRes *)MPACK_AT(gTeamSel->stagePack, icon);
        }
#else
        res = (MTexRes *)MPACK_AT(gTeamSel->stagePack, id + 1);
#endif
        gTeamSel->tex[41 + i] = gTeamSel->tex[slot[i]];
        gTeamSel->tex[slot[i]] = res->tex;
    }
}

/* The seven chips of a side's reel show the cursor's row of the character grid. */
#ifdef PORT
/* PC: the CUSTOM tile (TS_ZW) of Z Warriors in the team select, as in the duel's (menu_c_e.c): the custom characters in
   the reel, seven to a row, up and down for more; one chosen goes on to the plates and the costume as a fighter does,
   and the team member is that warrior (its fighter with the warrior's costume code, PORT_SKIN_CODE). Their forms are
   reached in the fight, by transforming. */
#include "menu/port_mods.h"
#ifdef DRAGONRAGE_BTBR
#define TS_ZW 0x200           /* (BTBR: avoids char ID 165) */
#else
#define TS_ZW 0xA5            /* (the tile's cell id: MCHR_ZW in the duel's) */
#endif
#define PORT_TS_ZW 0x40       /* (a side's state: in the custom characters' reel) */
#define PORT_TS_ZW_MAX 63
extern s32 Port_SkinIsWarrior(s32 skin);
extern s32 Port_SkinChara(s32 skin);
extern s32 Port_SkinForms(s32 skin, s32 *out);
extern s32 Port_ZwCustomChip(void *out, s32 max);
extern s32 Port_ModChipReel(s32 i, void *out, s32 max);
extern s32 Port_SkinCostumes(s32 skin);
extern s32 Port_SkinFile(s32 chara, s32 code, s32 kind, s32 variant);
static s32 sTsZwSkin[PORT_TS_ZW_MAX];     /* each listed warrior's skin */
static s32 sTsZwCount;
static u8 *sTsZwChip[PORT_TS_ZW_MAX + 1]; /* their chips (by place), the last the tile's */
static s32 sTsZwRow[2], sTsZwCol[2];
static s32 sTsZwPick[2] = {-1, -1};       /* the warrior being chosen (plates, costume next), -1 none */
static s32 sTsZwHover[2] = {-1, -1};      /* the warrior under the reel's cursor: its portrait */

/* The warriors a select lists (PC): every Z Warriors skin that is not someone's form (forms linked round in a loop:
   its first), in the skins' order; their count. The team select's and the tournament's (menu_i_d.c). */
s32 PortZw_ListWarriors(s32 *out, s32 max) {
    static s32 isForm[256];
    static u8 reach[256];
    s32 i, k, n = Port_SkinCount(), root, grew, count = 0;

    memset(isForm, 0, sizeof(isForm));
    for (i = 0; i < n && i < 256; i++) {
        s32 f[4], m;

        if (Port_SkinIsWarrior(i)) {
            m = Port_SkinForms(i, f);
            for (k = 0; k < m; k++) {
                if (f[k] >= 0 && f[k] < 256) {
                    isForm[f[k]] = 1;
                }
            }
        }
    }
    memset(reach, 0, sizeof(reach));
    for (root = -1; root < n && root < 256; root++) {
        if (root >= 0) {
            if (!Port_SkinIsWarrior(root) || reach[root]) {
                continue;
            }
            isForm[root] = 0;
        }
        for (i = 0; i < n && i < 256; i++) {
            if (Port_SkinIsWarrior(i) && !isForm[i]) {
                reach[i] = 1;
            }
        }
        do {
            grew = 0;
            for (i = 0; i < n && i < 256; i++) {
                s32 f[4], m;

                if (!reach[i]) {
                    continue;
                }
                m = Port_SkinForms(i, f);
                for (k = 0; k < m; k++) {
                    if (f[k] >= 0 && f[k] < 256 && !reach[f[k]]) {
                        reach[f[k]] = 1;
                        grew = 1;
                    }
                }
            }
        } while (grew);
    }
    for (i = 0; i < n && i < 256 && count < max; i++) {
        if (Port_SkinIsWarrior(i) && !isForm[i]) {
            out[count++] = i;
        }
    }
    return count;
}

/* The listed warriors and their chips, made again each visit. */
static void PortTs_ZwLoad(void) {
    s32 i, k;

    for (i = 0; i <= PORT_TS_ZW_MAX; i++) {
        if (sTsZwChip[i] != NULL) {
            Heap_Free(sTsZwChip[i]);
            sTsZwChip[i] = NULL;
        }
    }
    {
        extern s32 PortCharSel_UsesNew(void); /* menu/port_charsel.c: no tile on the new screen */

        sTsZwCount = PortZw_ListWarriors(sTsZwSkin, PORT_TS_ZW_MAX);
    }
    for (i = 0; i < sTsZwCount; i++) {
        u8 *res = Heap_Alloc(0x1600, 0x40, 0, 2);

        if (res != NULL && Port_ModChipReel(Port_SkinMod(sTsZwSkin[i]), res, 0x1600) > 0) {
            Res_RelocateOffsets((void *)&res, res, res);
            sTsZwChip[i] = res;
        } else if (res != NULL) {
            Heap_Free(res);
        }
    }
    {
        u8 *res = Heap_Alloc(0x1600, 0x40, 0, 2);

        if (res != NULL && Port_ZwCustomChip(res, 0x1600) > 0) {
            Res_RelocateOffsets((void *)&res, res, res);
            sTsZwChip[PORT_TS_ZW_MAX] = res;
        } else if (res != NULL) {
            Heap_Free(res);
        }
    }
    for (k = 0; k < 2; k++) { /* (a member kept from the last visit whose warrior is not that any more: its fighter) */
        for (i = 0; i < 5; i++) {
            s32 sk = sTsMemberSkin[k][i];

            if (sk >= 0 && (!Port_SkinIsWarrior(sk) || Port_SkinChara(sk) != gTsProgress->team[k].member[i].chara)) {
                sTsMemberSkin[k][i] = -1;
            }
        }
        sTsZwPick[k] = -1;
        sTsZwHover[k] = -1;
    }
}

/* A warrior's chip picture (NULL none). */
static u8 *PortTs_ZwChipTex(s32 place) {
    return place >= 0 && place <= PORT_TS_ZW_MAX && sTsZwChip[place] != NULL ? ((MTexRes *)sTsZwChip[place])->tex : NULL;
}

/* How many warriors a row of the reel has. */
static s32 PortTs_ZwRowLen(s32 row) {
    s32 n = sTsZwCount - row * TS_COLS;

    return n < 0 ? 0 : n > TS_COLS ? TS_COLS : n;
}

/* The reel's seven chips: the cursor's row of the warriors. */
static void PortTs_ZwSetChips(s32 side) {
    s32 slot[7] = { 8, 11, 12, 13, 14, 15, 16 };
    s32 i;

    for (i = 0; i < 7; i++) {
        s32 at = sTsZwRow[side] * TS_COLS + i, id = TS_EMPTY;
        MTexRes *res;
        u8 *t = NULL;

        if (at < sTsZwCount) {
            id = Port_SkinChara(sTsZwSkin[at]);
            id = GRID_REAL_CHAR(id) ? id : 0;
            t = PortTs_ZwChipTex(at);
        }
        gTeamSel->side[side]->chip[1][i] = gTeamSel->side[side]->chip[0][i];
        gTeamSel->side[side]->chip[0][i] = id;
        {
            s32 cid = (id >= 0 && (u32)(id + 1) < gTeamSel->chipPack[0]) ? id : TS_RANDOM;
            res = (MTexRes *)MPACK_AT(gTeamSel->chipPack, cid + 1);
        }
        gTeamSel->sideTex[side][18 + i] = gTeamSel->sideTex[side][slot[i]];
        gTeamSel->sideTex[side][slot[i]] = t != NULL ? t : res->tex;
    }
}

/* The cursor's warrior on the portrait. */
static void PortTs_ZwHover(s32 side) {
    s32 at = sTsZwRow[side] * TS_COLS + sTsZwCol[side];

    if (at >= sTsZwCount) {
        return;
    }
    sTsZwHover[side] = sTsZwSkin[at];
    gTeamSel->side[side]->chara = gTeamSel->side[side]->chip[0][sTsZwCol[side]];
    TeamSel_RequestFace(side);
}
#endif

void TeamSel_SetChips(s32 side) {
    s32 slot[7] = { 8, 11, 12, 13, 14, 15, 16 };
    s32 i;

    for (i = 0; i < 7; i++) {
        s32 id = gTeamSel->cells[side][gTeamSel->side[side]->member[gTeamSel->side[side]->cur].row * 7 + i].id;
        MTexRes *res;
#ifdef PORT
        s32 zw = id == TS_ZW;

        if (zw) { /* (the CUSTOM tile: its own chip; the game sees the custom marker) */
            id = TS_CUSTOM;
        }
#endif

        gTeamSel->side[side]->chip[1][i] = gTeamSel->side[side]->chip[0][i];
        gTeamSel->side[side]->chip[0][i] = id;
        {
            s32 cid = (id >= 0 && (u32)(id + 1) < gTeamSel->chipPack[0]) ? id : TS_RANDOM;
            res = (MTexRes *)MPACK_AT(gTeamSel->chipPack, cid + 1);
        }
        gTeamSel->sideTex[side][18 + i] = gTeamSel->sideTex[side][slot[i]];
        gTeamSel->sideTex[side][slot[i]] = res->tex;
#ifdef PORT
        if (zw && PortTs_ZwChipTex(PORT_TS_ZW_MAX) != NULL) {
            gTeamSel->sideTex[side][slot[i]] = PortTs_ZwChipTex(PORT_TS_ZW_MAX);
        }
#endif
    }
}

/* The seven chips of a side's reel show the forms of the grid cell under the cursor. */
void TeamSel_SetGridFormChips(s32 side) {
    s32 slot[7] = { 8, 11, 12, 13, 14, 15, 16 };
    s32 i;

    for (i = 0; i < 7; i++) {
        s32 id;
        MTexRes *res;

        if (i < gTeamSel->cells[side][gTeamSel->side[side]->member[gTeamSel->side[side]->cur].col +
                                      gTeamSel->side[side]->member[gTeamSel->side[side]->cur].row * 7].formCount) {
            id = gTeamSel->cells[side][gTeamSel->side[side]->member[gTeamSel->side[side]->cur].col +
                                       gTeamSel->side[side]->member[gTeamSel->side[side]->cur].row * 7].form[i];
        } else {
            id = TS_EMPTY;
        }
        gTeamSel->side[side]->chip[1][i] = gTeamSel->side[side]->chip[0][i];
        gTeamSel->side[side]->chip[0][i] = id;
        {
            s32 cid = (id >= 0 && (u32)(id + 1) < gTeamSel->chipPack[0]) ? id : TS_RANDOM;
            res = (MTexRes *)MPACK_AT(gTeamSel->chipPack, cid + 1);
        }
        gTeamSel->sideTex[side][18 + i] = gTeamSel->sideTex[side][slot[i]];
        gTeamSel->sideTex[side][slot[i]] = res->tex;
    }
}

/* The seven chips of a side's reel show a row of the custom-character list. */
void TeamSel_SetCustomChips(s32 side) {
    s32 slot[7] = { 8, 11, 12, 13, 14, 15, 16 };
    s32 i;

    for (i = 0; i < 7; i++) {
        s32 id = gTeamSel->custom[side][i + gTeamSel->side[side]->member[gTeamSel->side[side]->cur].customRow * 7].id;
        MTexRes *res;

        gTeamSel->side[side]->chip[1][i] = gTeamSel->side[side]->chip[0][i];
        gTeamSel->side[side]->chip[0][i] = id;
        {
            s32 cid = (id >= 0 && (u32)(id + 1) < gTeamSel->chipPack[0]) ? id : TS_RANDOM;
            res = (MTexRes *)MPACK_AT(gTeamSel->chipPack, cid + 1);
        }
        gTeamSel->sideTex[side][18 + i] = gTeamSel->sideTex[side][slot[i]];
        gTeamSel->sideTex[side][slot[i]] = res->tex;
    }
}

/* The seven chips of a side's reel show the forms of the custom cell under the cursor. */
void TeamSel_SetFormChips(s32 side) {
    s32 slot[7] = { 8, 11, 12, 13, 14, 15, 16 };
    s32 i;

    for (i = 0; i < 7; i++) {
        s32 id;
        MTexRes *res;

        if (i < gTeamSel->custom[side][gTeamSel->side[side]->member[gTeamSel->side[side]->cur].customCol +
                                       gTeamSel->side[side]->member[gTeamSel->side[side]->cur].customRow * 7].formCount) {
            id = gTeamSel->custom[side][gTeamSel->side[side]->member[gTeamSel->side[side]->cur].customCol +
                                        gTeamSel->side[side]->member[gTeamSel->side[side]->cur].customRow * 7].form[i];
        } else {
            id = TS_EMPTY;
        }
        gTeamSel->side[side]->chip[1][i] = gTeamSel->side[side]->chip[0][i];
        gTeamSel->side[side]->chip[0][i] = id;
        {
            s32 cid = (id >= 0 && (u32)(id + 1) < gTeamSel->chipPack[0]) ? id : TS_RANDOM;
            res = (MTexRes *)MPACK_AT(gTeamSel->chipPack, cid + 1);
        }
        gTeamSel->sideTex[side][18 + i] = gTeamSel->sideTex[side][slot[i]];
        gTeamSel->sideTex[side][slot[i]] = res->tex;
    }
}

/* Puts the chips of a side's members on its team movie and, in a DP battle, adds up their cost. */
void TeamSel_SetTeamTex(s32 side) {
    s32 slot[5] = { 1, 4, 5, 6, 7 };
    s32 i;

    if (gTeamSel->battleType == 2) {
        gTeamSel->side[side]->cost = 0;
    }
    for (i = 0; i < 5; i++) {
        gTeamSel->teamTex[side][slot[i]] = NULL;
        if (i < gTeamSel->side[side]->memberCount) {
            s32 id = gTeamSel->side[side]->member[i].chara;
            s32 cid = (id >= 0 && (u32)(id + 1) < gTeamSel->chipPack[0]) ? id : TS_RANDOM;
            MTexRes *res = (MTexRes *)MPACK_AT(gTeamSel->chipPack, cid + 1);

            gTeamSel->teamTex[side][slot[i]] = res->tex;
#ifdef PORT
            {
                s32 sk = sTsMemberSkin[side][i], q;

                for (q = 0; sk >= 0 && q < sTsZwCount; q++) { /* (a warrior: its own chip) */
                    if (sTsZwSkin[q] == sk && PortTs_ZwChipTex(q) != NULL) {
                        gTeamSel->teamTex[side][slot[i]] = PortTs_ZwChipTex(q);
                    }
                }
            }
#endif
            if (gTeamSel->battleType == 2) {
                gTeamSel->side[side]->cost += ChrTbl_GetCost(id);
            }
        }
    }
}

/* One step of the background loader of the two portraits. */
void TeamSel_UpdateFaceLoad(void) {
    MTexRes *res;

#ifdef PORT
    if(practicePick) {
        s32 i;
        /* The battle owns the asynchronous request queue. Portraits have
           their own synchronous handle and must never cancel a fighter load. */
        for(i=0;i<2;i++)if(gTeamSel->side[i]->flags&TEAMSEL_SIDE_FACE_CHANGE) {
            s32 id=gTeamSel->side[i]->chara;
            if(id>=0) {
#ifdef DRAGONRAGE_BTBR
                extern int Btbr_PortraitFile(int chara, int costume);
                s32 cur = gTeamSel->side[i]->cur;
                s32 cos = (cur >= 0 && cur < TS_MEMBER_MAX) ? gTeamSel->side[i]->member[cur].color : 0;
                File_LoadSync(Btbr_PortraitFile(id, cos), gTeamSel->faceFile[i], 0x20000);
#else
                File_LoadSync(id+TS_FACE_FILE,gTeamSel->faceFile[i],0x16800);
#endif
                Sprite_Unpack(gTeamSel->faceFile[i],gTeamSel->faceRes[i],NULL);
                res=gTeamSel->faceRes[i];Res_RelocateOffsets(&res,res,res);
                gTeamSel->tex[i?22:23]=MTEX(res,0);
                gTeamSel->side[i]->flags&=~TEAMSEL_SIDE_NO_FACE;
            } else gTeamSel->side[i]->flags|=TEAMSEL_SIDE_NO_FACE;
            gTeamSel->side[i]->flags&=~TEAMSEL_SIDE_FACE_CHANGE;
            gTeamSel->side[i]->flags|=TEAMSEL_SIDE_FACE_READY;
        }
        gTeamSel->faceState=TEAMSEL_LOAD_IDLE;return;
    }
#endif

    switch (gTeamSel->faceState) {
    case TEAMSEL_LOAD_ABORT:
        if (gTeamSel->side[gTeamSel->faceSide ^ 1]->flags & TEAMSEL_SIDE_FACE_CHANGE) {
            gTeamSel->faceSide ^= 1;
        }
        gTeamSel->faceState = TEAMSEL_LOAD_RESTART;
        break;
    case TEAMSEL_LOAD_RESTART:
        if (gTeamSel->side[gTeamSel->faceSide]->flags & TEAMSEL_SIDE_FACE_CHANGE) {
            gTeamSel->side[gTeamSel->faceSide]->flags ^= TEAMSEL_SIDE_FACE_CHANGE;
        }
        gTeamSel->faceState = TEAMSEL_LOAD_REQUEST;
        break;
    case TEAMSEL_LOAD_REQUEST:
        File_CancelRequests();
        if (gTeamSel->side[gTeamSel->faceSide]->chara < 0) {
            gTeamSel->side[gTeamSel->faceSide]->flags |= TEAMSEL_SIDE_NO_FACE;
            gTeamSel->side[gTeamSel->faceSide]->flags |= TEAMSEL_SIDE_FACE_READY;
            if (gTeamSel->side[gTeamSel->faceSide ^ 1]->flags & TEAMSEL_SIDE_FACE_CHANGE) {
                gTeamSel->faceSide ^= 1;
                gTeamSel->faceState = TEAMSEL_LOAD_RESTART;
            } else {
                gTeamSel->faceState = TEAMSEL_LOAD_IDLE;
            }
        } else {
#ifdef DRAGONRAGE_BTBR
            {
                extern int Btbr_PortraitFile(int chara, int costume);
                TeamSelSide *fs = gTeamSel->side[gTeamSel->faceSide];
                s32 cos = (fs->cur >= 0 && fs->cur < TS_MEMBER_MAX) ? fs->member[fs->cur].color : 0;
                File_Request(Btbr_PortraitFile(fs->chara, cos),
                             gTeamSel->faceFile[gTeamSel->faceSide], 0x20000);
            }
#elif defined(PORT)
            {
                TeamSelSide *fs = gTeamSel->side[gTeamSel->faceSide];
                s32 sk = fs->state == PORT_TS_ZW ? sTsZwHover[gTeamSel->faceSide] : sTsZwPick[gTeamSel->faceSide];

                if (sk < 0 && fs->cur >= 0 && fs->cur < 5 && fs->state == TEAMSEL_ST_TEAM) {
                    sk = sTsMemberSkin[gTeamSel->faceSide][fs->cur];
                } else if (sk < 0 && fs->cur == TS_CUR_MENU && fs->state == TEAMSEL_ST_TEAM) {
                    sk = sTsMemberSkin[gTeamSel->faceSide][0];
                }
                File_Request(sk >= 0 ? Port_SkinFile(fs->chara, PORT_SKIN_CODE(sk, 0), 10, 0) : fs->chara + TS_FACE_FILE,
                             gTeamSel->faceFile[gTeamSel->faceSide], 0x16800);
            }
#else
            File_Request(gTeamSel->side[gTeamSel->faceSide]->chara + TS_FACE_FILE,
                         gTeamSel->faceFile[gTeamSel->faceSide], 0x16800);
#endif
            gTeamSel->faceState = TEAMSEL_LOAD_READ;
        }
        break;
    case TEAMSEL_LOAD_READ:
        if (File_UpdateRequests()) {
            gTeamSel->faceState = TEAMSEL_LOAD_UNPACK;
        }
        break;
    case TEAMSEL_LOAD_UNPACK:
        Sprite_Unpack(gTeamSel->faceFile[gTeamSel->faceSide], gTeamSel->faceRes[gTeamSel->faceSide], NULL);
        res = gTeamSel->faceRes[gTeamSel->faceSide];
        Res_RelocateOffsets(&res, res, res);
        if (gTeamSel->faceSide == 0) {
            gTeamSel->tex[23] = MTEX(res, 0);
        } else {
            gTeamSel->tex[22] = MTEX(res, 0);
        }
        gTeamSel->side[gTeamSel->faceSide]->flags |= TEAMSEL_SIDE_FACE_READY;
        if (gTeamSel->side[gTeamSel->faceSide ^ 1]->flags & TEAMSEL_SIDE_FACE_CHANGE) {
            gTeamSel->faceSide ^= 1;
            gTeamSel->faceState = TEAMSEL_LOAD_RESTART;
        } else {
            gTeamSel->faceState = TEAMSEL_LOAD_IDLE;
        }
        break;
    case TEAMSEL_LOAD_IDLE:
        if (gTeamSel->stageState != TEAMSEL_LOAD_IDLE) {
            break;
        }
        if (gTeamSel->side[0]->flags & TEAMSEL_SIDE_FACE_CHANGE) {
            gTeamSel->tex[23] = NULL;
            gTeamSel->faceSide = 0;
            gTeamSel->faceState = TEAMSEL_LOAD_RESTART;
        } else if (gTeamSel->side[1]->flags & TEAMSEL_SIDE_FACE_CHANGE) {
            gTeamSel->tex[22] = NULL;
            gTeamSel->faceSide = 1;
            gTeamSel->faceState = TEAMSEL_LOAD_RESTART;
        }
        break;
    }
}

/* A side's character changed: hide its portrait, or abort its load in progress, and ask for the new one. */
void TeamSel_RequestFace(s32 side) {
    if (gTeamSel->side[side]->flags & TEAMSEL_SIDE_FACE_READY) {
        gTeamSel->side[side]->flags ^= TEAMSEL_SIDE_FACE_READY;
    } else if (gTeamSel->faceSide == side) {
        gTeamSel->faceState = TEAMSEL_LOAD_ABORT;
    }
    if (gTeamSel->side[side]->flags & TEAMSEL_SIDE_NO_FACE) {
        gTeamSel->side[side]->flags ^= TEAMSEL_SIDE_NO_FACE;
    }
    gTeamSel->side[side]->flags |= TEAMSEL_SIDE_FACE_CHANGE;
}

/* One step of the background loader of the stage picture. */
void TeamSel_UpdateStageLoad(void) {
    MTexRes *res;

    switch (gTeamSel->stageState) {
    case TEAMSEL_LOAD_ABORT:
        gTeamSel->stageState = TEAMSEL_LOAD_RESTART;
        break;
    case TEAMSEL_LOAD_RESTART:
        if (gTeamSel->flags & TEAMSEL_STAGE_CHANGE) {
            gTeamSel->flags ^= TEAMSEL_STAGE_CHANGE;
        }
        gTeamSel->stageState = TEAMSEL_LOAD_REQUEST;
        break;
    case TEAMSEL_LOAD_REQUEST:
        File_CancelRequests();
#ifdef PORT
        File_Request(TS_STAGE_PICTURE(gTeamSel->stage->stage), gTeamSel->stageFile, 0x3B800);
#else
        File_Request(gTeamSel->stage->stage + TS_STAGE_FILE, gTeamSel->stageFile, 0x3B800);
#endif
        gTeamSel->stageState = TEAMSEL_LOAD_READ;
        break;
    case TEAMSEL_LOAD_READ:
        if (File_UpdateRequests()) {
            gTeamSel->stageState = TEAMSEL_LOAD_UNPACK;
        }
        break;
    case TEAMSEL_LOAD_UNPACK:
        Sprite_Unpack(gTeamSel->stageFile, gTeamSel->stageRes[gTeamSel->stageBuf], NULL);
        res = gTeamSel->stageRes[gTeamSel->stageBuf];
        Res_RelocateOffsets(&res, res, res);
        gTeamSel->bg[0] = res;
        gTeamSel->stageBuf ^= 1;
        gTeamSel->flags |= TEAMSEL_STAGE_READY;
        gTeamSel->stageState = TEAMSEL_LOAD_IDLE;
        break;
    case TEAMSEL_LOAD_IDLE:
        if (gTeamSel->faceState != TEAMSEL_LOAD_IDLE) {
            break;
        }
        if (gTeamSel->flags & TEAMSEL_STAGE_CHANGE) {
            gTeamSel->stageState = TEAMSEL_LOAD_RESTART;
        }
        break;
    }
}

/* The stage under the cursor changed: start the cross fade, or abort a load in progress, and ask for the new picture. */
void TeamSel_RequestStage(void) {
    if (gTeamSel->flags & TEAMSEL_STAGE_READY) {
        gTeamSel->flags ^= TEAMSEL_STAGE_READY;
    } else {
        gTeamSel->stageState = TEAMSEL_LOAD_ABORT;
    }
    gTeamSel->flags |= TEAMSEL_STAGE_CHANGE;
    gTeamSel->bg[0] = gTeamSel->stageRes[gTeamSel->stageBuf];
    gTeamSel->bg[1] = gTeamSel->stageRes[gTeamSel->stageBuf ^ 1];
}

/* Sends the clip of one chip or plate of a movie to a label; `kind` says which clip and from which cursor. */
void TeamSel_ClipGoto(s32 flash, s32 side, s32 kind, char *label) {
    MFlashRef ref;
    char name[64];
    MFlash *f = &gTeamSel->flash[flash];

    switch (kind) {
    case TEAMSEL_CLIP_CHIP:
        sprintf(name, "mc_chara_chip_%03d", gTeamSel->side[side]->member[gTeamSel->side[side]->cur].col);
        break;
    case TEAMSEL_CLIP_FORM_CHIP:
        sprintf(name, "mc_chara_chip_%03d", gTeamSel->side[side]->member[gTeamSel->side[side]->cur].form);
        break;
    case TEAMSEL_CLIP_CUSTOM_PLATE:
        sprintf(name, "mc_custom_plate_%d", gTeamSel->side[side]->member[gTeamSel->side[side]->cur].plate + 1);
        break;
    case TEAMSEL_CLIP_COLOR_PLATE:
        sprintf(name, "mc_color_plate_%d", gTeamSel->side[side]->member[gTeamSel->side[side]->cur].color + 1);
#ifdef DRAGONRAGE_BTBR
        Flash_FindLabel(f, NULL, name, &ref);
        if (ref.id < 0) {
            strcpy(name, "mc_color_plate_1");
        }
#endif
        break;
    case TEAMSEL_CLIP_TEAM:
        switch (gTeamSel->side[side]->cur) {
        case TS_MEMBER_MAX:
            sprintf(name, "mc_menu_plate");
            break;
        default:
            sprintf(name, "mc_team_%d", gTeamSel->side[side]->cur);
            break;
        }
        break;
    case TEAMSEL_CLIP_CUSTOM_CHIP:
        sprintf(name, "mc_chara_chip_%03d", gTeamSel->side[side]->member[gTeamSel->side[side]->cur].customCol);
        break;
    case TEAMSEL_CLIP_STAGE_CHIP:
        if (gTeamSel->stage->col == 6) {
            sprintf(name, "mc_bgm_now");
        } else {
            sprintf(name, "mc_map_chip_%02d", gTeamSel->stage->col);
        }
        break;
    case 3:
    case 10:
        return;
    case 4:
    case 8:
    default:
        /* original oddity: these kinds go on with `name` never written */
        break;
    }
    Flash_FindLabel(f, NULL, name, &ref);
    Flash_ClipGotoLabel(f, &ref, label);
}

#define TS_RES(n) \
    res = (MTexRes *)MPACK_AT(gTeamSel->res, n); \
    Res_RelocateOffsets(&res, res, res)

/* Loads and unpacks the screen (section `section` of archive 5), builds the grids and restores the last choices. */
void TeamSel_Init(s32 section) {
    MTexRes *res = NULL;
    s32 i;
    s32 j;

    gTeamSel = Heap_Alloc(sizeof(TeamSel), 0x20, 0, 2);
    memset(gTeamSel, 0, sizeof(TeamSel));
    gTeamSel->pack = (u32 *)MPACK_AT(gMenuArc5, section);
    gTeamSel->res = Sprite_Unpack(gTeamSel->pack, NULL, NULL);
    TS_RES(47);
    gTeamSel->tex[0] = MTEX(res, 0);
    TS_RES(1);
    gTeamSel->tex[17] = MTEX(res, 0);
    gTeamSel->tex[16] = MTEX(res, 1);
    TS_RES(2);
    gTeamSel->tex[18] = MTEX(res, 1);
    TS_RES(3);
    gTeamSel->tex[20] = MTEX(res, 0);
    TS_RES(4);
    gTeamSel->tex[19] = MTEX(res, 0);
    TS_RES(5);
    gTeamSel->tex[9] = MTEX(res, 0);
    gTeamSel->tex[40] = MTEX(res, 1);
    if (gTsProgress->players == 1) {
        TS_RES(50);
        gTeamSel->tex[10] = MTEX(res, 0);
    }
    TS_RES(6);
    gTeamSel->tex[39] = MTEX(res, 0);
    TS_RES(7);
    gTeamSel->tex[38] = MTEX(res, 0);
    TS_RES(8);
    gTeamSel->tex[2] = MTEX(res, 1);
    gTeamSel->tex[4] = MTEX(res, 2);
    gTeamSel->tex[5] = MTEX(res, 4);
    gTeamSel->tex[6] = MTEX(res, 3);
    TS_RES(9);
    gTeamSel->tex[3] = MTEX(res, 1);
    gTeamSel->tex[1] = MTEX(res, 0);
    TS_RES(10);
    gTeamSel->tex[21] = MTEX(res, 0);
    TS_RES(11);
    gTeamSel->tex[24] = MTEX(res, 0);
    gTeamSel->tex[26] = MTEX(res, 1);
    gTeamSel->tex[25] = MTEX(res, 2);
    gTeamSel->tex[27] = MTEX(res, 3);
    TS_RES(12);
    gTeamSel->tex[47] = MTEX(res, 0);
    gTeamSel->tex[48] = MTEX(res, 1);
    if (gTsProgress->battleType == 2) {
        TS_RES(13);
        gTeamSel->tex[28] = MTEX(res, 0);
        gTeamSel->tex[31] = MTEX(res, 1);
        TS_RES(14);
        gTeamSel->tex[29] = MTEX(res, 0);
        gTeamSel->tex[30] = MTEX(res, 1);
    }
    Flash_Create(&gTeamSel->flash[0], MPACK_AT(gTeamSel->res, 15), gTeamSel->tex);
    Flash_Play(&gTeamSel->flash[0], 1);
    if (gTsProgress->battleType == 2) {
        TS_RES(16);
        gTeamSel->sideTex[0][9] = MTEX(res, 2);
        gTeamSel->sideTex[1][9] = MTEX(res, 2);
        gTeamSel->teamTex[0][2] = MTEX(res, 2);
        gTeamSel->teamTex[1][2] = MTEX(res, 2);
    }
    TS_RES(17);
    gTeamSel->sideTex[0][0] = MTEX(res, 0);
    gTeamSel->sideTex[0][2] = MTEX(res, 1);
    TS_RES(18);
    gTeamSel->sideTex[1][0] = MTEX(res, 0);
    gTeamSel->sideTex[1][2] = MTEX(res, 1);
    TS_RES(19);
    gTeamSel->sideTex[0][1] = MTEX(res, 1);
    gTeamSel->sideTex[0][4] = MTEX(res, 2);
    gTeamSel->sideTex[0][5] = MTEX(res, 4);
    gTeamSel->sideTex[0][6] = MTEX(res, 3);
    TS_RES(20);
    gTeamSel->sideTex[1][1] = MTEX(res, 1);
    gTeamSel->sideTex[1][4] = MTEX(res, 2);
    gTeamSel->sideTex[1][5] = MTEX(res, 4);
    gTeamSel->sideTex[1][6] = MTEX(res, 3);
    TS_RES(21);
    gTeamSel->sideTex[0][7] = MTEX(res, 0);
    gTeamSel->sideTex[1][7] = MTEX(res, 0);
    gTeamSel->tex[7] = MTEX(res, 0);
    TS_RES(22);
    gTeamSel->sideTex[0][3] = MTEX(res, 0);
    gTeamSel->sideTex[1][3] = MTEX(res, 0);
    TS_RES(23);
    gTeamSel->sideTex[0][10] = MTEX(res, 0);
    gTeamSel->sideTex[0][17] = MTEX(res, 1);
    gTeamSel->sideTex[1][10] = MTEX(res, 0);
    gTeamSel->sideTex[1][17] = MTEX(res, 1);
    gTeamSel->plateTex[0][4] = MTEX(res, 1);
    gTeamSel->plateTex[1][4] = MTEX(res, 1);
    gTeamSel->teamTex[0][3] = MTEX(res, 0);
    gTeamSel->teamTex[1][3] = MTEX(res, 0);
    Flash_Create(&gTeamSel->flash[3], MPACK_AT(gTeamSel->res, 24), gTeamSel->sideTex[0]);
    Flash_Play(&gTeamSel->flash[3], 1);
    Flash_Create(&gTeamSel->flash[4], MPACK_AT(gTeamSel->res, 25), gTeamSel->sideTex[1]);
    Flash_Play(&gTeamSel->flash[4], 1);
    TS_RES(48);
    gTeamSel->plateTex[0][9] = MTEX(res, 0);
    gTeamSel->plateTex[0][0] = MTEX(res, 1);
    TS_RES(49);
    gTeamSel->plateTex[1][9] = MTEX(res, 0);
    gTeamSel->plateTex[1][0] = MTEX(res, 1);
    TS_RES(26);
    gTeamSel->plateTex[0][7] = MTEX(res, 0);
    gTeamSel->plateTex[0][3] = MTEX(res, 1);
    TS_RES(27);
    gTeamSel->plateTex[1][7] = MTEX(res, 0);
    gTeamSel->plateTex[1][3] = MTEX(res, 1);
    TS_RES(28);
    gTeamSel->plateTex[0][2] = MTEX(res, 0);
    gTeamSel->plateTex[0][5] = MTEX(res, 1);
    gTeamSel->plateTex[1][2] = MTEX(res, 0);
    gTeamSel->plateTex[1][5] = MTEX(res, 1);
    TS_RES(29);
    gTeamSel->plateTex[0][6] = MTEX(res, 0);
    gTeamSel->plateTex[0][8] = MTEX(res, 1);
    gTeamSel->plateTex[1][6] = MTEX(res, 0);
    gTeamSel->plateTex[1][8] = MTEX(res, 1);
    TS_RES(30);
    gTeamSel->plateTex[0][10] = MTEX(res, 0);
    gTeamSel->plateTex[0][1] = MTEX(res, 1);
    TS_RES(31);
    gTeamSel->plateTex[1][10] = MTEX(res, 0);
    gTeamSel->plateTex[1][1] = MTEX(res, 1);
    Flash_Create(&gTeamSel->flash[5], MPACK_AT(gTeamSel->res, 32), gTeamSel->plateTex[0]);
    Flash_Play(&gTeamSel->flash[5], 1);
    Flash_Create(&gTeamSel->flash[6], MPACK_AT(gTeamSel->res, 33), gTeamSel->plateTex[1]);
    Flash_Play(&gTeamSel->flash[6], 1);
    TS_RES(34);
    gTeamSel->teamTex[0][0] = MTEX(res, 0);
    gTeamSel->teamTex[1][0] = MTEX(res, 0);
    TS_RES(35);
    gTeamSel->teamTex[0][8] = MTEX(res, 0);
    gTeamSel->teamTex[0][11] = MTEX(res, 1);
    gTeamSel->teamTex[0][10] = MTEX(res, 2);
    gTeamSel->teamTex[1][8] = MTEX(res, 0);
    gTeamSel->teamTex[1][11] = MTEX(res, 1);
    gTeamSel->teamTex[1][10] = MTEX(res, 2);
    TS_RES(36);
    gTeamSel->teamTex[0][9] = MTEX(res, 0);
    gTeamSel->teamTex[0][12] = MTEX(res, 1);
    gTeamSel->teamTex[1][9] = MTEX(res, 0);
    gTeamSel->teamTex[1][12] = MTEX(res, 1);
    Flash_Create(&gTeamSel->flash[1], MPACK_AT(gTeamSel->res, 37), gTeamSel->teamTex[0]);
    Flash_Play(&gTeamSel->flash[1], 1);
    Flash_Create(&gTeamSel->flash[2], MPACK_AT(gTeamSel->res, 38), gTeamSel->teamTex[1]);
    Flash_Play(&gTeamSel->flash[2], 1);
    {
        void *panel = MPACK_AT(gTeamSel->res, 53);

        ItemPanel_Init(panel, 0);
        ItemPanel_Init(panel, 1);
    }
    ItemHelp_Init(MPACK_AT(gTeamSel->res, 51));
    TS_RES(55);
    IconWin_Init(MPACK_AT(gTeamSel->res, 54), res);
    gTeamSel->unk3EA0 = MPACK_AT(gCommonRes->data[2], 2);
    gTeamSel->nameText = MPACK_AT(gTeamSel->res, 43);
    gTeamSel->formText = MPACK_AT(gTeamSel->res, 44);
    gTeamSel->chipPack = (u32 *)MPACK_AT(gTeamSel->res, 45);
#ifdef DRAGONRAGE_BTBR
    {
        s32 chipLimit = (s32)gTeamSel->chipPack[0];
        if (chipLimit > 256) { chipLimit = 256; }
        for (i = 0; i < chipLimit; i++) {
            res = (MTexRes *)MPACK_AT(gTeamSel->chipPack, i + 1);
            Res_RelocateOffsets(&res, res, res);
        }
    }
#else
    for (i = 0; i < (PortGame_IsBT4() ? 250 : TS_CELL_MAX); i++) {
        res = (MTexRes *)MPACK_AT(gTeamSel->chipPack, i + 1);
        Res_RelocateOffsets(&res, res, res);
    }
#endif
#ifdef PORT
    {
        extern void PortMods_PatchSelect(void *names, void *forms, u32 *chips);

        PortMods_PatchSelect(gTeamSel->nameText, gTeamSel->formText, gTeamSel->chipPack); /* the mods' names and faces */
    }
#endif
    gTeamSel->stagePack = (u32 *)MPACK_AT(gTeamSel->res, 46);
#ifdef DRAGONRAGE_BTBR
    {
        s32 stgLim = (s32)gTeamSel->stagePack[0];
        if (stgLim > 128) stgLim = 128;
        for (i = 0; i < stgLim; i++) {
            res = (MTexRes *)MPACK_AT(gTeamSel->stagePack, i + 1);
            Res_RelocateOffsets(&res, res, res);
        }
    }
#else
    for (i = 0; i < (PortGame_IsBT4() ? 99 : 38); i++) {
        res = (MTexRes *)MPACK_AT(gTeamSel->stagePack, i + 1);
        Res_RelocateOffsets(&res, res, res);
    }
#endif
    gTeamSel->stageIds = (s32 *)(MPACK_AT(gTeamSel->res, 39) + 0x10);
    gTeamSel->stageCount = TS_PACK_WORD(gTeamSel->res, 39);
    StgGrid_ApplyUnlocks(&gTeamSel->stageCount, gTeamSel->stageIds);
#ifdef PORT
    {
        /* PC build: the stages added from outside the disc, after the disc's, as in the duel's select (menu_c_e.c,
           which has the notes; this screen's list had been left without them: they were not offered in team and
           DP battles). After the save's unlocks; nothing of them is looked up in the save or written to it. Not in
           an online session. The list is ours, with whole rows: the reel reads rows of six. */
        extern int gPortStageReplaceCount, gPortReplaceOld[16], gPortReplaceNew[16];
        extern int Port_NetSession(void); /* port/src/gs/net.c */
        static s32 sAllIds[132];
        s32 extra = (Port_NetSession() || PortGame_IsBT4()) ? 0 : gPortExtraStageCount;
        s32 swaps = (Port_NetSession() || PortGame_IsBT4()) ? 0 : gPortStageReplaceCount;
        s32 n = gTeamSel->stageCount, k, r;
        sPortStageRows = TS_STAGE_COLS;
        sPortStagesAdded = extra > 0 || swaps > 0 || PortGame_IsBT4();
        if (extra > 0 || swaps > 0 || PortGame_IsBT4()) {
            if (n > 126) {
                n = 126;
            }
            for (k = 0; k < 132; k++) {
                sAllIds[k] = k < n ? gTeamSel->stageIds[k] : STGGRID_ID_EMPTY;
            }
            for (k = 0; k < extra && n < 126; k++) {
                sAllIds[n++] = (s32)gPortExtraStages[k];
            }
            for (r = 0; r < swaps; r++) {
                for (k = 0; k < n; k++) {
                    if (sAllIds[k] == gPortReplaceOld[r]) {
                        sAllIds[k] = (s32)gPortReplaceNew[r];
                        break;
                    }
                }
            }
            gTeamSel->stageIds = sAllIds;
            gTeamSel->stageCount = n;
            sPortStageRows = (n + TS_STAGE_COLS - 1) / TS_STAGE_COLS;
            if (sPortStageRows < TS_STAGE_COLS) {
                sPortStageRows = TS_STAGE_COLS;
            }
        }
    }
#endif
    gTeamSel->bgmIds = (s32 *)(MPACK_AT(gTeamSel->res, 56) + 0x10);
    gTeamSel->bgmCount = TS_PACK_WORD(gTeamSel->res, 56);
    BgmList_ApplyUnlocks(&gTeamSel->bgmCount, gTeamSel->bgmIds);
    /* the last four entries of the list are not offered; the last one kept becomes "random" */
#ifdef PORT
    if (!PortGame_IsBT4())
#endif
    {
    gTeamSel->bgmCount -= 4;
    gTeamSel->bgmIds[gTeamSel->bgmCount - 1] = TS_BGM_RANDOM;
    }
#ifdef PORT
    {
        /* PC build: the tracks added from outside the disc, after the disc's and before the "random" entry, as in
           the duel's select (menu_c_e.c; this screen's list had been left without them: they were not offered in
           team and DP battles). After the save's unlocks have been applied to the disc's list; nothing is looked up
           in the save or written to it. Not in an online session: both players must have the same list. */
        extern int Port_NetSession(void); /* port/src/gs/net.c */
        extern void Port_NameFontSheets(int stage, int song, int songLit);
        s32 added;
        PortSongs_Refresh(); /* songs converted from MP3 since the start join the list here (port/src/plat_songs.c) */
        added = (Port_NetSession() || PortGame_IsBT4()) ? 0 : gPortSongCount;
        sPortSongsAdded = 0;
        Port_NameFontSheets((int)(u32)gTeamSel->tex[39], (int)(u32)gTeamSel->tex[19], (int)(u32)gTeamSel->tex[20]);
        if (added > 0) {
            static s32 sBgmIds[72];
            s32 n = gTeamSel->bgmCount, k, last = gTeamSel->bgmIds[n - 1];
            if (n > 30) {
                n = 30;
            }
            if (added > PORT_SONG_MAX) {
                added = PORT_SONG_MAX;
            }
            for (k = 0; k < n - 1; k++) {
                sBgmIds[k] = gTeamSel->bgmIds[k];
            }
            for (k = 0; k < added; k++) {
                sBgmIds[n - 1 + k] = gPortSongOffsets[k];
            }
            n = n - 1 + added + 1;
            sBgmIds[n - 1] = last; /* the "random" entry stays last */
            gTeamSel->bgmIds = sBgmIds;
            gTeamSel->bgmCount = n;
            sPortSongsAdded = 1;
        }
    }
#endif
    gTeamSel->cells[0] = (TsCell *)(MPACK_AT(gTeamSel->res, 42) + 0x10);
    gTeamSel->masterCount[0] = TS_PACK_WORD(gTeamSel->res, 42);
    gTeamSel->cells[1] = gTeamSel->cells[0];
    gTeamSel->masterCount[1] = gTeamSel->masterCount[0];
    for (i = 0; i < TEAMSEL_SIDES; i++) {
        s32 cols = TS_COLS;

        ChrGrid_Build(&gTeamSel->cellCount[i], gTeamSel->grid[i], &gTeamSel->masterCount[i], gTeamSel->cells[i],
                      &gTeamSel->customCount[i], gTeamSel->custom[i]);
        gTeamSel->masterCount[i] = gTeamSel->cellCount[i];
        gTeamSel->cells[i] = gTeamSel->grid[i];
#ifdef PORT
        if (i == 0) {
            PortTs_ZwLoad();
        }
        if (sTsZwCount > 0 && gTeamSel->cellCount[i] > 0) { /* the CUSTOM tile: in the first empty place, else a row of its own */
            s32 c, at = -1;

            for (c = 0; c < gTeamSel->cellCount[i]; c++) {
                if (gTeamSel->grid[i][c].id == TS_EMPTY) {
                    at = c;
                    break;
                }
            }
            if (at < 0 && gTeamSel->cellCount[i] + 7 <= (s32)(sizeof(gTeamSel->grid[i]) / sizeof(gTeamSel->grid[i][0]))) {
                at = gTeamSel->cellCount[i];
                for (c = 0; c < 7; c++) {
                    gTeamSel->grid[i][at + c].id = TS_EMPTY;
                    gTeamSel->grid[i][at + c].formCount = 0;
                }
                gTeamSel->cellCount[i] += 7;
                gTeamSel->masterCount[i] = gTeamSel->cellCount[i];
            }
            if (at >= 0) {
                gTeamSel->grid[i][at].id = TS_ZW;
                gTeamSel->grid[i][at].formCount = 0;
            }
        }
#endif
        gTeamSel->rows[i] = gTeamSel->masterCount[i] / cols;
        if (gTeamSel->masterCount[i] % cols) {
            gTeamSel->rows[i]++;
        }
    }
#ifdef DRAGONRAGE_BTBR
    gTeamSel->faceFile[0] = Heap_Alloc(0x20000, 0x40, 0, 2);
    gTeamSel->faceFile[1] = Heap_Alloc(0x20000, 0x40, 0, 2);
    gTeamSel->faceRes[0] = Heap_Alloc(0x28000, 0x20, 0, 2);
    gTeamSel->faceRes[1] = Heap_Alloc(0x28000, 0x20, 0, 2);
#else
    gTeamSel->faceFile[0] = Heap_Alloc(0x16800, 0x40, 0, 2);
    gTeamSel->faceFile[1] = Heap_Alloc(0x16800, 0x40, 0, 2);
    gTeamSel->faceRes[0] = Heap_Alloc(0x20800, 0x20, 0, 2);
    gTeamSel->faceRes[1] = Heap_Alloc(0x20800, 0x20, 0, 2);
#endif
    gTeamSel->stageFile = Heap_Alloc(0x3B800, 0x40, 0, 2);
    gTeamSel->stageRes[0] = Heap_Alloc(0x43000, 0x20, 0, 2);
    gTeamSel->stageRes[1] = Heap_Alloc(0x43000, 0x20, 0, 2);
    gTeamSel->side[0] = &gTeamSel->sideData[0];
    gTeamSel->side[1] = &gTeamSel->sideData[1];
    gTeamSel->stage = &gTeamSel->stageData;
    *(TsTeam *)gTeamSel->side[0] = gTsProgress->team[0];
    *(TsTeam *)gTeamSel->side[1] = gTsProgress->team[1];
    gTeamSel->players = gTsProgress->players;
    gTeamSel->battleType = gTsProgress->battleType;
    gTeamSel->dpLevel = gTsProgress->dpLevel;
    {
        /* two variables are needed to match: the original leaves a dead `li 6` beside the divisor */
        s32 cols = TS_STAGE_COLS;
        s32 rows = TS_STAGE_COLS;

        gTeamSel->stage->col = gTsProgress->stageCell % cols;
        gTeamSel->stage->row = gTsProgress->stageCell / rows;
    }
    if(TagSession_Selected() && TagSession_Mode()==TAG_MODE_GAUNTLET)
        gTsProgress->bgm=TagSession_Music();
    for (i = 0; i < gTeamSel->bgmCount; i++) {
        if (gTeamSel->bgmIds[i] == gTsProgress->bgm) {
            gTeamSel->stage->bgmCursor = i;
            if(TagSession_Selected() && TagSession_Mode()==TAG_MODE_GAUNTLET)break;
        }
    }
    gTeamSel->faceState = TEAMSEL_LOAD_IDLE;
    if (gTeamSel->battleType == 2) {
        switch (gTeamSel->dpLevel) {
        case 0:
            gTeamSel->dpMax = 10;
            break;
        case 1:
            gTeamSel->dpMax = 15;
            break;
        case 2:
            gTeamSel->dpMax = 20;
            break;
        }
    }
    /* a remembered cursor on a cell that cannot be chosen any more goes back to column `side`, row 0 */
    for (i = 0; i < TEAMSEL_SIDES; i++) {
        for (j = 0; j < TS_MEMBER_MAX; j++) {
            if (!ChrGrid_IsSelectable(gTeamSel->cells[i], gTeamSel->side[i]->member[j].col +
                                                           gTeamSel->side[i]->member[j].row * TS_COLS)) {
                memset(&gTeamSel->side[i]->member[j], 0, sizeof(TsMember));
                gTeamSel->side[i]->member[j].col = i;
                gTsProgress->team[i].member[j] = gTeamSel->side[i]->member[j];
            }
        }
    }
    if (gTsProgress->stageCell < 0 || gTsProgress->stageCell >= gTeamSel->stageCount || !StgGrid_IsSelectable(gTeamSel->stageIds, gTsProgress->stageCell)) {
        gTsProgress->stageCell = 0;
        gTeamSel->stage->col = 0;
        gTeamSel->stage->row = 0;
    }
    TeamSel_SetChips(0);
    TeamSel_SetChips(1);
    TeamSel_SetStageChips();
    gTeamSel->side[0]->chara = gTeamSel->side[0]->chip[0][gTeamSel->side[0]->member[gTeamSel->side[0]->cur].col];
    gTeamSel->side[1]->chara = gTeamSel->side[1]->chip[0][gTeamSel->side[1]->member[gTeamSel->side[1]->cur].col];
    gTeamSel->stage->stage = gTeamSel->stageIds[gTeamSel->stage->row * TS_STAGE_COLS + gTeamSel->stage->col];
    gTeamSel->stage->bgm = gTeamSel->stage->bgmCursor;
    for (i = 0; i < TEAMSEL_SIDES; i++) {
        for (j = 0; j < TS_MEMBER_MAX; j++) {
            gTeamSel->side[i]->member[j].chara = -1;
        }
    }
#ifdef PORT
    if(TagSession_Selected()) {
        for(i=0;i<2;i++) {
            s32 n=tagRememberedCount[i];
            if(n>TagSession_Size(i)) n=TagSession_Size(i);
            for(j=0;j<n;j++) gTeamSel->side[i]->member[j]=tagRemembered[i].member[j];
            gTeamSel->side[i]->memberCount=n;
            TeamSel_SetTeamTex(i);
        }
        tagSelector=TagSession_Owner(0,0);
        if(TagSession_Mode()==TAG_MODE_GAUNTLET) {
            /* The gauntlet owns the opposing roster. Stage selection still
               belongs to the original Team Battle screen. */
            gTeamSel->side[1]->memberCount=TagChallenge_FirstCount();
            for(j=0;j<gTeamSel->side[1]->memberCount;j++) {
                gTeamSel->side[1]->member[j].chara=TagChallenge_FirstFighter(j,0);
                gTeamSel->side[1]->member[j].color=TagChallenge_FirstFighter(j,1);
                memset(&gTeamSel->side[1]->member[j].items,0,sizeof(gTeamSel->side[1]->member[j].items));
            }
            gTeamSel->side[1]->chara=TagChallenge_FirstFighter(0,0);
            TeamSel_SetTeamTex(1);
            gTeamSel->side[1]->state=TEAMSEL_ST_DONE;
        }
        if(TagSession_Mode()==TAG_MODE_TOURNAMENT) {
            gTeamSel->side[1]->memberCount=0;gTeamSel->side[1]->state=TEAMSEL_ST_DONE;
            TeamSel_SetTeamTex(1);gTeamSel->faceMask=1;
        }
        if(tagSelector<0) tagSelector=0;
        tagSelectionCommitted=0;
        {
            extern void Port_TagMenuTrace(s32,s32,s32,s32,s32,s32);
            Port_TagMenuTrace(48,tagRememberedCount[0],tagRememberedCount[1],
                tagSelector,TagSession_Players(),TagSession_Mode());
        }
    }
#endif
    for (i = 0; i < TEAMSEL_SIDES; i++) {
#ifdef DRAGONRAGE_BTBR
        {
            extern int Btbr_PortraitFile(int chara, int costume);
            s32 cur = gTeamSel->side[i]->cur;
            s32 cos = (cur >= 0 && cur < TS_MEMBER_MAX) ? gTeamSel->side[i]->member[cur].color : 0;
            File_LoadSync(Btbr_PortraitFile(gTeamSel->side[i]->chara, cos), gTeamSel->faceFile[i], 0x20000);
        }
#else
        File_LoadSync(gTeamSel->side[i]->chara + TS_FACE_FILE, gTeamSel->faceFile[i], 0x16800);
#endif
        Sprite_Unpack(gTeamSel->faceFile[i], gTeamSel->faceRes[i], NULL);
        res = gTeamSel->faceRes[i];
        Res_RelocateOffsets(&res, res, res);
        gTeamSel->tex[i ? 22 : 23] = MTEX(res, 0);
        gTeamSel->side[i]->flags |= TEAMSEL_SIDE_FACE_READY;
    }
#ifdef PORT
    File_LoadSync(TS_STAGE_PICTURE(gTeamSel->stage->stage), gTeamSel->stageFile, 0x3B800);
#else
    File_LoadSync(gTeamSel->stage->stage + TS_STAGE_FILE, gTeamSel->stageFile, 0x3B800);
#endif
    Sprite_Unpack(gTeamSel->stageFile, gTeamSel->stageRes[gTeamSel->stageBuf], NULL);
    res = gTeamSel->stageRes[gTeamSel->stageBuf];
    Res_RelocateOffsets(&res, res, res);
    gTeamSel->bg[0] = res;
    gTeamSel->bg[1] = res;
    gTeamSel->stageState = TEAMSEL_LOAD_IDLE;
    gTeamSel->flags |= TEAMSEL_STAGE_READY;
    gTeamSel->bgAlpha[0] = 0x80;
    gTeamSel->bgAlpha[1] = 0;
    gTeamSel->stageBuf = 1;
    if(practicePick) { /* Keep the practice arena's music playing. */ }
    else if (gTeamSel->bgmIds[gTeamSel->stage->bgm] == TS_BGM_RANDOM) {
        Bgm_Play(Rand_Range(9) + 0x10B1E);
    } else {
#ifdef PORT /* (a song added from outside the disc has a file id of its own) */
        Bgm_Play(PORT_BGM_FILE(gTeamSel->bgmIds[gTeamSel->stage->bgm]));
#else
        Bgm_Play(gTeamSel->bgmIds[gTeamSel->stage->bgm] + 0x10B16);
#endif
    }
    for (i = 0; i < TEAMSEL_SIDES; i++) {
        TextBox_Init(&gTeamSel->nameBox[i], gTeamSel->nameText, i + 1);
        TextBox_SetUnk80(&gTeamSel->nameBox[i], 1);
        TextBox_Init(&gTeamSel->formBox[i], gTeamSel->formText, i + 3);
        TextBox_SetUnk80(&gTeamSel->formBox[i], 1);
    }
}

/* Frees the screen: the windows, the movies, the picture buffers and the work area. */
void TeamSel_Term(void) {
    s32 i;

#ifdef PORT
    gUiSongIdx = -1; /* drop the port's song-name and stage-name overlays */
    gUiNameIdx = -1;
#endif
    IconWin_Term();
    ItemHelp_Term();
    ItemPanel_Term(1);
    ItemPanel_Term(0);
    for (i = 0; i < TEAMSEL_FLASH_NUM; i++) {
        Flash_Destroy(&gTeamSel->flash[i]);
    }
    if (gTeamSel->stageRes[1] != NULL) {
        Heap_Free(gTeamSel->stageRes[1]);
        gTeamSel->stageRes[1] = NULL;
    }
    if (gTeamSel->stageRes[0] != NULL) {
        Heap_Free(gTeamSel->stageRes[0]);
        gTeamSel->stageRes[0] = NULL;
    }
    if (gTeamSel->stageFile != NULL) {
        Heap_Free(gTeamSel->stageFile);
        gTeamSel->stageFile = NULL;
    }
    if (gTeamSel->faceRes[1] != NULL) {
        Heap_Free(gTeamSel->faceRes[1]);
        gTeamSel->faceRes[1] = NULL;
    }
    if (gTeamSel->faceRes[0] != NULL) {
        Heap_Free(gTeamSel->faceRes[0]);
        gTeamSel->faceRes[0] = NULL;
    }
    if (gTeamSel->faceFile[1] != NULL) {
        Heap_Free(gTeamSel->faceFile[1]);
        gTeamSel->faceFile[1] = NULL;
    }
    if (gTeamSel->faceFile[0] != NULL) {
        Heap_Free(gTeamSel->faceFile[0]);
        gTeamSel->faceFile[0] = NULL;
    }
    if (gTeamSel->res != NULL) {
        Heap_Free(gTeamSel->res);
        gTeamSel->res = NULL;
    }
    if (gTeamSel != NULL) {
        Heap_Free(gTeamSel);
        gTeamSel = NULL;
    }
}

/* Draws the two stage pictures (cross fade), sets up every clip of the seven movies and draws them and the windows. */
#ifdef PORT
#include "menu/port_charsel.h"
#define TEAMSEL_PORT_STAGE() ((gTeamSel->flags & (TEAMSEL_STAGE | TEAMSEL_LEAVING)) != 0)
#include "menu/port_stagesel.h"

/* The stage and music choice as the new screen sees it (menu/port_stagesel.c), once a frame (team battles and Tag
   Team). */
static void TeamSel_PortStageFrame(void) {
    extern int Port_NetActive(void);
    SsView s;

    if (!TEAMSEL_PORT_STAGE() || !PortStageSel_UsesNew()) {
        PortStageSel_Off();
        return;
    }
    s.ids = gTeamSel->stageIds;
    s.count = gTeamSel->stageCount;
    s.col = gTeamSel->stage->col;
    s.row = gTeamSel->stage->row;
    s.stage = gTeamSel->stage->stage;
    s.inMusic = gTeamSel->stage->state == TEAMSEL_STAGE_BGM;
    s.bgmIds = gTeamSel->bgmIds;
    s.bgmCount = gTeamSel->bgmCount;
    s.bgm = gTeamSel->stage->bgmCursor;  /* (here: the list's cursor) */
    s.bgmPlaying = gTeamSel->stage->bgm; /* (and the entry chosen) */
    s.leaving = (gTeamSel->flags & TEAMSEL_LEAVING) != 0;
    s.online = Port_NetActive() || Port_NetSession();
    s.noMusic = TagSession_Selected() && TagSession_Mode() == TAG_MODE_GAUNTLET;
    {
        s32 k, i;

        for (k = 0; k < 2; k++) {
            s32 n = gTeamSel->side[k]->memberCount, m = 0;

            memset(s.team[k], 0, sizeof(s.team[k]));
            for (i = 0; i < n && i < 5; i++) {
                s32 chara = gTeamSel->side[k]->member[i].chara, sk = sTsMemberSkin[k][i];
                s32 code = sk >= 0 ? PORT_SKIN_CODE(sk, 0) : 0;

                if (chara < 0) {
                    continue;
                }
#ifdef DRAGONRAGE_BTBR
                {
                    extern int Btbr_PortraitFile(int chara, int costume);
                    s.team[k][m].file = !GRID_REAL_CHAR(chara) ? -1 : Btbr_PortraitFile(chara, gTeamSel->side[k]->member[i].color);
                }
#else
                s.team[k][m].file = chara >= TS_RANDOM ? -1 : sk >= 0 ? Port_SkinFile(chara, code, 10, 0) : chara + TS_FACE_FILE;
#endif
                PortCharSel_Name(s.team[k][m].name, sizeof(s.team[k][m].name), gTeamSel->nameText, chara, code, k);
                m++;
            }
            if (m == 0) {
                s.team[k][0].file = -1;
                m = 1;
            }
            s.teamCount[k] = m;
        }
        if (s.teamCount[0] > 1 || s.teamCount[1] > 1) {
            s.role[0] = SS_ROLE_TEAM1;
            s.role[1] = SS_ROLE_TEAM2;
        } else {
            s.role[0] = gTeamSel->players == 2 ? SS_ROLE_CPU : SS_ROLE_P1;
            s.role[1] = gTeamSel->players == 1 ? SS_ROLE_P2 : SS_ROLE_CPU;
        }
    }
    PortStageSel_Frame(&s);
}

/* What the new screen shows of one side (src/menu/port_charsel.c). */
static void TeamSel_PortFill(CsView *v, s32 side) {
    TeamSelSide *s = gTeamSel->side[side];
    TsMember *m = &s->member[s->cur >= 0 && s->cur < TS_MEMBER_MAX ? s->cur : 0];
    s32 i;

    memset(v, 0, sizeof(*v));
    v->chipPack = gTeamSel->chipPack;
    v->nameText = gTeamSel->nameText;
    v->formText = gTeamSel->formText;
    v->cells = (CsCell *)gTeamSel->cells[side];
    v->custom = (CsCell *)gTeamSel->custom[side];
    v->face = gTeamSel->faceRes[side];
    v->cellCount = gTeamSel->cellCount[side];
    v->customCount = gTeamSel->customCount[side];
    v->side = side;
    v->players = gTeamSel->players;
    v->col = m->col;
    v->row = m->row;
    v->customCol = m->customCol;
    v->customRow = m->customRow;
    v->chara = s->chara;
    v->color = m->color;
    {
        s32 sk = s->state == PORT_TS_ZW ? sTsZwHover[side] : sTsZwPick[side];

        if (sk < 0 && s->cur >= 0 && s->cur < 5 && s->state == TEAMSEL_ST_TEAM) {
            sk = sTsMemberSkin[side][s->cur];
        } else if (sk < 0 && s->cur == TS_CUR_MENU && s->state == TEAMSEL_ST_TEAM) {
            sk = sTsMemberSkin[side][0];
        }
        if (sk >= 0) {
            v->chara = Port_SkinChara(sk);
            v->color = PORT_SKIN_CODE(sk, s->state == PORT_TS_ZW ? 0 : m->color);
        } else if (s->state == TEAMSEL_ST_GRID && s->chara == TS_ZW && sTsZwCount > 0) {
            v->chara = Port_SkinChara(sTsZwSkin[0]);
            v->color = PORT_SKIN_CODE(sTsZwSkin[0], 0);
        }
    }
    v->plate = m->plate;
    v->colorCount = gTeamSel->colorCount[side];
    v->plateCount = gTeamSel->plateCount[side];
    v->showCustom = s->state == TEAMSEL_ST_CUSTOM;
    v->tabWant = s->state == TEAMSEL_ST_PLATE || s->state == TEAMSEL_ST_PANEL || s->state == TEAMSEL_ST_PANEL_HELP || s->state == TEAMSEL_ST_COLOR;
    v->plateActive = s->state == TEAMSEL_ST_PLATE;
    v->colorActive = s->state == TEAMSEL_ST_COLOR;
    v->formActive = s->state == TEAMSEL_ST_FORM;
    v->faceReady = (s->flags & TEAMSEL_SIDE_FACE_READY) != 0;
    v->faceAlpha = gTeamSel->faceAlpha[side];
    v->isTeam = 1;
    for (i = 0; i < CS_TEAM_MAX; i++) {
        v->teamChara[i] = i < s->memberCount ? s->member[i].chara : -1;
    }
    v->cur = s->cur;
    v->teamActive = s->state == TEAMSEL_ST_TEAM;
    v->cost = s->cost;
    v->dpMax = gTeamSel->battleType == 2 ? gTeamSel->dpMax : 0;
    v->done = s->state == TEAMSEL_ST_DONE;
}

/* One pad a side: the two people choosing are both on the screen as they choose, as on the game's own. */
static void TeamSel_PortFrame(void) {
    CsView v[2];

    TeamSel_PortStageFrame();
    if (gTeamSel->players == 1 && !TagSession_Selected()) {
        TeamSel_PortFill(&v[0], 0);
        TeamSel_PortFill(&v[1], 1);
        PortCharSel_Frame(v, 1, TEAMSEL_PORT_STAGE());
    } else {
        TeamSel_PortFill(&v[0], gTeamSel->base & 1);
        PortCharSel_Frame(v, 0, TEAMSEL_PORT_STAGE());
    }
}
#endif
void TeamSel_Draw(void) {
    MFlashRef ref;
    MFlashUv uv;
    char name[64];
    char name2[64];
    s32 i;
    s32 j;
    MFlash *flash;
    s32 chara;
    s32 cost;

#ifdef PORT
    if (PortCharSel_Shown(TEAMSEL_PORT_STAGE()) || PortStageSel_Shown()) {
        PortCharSel_MuteOn(); /* all of this still runs (the movies' state is the game's); none of it is shown */
    }
#endif
    for (i = 0; i < 2; i++) {
        if (gTeamSel->flags & TEAMSEL_STAGE_READY) {
            switch (i) {
            case 0:
                gTeamSel->bgAlpha[i] += 5;
                if (gTeamSel->bgAlpha[i] >= 0x80) {
                    gTeamSel->bgAlpha[i] = 0x80;
                }
                break;
            case 1:
                gTeamSel->bgAlpha[i] -= 5;
                if (gTeamSel->bgAlpha[i] < 0) {
                    gTeamSel->bgAlpha[i] = 0;
                }
                break;
            }
        } else {
            /* while the new picture loads only the old one is drawn, opaque */
            if (i == 0) {
                gTeamSel->bgAlpha[i] = 0;
                continue;
            } else if (i == 1) {
                gTeamSel->bgAlpha[i] = 0x80;
            }
        }
        if(!practicePickHidden)Sprite_DrawPicture(gTeamSel->bg[i], 0, 0, gTeamSel->bgAlpha[i]);
    }
    flash = &gTeamSel->flash[0];
    for (i = 0; i < TEAMSEL_SIDES; i++) {
        Flash_FindLabel(flash, NULL, i ? "mc_face_mask_r" : "mc_face_mask_l", &ref);
        if (gTeamSel->faceMask != 0) {
            Flash_ClipSetFlags(flash, &ref, 0x102, 1);
        } else {
            Flash_ClipSetFlags(flash, &ref, 0x102, 0);
        }
        if ((gTeamSel->side[i]->flags & (TEAMSEL_SIDE_NO_FACE | TEAMSEL_SIDE_FACE_READY)) == TEAMSEL_SIDE_FACE_READY) {
            gTeamSel->faceAlpha[i] += 0.075f;
            if (gTeamSel->faceAlpha[i] >= 1.0f) {
                gTeamSel->faceAlpha[i] = 1.0f;
            }
        } else {
            gTeamSel->faceAlpha[i] = 0.0f;
        }
        Flash_FindLabel(flash, NULL, i ? "mc_single_chara_r" : "mc_single_chara_l", &ref);
        Flash_ClipSetAlpha(flash, &ref, gTeamSel->faceAlpha[i]);
        Flash_ClipSetFlags(flash, &ref, 0x80, (u8)gTeamSel->faceMask);
        Flash_FindLabel(flash, NULL, i ? "mc_name_text_r" : "mc_name_text_l", &ref);
        TextBox_AttachLine(flash, &ref, 0, 0, gTeamSel->side[i]->chara, &gTeamSel->nameBox[i]);
        Flash_FindLabel(flash, NULL, i ? "mc_form_text_r" : "mc_form_text_l", &ref);
        TextBox_AttachLine(flash, &ref, 0, 0, gTeamSel->side[i]->chara, &gTeamSel->formBox[i]);
    }
    uv.x0 = 0;
    uv.x1 = 0x200;
#ifdef PORT
    gUiNameIdx = -1; /* set below only for a stage added from outside the disc */
    Flash_FindLabel(flash, NULL, "mc_map_name", &ref);
    {
        /* PC build: an added stage has no picture of its name on the disc: the port draws it at the clip's place
           (as in menu_c_e.c, which has the notes). */
        extern void Flash_ClipGetPos(MFlash *flash, MFlashRef *ref, s32 *x, s32 *y);
        s32 nameId = gTeamSel->stage->stage;

        if (nameId >= 0x24 && !PortGame_IsBT4()) {
            s32 nx = 0, ny = 0, idx = nameId - 0x24;
            Flash_ClipSetFlags(flash, &ref, 2, 0);
            sPortStageNameHidden = 1;
            Flash_ClipGetPos(flash, &ref, &nx, &ny);
            if (ref.id >= 0 && idx >= 0 && idx < gPortExtraStageCount) {
                if (gUiNameReady) {
                    gUiNameX = nx + 64;
                    gUiNameY = ny + 14;
                    gUiNameW = 0x180;
                    gUiNameH = 0x30;
                    gUiNameIdx = idx;
                } else {
                    extern void Font_PrintAsciiAt(s32 x, s32 y, char *str);
                    extern s32 Font_GetGlyphHeight(void);
                    extern FontStyle gFontStyle;
                    FontStyle saved = gFontStyle;
                    gFontStyle.align = FONT_ALIGN_CENTER;
                    gFontStyle.color = 0xFFFFFFFF;
                    gFontStyle.shadowMode = FONT_SHADOW_DROP;
                    gFontStyle.shadowColor = 0xC0000000;
                    gFontStyle.shadowDx = 1;
                    gFontStyle.shadowDy = 1;
                    Font_PrintAsciiAt(nx + 0x100, ny + (0x40 - Font_GetGlyphHeight()) / 2, gPortStageNames[idx]);
                    gFontStyle = saved;
                }
            }
        } else {
            uv.y0 = (nameId % 4) * 0x40;
            uv.y1 = uv.y0 + 0x40;
            uv.unk10 = nameId / 4;
            Flash_ClipSetUv(flash, &ref, &uv);
            Flash_ClipSetTex(flash, &ref, uv.unk10);
            if (sPortStageNameHidden) {
                Flash_ClipSetFlags(flash, &ref, 2, 1);
                sPortStageNameHidden = 0;
            }
        }
    }
#else
    uv.y0 = (gTeamSel->stage->stage % 4) * 0x40;
    uv.y1 = uv.y0 + 0x40;
    uv.unk10 = gTeamSel->stage->stage / 4;
    Flash_FindLabel(flash, NULL, "mc_map_name", &ref);
    Flash_ClipSetUv(flash, &ref, &uv);
    Flash_ClipSetTex(flash, &ref, uv.unk10);
#endif
    if (gTeamSel->battleType == 2) {
        for (i = 0; i < TEAMSEL_SIDES; i++) {
            uv.x0 = (gTeamSel->dpLevel % 2) * 0x40;
            uv.y0 = (gTeamSel->dpLevel / 2) * 0x20;
            uv.x1 = uv.x0 + 0x40;
            uv.y1 = uv.y0 + 0x20;
            Flash_FindLabel(flash, NULL, i ? "mc_dp_max_r" : "mc_dp_max_l", &ref);
            Flash_ClipSetUv(flash, &ref, &uv);
            Num_Draw(flash, i ? "mc_dp_total_r_%d" : "mc_dp_total_l_%d", 0, 2, gTeamSel->side[i]->cost, 0x20, 0x40, 1);
        }
    }
    Flash_FindLabel(flash, NULL, "mc_map_mask", &ref);
    if (gTeamSel->stage->mask != 0) {
        Flash_ClipSetFlags(flash, &ref, 0x102, 1);
    } else {
        Flash_ClipSetFlags(flash, &ref, 0x102, 0);
    }
    for (i = 0; i < 12; i++) {
        sprintf(name, "mc_map_chip_%02d", i);
        Flash_FindLabel(flash, NULL, name, &ref);
        Flash_ClipSetFlags(flash, &ref, 0x80, (u8)gTeamSel->stage->mask);
    }
    for (i = 0; i < 2; i++) {
        uv.x0 = i * 0x20;
        uv.x1 = uv.x0 + 0x20;
        uv.y0 = 0x20;
        uv.y1 = 0x40;
        Flash_FindLabel(flash, i ? "mc_yajirusi_down" : "mc_yajirusi_up",
                        i ? "mc_yajirusi_icon_down" : "mc_yajirusi_icon_up", &ref);
        Flash_ClipSetUv(flash, &ref, &uv);
    }
    uv.x0 = 0;
    uv.x1 = 0x200;
#ifdef PORT
    gUiSongIdx = -1; /* set below only for a song added from outside the disc */
    {
        /* PC build: an added song has no picture of its name on the disc: the port draws it (as in menu_c_e.c,
           which has the notes on the two name clips and their places). */
        extern void Flash_ClipGetPos(MFlash *flash, MFlashRef *ref, s32 *x, s32 *y);
        s32 bgm = gTeamSel->bgmIds[gTeamSel->stage->bgmCursor];

        if (bgm >= PORT_SONG_FIRST_OFFSET && !PortGame_IsBT4()) {
            s32 idx = bgm - PORT_SONG_FIRST_OFFSET;
            s32 cx = 0, cy = 0, px, py, have = 0, shown = 0;
            Flash_FindLabel(flash, "mc_bgm_now", "mc_bgm_now_text_off", &ref);
            if (ref.id >= 0) {
                Flash_ClipGetPos(flash, &ref, &cx, &cy);
                have = 1;
            }
            Flash_ClipSetFlags(flash, &ref, 2, 0);
            Flash_FindLabel(flash, "mc_bgm_now", "mc_bgm_now_text_on", &ref);
            if (!have && ref.id >= 0) {
                Flash_ClipGetPos(flash, &ref, &cx, &cy);
                shown = 1;
            }
            shown |= have;
            Flash_ClipSetFlags(flash, &ref, 2, 0);
            sPortSongNameHidden = 1;
            Flash_FindLabel(flash, NULL, "mc_bgm_now", &ref);
            Flash_ClipGetPos(flash, &ref, &px, &py);
            if (!shown) {
                /* (no music line on this screen of the menu) */
            } else if (gUiSongReady) {
                gUiSongX = px + cx;
                gUiSongY = py + cy;
                gUiSongW = 0x200;
                gUiSongH = 0x20;
                gUiSongLit = !have;
                gUiSongIdx = idx;
            } else if (idx >= 0 && idx < gPortSongCount) {
                extern void Font_PrintAsciiAt(s32 x, s32 y, char *str);
                extern s32 Font_GetGlyphHeight(void);
                extern FontStyle gFontStyle;
                FontStyle saved = gFontStyle;
                gFontStyle.align = FONT_ALIGN_LEFT;
                gFontStyle.color = 0xFFFFFFFF;
                gFontStyle.shadowMode = FONT_SHADOW_DROP;
                gFontStyle.shadowColor = 0xC0000000;
                Font_PrintAsciiAt(px + cx, py + cy + (0x20 - Font_GetGlyphHeight()) / 2, gPortSongNames[idx]);
                gFontStyle = saved;
            }
        } else {
            uv.y0 = (bgm % 8) * 0x20;
            uv.y1 = uv.y0 + 0x20;
            uv.unk10 = bgm / 8;
            Flash_FindLabel(flash, "mc_bgm_now", "mc_bgm_now_text_off", &ref);
            Flash_ClipSetUv(flash, &ref, &uv);
            Flash_ClipSetTex(flash, &ref, uv.unk10);
            if (sPortSongNameHidden) {
                Flash_ClipSetFlags(flash, &ref, 2, 1);
            }
            Flash_FindLabel(flash, "mc_bgm_now", "mc_bgm_now_text_on", &ref);
            Flash_ClipSetUv(flash, &ref, &uv);
            Flash_ClipSetTex(flash, &ref, uv.unk10);
            if (sPortSongNameHidden) {
                Flash_ClipSetFlags(flash, &ref, 2, 1);
                sPortSongNameHidden = 0;
            }
        }
    }
#else
    uv.y0 = (gTeamSel->bgmIds[gTeamSel->stage->bgmCursor] % 8) * 0x20;
    uv.y1 = uv.y0 + 0x20;
    uv.unk10 = gTeamSel->bgmIds[gTeamSel->stage->bgmCursor] / 8;
    Flash_FindLabel(flash, "mc_bgm_now", "mc_bgm_now_text_off", &ref);
    Flash_ClipSetUv(flash, &ref, &uv);
    Flash_ClipSetTex(flash, &ref, uv.unk10);
    Flash_FindLabel(flash, "mc_bgm_now", "mc_bgm_now_text_on", &ref);
    Flash_ClipSetUv(flash, &ref, &uv);
    Flash_ClipSetTex(flash, &ref, uv.unk10);
#endif
    for (i = 0; i < TEAMSEL_SIDES; i++) {
        flash = &gTeamSel->flash[5 + i];
        uv.x0 = (i ^ 1) * 0x20;
        uv.x1 = uv.x0 + 0x20;
        uv.y0 = 0;
        uv.y1 = 0x20;
        Flash_FindLabel(flash, NULL, "mc_yajirusi", &ref);
        Flash_ClipSetUv(flash, &ref, &uv);
        for (j = 0; j < 4; j++) {
            uv.x0 = 0;
            uv.x1 = 0x100;
            uv.y0 = j * 0x20;
            uv.y1 = uv.y0 + 0x20;
            sprintf(name, "mc_custom_plate_%d", j + 1);
            Flash_FindLabel(flash, NULL, name, &ref);
            Flash_ClipSetColor(flash, &ref, j < gTeamSel->plateCount[i] ? 1.0f : 0.3f);
            Flash_FindLabel(flash, name, "mc_custom_text_off", &ref);
            Flash_ClipSetUv(flash, &ref, &uv);
            Flash_FindLabel(flash, name, "mc_custom_text_on", &ref);
            Flash_ClipSetUv(flash, &ref, &uv);
            if (j == 0) {
                Flash_FindLabel(flash, name, "mc_yajirusi", &ref);
                Flash_ClipSetFlags(flash, &ref, 2, 0);
            } else {
                Flash_FindLabel(flash, name, "mc_yajirusi", &ref);
                Flash_ClipSetFlags(flash, &ref, 2,
                                   gTeamSel->cells[i][gTeamSel->side[i]->member[gTeamSel->side[i]->cur].col +
                                                      gTeamSel->side[i]->member[gTeamSel->side[i]->cur].row * 7].id !=
                                       TS_RANDOM);
            }
        }
#ifdef PORT
        if(PortGame_IsBT4()) {
            TeamSelSide *side=gTeamSel->side[i];
            if(side->cur<TS_MEMBER_MAX)
                TagMenu_DrawBT4Outfit(flash,gTeamSel->res,side->chara,
                                     side->member[side->cur].color,gTeamSel->colorCount[i],i);
            continue;
        }
#endif
#ifdef DRAGONRAGE_BTBR
        {
            s32 cCount = gTeamSel->colorCount[i];
            TeamSelSide *ts = gTeamSel->side[i];
            s32 active = (ts != NULL && ts->cur < TS_MEMBER_MAX) ? ts->member[ts->cur].color : 0;
            if (active < 0) active = 0;
            if (cCount < 1) cCount = 1;
            if (cCount > 10) cCount = 10;
            if (active >= cCount) active = cCount - 1;
            for (j = 0; j < 10; j++) {
                sprintf(name, "mc_color_plate_%d", j + 1);
                Flash_FindLabel(flash, NULL, name, &ref);
                if (ref.id >= 0) {
                    Flash_ClipSetFlags(flash, &ref, 2, 0);
                    Flash_ClipSetOffset(flash, &ref, 0, 0);
                }
            }
            sprintf(name, "mc_color_plate_%d", active + 1);
            Flash_FindLabel(flash, NULL, name, &ref);
            if (ref.id < 0) {
                strcpy(name, "mc_color_plate_1");
                Flash_FindLabel(flash, NULL, name, &ref);
            }
            if (ref.id >= 0) {
                uv.x0 = (active % 2) * 0x40;
                uv.x1 = uv.x0 + 0x40;
                uv.y0 = (active / 2) * 0x20;
                uv.y1 = uv.y0 + 0x20;
                Flash_ClipSetFlags(flash, &ref, 2, 1);
                Flash_ClipSetOffset(flash, &ref, 0, 0);
                Flash_FindLabel(flash, name, "mc_color_text_off", &ref);
                Flash_ClipSetUv(flash, &ref, &uv);
                Flash_FindLabel(flash, name, "mc_color_text_on", &ref);
                Flash_ClipSetUv(flash, &ref, &uv);
            }
            for (j = 0; j < 2; j++) {
                Flash_FindLabel(flash, j ? "mc_yajirusi_right" : "mc_yajirusi_left",
                                j ? "mc_yajirusi_icon_right" : "mc_yajirusi_icon_left", &ref);
                if (ref.id >= 0) {
                    Flash_ClipSetFlags(flash, &ref, 2, cCount > 1);
                    uv.x0 = j * 32;
                    uv.x1 = uv.x0 + 32;
                    uv.y0 = 0;
                    uv.y1 = 32;
                    Flash_ClipSetUv(flash, &ref, &uv);
                }
            }
        }
#else
        for (j = 0; j < 4; j++) {
            uv.x0 = (j % 2) * 0x40;
            uv.x1 = uv.x0 + 0x40;
            uv.y0 = (j / 2) * 0x20;
            uv.y1 = uv.y0 + 0x20;
            sprintf(name, "mc_color_plate_%d", j + 1);
            Flash_FindLabel(flash, NULL, name, &ref);
            if (j < gTeamSel->colorCount[i]) {
                Flash_ClipSetFlags(flash, &ref, 2, 1);
                switch (gTeamSel->colorCount[i]) {
                case 2:
                    Flash_ClipSetOffset(flash, &ref, 0x2D, 0);
                    break;
                case 3:
                    Flash_ClipSetOffset(flash, &ref, 0x16, 0);
                    break;
                default:
                    Flash_ClipSetOffset(flash, &ref, 0, 0);
                    break;
                }
                Flash_FindLabel(flash, name, "mc_color_text_off", &ref);
                Flash_ClipSetUv(flash, &ref, &uv);
                Flash_FindLabel(flash, name, "mc_color_text_on", &ref);
                Flash_ClipSetUv(flash, &ref, &uv);
            } else {
                Flash_ClipSetFlags(flash, &ref, 2, 0);
            }
        }
#endif
    }
    for (i = 0; i < TEAMSEL_SIDES; i++) {
        u32 n;

        flash = &gTeamSel->flash[3 + i];
        n = 0;
        switch (gTeamSel->players) {
        case 0:
            n = i ? 2 : 0;
            break;
        case 1:
            n = i ? 1 : 0;
            break;
        case 2:
            n = 2;
            break;
        }
        /* the cell of the "1P / 2P / COM" text; the original takes the remainder by subtraction, not `& 1` */
        uv.y0 = (n / 2) * 0x20;
        uv.x0 = (n - (n / 2) * 2) * 0x40;
        uv.y1 = uv.y0 + 0x20;
        uv.x1 = uv.x0 + 0x40;
        Flash_FindLabel(flash, NULL, "mc_plate_text", &ref);
        Flash_ClipSetUv(flash, &ref, &uv);
        if (gTeamSel->rows[i] >= 2) {
            for (j = 0; j < 2; j++) {
                uv.x0 = j * 0x20;
                uv.y0 = 0x20;
                uv.x1 = uv.x0 + 0x20;
                uv.y1 = 0x40;
                Flash_FindLabel(flash, j ? "mc_yajirusi_down" : "mc_yajirusi_up",
                                j ? "mc_yajirusi_icon_down" : "mc_yajirusi_icon_up", &ref);
                Flash_ClipSetUv(flash, &ref, &uv);
                Flash_FindLabel(flash, NULL, j ? "mc_yajirusi_down" : "mc_yajirusi_up", &ref);
                if (gTeamSel->side[i]->flags & TEAMSEL_SIDE_FORM) {
                    Flash_ClipSetFlags(flash, &ref, 2, 0);
                } else if (i == 1 && gTeamSel->players != 1) {
                    if (gTeamSel->side[0]->state != 8) {
                        Flash_ClipSetFlags(flash, &ref, 2, 0);
                    } else {
                        Flash_ClipSetFlags(flash, &ref, 2, 1);
                    }
                } else {
                    Flash_ClipSetFlags(flash, &ref, 2, 1);
                }
            }
        } else {
            for (j = 0; j < 2; j++) {
                Flash_FindLabel(flash, NULL, j ? "mc_yajirusi_down" : "mc_yajirusi_up", &ref);
                Flash_ClipSetFlags(flash, &ref, 2, 0);
            }
        }
        Flash_FindLabel(flash, NULL, "mc_chara_mask", &ref);
        if (gTeamSel->side[i]->mask != 0) {
            Flash_ClipSetFlags(flash, &ref, 0x102, 1);
        } else {
            Flash_ClipSetFlags(flash, &ref, 0x102, 0);
        }
        for (j = 0; j < 14; j++) {
            s32 cols = TS_COLS;

            sprintf(name, "mc_chara_chip_%03d", j);
            Flash_FindLabel(flash, NULL, name, &ref);
            Flash_ClipSetFlags(flash, &ref, 0x80, (u8)gTeamSel->side[i]->mask);
            chara = gTeamSel->side[i]->chip[j / cols][j % cols];
            if (gTeamSel->battleType == 2) {
                if (GRID_REAL_CHAR(chara)) {
                    cost = ChrTbl_GetCost(chara);
                } else {
                    cost = 0;
                }
                sprintf(name2, "mc_chara_%03d", j);
                Flash_FindLabel(flash, name, name2, &ref);
                if (gTeamSel->side[i]->cost + cost > gTeamSel->dpMax) {
                    Flash_ClipSetColor(flash, &ref, 0.4f);
                } else if (GRID_REAL_CHAR(chara)) {
                    Flash_ClipSetColor(flash, &ref, TeamSel_IsCharaFree(i, chara) ? 1.0f : 0.4f);
                } else {
                    Flash_ClipSetColor(flash, &ref, 1.0f);
                }
                sprintf(name2, "mc_dp_num_%03d", j);
                Flash_FindLabel(flash, name, name2, &ref);
                if (GRID_REAL_CHAR(chara)) {
                    uv.x0 = (cost % 4) * 0x20;
                    uv.x1 = uv.x0 + 0x20;
                    uv.y0 = (cost / 4) * 0x20;
                    uv.y1 = uv.y0 + 0x20;
                    Flash_ClipSetUv(flash, &ref, &uv);
                    Flash_ClipSetFlags(flash, &ref, 2, 1);
                } else {
                    Flash_ClipSetFlags(flash, &ref, 2, 0);
                }
            } else {
                sprintf(name2, "mc_chara_%03d", j);
                Flash_FindLabel(flash, name, name2, &ref);
                if (GRID_REAL_CHAR(chara)) {
                    Flash_ClipSetColor(flash, &ref, TeamSel_IsCharaFree(i, chara) ? 1.0f : 0.4f);
                } else {
                    Flash_ClipSetColor(flash, &ref, 1.0f);
                }
            }
        }
    }
    for (i = 0; i < TEAMSEL_SIDES; i++) {
        flash = &gTeamSel->flash[1 + i];
        for (j = 0; j < TS_MEMBER_MAX; j++) {
            sprintf(name, "mc_team_%d", j);
            if (i == 0) {
                uv.x0 = (j % 4) * 0x40;
                uv.x1 = uv.x0 + 0x40;
                uv.y0 = (j / 4) * 0x48;
                uv.y1 = uv.y0 + 0x48;
            } else {
                uv.x0 = ((j + 5) % 4) * 0x40;
                uv.x1 = uv.x0 + 0x40;
                uv.y0 = ((j + 5) / 4) * 0x48;
                uv.y1 = uv.y0 + 0x48;
            }
            sprintf(name2, "mc_team_plate_%d", j);
            Flash_FindLabel(flash, name, name2, &ref);
            Flash_ClipSetUv(flash, &ref, &uv);
            sprintf(name2, "mc_dp_num_%03d", j);
            Flash_FindLabel(flash, name, name2, &ref);
            if (j < gTeamSel->side[i]->memberCount) {
                cost = ChrTbl_GetCost(gTeamSel->side[i]->member[j].chara);
                uv.x0 = (cost % 4) * 0x20;
                uv.x1 = uv.x0 + 0x20;
                uv.y0 = (cost / 4) * 0x20;
                uv.y1 = uv.y0 + 0x20;
                Flash_ClipSetFlags(flash, &ref, 2, 1);
                Flash_ClipSetUv(flash, &ref, &uv);
            } else {
                Flash_ClipSetFlags(flash, &ref, 2, 0);
            }
            sprintf(name2, "mc_dp_plate_%03d", j);
            Flash_FindLabel(flash, name, name2, &ref);
            if (j < gTeamSel->side[i]->memberCount) {
                Flash_ClipSetFlags(flash, &ref, 2, 1);
            } else {
                Flash_ClipSetFlags(flash, &ref, 2, 0);
            }
        }
    }
    for (i = 0; i < TEAMSEL_FLASH_NUM; i++) {
        if(TagSession_Selected() && TagSession_Mode()==TAG_MODE_TOURNAMENT && (i==2 || i==4 || i==6))continue;
        if(!practicePickHidden)Flash_Draw(&gTeamSel->flash[i]);
    }
#ifdef PORT
    if (PortCharSel_Shown(TEAMSEL_PORT_STAGE())) {
        Font_FlushAll();
        IconWin_Draw();
        Font_FlushAll();
        PortCharSel_Draw();
        PortCharSel_MuteOn(); /* the item panel's movie still runs; the screen draws its own */
        ItemPanel_Draw(0);
        ItemPanel_Draw(1);
        Font_FlushAll();
        PortCharSel_DrawItems();
        ItemHelp_Draw(gTeamSel->help);
        Font_FlushAll();
        PortCharSel_DrawEnd();
        return;
    }
    if (PortStageSel_Shown()) { /* the stage and music choice: the new screen */
        gUiNameIdx = -1;
        gUiSongIdx = -1;
        Font_FlushAll();
        PortStageSel_Draw();
        return;
    }
#endif
    if(!practicePickHidden) {
        Font_FlushAll();IconWin_Draw();ItemPanel_Draw(0);ItemPanel_Draw(1);ItemHelp_Draw(gTeamSel->help);
    }
}

/* ======== 0x34D368: the per-frame update, the pad handler and the main loop ======== */

/* ---- ItemPanel (the next object, src/menu/menu_g.c) ---- */
extern void ItemPanel_Update(s32 side);
extern s32 ItemPanel_Input(s32 side, s32 pad);   /* > 0: item row + 1 whose help was asked for; < 0: closed */
extern void ItemPanel_SetChara(s32 side, s32 chara, s32 slot, s32 set, s32 fromRec);
extern void ItemPanel_Show(s32 side);
extern void ItemPanel_Hide(s32 side);
extern void ItemHelp_Open(void);                 /* opens the help window over the item panel */
extern void ItemHelp_Close(void);                 /* closes it */

/* ---- main executable ---- */
extern void IconWin_SetIcon(s32 icon);
extern s32 ChrTbl_WrapCostume(s32 chara, s32 *costume);
extern s32 CpuLevel_FromSetting(u32 setting);
extern s32 ChrGrid_MoveRight(TsCell *cells, s32 *col, s32 row);
extern s32 ChrGrid_MoveLeft(TsCell *cells, s32 *col, s32 row);
extern void ChrGrid_MoveDown(TsCell *cells, s32 *col, s32 *row, s32 rows);
extern void ChrGrid_MoveUp(TsCell *cells, s32 *col, s32 *row, s32 rows);
extern void ChrGrid_NextForm(s32 *forms, s32 *index);
extern void ChrGrid_PrevForm(s32 *forms, s32 *index);
extern s32 ChrGrid_FixCursor(TsCell *cells, s32 *col, s32 *row, s32 rows);
extern void StgGrid_MoveRight(s32 *ids, s32 *col, s32 row);
extern void StgGrid_MoveLeft(s32 *ids, s32 *col, s32 row);
extern void StgGrid_MoveDown(s32 *ids, s32 *col, s32 *row, s32 rows);
extern void StgGrid_MoveUp(s32 *ids, s32 *col, s32 *row, s32 rows);
extern void Battle_ClearWork(void);
extern void BattleSetup_SetRule(s32 screenMode, s32 mode, s32 bgm, s32 timeLimit, s32 announcer, s32 stage, s32 unk10);
extern void BattleSetup_SetSide(s32 sideNo, s32 control, s32 pad, s32 memberCount, s32 unk1FC, s32 unk200, s32 lead,
                                void *bits);
extern void BattleSetup_SetMember(s32 sideNo, s32 idx, s32 chara, s32 costume, s32 variant, s32 cpuLevel, f32 health,
                                  void *items);
extern void BattleSetup_Finish(void);

/* Advances the movies and the two item panels, and drops the "hidden" marks once the movies say so. */
void TeamSel_Update(void) {
    s32 i;

    for (i = 0; i < TEAMSEL_FLASH_NUM; i++) {
        Flash_Advance(&gTeamSel->flash[i]);
    }
    ItemPanel_Update(0);
    ItemPanel_Update(1);
    for (i = 0; i < TEAMSEL_SIDES; i++) {
        if (gTeamSel->side[i]->mask != 0) {
            if ((&gTeamSel->flash[3])[i].trig & 1) {
                gTeamSel->side[i]->mask = 0;
            }
        }
    }
    if (gTeamSel->stage->mask != 0) {
        if (gTeamSel->flash[0].trig & 1) {
            gTeamSel->stage->mask = 0;
        }
    }
    if (gTeamSel->faceMask != 0) {
        if ((s32)gTeamSel->flash[0].trig < 0) {
            gTeamSel->faceMask = 0;
        }
    }
}

/* The side pad i is choosing for, that side's work, and the member under its cursor. */
#define CUR_N (i + gTeamSel->base)
#define CUR_SIDE (gTeamSel->side[i + gTeamSel->base])
#define CUR_MEMBER (gTeamSel->side[i + gTeamSel->base]->member[gTeamSel->side[i + gTeamSel->base]->cur])
/* The same member's items (one object, copied whole). */
#define CUR_ITEMS (CUR_MEMBER.items)
#define CUR_CELL                                                                                                        \
    (gTeamSel->cells[i + gTeamSel->base][CUR_MEMBER.row * TS_COLS + CUR_MEMBER.col])
#define CUR_CUSTOM_CELL                                                                                                 \
    (gTeamSel->custom[i + gTeamSel->base][CUR_MEMBER.customCol + CUR_MEMBER.customRow * TS_COLS])

/*
 * The pad handler, once per frame while no fade runs and the screen is not frozen. Does nothing until the
 * background movie accepts input. While TEAMSEL_STAGE is set pad 0 chooses the stage and the music; before
 * that each pad drives its side's state machine (TeamSelSide.state). `*result` is cleared when the screen is
 * left with cancel (TeamSel_Run then returns 0 and writes no battle setup).
 *
 * The return type is a matching device: the original makes no tail calls (so it is not `void`) and treats
 * $v0 as dead at the exit (so it does not return an integer); a function declared `f32` that returns nothing
 * reproduces both. The caller ignores the value.
 */
#ifdef PORT
/* The new screen's column (as CharSel_PortStageStep, menu_c_e.c): the stage before or after in the grid's order. */
static void TeamSel_PortStageStep(s32 dir) {
    s32 n = gTeamSel->stageCount, idx, k, row;

    if (n <= 0) {
        return;
    }
    idx = gTeamSel->stage->col >= TS_STAGE_COLS ? gTeamSel->stage->row * TS_STAGE_COLS + TS_STAGE_COLS - 1 + (dir < 0 ? 1 : 0)
                                                : gTeamSel->stage->col + gTeamSel->stage->row * TS_STAGE_COLS;
    for (k = 0; k < n; k++) {
        idx = ((idx + dir) % n + n) % n;
        if (StgGrid_IsSelectable(gTeamSel->stageIds, idx)) {
            break;
        }
    }
    if (k == n) {
        return;
    }
    row = idx / TS_STAGE_COLS;
    TeamSel_ClipGoto(0, 0, TEAMSEL_CLIP_STAGE_CHIP, "fl_off_start");
    gTeamSel->stage->col = idx % TS_STAGE_COLS;
    if (row != gTeamSel->stage->row) {
        gTeamSel->stage->row = row;
        TeamSel_SetStageChips();
    }
    TeamSel_ClipGoto(0, 0, TEAMSEL_CLIP_STAGE_CHIP, "fl_on_start");
    gTeamSel->stage->stage = gTeamSel->stageIds[idx];
    if (!PortStageSel_Shown()) {
        TeamSel_RequestStage();
    }
}
static u32 TeamSel_NavRepeat(s32 p) {
    extern int Port_NetActive(void);
    u32 r = gPad[p].gameRepeat;
    if (!Port_NetActive() && !Port_NetSession()) {
        if (gPad[p].repeat & PAD_LSTICK_UP) r |= PADG_UP;
        if (gPad[p].repeat & PAD_LSTICK_DOWN) r |= PADG_DOWN;
        if (gPad[p].repeat & PAD_LSTICK_LEFT) r |= PADG_LEFT;
        if (gPad[p].repeat & PAD_LSTICK_RIGHT) r |= PADG_RIGHT;
    }
    return r;
}
#else
#define TeamSel_NavRepeat(p) (gPad[(p)].gameRepeat)
#endif
f32 TeamSel_Input(s32 *result) {
    s32 i;
    s32 pads = 0;
    s32 r;
    s32 chara;
    s32 idx;
#ifdef PORT
    if(cpuPrompt>=0) {
        u32 cpuNav = TeamSel_NavRepeat(0);
        if(cpuNav&(PADG_UP|PADG_DOWN)) {
            cpuPromptLevel=Ps_Wrap(cpuPromptLevel+(cpuNav&PADG_UP?-1:1),0,4);Snd_PlaySe(1,0);
        }
        if(gPad[0].gamePressed&PADG_TRIANGLE){
            Port_TagCpuPromptTrace(2,cpuPrompt,cpuPromptLevel);
            cpuPrompt=-1;Snd_PlaySe(1,2);return 0;
        }
        if(!(gPad[0].gamePressed&PADG_CROSS))return 0;
        cpuApproved=cpuPrompt;cpuPrompt=-1;
        cpuLastConfirmed=cpuPromptLevel;
        Port_TagCpuPromptTrace(1,cpuApproved,cpuPromptLevel);
        if(onlinePick)onlinePickLevel=cpuPromptLevel;
        else TagSession_SetCpuSetting(cpuApproved/5,cpuApproved%5,cpuPromptLevel);
    }
#endif

    if (!(gTeamSel->flash[0].flags & MFLASH_PAD)) {
        return;
    }
    switch (gTeamSel->players) {
    case TEAMSEL_PLAYERS_VS_CPU:
    case TEAMSEL_PLAYERS_CPU_CPU:
        pads = 1;
        break;
    case TEAMSEL_PLAYERS_TWO:
        pads = 2;
        break;
    }
    if (!(gTeamSel->flags & TEAMSEL_STARTED)) {
        for (i = 0; i < pads; i++) {
            TeamSel_ClipGoto(i + 3, i, TEAMSEL_CLIP_CHIP, "fl_on_start");
        }
        gTeamSel->flags |= TEAMSEL_STARTED;
    }
#ifdef PORT
    if (!(gTeamSel->flags & TEAMSEL_STAGE) && PortCharSel_Shown(0)) {
        PortCharSel_Touch();
    }
#endif

    if (gTeamSel->flags & TEAMSEL_STAGE) {
#ifdef PORT
        if (PortStageSel_Shown()) {
            PortStageSel_Touch();
        }
#endif
        switch (gTeamSel->stage->state) {
        case TEAMSEL_STAGE_GRID:
#ifdef PORT
            /* The new screen (not in Tag Team, not online: there the game's own keys): up, down, left and right go to the
               stage before or after; Square opens the music list. */
            if (PortStageSel_Shown() && !Port_NetSession()) {
                extern int Port_NetActive(void);
                u32 ssNav = TeamSel_NavRepeat(0);
                s32 dir = Port_NetActive() ? 0 : (ssNav & (8 | 1)) ? -1 : (ssNav & (4 | 2)) ? 1 : 0;

                if (dir != 0) {
                    TeamSel_PortStageStep(dir);
                    Snd_PlaySe(2, dir < 0 ? 2 : 1);
                    break;
                }
                if (!Port_NetActive() && !(TagSession_Selected() && TagSession_Mode() == TAG_MODE_GAUNTLET) && (gPad[0].gamePressed & 0x800)) {
                    gTeamSel->stage->mask = 0;
                    TeamSel_ClipGoto(0, 0, TEAMSEL_CLIP_STAGE_CHIP, "fl_ok");
                    Flash_GotoLabel(&gTeamSel->flash[0], "fl_bgm", 1);
                    IconWin_SetIcon(1);
                    TeamSel_ClipGoto(0, 0, TEAMSEL_CLIP_BGM, "fl_on_start");
                    gTeamSel->stage->bgmCursor = gTeamSel->stage->bgm;
                    gTeamSel->stage->state = TEAMSEL_STAGE_BGM;
                    Snd_PlaySe(1, 1);
                    break;
                }
            }
#endif
            if (gPad[0].gameRepeat & 1) {
                TeamSel_ClipGoto(0, 0, TEAMSEL_CLIP_STAGE_CHIP, "fl_off_start");
                StgGrid_MoveLeft(gTeamSel->stageIds, &gTeamSel->stage->col, gTeamSel->stage->row);
                if(TagSession_Mode()==TAG_MODE_GAUNTLET && gTeamSel->stage->col==TS_STAGE_COLS)
                    StgGrid_MoveLeft(gTeamSel->stageIds, &gTeamSel->stage->col, gTeamSel->stage->row);
                TeamSel_ClipGoto(0, 0, TEAMSEL_CLIP_STAGE_CHIP, "fl_on_start");
                if (gTeamSel->stage->col != TS_STAGE_COLS) {
                    gTeamSel->stage->stage =
                        gTeamSel->stageIds[gTeamSel->stage->row * TS_STAGE_COLS + gTeamSel->stage->col];
                    TeamSel_RequestStage();
                }
                Snd_PlaySe(2, 0);
            } else if (gPad[0].gameRepeat & 2) {
                TeamSel_ClipGoto(0, 0, TEAMSEL_CLIP_STAGE_CHIP, "fl_off_start");
                StgGrid_MoveRight(gTeamSel->stageIds, &gTeamSel->stage->col, gTeamSel->stage->row);
                if(TagSession_Mode()==TAG_MODE_GAUNTLET && gTeamSel->stage->col==TS_STAGE_COLS)
                    StgGrid_MoveRight(gTeamSel->stageIds, &gTeamSel->stage->col, gTeamSel->stage->row);
                TeamSel_ClipGoto(0, 0, TEAMSEL_CLIP_STAGE_CHIP, "fl_on_start");
                if (gTeamSel->stage->col != TS_STAGE_COLS) {
                    gTeamSel->stage->stage =
                        gTeamSel->stageIds[gTeamSel->stage->row * TS_STAGE_COLS + gTeamSel->stage->col];
                    TeamSel_RequestStage();
                }
                Snd_PlaySe(2, 0);
            } else if ((gPad[0].gameRepeat & 8) && gTeamSel->stage->col != TS_STAGE_COLS) {
                Flash_GotoLabel(&gTeamSel->flash[0], "fl_reel_down", 1);
                gTeamSel->stage->mask = 1;
                TeamSel_ClipGoto(0, 0, TEAMSEL_CLIP_STAGE_CHIP, "fl_off_start");
#ifdef PORT
                StgGrid_MoveUp(gTeamSel->stageIds, &gTeamSel->stage->col, &gTeamSel->stage->row, sPortStageRows);
#else
                StgGrid_MoveUp(gTeamSel->stageIds, &gTeamSel->stage->col, &gTeamSel->stage->row, TS_STAGE_COLS);
#endif
                TeamSel_ClipGoto(0, 0, TEAMSEL_CLIP_STAGE_CHIP, "fl_on_start");
                TeamSel_SetStageChips();
                gTeamSel->stage->stage = gTeamSel->stageIds[gTeamSel->stage->row * TS_STAGE_COLS + gTeamSel->stage->col];
                TeamSel_RequestStage();
                Snd_PlaySe(2, 2);
            } else if ((gPad[0].gameRepeat & 4) && gTeamSel->stage->col != TS_STAGE_COLS) {
                Flash_GotoLabel(&gTeamSel->flash[0], "fl_reel_up", 1);
                gTeamSel->stage->mask = 1;
                TeamSel_ClipGoto(0, 0, TEAMSEL_CLIP_STAGE_CHIP, "fl_off_start");
#ifdef PORT
                StgGrid_MoveDown(gTeamSel->stageIds, &gTeamSel->stage->col, &gTeamSel->stage->row, sPortStageRows);
#else
                StgGrid_MoveDown(gTeamSel->stageIds, &gTeamSel->stage->col, &gTeamSel->stage->row, TS_STAGE_COLS);
#endif
                TeamSel_ClipGoto(0, 0, TEAMSEL_CLIP_STAGE_CHIP, "fl_on_start");
                TeamSel_SetStageChips();
                gTeamSel->stage->stage = gTeamSel->stageIds[gTeamSel->stage->row * TS_STAGE_COLS + gTeamSel->stage->col];
                TeamSel_RequestStage();
                Snd_PlaySe(2, 1);
            } else if (gPad[0].gamePressed & 0x200) {
                gTeamSel->stage->mask = 0;
                TeamSel_ClipGoto(0, 0, TEAMSEL_CLIP_STAGE_CHIP, "fl_ok");
                if (gTeamSel->stage->col == TS_STAGE_COLS) {
                    /* the music chip: open the music list */
                    Flash_GotoLabel(&gTeamSel->flash[0], "fl_bgm", 1);
                    IconWin_SetIcon(1);
                    TeamSel_ClipGoto(0, 0, TEAMSEL_CLIP_BGM, "fl_on_start");
                    gTeamSel->stage->bgmCursor = gTeamSel->stage->bgm;
                    gTeamSel->stage->state = TEAMSEL_STAGE_BGM;
                } else {
                    /* the stage is chosen: the battle starts after 60 frames */
                    Flash_GotoLabel(&gTeamSel->flash[0], "fl_vs", 1);
                    IconWin_Close();
                    gTeamSel->faceMask = 0;
                    gTeamSel->flags |= TEAMSEL_DECIDED;
                    gTeamSel->flags |= TEAMSEL_LEAVING;
                    gTeamSel->timer = 0x3C;
                }
                Snd_PlaySe(1, 1);
            } else if (gPad[0].gamePressed & 0x400) {
                /* back to the teams */
                gTeamSel->stage->mask = 0;
                gTeamSel->flags ^= TEAMSEL_STAGE;
                Flash_GotoLabel(&gTeamSel->flash[0], "fl_map_cansel", 1);
                IconWin_Close();
                TeamSel_ClipGoto(0, 0, TEAMSEL_CLIP_STAGE_CHIP, "fl_off_start");
                if(TagSession_Mode()==TAG_MODE_GAUNTLET) {
                    gTeamSel->base=0;
                    Flash_GotoLabel(&gTeamSel->flash[1], "fl_fast_in", 1);
                    TeamSel_ClipGoto(1, 0, TEAMSEL_CLIP_TEAM, "fl_on_start");
                    gTeamSel->side[0]->state=TEAMSEL_ST_TEAM;
                    gTeamSel->side[1]->state=TEAMSEL_ST_DONE;
                } else if (gTeamSel->players != TEAMSEL_PLAYERS_TWO) {
                    Flash_GotoLabel(&gTeamSel->flash[2], "fl_fast_in", 1);
                    TeamSel_ClipGoto(2, 1, TEAMSEL_CLIP_TEAM, "fl_on_start");
                    gTeamSel->side[1]->state = TEAMSEL_ST_TEAM;
                } else {
                    Flash_GotoLabel(&gTeamSel->flash[1], "fl_fast_in", 1);
                    Flash_GotoLabel(&gTeamSel->flash[2], "fl_fast_in", 1);
                    TeamSel_ClipGoto(1, 0, TEAMSEL_CLIP_TEAM, "fl_on_start");
                    TeamSel_ClipGoto(2, 1, TEAMSEL_CLIP_TEAM, "fl_on_start");
                    gTeamSel->side[0]->state = TEAMSEL_ST_TEAM;
                    gTeamSel->side[1]->state = TEAMSEL_ST_TEAM;
                }
                Snd_PlaySe(1, 2);
            }
            break;
        case TEAMSEL_STAGE_BGM:
            if (TeamSel_NavRepeat(0) & 8) {
                gTeamSel->stage->bgmCursor--;
                if (gTeamSel->stage->bgmCursor < 0) {
                    gTeamSel->stage->bgmCursor = gTeamSel->bgmCount - 1;
                }
                Snd_PlaySe(1, 0);
            } else if (TeamSel_NavRepeat(0) & 4) {
                gTeamSel->stage->bgmCursor++;
                if (gTeamSel->stage->bgmCursor > gTeamSel->bgmCount - 1) {
                    gTeamSel->stage->bgmCursor = 0;
                }
                Snd_PlaySe(1, 0);
            } else if (gPad[0].gamePressed & 0x200) {
                if (gTeamSel->bgmIds[gTeamSel->stage->bgmCursor] != TS_BGM_LOCKED) {
                    Flash_GotoLabel(&gTeamSel->flash[0], "fl_bgm_cansel", 1);
                    IconWin_SetIcon(0);
                    TeamSel_ClipGoto(0, 0, TEAMSEL_CLIP_BGM, "fl_off_start");
                    TeamSel_ClipGoto(0, 0, TEAMSEL_CLIP_STAGE_CHIP, "fl_on_start");
                    gTeamSel->stage->bgm = gTeamSel->stage->bgmCursor;
                    if (gTeamSel->bgmIds[gTeamSel->stage->bgm] != TS_BGM_RANDOM) {
#ifdef PORT /* (a song added from outside the disc has a file id of its own) */
                        Bgm_Play(PORT_BGM_FILE(gTeamSel->bgmIds[gTeamSel->stage->bgm]));
#else
                        Bgm_Play(gTeamSel->bgmIds[gTeamSel->stage->bgm] + TS_BGM_FILE);
#endif
                    }
                    gTeamSel->stage->state = TEAMSEL_STAGE_GRID;
                    Snd_PlaySe(1, 1);
                } else {
                    Snd_PlaySe(1, 7);
                }
            } else if (gPad[0].gamePressed & 0x400) {
                Flash_GotoLabel(&gTeamSel->flash[0], "fl_bgm_cansel", 1);
                IconWin_SetIcon(0);
                TeamSel_ClipGoto(0, 0, TEAMSEL_CLIP_BGM, "fl_off_start");
                TeamSel_ClipGoto(0, 0, TEAMSEL_CLIP_STAGE_CHIP, "fl_on_start");
                gTeamSel->stage->bgmCursor = gTeamSel->stage->bgm;
                gTeamSel->stage->state = TEAMSEL_STAGE_GRID;
                Snd_PlaySe(1, 2);
            }
            break;
        }
    } else {
        for (i = 0; i < pads; i++) {
            /* while the other side's item panel is open this pad is ignored */
            if (gTeamSel->side[(i + gTeamSel->base) ^ 1]->flags & TEAMSEL_SIDE_PANEL) {
                continue;
            }
            switch (CUR_SIDE->state) {
            case TEAMSEL_ST_GRID:
                if (TeamSel_NavRepeat(i) & 1) {
                    TeamSel_ClipGoto(CUR_N + 3, CUR_N, TEAMSEL_CLIP_CHIP, "fl_off_start");
                    ChrGrid_MoveLeft(gTeamSel->cells[CUR_N], &CUR_MEMBER.col, CUR_MEMBER.row);
                    TeamSel_ClipGoto(CUR_N + 3, CUR_N, TEAMSEL_CLIP_CHIP, "fl_on_start");
                    CUR_SIDE->chara = CUR_SIDE->chip[0][CUR_MEMBER.col];
                    TeamSel_RequestFace(CUR_N);
                    Snd_PlaySe(2, 0);
                } else if (TeamSel_NavRepeat(i) & 2) {
                    TeamSel_ClipGoto(CUR_N + 3, CUR_N, TEAMSEL_CLIP_CHIP, "fl_off_start");
                    ChrGrid_MoveRight(gTeamSel->cells[CUR_N], &CUR_MEMBER.col, CUR_MEMBER.row);
                    TeamSel_ClipGoto(CUR_N + 3, CUR_N, TEAMSEL_CLIP_CHIP, "fl_on_start");
                    CUR_SIDE->chara = CUR_SIDE->chip[0][CUR_MEMBER.col];
                    TeamSel_RequestFace(CUR_N);
                    Snd_PlaySe(2, 0);
                } else if (TeamSel_NavRepeat(i) & 8) {
                    if (gTeamSel->rows[CUR_N] < 2) {
                        continue;
                    }
                    Flash_GotoLabel(&gTeamSel->flash[CUR_N + 3], "fl_reel_down", 1);
                    CUR_SIDE->mask = 1;
                    TeamSel_ClipGoto(CUR_N + 3, CUR_N, TEAMSEL_CLIP_CHIP, "fl_off_start");
                    ChrGrid_MoveUp(gTeamSel->cells[CUR_N], &CUR_MEMBER.col, &CUR_MEMBER.row, gTeamSel->rows[CUR_N]);
                    TeamSel_ClipGoto(CUR_N + 3, CUR_N, TEAMSEL_CLIP_CHIP, "fl_on_start");
                    TeamSel_SetChips(CUR_N);
                    CUR_SIDE->chara = CUR_SIDE->chip[0][CUR_MEMBER.col];
                    TeamSel_RequestFace(CUR_N);
                    Snd_PlaySe(2, 2);
                } else if (TeamSel_NavRepeat(i) & 4) {
                    if (gTeamSel->rows[CUR_N] < 2) {
                        continue;
                    }
                    Flash_GotoLabel(&gTeamSel->flash[CUR_N + 3], "fl_reel_up", 1);
                    CUR_SIDE->mask = 1;
                    TeamSel_ClipGoto(CUR_N + 3, CUR_N, TEAMSEL_CLIP_CHIP, "fl_off_start");
                    ChrGrid_MoveDown(gTeamSel->cells[CUR_N], &CUR_MEMBER.col, &CUR_MEMBER.row, gTeamSel->rows[CUR_N]);
                    TeamSel_ClipGoto(CUR_N + 3, CUR_N, TEAMSEL_CLIP_CHIP, "fl_on_start");
                    TeamSel_SetChips(CUR_N);
                    CUR_SIDE->chara = CUR_SIDE->chip[0][CUR_MEMBER.col];
                    TeamSel_RequestFace(CUR_N);
                    Snd_PlaySe(2, 1);
                } else if (gPad[i].gamePressed & 0x200) {
#ifdef PORT
                    if (CUR_CELL.id == TS_ZW) {
                        if (sTsZwCount > 0) {
                            sTsZwRow[CUR_N] = 0;
                            sTsZwCol[CUR_N] = 0;
                            CUR_MEMBER.customCol = 0;
                            CUR_MEMBER.customRow = 0;
                            Flash_GotoLabel(&gTeamSel->flash[CUR_N + 3], "fl_form", 1);
                            CUR_SIDE->mask = 1;
                            TeamSel_ClipGoto(CUR_N + 3, CUR_N, TEAMSEL_CLIP_CHIP, "fl_off_start");
                            TeamSel_ClipGoto(CUR_N + 3, CUR_N, TEAMSEL_CLIP_CUSTOM_CHIP, "fl_on_start");
                            PortTs_ZwSetChips(CUR_N);
                            CUR_SIDE->state = PORT_TS_ZW;
                            PortTs_ZwHover(CUR_N);
                            Snd_PlaySe(2, 0x29);
                        } else {
                            Snd_PlaySe(1, 7);
                        }
                        continue;
                    }
#endif
                    if (CUR_CELL.id == TS_RANDOM) {
                        /* random: straight to the plates; the character is drawn when the costume is confirmed */
                        Flash_GotoLabel(&gTeamSel->flash[CUR_N + 5], "fl_custom_in", 1);
                        TeamSel_ClipGoto(CUR_N + 3, CUR_N, TEAMSEL_CLIP_CHIP, "fl_ok");
                        gTeamSel->plateCount[CUR_N] = (gTeamSel->battleType == 2) ? 1 : 4;
                        if (!(CUR_MEMBER.plate < gTeamSel->plateCount[CUR_N])) {
                            CUR_MEMBER.plate = 0;
                        }
                        TeamSel_ClipGoto(CUR_N + 5, CUR_N, TEAMSEL_CLIP_CUSTOM_PLATE, "fl_on_start");
                        gTeamSel->colorCount[CUR_N] = 2;
                        if (!(CUR_MEMBER.color < gTeamSel->colorCount[CUR_N])) {
                            CUR_MEMBER.color = 0;
                        }
                        CUR_SIDE->state = TEAMSEL_ST_PLATE;
                        Snd_PlaySe(1, 1);
                    } else if (CUR_CELL.id == TS_CUSTOM) {
                        /* the list of saved custom characters, if there is one */
                        if (gTeamSel->customCount[CUR_N] != 0) {
                            ChrGrid_FixCursor(gTeamSel->custom[CUR_N], &CUR_MEMBER.customCol, &CUR_MEMBER.customRow,
                                              TS_CUSTOM_ROWS);
                            CUR_SIDE->flags |= TEAMSEL_SIDE_CUSTOM;
                            Flash_GotoLabel(&gTeamSel->flash[CUR_N + 3], "fl_form", 1);
                            CUR_SIDE->mask = 1;
                            TeamSel_ClipGoto(CUR_N + 3, CUR_N, TEAMSEL_CLIP_CHIP, "fl_off_start");
                            TeamSel_ClipGoto(CUR_N + 3, CUR_N, TEAMSEL_CLIP_CUSTOM_CHIP, "fl_on_start");
                            TeamSel_SetCustomChips(CUR_N);
                            CUR_SIDE->chara = CUR_SIDE->chip[0][CUR_MEMBER.customCol];
                            TeamSel_RequestFace(CUR_N);
                            CUR_SIDE->state = TEAMSEL_ST_CUSTOM;
                            Snd_PlaySe(2, 0x29);
                        } else {
                            Snd_PlaySe(1, 7);
                        }
                    } else if (TeamSel_FitsDp(CUR_N, CUR_SIDE->chara)) {
                        if (CUR_CELL.formCount != 0) {
                            CUR_SIDE->flags |= TEAMSEL_SIDE_FORM;
                            if (!(CUR_MEMBER.form < CUR_CELL.formCount)) {
                                CUR_MEMBER.form = 0;
                            }
                            Flash_GotoLabel(&gTeamSel->flash[CUR_N + 3], "fl_form", 1);
                            CUR_SIDE->mask = 1;
                            TeamSel_ClipGoto(CUR_N + 3, CUR_N, TEAMSEL_CLIP_CHIP, "fl_off_start");
                            TeamSel_ClipGoto(CUR_N + 3, CUR_N, TEAMSEL_CLIP_FORM_CHIP, "fl_on_start");
                            TeamSel_SetGridFormChips(CUR_N);
                            CUR_SIDE->chara = CUR_SIDE->chip[0][CUR_MEMBER.form];
                            TeamSel_RequestFace(CUR_N);
                            CUR_SIDE->state = TEAMSEL_ST_FORM;
                            Snd_PlaySe(2, 0x29);
                        } else if (TeamSel_IsCharaFree(CUR_N, CUR_SIDE->chara)) {
                            Flash_GotoLabel(&gTeamSel->flash[CUR_N + 5], "fl_custom_in", 1);
                            TeamSel_ClipGoto(CUR_N + 3, CUR_N, TEAMSEL_CLIP_CHIP, "fl_ok");
                            gTeamSel->plateCount[CUR_N] = (gTeamSel->battleType == 2) ? 1 : 4;
                            if (!(CUR_MEMBER.plate < gTeamSel->plateCount[CUR_N])) {
                                CUR_MEMBER.plate = 0;
                            }
                            TeamSel_ClipGoto(CUR_N + 5, CUR_N, TEAMSEL_CLIP_CUSTOM_PLATE, "fl_on_start");
                            gTeamSel->colorCount[CUR_N] = ChrTbl_WrapCostume(CUR_SIDE->chara, &CUR_MEMBER.color);
                            CUR_SIDE->state = TEAMSEL_ST_PLATE;
                            Snd_PlaySe(1, 1);
                        } else {
                            Snd_PlaySe(1, 7);
                        }
                    } else {
                        Snd_PlaySe(1, 7);
                    }
                } else if (gPad[i].gamePressed & 0x400) {
                    CUR_SIDE->mask = 0;
                    if (CUR_SIDE->memberCount != 0) {
                        /* back to the member list; the member is as it was */
                        Flash_GotoLabel(&gTeamSel->flash[CUR_N + 3], "fl_out", 1);
                        Flash_GotoLabel(&gTeamSel->flash[CUR_N + 1], "fl_in", 1);
                        TeamSel_ClipGoto(CUR_N + 3, CUR_N, TEAMSEL_CLIP_CHIP, "fl_off_start");
                        TeamSel_ClipGoto(CUR_N + 1, CUR_N, TEAMSEL_CLIP_TEAM, "fl_on_start");
                        CUR_MEMBER = gTeamSel->backup[CUR_N];
                        CUR_SIDE->chara = CUR_MEMBER.chara;
                        TeamSel_RequestFace(CUR_N);
                        TeamSel_SumCost(CUR_N, 0);
                        CUR_SIDE->state = TEAMSEL_ST_TEAM;
                    } else if (gTeamSel->players != TEAMSEL_PLAYERS_TWO) {
                        switch (gTeamSel->base) {
                        case 0:
                            /* leave the screen */
                            ColorFade_StartOut(0, 0, 0, 0x14);
                            *result = 0;
                            break;
                        case 1:
                            /* back to the first team */
                            TeamSel_ClipGoto(i + 4, CUR_N, TEAMSEL_CLIP_CHIP, "fl_off_start");
                            gTeamSel->base = 0;
                            Flash_GotoLabel(&gTeamSel->flash[CUR_N + 1], "fl_fast_in", 1);
                            TeamSel_ClipGoto(CUR_N + 1, CUR_N, TEAMSEL_CLIP_TEAM, "fl_on_start");
                            CUR_SIDE->state = TEAMSEL_ST_TEAM;
                            break;
                        }
                    } else {
                        ColorFade_StartOut(0, 0, 0, 0x14);
                        *result = 0;
                    }
                    Snd_PlaySe(1, 2);
                }
                break;

#ifdef PORT
            case PORT_TS_ZW: { /* the custom characters' reel */
                s32 rows = (sTsZwCount + TS_COLS - 1) / TS_COLS, at = sTsZwRow[CUR_N] * TS_COLS + sTsZwCol[CUR_N];

                CUR_MEMBER.customCol = sTsZwCol[CUR_N]; /* (the reel's cursor: the game's clip of the chip is found by it) */
                if (gPad[i].gameRepeat & 3) {
                    s32 len = PortTs_ZwRowLen(sTsZwRow[CUR_N]);

                    if (len > 1) {
                        TeamSel_ClipGoto(CUR_N + 3, CUR_N, TEAMSEL_CLIP_CUSTOM_CHIP, "fl_off_start");
                        sTsZwCol[CUR_N] = (sTsZwCol[CUR_N] + ((gPad[i].gameRepeat & 1) ? len - 1 : 1)) % len;
                        CUR_MEMBER.customCol = sTsZwCol[CUR_N];
                        TeamSel_ClipGoto(CUR_N + 3, CUR_N, TEAMSEL_CLIP_CUSTOM_CHIP, "fl_on_start");
                        PortTs_ZwHover(CUR_N);
                        Snd_PlaySe(2, 0);
                    }
                } else if ((gPad[i].gameRepeat & 0xC) && rows > 1) {
                    s32 up = (gPad[i].gameRepeat & 8) != 0;

                    Flash_GotoLabel(&gTeamSel->flash[CUR_N + 3], up ? "fl_reel_down" : "fl_reel_up", 1);
                    CUR_SIDE->mask = 1;
                    TeamSel_ClipGoto(CUR_N + 3, CUR_N, TEAMSEL_CLIP_CUSTOM_CHIP, "fl_off_start");
                    sTsZwRow[CUR_N] = (sTsZwRow[CUR_N] + (up ? rows - 1 : 1)) % rows;
                    if (sTsZwCol[CUR_N] >= PortTs_ZwRowLen(sTsZwRow[CUR_N])) {
                        sTsZwCol[CUR_N] = PortTs_ZwRowLen(sTsZwRow[CUR_N]) - 1;
                    }
                    CUR_MEMBER.customCol = sTsZwCol[CUR_N];
                    TeamSel_ClipGoto(CUR_N + 3, CUR_N, TEAMSEL_CLIP_CUSTOM_CHIP, "fl_on_start");
                    PortTs_ZwSetChips(CUR_N);
                    PortTs_ZwHover(CUR_N);
                    Snd_PlaySe(2, up ? 2 : 1);
                } else if ((gPad[i].gamePressed & 0x200) && at < sTsZwCount) { /* chosen: its plates, then its costume */
                    s32 skin = sTsZwSkin[at];

                    if (!TeamSel_FitsDp(CUR_N, CUR_SIDE->chara)) {
                        Snd_PlaySe(1, 7);
                        break;
                    }
                    sTsZwPick[CUR_N] = skin;
                    Flash_GotoLabel(&gTeamSel->flash[CUR_N + 5], "fl_custom_in", 1);
                    TeamSel_ClipGoto(CUR_N + 3, CUR_N, TEAMSEL_CLIP_CUSTOM_CHIP, "fl_ok");
                    gTeamSel->plateCount[CUR_N] = (gTeamSel->battleType == 2) ? 1 : 4;
                    if (!(CUR_MEMBER.plate < gTeamSel->plateCount[CUR_N])) {
                        CUR_MEMBER.plate = 0;
                    }
                    TeamSel_ClipGoto(CUR_N + 5, CUR_N, TEAMSEL_CLIP_CUSTOM_PLATE, "fl_on_start");
                    gTeamSel->colorCount[CUR_N] = Port_SkinCostumes(skin);
                    if (!(CUR_MEMBER.color < gTeamSel->colorCount[CUR_N])) {
                        CUR_MEMBER.color = 0;
                    }
                    CUR_SIDE->state = TEAMSEL_ST_PLATE;
                    Snd_PlaySe(1, 1);
                } else if (gPad[i].gamePressed & 0x400) { /* back to the grid */
                    Flash_GotoLabel(&gTeamSel->flash[CUR_N + 3], "fl_form", 1);
                    CUR_SIDE->mask = 1;
                    TeamSel_ClipGoto(CUR_N + 3, CUR_N, TEAMSEL_CLIP_CUSTOM_CHIP, "fl_off_start");
                    TeamSel_ClipGoto(CUR_N + 3, CUR_N, TEAMSEL_CLIP_CHIP, "fl_on_start");
                    sTsZwHover[CUR_N] = -1;
                    TeamSel_SetChips(CUR_N);
                    CUR_SIDE->chara = CUR_SIDE->chip[0][CUR_MEMBER.col];
                    TeamSel_RequestFace(CUR_N);
                    CUR_SIDE->state = TEAMSEL_ST_GRID;
                    Snd_PlaySe(2, 0x29);
                }
                break;
            }
#endif
            case TEAMSEL_ST_FORM:
                if (gPad[i].gameRepeat & 1) {
                    TeamSel_ClipGoto(CUR_N + 3, CUR_N, TEAMSEL_CLIP_FORM_CHIP, "fl_off_start");
                    ChrGrid_PrevForm(CUR_SIDE->chip[0], &CUR_MEMBER.form);
                    TeamSel_ClipGoto(CUR_N + 3, CUR_N, TEAMSEL_CLIP_FORM_CHIP, "fl_on_start");
                    CUR_SIDE->chara = CUR_SIDE->chip[0][CUR_MEMBER.form];
                    TeamSel_RequestFace(CUR_N);
                    Snd_PlaySe(2, 0);
                } else if (gPad[i].gameRepeat & 2) {
                    TeamSel_ClipGoto(CUR_N + 3, CUR_N, TEAMSEL_CLIP_FORM_CHIP, "fl_off_start");
                    ChrGrid_NextForm(CUR_SIDE->chip[0], &CUR_MEMBER.form);
                    TeamSel_ClipGoto(CUR_N + 3, CUR_N, TEAMSEL_CLIP_FORM_CHIP, "fl_on_start");
                    CUR_SIDE->chara = CUR_SIDE->chip[0][CUR_MEMBER.form];
                    TeamSel_RequestFace(CUR_N);
                    Snd_PlaySe(2, 0);
                } else if (gPad[i].gamePressed & 0x200) {
                    if (!TeamSel_FitsDp(CUR_N, CUR_SIDE->chara)) {
                        Snd_PlaySe(1, 7);
                    } else if (!TeamSel_IsCharaFree(CUR_N, CUR_SIDE->chara)) {
                        Snd_PlaySe(1, 7);
                    } else {
                        Flash_GotoLabel(&gTeamSel->flash[CUR_N + 5], "fl_custom_in", 1);
                        TeamSel_ClipGoto(CUR_N + 3, CUR_N, TEAMSEL_CLIP_FORM_CHIP, "fl_ok");
                        if (CUR_SIDE->flags & TEAMSEL_SIDE_CUSTOM) {
                            gTeamSel->plateCount[CUR_N] = (gTeamSel->battleType == 2) ? 1 : 2;
                            if (!(CUR_MEMBER.plate < gTeamSel->plateCount[CUR_N])) {
                                CUR_MEMBER.plate = 0;
                            }
                        } else {
                            gTeamSel->plateCount[CUR_N] = (gTeamSel->battleType == 2) ? 1 : 4;
                            if (!(CUR_MEMBER.plate < gTeamSel->plateCount[CUR_N])) {
                                CUR_MEMBER.plate = 0;
                            }
                        }
                        TeamSel_ClipGoto(CUR_N + 5, CUR_N, TEAMSEL_CLIP_CUSTOM_PLATE, "fl_on_start");
                        gTeamSel->colorCount[CUR_N] = ChrTbl_WrapCostume(CUR_SIDE->chara, &CUR_MEMBER.color);
                        CUR_SIDE->state = TEAMSEL_ST_PLATE;
                        Snd_PlaySe(1, 1);
                    }
                } else if (gPad[i].gamePressed & 0x400) {
                    CUR_SIDE->flags ^= TEAMSEL_SIDE_FORM;
                    Flash_GotoLabel(&gTeamSel->flash[CUR_N + 3], "fl_form", 1);
                    CUR_SIDE->mask = 1;
                    if (CUR_SIDE->flags & TEAMSEL_SIDE_CUSTOM) {
                        TeamSel_ClipGoto(CUR_N + 3, CUR_N, TEAMSEL_CLIP_FORM_CHIP, "fl_off_start");
                        TeamSel_ClipGoto(CUR_N + 3, CUR_N, TEAMSEL_CLIP_CUSTOM_CHIP, "fl_on_start");
                        TeamSel_SetCustomChips(CUR_N);
                        CUR_SIDE->chara = CUR_SIDE->chip[0][CUR_MEMBER.customCol];
                        TeamSel_RequestFace(CUR_N);
                        CUR_SIDE->state = TEAMSEL_ST_CUSTOM;
                    } else {
                        TeamSel_ClipGoto(CUR_N + 3, CUR_N, TEAMSEL_CLIP_FORM_CHIP, "fl_off_start");
                        TeamSel_ClipGoto(CUR_N + 3, CUR_N, TEAMSEL_CLIP_CHIP, "fl_on_start");
                        TeamSel_SetChips(CUR_N);
                        CUR_SIDE->chara = CUR_SIDE->chip[0][CUR_MEMBER.col];
                        TeamSel_RequestFace(CUR_N);
                        CUR_SIDE->state = TEAMSEL_ST_GRID;
                    }
                    Snd_PlaySe(2, 0x29);
                }
                break;

            case TEAMSEL_ST_PLATE:
                if (gPad[i].gameRepeat & 8) {
                    if (gTeamSel->plateCount[CUR_N] < 2) {
                        continue;
                    }
                    TeamSel_ClipGoto(CUR_N + 5, CUR_N, TEAMSEL_CLIP_CUSTOM_PLATE, "fl_off_start");
                    CUR_MEMBER.plate--;
                    if (CUR_MEMBER.plate < 0) {
                        CUR_MEMBER.plate = gTeamSel->plateCount[CUR_N] - 1;
                    }
                    TeamSel_ClipGoto(CUR_N + 5, CUR_N, TEAMSEL_CLIP_CUSTOM_PLATE, "fl_on_start");
                    Snd_PlaySe(1, 0);
                } else if (gPad[i].gameRepeat & 4) {
                    if (gTeamSel->plateCount[CUR_N] < 2) {
                        continue;
                    }
                    TeamSel_ClipGoto(CUR_N + 5, CUR_N, TEAMSEL_CLIP_CUSTOM_PLATE, "fl_off_start");
                    CUR_MEMBER.plate++;
                    if (!(CUR_MEMBER.plate < gTeamSel->plateCount[CUR_N])) {
                        CUR_MEMBER.plate = 0;
                    }
                    TeamSel_ClipGoto(CUR_N + 5, CUR_N, TEAMSEL_CLIP_CUSTOM_PLATE, "fl_on_start");
                    Snd_PlaySe(1, 0);
                } else if (gPad[i].gamePressed & ((CUR_N == 0) ? 2 : 1)) {
                    /* towards the middle of the screen: look at the item set of the plate */
                    if (CUR_MEMBER.plate <= 0) {
                        continue;
                    }
                    if (CUR_CELL.id != TS_RANDOM) {
                        TeamSel_ClipGoto(CUR_N + 5, CUR_N, TEAMSEL_CLIP_CUSTOM_PLATE, "fl_ok");
                        if (CUR_CELL.id == TS_CUSTOM) {
                            ItemPanel_SetChara(CUR_N, CUR_SIDE->chara, CUR_MEMBER.customCol + CUR_MEMBER.customRow * TS_COLS, 0, 1);
                        } else {
                            ItemPanel_SetChara(CUR_N, CUR_SIDE->chara, CUR_MEMBER.row * TS_COLS + CUR_MEMBER.col,
                                          CUR_MEMBER.plate - 1, 0);
                        }
                        ItemPanel_Show(CUR_N);
                        CUR_SIDE->flags |= TEAMSEL_SIDE_PANEL;
                        CUR_SIDE->state = TEAMSEL_ST_PANEL;
                    }
                } else if (gPad[i].gamePressed & 0x200) {
                    Flash_GotoLabel(&gTeamSel->flash[CUR_N + 5], "fl_color_in", 1);
                    TeamSel_ClipGoto(CUR_N + 5, CUR_N, TEAMSEL_CLIP_CUSTOM_PLATE, "fl_ok");
                    TeamSel_ClipGoto(CUR_N + 5, CUR_N, TEAMSEL_CLIP_COLOR_PLATE, "fl_on_start");
                    CUR_SIDE->state = TEAMSEL_ST_COLOR;
                    Snd_PlaySe(1, 1);
                } else if (gPad[i].gamePressed & 0x400) {
                    Flash_GotoLabel(&gTeamSel->flash[CUR_N + 5], "fl_custom_cansel", 1);
                    TeamSel_ClipGoto(CUR_N + 5, CUR_N, TEAMSEL_CLIP_CUSTOM_PLATE, "fl_off_start");
#ifdef PORT
                    if (sTsZwPick[CUR_N] >= 0) { /* (a warrior's plates: back to the reel) */
                        sTsZwPick[CUR_N] = -1;
                        TeamSel_ClipGoto(CUR_N + 3, CUR_N, TEAMSEL_CLIP_CUSTOM_CHIP, "fl_on_start");
                        CUR_SIDE->state = PORT_TS_ZW;
                        Snd_PlaySe(1, 2);
                        break;
                    }
#endif
                    if (CUR_SIDE->flags & TEAMSEL_SIDE_FORM) {
                        TeamSel_ClipGoto(CUR_N + 3, CUR_N, TEAMSEL_CLIP_FORM_CHIP, "fl_on_start");
                        CUR_SIDE->state = TEAMSEL_ST_FORM;
                    } else if (CUR_SIDE->flags & TEAMSEL_SIDE_CUSTOM) {
                        TeamSel_ClipGoto(CUR_N + 3, CUR_N, TEAMSEL_CLIP_CUSTOM_CHIP, "fl_on_start");
                        CUR_SIDE->state = TEAMSEL_ST_CUSTOM;
                    } else {
                        TeamSel_ClipGoto(CUR_N + 3, CUR_N, TEAMSEL_CLIP_CHIP, "fl_on_start");
                        CUR_SIDE->state = TEAMSEL_ST_GRID;
                    }
                    Snd_PlaySe(1, 2);
                }
                break;

            case TEAMSEL_ST_PANEL:
                r = ItemPanel_Input(CUR_N, i);
                if (r > 0) {
                    ItemHelp_Open();
                    gTeamSel->help = r - 1;
                    CUR_SIDE->state = TEAMSEL_ST_PANEL_HELP;
                } else if (r < 0) {
                    ItemPanel_Hide(CUR_N);
                    CUR_SIDE->flags &= ~TEAMSEL_SIDE_PANEL;
                    TeamSel_ClipGoto(CUR_N + 5, CUR_N, TEAMSEL_CLIP_CUSTOM_PLATE, "fl_on_start");
                    CUR_SIDE->state = TEAMSEL_ST_PLATE;
                }
                break;

            case TEAMSEL_ST_PANEL_HELP:
                if (gPad[i].gamePressed & 0x600) {
                    ItemHelp_Close();
                    CUR_SIDE->state = TEAMSEL_ST_PANEL;
                    Snd_PlaySe(1, 2);
                }
                break;

            case TEAMSEL_ST_COLOR:
                if (gPad[i].gameRepeat & 1) {
                    TeamSel_ClipGoto(CUR_N + 5, CUR_N, TEAMSEL_CLIP_COLOR_PLATE, "fl_off_start");
                    CUR_MEMBER.color--;
                    if (CUR_MEMBER.color < 0) {
                        CUR_MEMBER.color = gTeamSel->colorCount[CUR_N] - 1;
                    }
                    TeamSel_ClipGoto(CUR_N + 5, CUR_N, TEAMSEL_CLIP_COLOR_PLATE, "fl_on_start");
                    Snd_PlaySe(1, 0);
                } else if (gPad[i].gameRepeat & 2) {
                    TeamSel_ClipGoto(CUR_N + 5, CUR_N, TEAMSEL_CLIP_COLOR_PLATE, "fl_off_start");
                    CUR_MEMBER.color++;
                    if (!(CUR_MEMBER.color < gTeamSel->colorCount[CUR_N])) {
                        CUR_MEMBER.color = 0;
                    }
                    TeamSel_ClipGoto(CUR_N + 5, CUR_N, TEAMSEL_CLIP_COLOR_PLATE, "fl_on_start");
                    Snd_PlaySe(1, 0);
                } else if (gPad[i].gamePressed & 0x200) {
#ifdef PORT
                    if((onlinePick?onlinePickCpu:TagSession_Selected()&&TagSession_Owner(CUR_N,CUR_SIDE->cur)<0) && cpuApproved!=CUR_N*5+CUR_SIDE->cur) {
                        cpuPrompt=CUR_N*5+CUR_SIDE->cur;
                        cpuPromptLevel=onlinePick?onlinePickLevel:TagSession_CpuSetting(CUR_N,CUR_SIDE->cur);
                        if(cpuLastConfirmed>=0 && cpuLastConfirmed<5)cpuPromptLevel=cpuLastConfirmed;
                        Port_TagCpuPromptTrace(0,cpuPrompt,cpuPromptLevel);
                        Snd_PlaySe(1,1);continue;
                    }
                    cpuApproved=-1;
#endif
                    /* the member is complete: fix the character and its item set */
                    CUR_SIDE->mask = 0;
                    Flash_GotoLabel(&gTeamSel->flash[CUR_N + 5], "fl_color_ok", 1);
                    Flash_GotoLabel(&gTeamSel->flash[CUR_N + 3], "fl_out", 1);
                    Flash_GotoLabel(&gTeamSel->flash[CUR_N + 1], "fl_in", 1);
                    TeamSel_ClipGoto(CUR_N + 5, CUR_N, TEAMSEL_CLIP_COLOR_PLATE, "fl_ok");
                    TeamSel_ClipGoto(CUR_N + 5, CUR_N, TEAMSEL_CLIP_CUSTOM_PLATE, "fl_off_start");
#ifdef PORT
                    if (CUR_SIDE->cur >= 0 && CUR_SIDE->cur < 5) {
                        sTsMemberSkin[CUR_N][CUR_SIDE->cur] = sTsZwPick[CUR_N];
                    }
                    if (sTsZwPick[CUR_N] >= 0) { /* a warrior: its fighter, the tile's item sets */
                        s32 ch = Port_SkinChara(sTsZwPick[CUR_N]);

                        CUR_MEMBER.chara = GRID_REAL_CHAR(ch) ? ch : 0;
                        if (CUR_MEMBER.plate != 0) {
                            CUR_ITEMS = TS_SAVE->custom[CUR_MEMBER.row * TS_COLS + CUR_MEMBER.col].set[CUR_MEMBER.plate - 1];
                        } else {
                            memset(&CUR_ITEMS, 0, sizeof(TsItemSet));
                        }
                        TeamSel_ClipGoto(CUR_N + 3, CUR_N, TEAMSEL_CLIP_CUSTOM_CHIP, "fl_off_start");
                        sTsZwPick[CUR_N] = -1;
                        sTsZwHover[CUR_N] = -1;
                    } else
#endif
                    if (CUR_SIDE->flags & TEAMSEL_SIDE_FORM) {
                        CUR_MEMBER.chara = CUR_SIDE->chip[0][CUR_MEMBER.form];
                        if (CUR_MEMBER.plate != 0) {
                            if (CUR_CELL.id == TS_CUSTOM) {
                                CUR_ITEMS = TS_SAVE->rec[CUR_MEMBER.customCol + CUR_MEMBER.customRow * TS_COLS].items;
                            } else {
                                CUR_ITEMS = SAVE_CUSTOM_AT(TS_SAVE, CUR_MEMBER.row * TS_COLS + CUR_MEMBER.col).set[CUR_MEMBER.plate - 1];
                            }
                        } else {
                            memset(&CUR_ITEMS, 0, sizeof(TsItemSet));
                        }
                        TeamSel_ClipGoto(CUR_N + 3, CUR_N, TEAMSEL_CLIP_FORM_CHIP, "fl_off_start");
                    } else if (CUR_SIDE->flags & TEAMSEL_SIDE_CUSTOM) {
                        CUR_MEMBER.chara = CUR_SIDE->chip[0][CUR_MEMBER.customCol];
                        if (CUR_MEMBER.plate != 0) {
                            CUR_ITEMS = TS_SAVE->rec[CUR_MEMBER.customCol + CUR_MEMBER.customRow * TS_COLS].items;
                        } else {
                            memset(&CUR_ITEMS, 0, sizeof(TsItemSet));
                        }
                        TeamSel_ClipGoto(CUR_N + 3, CUR_N, TEAMSEL_CLIP_CUSTOM_CHIP, "fl_off_start");
                    } else {
                        if (CUR_CELL.id == TS_RANDOM) {
                            /* draw a character (and one of its forms) until one is not related to another member */
                            do {
                                for (;;) {
                                    idx = Rand_Range(gTeamSel->masterCount[CUR_N]);
                                    if (GRID_REAL_CHAR(gTeamSel->cells[CUR_N][idx].id)) {
                                        chara = gTeamSel->cells[CUR_N][idx].id;
                                        break;
                                    }
                                }
                                if (gTeamSel->cells[CUR_N][idx].formCount != 0) {
                                    chara = gTeamSel->cells[CUR_N][idx]
                                                .form[Rand_Range(gTeamSel->cells[CUR_N][idx].formCount)];
                                }
                            } while (!TeamSel_IsCharaFree(CUR_N, chara));
                            CUR_MEMBER.chara = chara;
                        } else {
                            CUR_MEMBER.chara = CUR_SIDE->chip[0][CUR_MEMBER.col];
                            idx = CUR_MEMBER.col + CUR_MEMBER.row * TS_COLS;
                        }
                        if (CUR_MEMBER.plate != 0) {
                            CUR_ITEMS = SAVE_CUSTOM_AT(TS_SAVE, idx).set[CUR_MEMBER.plate - 1];
                        } else {
                            memset(&CUR_ITEMS, 0, sizeof(TsItemSet));
                        }
                        TeamSel_ClipGoto(CUR_N + 3, CUR_N, TEAMSEL_CLIP_CHIP, "fl_off_start");
                    }
                    TeamSel_ClipGoto(CUR_N + 1, CUR_N, TEAMSEL_CLIP_TEAM, "fl_off_start");
                    if (CUR_SIDE->cur == CUR_SIDE->memberCount) {
                        /* it was a new member: the cursor goes to the next free slot */
                        CUR_SIDE->memberCount = CUR_SIDE->cur + 1;
                        CUR_SIDE->cur = CUR_SIDE->memberCount;
#ifdef PORT
                        if(CUR_SIDE->cur>=Port_RankedTeamLimit())CUR_SIDE->cur=TS_CUR_MENU; /* (ranked: a team of three, as DBT-NX) */
#endif
                    }
#ifdef PORT
                    if(TagSession_Selected()) {
                        /* Reconfirming a retained human slot must hand off just
                           like a newly added fighter. Hovering a slot does not. */
                        if(CUR_SIDE->cur<CUR_SIDE->memberCount &&
                           TagSession_Owner(CUR_N,CUR_SIDE->cur)>=0)
                            CUR_SIDE->cur++;
                        tagSelectionCommitted++;
                    }
                    if(TagSession_Selected() && CUR_SIDE->cur>=TagSession_Size(CUR_N)) CUR_SIDE->cur=TS_CUR_MENU;
#endif
                    TeamSel_SetTeamTex(CUR_N);
                    TeamSel_ClipGoto(CUR_N + 1, CUR_N, TEAMSEL_CLIP_TEAM, "fl_on_start");
                    if (CUR_SIDE->cur == TS_CUR_MENU) {
                        CUR_SIDE->chara = CUR_SIDE->member[0].chara;
                        TeamSel_RequestFace(CUR_N);
                    }
                    if (CUR_SIDE->flags & TEAMSEL_SIDE_FORM) {
                        CUR_SIDE->flags ^= TEAMSEL_SIDE_FORM;
                    }
                    if (CUR_SIDE->flags & TEAMSEL_SIDE_CUSTOM) {
                        CUR_SIDE->flags ^= TEAMSEL_SIDE_CUSTOM;
                    }
                    CUR_SIDE->state = TEAMSEL_ST_TEAM;
                    Snd_PlaySe(1, 1);
                } else if (gPad[i].gamePressed & 0x400) {
                    Flash_GotoLabel(&gTeamSel->flash[CUR_N + 5], "fl_color_cansel", 1);
                    TeamSel_ClipGoto(CUR_N + 5, CUR_N, TEAMSEL_CLIP_COLOR_PLATE, "fl_off_start");
                    TeamSel_ClipGoto(CUR_N + 5, CUR_N, TEAMSEL_CLIP_CUSTOM_PLATE, "fl_on_start");
                    CUR_SIDE->state = TEAMSEL_ST_PLATE;
                    Snd_PlaySe(1, 2);
                }
                break;

            case TEAMSEL_ST_TEAM:
                if (TeamSel_NavRepeat(i) & 1) {
                    TeamSel_ClipGoto(CUR_N + 1, CUR_N, TEAMSEL_CLIP_TEAM, "fl_off_start");
                    CUR_SIDE->cur--;
                    if (CUR_SIDE->cur < 0) {
                        CUR_SIDE->cur = TS_CUR_MENU;
                    } else if (CUR_SIDE->cur > CUR_SIDE->memberCount) {
                        CUR_SIDE->cur = CUR_SIDE->memberCount;
#ifdef PORT
                        if(CUR_SIDE->cur>=Port_RankedTeamLimit())CUR_SIDE->cur=Port_RankedTeamLimit()-1;
#endif
                    }
#ifdef PORT
                    if(TagSession_Selected() && CUR_SIDE->cur!=TS_CUR_MENU && CUR_SIDE->cur>=TagSession_Size(CUR_N))
                        CUR_SIDE->cur=TagSession_Size(CUR_N)-1;
#endif
                    TeamSel_ClipGoto(CUR_N + 1, CUR_N, TEAMSEL_CLIP_TEAM, "fl_on_start");
                    if (CUR_SIDE->cur == TS_CUR_MENU) {
                        CUR_SIDE->chara = CUR_SIDE->member[0].chara;
                    } else {
                        CUR_SIDE->chara = CUR_MEMBER.chara;
                    }
                    TeamSel_RequestFace(CUR_N);
                    Snd_PlaySe(1, 0);
                } else if (TeamSel_NavRepeat(i) & 2) {
                    TeamSel_ClipGoto(CUR_N + 1, CUR_N, TEAMSEL_CLIP_TEAM, "fl_off_start");
                    CUR_SIDE->cur++;
                    if (CUR_SIDE->cur > TS_CUR_MENU) {
                        CUR_SIDE->cur = 0;
#ifdef PORT
                    } else if (CUR_SIDE->cur >= Port_RankedTeamLimit() || CUR_SIDE->cur > CUR_SIDE->memberCount) {
#else
                    } else if (CUR_SIDE->cur > CUR_SIDE->memberCount) {
#endif
                        CUR_SIDE->cur = TS_CUR_MENU;
                    }
#ifdef PORT
                    if(TagSession_Selected() && CUR_SIDE->cur>=TagSession_Size(CUR_N)) CUR_SIDE->cur=TS_CUR_MENU;
#endif
                    TeamSel_ClipGoto(CUR_N + 1, CUR_N, TEAMSEL_CLIP_TEAM, "fl_on_start");
                    if (CUR_SIDE->cur == TS_CUR_MENU) {
                        CUR_SIDE->chara = CUR_SIDE->member[0].chara;
                    } else {
                        CUR_SIDE->chara = CUR_MEMBER.chara;
                    }
                    TeamSel_RequestFace(CUR_N);
                    Snd_PlaySe(1, 0);
#ifdef PORT
                } else if ((TeamSel_NavRepeat(i) & 4) && CUR_SIDE->cur != TS_CUR_MENU && CUR_SIDE->memberCount != 0 &&
                           !Port_NetSession()) {
                    /* down: to the End plate drawn under the team (port_charsel.c); offline only, so both
                       machines of an online match keep reading the pad the same way */
                    TeamSel_ClipGoto(CUR_N + 1, CUR_N, TEAMSEL_CLIP_TEAM, "fl_off_start");
                    CUR_SIDE->cur = TS_CUR_MENU;
                    TeamSel_ClipGoto(CUR_N + 1, CUR_N, TEAMSEL_CLIP_TEAM, "fl_on_start");
                    CUR_SIDE->chara = CUR_SIDE->member[0].chara;
                    TeamSel_RequestFace(CUR_N);
                    Snd_PlaySe(1, 0);
                } else if ((TeamSel_NavRepeat(i) & 8) && CUR_SIDE->cur == TS_CUR_MENU && !Port_NetSession()) {
                    /* up: back from End to the first free slot (or the last member) */
                    TeamSel_ClipGoto(CUR_N + 1, CUR_N, TEAMSEL_CLIP_TEAM, "fl_off_start");
                    CUR_SIDE->cur = CUR_SIDE->memberCount < TS_CUR_MENU ? CUR_SIDE->memberCount : TS_CUR_MENU - 1;
                    if (TagSession_Selected() && CUR_SIDE->cur >= TagSession_Size(CUR_N))
                        CUR_SIDE->cur = TagSession_Size(CUR_N) - 1;
                    TeamSel_ClipGoto(CUR_N + 1, CUR_N, TEAMSEL_CLIP_TEAM, "fl_on_start");
                    CUR_SIDE->chara = CUR_MEMBER.chara;
                    TeamSel_RequestFace(CUR_N);
                    Snd_PlaySe(1, 0);
#endif
                } else if (gPad[i].gamePressed & 0x200) {
                    if (CUR_SIDE->cur != TS_CUR_MENU) {
                        /* choose (or change) the member under the cursor */
                        TeamSel_SumCost(CUR_N, 1);
                        Flash_GotoLabel(&gTeamSel->flash[CUR_N + 1], "fl_out", 1);
                        Flash_GotoLabel(&gTeamSel->flash[CUR_N + 3], "fl_in", 1);
                        TeamSel_ClipGoto(CUR_N + 1, CUR_N, TEAMSEL_CLIP_TEAM, "fl_ok");
                        TeamSel_ClipGoto(CUR_N + 3, CUR_N, TEAMSEL_CLIP_CHIP, "fl_on_start");
                        TeamSel_SetChips(CUR_N);
                        CUR_SIDE->chara = CUR_SIDE->chip[0][CUR_MEMBER.col];
                        TeamSel_RequestFace(CUR_N);
                        gTeamSel->backup[CUR_N] = CUR_MEMBER;
                        CUR_SIDE->state = TEAMSEL_ST_GRID;
#ifdef PORT
                        if(TagSession_Selected()) {
                            s32 owner=TagSession_Owner(CUR_N,CUR_SIDE->cur);
                            tagSelector=owner<0?0:owner;
                        }
#endif
                        Snd_PlaySe(1, 1);
                    } else if (CUR_SIDE->memberCount != 0
#ifdef PORT
                               && (!TagSession_Selected() || CUR_SIDE->memberCount>=TagSession_MinSize(CUR_N))
                               && CUR_SIDE->memberCount >= Port_RankedTeamMin() /* (as DBT-NX: Bt3Online_TeamMin) */
#endif
                    ) {
                        /* the team is complete */
                        Flash_GotoLabel(&gTeamSel->flash[CUR_N + 1], "fl_out", 1);
                        TeamSel_ClipGoto(CUR_N + 1, CUR_N, TEAMSEL_CLIP_TEAM, "fl_ok");
                        CUR_SIDE->state = TEAMSEL_ST_DONE;
                        if (gTeamSel->players != TEAMSEL_PLAYERS_TWO && gTeamSel->base == 0
#ifdef PORT
                            && !(TagSession_Selected() && (TagSession_Mode()==TAG_MODE_GAUNTLET || TagSession_Mode()==TAG_MODE_TOURNAMENT))
#endif
                        ) {
                            /* one pad: it goes on to the second team */
                            gTeamSel->base = 1;
                            TeamSel_ClipGoto(CUR_N + 3, CUR_N, TEAMSEL_CLIP_CHIP, "fl_on_start");
                            CUR_SIDE->state = TEAMSEL_ST_GRID;
                        }
                        Snd_PlaySe(1, 1);
                    } else {
                        Snd_PlaySe(1, 7);
                    }
                } else if (gPad[i].gamePressed & 0x400) {
                    /* remove a member */
                    if (CUR_SIDE->memberCount == 1) {
                        Flash_GotoLabel(&gTeamSel->flash[CUR_N + 1], "fl_out", 1);
                        Flash_GotoLabel(&gTeamSel->flash[CUR_N + 3], "fl_in", 1);
                        TeamSel_ClipGoto(CUR_N + 1, CUR_N, TEAMSEL_CLIP_TEAM, "fl_ok");
                        CUR_SIDE->cur = 0;
                        TeamSel_ClipGoto(CUR_N + 3, CUR_N, TEAMSEL_CLIP_CHIP, "fl_on_start");
                        TeamSel_SetChips(CUR_N);
                        CUR_SIDE->chara = CUR_SIDE->chip[0][CUR_MEMBER.col];
                        TeamSel_RequestFace(CUR_N);
                        CUR_SIDE->state = TEAMSEL_ST_GRID;
                    } else if (CUR_SIDE->cur == TS_CUR_MENU) {
                        TeamSel_RemoveMember(CUR_N, CUR_SIDE->memberCount - 1);
                    } else if (CUR_SIDE->cur == CUR_SIDE->memberCount) {
                        TeamSel_RemoveMember(CUR_N, CUR_SIDE->cur - 1);
                        TeamSel_ClipGoto(CUR_N + 1, CUR_N, TEAMSEL_CLIP_TEAM, "fl_off_start");
                        CUR_SIDE->cur--;
                        TeamSel_ClipGoto(CUR_N + 1, CUR_N, TEAMSEL_CLIP_TEAM, "fl_on_start");
                        CUR_SIDE->chara = CUR_MEMBER.chara;
                        TeamSel_RequestFace(CUR_N);
                    } else {
                        TeamSel_RemoveMember(CUR_N, CUR_SIDE->cur);
                        CUR_SIDE->chara = CUR_MEMBER.chara;
                        TeamSel_RequestFace(CUR_N);
                    }
                    CUR_SIDE->memberCount--;
                    TeamSel_SetTeamTex(CUR_N);
                    Snd_PlaySe(1, 2);
                }
                break;

            case TEAMSEL_ST_CUSTOM:
                if (gPad[i].gameRepeat & 1) {
                    TeamSel_ClipGoto(CUR_N + 3, CUR_N, TEAMSEL_CLIP_CUSTOM_CHIP, "fl_off_start");
                    ChrGrid_MoveLeft(gTeamSel->custom[CUR_N], &CUR_MEMBER.customCol, CUR_MEMBER.customRow);
                    TeamSel_ClipGoto(CUR_N + 3, CUR_N, TEAMSEL_CLIP_CUSTOM_CHIP, "fl_on_start");
                    CUR_SIDE->chara = CUR_SIDE->chip[0][CUR_MEMBER.customCol];
                    TeamSel_RequestFace(CUR_N);
                    Snd_PlaySe(2, 0);
                } else if (gPad[i].gameRepeat & 2) {
                    TeamSel_ClipGoto(CUR_N + 3, CUR_N, TEAMSEL_CLIP_CUSTOM_CHIP, "fl_off_start");
                    ChrGrid_MoveRight(gTeamSel->custom[CUR_N], &CUR_MEMBER.customCol, CUR_MEMBER.customRow);
                    TeamSel_ClipGoto(CUR_N + 3, CUR_N, TEAMSEL_CLIP_CUSTOM_CHIP, "fl_on_start");
                    CUR_SIDE->chara = CUR_SIDE->chip[0][CUR_MEMBER.customCol];
                    TeamSel_RequestFace(CUR_N);
                    Snd_PlaySe(2, 0);
                } else if (gPad[i].gameRepeat & 8) {
                    Flash_GotoLabel(&gTeamSel->flash[CUR_N + 3], "fl_reel_down", 1);
                    CUR_SIDE->mask = 1;
                    TeamSel_ClipGoto(CUR_N + 3, CUR_N, TEAMSEL_CLIP_CUSTOM_CHIP, "fl_off_start");
                    ChrGrid_MoveUp(gTeamSel->custom[CUR_N], &CUR_MEMBER.customCol, &CUR_MEMBER.customRow, TS_CUSTOM_ROWS);
                    TeamSel_ClipGoto(CUR_N + 3, CUR_N, TEAMSEL_CLIP_CUSTOM_CHIP, "fl_on_start");
                    TeamSel_SetCustomChips(CUR_N);
                    CUR_SIDE->chara = CUR_SIDE->chip[0][CUR_MEMBER.customCol];
                    TeamSel_RequestFace(CUR_N);
                    Snd_PlaySe(2, 2);
                } else if (gPad[i].gameRepeat & 4) {
                    Flash_GotoLabel(&gTeamSel->flash[CUR_N + 3], "fl_reel_up", 1);
                    CUR_SIDE->mask = 1;
                    TeamSel_ClipGoto(CUR_N + 3, CUR_N, TEAMSEL_CLIP_CUSTOM_CHIP, "fl_off_start");
                    ChrGrid_MoveDown(gTeamSel->custom[CUR_N], &CUR_MEMBER.customCol, &CUR_MEMBER.customRow, TS_CUSTOM_ROWS);
                    TeamSel_ClipGoto(CUR_N + 3, CUR_N, TEAMSEL_CLIP_CUSTOM_CHIP, "fl_on_start");
                    TeamSel_SetCustomChips(CUR_N);
                    CUR_SIDE->chara = CUR_SIDE->chip[0][CUR_MEMBER.customCol];
                    TeamSel_RequestFace(CUR_N);
                    Snd_PlaySe(2, 1);
                } else if (gPad[i].gamePressed & 0x200) {
                    if (!TeamSel_FitsDp(CUR_N, CUR_SIDE->chara)) {
                        Snd_PlaySe(1, 7);
                    } else if (CUR_CUSTOM_CELL.formCount != 0) {
                        CUR_SIDE->flags |= TEAMSEL_SIDE_FORM;
                        if (!(CUR_MEMBER.form < CUR_CUSTOM_CELL.formCount)) {
                            CUR_MEMBER.form = 0;
                        }
                        Flash_GotoLabel(&gTeamSel->flash[CUR_N + 3], "fl_form", 1);
                        CUR_SIDE->mask = 1;
                        TeamSel_ClipGoto(CUR_N + 3, CUR_N, TEAMSEL_CLIP_CUSTOM_CHIP, "fl_off_start");
                        TeamSel_ClipGoto(CUR_N + 3, CUR_N, TEAMSEL_CLIP_FORM_CHIP, "fl_on_start");
                        TeamSel_SetFormChips(CUR_N);
                        CUR_SIDE->chara = CUR_SIDE->chip[0][CUR_MEMBER.form];
                        TeamSel_RequestFace(CUR_N);
                        CUR_SIDE->state = TEAMSEL_ST_FORM;
                        Snd_PlaySe(2, 0x29);
                    } else if (TeamSel_IsCharaFree(CUR_N, CUR_SIDE->chara)) {
                        Flash_GotoLabel(&gTeamSel->flash[CUR_N + 5], "fl_custom_in", 1);
                        TeamSel_ClipGoto(CUR_N + 3, CUR_N, TEAMSEL_CLIP_CUSTOM_CHIP, "fl_ok");
                        gTeamSel->plateCount[CUR_N] = (gTeamSel->battleType == 2) ? 1 : 2;
                        if (!(CUR_MEMBER.plate < gTeamSel->plateCount[CUR_N])) {
                            CUR_MEMBER.plate = 0;
                        }
                        TeamSel_ClipGoto(CUR_N + 5, CUR_N, TEAMSEL_CLIP_CUSTOM_PLATE, "fl_on_start");
                        gTeamSel->colorCount[CUR_N] = ChrTbl_WrapCostume(CUR_SIDE->chara, &CUR_MEMBER.color);
                        CUR_SIDE->state = TEAMSEL_ST_PLATE;
                        Snd_PlaySe(1, 1);
                    } else {
                        Snd_PlaySe(1, 7);
                    }
                } else if (gPad[i].gamePressed & 0x400) {
                    CUR_SIDE->flags ^= TEAMSEL_SIDE_CUSTOM;
                    Flash_GotoLabel(&gTeamSel->flash[CUR_N + 3], "fl_form", 1);
                    CUR_SIDE->mask = 1;
                    TeamSel_ClipGoto(CUR_N + 3, CUR_N, TEAMSEL_CLIP_CUSTOM_CHIP, "fl_off_start");
                    TeamSel_ClipGoto(CUR_N + 3, CUR_N, TEAMSEL_CLIP_CHIP, "fl_on_start");
                    TeamSel_SetChips(CUR_N);
                    CUR_SIDE->chara = CUR_SIDE->chip[0][CUR_MEMBER.col];
                    TeamSel_RequestFace(CUR_N);
                    CUR_SIDE->state = TEAMSEL_ST_GRID;
                    Snd_PlaySe(2, 0x29);
                }
                break;

            case TEAMSEL_ST_DONE:
                if (gTeamSel->flags & TEAMSEL_STAGE) {
                    continue;
                }
                if (gTeamSel->side[(i + gTeamSel->base) ^ 1]->state == TEAMSEL_ST_DONE) {
#ifdef PORT
                    if(TagSession_Selected() && TagSession_Mode()==TAG_MODE_TOURNAMENT) {
                        gTeamSel->flags|=TEAMSEL_DECIDED|TEAMSEL_LEAVING;
                        gTeamSel->timer=15;gTeamSel->faceMask=0;break;
                    }
#endif
                    /* both teams are complete: on to the stage */
                    Flash_GotoLabel(&gTeamSel->flash[0], "fl_map", 1);
                    IconWin_Open();
                    TeamSel_ClipGoto(0, 0, TEAMSEL_CLIP_STAGE_CHIP, "fl_on_start");
                    gTeamSel->flags |= TEAMSEL_STAGE;
                    gTeamSel->faceMask = 1;
                    gTeamSel->stage->state = TEAMSEL_STAGE_GRID;
                } else if (gPad[i].gamePressed & 0x400) {
                    /* two pads: reopen this side's team while the other is still choosing */
                    Flash_GotoLabel(&gTeamSel->flash[CUR_N + 1], "fl_fast_in", 1);
                    TeamSel_ClipGoto(CUR_N + 1, CUR_N, TEAMSEL_CLIP_TEAM, "fl_on_start");
                    CUR_SIDE->state = TEAMSEL_ST_TEAM;
                    Snd_PlaySe(1, 2);
                }
                break;
            }
        }
    }
}

/* The song a chosen "random" stands for: one of the nine battle songs. PC build, with songs added from outside
   the disc: any entry of the music list before "random", the disc's and the added ones alike. */
#ifdef PORT
static s32 TS_RandomBgm(void) {
    s32 i, count=0, pick;
    if(!sPortSongsAdded && !PortGame_IsBT4()) return Rand_Range(9)+8;
    for(i=0;i<gTeamSel->bgmCount;i++) if(gTeamSel->bgmIds[i]!=TS_BGM_RANDOM) count++;
    if(!count) return 8;
    pick=Rand_Range(count);
    for(i=0;i<gTeamSel->bgmCount;i++) if(gTeamSel->bgmIds[i]!=TS_BGM_RANDOM && !pick--) return gTeamSel->bgmIds[i];
    return 8;
}
#define TS_RANDOM_BGM() TS_RandomBgm()
#else
#define TS_RANDOM_BGM() (Rand_Range(9) + 8)
#endif

/*
 * The team select screen: its own frame loop until the fade out is done and both picture loaders are idle.
 * Returns 0 when the screen was left with cancel; otherwise the battle setup has been written (mode 0,
 * the versus battle) and 1 is returned.
 */
s32 TeamSel_Run(s32 section) {
    s32 result = 1;
    s32 i;
    s32 j;
    s32 bgm;
    s32 timeLimit;
    s32 cpuLevel;

    TeamSel_Init(section);
#ifdef PORT
    PortCharSel_Begin(!PortGame_IsBT4());
#endif
    ColorFade_StartIn(0, 0, 0, 0x14);
    while (1) {
        Gfx_BeginFrame();
        TeamSel_UpdateFaceLoad();
        TeamSel_UpdateStageLoad();
        Pad_Update();
        { extern void Port_TagMenuTrace(s32,s32,s32,s32,s32,s32);
          Port_TagMenuTrace(40,gTeamSel->base,gTeamSel->side[gTeamSel->base]->state,
             gTeamSel->side[gTeamSel->base]->cur,gTeamSel->flags,tagSelector); }
        if(TagSession_Mode()==TAG_MODE_GAUNTLET && (gTeamSel->flags&TEAMSEL_STAGE)) {
            extern void Port_TagMenuTrace(s32,s32,s32,s32,s32,s32);
            static s32 previousState=-1,previousBgm=-1,previousCursor=-1;
            if(previousState!=gTeamSel->stage->state || previousBgm!=gTeamSel->stage->bgm || previousCursor!=gTeamSel->stage->bgmCursor) {
                previousState=gTeamSel->stage->state;previousBgm=gTeamSel->stage->bgm;previousCursor=gTeamSel->stage->bgmCursor;
                Port_TagMenuTrace(91,previousState,previousBgm,previousCursor,
                    gTeamSel->bgmIds[previousBgm],gTeamSel->stage->stage);
            }
        }
        Snd_Update();
        ColorFade_Update();
        if (!(gProgress->flags & MPROG_FREEZE)) {
            TeamSel_Update();
        }
#ifdef PORT
        TeamSel_PortFrame();
#endif
        TeamSel_Draw();
#ifdef PORT
        TeamSel_DrawCpuPrompt();
        /* (the labels sit on the game's team plates, which the new screen does not show) */
        if(!PortCharSel_Shown(TEAMSEL_PORT_STAGE()) && TagSession_Selected() && Port_TagOption(TAG_OPT_SLOT_LABELS) && !(gTeamSel->flags&TEAMSEL_STAGE)) {
            extern void Flash_ClipGetPos(MFlash *,MFlashRef *,s32 *,s32 *);
            extern f32 Flash_ClipGetAlpha(MFlash *,MFlashRef *);
            char parent[32],label[32],name[32];
            s32 side,member,x,y,owner;
            MFlashRef ref;
            Ps_PageSet(); Ps_SetShift(0); Ps_Align(1);
            for(side=0;side<(TagSession_Mode()==TAG_MODE_TOURNAMENT?1:2);side++) for(member=0;member<TagSession_Size(side);member++) {
                sprintf(parent,"mc_team_%d",member);
                sprintf(name,"mc_team_plate_%d",member);
                Flash_FindLabel(&gTeamSel->flash[side+1],parent,name,&ref);
                if(ref.id<0 || Flash_ClipGetAlpha(&gTeamSel->flash[side+1],&ref)<0.4f) continue;
                Flash_ClipGetPos(&gTeamSel->flash[side+1],&ref,&x,&y);
                owner=TagSession_Owner(side,member);
                if(owner<0) Ps_Copy(label,"CPU",sizeof(label));
                else sprintf(label,"P%d",owner+1);
                Ps_Text(x+24,y-17,label,0.65f,48,owner<0?0:3);
            }
            if(TagSession_Mode()==TAG_MODE_TOURNAMENT)sprintf(label,Port_TagText("TEAM %d - PLAYER %d"),TagTournament_DraftTeam()+1,tagSelector+1);
            else sprintf(label,Port_TagText("PLAYER %d SELECTING"),tagSelector+1);
            Ps_TextExOuter(402,5,label,0.65f,202,Ps_Rgba(208,252,255,128),
                Ps_Rgba(112,224,255,128),Ps_Rgba(0,0,0,128),Ps_Rgba(0,0,0,128),0.8f);
        }
#endif
        Font_FlushAll();
        ColorFade_Draw();
        Gfx_EndFrame(1);
        Dma_Flush();
        File_Stub264D90();
        if (gProgress->flags & MPROG_FREEZE) {
            continue;
        }
        if (ColorFade_IsFadingOut()) {
            Bgm_FadeOutStep();
            continue;
        }
        if (ColorFade_IsOutDone()) {
            if (gTeamSel->faceState == TEAMSEL_LOAD_IDLE || gTeamSel->stageState == TEAMSEL_LOAD_IDLE) {
                break;
            }
            continue;
        }
        if (gTeamSel->flags & TEAMSEL_LEAVING) {
            if (--gTeamSel->timer == -1) {
                /* the stage was chosen 60 frames ago: fade out and remember the choices for the next visit */
                ColorFade_StartOut(0, 0, 0, 0x14);
                gTsProgress->team[0] = *(TsTeam *)gTeamSel->side[0];
                gTsProgress->team[1] = *(TsTeam *)gTeamSel->side[1];
                gTsProgress->stageCell = gTeamSel->stage->col + gTeamSel->stage->row * TS_STAGE_COLS;
                gTsProgress->bgm = gTeamSel->bgmIds[gTeamSel->stage->bgm];
            }
            continue;
        }
#ifdef PORT
        if(TagSession_Selected()) {
            Pad saved=gPad[0];
            s32 side=gTeamSel->base, before=gTeamSel->side[side]->memberCount;
            s32 committed=tagSelectionCommitted;
            if(!(gTeamSel->flags&TEAMSEL_STAGE)) gPad[0]=gPad[tagSelector];
            if(Port_TagOption(TAG_OPT_ALL_SELECT)) {
                s32 p;
                /* One complete packet wins; do not combine contradictory
                   directions or confirm/back from separate controllers. */
                if(saved.gamePressed || saved.gameRepeat) gPad[0]=saved;
                else for(p=1;p<TagSession_Players();p++)
                    if(gPad[p].gamePressed || gPad[p].gameRepeat) { gPad[0]=gPad[p]; break; }
            }
            /* Back always belongs to P1 as well. It takes priority over another
             * controller's confirm in the same frame. Cursor motion never
             * transfers control merely because it crosses someone else's slot. */
            if(saved.gamePressed&PADG_TRIANGLE) {
                gPad[0].gamePressed=PADG_TRIANGLE;
                gPad[0].gameRepeat=0;
            }
            TeamSel_Input(&result);
            gPad[0]=saved;
            if(side!=gTeamSel->base || before!=gTeamSel->side[side]->memberCount ||
               committed!=tagSelectionCommitted) {
                s32 next=TagSession_Owner(gTeamSel->base,gTeamSel->side[gTeamSel->base]->cur);
                tagSelector=next<0?0:next;
            }
        } else
#endif
        TeamSel_Input(&result);
    }

#ifdef PORT
    PortCharSel_End();
    PortStageSel_Off();
#endif
    if (result != 0) {
        s32 handicap[2] = { 1, 1 };

#ifdef DRAGONRAGE_BTBR
        if (gTeamSel->stage->stage == TS_STAGE_RANDOM) {
            extern int Btbr_StageSelectable(int id);
            do {
                gTeamSel->stage->stage = gTeamSel->stageIds[Rand_Range(gTeamSel->stageCount)];
            } while (gTeamSel->stage->stage == TS_STAGE_RANDOM || !Btbr_StageSelectable(gTeamSel->stage->stage));
        }
#elif defined(PORT)
        /* PC build: "random" also draws the added stages, as in the duel's select (menu_c_e.c has the note). */
        if (gTeamSel->stage->stage == TS_STAGE_RANDOM && sPortStagesAdded) {
            do {
                gTeamSel->stage->stage = gTeamSel->stageIds[Rand_Range(gTeamSel->stageCount)];
            } while (gTeamSel->stage->stage == TS_STAGE_RANDOM || gTeamSel->stage->stage >= STGGRID_ID_LOCKED);
        }
#endif
        if (gTeamSel->stage->stage == TS_STAGE_RANDOM) {
            do {
                gTeamSel->stage->stage = gTeamSel->stageIds[Rand_Range(gTeamSel->stageCount - 1)];
            } while (gTeamSel->stage->stage >= TS_STAGE_RANDOM);
        }
        bgm = gTeamSel->bgmIds[gTeamSel->stage->bgm];
        if(TagSession_Selected() && TagSession_Mode()==TAG_MODE_GAUNTLET) {
            bgm=TagSession_Music();
        }
#ifndef PORT
        else if (bgm == TS_BGM_RANDOM) { bgm = TS_RANDOM_BGM(); }
#endif
        switch (gSaveData->rule[0]) {
        case 0:
            timeLimit = 1;
            break;
        case 1:
            timeLimit = 2;
            break;
        case 2:
            timeLimit = 3;
            break;
        case 3:
            timeLimit = 4;
            break;
        case 4:
            timeLimit = 0;
            break;
        default:
            timeLimit = 5;
            break;
        }
        handicap[0] = gSaveData->rule[3] ^ 1;
        handicap[1] = gSaveData->rule[4] ^ 1;
        cpuLevel = CpuLevel_FromSetting(gSaveData->rule[1]);
#ifdef PORT
        if(TagSession_Selected()) {
            timeLimit=TagSession_Time();
            cpuLevel=TagSession_Level();
        }
#endif
        Battle_ClearWork();
        BattleSetup_SetRule(gTeamSel->players == TEAMSEL_PLAYERS_TWO, 0, bgm, timeLimit, gSaveData->rule[2],
                            gTeamSel->stage->stage, gSaveData->rule[5] ^ 1);
        switch (gTeamSel->players) {
        case TEAMSEL_PLAYERS_VS_CPU:
            BattleSetup_SetSide(0, 0, 0, gTeamSel->side[0]->memberCount, 1, 1, 0, NULL);
            BattleSetup_SetSide(1, 2, 1, gTeamSel->side[1]->memberCount, handicap[1], 1, 0, NULL);
            break;
        case TEAMSEL_PLAYERS_TWO:
            BattleSetup_SetSide(0, 0, 0, gTeamSel->side[0]->memberCount, 1, 1, 0, NULL);
            BattleSetup_SetSide(1, 0, 1, gTeamSel->side[1]->memberCount, 1, 1, 0, NULL);
            break;
        case TEAMSEL_PLAYERS_CPU_CPU:
            BattleSetup_SetSide(0, 2, 0, gTeamSel->side[0]->memberCount, handicap[0], 1, 0, NULL);
            BattleSetup_SetSide(1, 2, 1, gTeamSel->side[1]->memberCount, handicap[1], 1, 0, NULL);
            break;
        }
        for (i = 0; i < TEAMSEL_SIDES; i++) {
            for (j = 0; j < gTeamSel->side[i]->memberCount; j++) {
#ifdef PORT
                s32 code = gTeamSel->side[i]->member[j].color;

                if (j < 5 && sTsMemberSkin[i][j] >= 0) { /* (a Z Warriors member: its warrior's costume code) */
                    code = PORT_SKIN_CODE(sTsMemberSkin[i][j], code & 3);
                }
                BattleSetup_SetMember(i, j, gTeamSel->side[i]->member[j].chara, code, 0, TagSession_Selected() ? TagSession_CpuLevel(i, j) : cpuLevel, 100.0f,
                                      gTeamSel->side[i]->member[j].items.id);
#else
                BattleSetup_SetMember(i, j, gTeamSel->side[i]->member[j].chara, gTeamSel->side[i]->member[j].color,
                                      0, cpuLevel, 100.0f, gTeamSel->side[i]->member[j].items.id);
#endif
            }
        }
        TagChallenge_SetupBattle();
        if(TagSession_Mode()!=TAG_MODE_TOURNAMENT)BattleSetup_Finish();
    }
#ifdef PORT
    if(TagSession_Selected()) for(i=0;i<2;i++) {
        tagRemembered[i]=*(TsTeam *)gTeamSel->side[i];
        tagRememberedCount[i]=gTeamSel->side[i]->memberCount;
    }
#endif
    TeamSel_Term();
    Dma_ResetBuffers();
    return result;
}

#ifdef PORT
/* Reuse the real grid, form reel, equipment and costume plates. This is a
 * single roster edit, so it never enters the stage picker or sets up a match.
 * Room traffic continues during selection, including disconnects and edits. */
void TeamSel_PracticeStart(TlLoadout *loadout) {
    TsMember data,*member=&data;int k;memset(&data,0,sizeof(data));data.chara=loadout->chara;data.color=loadout->costume;
    for(k=0;k<8;k++)data.items.id[k]=loadout->items[k];
    s32 i,f;
    practiceSaved=*gTsProgress;practicePick=1;practicePickDone=0;
    onlinePick=1;onlinePickCpu=0;onlinePickLevel=2;cpuPrompt=cpuApproved=-1;
    memset(gTsProgress->team,0,sizeof(gTsProgress->team));
    gTsProgress->players=TEAMSEL_PLAYERS_VS_CPU;gTsProgress->battleType=1;
    gTsProgress->stageCell=gTsProgress->bgm=gTsProgress->dpLevel=0;
    practicePickOwn=gMenuArc5==NULL;
    if(practicePickOwn)gMenuArc5=File_LoadSync(gProgress->baseFile,NULL,0);
    TeamSel_Init(2);
    for(i=0;i<gTeamSel->masterCount[0];i++) {
        TsCell *cell=&gTeamSel->cells[0][i];
        for(f=0;f<cell->formCount;f++)if(cell->form[f]==member->chara)break;
        if(cell->id==member->chara || f<cell->formCount) {
            TsMember *m=&gTeamSel->side[0]->member[0];
            *m=*member;m->col=i%TS_COLS;m->row=i/TS_COLS;m->form=f<cell->formCount?f:0;
            TeamSel_SetChips(0);gTeamSel->side[0]->chara=cell->id;TeamSel_RequestFace(0);break;
        }
    }
}
/* Run on every peer with the editing member's synchronized input. No second
   game loop, Pad_Update, frame wait or global pause is entered here. */
s32 TeamSel_PracticeUpdate(s32 member,TlLoadout *result) {
    Pad saved=gPad[0];s32 keep=1;
    if(!practicePick)return 0;
    if(!practicePickDone) {
        gPad[0]=gPad[member];TeamSel_UpdateFaceLoad();TeamSel_Update();TeamSel_Input(&keep);gPad[0]=saved;
        if(gTeamSel->side[0]->memberCount>0){TsMember *f=&gTeamSel->side[0]->member[0];int k;result->chara=f->chara;result->costume=f->color;for(k=0;k<8;k++)result->items[k]=f->items.id[k];practicePickDone=1;return 1;}
        if(!keep){practicePickDone=1;return -1;}
    }
    return 0;
}
void TeamSel_PracticeDraw(s32 visible) {
    if(!practicePick)return;
    /* Clip/movie state is updated on every peer, even when only the editor
       emits the native artwork into their own viewport. */
    practicePickHidden=!visible;TeamSel_Draw();practicePickHidden=0;
}
void TeamSel_PracticeEnd(void) {
    if(!practicePick)return;
    sceGsSyncPath(0,0);TeamSel_Term();
    if(practicePickOwn){Heap_Free(gMenuArc5);gMenuArc5=NULL;}
    *gTsProgress=practiceSaved;onlinePick=practicePick=practicePickDone=practicePickHidden=0;
    cpuPrompt=cpuApproved=-1;
}
s32 TeamSel_PickOnline(TsMember *member,s32 cpu,s32 *level,s32 slot) {
    TsProgress saved=*gTsProgress;
    TagNetStatus status,first;
    s32 result=1,accepted=0,done=0,frame=0,i,f,own=gMenuArc5==NULL;
    TagNet_Status(&first);
    TagSession_Leave();
    onlinePick=1;onlinePickCpu=cpu;onlinePickLevel=*level;
    cpuPrompt=cpuApproved=-1;
    memset(gTsProgress->team,0,sizeof(gTsProgress->team));
    gTsProgress->players=TEAMSEL_PLAYERS_VS_CPU;gTsProgress->battleType=1;
    gTsProgress->stageCell=gTsProgress->bgm=gTsProgress->dpLevel=0;
    if(own){gMenuArc5=File_LoadSync(gProgress->baseFile,NULL,0);Snd_LoadBankFile(2,0x14C);}
    TeamSel_Init(2);
    for(i=0;i<gTeamSel->masterCount[0];i++) {
        TsCell *cell=&gTeamSel->cells[0][i];
        for(f=0;f<cell->formCount;f++)if(cell->form[f]==member->chara)break;
        if(cell->id==member->chara || f<cell->formCount) {
            TsMember *m=&gTeamSel->side[0]->member[0];
            m->col=i%TS_COLS;m->row=i/TS_COLS;m->form=f<cell->formCount?f:0;m->color=member->color;
            TeamSel_SetChips(0);gTeamSel->side[0]->chara=cell->id;TeamSel_RequestFace(0);break;
        }
    }
    PortCharSel_Begin(!PortGame_IsBT4());
    Pad_SetRepeat(20,5);ColorFade_StartIn(0,0,0,12);
    while(1) {
        TagNet_MenuPoll();TagNet_Status(&status);
        /* (not at every change in the room: another player choosing a fighter, or someone arriving, sent this player
           back out of the list. Only when this slot is no longer the one being chosen for.) */
        if(!done && (status.phase!=2 || !TagNet_SameSlot(&first.config,&status.config,slot))) {
            done=1;result=0;ColorFade_StartOut(0,0,0,12);
        }
        Job_Run();Gfx_BeginFrame();TeamSel_UpdateFaceLoad();TeamSel_UpdateStageLoad();
        Pad_Update();Snd_Update();ColorFade_Update();TeamSel_Update();TeamSel_PortFrame();TeamSel_Draw();TeamSel_DrawCpuPrompt();
        Font_FlushAll();ColorFade_Draw();Gfx_EndFrame(1);Dma_Flush();File_Stub264D90();
        {extern void Port_TagMenuTrace(s32,s32,s32,s32,s32,s32);
         Port_TagMenuTrace(82,gTeamSel->side[0]->state,cpuPrompt,onlinePickLevel,gTeamSel->side[0]->chara,done);}
        if(!done && frame++>12 && !ColorFade_IsFadingOut()) {
            TeamSel_Input(&result);
            if(gTeamSel->side[0]->memberCount>0) {
                *member=gTeamSel->side[0]->member[0];*level=onlinePickLevel;accepted=1;done=1;
                ColorFade_StartOut(0,0,0,12);
            } else if(!result)done=1;
        }
        if(done && ColorFade_IsOutDone() && gTeamSel->faceState==TEAMSEL_LOAD_IDLE && gTeamSel->stageState==TEAMSEL_LOAD_IDLE)break;
    }
    PortCharSel_End();
    PortStageSel_Off();
    TeamSel_Term();if(own){Heap_Free(gMenuArc5);gMenuArc5=NULL;Snd_UnloadBank(2);}
    Dma_ResetBuffers();*gTsProgress=saved;onlinePick=0;cpuPrompt=cpuApproved=-1;
    return accepted && result;
}
#endif

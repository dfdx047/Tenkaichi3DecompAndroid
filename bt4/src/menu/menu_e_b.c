#include "common.h"
#ifdef PORT
#include <stdio.h>
#include <stdlib.h>
static s32 sTagSelectActive,sTagFacesHidden;
static void TeamSel_TagDrawFilter(void);
#include "../../port/include/arena_pair.h"
extern void ModernTeamStart(int,s32*),ModernTeamEnd(void),ModernTeamDraw(void);
extern int ModernTeamBusy(void),ModernTeamTick(ArenaPairFrame*,int,int);
extern int Port_Setting(const char*,int);
extern void *Heap_Alloc(s32,u32,s32,s32);
static void *ModernTeamAlloc(s32 n,s32 align,s32 dir,s32 heap){
    extern unsigned Port_GameBigAlloc(int);
    unsigned ptr=Port_Setting("arena_select",0)?Port_GameBigAlloc(n):0;
    return ptr?(void*)ptr:Heap_Alloc(n,align,dir,heap);
}
#endif
#include "menu/menu_e.h"
#include "menu/menu_f.h"
#include "sys/pad.h"
#include "sys/save.h"
#ifdef PORT
#include "battle/col_c.h" /* FontStyle / FONT_ALIGN_* / FONT_SHADOW_*, for the names of added songs */
extern s32 ChrGrid_Random(const void *, s32, s32, s32 (*)(s32, s32), s32 *);
#include "plat_songs.h"   /* the songs added from outside the disc (the music select) */
#include "bt4_goku_costumes.h"
#include "bt4_damage.h"
/* The port's song-name overlay (port/src/gs/ui.cpp / gs_draw.c), as the duel's select uses it (menu_c_e.c). */
extern volatile int gUiSongX, gUiSongY, gUiSongW, gUiSongH;
extern volatile int gUiSongIdx, gUiSongReady, gUiSongLit;
static s32 sPortSongNameHidden;
#include "plat_stages.h" /* the stages added from outside the disc: their ids and names */
/* The port's stage-name overlay, as the duel's select uses it. */
static void *sPortStagePictures[2];
extern volatile int gUiNameX, gUiNameY, gUiNameW, gUiNameH;
extern volatile int gUiNameIdx, gUiNameReady;
static s32 sPortStageNameHidden;
static s32 sPortStagesAdded; /* this stage select shows stages from outside the disc */
static s32 sPortSongsAdded;  /* ... and its music list songs from outside the disc */
static s32 sPortStageRows = 11; /* rows of the stage reel: the game's 6, more with stages added */
#ifdef PORT
/* The map before the fighters (Dragon Rage, the user's order; offline with the new select): 1 the reel to open as the
   screen is ready, 3 choosing in it, 2 chosen (its place kept: when both teams are done the battle goes there), 0 the
   game's own order */
static s32 sPortStageFirst, sPortFirstRow, sPortFirstCol, sPortFirstStage;
#endif
/* The picture behind the reel: a disc stage's own (0x39D + id); an added stage borrows one (its id past 0x23
   would fall on the loading screens' files), as in the duel's select. */
#define TS_STAGE_PICTURE(id) (TS_STAGE_FILE + ((id)>=0x63?0:(id)))
/* include/battle/view_a.h holds these; repeated here (pulling it in clashes with the menu headers). The PC build
   moves the locked / empty markers up so added stages keep their own ids. */
#define STGGRID_ID_LOCKED 0x24
#define STGGRID_ID_EMPTY 0x25
#endif
#ifdef PORT
extern void Port_MenuPage(int screen); /* port/src/gs_marker.c: widescreen menus */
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
static int teamDamage[2][5];

extern s32 ChrTbl_GetCost(s32 chara);
extern s32 ChrTbl_IsRelated(s32 a, s32 b);
extern void Bt4Costume_AttachCaption(MFlash *flash, MFlashRef *ref, s32 chara, s32 number, s32 total, const u16 *name, void *storage, s32 player, s32 damage);
extern void TextBox_Init(MTextBox *box, void *text, u32 preset);
extern void TextBox_SetUnk80(MTextBox *box, s32 value);
extern void TextBox_AttachLine(MFlash *flash, MFlashRef *ref, s32 x, s32 y, s32 line, MTextBox *box);
extern void TextBox_AttachString(MFlash *flash, MFlashRef *ref, s32 x, s32 y, u16 *text, MTextBox *box);
extern void Flash_ClipSetOffset(MFlash *flash, MFlashRef *ref, s32 x, s32 y);
extern void Num_Draw(MFlash *flash, char *fmt, s32 first, s32 count, s32 value, s32 w, s32 h, s32 mode);
extern s32 ChrGrid_IsSelectable(TsCell *cells, s32 index);
extern s32 StgGrid_IsSelectable(s32 *ids, s32 index);
extern void ChrGrid_Build(s32 *outCount, TsCell *out, s32 *inCount, TsCell *in, s32 *customCount, TsCell *custom);
extern void StgGrid_ApplyUnlocks(s32 *count, s32 *ids);
extern void BgmList_ApplyUnlocks(s32 *count, s32 *ids);
extern s32 Bt4_BgmNormalize(s32 count,s32 *ids,s32 random);
extern s32 Bt4_BgmRandom(s32 count,s32 *ids);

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

#ifdef PORT
#include <stdio.h>
#include "port_zw_team.inc"
#endif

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

static s32 TeamSel_IsRealChara(s32 id){return id>=0&&id<512&&id!=TS_RANDOM&&id!=TS_LOCKED&&id!=TS_CUSTOM&&id!=TS_EMPTY;}

/* Returns 0 if another member of the side's team is the same person as `chara` (a form of the same character). */
s32 TeamSel_IsCharaFree(s32 side, s32 chara) {
    s32 ok = 1;
    s32 i;
#ifdef PORT
    if(sTagSelectActive){
#ifdef BT4_TAG_TEAM_EXPANDED
        extern int Port_TagLocalBattle(void);
        /* A simultaneous actor is its own slot, including duplicate fighters.
         * Native unlock/grid validation remains separate from this check. */
        extern int Port_TagRulesV2(void);
        if(Port_TagLocalBattle()||Port_TagRulesV2())return 1;
#endif
        extern int Port_TagCapacity(void),Port_TagTeam(int),Port_TagConfirmed(int),Port_TagPlayerChara(int);
        for(i=0;i<Port_TagCapacity();++i)if(Port_TagTeam(i)==side&&Port_TagConfirmed(i)&&ChrTbl_IsRelated(chara,Port_TagPlayerChara(i)))return 0;
    }
#endif
    for (i = 0; i < gTeamSel->side[side]->memberCount; i++) {
        if (i != gTeamSel->side[side]->cur) {
            #ifdef PORT
            s32 code=sTeamSkin[side], other=gTeamSel->side[side]->member[i].color;
            if(code>=8 || other>=8) {
                if(code>=8 && other>=8 && (code-8)/4==(other-8)/4)ok=0;
                continue;
            }
#endif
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

#ifdef PORT
static s32 TeamSel_RandomEligible(s32 side, s32 chara) {
    return TeamSel_IsCharaFree(side, chara) && TeamSel_FitsDp(side, chara);
}
#endif


/* Takes member `idx` out of a side's team: the members behind it move up and the last slot is emptied. */
void TeamSel_RemoveMember(s32 side, s32 idx) {
    s32 i;

    if((unsigned)side<2 && (unsigned)idx<5){
        for(int k=idx;k<4;k++)teamDamage[side][k]=teamDamage[side][k+1];
        teamDamage[side][4]=0;
    }
    memset(&gTeamSel->side[side]->member[idx], 0, sizeof(TsMember));
    gTeamSel->side[side]->member[idx].chara = -1;
    if (idx < gTeamSel->side[side]->memberCount) {
        for (i = idx; i < gTeamSel->side[side]->memberCount - 1; i++) {
            gTeamSel->side[side]->member[i] = gTeamSel->side[side]->member[i + 1];
        }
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
#ifdef PORT
        /* PC build: the markers moved up, so they keep the locked / empty icons (37, 38). */
        {
            /* (a stage added from outside the disc, id 0x24 on, borrows an icon as in the duel's select) */
            s32 icon = id == STGGRID_ID_LOCKED ? 37 : (id == STGGRID_ID_EMPTY ? 38 : id>=0x63 ? 1 : id+1);
            res = (MTexRes *)MPACK_AT(gTeamSel->stagePack, icon);
        }
#else
        res = (MTexRes *)MPACK_AT(gTeamSel->stagePack, id + 1);
#endif
        gTeamSel->tex[41 + i] = gTeamSel->tex[slot[i]];
        gTeamSel->tex[slot[i]] = res->tex;
#ifdef PORT
        {u32 art=Port_StageArt(id,0);if(art)gTeamSel->tex[slot[i]]=(void*)art;}
#endif
    }
}

/* The seven chips of a side's reel show the cursor's row of the character grid. */
void TeamSel_SetChips(s32 side) {
    s32 slot[7] = { 8, 11, 12, 13, 14, 15, 16 };
    s32 i;

    for (i = 0; i < 7; i++) {
        s32 id = gTeamSel->cells[side][gTeamSel->side[side]->member[gTeamSel->side[side]->cur].row * 7 + i].id;
        MTexRes *res;
#ifdef PORT
        s32 at=PortZw_GridAt(side,gTeamSel->side[side]->member[gTeamSel->side[side]->cur].row*7+i);
#endif

        gTeamSel->side[side]->chip[1][i] = gTeamSel->side[side]->chip[0][i];
        gTeamSel->side[side]->chip[0][i] = id;
        res = (MTexRes *)MPACK_AT(gTeamSel->chipPack, id + 1);
        gTeamSel->sideTex[side][18 + i] = gTeamSel->sideTex[side][slot[i]];
        gTeamSel->sideTex[side][slot[i]] = res->tex;
#ifdef PORT
        if (at >= 0) {
            u8 *portrait = PortZw_ChipTex(sZwSkin[at]);
            gTeamSel->sideTex[side][slot[i]] = portrait != NULL ? portrait :
                ((MTexRes *)MPACK_AT(gTeamSel->chipPack, TS_CUSTOM + 1))->tex;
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
        res = (MTexRes *)MPACK_AT(gTeamSel->chipPack, id + 1);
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
        res = (MTexRes *)MPACK_AT(gTeamSel->chipPack, id + 1);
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
        res = (MTexRes *)MPACK_AT(gTeamSel->chipPack, id + 1);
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
            MTexRes *res;

            /* Simultaneous Tag selection can confirm a later seat while
             * earlier seats are empty. Entry zero is the pack header. */
            if (id < 0) continue;
            res = (MTexRes *)MPACK_AT(gTeamSel->chipPack, id + 1);

            gTeamSel->teamTex[side][slot[i]] = res->tex;
#ifdef PORT
            if(gTeamSel->side[side]->member[i].color>=8) {
                u8 *photo=PortZw_ChipTex((gTeamSel->side[side]->member[i].color-8)/4);
                if(photo)gTeamSel->teamTex[side][slot[i]]=photo;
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
            File_Request(
#ifdef PORT
                         Port_SkinFile(gTeamSel->side[gTeamSel->faceSide]->chara,PortZw_TeamCode(gTeamSel->faceSide),10,0),
#else
                         gTeamSel->side[gTeamSel->faceSide]->chara + TS_FACE_FILE,
#endif
                         gTeamSel->faceFile[gTeamSel->faceSide], 0x16800);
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
#ifdef PORT
    if (gTeamSel->side[side]->state==TEAMSEL_ST_GRID) {
        s32 at=PortZw_GridPick(side);
        sTeamSkin[side]=at>=0?PORT_SKIN_CODE(sZwSkin[at],0):0;
        sZwSel[side]=-1;
    }
#endif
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
#ifdef PORT
        {u32 art=Port_StageArt(gTeamSel->stage->stage,1);sPortStagePictures[gTeamSel->stageBuf]=art?(void*)art:(void*)res;gTeamSel->bg[0]=sPortStagePictures[gTeamSel->stageBuf];}
#endif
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
#ifdef PORT
    /* The modern preview owns the file queue. Never cancel a 3D read
       to decode a hidden thumbnail during rapid vertical navigation. */
    extern int gArenaViewer;
    if(gArenaViewer)return;
#endif
#ifdef PORT
    if(getenv("BT4_RENDER_TEST")&&getenv("BT4_MAP_BROWSE_TEST"))fprintf(stderr,"team map browse request: stage=%d row=%d col=%d\n",gTeamSel->stage->stage,gTeamSel->stage->row,gTeamSel->stage->col);
#endif
    if (gTeamSel->flags & TEAMSEL_STAGE_READY) {
        gTeamSel->flags ^= TEAMSEL_STAGE_READY;
    } else {
        gTeamSel->stageState = TEAMSEL_LOAD_ABORT;
    }
    gTeamSel->flags |= TEAMSEL_STAGE_CHANGE;
    gTeamSel->bg[0] = gTeamSel->stageRes[gTeamSel->stageBuf];
    gTeamSel->bg[1] = gTeamSel->stageRes[gTeamSel->stageBuf ^ 1];
#ifdef PORT
    if(sPortStagePictures[gTeamSel->stageBuf^1])gTeamSel->bg[1]=sPortStagePictures[gTeamSel->stageBuf^1];
#endif
}

#ifdef PORT
static void TeamSel_SelectRandomStage(void) {
    s32 i;
    for (i = 0; i < gTeamSel->stageCount; ++i) {
        if (gTeamSel->stageIds[i] != TS_STAGE_RANDOM) continue;
        gTeamSel->stage->col = i % TS_STAGE_COLS;
        gTeamSel->stage->row = i / TS_STAGE_COLS;
        gTeamSel->stage->stage = TS_STAGE_RANDOM;
        TeamSel_SetStageChips();
        TeamSel_RequestStage();
        break;
    }
}
#endif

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
        sprintf(name, "mc_color_plate_%d", gTeamSel->side[side]->member[gTeamSel->side[side]->cur].color<0 ? 1 : gTeamSel->side[side]->member[gTeamSel->side[side]->cur].color + 1);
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
#ifdef PORT
static void TeamSel_InitRoster(s32 section, s32 stockRoster) {
#else
void TeamSel_Init(s32 section) {
#endif
    MTexRes *res = NULL;
    s32 i;
    s32 j;

#ifdef PORT
    if (!stockRoster) {
        extern int Port_NetPrepareWarriors(void);
        if (!Port_NetPrepareWarriors()) return;
    }
    if (gMenuArc5 == NULL) return;
#endif
    memset(teamDamage,0,sizeof teamDamage);
    gTeamSel = Heap_Alloc(sizeof(TeamSel), 0x20, 0, 2);
#ifdef PORT
    if (gTeamSel == NULL) return;
#endif
    memset(gTeamSel, 0, sizeof(TeamSel));
    gTeamSel->pack = (u32 *)MPACK_AT(gMenuArc5, section);
    gTeamSel->res = Sprite_Unpack(gTeamSel->pack, NULL, NULL);
#ifdef PORT
    if (gTeamSel->res == NULL) {
        Heap_Free(gTeamSel);
        gTeamSel = NULL;
        return;
    }
#endif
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
#ifdef BT4_TAG_TEAM_EXPANDED
    { extern void Port_CacheFighterNames(void *,void *);
      Port_CacheFighterNames(gTeamSel->nameText,gTeamSel->formText); }
#endif
    gTeamSel->chipPack = (u32 *)MPACK_AT(gTeamSel->res, 45);
    for (i = 0; i < 250; i++) {
        res = (MTexRes *)MPACK_AT(gTeamSel->chipPack, i + 1);
        Res_RelocateOffsets(&res, res, res);
    }
    gTeamSel->stagePack = (u32 *)MPACK_AT(gTeamSel->res, 46);
    for (i = 0; i < 99; i++) {
        res = (MTexRes *)MPACK_AT(gTeamSel->stagePack, i + 1);
        Res_RelocateOffsets(&res, res, res);
    }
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
        extern int Port_NetSession(void),Port_TagNetwork(void);
        static s32 sAllIds[132];
        s32 extra = Port_NetSession()||Port_TagNetwork() ? 0 : gPortExtraStageCount;
        s32 swaps = Port_NetSession() ? 0 : gPortStageReplaceCount;
        s32 n = gTeamSel->stageCount, k, r;
        sPortStageRows = 11;
        sPortStagesAdded = extra > 0 || swaps > 0;
        if (extra > 0 || swaps > 0) {
            if (n > 99) {
                n = 99;
            }
            for (k = 0; k < 132; k++) {
                sAllIds[k] = k < n ? gTeamSel->stageIds[k] : STGGRID_ID_EMPTY;
            }
            for (k = 0; k < extra && n < 125; k++) {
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
                sPortStageRows = 11;
            }
        }
    }
#endif
    gTeamSel->bgmIds = (s32 *)(MPACK_AT(gTeamSel->res, 56) + 0x10);
    gTeamSel->bgmCount = TS_PACK_WORD(gTeamSel->res, 56);
    BgmList_ApplyUnlocks(&gTeamSel->bgmCount, gTeamSel->bgmIds);
    /* the last four entries of the list are not offered; the last one kept becomes "random" */
    gTeamSel->bgmCount -= 4;
    gTeamSel->bgmCount = Bt4_BgmNormalize(gTeamSel->bgmCount,gTeamSel->bgmIds,1);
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
        added = Port_NetSession() ? 0 : gPortSongCount;
        sPortSongsAdded = 0;
        Port_NameFontSheets((int)(u32)gTeamSel->tex[39], (int)(u32)gTeamSel->tex[19], (int)(u32)gTeamSel->tex[20]);
        if (added > 0) {
            static s32 sBgmIds[PORT_SONG_FIRST_OFFSET + PORT_SONG_MAX + 1];
            s32 n = gTeamSel->bgmCount, k, last = gTeamSel->bgmIds[n - 1];
            if (n > PORT_SONG_FIRST_OFFSET) {
                n = PORT_SONG_FIRST_OFFSET;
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
#ifdef PORT
    if(getenv("BT3_BGM_DEBUG")!=NULL) {
        s32 b;fprintf(stderr,"bgm final(+added): count %d, ids:",gTeamSel->bgmCount);
        for(b=0;b<gTeamSel->bgmCount;++b)fprintf(stderr," %02x",gTeamSel->bgmIds[b]);
        fprintf(stderr,"\n");
        fprintf(stderr,"bgm filemap:");
        for(b=0;b<gTeamSel->bgmCount;++b)fprintf(stderr," %x",PORT_BGM_FILE(gTeamSel->bgmIds[b]));
        fprintf(stderr,"\n");
    }
#endif
    for (i = 0; i < TEAMSEL_SIDES; i++) {
        s32 cols = TS_COLS;

        ChrGrid_Build(&gTeamSel->cellCount[i], gTeamSel->grid[i], &gTeamSel->masterCount[i], gTeamSel->cells[i],
                      &gTeamSel->customCount[i], gTeamSel->custom[i]);
        gTeamSel->masterCount[i] = gTeamSel->cellCount[i];
        gTeamSel->cells[i] = gTeamSel->grid[i];
#ifdef PORT
        if (i == 0) {
            if (stockRoster) {
                PortZw_SelFree();
                sZwCount = 0;
            } else {
                PortZw_SelLoad();
            }
        }
        sTeamSkin[i]=0;sZwSel[i]=-1;
        PortZw_GridLoad(i);
        if (i == 0 && getenv("BT3_BACKGROUND_TEST") && getenv("BT4_ZW_PICK_AUDIT"))
            fprintf(stderr, "ZW team selector: stock=%d warriors=%d cells=%d\n",
                    stockRoster, sZwCount, gTeamSel->cellCount[i]);
#endif
        gTeamSel->rows[i] = gTeamSel->cellCount[i] / cols;
        if (gTeamSel->cellCount[i] % cols) {
            gTeamSel->rows[i]++;
        }
    }
    gTeamSel->faceFile[0] = ModernTeamAlloc(0x16800, 0x40, 0, 2);
    gTeamSel->faceFile[1] = ModernTeamAlloc(0x16800, 0x40, 0, 2);
    gTeamSel->faceRes[0] = ModernTeamAlloc(0x20800, 0x20, 0, 2);
    gTeamSel->faceRes[1] = ModernTeamAlloc(0x20800, 0x20, 0, 2);
    gTeamSel->stageFile = ModernTeamAlloc(0x3B800, 0x40, 0, 2);
    gTeamSel->stageRes[0] = ModernTeamAlloc(0x43000, 0x20, 0, 2);
    gTeamSel->stageRes[1] = ModernTeamAlloc(0x43000, 0x20, 0, 2);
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
        gTeamSel->stage->row = gTsProgress->stageCell / cols;
    }
    for (i = 0; i < gTeamSel->bgmCount; i++) {
        if (gTeamSel->bgmIds[i] == gTsProgress->bgm) {
            gTeamSel->stage->bgmCursor = i;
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
            if (
#ifdef PORT
                (u32)gTeamSel->side[i]->member[j].row >= (u32)gTeamSel->rows[i] ||
                (u32)gTeamSel->side[i]->member[j].col >= TS_COLS ||
#endif
                !ChrGrid_IsSelectable(gTeamSel->cells[i], gTeamSel->side[i]->member[j].col +
                                                           gTeamSel->side[i]->member[j].row * TS_COLS)) {
                memset(&gTeamSel->side[i]->member[j], 0, sizeof(TsMember));
                gTeamSel->side[i]->member[j].col = i;
                gTsProgress->team[i].member[j] = gTeamSel->side[i]->member[j];
            }
        }
    }
    if (gTsProgress->stageCell < 0 || gTsProgress->stageCell >= gTeamSel->stageCount ||
        !StgGrid_IsSelectable(gTeamSel->stageIds, gTsProgress->stageCell)) {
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
    for (i = 0; i < TEAMSEL_SIDES; i++) {
#ifdef PORT
        { s32 at=PortZw_GridPick(i);sTeamSkin[i]=at>=0?PORT_SKIN_CODE(sZwSkin[at],0):0; }
        File_LoadSync(Port_SkinFile(gTeamSel->side[i]->chara,sTeamSkin[i],10,0),gTeamSel->faceFile[i],0x16800);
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
#ifdef PORT
    {u32 art=Port_StageArt(gTeamSel->stage->stage,1);sPortStagePictures[0]=sPortStagePictures[1]=art?(void*)art:(void*)res;gTeamSel->bg[0]=gTeamSel->bg[1]=sPortStagePictures[0];}
#endif
    gTeamSel->stageState = TEAMSEL_LOAD_IDLE;
    gTeamSel->flags |= TEAMSEL_STAGE_READY;
    gTeamSel->bgAlpha[0] = 0x80;
    gTeamSel->bgAlpha[1] = 0;
    gTeamSel->stageBuf = 1;
#ifdef PORT
    s32 track = PortSongs_SelectorTrack(gTeamSel->bgmIds, gTeamSel->bgmCount - 1);
    for (i = 0; i < gTeamSel->bgmCount; ++i) {
        if (gTeamSel->bgmIds[i] == track) {
            gTeamSel->stage->bgm = gTeamSel->stage->bgmCursor = i;
            break;
        }
    }
    Bgm_Play(PORT_BGM_FILE(track));
#else
    if (gTeamSel->bgmIds[gTeamSel->stage->bgm] == TS_BGM_RANDOM) {
        Bgm_Play(Bt4_BgmRandom(gTeamSel->bgmCount,gTeamSel->bgmIds) + 0x816);
    } else {
        Bgm_Play(gTeamSel->bgmIds[gTeamSel->stage->bgm] + 0x816);
    }
#endif
    for (i = 0; i < TEAMSEL_SIDES; i++) {
        TextBox_Init(&gTeamSel->nameBox[i], gTeamSel->nameText, i + 1);
        TextBox_SetUnk80(&gTeamSel->nameBox[i], 1);
        TextBox_Init(&gTeamSel->formBox[i], gTeamSel->formText, i + 3);
        TextBox_SetUnk80(&gTeamSel->formBox[i], 1);
        gTeamSel->costumeText = MPACK_AT(gTeamSel->res, 57);
        TextBox_Init(&gTeamSel->costumeBox[i], (u8 *)gTeamSel->costumeText + ((u32 *)gTeamSel->costumeText)[1], 7);
        TextBox_SetUnk80(&gTeamSel->costumeBox[i], 1);
    }
}

/* Frees the screen: the windows, the movies, the picture buffers and the work area. */
#ifdef PORT
void TeamSel_Init(s32 section) {
    TeamSel_InitRoster(section, 0);
}
#endif

void TeamSel_Term(void) {
    s32 i;

#ifdef PORT
    PortZw_SelFree();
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
#include "menu/port_selflow.h"
#include "menu/port_seldiag.h"
/* The map first (sPortStageFirst 1): until its reel opens, the screen holds, empty: neither the new select (its 3D world
   split in two, its name plates) nor the game's own pieces are shown, only run (the movies' state is the game's). The user's
   recording had the select up for half a second and the plates of the game's chips sliding in over the map. */
#define TEAMSEL_PORT_HOLD() (sPortStageFirst == 1)
#define TEAMSEL_PORT_STAGE() ((gTeamSel->flags & (TEAMSEL_STAGE | TEAMSEL_LEAVING)) != 0 || TEAMSEL_PORT_HOLD())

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
        v->teamColor[i] = i < s->memberCount ? s->member[i].color : 0;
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

    extern int Port_NetActive(void), Port_NetSession(void);

    /* (online: only this machine's own team is drawn, the opponent's not seen until the way to the battle: see CharSel_PortFrame) */
    if (gTeamSel->players == 1 && !sTagSelectActive && !(Port_NetActive() || Port_NetSession())) { /* (BT4's Tag Team draft has a loop of its own: TeamSel_TagRun) */
        TeamSel_PortFill(&v[0], 0);
        TeamSel_PortFill(&v[1], 1);
        PortCharSel_Frame(v, 1, TEAMSEL_PORT_STAGE());
    } else if (gTeamSel->players == 1 && !sTagSelectActive) {
        TeamSel_PortFill(&v[0], PortCharSel_NetSide(0));
        PortCharSel_Frame(v, 0, TEAMSEL_PORT_STAGE());
    } else {
        TeamSel_PortFill(&v[0], PortCharSel_InCinema() ? PortCharSel_NetSide(0) : gTeamSel->base & 1); /* (the way to the battle: the player's team) */
        PortCharSel_Frame(v, 0, TEAMSEL_PORT_STAGE());
    }
}
static int ModernTeamFrame(void){
    static ArenaPairFrame frame;
    int show=!(gTeamSel->flags&TEAMSEL_STAGE), selecting=0;
    if(!show && gTeamSel->stage){
        int mode=ModernStageTick(gTeamSel->stage->stage,gTeamSel->stage->row,gTeamSel->stage->col,
            gTeamSel->stage->state==TEAMSEL_STAGE_BGM,gTeamSel->stage->bgmCursor,gTeamSel->stage->bgm,
            gTeamSel->stageCount,gTeamSel->stageIds,gTeamSel->bgmCount,gTeamSel->bgmIds,
            gTeamSel->faceState!=TEAMSEL_LOAD_READ && gTeamSel->stageState==TEAMSEL_LOAD_IDLE,!!(gTeamSel->flags&TEAMSEL_LEAVING));
        if(mode)return mode;
    }
    if(!Port_Setting("arena_select",0))show=0;
    memset(&frame,0,sizeof frame);
    for(int i=0;i<2;i++){
        TeamSelSide *side=gTeamSel->side[i];
        ArenaSideFrame *f=frame.p+i;
        int *a=f->v;
        a[2]=-1;f->skin=f->mod=-1;
        for(int j=0;j<35;j++)a[18+j]=TS_EMPTY;
        if(!side)continue;
        int st=side->state;
        if(st==TEAMSEL_ST_CUSTOM || st==TEAMSEL_ST_PANEL || st==TEAMSEL_ST_PANEL_HELP)show=0;
        if(st==TEAMSEL_ST_GRID || st==TEAMSEL_ST_FORM || st==TEAMSEL_ST_PLATE || st==TEAMSEL_ST_COLOR || st==TEAMSEL_ST_TEAM)selecting=1;
        f->team=1; f->cursor=side->cur; f->cost=0; f->sets=gTeamSel->plateCount[i];
        f->count=(unsigned)side->memberCount<=5?side->memberCount:0;
        for(int k=0;k<5;k++)f->ids[k]=k<f->count?side->member[k].chara:-1;
        for(int memberIndex=0;memberIndex<f->count;memberIndex++)if((unsigned)f->ids[memberIndex]<250)f->cost+=ChrTbl_GetCost(f->ids[memberIndex]);
        int slot=side->cur;
        if((st==TEAMSEL_ST_TEAM || st==TEAMSEL_ST_DONE) && slot>=f->count)slot=0;
        if((unsigned)slot>=5)slot=side->memberCount>0&&side->memberCount<=5?side->memberCount-1:0;
        TsMember *m=side->member+slot;
        f->damaged=teamDamage[i][slot] && (st==TEAMSEL_ST_COLOR||st==TEAMSEL_ST_DONE||st==TEAMSEL_ST_TEAM);
        int total=gTeamSel->masterCount[i];
        if(total<1||total>TS_CELL_MAX||!gTeamSel->cells[i]||(unsigned)m->col>=7||(unsigned)m->row>23)continue;
        int idx=m->row*7+m->col;
        if(idx>=total)continue;
        TsCell *c=&gTeamSel->cells[i][idx];
        int ids[TS_CELL_MAX];
        for(j=0;j<total;j++)ids[j]=gTeamSel->cells[i][j].id;
        ArenaVisibleCells(a,ids,total,idx);
        a[0]=1;a[1]=i;a[3]=st==TEAMSEL_ST_DONE?7:st;a[7]=m->plate;
        snprintf(f->title,sizeof f->title,"%d / 5    %d DP",side->memberCount,side->cost);
        if(st==TEAMSEL_ST_GRID && c->id>=TS_RANDOM&&c->id<=TS_CUSTOM){f->tile=2+c->id-TS_RANDOM;continue;}
        int id=st==TEAMSEL_ST_DONE||st==TEAMSEL_ST_TEAM?m->chara:side->chara;
        if((unsigned)id>=250||(id>=TS_RANDOM&&id<=TS_EMPTY))continue;
        a[2]=id;a[9]=ChrTbl_WrapCostume(id,NULL);
        if(st==TEAMSEL_ST_COLOR && m->color==-2 && Bt4_DamageSlot(id)==-2){a[8]=-2;++a[9];}
        if((st==TEAMSEL_ST_COLOR || st==TEAMSEL_ST_TEAM || st==TEAMSEL_ST_DONE) && m->color>=0 && m->color<8 && m->color<a[9])a[8]=m->color;
        a[10]=(c->formCount>0&&c->formCount<=7)?c->formCount:1;
        for(j=0;j<a[10];j++){a[11+j]=c->formCount?c->form[j]:id;if(a[11+j]==id)f->form=j;}
    }
    return ModernTeamTick(&frame,show&&selecting,gTeamSel->faceState!=TEAMSEL_LOAD_READ && gTeamSel->stageState==TEAMSEL_LOAD_IDLE);
}
#endif
void TeamSel_Draw(void) {
#ifdef PORT
    int modern=ModernTeamFrame();
#endif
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
    if (PortCharSel_Shown(TEAMSEL_PORT_STAGE()) || TEAMSEL_PORT_HOLD()) {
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
#ifdef PORT
        /* Native team selection and Tag draft share the two-player movie
         * layout, including the stage reel. Keep masks and pictures together. */
        Port_MenuPage(3);
        Port_MenuFill(1);
        if(modern!=2)Sprite_DrawPicture(gTeamSel->bg[i],0,0,gTeamSel->bgAlpha[i]);
        Port_MenuFill(0);
#else
        Sprite_DrawPicture(gTeamSel->bg[i], 0, 0, gTeamSel->bgAlpha[i]);
#endif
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
#ifdef PORT
        Flash_ClipSetFlags(flash, &ref, 2, (gTeamSel->flags & TEAMSEL_STAGE) == 0);
#endif
        Flash_ClipSetFlags(flash, &ref, 0x80, (u8)gTeamSel->faceMask);
        Flash_FindLabel(flash, NULL, i ? "mc_name_text_r" : "mc_name_text_l", &ref);
#ifdef PORT
        u16 *name = PortMods_SkinName(PortZw_TeamCode(i), 0, i, gTeamSel->nameText);
        if (name) TextBox_AttachString(flash, &ref, 0, 0, name, &gTeamSel->nameBox[i]);
        else
#endif
        TextBox_AttachLine(flash, &ref, 0, 0, gTeamSel->side[i]->chara, &gTeamSel->nameBox[i]);
        Flash_FindLabel(flash, NULL, i ? "mc_form_text_r" : "mc_form_text_l", &ref);
#ifdef PORT
        u16 *form = PortMods_SkinName(PortZw_TeamCode(i), 1, i, gTeamSel->formText);
        if (form) TextBox_AttachString(flash, &ref, 0, 0, form, &gTeamSel->formBox[i]);
        else
#endif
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

        if (nameId >= 0x63) {
            s32 nx = 0, ny = 0, idx = nameId - 0x63;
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

        if (bgm >= PORT_SONG_FIRST_OFFSET) {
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
        {extern void Bt4Costume_FixArrows(MFlash *);Bt4Costume_FixArrows(flash);}
#endif
        /* BT4's helper 0x269778 draws per-character costume names from section 57.
           The old BT3 four-digit atlas is not the BT4 costume label. */
        for (j = 0; j < 8; j++) {
            sprintf(name, "mc_color_plate_%d", j + 1);
            Flash_FindLabel(flash, NULL, name, &ref);
            Flash_ClipSetFlags(flash, &ref, 2, 0);
        }
        if (gTeamSel->side[i]->chara >= 0) {
            const s32 labelChara = Bt4_GokuOutfitLabelChara(gTeamSel->side[i]->chara);
            *(void **)((u8 *)&gTeamSel->costumeBox[i] + 4) =
                (u8 *)gTeamSel->costumeText + ((u32 *)gTeamSel->costumeText)[1 + labelChara];
            Flash_FindLabel(flash, NULL, "mc_color_name_text", &ref);
            if(gTeamSel->side[i]->member[gTeamSel->side[i]->cur].color==-2 && Bt4_DamageSlot(gTeamSel->side[i]->chara)==-2){
                Bt4Costume_AttachCaption(flash, &ref, gTeamSel->side[i]->chara, -1, gTeamSel->colorCount[i]+1, NULL, &gTeamSel->costumeBox[i],i,((unsigned)gTeamSel->side[i]->cur<5?teamDamage[i][gTeamSel->side[i]->cur]:0));
            }else if(gTeamSel->side[i]->member[gTeamSel->side[i]->cur].color>=0 && gTeamSel->side[i]->member[gTeamSel->side[i]->cur].color<gTeamSel->colorCount[i]) {
                u32 *row = *(u32 **)((u8 *)&gTeamSel->costumeBox[i] + 4);
                const u16 *label = (Bt4_DamageBase(gTeamSel->side[i]->chara, gTeamSel->side[i]->member[gTeamSel->side[i]->cur].color)>=0 || Bt4Costume_Grant(gTeamSel->side[i]->chara, gTeamSel->side[i]->member[gTeamSel->side[i]->cur].color)) ? NULL :
                    (const u16 *)((u8 *)row + (row[1 + gTeamSel->side[i]->member[gTeamSel->side[i]->cur].color] & ~3u));
                Bt4Costume_AttachCaption(flash, &ref, gTeamSel->side[i]->chara, gTeamSel->side[i]->member[gTeamSel->side[i]->cur].color + 1, gTeamSel->colorCount[i], label, &gTeamSel->costumeBox[i],i,((unsigned)gTeamSel->side[i]->cur<5?teamDamage[i][gTeamSel->side[i]->cur]:0));
            } else {
                /* Native TextBox_AttachLine also clears its callback for line -1. */
                TextBox_AttachLine(flash, &ref, 0, 0, -1, &gTeamSel->costumeBox[i]);
            }
        }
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
                if (TeamSel_IsRealChara(chara)) {
                    cost = ChrTbl_GetCost(chara);
                } else {
                    cost = 0;
                }
                sprintf(name2, "mc_chara_%03d", j);
                Flash_FindLabel(flash, name, name2, &ref);
                if (gTeamSel->side[i]->cost + cost > gTeamSel->dpMax) {
                    Flash_ClipSetColor(flash, &ref, 0.4f);
                } else if (TeamSel_IsRealChara(chara)) {
                    Flash_ClipSetColor(flash, &ref, TeamSel_IsCharaFree(i, chara) ? 1.0f : 0.4f);
                } else {
                    Flash_ClipSetColor(flash, &ref, 1.0f);
                }
                sprintf(name2, "mc_dp_num_%03d", j);
                Flash_FindLabel(flash, name, name2, &ref);
                if (TeamSel_IsRealChara(chara)) {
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
                if (TeamSel_IsRealChara(chara)) {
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
#ifdef PORT
    if(modern){Port_MenuPage(0);ModernTeamDraw();return;}
    if(sTagSelectActive)TeamSel_TagDrawFilter();
#endif
#ifdef PORT
    extern void Flash_PortPortraits(const void *,const void *);
    Flash_PortPortraits(gTeamSel->tex[23],gTeamSel->tex[22]);
#endif
    for (i = 0; i < TEAMSEL_FLASH_NUM; i++) {
#ifdef PORT
        if(sTagSelectActive && (gTeamSel->flags&TEAMSEL_STAGE) && i>0)continue;
        /* The map first, its reel open and nothing chosen yet: the team strips (the movies after the first: the faces of
           each side's team, with their cost plates) are the fighters' select, showing the last battle's or nobody's, over the
           reel's title and the music bar. As the Tag Select's, they are not drawn here (user: "a part of the select stays in
           the map"). */
        if(sPortStageFirst==3 && (gTeamSel->flags&TEAMSEL_STAGE) && i>0)continue;
        Port_MenuMovie(i);
#endif
#ifdef PORT
        if(i>=5 && i<7 && gTeamSel->side[i-5] && gTeamSel->side[i-5]->state==TEAMSEL_ST_COLOR){
            extern void Flash_DrawOutfitPlate(MFlash *);
            Flash_DrawOutfitPlate(&gTeamSel->flash[i]);
        }else
#endif
        Flash_Draw(&gTeamSel->flash[i]);
    }
#ifdef PORT
    Port_MenuMovie(0);
    Flash_PortPortraits(NULL,NULL);
#endif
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
        Port_MenuPage(0);
        return;
    }
#endif
    Font_FlushAll();
    IconWin_Draw();
    ItemPanel_Draw(0);
    ItemPanel_Draw(1);
    ItemHelp_Draw(gTeamSel->help);
#ifdef PORT
    if (TEAMSEL_PORT_HOLD()) {
        PortCharSel_MuteOff(); /* (the hold of the map first: all of it ran, none of it was shown) */
    }
    Port_MenuPage(0);
#endif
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
f32 TeamSel_Input(s32 *result) {
    s32 i;
    s32 pads = 0;
    s32 r;
    s32 chara;
    s32 idx;

#ifdef PORT
    /* Hidden regression enters the actual team stage reel, then sends normal
     * directional input through the same handler as the player's controller. */
    if(getenv("BT4_RENDER_TEST")&&getenv("BT4_TEAM_MAP_BROWSE_TEST")&&!sTagSelectActive){
        static int selected,tick;
        gPad[0].gamePressed=gPad[0].gameRepeat=gPad[0].gameHeld=0;
        if(!selected&&(gTeamSel->flash[0].flags&MFLASH_PAD)){
            for(idx=0;idx<gTeamSel->stageCount;++idx)if(gTeamSel->stageIds[idx]==0){
                Flash_GotoLabel(&gTeamSel->flash[0],"fl_map",1);
                gTeamSel->flags|=TEAMSEL_STAGE|TEAMSEL_STARTED;
                gTeamSel->faceMask=1;gTeamSel->stage->state=TEAMSEL_STAGE_GRID;
                gTeamSel->stage->row=idx/TS_STAGE_COLS;gTeamSel->stage->col=idx%TS_STAGE_COLS;gTeamSel->stage->stage=0;
                TeamSel_SetStageChips();TeamSel_ClipGoto(0,0,TEAMSEL_CLIP_STAGE_CHIP,"fl_on_start");TeamSel_RequestStage();
                fprintf(stderr,"team map selector fixture: stage=0 index=%d count=%d\n",idx,gTeamSel->stageCount);selected=1;break;
            }
        }
        if(selected&&++tick>=170&&(tick-170)%40==0){
            int step=(tick-170)/40;gPad[0].gameRepeat=step<10?2:step<20?1:step<40?4:8;
            if(step==60){fprintf(stderr,"team map browse fixture: complete\n");exit(0);}
        }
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
#ifdef PORT
        if (sPortStageFirst != 1) /* (the map first: the name chips come in once the map is chosen, not over it) */
#endif
        for (i = 0; i < pads; i++) {
            TeamSel_ClipGoto(i + 3, i, TEAMSEL_CLIP_CHIP, "fl_on_start");
        }
        gTeamSel->flags |= TEAMSEL_STARTED;
    }

#ifdef PORT
    if (PortCharSel_InCinema()) { /* the way to the battle: nothing chosen any more; at its end the screen is left */
        PortCharSel_CineBlank();
        if ((gPad[0].gamePressed | gPad[1].gamePressed) & (PADG_CROSS | PADG_START)) {
            PortCharSel_CinemaSkip(); /* (a press of either player skips it: online the pads are the two copies', the same on both) */
        }
        if (PortCharSel_CinemaDone() && !(gTeamSel->flags & TEAMSEL_LEAVING)) {
            gTeamSel->flags |= TEAMSEL_STAGE | TEAMSEL_DECIDED | TEAMSEL_LEAVING;
            gTeamSel->timer = 0;
        }
        return;
    }
    if (sPortStageFirst == 1 && !(gTeamSel->flags & TEAMSEL_STAGE)) { /* the map first: its reel as the screen is ready */
        Flash_GotoLabel(&gTeamSel->flash[0], "fl_map", 1);
        IconWin_Open();
        TeamSel_ClipGoto(0, 0, TEAMSEL_CLIP_STAGE_CHIP, "fl_on_start");
        gTeamSel->flags |= TEAMSEL_STAGE;
        gTeamSel->faceMask = 1;
        gTeamSel->stage->state = TEAMSEL_STAGE_GRID;
        sPortStageFirst = 3;
        return;
    }
    if (sPortStageFirst == 3 && (gTeamSel->flags & TEAMSEL_STAGE) && gTeamSel->stage->state == TEAMSEL_STAGE_GRID &&
        (gPad[0].gamePressed & 0x400)) { /* back from the first map: the screen is left */
        IconWin_Close();
        ColorFade_StartOut(0, 0, 0, 0x14);
        *result = 0;
        Snd_PlaySe(1, 2);
        return;
    }
    if (!(gTeamSel->flags & TEAMSEL_STAGE) && PortCharSel_Shown(0)) {
        PortCharSel_Touch();
    }
#endif
#ifdef PORT
    /* Private regression: normal row navigation, confirm, cancel, reselect.
       No cursor, skin or selector state is assigned by this driver. */
    if (getenv("BT3_BACKGROUND_TEST") && getenv("BT3_NET_LOCAL_TEST") && (getenv("BT3_ZW_NAV_TEST") || getenv("BT3_ZW_AUTO")) && sZwCount>0) {
        static s32 tick, phase[2][TS_MEMBER_MAX], hold[2][TS_MEMBER_MAX];
        s32 side;
        for(side=0;side<2;side++)gPad[side].gamePressed=gPad[side].gameRepeat=0;
        if(++tick%30==0)for(side=0;side<2;side++) {
            TeamSelSide *sd=gTeamSel->side[side];
            s32 member=sd->cur,cell,choice;
            if(gTeamSel->flags&TEAMSEL_STAGE){gPad[0].gamePressed=0x200;break;}
            if(sd->state==TEAMSEL_ST_TEAM) {
                s32 wanted=gTeamSel->battleType==2 || sZwCount==1 ? 1 : 2;
                if(sd->memberCount>=wanted && member!=TS_CUR_MENU)gPad[side].gameRepeat=2;
                else gPad[side].gamePressed=0x200;
                continue;
            }
            if(member<0 || member>=TS_MEMBER_MAX)continue;
            choice=(side+member)%sZwCount;
            for(cell=0;cell<gTeamSel->cellCount[side];cell++)if(PortZw_GridAt(side,cell)==choice)break;
            if(cell==gTeamSel->cellCount[side])continue;
            if(phase[side][member]==0 && sd->state==TEAMSEL_ST_GRID) {
                if(sd->member[sd->cur].row!=cell/7)gPad[side].gameRepeat=8;
                else if(sd->member[sd->cur].col!=cell%7)gPad[side].gameRepeat=2;
                else {
                    if(getenv("BT3_ZW_AUTO_HOLD") && hold[side][member]++<4)continue;
                    fprintf(stderr,"bt3: selector buttons: team side %d member %d password row %d slot %d skin %d\n",side,member,cell/7,cell%7,sTeamSkin[side]);
                    gPad[side].gamePressed=0x200;phase[side][member]=1;
                }
            } else if(phase[side][member]==1) {
                if(sd->state==TEAMSEL_ST_PLATE){gPad[side].gamePressed=0x400;phase[side][member]=2;}
                else if(sd->state==PORT_ST_ZWFORM)gPad[side].gamePressed=0x200;
            } else if(phase[side][member]==2) {
                if(sd->state==TEAMSEL_ST_GRID){
                    fprintf(stderr,"bt3: selector buttons: team side %d member %d cancel and reselect OK\n",side,member);
                    gPad[side].gamePressed=0x200;phase[side][member]=3;
                } else if(sd->state==PORT_ST_ZWFORM)gPad[side].gamePressed=0x400;
            } else if(phase[side][member]==3 && sd->state!=TEAMSEL_ST_DONE)gPad[side].gamePressed=0x200;
        }
    }
#endif

    if (gTeamSel->flags & TEAMSEL_STAGE) {
#ifdef PORT
        if (!Port_NetActive() && !Port_NetSession()) {
            if (gPad[0].repeat & PAD_LSTICK_UP) gPad[0].gameRepeat |= PADG_UP;
            if (gPad[0].repeat & PAD_LSTICK_DOWN) gPad[0].gameRepeat |= PADG_DOWN;
            if (gPad[0].repeat & PAD_LSTICK_LEFT) gPad[0].gameRepeat |= PADG_LEFT;
            if (gPad[0].repeat & PAD_LSTICK_RIGHT) gPad[0].gameRepeat |= PADG_RIGHT;
        }
#endif
        switch (gTeamSel->stage->state) {
        case TEAMSEL_STAGE_GRID:
            if (gPad[0].gameRepeat & 1) {
                TeamSel_ClipGoto(0, 0, TEAMSEL_CLIP_STAGE_CHIP, "fl_off_start");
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
#ifdef PORT
                } else if (sPortStageFirst == 3) {
                    /* the map first: kept, and on to the fighters, in front of it (the select's world made with it) */
                    sPortFirstRow = gTeamSel->stage->row;
                    sPortFirstCol = gTeamSel->stage->col;
                    sPortFirstStage = gTeamSel->stage->stage;
                    PortCharSel_SetStage(sPortFirstStage);
                    gTeamSel->flags &= ~TEAMSEL_STAGE;
                    Flash_GotoLabel(&gTeamSel->flash[0], "fl_map_cansel", 1);
                    IconWin_Close();
                    TeamSel_ClipGoto(0, 0, TEAMSEL_CLIP_STAGE_CHIP, "fl_off_start");
                    gTeamSel->faceMask = 0;
                    sPortStageFirst = 2;
                    {   /* the name chips held back while the map was chosen: in now, for the fighters */
                        s32 q;

                        for (q = 0; q < pads; q++) {
                            TeamSel_ClipGoto(q + 3, q, TEAMSEL_CLIP_CHIP, "fl_on_start");
                        }
                    }
#endif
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
                if (gTeamSel->players != TEAMSEL_PLAYERS_TWO) {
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
            if (gPad[0].gameRepeat & 8) {
                gTeamSel->stage->bgmCursor--;
                if (gTeamSel->stage->bgmCursor < 0) {
                    gTeamSel->stage->bgmCursor = gTeamSel->bgmCount - 1;
                }
                Snd_PlaySe(1, 0);
            } else if (gPad[0].gameRepeat & 4) {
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
#ifdef PORT
            {
                s32 at=PortZw_GridPick(CUR_N);
                if (at>=0 && (gPad[i].gamePressed & 0x200)) {
                    sZwRow[CUR_N]=at/7;sZwCol[CUR_N]=at%7;sZwPick[CUR_N]=0;
                    PortZw_GridChoose(CUR_N,at);
                    break;
                }
            }
#endif
                if (gPad[i].gameRepeat & 1) {
                    TeamSel_ClipGoto(CUR_N + 3, CUR_N, TEAMSEL_CLIP_CHIP, "fl_off_start");
                    ChrGrid_MoveLeft(gTeamSel->cells[CUR_N], &CUR_MEMBER.col, CUR_MEMBER.row);
                    TeamSel_ClipGoto(CUR_N + 3, CUR_N, TEAMSEL_CLIP_CHIP, "fl_on_start");
                    CUR_SIDE->chara = CUR_SIDE->chip[0][CUR_MEMBER.col];
                    TeamSel_RequestFace(CUR_N);
                    Snd_PlaySe(2, 0);
                } else if (gPad[i].gameRepeat & 2) {
                    TeamSel_ClipGoto(CUR_N + 3, CUR_N, TEAMSEL_CLIP_CHIP, "fl_off_start");
                    ChrGrid_MoveRight(gTeamSel->cells[CUR_N], &CUR_MEMBER.col, CUR_MEMBER.row);
                    TeamSel_ClipGoto(CUR_N + 3, CUR_N, TEAMSEL_CLIP_CHIP, "fl_on_start");
                    CUR_SIDE->chara = CUR_SIDE->chip[0][CUR_MEMBER.col];
                    TeamSel_RequestFace(CUR_N);
                    Snd_PlaySe(2, 0);
                } else if (gPad[i].gameRepeat & 8) {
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
                } else if (gPad[i].gameRepeat & 4) {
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
                            gTeamSel->colorCount[CUR_N] = ChrTbl_WrapCostumeForSide(CUR_N, CUR_SIDE->chara, &CUR_MEMBER.color);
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
#ifdef PORT
                            if (sPortStageFirst == 2) { /* the map was chosen first: back to it, not out of the screen */
                                sPortStageFirst = 1;
                                break;
                            }
#endif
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
#ifdef PORT
                        if (sPortStageFirst == 2) { /* (two pads) the map was chosen first: back to it */
                            sPortStageFirst = 1;
                        } else
#endif
                        {
                            ColorFade_StartOut(0, 0, 0, 0x14);
                            *result = 0;
                        }
                    }
                    Snd_PlaySe(1, 2);
                }
                break;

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
                        gTeamSel->colorCount[CUR_N] = ChrTbl_WrapCostumeForSide(CUR_N, CUR_SIDE->chara, &CUR_MEMBER.color);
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
                        #ifdef PORT
                        sTeamSkin[CUR_N]=0;sZwSel[CUR_N]=-1;
#endif
                        TeamSel_SetChips(CUR_N);
                        CUR_SIDE->chara = CUR_SIDE->chip[0][CUR_MEMBER.col];
                        TeamSel_RequestFace(CUR_N);
                        CUR_SIDE->state = TEAMSEL_ST_GRID;
                    }
                    Snd_PlaySe(2, 0x29);
                }
                break;

            #ifdef PORT
extern int Port_NetSession(void);
#define R6_SETS (Port_NetSession() || Port_Setting("arena_select",0))
#else
#define R6_SETS 0
#endif
            case TEAMSEL_ST_PLATE:
                if (gPad[i].gameRepeat & (R6_SETS ? 9 : 8)) {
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
                } else if (gPad[i].gameRepeat & (R6_SETS ? 6 : 4)) {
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
                } else if (gPad[i].gamePressed & (R6_SETS ? 0x800 : ((CUR_N == 0) ? 2 : 1))) {
                    /* towards the middle of the screen: look at the item set of the plate */
                    if (CUR_MEMBER.plate <= 0) {
                        continue;
                    }
                    if (CUR_CELL.id != TS_RANDOM) {
                        TeamSel_ClipGoto(CUR_N + 5, CUR_N, TEAMSEL_CLIP_CUSTOM_PLATE, "fl_ok");
                        if (CUR_CELL.id == TS_CUSTOM) {
                            ItemPanel_SetChara(CUR_N, CUR_SIDE->chara, CUR_MEMBER.customCol + CUR_MEMBER.customRow * TS_COLS, 0, 1);
                        } else {
                            ItemPanel_SetChara(CUR_N, CUR_SIDE->chara,
#ifdef PORT
                                              sZwSel[CUR_N]>=0?PortZw_TeamPreset(CUR_N):
#endif
                                              CUR_MEMBER.row * TS_COLS + CUR_MEMBER.col,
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
                    if(sZwSel[CUR_N]>=0) {
                        CUR_SIDE->state=sZwFrom[CUR_N];
                        TeamSel_ClipGoto(CUR_N+3,CUR_N,sZwClip[CUR_N],"fl_on_start");
                        PortZw_Hover(CUR_N,CUR_SIDE->state==PORT_ST_ZWFORM);
                    } else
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
#ifdef PORT
                if((gPad[i].gamePressed & 0x800) && (unsigned)CUR_N<2 && (unsigned)CUR_SIDE->cur<5 ){
                    teamDamage[CUR_N][CUR_SIDE->cur]^=1; Snd_PlaySe(1,0);break;
                }
#endif
                if (gPad[i].gameRepeat & 1) {
                    TeamSel_ClipGoto(CUR_N + 5, CUR_N, TEAMSEL_CLIP_COLOR_PLATE, "fl_off_start");
                    
#ifdef PORT
                    CUR_MEMBER.color=Bt4_Cycle(sZwSel[CUR_N]<0?CUR_SIDE->chara:-1,CUR_MEMBER.color,gTeamSel->colorCount[CUR_N],-1);
#else
                    CUR_MEMBER.color--;
                    if (CUR_MEMBER.color < 0) {
                        CUR_MEMBER.color = gTeamSel->colorCount[CUR_N] - 1;
                    }
#endif
                    TeamSel_ClipGoto(CUR_N + 5, CUR_N, TEAMSEL_CLIP_COLOR_PLATE, "fl_on_start");
#ifdef PORT
                    if(sZwSel[CUR_N]>=0){sTeamSkin[CUR_N]=PORT_SKIN_CODE(sZwSel[CUR_N],CUR_MEMBER.color);TeamSel_RequestFace(CUR_N);}
#endif
                    Snd_PlaySe(1, 0);
                } else if (gPad[i].gameRepeat & 2) {
                    TeamSel_ClipGoto(CUR_N + 5, CUR_N, TEAMSEL_CLIP_COLOR_PLATE, "fl_off_start");
                    
#ifdef PORT
                    CUR_MEMBER.color=Bt4_Cycle(sZwSel[CUR_N]<0?CUR_SIDE->chara:-1,CUR_MEMBER.color,gTeamSel->colorCount[CUR_N],1);
#else
                    CUR_MEMBER.color++;
                    if (!(CUR_MEMBER.color < gTeamSel->colorCount[CUR_N])) {
                        CUR_MEMBER.color = 0;
                    }
#endif
                    TeamSel_ClipGoto(CUR_N + 5, CUR_N, TEAMSEL_CLIP_COLOR_PLATE, "fl_on_start");
#ifdef PORT
                    if(sZwSel[CUR_N]>=0){sTeamSkin[CUR_N]=PORT_SKIN_CODE(sZwSel[CUR_N],CUR_MEMBER.color);TeamSel_RequestFace(CUR_N);}
#endif
                    Snd_PlaySe(1, 0);
                } else if (gPad[i].gamePressed & 0x200) {
                    /* the member is complete: fix the character and its item set */
                    CUR_SIDE->mask = 0;
                    Flash_GotoLabel(&gTeamSel->flash[CUR_N + 5], "fl_color_ok", 1);
                    Flash_GotoLabel(&gTeamSel->flash[CUR_N + 3], "fl_out", 1);
                    Flash_GotoLabel(&gTeamSel->flash[CUR_N + 1], "fl_in", 1);
                    TeamSel_ClipGoto(CUR_N + 5, CUR_N, TEAMSEL_CLIP_COLOR_PLATE, "fl_ok");
                    TeamSel_ClipGoto(CUR_N + 5, CUR_N, TEAMSEL_CLIP_CUSTOM_PLATE, "fl_off_start");
                    #ifdef PORT
                    if(sZwSel[CUR_N]>=0) {
                        CUR_MEMBER.chara=CUR_SIDE->chara=Port_SkinChara(sZwSel[CUR_N]);
                        CUR_MEMBER.color=PORT_SKIN_CODE(sZwSel[CUR_N],CUR_MEMBER.color);
                        sTeamSkin[CUR_N]=CUR_MEMBER.color;
                        if(CUR_MEMBER.plate>0)CUR_ITEMS=TS_SAVE->custom[PortZw_TeamPreset(CUR_N)].set[CUR_MEMBER.plate-1];
                        else memset(&CUR_ITEMS,0,sizeof(TsItemSet));
                        TeamSel_ClipGoto(CUR_N+3,CUR_N,sZwClip[CUR_N],"fl_off_start");
                        sZwSel[CUR_N]=-1;
                    } else
#endif
                    if (CUR_SIDE->flags & TEAMSEL_SIDE_FORM) {
                        CUR_MEMBER.chara = CUR_SIDE->chip[0][CUR_MEMBER.form];
                        if (CUR_MEMBER.plate != 0) {
                            if (CUR_CELL.id == TS_CUSTOM) {
                                CUR_ITEMS = TS_SAVE->rec[CUR_MEMBER.customCol + CUR_MEMBER.customRow * TS_COLS].items;
                            } else {
                                CUR_ITEMS = TS_SAVE->custom[CUR_MEMBER.row * TS_COLS + CUR_MEMBER.col].set[CUR_MEMBER.plate - 1];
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
#ifdef PORT
                            chara = ChrGrid_Random(gTeamSel->cells[CUR_N], gTeamSel->masterCount[CUR_N], CUR_N, TeamSel_RandomEligible, &idx);
                            if (chara < 0) {
                                Snd_PlaySe(1, 7);
                                continue;
                            }
#else
                            /* draw a character (and one of its forms) until one is not related to another member */
                            do {
                                for (;;) {
                                    idx = Rand_Range(gTeamSel->masterCount[CUR_N]);
                                    if (gTeamSel->cells[CUR_N][idx].id < TS_RANDOM) {
                                        chara = gTeamSel->cells[CUR_N][idx].id;
                                        break;
                                    }
                                }
                                if (gTeamSel->cells[CUR_N][idx].formCount != 0) {
                                    chara = gTeamSel->cells[CUR_N][idx]
                                                .form[Rand_Range(gTeamSel->cells[CUR_N][idx].formCount)];
                                }
                            } while (!TeamSel_IsCharaFree(CUR_N, chara));
#endif
                            CUR_MEMBER.chara = chara;
                        } else {
                            CUR_MEMBER.chara = CUR_CELL.id;
                            idx = CUR_MEMBER.col + CUR_MEMBER.row * TS_COLS;
                        }
                        if (CUR_MEMBER.plate != 0) {
                            CUR_ITEMS = TS_SAVE->custom[idx].set[CUR_MEMBER.plate - 1];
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
                    }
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
#ifdef PORT
                /* Also allow editing the highlighted confirmed member. Never index + or Finish. */
                if((gPad[i].gamePressed & 0x800) && (unsigned)CUR_N<2 &&
                    (unsigned)CUR_SIDE->cur<5 && CUR_SIDE->cur<CUR_SIDE->memberCount &&
                    Port_Setting("arena_select",0)){
                    teamDamage[CUR_N][CUR_SIDE->cur]^=1;
                    Snd_PlaySe(1,0);break;
                }
#endif
                if (gPad[i].gameRepeat & 1) {
                    TeamSel_ClipGoto(CUR_N + 1, CUR_N, TEAMSEL_CLIP_TEAM, "fl_off_start");
                    CUR_SIDE->cur--;
                    if (CUR_SIDE->cur < 0) {
                        CUR_SIDE->cur = TS_CUR_MENU;
                    } else if (CUR_SIDE->cur > CUR_SIDE->memberCount) {
                        CUR_SIDE->cur = CUR_SIDE->memberCount;
                    }
                    TeamSel_ClipGoto(CUR_N + 1, CUR_N, TEAMSEL_CLIP_TEAM, "fl_on_start");
                    if (CUR_SIDE->cur == TS_CUR_MENU) {
                        CUR_SIDE->chara = CUR_SIDE->member[0].chara;
                    } else {
                        CUR_SIDE->chara = CUR_MEMBER.chara;
                    }
                    TeamSel_RequestFace(CUR_N);
                    Snd_PlaySe(1, 0);
                } else if (gPad[i].gameRepeat & 2) {
                    TeamSel_ClipGoto(CUR_N + 1, CUR_N, TEAMSEL_CLIP_TEAM, "fl_off_start");
                    CUR_SIDE->cur++;
                    if (CUR_SIDE->cur > TS_CUR_MENU) {
                        CUR_SIDE->cur = 0;
                    } else if (CUR_SIDE->cur > CUR_SIDE->memberCount) {
                        CUR_SIDE->cur = TS_CUR_MENU;
                    }
                    TeamSel_ClipGoto(CUR_N + 1, CUR_N, TEAMSEL_CLIP_TEAM, "fl_on_start");
                    if (CUR_SIDE->cur == TS_CUR_MENU) {
                        CUR_SIDE->chara = CUR_SIDE->member[0].chara;
                    } else {
                        CUR_SIDE->chara = CUR_MEMBER.chara;
                    }
                    TeamSel_RequestFace(CUR_N);
                    Snd_PlaySe(1, 0);
#ifdef PORT
                } else if ((gPad[i].gameRepeat & 4) && CUR_SIDE->cur != TS_CUR_MENU && CUR_SIDE->memberCount != 0 &&
                           !Port_NetSession()) {
                    /* down: to the End plate drawn under the team (port_charsel.c); offline only, so both
                       machines of an online match keep reading the pad the same way */
                    TeamSel_ClipGoto(CUR_N + 1, CUR_N, TEAMSEL_CLIP_TEAM, "fl_off_start");
                    CUR_SIDE->cur = TS_CUR_MENU;
                    TeamSel_ClipGoto(CUR_N + 1, CUR_N, TEAMSEL_CLIP_TEAM, "fl_on_start");
                    CUR_SIDE->chara = CUR_SIDE->member[0].chara;
                    TeamSel_RequestFace(CUR_N);
                    Snd_PlaySe(1, 0);
                } else if ((gPad[i].gameRepeat & 8) && CUR_SIDE->cur == TS_CUR_MENU && !Port_NetSession()) {
                    /* up: back from End to the first free slot (or the last member) */
                    TeamSel_ClipGoto(CUR_N + 1, CUR_N, TEAMSEL_CLIP_TEAM, "fl_off_start");
                    CUR_SIDE->cur = CUR_SIDE->memberCount < TS_CUR_MENU ? CUR_SIDE->memberCount : TS_CUR_MENU - 1;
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
                        #ifdef PORT
                        sTeamSkin[CUR_N]=0;sZwSel[CUR_N]=-1;
#endif
                        TeamSel_SetChips(CUR_N);
                        CUR_SIDE->chara = CUR_SIDE->chip[0][CUR_MEMBER.col];
                        TeamSel_RequestFace(CUR_N);
                        gTeamSel->backup[CUR_N] = CUR_MEMBER;
                        CUR_SIDE->state = TEAMSEL_ST_GRID;
                        Snd_PlaySe(1, 1);
                    } else if (CUR_SIDE->memberCount != 0) {
                        /* the team is complete */
                        Flash_GotoLabel(&gTeamSel->flash[CUR_N + 1], "fl_out", 1);
                        TeamSel_ClipGoto(CUR_N + 1, CUR_N, TEAMSEL_CLIP_TEAM, "fl_ok");
                        CUR_SIDE->state = TEAMSEL_ST_DONE;
                        if (gTeamSel->players != TEAMSEL_PLAYERS_TWO && gTeamSel->base == 0) {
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

#ifdef PORT
        case PORT_ST_ZW: /* the custom characters' reel */
        case PORT_ST_ZWFORM: { /* one's forms */
            s32 forms = CUR_SIDE->state == PORT_ST_ZWFORM;
            s32 at = sZwRow[CUR_N] * 7 + sZwCol[CUR_N];
            s32 clip = forms ? TEAMSEL_CLIP_FORM_CHIP : TEAMSEL_CLIP_CUSTOM_CHIP;
            s32 rows = (sZwCount + 6) / 7;

            CUR_MEMBER.customCol = sZwCol[CUR_N]; /* (the reel's cursor: the game's clip of the chip is found by these) */
            CUR_MEMBER.form = sZwPick[CUR_N];
            if (gPad[i].gameRepeat & 3) { /* along the row (or the forms) */
                s32 len = forms ? sZwForms[at] : PortZw_RowLen(sZwRow[CUR_N]);
                s32 *c = forms ? &sZwPick[CUR_N] : &sZwCol[CUR_N];

                if (len > 1) {
                    TeamSel_ClipGoto(CUR_N + 3, CUR_N, clip, "fl_off_start");
                    *c = (*c + ((gPad[i].gameRepeat & 1) ? len - 1 : 1)) % len;
                    CUR_MEMBER.customCol = sZwCol[CUR_N];
                    CUR_MEMBER.form = sZwPick[CUR_N];
                    TeamSel_ClipGoto(CUR_N + 3, CUR_N, clip, "fl_on_start");
                    PortZw_Hover(CUR_N, forms);
                    Snd_PlaySe(2, 0);
                }
            } else if (!forms && (gPad[i].gameRepeat & 0xC) && rows > 1) { /* another row */
                s32 up = (gPad[i].gameRepeat & 8) != 0;

                Flash_GotoLabel((&gTeamSel->flash[CUR_N+3]), up ? "fl_reel_down" : "fl_reel_up", 1);
                CUR_SIDE->mask = 1;
                TeamSel_ClipGoto(CUR_N + 3, CUR_N, clip, "fl_off_start");
                sZwRow[CUR_N] = (sZwRow[CUR_N] + (up ? rows - 1 : 1)) % rows;
                if (sZwCol[CUR_N] >= PortZw_RowLen(sZwRow[CUR_N])) {
                    sZwCol[CUR_N] = PortZw_RowLen(sZwRow[CUR_N]) - 1;
                }
                CUR_MEMBER.customCol = sZwCol[CUR_N];
                TeamSel_ClipGoto(CUR_N + 3, CUR_N, clip, "fl_on_start");
                PortZw_SetChips(CUR_N, 0);
                PortZw_Hover(CUR_N, 0);
                Snd_PlaySe(2, up ? 2 : 1);
            } else if (gPad[i].gamePressed & 0x200) {
                if (!forms && at < sZwCount && sZwForms[at] > 1) { /* into its forms */
                    sZwPick[CUR_N] = 0;
                    Flash_GotoLabel((&gTeamSel->flash[CUR_N+3]), "fl_form", 1);
                    CUR_SIDE->mask = 1;
                    TeamSel_ClipGoto(CUR_N + 3, CUR_N, TEAMSEL_CLIP_CUSTOM_CHIP, "fl_off_start");
                    CUR_MEMBER.form = 0;
                    TeamSel_ClipGoto(CUR_N + 3, CUR_N, TEAMSEL_CLIP_FORM_CHIP, "fl_on_start");
                    PortZw_SetChips(CUR_N, 1);
                    PortZw_Hover(CUR_N, 1);
                    CUR_SIDE->state = PORT_ST_ZWFORM;
                    Snd_PlaySe(2, 0x29);
                } else if (at < sZwCount && TeamSel_FitsDp(CUR_N,CUR_SIDE->chara) && TeamSel_IsCharaFree(CUR_N,CUR_SIDE->chara)) { /* chosen: its capsules, then its costume, as the game does a fighter */
                    s32 skin = forms ? sZwForm[at][sZwPick[CUR_N] < sZwForms[at] ? sZwPick[CUR_N] : 0] : sZwSkin[at];

                    sZwSel[CUR_N] = skin;
                    sZwFrom[CUR_N] = CUR_SIDE->state;
                    sZwClip[CUR_N] = clip;
                    CUR_SIDE->flags &= ~(TEAMSEL_SIDE_FORM | TEAMSEL_SIDE_CUSTOM);
                    Flash_GotoLabel((&gTeamSel->flash[CUR_N+5]), "fl_custom_in", 1);
                    TeamSel_ClipGoto(CUR_N + 3, CUR_N, clip, "fl_ok");
                    gTeamSel->plateCount[CUR_N] = gTeamSel->battleType==2?1:4;
                    if (!(CUR_MEMBER.plate < gTeamSel->plateCount[CUR_N])) {
                        CUR_MEMBER.plate = 0;
                    }
                    TeamSel_ClipGoto(CUR_N + 5, CUR_N, TEAMSEL_CLIP_CUSTOM_PLATE, "fl_on_start");
                    gTeamSel->colorCount[CUR_N] = Port_SkinCostumes(skin);
                    CUR_MEMBER.color = 0;
                    CUR_SIDE->state = TEAMSEL_ST_PLATE;
                    Snd_PlaySe(1, 1);
                }
            } else if (gPad[i].gamePressed & 0x400) { /* back: from the forms to the reel, from the reel to the grid */
                Flash_GotoLabel((&gTeamSel->flash[CUR_N+3]), "fl_form", 1);
                CUR_SIDE->mask = 1;
                TeamSel_ClipGoto(CUR_N + 3, CUR_N, clip, "fl_off_start");
                CUR_SIDE->state=TEAMSEL_ST_GRID;
                TeamSel_ClipGoto(CUR_N+3,CUR_N,TEAMSEL_CLIP_CHIP,"fl_on_start");
                TeamSel_SetChips(CUR_N);
                CUR_SIDE->chara=CUR_SIDE->chip[0][CUR_MEMBER.col];
                TeamSel_RequestFace(CUR_N);
                Snd_PlaySe(2, 0x29);
            }
            break;
        }
#endif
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
                        gTeamSel->colorCount[CUR_N] = ChrTbl_WrapCostumeForSide(CUR_N, CUR_SIDE->chara, &CUR_MEMBER.color);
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
#ifdef PORT
                if (gTeamSel->side[(i + gTeamSel->base) ^ 1]->state == TEAMSEL_ST_DONE && sPortStageFirst == 2) {
                    /* both teams are complete, the map chosen first: the battle there, by the new select's way to it
                       (the camera to the first fighter, round him, the other team's first in front:
                       PortCharSel_CinemaStart; TeamSel_Run leaves at its end), else after the game's VS of 60 frames */
                    gTeamSel->stage->row = sPortFirstRow;
                    gTeamSel->stage->col = sPortFirstCol;
                    gTeamSel->stage->stage = sPortFirstStage;
                    gTeamSel->faceMask = 0;
                    if (!PortCharSel_CinemaStart(gTeamSel->side[PortCharSel_NetSide(0) ^ 1]->member[0].chara, gTeamSel->side[PortCharSel_NetSide(0) ^ 1]->member[0].color,
                                                 gTeamSel->side[PortCharSel_NetSide(0)]->member[0].chara, gTeamSel->side[PortCharSel_NetSide(0)]->member[0].color)) {
                        Flash_GotoLabel(&gTeamSel->flash[0], "fl_vs", 1);
                        gTeamSel->flags |= TEAMSEL_STAGE | TEAMSEL_DECIDED | TEAMSEL_LEAVING;
                        gTeamSel->timer = 0x3C;
                    }
                    Snd_PlaySe(1, 1);
                } else
#endif
                if (gTeamSel->side[(i + gTeamSel->base) ^ 1]->state == TEAMSEL_ST_DONE) {
                    /* both teams are complete: on to the stage */
                    Flash_GotoLabel(&gTeamSel->flash[0], "fl_map", 1);
                    IconWin_Open();
#ifdef PORT
                    TeamSel_SelectRandomStage();
#endif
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
#define TS_RANDOM_BGM() Bt4_BgmRandom(gTeamSel->bgmCount,gTeamSel->bgmIds)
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
    if(gTeamSel)ModernTeamStart(gTeamSel->stageCount,gTeamSel->stageIds);
    if (gTeamSel == NULL) {
        extern void Port_UiNotice(const char *);
        Port_UiNotice("Could not load the team selector. Returning to the menu.");
        return 0;
    }
    PortCharSel_Begin(1); /* (BT4decomp: the new screen, src/menu/port_charsel.c) */
    {   /* the map first (the setting select_stage_first, 1 by default): offline, with the new screen */
        extern int Port_Setting(const char *name, int def), Port_NetSession(void), Port_NetActive(void);
        sPortStageFirst = PortSelFlow_StageFirst(Port_NetSession() || Port_NetActive(), 0, PortCharSel_On(),
                                                 Port_Setting("select_stage_first", 1)); /* (include/menu/port_selflow.h: online it does not depend on the screen) */
#ifdef __ANDROID__
        {   /* Ranked (Android only, so both copies are this game): the map first, then the fighters and the way to the battle with no
               loading screen, as it was before the online order went back to the game's own. Both players need this build. */
            extern int Port_RankedActive(void);

            if (Port_RankedActive()) {
                sPortStageFirst = 1;
            }
        }
#endif
        PortSelDiag_Flow("team", Port_NetSession() || Port_NetActive(), sPortStageFirst, PortCharSel_On());
    }
#endif
    ColorFade_StartIn(0, 0, 0, 0x14);
    while (1) {
        Gfx_BeginFrame();
        if(!ModernTeamBusy()){TeamSel_UpdateFaceLoad();TeamSel_UpdateStageLoad();}
        Pad_Update();
        Snd_Update();
        ColorFade_Update();
        if (!(gProgress->flags & MPROG_FREEZE)) {
            TeamSel_Update();
        }
#ifdef PORT
        TeamSel_PortFrame();
#endif
        TeamSel_Draw();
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
#ifdef PORT
            /* Local portrait reads must not extend the network timeline. */
            { extern int Port_NetActive(void); if (Port_NetActive()) break; }
#endif
            if (gTeamSel->faceState == TEAMSEL_LOAD_IDLE || gTeamSel->stageState == TEAMSEL_LOAD_IDLE) {
                break;
            }
            continue;
        }
        if (gTeamSel->flags & TEAMSEL_LEAVING) {
            if (--gTeamSel->timer == -1) {
                /* the stage was chosen 60 frames ago: fade out and remember the choices for the next visit */
#ifdef PORT
                if (PortCharSel_InCinema()) {
                    PortHold_Capture(); /* the way's last frame is kept, to stay on over the battle's loading */
                }
                if (!PortHold_Active()) {
                    ColorFade_StartOut(0, 0, 0, PortCharSel_InCinema() ? 1 : 0x14); /* (after the way to the battle: a cut) */
                }
#else
                ColorFade_StartOut(0, 0, 0, 0x14);
#endif
                gTsProgress->team[0] = *(TsTeam *)gTeamSel->side[0];
                gTsProgress->team[1] = *(TsTeam *)gTeamSel->side[1];
                gTsProgress->stageCell = gTeamSel->stage->col + gTeamSel->stage->row * TS_STAGE_COLS;
                gTsProgress->bgm = gTeamSel->bgmIds[gTeamSel->stage->bgm];
#ifdef PORT
                {   /* diagnostics only (BT3_SELECT_DIAG): the canonical result of the select, the same from either screen */
                    PortSelCanon canon;

                    PortSelCanon_Clear(&canon);
                    canon.kind = 2;
                    canon.players = gTsProgress->players;
                    canon.stage = gTsProgress->stageCell;
                    canon.bgm = gTsProgress->bgm;
                    {
                        s32 side, slot;

                        for (side = 0; side < 2; side++) {
                            for (slot = 0; slot < TS_MEMBER_MAX; slot++) {
                                PortSelCanon_PutMember(&canon, side, slot, (const s32 *)&gTsProgress->team[side].member[slot]);
                            }
                        }
                    }
                    PortSelDiag_Leave("team", &canon);
                }
                if (PortHold_Active()) {
                    break; /* no fade to black: the picture goes straight on into the loading (stg_b.c PortHold_*) */
                }
#endif
            }
            continue;
        }
        TeamSel_Input(&result);
    }
#ifdef PORT
    ModernTeamEnd();
    File_CancelRequests();
#endif

#ifdef PORT
    PortCharSel_End();
    sPortStageFirst = 0;
#endif
    if (result != 0) {
        s32 handicap[2] = { 1, 1 };

#ifdef PORT
        /* PC build: "random" also draws the added stages, as in the duel's select (menu_c_e.c has the note). */
        if (gTeamSel->stage->stage == TS_STAGE_RANDOM && sPortStagesAdded) {
            do {
                gTeamSel->stage->stage = gTeamSel->stageIds[Rand_Range(gTeamSel->stageCount)];
            } while (gTeamSel->stage->stage == TS_STAGE_RANDOM || !((gTeamSel->stage->stage < TS_STAGE_RANDOM) || (gTeamSel->stage->stage >= 0x27 && gTeamSel->stage->stage < 0x63)));
        }
#endif
        if (gTeamSel->stage->stage == TS_STAGE_RANDOM) {
            do {
                gTeamSel->stage->stage = gTeamSel->stageIds[Rand_Range(gTeamSel->stageCount - 1)];
            } while (!((gTeamSel->stage->stage < TS_STAGE_RANDOM) || (gTeamSel->stage->stage >= 0x27 && gTeamSel->stage->stage < 0x63)));
        }
        bgm = gTeamSel->bgmIds[gTeamSel->stage->bgm];
        if (bgm == TS_BGM_RANDOM) {
            bgm = TS_RANDOM_BGM();
        }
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
                BattleSetup_SetMember(i, j, gTeamSel->side[i]->member[j].chara, gTeamSel->side[i]->member[j].color,
                                      j<5?teamDamage[i][j]:0, cpuLevel, 100.0f, gTeamSel->side[i]->member[j].items.id);
            }
        }
        BattleSetup_Finish();
    }
    TeamSel_Term();
    Dma_ResetBuffers();
    return result;
}

#ifdef PORT
#include "tag_team_select.inc"
#endif

#include "common.h"
#ifdef PORT
extern s32 Port_NetSession(void);
#endif
#include "menu/menu_d.h"
#include "sys/common.h"
#include "sys/pad.h"
#include "sys/save.h"
#ifdef PORT
#include "battle/col_c.h" /* FontStyle / FONT_ALIGN_* / FONT_SHADOW_*, for the names of added stages */
#include "plat_stages.h"  /* the manifest of added stages: their ids, names and file aliases */
extern s32 ChrGrid_Random(const void *, s32, s32, s32 (*)(s32, s32), s32 *);
#include "plat_songs.h"   /* the manifest of added songs (the music select) */
#include "bt4_goku_costumes.h"
#include "bt4_damage.h"
#include <stdio.h>
#include <stdlib.h>
/* include/battle/view_a.h holds these, but pulling it in clashes with menu_d.h (MsgWin_Init); the values are
   fixed, so they are repeated here for the stage list of the PC build. */
#define STGGRID_COLS 6
#define STGGRID_ID_LOCKED 0x24
#define STGGRID_ID_EMPTY 0x25
static s32 sPortStagesAdded; /* this stage select shows stages from outside the disc */
static s32 sPortSongsAdded;  /* ... and its music list songs from outside the disc */
static s32 sPortSongNameHidden, sPortStageNameHidden;
/* The map before the fighters (Dragon Rage, the user's order; offline with the new select): 1 the reel to open as the
   screen is ready, 3 choosing in it, 2 chosen (kept: when both sides are done the battle goes there), 0 the game's */
static s32 sPortStageFirst, sPortFirstRow, sPortFirstCol, sPortFirstStage;
/* The port's stage-name overlay (port/src/gs/ui.cpp / gs_draw.c): the names of added stages are drawn by the
   port, over the picture, from its own stylized art. The menu only fills the name's rectangle and which image. */
static void *sPortStagePictures[2];
extern volatile int gUiNameX, gUiNameY, gUiNameW, gUiNameH;
extern volatile int gUiNameIdx, gUiNameReady;
extern volatile int gUiSongX, gUiSongY, gUiSongW, gUiSongH;
extern volatile int gUiSongIdx, gUiSongReady, gUiSongLit;
#endif
#ifdef PORT
extern void Port_MenuPage(int screen); /* port/src/gs_marker.c: widescreen menus */
extern void Port_MenuFill(int on);
extern void Port_MenuMovie(int index);
#endif

/*
 * CharSel, 0x342190..0x348D78: the character / stage / music select of the versus modes (progress modes 38..41
 * with archive 5, 44..45 with archive 6). One object, written in three chunks (menu_c_e.c 0x342190..0x342588,
 * menu_d.c 0x342588..0x348710, menu_e.c 0x348710..0x348D78) and merged here; layouts in include/menu/menu_d.h.
 * Its read-only data starts with the chip tables of the first functions at 0x3B38F0; its work pointer gCharSel
 * is the word at 0x3B38D4, right behind the previous object's jump table.
 *
 * Two sides (0 = left) each pick a character on a 7-column reel (optionally a form, or one of the saved custom
 * characters), an item set and a costume; then pad 0 picks the stage on a 6-column reel whose seventh column is
 * the music entry. CharSel_Run is the frame loop: it calls Init / UpdateFaceLoad / UpdateStageLoad / Update /
 * Input / Draw / Term and, when the screen ends with a choice, writes the battle setup: it is the hand-off from
 * the versus menu to the battle.
 */

CharSel *gCharSel = NULL;
static int outfitDamage[2];

extern void Bt4Costume_AttachCaption(MFlash *flash, MFlashRef *ref, s32 chara, s32 number, s32 total, const u16 *name, void *storage, s32 player, s32 damage);
extern void TextBox_Init(MTextBox *box, void *text, u32 preset);
extern void TextBox_SetUnk80(MTextBox *box, s32 value);
extern void TextBox_AttachLine(MFlash *flash, MFlashRef *ref, s32 x, s32 y, s32 line, MTextBox *box);
extern void TextBox_AttachString(MFlash *flash, MFlashRef *ref, s32 x, s32 y, u16 *text, MTextBox *box);
extern void Flash_ClipSetOffset(MFlash *flash, MFlashRef *ref, s32 x, s32 y);
extern void IconWin_SetIcon(s32 icon);
extern s32 ChrGrid_IsSelectable(MChrCell *cells, s32 index);
extern s32 ChrGrid_MoveRight(MChrCell *cells, s32 *col, s32 row);
extern s32 ChrGrid_MoveLeft(MChrCell *cells, s32 *col, s32 row);
extern void ChrGrid_MoveDown(MChrCell *cells, s32 *col, s32 *row, s32 rows);
extern void ChrGrid_MoveUp(MChrCell *cells, s32 *col, s32 *row, s32 rows);
extern void ChrGrid_NextForm(s32 *forms, s32 *index);
extern void ChrGrid_PrevForm(s32 *forms, s32 *index);
extern s32 ChrGrid_FixCursor(MChrCell *cells, s32 *col, s32 *row, s32 rows);
extern s32 StgGrid_IsSelectable(s32 *ids, s32 index);
extern void StgGrid_MoveRight(s32 *ids, s32 *col, s32 row);
extern void StgGrid_MoveLeft(s32 *ids, s32 *col, s32 row);
extern void StgGrid_MoveDown(s32 *ids, s32 *col, s32 *row, s32 rows);
extern void StgGrid_MoveUp(s32 *ids, s32 *col, s32 *row, s32 rows);
extern void ChrGrid_Build(s32 *outCount, MChrCell *out, s32 *inCount, MChrCell *in, s32 *customCount,
                          MChrCell *custom);
extern void StgGrid_ApplyUnlocks(s32 *count, s32 *ids);
extern void BgmList_ApplyUnlocks(s32 *count, s32 *ids);
extern s32 Bt4_BgmNormalize(s32 count,s32 *ids,s32 random);
extern s32 Bt4_BgmRandom(s32 count,s32 *ids);
extern s32 ChrTbl_WrapCostume(s32 chara, s32 *costume);

extern void *memcpy(void *, const void *, u32);
extern void ItemPanel_SetChara(s32 side, s32 chara, s32 index, s32 set, s32 saved);
extern void ItemPanel_Show(s32 side);
extern s32 ItemPanel_Input(s32 side, s32 pad);
extern void ItemPanel_Hide(s32 side);
extern void ItemHelp_Open(void);
extern void ItemHelp_Close(void);

/* Neighbours in the overlay: the item panel of a side (menu_g) and the item description window at 0x399240... */
extern void ItemPanel_Init(void *data, s32 side);
extern void ItemPanel_Term(s32 side);
extern void ItemPanel_Draw(s32 side);
extern void ItemPanel_Update(s32 side);
extern void ItemHelp_Init(void *data);
extern void ItemHelp_Term(void);
extern void ItemHelp_Draw(s32 arg);

#ifdef PORT
/* Room for the duel viewer's ordering table in the original menu heap.
   Heap_Free also owns big blocks. Keep the fallback for 32-bit hosts. */
static void *Arena_MenuBuffer(s32 size,s32 alignment,s32 dir,s32 heap){
    extern unsigned Port_GameBigAlloc(int);
    extern int Port_Setting(const char *,int);
    if(Port_Setting("arena_select",0) || ((gProgress->mode==39 || CSPROG->players!=1) && !Port_NetSession())){
        unsigned mem=Port_GameBigAlloc(size);
        if(mem)return (void *)mem;
    }
    return Heap_Alloc(size,alignment,dir,heap);
}
#else
#define Arena_MenuBuffer Heap_Alloc
#endif
/* The six chips of the stage reel show the cursor's row of the stage grid. */
#ifdef PORT
#include "menu/port_mods.h"
/* PC: the costume code of a side that picked a new fighter from the mod grid (square), 0 = it did not. */
static s32 gPortSelSkin[2];

/* The CUSTOM tile (MCHR_ZW): Z Warriors' custom characters in the reel, seven to a row, up and down for more; one with
   forms opens into them (its base first). Warriors that are only another's form are not listed apart. */
#define PORT_ST_ZW 0x40     /* (a side's state: in the custom characters' reel) */
#define PORT_ST_ZWFORM 0x41 /* (in one's forms) */
#include "../../port/include/zw_limits.h"
#define PORT_ZW_MAX PORT_ZW_ROSTER_LIMIT
extern s32 Port_SkinIsWarrior(s32 skin);
extern s32 Port_SkinChara(s32 skin);
extern s32 Port_SkinForms(s32 skin, s32 *out);
#include "port_zw_roots.inc"
extern s32 Port_ZwCustomChip(void *out, s32 max);
extern s32 Port_ModChip(s32 i, void *out, s32 max);
extern s32 Port_ModChipReel(s32 i, void *out, s32 max);
extern s32 Port_SkinCostumes(s32 skin);
static s32 sZwSel[2] = {-1, -1}; /* the warrior chosen in the reel (its capsules and costume next), -1 none */
static s32 sZwFrom[2], sZwClip[2]; /* (the reel's state and clip to go back to)) */
static u16 sZwTileName[2][24];     /* the tile's name lines */
static struct {
    s32 skin[PORT_ZW_MAX];
    s32 form[PORT_ZW_MAX][5];
    s32 forms[PORT_ZW_MAX];
    s32 count;
} sZwRoster[2];
static u8 *sZwChip[PORT_ZW_MAX + 1];  /* chips: each warrior's (by its place), the last the tile's */
static u8 sZwChipTried[PORT_ZW_MAX];
static s32 sZwRow[2], sZwCol[2], sZwPick[2];

static void PortZw_SelFree(void) {
    s32 i;

    for (i = 0; i <= PORT_ZW_MAX; i++) {
        if (sZwChip[i] != NULL) Heap_Free(sZwChip[i]);
        sZwChip[i] = NULL;
    }
    memset(sZwChipTried, 0, sizeof(sZwChipTried));
    sZwRoster[0].count = sZwRoster[1].count = 0;
}

static void PortZw_SelLoad(void) {
    extern int Port_NetZwOwnerRoster(void), PortZw_NetSkinOwned(int skin, int peer);
    s32 listed[PORT_ZW_MAX];

    PortZw_SelFree();
    s32 count = PortZw_ListWarriors(listed, PORT_ZW_MAX);
    const s32 owners = Port_NetZwOwnerRoster();
    for (s32 side = 0; side < 2; side++) {
        sZwRoster[side].count = 0;
        for (s32 i = 0; i < count; i++) {
            const s32 skin = listed[i];
            if (owners && !PortZw_NetSkinOwned(skin, side)) continue;
            s32 at = sZwRoster[side].count++;
            sZwRoster[side].skin[at] = skin;
            sZwRoster[side].form[at][0] = skin;
            sZwRoster[side].forms[at] = 1 + Port_SkinForms(skin, &sZwRoster[side].form[at][1]);
        }
    }
    if (owners && getenv("BT4_RENDER_TEST") && getenv("BT4_NET_TEST_LOOPBACK")) {
        fprintf(stderr, "Z Warriors Quick Match: host roster=%d, guest roster=%d\n",
                sZwRoster[0].count, sZwRoster[1].count);
    }
    {
        u8 *res = Heap_Alloc(0x1600, 0x40, 0, 2);

        if (res != NULL && Port_ZwCustomChip(res, 0x1600) > 0) {
            Res_RelocateOffsets((void *)&res, res, res);
            sZwChip[PORT_ZW_MAX] = res;
        } else if (res != NULL) {
            Heap_Free(res);
        }
    }
}

/* A skin's chip in the reel (NULL: its fighter's). */
static u8 *PortZw_ChipTex(s32 skin) {
    u8 *res;

    if (skin < 0 || skin >= PORT_ZW_MAX) return NULL;
    if (!sZwChipTried[skin]) {
        sZwChipTried[skin] = 1;
        res = Heap_Alloc(0x1600, 0x40, 0, 2);
        if (res != NULL && Port_ModChipReel(Port_SkinMod(skin), res, 0x1600) > 0) {
            Res_RelocateOffsets((void *)&res, res, res);
            sZwChip[skin] = res;
        } else if (res != NULL) {
            Heap_Free(res);
        }
    }
    return sZwChip[skin] != NULL ? ((MTexRes *)sZwChip[skin])->tex : NULL;
}

/* The reel's seven chips: a row of the custom characters (forms 0), or the forms of the one under the cursor (1). */
static void PortZw_SetChips(s32 side, s32 forms) {
    s32 slot[7] = { 8, 11, 12, 13, 14, 15, 16 };
    s32 i, at = sZwRow[side] * 7 + sZwCol[side];

    for (i = 0; i < 7; i++) {
        s32 skin = -1, id = MCHR_EMPTY;
        MTexRes *res;
        u8 *t;

        if (forms) {
            if (at < sZwRoster[side].count && i < sZwRoster[side].forms[at]) {
                skin = sZwRoster[side].form[at][i];
            }
        } else if (sZwRow[side] * 7 + i < sZwRoster[side].count) {
            skin = sZwRoster[side].skin[sZwRow[side] * 7 + i];
        }
        if (skin >= 0) {
            id = Port_SkinChara(skin);
            id = id >= 0 && id < 250 && (id < MCHR_RANDOM || id > MCHR_EMPTY) ? id : 0;
        }
        gCharSel->side[side]->prevChip[i] = gCharSel->side[side]->chip[i];
        gCharSel->side[side]->chip[i] = id;
        res = (MTexRes *)MPACK_AT(gCharSel->chipPack, id + 1);
        t = skin >= 0 ? PortZw_ChipTex(skin) : NULL;
        gCharSel->sideTex[side][18 + i] = gCharSel->sideTex[side][slot[i]];
        if (skin >= 0 && t == NULL) {
            res = (MTexRes *)MPACK_AT(gCharSel->chipPack, MCHR_CUSTOM + 1);
        }
        gCharSel->sideTex[side][slot[i]] = t != NULL ? t : res->tex;
    }
}

/* The cursor's warrior (or form) on the portrait and the names. */
static void PortZw_Hover(s32 side, s32 forms) {
    s32 at = sZwRow[side] * 7 + sZwCol[side];
    s32 skin;

    if (at >= sZwRoster[side].count) {
        return;
    }
    skin = forms ? sZwRoster[side].form[at][sZwPick[side] < sZwRoster[side].forms[at] ? sZwPick[side] : 0]
                 : sZwRoster[side].skin[at];
    gPortSelSkin[side] = PORT_SKIN_CODE(skin, 0);
    gCharSel->side[side]->chara = gCharSel->side[side]->chip[forms ? sZwPick[side] : sZwCol[side]];
    CharSel_RequestFace(side);
}

/* Whether a side's grid cursor is on the CUSTOM tile. */
static s32 PortZw_OnTile(s32 side) {
    CharSelSide *sd = gCharSel->side[side];

    return gCharSel->cells[side] != NULL && gCharSel->cells[side][sd->col + sd->row * 7].id == MCHR_ZW;
}

/* The tile's name lines (as the name boxes take them). */
static u16 *PortZw_TileName(s32 side, s32 which) {
    static char *say[2] = {"Custom Characters", "Z Warriors"};
    u16 *dst = sZwTileName[which & 1];
    char *src = say[which & 1];
    s32 n = 0;

    if (gCharSel->nameText != NULL && *(u16 *)MPACK_AT(gCharSel->nameText, 1) == 0xFEFF) {
        dst[n++] = 0xFEFF;
    }
    for (; *src != 0 && n < 23; src++) {
        dst[n++] = (u8)*src;
    }
    dst[n] = 0;
    (void)side;
    return sZwTileName[which & 1];
}

/* The number of custom characters in a row of the reel. */
static s32 PortZw_RowLen(s32 side, s32 row) {
    s32 n = sZwRoster[side].count - row * 7;

    return n < 0 ? 0 : n > 7 ? 7 : n;
}
#endif

void CharSel_SetStageChips(void) {
    s32 slot[6] = { 8, 11, 12, 13, 14, 15 };
    s32 i;

    for (i = 0; i < 6; i++) {
        s32 id = gCharSel->stageIds[i + gCharSel->stage->row * 6];
        MTexRes *res;

        gCharSel->stage->chip[1][i] = gCharSel->stage->chip[0][i];
        gCharSel->stage->chip[0][i] = id;
#ifdef PORT
        /* PC build: the icon pack holds one icon per stage plus the locked and empty ones (37, 38). A map added
           from outside the disc (id >= 0x24) borrows an icon; the markers keep theirs even though they moved up. */
        {
            s32 icon;
            if (id == STGGRID_ID_LOCKED) {
                icon = 37;
            } else if (id == STGGRID_ID_EMPTY) {
                icon = 38;
            } else if (id >= 0x63) {
                icon = 1;
            } else {
                icon = id + 1;
            }
            res = (MTexRes *)MPACK_AT(gCharSel->stagePack, icon);
        }
#else
        res = (MTexRes *)MPACK_AT(gCharSel->stagePack, id + 1);
#endif
        gCharSel->tex[41 + i] = gCharSel->tex[slot[i]];
        gCharSel->tex[slot[i]] = res->tex;
#ifdef PORT
        {u32 art=Port_StageArt(id,0);if(art)gCharSel->tex[slot[i]]=(void*)art;}
#endif
    }
}

/* The seven chips of a side's reel show the cursor's row of the character grid. */
void CharSel_SetRowChips(s32 side) {
    s32 slot[7] = { 8, 11, 12, 13, 14, 15, 16 };
    s32 i;

    for (i = 0; i < 7; i++) {
        s32 id = gCharSel->cells[side][i + gCharSel->side[side]->row * 7].id;
        MTexRes *res;
#ifdef PORT
        s32 zw = id == MCHR_ZW;

        if (zw) { /* (the CUSTOM tile: its own chip; the game sees the custom marker's portrait and name) */
            id = MCHR_CUSTOM;
        }
#endif

        gCharSel->side[side]->prevChip[i] = gCharSel->side[side]->chip[i];
        gCharSel->side[side]->chip[i] = id;
        res = (MTexRes *)MPACK_AT(gCharSel->chipPack, id + 1);
        gCharSel->sideTex[side][18 + i] = gCharSel->sideTex[side][slot[i]];
        gCharSel->sideTex[side][slot[i]] = res->tex;
#ifdef PORT
        if (zw && sZwChip[PORT_ZW_MAX] != NULL) {
            gCharSel->sideTex[side][slot[i]] = ((MTexRes *)sZwChip[PORT_ZW_MAX])->tex;
        }
#endif
    }
}

/* The seven chips of a side's reel show the forms of the grid cell under the cursor. */
void CharSel_SetCellFormChips(s32 side) {
    s32 slot[7] = { 8, 11, 12, 13, 14, 15, 16 };
    s32 i;

    for (i = 0; i < 7; i++) {
        s32 id;
        MTexRes *res;

        if (i < gCharSel->cells[side][gCharSel->side[side]->col + gCharSel->side[side]->row * 7].formCount) {
            id = gCharSel->cells[side][gCharSel->side[side]->col + gCharSel->side[side]->row * 7].form[i];
        } else {
            id = MCHR_EMPTY;
        }
        gCharSel->side[side]->prevChip[i] = gCharSel->side[side]->chip[i];
        gCharSel->side[side]->chip[i] = id;
        res = (MTexRes *)MPACK_AT(gCharSel->chipPack, id + 1);
        gCharSel->sideTex[side][18 + i] = gCharSel->sideTex[side][slot[i]];
        gCharSel->sideTex[side][slot[i]] = res->tex;
    }
}

/* The seven chips of a side's reel show a row of the custom-character list. */
void CharSel_SetCustomChips(s32 side) {
    s32 slot[7] = { 8, 11, 12, 13, 14, 15, 16 };
    s32 i;

    for (i = 0; i < 7; i++) {
        s32 id = gCharSel->custom[side][i + gCharSel->side[side]->customRow * 7].id;
        MTexRes *res;

        gCharSel->side[side]->prevChip[i] = gCharSel->side[side]->chip[i];
        gCharSel->side[side]->chip[i] = id;
        res = (MTexRes *)MPACK_AT(gCharSel->chipPack, id + 1);
        gCharSel->sideTex[side][18 + i] = gCharSel->sideTex[side][slot[i]];
        gCharSel->sideTex[side][slot[i]] = res->tex;
    }
}

/* The seven chips of a side's reel show the forms of the custom cell under the cursor. */
void CharSel_SetFormChips(s32 side) {
    s32 slot[7] = { 8, 11, 12, 13, 14, 15, 16 };
    s32 i;

    for (i = 0; i < 7; i++) {
        s32 id;
        MTexRes *res;

        if (i < gCharSel->custom[side][gCharSel->side[side]->customCol + gCharSel->side[side]->customRow * 7].formCount) {
            id = gCharSel->custom[side][gCharSel->side[side]->customCol + gCharSel->side[side]->customRow * 7].form[i];
        } else {
            id = MCHR_EMPTY;
        }
        gCharSel->side[side]->prevChip[i] = gCharSel->side[side]->chip[i];
        gCharSel->side[side]->chip[i] = id;
        res = (MTexRes *)MPACK_AT(gCharSel->chipPack, id + 1);
        gCharSel->sideTex[side][18 + i] = gCharSel->sideTex[side][slot[i]];
        gCharSel->sideTex[side][slot[i]] = res->tex;
    }
}

/* One step of the background loader of the two portraits. */
void CharSel_UpdateFaceLoad(void) {
    MTexRes *res;

    switch (gCharSel->faceState) {
    case CHARSEL_LOAD_ABORT:
        if (gCharSel->side[gCharSel->faceSide ^ 1]->flags & CHARSEL_SIDE_FACE_CHANGE) {
            gCharSel->faceSide ^= 1;
        }
        gCharSel->faceState = CHARSEL_LOAD_RESTART;
        break;
    case CHARSEL_LOAD_RESTART:
        if (gCharSel->side[gCharSel->faceSide]->flags & CHARSEL_SIDE_FACE_CHANGE) {
            gCharSel->side[gCharSel->faceSide]->flags ^= CHARSEL_SIDE_FACE_CHANGE;
        }
        gCharSel->faceState = CHARSEL_LOAD_REQUEST;
        break;
    case CHARSEL_LOAD_REQUEST:
        File_CancelRequests();
#ifdef PORT
        File_Request(gCharSel->side[gCharSel->faceSide]->state == CHARSEL_ST_GRID && PortZw_OnTile(gCharSel->faceSide) && sZwRoster[gCharSel->faceSide].count > 0
                         ? Port_SkinFile(Port_SkinChara(sZwRoster[gCharSel->faceSide].skin[0]), PORT_SKIN_CODE(sZwRoster[gCharSel->faceSide].skin[0], 0), 10, 0)
                         : Port_SkinFile(gCharSel->side[gCharSel->faceSide]->chara, gPortSelSkin[gCharSel->faceSide], 10, 0),
#else
        File_Request(gCharSel->side[gCharSel->faceSide]->chara + CHARSEL_FACE_FILE,
#endif
                     gCharSel->faceFile[gCharSel->faceSide], 0x16800);
        gCharSel->faceState = CHARSEL_LOAD_READ;
        break;
    case CHARSEL_LOAD_READ:
        if (File_UpdateRequests()) {
            gCharSel->faceState = CHARSEL_LOAD_UNPACK;
        }
        break;
    case CHARSEL_LOAD_UNPACK:
        Sprite_Unpack(gCharSel->faceFile[gCharSel->faceSide], gCharSel->faceRes[gCharSel->faceSide], NULL);
        res = gCharSel->faceRes[gCharSel->faceSide];
        Res_RelocateOffsets(&res, res, res);
        if (gCharSel->faceSide == 0) {
            gCharSel->tex[23] = MTEX(res, 0);
        } else {
            gCharSel->tex[22] = MTEX(res, 0);
        }
        gCharSel->side[gCharSel->faceSide]->flags |= CHARSEL_SIDE_FACE_READY;
        if (gCharSel->side[gCharSel->faceSide ^ 1]->flags & CHARSEL_SIDE_FACE_CHANGE) {
            gCharSel->faceSide ^= 1;
            gCharSel->faceState = CHARSEL_LOAD_RESTART;
        } else {
            gCharSel->faceState = CHARSEL_LOAD_IDLE;
        }
        break;
    case CHARSEL_LOAD_IDLE:
        if (gCharSel->stageState != CHARSEL_LOAD_IDLE) {
            break;
        }
        if (gCharSel->side[0]->flags & CHARSEL_SIDE_FACE_CHANGE) {
            gCharSel->tex[23] = NULL;
            gCharSel->faceSide = 0;
            gCharSel->faceState = CHARSEL_LOAD_RESTART;
        } else if (gCharSel->side[1]->flags & CHARSEL_SIDE_FACE_CHANGE) {
            gCharSel->tex[22] = NULL;
            gCharSel->faceSide = 1;
            gCharSel->faceState = CHARSEL_LOAD_RESTART;
        }
        break;
    }
}

/* A side's character changed: hide its portrait, or abort its load in progress, and ask for the new one. */
void CharSel_RequestFace(s32 side) {
    if (gCharSel->side[side]->flags & CHARSEL_SIDE_FACE_READY) {
        gCharSel->side[side]->flags ^= CHARSEL_SIDE_FACE_READY;
    } else if (gCharSel->faceSide == side) {
        gCharSel->faceState = CHARSEL_LOAD_ABORT;
    }
    gCharSel->side[side]->flags |= CHARSEL_SIDE_FACE_CHANGE;
}

/* One step of the background loader of the stage picture. */
void CharSel_UpdateStageLoad(void) {
    MTexRes *res;

    switch (gCharSel->stageState) {
    case CHARSEL_LOAD_ABORT:
        gCharSel->stageState = CHARSEL_LOAD_RESTART;
        break;
    case CHARSEL_LOAD_RESTART:
        if (gCharSel->flags & CHARSEL_STAGE_CHANGE) {
            gCharSel->flags ^= CHARSEL_STAGE_CHANGE;
        }
        gCharSel->stageState = CHARSEL_LOAD_REQUEST;
        break;
    case CHARSEL_LOAD_REQUEST:
        File_CancelRequests();
        File_Request(CHARSEL_STAGE_FILE_ID(gCharSel->stage->stage), gCharSel->stageFile, 0x3B800);
        gCharSel->stageState = CHARSEL_LOAD_READ;
        break;
    case CHARSEL_LOAD_READ:
        if (File_UpdateRequests()) {
            gCharSel->stageState = CHARSEL_LOAD_UNPACK;
        }
        break;
    case CHARSEL_LOAD_UNPACK:
#ifdef PORT
        if(getenv("BT4_RENDER_TEST")&&getenv("BT4_MAP_BROWSE_TEST"))fprintf(stderr,"map browse decode: stage=%d raw=%u packed=%u\n",gCharSel->stage->stage,((u32*)gCharSel->stageFile)[0],((u32*)gCharSel->stageFile)[1]);
#endif
        Sprite_Unpack(gCharSel->stageFile, gCharSel->stageRes[gCharSel->stageBuf], NULL);
        res = gCharSel->stageRes[gCharSel->stageBuf];
        Res_RelocateOffsets(&res, res, res);
        gCharSel->bg[0] = res;
#ifdef PORT
        {u32 art=Port_StageArt(gCharSel->stage->stage,1);sPortStagePictures[gCharSel->stageBuf]=art?(void*)art:(void*)res;gCharSel->bg[0]=sPortStagePictures[gCharSel->stageBuf];}
#endif
        gCharSel->stageBuf ^= 1;
        gCharSel->flags |= CHARSEL_STAGE_READY;
        gCharSel->stageState = CHARSEL_LOAD_IDLE;
        break;
    case CHARSEL_LOAD_IDLE:
        if (gCharSel->faceState != CHARSEL_LOAD_IDLE) {
            break;
        }
        if (gCharSel->flags & CHARSEL_STAGE_CHANGE) {
            gCharSel->stageState = CHARSEL_LOAD_RESTART;
        }
        break;
    }
}

/* The stage under the cursor changed: start the cross fade, or abort a load in progress, and ask for the new picture. */
void CharSel_RequestStage(void) {
#ifdef PORT
    /* The modern preview owns the file queue. Never cancel a 3D read
       to decode a hidden thumbnail during rapid vertical navigation. */
    extern int gArenaViewer;
    if(gArenaViewer)return;
#endif
#ifdef PORT
    if(getenv("BT4_RENDER_TEST")&&getenv("BT4_MAP_BROWSE_TEST"))fprintf(stderr,"map browse request: stage=%d row=%d col=%d\n",gCharSel->stage->stage,gCharSel->stage->row,gCharSel->stage->col);
#endif
    if (gCharSel->flags & CHARSEL_STAGE_READY) {
        gCharSel->flags ^= CHARSEL_STAGE_READY;
    } else {
        gCharSel->stageState = CHARSEL_LOAD_ABORT;
    }
    gCharSel->flags |= CHARSEL_STAGE_CHANGE;
    gCharSel->bg[0] = gCharSel->stageRes[gCharSel->stageBuf];
    gCharSel->bg[1] = gCharSel->stageRes[gCharSel->stageBuf ^ 1];
#ifdef PORT
    if(sPortStagePictures[gCharSel->stageBuf^1])gCharSel->bg[1]=sPortStagePictures[gCharSel->stageBuf^1];
#endif
}

/* Sends the clip of one chip or plate of a movie to a label; `kind` says which clip and from which cursor. */
void CharSel_ClipGoto(s32 flash, s32 side, s32 kind, char *label) {
    MFlashRef ref;
    char name[64];
    MFlash *f = &gCharSel->flash[flash];

    switch (kind) {
    case CHARSEL_CLIP_CHIP:
        sprintf(name, "mc_chara_chip_%03d", gCharSel->side[side]->col);
        break;
    case CHARSEL_CLIP_FORM_CHIP:
        sprintf(name, "mc_chara_chip_%03d", gCharSel->side[side]->form);
        break;
    case CHARSEL_CLIP_CUSTOM_PLATE:
        sprintf(name, "mc_custom_plate_%d", gCharSel->side[side]->customPlate + 1);
        break;
    case CHARSEL_CLIP_COLOR_PLATE:
        sprintf(name, "mc_color_plate_%d", gCharSel->side[side]->colorPlate<0 ? 1 : gCharSel->side[side]->colorPlate + 1);
        break;
    case CHARSEL_CLIP_CUSTOM_CHIP:
        sprintf(name, "mc_chara_chip_%03d", gCharSel->side[side]->customCol);
        break;
    case CHARSEL_CLIP_STAGE_CHIP:
        if (gCharSel->stage->col == 6) {
            sprintf(name, "mc_bgm_now");
        } else {
            sprintf(name, "mc_map_chip_%02d", gCharSel->stage->col);
        }
        break;
    case 3:
    case 7:
    case 9:
        return;
    case 4:
    default:
        break;
    }
    Flash_FindLabel(f, NULL, name, &ref);
    Flash_ClipGotoLabel(f, &ref, label);
}

/* First word of section n of a pack. */
#define MPACK_WORD(pack, n) (((s32 *)(pack))[((u32 *)(pack))[n] >> 2])

#define CS_RES(pack, n) \
    res = (MTexRes *)MPACK_AT(pack, n); \
    Res_RelocateOffsets(&res, res, res)

/* Builds the screen: unpacks its section, binds the textures of the five movies, builds each side's character
   grid, the stage grid and the music list from the save's unlock bits, restores the last choice from gProgress,
   loads both portraits and the stage picture, starts the music. */
void CharSel_Init(s32 section) {
    MTexRes *res = NULL;
    s32 i;
    s32 cols;
    s32 stageCols;
    s32 stageRows;
    void *data;

#ifdef PORT
    {
        extern int Port_NetPrepareWarriors(void);
        extern void Port_ModPreview(int mod);
        Port_ModPreview(-1);
        if (gProgress->mode != 0x2D && Port_NetSession() && !Port_NetPrepareWarriors()) return;
    }
#endif
#ifdef PORT
    if ((gProgress->mode == 0x2D ? gMenuArc6 : gMenuArc5) == NULL) {
        fprintf(stderr, "Character selector: missing menu archive (mode=%d section=%d).\n",
                (int)gProgress->mode, (int)section);
        return;
    }
#endif
    memset(outfitDamage,0,sizeof outfitDamage);
    gCharSel = Heap_Alloc(sizeof(CharSel), 0x20, 0, 2);
#ifdef PORT
    if (gCharSel == NULL) {
        fprintf(stderr, "Character selector: not enough menu heap (mode=%d).\n", (int)gProgress->mode);
        return;
    }
#endif
    memset(gCharSel, 0, sizeof(CharSel));
    if (gProgress->mode == 0x2D) {
        gCharSel->pack = (u32 *)MPACK_AT(gMenuArc6, section);
        gCharSel->res = Sprite_Unpack(gCharSel->pack, NULL, NULL);
    } else {
        gCharSel->pack = (u32 *)MPACK_AT(gMenuArc5, section);
        gCharSel->res = Sprite_Unpack(gCharSel->pack, NULL, NULL);
    }
#ifdef PORT
    if (gCharSel->res == NULL) {
        fprintf(stderr, "Character selector: could not unpack section %d (mode=%d).\n",
                (int)section, (int)gProgress->mode);
        Heap_Free(gCharSel);
        gCharSel = NULL;
        return;
    }
#endif
    if (gProgress->mode == 0x2D) {
        CSPROG->players = 0;
    }
#ifdef PORT
    {   /* BT4_TEST_SPLIT=1 (testing, with BT3_MENU_MODE=39): the select opens with two people choosing, without the menus to it */
        extern char *getenv(const char *name);

        if (getenv("BT4_TEST_SPLIT") != NULL) {
            CSPROG->players = 1;
        }
    }
    if (getenv("BT4_RENDER_TEST") && getenv("BT4_RANKED_PICKS_TEST")) CSPROG->players = 1;
#endif

    CS_RES(gCharSel->res, 47);
    gCharSel->tex[0] = MTEX(res, 0);
    CS_RES(gCharSel->res, 1);
    gCharSel->tex[17] = MTEX(res, 0);
    gCharSel->tex[16] = MTEX(res, 1);
    CS_RES(gCharSel->res, 2);
    gCharSel->tex[18] = MTEX(res, 1);
    CS_RES(gCharSel->res, 3);
    gCharSel->tex[20] = MTEX(res, 0);
    CS_RES(gCharSel->res, 4);
    gCharSel->tex[19] = MTEX(res, 0);
    CS_RES(gCharSel->res, 5);
    gCharSel->tex[9] = MTEX(res, 0);
    gCharSel->tex[40] = MTEX(res, 1);
    if (CSPROG->players == 1) {
        CS_RES(gCharSel->res, 50);
        gCharSel->tex[10] = MTEX(res, 0);
    }
    CS_RES(gCharSel->res, 6);
    gCharSel->tex[39] = MTEX(res, 0);
    CS_RES(gCharSel->res, 7);
    gCharSel->tex[38] = MTEX(res, 0);
    CS_RES(gCharSel->res, 8);
    gCharSel->tex[2] = MTEX(res, 1);
    gCharSel->tex[4] = MTEX(res, 2);
    gCharSel->tex[5] = MTEX(res, 4);
    gCharSel->tex[6] = MTEX(res, 3);
    CS_RES(gCharSel->res, 9);
    gCharSel->tex[3] = MTEX(res, 1);
    gCharSel->tex[1] = MTEX(res, 0);
    CS_RES(gCharSel->res, 10);
    gCharSel->tex[21] = MTEX(res, 0);
    CS_RES(gCharSel->res, 11);
    gCharSel->tex[24] = MTEX(res, 0);
    gCharSel->tex[26] = MTEX(res, 1);
    gCharSel->tex[25] = MTEX(res, 2);
    gCharSel->tex[27] = MTEX(res, 3);
    CS_RES(gCharSel->res, 12);
    gCharSel->tex[47] = MTEX(res, 0);
    gCharSel->tex[48] = MTEX(res, 1);
#ifdef PORT
    {
        /* PC build: the name sheets of this screen (stage names: image 39; song names: image 19, and image 20 for
           the open music list), for the letters the port draws the names of added stages and songs with
           (port/src/gs/namefont.c). Addresses as numbers; the port only reads them. */
        extern void Port_NameFontSheets(int stage, int song, int songLit);
        Port_NameFontSheets((int)(u32)gCharSel->tex[39], (int)(u32)gCharSel->tex[19], (int)(u32)gCharSel->tex[20]);
    }
#endif
    Flash_Create(&gCharSel->flash[0], MPACK_AT(gCharSel->res, 15), gCharSel->tex);
    Flash_Play(&gCharSel->flash[0], 1);

    CS_RES(gCharSel->res, 17);
    gCharSel->sideTex[0][0] = MTEX(res, 0);
    gCharSel->sideTex[0][2] = MTEX(res, 1);
    CS_RES(gCharSel->res, 18);
    gCharSel->sideTex[1][0] = MTEX(res, 0);
    gCharSel->sideTex[1][2] = MTEX(res, 1);
    CS_RES(gCharSel->res, 19);
    gCharSel->sideTex[0][1] = MTEX(res, 1);
    gCharSel->sideTex[0][4] = MTEX(res, 2);
    gCharSel->sideTex[0][5] = MTEX(res, 4);
    gCharSel->sideTex[0][6] = MTEX(res, 3);
    CS_RES(gCharSel->res, 20);
    gCharSel->sideTex[1][1] = MTEX(res, 1);
    gCharSel->sideTex[1][4] = MTEX(res, 2);
    gCharSel->sideTex[1][5] = MTEX(res, 4);
    gCharSel->sideTex[1][6] = MTEX(res, 3);
    CS_RES(gCharSel->res, 21);
    gCharSel->sideTex[0][7] = MTEX(res, 0);
    gCharSel->sideTex[1][7] = MTEX(res, 0);
    gCharSel->tex[7] = MTEX(res, 0);
    CS_RES(gCharSel->res, 22);
    gCharSel->sideTex[0][3] = MTEX(res, 0);
    gCharSel->sideTex[1][3] = MTEX(res, 0);
    CS_RES(gCharSel->res, 23);
    gCharSel->sideTex[0][10] = MTEX(res, 0);
    gCharSel->sideTex[0][17] = MTEX(res, 1);
    gCharSel->sideTex[1][10] = MTEX(res, 0);
    gCharSel->sideTex[1][17] = MTEX(res, 1);
    gCharSel->plateTex[0][4] = MTEX(res, 1);
    gCharSel->plateTex[1][4] = MTEX(res, 1);
    Flash_Create(&gCharSel->flash[1], MPACK_AT(gCharSel->res, 24), gCharSel->sideTex[0]);
    Flash_Play(&gCharSel->flash[1], 1);
    Flash_Create(&gCharSel->flash[2], MPACK_AT(gCharSel->res, 25), gCharSel->sideTex[1]);
    Flash_Play(&gCharSel->flash[2], 1);

    CS_RES(gCharSel->res, 48);
    gCharSel->plateTex[0][9] = MTEX(res, 0);
    gCharSel->plateTex[0][0] = MTEX(res, 1);
    CS_RES(gCharSel->res, 49);
    gCharSel->plateTex[1][9] = MTEX(res, 0);
    gCharSel->plateTex[1][0] = MTEX(res, 1);
    CS_RES(gCharSel->res, 26);
    gCharSel->plateTex[0][7] = MTEX(res, 0);
    gCharSel->plateTex[0][3] = MTEX(res, 1);
    CS_RES(gCharSel->res, 27);
    gCharSel->plateTex[1][7] = MTEX(res, 0);
    gCharSel->plateTex[1][3] = MTEX(res, 1);
    CS_RES(gCharSel->res, 28);
    gCharSel->plateTex[0][2] = MTEX(res, 0);
    gCharSel->plateTex[0][5] = MTEX(res, 1);
    gCharSel->plateTex[1][2] = MTEX(res, 0);
    gCharSel->plateTex[1][5] = MTEX(res, 1);
    CS_RES(gCharSel->res, 29);
    gCharSel->plateTex[0][6] = MTEX(res, 0);
    gCharSel->plateTex[0][8] = MTEX(res, 1);
    gCharSel->plateTex[1][6] = MTEX(res, 0);
    gCharSel->plateTex[1][8] = MTEX(res, 1);
    CS_RES(gCharSel->res, 30);
    gCharSel->plateTex[0][10] = MTEX(res, 0);
    gCharSel->plateTex[0][1] = MTEX(res, 1);
    CS_RES(gCharSel->res, 31);
    gCharSel->plateTex[1][10] = MTEX(res, 0);
    gCharSel->plateTex[1][1] = MTEX(res, 1);
    Flash_Create(&gCharSel->flash[3], MPACK_AT(gCharSel->res, 32), gCharSel->plateTex[0]);
    Flash_Play(&gCharSel->flash[3], 1);
    Flash_Create(&gCharSel->flash[4], MPACK_AT(gCharSel->res, 33), gCharSel->plateTex[1]);
    Flash_Play(&gCharSel->flash[4], 1);

    data = MPACK_AT(gCharSel->res, 53);
    ItemPanel_Init(data, 0);
    ItemPanel_Init(data, 1);
    ItemHelp_Init(MPACK_AT(gCharSel->res, 51));
    CS_RES(gCharSel->res, 55);
    IconWin_Init(MPACK_AT(gCharSel->res, 54), res);
    gCharSel->unk3A48 = MPACK_AT(gCommonRes->data[2], 2);

    gCharSel->nameText = MPACK_AT(gCharSel->res, 43);
    gCharSel->formText = MPACK_AT(gCharSel->res, 44);
#ifdef BT4_TAG_TEAM_EXPANDED
    { extern void Port_CacheFighterNames(void *,void *);
      Port_CacheFighterNames(gCharSel->nameText,gCharSel->formText); }
#endif
    gCharSel->chipPack = (u32 *)MPACK_AT(gCharSel->res, 45);
    for (i = 0; i < 250; i++) {
        CS_RES(gCharSel->chipPack, i + 1);
    }
    gCharSel->stagePack = (u32 *)MPACK_AT(gCharSel->res, 46);
    for (i = 0; i < 99; i++) {
        CS_RES(gCharSel->stagePack, i + 1);
    }

    gCharSel->stageIds = (s32 *)(MPACK_AT(gCharSel->res, 39) + 0x10);
    gCharSel->stageCount = MPACK_WORD(gCharSel->res, 39);
    StgGrid_ApplyUnlocks(&gCharSel->stageCount, gCharSel->stageIds);
#ifdef PORT
    {
        /* PC build: append stage ids for maps added from outside the disc (BT3_EXTRA_STAGES) and, optionally, swap
           the id in a slot (BT3_STAGE_REPLACE). Their model/sound/picture come from BT3_FILE_ALIAS. The ids are
           parsed in the port layer (headless.c) and read here as globals: a getenv result must not be dereferenced
           in game code (its host pointer would be truncated to the game's 32-bit ones). The list is copied to a
           buffer of ours and padded with "empty" cells to fill the last row, because the grid is a reel of rows and
           it always reads whole rows. This runs AFTER the game has applied the save's unlocks to its own list
           (just above): the added ids are appended to the result and are never looked up in the save, so the
           save file is not touched and stays valid for a copy of the game without these stages. In an online
           session nothing is added: both players must have the same list. */
        extern int gPortStageReplaceCount, gPortReplaceOld[16], gPortReplaceNew[16];
        /* Room for the disc's 36 and all 26 added ones, and the padding of the last row: 62 are 11 rows of 6, 66
           cells. (It was 64 cells with the adding stopped at 60, the last whole row that fits: with every disc
           stage unlocked only 24 of 26 added stages were listed. Reported by a player.) */
        static s32 sAllIds[132];
        extern int Port_NetSession(void),Port_TagNetwork(void); /* online lists contain only shared built-in stages */
        s32 extra = Port_NetSession()||Port_TagNetwork() ? 0 : gPortExtraStageCount;
        s32 swaps = Port_NetSession() ? 0 : gPortStageReplaceCount;
        s32 n = gCharSel->stageCount, i, rows, r;
        if (n > 99) {
            n = 99;
        }
        for (i = 0; i < n; i++) {
            sAllIds[i] = gCharSel->stageIds[i];
        }
        for (i = 0; i < extra && n < 125; i++) {
            sAllIds[n++] = (s32)gPortExtraStages[i];
        }
        for (r = 0; r < swaps; r++) {
            int k;
            for (k = 0; k < n; k++) {
                if (sAllIds[k] == gPortReplaceOld[r]) {
                    sAllIds[k] = (s32)gPortReplaceNew[r];
                    break;
                }
            }
        }
        sPortStagesAdded = extra > 0 || swaps > 0;
        if (sPortStagesAdded) {
            rows = (n + STGGRID_COLS - 1) / STGGRID_COLS;
            for (i = n; i < rows * STGGRID_COLS && i < 132; i++) {
                sAllIds[i] = STGGRID_ID_EMPTY;
            }
            gCharSel->stageIds = sAllIds;
            gCharSel->stageCount = n;
        }
    }
#endif
#ifdef PORT /* PC build: list the stage ids the game loaded, to see what a data pack carries (stages report) */
    if (getenv("BT3_STAGES_DEBUG") != NULL) {
        s32 dbg;
        fprintf(stderr, "stages: count %d, ids:", (int)gCharSel->stageCount);
        for (dbg = 0; dbg < gCharSel->stageCount; dbg++) {
            fprintf(stderr, " %02x", (int)(u32)gCharSel->stageIds[dbg]);
        }
        fprintf(stderr, "\n");
    }
#endif
    gCharSel->stageRows = 11;
#ifdef PORT
    if (sPortStagesAdded) { /* (with nothing added the grid is the game's own, 6 rows) */
        gCharSel->stageRows = (gCharSel->stageCount + STGGRID_COLS - 1) / STGGRID_COLS;
    }
#endif
    gCharSel->bgmIds = (s32 *)(MPACK_AT(gCharSel->res, 56) + 0x10);
    gCharSel->bgmCount = MPACK_WORD(gCharSel->res, 56);
    BgmList_ApplyUnlocks(&gCharSel->bgmCount, gCharSel->bgmIds);
#ifdef PORT /* PC build: list the music ids the game loaded, to see the list a data pack carries (music report) */
    if (getenv("BT3_BGM_DEBUG") != NULL) {
        s32 dbg;
        fprintf(stderr, "bgm raw: count %d, ids:", (int)gCharSel->bgmCount);
        for (dbg = 0; dbg < gCharSel->bgmCount; dbg++) {
            fprintf(stderr, " %02x", (int)(u32)gCharSel->bgmIds[dbg]);
        }
        fprintf(stderr, "\n");
    }
#endif
    gCharSel->bgmCount -= 4;
    gCharSel->bgmCount = Bt4_BgmNormalize(gCharSel->bgmCount,gCharSel->bgmIds,1);
#ifdef PORT
    {
        /* PC build: append the tracks added from outside the disc (BT3_SONG manifest), keeping the game's
           "random" entry last. Their offsets point past the disc's own entries; their files come from the
           file layer. This runs after the game has applied the save's unlocks to its own list, and the added
           entries are not looked up in the save: nothing is written to it. In an online session nothing is
           added: both players must have the same list. */
        extern int Port_NetSession(void); /* port/src/gs/net.c */
        s32 added;
        PortSongs_Refresh(); /* songs converted from MP3 since the start join the list here (port/src/plat_songs.c) */
        added = Port_NetSession() ? 0 : gPortSongCount;
        sPortSongsAdded = 0;
        if (added > 0) {
            static s32 sBgmIds[PORT_SONG_FIRST_OFFSET + PORT_SONG_MAX + 1];
            s32 n = gCharSel->bgmCount, k, last = gCharSel->bgmIds[n - 1];
            if (n > PORT_SONG_FIRST_OFFSET) {
                n = PORT_SONG_FIRST_OFFSET;
            }
            if (added > PORT_SONG_MAX) {
                added = PORT_SONG_MAX;
            }
            for (k = 0; k < n - 1; k++) {
                sBgmIds[k] = gCharSel->bgmIds[k];
            }
            for (k = 0; k < added; k++) {
                sBgmIds[n - 1 + k] = gPortSongOffsets[k];
            }
            n = n - 1 + added + 1; /* the disc's songs + the added ones + the "random" entry */
            sBgmIds[n - 1] = last;          /* the "random" entry stays last */
            gCharSel->bgmIds = sBgmIds;
            gCharSel->bgmCount = n;
            sPortSongsAdded = 1;
        }
    }
#endif
#ifdef PORT
    if (getenv("BT3_BGM_DEBUG") != NULL) {
        s32 dbg;
        fprintf(stderr, "bgm final(+added): count %d, ids:", (int)gCharSel->bgmCount);
        for (dbg = 0; dbg < gCharSel->bgmCount; dbg++) {
            fprintf(stderr, " %02x", (int)(u32)gCharSel->bgmIds[dbg]);
        }
        fprintf(stderr, "\n");
        fprintf(stderr,"bgm filemap:");
        for(dbg=0;dbg<gCharSel->bgmCount;++dbg)fprintf(stderr," %x",CHARSEL_BGM_FILE(gCharSel->bgmIds[dbg]));
        fprintf(stderr,"\n");
    }
#endif

    gCharSel->cells[0] = (MChrCell *)(MPACK_AT(gCharSel->res, 42) + 0x10);
    gCharSel->masterCount[0] = MPACK_WORD(gCharSel->res, 42);
    gCharSel->cells[1] = gCharSel->cells[0];
    gCharSel->masterCount[1] = gCharSel->masterCount[0];
    for (i = 0, cols = MCHR_COLS; i < CHARSEL_SIDES; i++) {
        ChrGrid_Build(&gCharSel->cellCount[i], gCharSel->grid[i], &gCharSel->masterCount[i], gCharSel->cells[i],
                      &gCharSel->customCount[i], gCharSel->custom[i]);
        gCharSel->masterCount[i] = gCharSel->cellCount[i];
        gCharSel->cells[i] = gCharSel->grid[i];
#ifdef PORT
        extern s32 Port_TagNetwork(void), PortZw_NetActive(void);
        extern int Port_RankedActive(void), Port_NetTournamentMatch(void), Port_NetTournamentResult(void);
        const s32 customRoster = !Port_TagNetwork() && (gProgress->mode == 0x2D || !Port_NetSession() ||
            (!Port_RankedActive() && !Port_NetTournamentMatch() && !Port_NetTournamentResult() && PortZw_NetActive()));
        if (i == 0 && customRoster) {
            PortZw_SelLoad();
        }
        gPortSelSkin[i] = 0;
        sZwSel[i] = -1;
        if (customRoster && sZwRoster[i].count > 0 && gCharSel->cellCount[i] > 0) { /* the CUSTOM tile: in the first empty place after the game's
                                                             own markers, else a row of its own */
            s32 c, at = -1;

            for (c = 0; c < gCharSel->cellCount[i]; c++) {
                if (gCharSel->grid[i][c].id == MCHR_EMPTY) {
                    at = c;
                    break;
                }
            }
            if (at < 0 && gCharSel->cellCount[i] + 7 <= MCHR_CELL_MAX) {
                at = gCharSel->cellCount[i];
                for (c = 0; c < 7; c++) {
                    gCharSel->grid[i][at + c].id = MCHR_EMPTY;
                    gCharSel->grid[i][at + c].formCount = 0;
                }
                gCharSel->cellCount[i] += 7;
                gCharSel->masterCount[i] = gCharSel->cellCount[i];
            }
            if (at >= 0) {
                gCharSel->grid[i][at].id = MCHR_ZW;
                gCharSel->grid[i][at].formCount = 0;
            }
        }
#endif
        gCharSel->rows[i] = gCharSel->masterCount[i] / cols;
        if (gCharSel->masterCount[i] % cols != 0) {
            gCharSel->rows[i]++;
        }
    }

    gCharSel->faceFile[0] = Arena_MenuBuffer(0x16800, 0x40, 0, 2);
    gCharSel->faceFile[1] = Arena_MenuBuffer(0x16800, 0x40, 0, 2);
    gCharSel->faceRes[0] = Arena_MenuBuffer(0x20800, 0x20, 0, 2);
    gCharSel->faceRes[1] = Arena_MenuBuffer(0x20800, 0x20, 0, 2);
    gCharSel->stageFile = Arena_MenuBuffer(0x3B800, 0x40, 0, 2);
    gCharSel->stageRes[0] = Arena_MenuBuffer(0x43000, 0x20, 0, 2);
    gCharSel->stageRes[1] = Arena_MenuBuffer(0x43000, 0x20, 0, 2);

    gCharSel->side[0] = &gCharSel->sideData[0];
    gCharSel->side[1] = &gCharSel->sideData[1];
    gCharSel->stage = &gCharSel->stageData;
    *(CharSelPick *)gCharSel->side[0] = CSPROG->side[0].pick;
    *(CharSelPick *)gCharSel->side[1] = CSPROG->side[1].pick;
    gCharSel->players = CSPROG->players;
    stageCols = 6;
    stageRows = 11;
    gCharSel->stage->col = CSPROG->stage % stageCols;
    gCharSel->stage->row = CSPROG->stage / stageCols;
    for (i = 0; i < gCharSel->bgmCount; i++) {
        if (gCharSel->bgmIds[i] == CSPROG->bgm) {
            gCharSel->stage->bgm = i;
        }
    }
    gCharSel->faceState = CHARSEL_LOAD_IDLE;
    for (i = 0; i < CHARSEL_SIDES; i++) {
#ifdef PORT
        gCharSel->side[i]->randomRevealFrames = 0;
#endif
        if (
#ifdef PORT
            (u32)gCharSel->side[i]->row >= (u32)gCharSel->rows[i] ||
            (u32)gCharSel->side[i]->col >= MCHR_COLS ||
#endif
            !ChrGrid_IsSelectable(gCharSel->cells[i], gCharSel->side[i]->col + gCharSel->side[i]->row * 7)) {
            memset(gCharSel->side[i], 0, 0x30);
            gCharSel->side[i]->col = i;
            CSPROG->side[i].pick = *(CharSelPick *)gCharSel->side[i];
        }
    }
    if (CSPROG->stage < 0 || CSPROG->stage >= gCharSel->stageCount ||
        !StgGrid_IsSelectable(gCharSel->stageIds, CSPROG->stage)) {
        CSPROG->stage = 0;
        gCharSel->stage->col = 0;
        gCharSel->stage->row = 0;
    }
    CharSel_SetRowChips(0);
    CharSel_SetRowChips(1);
    CharSel_SetStageChips();
    gCharSel->side[0]->chara = gCharSel->side[0]->chip[gCharSel->side[0]->col];
    gCharSel->side[1]->chara = gCharSel->side[1]->chip[gCharSel->side[1]->col];
    gCharSel->stage->stage = gCharSel->stageIds[gCharSel->stage->col + gCharSel->stage->row * 6];
    gCharSel->stage->bgmPlaying = gCharSel->stage->bgm;

    for (i = 0; i < CHARSEL_SIDES; i++) {
        File_LoadSync(gCharSel->side[i]->chara + CHARSEL_FACE_FILE, gCharSel->faceFile[i], 0x16800);
        Sprite_Unpack(gCharSel->faceFile[i], gCharSel->faceRes[i], NULL);
        res = gCharSel->faceRes[i];
        Res_RelocateOffsets(&res, res, res);
        gCharSel->tex[i != 0 ? 22 : 23] = MTEX(res, 0);
        gCharSel->side[i]->flags |= CHARSEL_SIDE_FACE_READY;
    }
    File_LoadSync(CHARSEL_STAGE_FILE_ID(gCharSel->stage->stage), gCharSel->stageFile, 0x3B800);
    Sprite_Unpack(gCharSel->stageFile, gCharSel->stageRes[gCharSel->stageBuf], NULL);
    res = gCharSel->stageRes[gCharSel->stageBuf];
    Res_RelocateOffsets(&res, res, res);
    gCharSel->bg[0] = res;
    gCharSel->bg[1] = res;
#ifdef PORT
    {u32 art=Port_StageArt(gCharSel->stage->stage,1);sPortStagePictures[0]=sPortStagePictures[1]=art?(void*)art:(void*)res;gCharSel->bg[0]=gCharSel->bg[1]=sPortStagePictures[0];}
#endif
    gCharSel->stageState = CHARSEL_LOAD_IDLE;
    gCharSel->flags |= CHARSEL_STAGE_READY;
    gCharSel->bgAlpha[0] = 0x80;
    gCharSel->bgAlpha[1] = 0;
    gCharSel->stageBuf = 1;

#ifdef PORT
    s32 track = PortSongs_SelectorTrack(gCharSel->bgmIds, gCharSel->bgmCount - 1);
    for (i = 0; i < gCharSel->bgmCount; ++i) {
        if (gCharSel->bgmIds[i] == track) {
            gCharSel->stage->bgm = gCharSel->stage->bgmPlaying = i;
            break;
        }
    }
    Bgm_Play(PORT_BGM_FILE(track));
#else
    if (gCharSel->bgmIds[gCharSel->stage->bgmPlaying] == CHARSEL_BGM_RANDOM) {
        Bgm_Play(CHARSEL_BGM_FILE(Bt4_BgmRandom(gCharSel->bgmCount,gCharSel->bgmIds)));
    } else {
        Bgm_Play(CHARSEL_BGM_FILE(gCharSel->bgmIds[gCharSel->stage->bgmPlaying]));
    }
#endif
    for (i = 0; i < CHARSEL_SIDES; i++) {
        TextBox_Init(&gCharSel->nameBox[i], gCharSel->nameText, i + 1);
        TextBox_SetUnk80(&gCharSel->nameBox[i], 1);
        TextBox_Init(&gCharSel->formBox[i], gCharSel->formText, i + 3);
        TextBox_SetUnk80(&gCharSel->formBox[i], 1);
        gCharSel->costumeText = MPACK_AT(gCharSel->res, 57);
        TextBox_Init(&gCharSel->costumeBox[i], (u8 *)gCharSel->costumeText + ((u32 *)gCharSel->costumeText)[1], 7);
        TextBox_SetUnk80(&gCharSel->costumeBox[i], 1);
    }
}

/* Frees the screen: the windows, the movies, the picture buffers and the work area. */
void CharSel_Term(void) {
    s32 i;

#ifdef PORT
    PortZw_SelFree();
    gUiNameIdx = -1; /* drop the port's name overlays */
    gUiSongIdx = -1;
#endif
    IconWin_Term();
    ItemHelp_Term();
    ItemPanel_Term(1);
    ItemPanel_Term(0);
    for (i = 0; i < CHARSEL_FLASH_NUM; i++) {
        Flash_Destroy(&gCharSel->flash[i]);
    }
    if (gCharSel->stageRes[1] != NULL) {
        Heap_Free(gCharSel->stageRes[1]);
        gCharSel->stageRes[1] = NULL;
    }
    if (gCharSel->stageRes[0] != NULL) {
        Heap_Free(gCharSel->stageRes[0]);
        gCharSel->stageRes[0] = NULL;
    }
    if (gCharSel->stageFile != NULL) {
        Heap_Free(gCharSel->stageFile);
        gCharSel->stageFile = NULL;
    }
    if (gCharSel->faceRes[1] != NULL) {
        Heap_Free(gCharSel->faceRes[1]);
        gCharSel->faceRes[1] = NULL;
    }
    if (gCharSel->faceRes[0] != NULL) {
        Heap_Free(gCharSel->faceRes[0]);
        gCharSel->faceRes[0] = NULL;
    }
    if (gCharSel->faceFile[1] != NULL) {
        Heap_Free(gCharSel->faceFile[1]);
        gCharSel->faceFile[1] = NULL;
    }
    if (gCharSel->faceFile[0] != NULL) {
        Heap_Free(gCharSel->faceFile[0]);
        gCharSel->faceFile[0] = NULL;
    }
    if (gCharSel->res != NULL) {
        Heap_Free(gCharSel->res);
        gCharSel->res = NULL;
    }
    if (gCharSel != NULL) {
        Heap_Free(gCharSel);
        gCharSel = NULL;
    }
}

/* Draws the screen: the stage picture cross fade, then the labels, texture rectangles and visibility of every
   clip of the five movies are set from the state, the movies are drawn, then the windows and the side panels. */
#ifdef PORT
#include "menu/port_charsel.h"
#include "menu/port_selflow.h"
#include "menu/port_seldiag.h"
/* The map first (sPortStageFirst 1): until its reel opens, the screen holds, empty (see menu_e_b.c: the select half a
   second up and the name chips sliding in over the map, as in the user's recording). */
#define CHARSEL_PORT_HOLD() (sPortStageFirst == 1)
#define CHARSEL_PORT_STAGE() ((gCharSel->flags & (CHARSEL_STAGE_PHASE | CHARSEL_LEAVING)) != 0 || CHARSEL_PORT_HOLD())

/* What the new screen shows of one side (src/menu/port_charsel.c). */
static void CharSel_PortFill(CsView *v, s32 side) {
    CharSelSide *s = gCharSel->side[side];

    memset(v, 0, sizeof(*v));
    v->chipPack = gCharSel->chipPack;
    v->nameText = gCharSel->nameText;
    v->formText = gCharSel->formText;
    v->cells = (CsCell *)gCharSel->cells[side];
    v->custom = (CsCell *)gCharSel->custom[side];
    v->face = gCharSel->faceRes[side];
    v->cellCount = gCharSel->cellCount[side];
    v->customCount = gCharSel->customCount[side];
    v->side = side;
    v->players = gCharSel->players;
    v->col = s->col;
    v->row = s->row;
    v->customCol = s->customCol;
    v->customRow = s->customRow;
    v->chara = s->chara;
    v->color = s->colorPlate;
    v->plate = s->customPlate;
    v->colorCount = gCharSel->colorCount[side];
    v->plateCount = gCharSel->customRows[side];
    v->showCustom = (s->flags & CHARSEL_SIDE_CUSTOM) != 0;
    v->tabWant = s->state == CHARSEL_ST_ITEMSET || s->state == CHARSEL_ST_ITEMS || s->state == CHARSEL_ST_ITEMINFO || s->state == CHARSEL_ST_COLOR;
    v->plateActive = s->state == CHARSEL_ST_ITEMSET;
    v->colorActive = s->state == CHARSEL_ST_COLOR;
    v->formActive = s->state == CHARSEL_ST_FORM;
    v->faceReady = (s->flags & CHARSEL_SIDE_FACE_READY) != 0;
    v->faceAlpha = gCharSel->faceAlpha[side];
    v->done = s->state == CHARSEL_ST_DONE;
}

/* Up or down in a list of forms of two rows (all of this is the game's state: it may depend only on what is the same on
   every machine). 0: there is no such move. */
static s32 CharSel_PortFormRow(s32 n) {
    extern int Port_NetActive(void), Port_NetSession(void);
    CharSelSide *s = gCharSel->side[n];
    s32 form;

    /* (not online: the other player's copy may be of a release without this move, and nothing refuses that: left and
       right reach every form there too) */
    if (1 /* (BT4decomp: never, as Dragon Rage's BT3 build has it for BT4 (PortGame_IsBT4 there): its forms' lists differ) */ ||
        Port_NetActive() || Port_NetSession() || (s->flags & CHARSEL_SIDE_CUSTOM)) {
        return 0;
    }
    form = PortCharSel_FormOtherRow(gCharSel->cells[n][s->col + s->row * 7].formCount, s->form, gCharSel->players == 1, 0);
    if (form < 0 || form == s->form) {
        return 0;
    }
    CharSel_ClipGoto(n + 1, n, CHARSEL_CLIP_FORM_CHIP, "fl_off_start");
    s->form = form;
    CharSel_ClipGoto(n + 1, n, CHARSEL_CLIP_FORM_CHIP, "fl_on_start");
    s->chara = s->chip[form];
    CharSel_RequestFace(n);
    return 1;
}

/* One pad a side: the two people choosing are both on the screen as they choose, as on the game's own. */
static void CharSel_PortFrame(void) {
    CsView v[2];

    /* Online the two people choose, in the game (gCharSel->players == 1: the session sets it), but each machine shows only its own side, as the one
       player's screen: the opponent's choice is not seen until the way to the battle (the user: a surprise); the game goes on as ever on both
       copies, only what is drawn is chosen here. */
    if (gCharSel->players == 1 && !(Port_NetActive() || Port_NetSession())) {
        CharSel_PortFill(&v[0], 0);
        CharSel_PortFill(&v[1], 1);
        PortCharSel_Frame(v, 1, CHARSEL_PORT_STAGE());
    } else if (gCharSel->players == 1) {
        CharSel_PortFill(&v[0], PortCharSel_NetSide(0));
        PortCharSel_Frame(v, 0, CHARSEL_PORT_STAGE());
    } else {
        CharSel_PortFill(&v[0], PortCharSel_InCinema() ? PortCharSel_NetSide(0) : gCharSel->turn & 1); /* (the way to the battle: the player's own) */
        PortCharSel_Frame(v, 0, CHARSEL_PORT_STAGE());
    }
}
#include "arena_select.inc"
#endif
void CharSel_Draw(void) {
    MFlashRef ref;
    MFlashUv uv;
    char name[64];
    s32 i;
    s32 j;
    MFlash *f;

#ifdef PORT
    if (PortCharSel_Shown(CHARSEL_PORT_STAGE()) || CHARSEL_PORT_HOLD()) {
        PortCharSel_MuteOn(); /* all of this still runs (the movies' state is the game's); none of it is shown */
    }
    Arena_Tick();
    gUiNameIdx = -1; /* set again below only for a stage added from outside the disc */
    gUiSongIdx = -1; /* and only for a song added from outside the disc (set in the music-name block) */
#endif
    for (i = 0; i < 2; i++) {
        if (gCharSel->flags & CHARSEL_STAGE_READY) {
            switch (i) {
            case 0:
                gCharSel->bgAlpha[i] += 5;
                if (gCharSel->bgAlpha[i] >= 0x80) {
                    gCharSel->bgAlpha[i] = 0x80;
                }
                break;
            case 1:
                gCharSel->bgAlpha[i] -= 5;
                if (gCharSel->bgAlpha[i] < 0) {
                    gCharSel->bgAlpha[i] = 0;
                }
                break;
            }
        } else {
            if (i == 0) {
                gCharSel->bgAlpha[0] = 0;
                continue;
            } else if (i == 1) {
                gCharSel->bgAlpha[1] = 0x80;
            }
        }
#ifdef PORT
        if (i == 0) {
            Port_MenuPage(3); /* widescreen menus: this screen's page (port/src/gs_marker.c), the stage pictures filling the width */
        }
        Port_MenuFill(1);
        if(!arenaShow || gArenaStage<0 || !arenaReady) Sprite_DrawPicture(gCharSel->bg[i], 0, 0, gCharSel->bgAlpha[i]);
        Port_MenuFill(0);
#else
        Sprite_DrawPicture(gCharSel->bg[i], 0, 0, gCharSel->bgAlpha[i]);
#endif
    }
#ifdef PORT
    Port_MenuPage(3); /* (also when the first picture was left out above) */
#endif

    f = &gCharSel->flash[0];
    for (i = 0; i < CHARSEL_SIDES; i++) {
        Flash_FindLabel(f, NULL, i ? "mc_face_mask_r" : "mc_face_mask_l", &ref);
        if (gCharSel->faceMask != 0) {
            Flash_ClipSetFlags(f, &ref, 0x102, 1);
        } else {
            Flash_ClipSetFlags(f, &ref, 0x102, 0);
        }
        if (gCharSel->side[i]->flags & CHARSEL_SIDE_FACE_READY) {
            gCharSel->faceAlpha[i] += 0.075f;
            if (gCharSel->faceAlpha[i] >= 1.0f) {
                gCharSel->faceAlpha[i] = 1.0f;
            }
        } else {
            gCharSel->faceAlpha[i] = 0.0f;
        }
        Flash_FindLabel(f, NULL, i ? "mc_single_chara_r" : "mc_single_chara_l", &ref);
#ifdef PORT
        /* BT4 keeps this portrait clip in the map movie. Do not let its
         * selection fade remain visible over the stage preview. */
        Flash_ClipSetAlpha(f, &ref, (gCharSel->flags & CHARSEL_STAGE_PHASE) ? 0.0f : gCharSel->faceAlpha[i]);
        /* The movie can add alpha after the multiplier. Visibility also
         * suppresses that additive pass over the map preview. */
        Flash_ClipSetFlags(f, &ref, 2, (gCharSel->flags & CHARSEL_STAGE_PHASE) == 0);
#else
        Flash_ClipSetAlpha(f, &ref, gCharSel->faceAlpha[i]);
#endif
        Flash_ClipSetFlags(f, &ref, 0x80, (u8)gCharSel->faceMask);
        Flash_FindLabel(f, NULL, i ? "mc_name_text_r" : "mc_name_text_l", &ref);
#ifdef PORT
        if (gCharSel->side[i]->state == CHARSEL_ST_GRID && PortZw_OnTile(i)) {
            TextBox_AttachString(f, &ref, 0, 0, PortZw_TileName(i, 0), &gCharSel->nameBox[i]);
        } else {
            u16 *name = PortMods_SkinName(gPortSelSkin[i], 0, i, gCharSel->nameText);
            if (name != NULL) {
                TextBox_AttachString(f, &ref, 0, 0, name, &gCharSel->nameBox[i]);
            } else
#endif
            TextBox_AttachLine(f, &ref, 0, 0, gCharSel->side[i]->chara, &gCharSel->nameBox[i]);
#ifdef PORT
        }
#endif
        Flash_FindLabel(f, NULL, i ? "mc_form_text_r" : "mc_form_text_l", &ref);
#ifdef PORT
        if (gCharSel->side[i]->state == CHARSEL_ST_GRID && PortZw_OnTile(i)) {
            TextBox_AttachString(f, &ref, 0, 0, PortZw_TileName(i, 1), &gCharSel->formBox[i]);
        } else {
            u16 *form = PortMods_SkinName(gPortSelSkin[i], 1, i, gCharSel->formText);
            if (form != NULL) {
                TextBox_AttachString(f, &ref, 0, 0, form, &gCharSel->formBox[i]);
            } else
#endif
            TextBox_AttachLine(f, &ref, 0, 0, gCharSel->side[i]->chara, &gCharSel->formBox[i]);
#ifdef PORT
        }
#endif
    }

    uv.x0 = 0;
    uv.x1 = 0x200;
#ifndef PORT
    uv.y0 = (gCharSel->stage->stage % 4) * 0x40;
    uv.y1 = uv.y0 + 0x40;
    uv.unk10 = gCharSel->stage->stage / 4;
#endif
    Flash_FindLabel(f, NULL, "mc_map_name", &ref);
#ifdef PORT
    {
        /* PC build: the movie's name atlas only holds the stages of the disc (0..0x23). A stage added from
           outside the disc has no name there, so the atlas clip is hidden and the name is printed with the
           game's own font at the clip's place (the font queue is flushed at the end of this draw). */
        extern void Flash_ClipGetPos(MFlash *flash, MFlashRef *ref, s32 *x, s32 *y);
        extern void Font_PrintAsciiAt(s32 x, s32 y, char *str);
        extern s32 Font_GetGlyphHeight(void);
        extern FontStyle gFontStyle;
        s32 nameId = gCharSel->stage->stage;

        if (nameId >= 0x63) {
            s32 nx = 0, ny = 0; /* (an empty clip reference leaves them untouched) */
            s32 idx = nameId - 0x63;
            Flash_ClipSetFlags(f, &ref, 2, 0); /* FLASH_PROP_VISIBLE: hide the atlas name */
            sPortStageNameHidden = 1;
            Flash_ClipGetPos(f, &ref, &nx, &ny);
            /* Only where the name clip exists: the stage select. This draw also runs on the character select
               (the last stage stays chosen after a fight), where the movie has no such clip; the name was then
               drawn at the top of the screen, at the place an empty reference leaves (seen by the user). */
            if (ref.id >= 0 && idx >= 0 && idx < gPortExtraStageCount) {
                if (gUiNameReady) {
                    /* The port draws the name (its own art: the menu's stylized font) over the picture. The
                       rectangle is the clip's, in the game's 512x448 pixels; the strip image is idx. */
                    gUiNameX = nx + 64;   /* centre the 384-wide strip in the 512-wide clip window */
                    gUiNameY = ny + 14;
                    gUiNameW = 0x180;
                    gUiNameH = 0x30;
                    gUiNameIdx = idx;
                } else {
                    /* No overlay: print the name with the game's own font (its plain UI face), centred on the
                       strip, in an opaque white with a drop shadow (the style is copied into the command). */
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
            Flash_ClipSetUv(f, &ref, &uv);
            Flash_ClipSetTex(f, &ref, uv.unk10);
            if (sPortStageNameHidden) { /* back on a stage of the disc: its name clip was off for the added one */
                Flash_ClipSetFlags(f, &ref, 2, 1);
                sPortStageNameHidden = 0;
            }
        }
    }
#else
    Flash_ClipSetUv(f, &ref, &uv);
    Flash_ClipSetTex(f, &ref, uv.unk10);
#endif
    Flash_FindLabel(f, NULL, "mc_map_mask", &ref);
    if (gCharSel->stage->mask != 0) {
        Flash_ClipSetFlags(f, &ref, 0x102, 1);
    } else {
        Flash_ClipSetFlags(f, &ref, 0x102, 0);
    }
    for (i = 0; i < 12; i++) {
        sprintf(name, "mc_map_chip_%02d", i);
        Flash_FindLabel(f, NULL, name, &ref);
        Flash_ClipSetFlags(f, &ref, 0x80, (u8)gCharSel->stage->mask);
    }
    for (i = 0; i < 2; i++) {
        Flash_FindLabel(f, i ? "mc_yajirusi_down" : "mc_yajirusi_up",
                        i ? "mc_yajirusi_icon_down" : "mc_yajirusi_icon_up", &ref);
        if (gCharSel->stageRows >= 2 || gCharSel->stage->state == 9) {
            uv.x0 = i * 0x20;
            uv.x1 = i * 0x20 + 0x20;
            uv.y0 = 0x20;
            uv.y1 = 0x40;
            Flash_ClipSetUv(f, &ref, &uv);
            Flash_ClipSetFlags(f, &ref, 2, 1);
        } else {
            Flash_ClipSetFlags(f, &ref, 2, 0);
        }
    }

    uv.x0 = 0;
    uv.x1 = 0x200;
#ifdef PORT
    {
        extern void Flash_ClipGetPos(MFlash *flash, MFlashRef *ref, s32 *x, s32 *y);
        s32 bgm = gCharSel->bgmIds[gCharSel->stage->bgm];

        if (bgm >= PORT_SONG_FIRST_OFFSET) {
            s32 idx = bgm - PORT_SONG_FIRST_OFFSET;
            s32 cx, cy, px, py;
            /* Use the clip's real position: the game moves "mc_bgm_now" per screen (on the BGM select it is the
               bottom bar; on the map select it sits over the reel) and the child carries its own offset. */
            /* Which of the two name clips exists depends on the menu's state: "off" while the music line is not
               being chosen, "on" while its list is open. The position is taken from the one that is there (an
               empty reference leaves the coordinates as they were: taking "off" alone put the name at whatever
               the stack held while the list was open, and it was not seen). */
            s32 have = 0;
            s32 shown = 0; /* one of the two name clips exists: this screen shows the music's name */
            cx = 0;
            cy = 0;
            Flash_FindLabel(f, "mc_bgm_now", "mc_bgm_now_text_off", &ref);
            if (ref.id >= 0) {
                Flash_ClipGetPos(f, &ref, &cx, &cy);
                have = 1;
            }
            Flash_ClipSetFlags(f, &ref, 2, 0);
            Flash_FindLabel(f, "mc_bgm_now", "mc_bgm_now_text_on", &ref);
            if (!have && ref.id >= 0) {
                Flash_ClipGetPos(f, &ref, &cx, &cy);
                shown = 1;
            }
            shown |= have;
            Flash_ClipSetFlags(f, &ref, 2, 0);
            sPortSongNameHidden = 1; /* the game's own name clips are off while an added song's name is shown */
            Flash_FindLabel(f, NULL, "mc_bgm_now", &ref);
            Flash_ClipGetPos(f, &ref, &px, &py);
            if (!shown) {
                /* (a screen of this menu without the music line: nothing to draw, as for the stage's name) */
            } else if (gUiSongReady) {
                /* The port draws the track's name (its own art) over the menu, at the clip's own place. */
                gUiSongX = px + cx;
                gUiSongY = py + cy;
                gUiSongW = 0x200;
                gUiSongH = 0x20;
                gUiSongLit = !have; /* the "on" clip: the music list is open */
                gUiSongIdx = idx;
                {
                    extern void Port_SongDebug(int state, int idx, int px, int py, int cx, int cy); /* headless.c */
                    Port_SongDebug((int)gCharSel->stage->state, (int)idx, (int)px, (int)py, (int)cx, (int)cy);
                }
            } else if (idx >= 0 && idx < gPortSongCount) {
                /* No overlay (the OpenGL back end has none yet): print the name with the game's own font. */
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
            Flash_FindLabel(f, "mc_bgm_now", "mc_bgm_now_text_off", &ref);
            Flash_ClipSetUv(f, &ref, &uv);
            Flash_ClipSetTex(f, &ref, uv.unk10);
            if (sPortSongNameHidden) {
                /* Back on a song of the disc after an added one: the clips that were switched off for the added
                   song's name come back. (The game itself never switches them; without this the names stayed
                   invisible while scrolling the list, until the menu's animation reset the clips.) */
                Flash_ClipSetFlags(f, &ref, 2, 1);
            }
            Flash_FindLabel(f, "mc_bgm_now", "mc_bgm_now_text_on", &ref);
            Flash_ClipSetUv(f, &ref, &uv);
            Flash_ClipSetTex(f, &ref, uv.unk10);
            if (sPortSongNameHidden) {
                Flash_ClipSetFlags(f, &ref, 2, 1);
                sPortSongNameHidden = 0;
            }
        }
    }
#else
    uv.y0 = (gCharSel->bgmIds[gCharSel->stage->bgm] % 8) * 0x20;
    uv.y1 = uv.y0 + 0x20;
    uv.unk10 = gCharSel->bgmIds[gCharSel->stage->bgm] / 8;
    Flash_FindLabel(f, "mc_bgm_now", "mc_bgm_now_text_off", &ref);
    Flash_ClipSetUv(f, &ref, &uv);
    Flash_ClipSetTex(f, &ref, uv.unk10);
    Flash_FindLabel(f, "mc_bgm_now", "mc_bgm_now_text_on", &ref);
    Flash_ClipSetUv(f, &ref, &uv);
    Flash_ClipSetTex(f, &ref, uv.unk10);
#endif

    for (i = 0; i < CHARSEL_SIDES; i++) {
        f = &gCharSel->flash[3 + i];
        uv.x0 = (i ^ 1) * 0x20;
        uv.x1 = uv.x0 + 0x20;
        uv.y0 = 0;
        uv.y1 = 0x20;
        Flash_FindLabel(f, NULL, "mc_yajirusi", &ref);
        Flash_ClipSetUv(f, &ref, &uv);
        for (j = 0; j < 4; j++) {
            uv.x0 = 0;
            uv.y0 = j * 0x20;
            uv.x1 = 0x100;
            uv.y1 = j * 0x20 + 0x20;
            sprintf(name, "mc_custom_plate_%d", j + 1);
            Flash_FindLabel(f, NULL, name, &ref);
            Flash_ClipSetColor(f, &ref, j < gCharSel->customRows[i] ? 1.0f : 0.3f);
            Flash_FindLabel(f, name, "mc_custom_text_off", &ref);
            Flash_ClipSetUv(f, &ref, &uv);
            Flash_FindLabel(f, name, "mc_custom_text_on", &ref);
            Flash_ClipSetUv(f, &ref, &uv);
            if (j == 0) {
                Flash_FindLabel(f, name, "mc_yajirusi", &ref);
                Flash_ClipSetFlags(f, &ref, 2, 0);
            } else {
                Flash_FindLabel(f, name, "mc_yajirusi", &ref);
                Flash_ClipSetFlags(f, &ref, 2,
                                   gCharSel->cells[i][gCharSel->side[i]->col + gCharSel->side[i]->row * 7].id != MCHR_RANDOM);
            }
        }
#ifdef PORT
        {extern void Bt4Costume_FixArrows(MFlash *);Bt4Costume_FixArrows(f);}
#endif
        /* BT4's helper 0x269778 draws per-character costume names from section 57.
           The old BT3 four-digit atlas is not the BT4 costume label. */
        for (j = 0; j < 8; j++) {
            sprintf(name, "mc_color_plate_%d", j + 1);
            Flash_FindLabel(f, NULL, name, &ref);
            Flash_ClipSetFlags(f, &ref, 2, 0);
        }
        if (gCharSel->side[i]->chara >= 0) {
            const s32 labelChara = Bt4_GokuOutfitLabelChara(gCharSel->side[i]->chara);
            *(void **)((u8 *)&gCharSel->costumeBox[i] + 4) =
                (u8 *)gCharSel->costumeText + ((u32 *)gCharSel->costumeText)[1 + labelChara];
            Flash_FindLabel(f, NULL, "mc_color_name_text", &ref);
            if(gCharSel->side[i]->colorPlate==-2 && Bt4_DamageSlot(gCharSel->side[i]->chara)==-2){
                Bt4Costume_AttachCaption(f, &ref, gCharSel->side[i]->chara, -1, gCharSel->colorCount[i]+1, NULL, &gCharSel->costumeBox[i],i,outfitDamage[i]);
            }else if(gCharSel->side[i]->colorPlate>=0 && gCharSel->side[i]->colorPlate<gCharSel->colorCount[i]) {
                u32 *row = *(u32 **)((u8 *)&gCharSel->costumeBox[i] + 4);
                const u16 *label = (Bt4_DamageBase(gCharSel->side[i]->chara, gCharSel->side[i]->colorPlate)>=0 || Bt4Costume_Grant(gCharSel->side[i]->chara, gCharSel->side[i]->colorPlate)) ? NULL :
                    (const u16 *)((u8 *)row + (row[1 + gCharSel->side[i]->colorPlate] & ~3u));
                Bt4Costume_AttachCaption(f, &ref, gCharSel->side[i]->chara, gCharSel->side[i]->colorPlate + 1, gCharSel->colorCount[i], label, &gCharSel->costumeBox[i],i,outfitDamage[i]);
            } else {
                /* Native TextBox_AttachLine also clears its callback for line -1. */
                TextBox_AttachLine(f, &ref, 0, 0, -1, &gCharSel->costumeBox[i]);
            }
        }
    }

    for (i = 0; i < CHARSEL_SIDES; i++) {
        u32 plate = 0;

        f = &gCharSel->flash[1 + i];
        switch (gCharSel->players) {
        case 0:
            plate = i == 0 ? 0 : 2;
            break;
        case 1:
            plate = i != 0;
            break;
        case 2:
            plate = 2;
            break;
        }
        uv.x0 = (plate - (plate / 2) * 2) * 0x40;
        uv.y1 = (plate / 2) * 0x20 + 0x20;
        uv.x1 = (plate - (plate / 2) * 2) * 0x40 + 0x40;
        uv.y0 = (plate / 2) * 0x20;
        Flash_FindLabel(f, NULL, "mc_plate_text", &ref);
        Flash_ClipSetUv(f, &ref, &uv);
        if (gCharSel->rows[i] >= 2) {
            for (j = 0; j < 2; j++) {
                uv.y0 = 0x20;
                uv.x1 = j * 0x20 + 0x20;
                uv.y1 = 0x40;
                uv.x0 = j * 0x20;
                Flash_FindLabel(f, j ? "mc_yajirusi_down" : "mc_yajirusi_up",
                                j ? "mc_yajirusi_icon_down" : "mc_yajirusi_icon_up", &ref);
                Flash_ClipSetUv(f, &ref, &uv);
                Flash_FindLabel(f, NULL, j ? "mc_yajirusi_down" : "mc_yajirusi_up", &ref);
                if (gCharSel->side[i]->flags & CHARSEL_SIDE_FORMS) {
                    Flash_ClipSetFlags(f, &ref, 2, 0);
                } else if (i == 1 && gCharSel->players != i) {
                    if (gCharSel->side[0]->state != 7) {
                        Flash_ClipSetFlags(f, &ref, 2, 0);
                    } else {
                        Flash_ClipSetFlags(f, &ref, 2, 1);
                    }
                } else {
                    Flash_ClipSetFlags(f, &ref, 2, 1);
                }
            }
        } else {
            for (j = 0; j < 2; j++) {
                Flash_FindLabel(f, NULL, j ? "mc_yajirusi_down" : "mc_yajirusi_up", &ref);
                Flash_ClipSetFlags(f, &ref, 2, 0);
            }
        }
        Flash_FindLabel(f, NULL, "mc_chara_mask", &ref);
        if (gCharSel->side[i]->mask != 0) {
            Flash_ClipSetFlags(f, &ref, 0x102, 1);
        } else {
            Flash_ClipSetFlags(f, &ref, 0x102, 0);
        }
        for (j = 0; j < 14; j++) {
            sprintf(name, "mc_chara_chip_%03d", j);
            Flash_FindLabel(f, NULL, name, &ref);
            Flash_ClipSetFlags(f, &ref, 0x80, (u8)gCharSel->side[i]->mask);
        }
    }

#ifdef PORT
#ifdef PORT
    extern void Flash_PortPortraits(const void *,const void *);
    Flash_PortPortraits(gCharSel->tex[23],gCharSel->tex[22]);
#endif
    for (i = 0; i < CHARSEL_FLASH_NUM; i++) {
        /* The map first, its reel open and nothing chosen yet: the sides' movies (names, chips, faces: the fighters' select)
           are not drawn over it, as in menu_e_b.c. */
        if (sPortStageFirst == 3 && (gCharSel->flags & CHARSEL_STAGE_PHASE) && i > 0) {
            continue;
        }
        if(arenaShow)break;
        Port_MenuMovie(i); /* widescreen menus: which of the screen's movies (port/src/gs_marker.c) */
#ifdef PORT
        if(i>=3 && i<5 && gCharSel->side[i-3] && gCharSel->side[i-3]->state==CHARSEL_ST_COLOR){
            extern void Flash_DrawOutfitPlate(MFlash *);
            Flash_DrawOutfitPlate(&gCharSel->flash[i]);
        }else
#endif
        Flash_Draw(&gCharSel->flash[i]);
    }
    Port_MenuMovie(0);
    Flash_PortPortraits(NULL,NULL);
    if(arenaShow){Port_MenuPage(0);Arena_Model();}
#else
    for (i = 0; i < CHARSEL_FLASH_NUM; i++) {
        Flash_Draw(&gCharSel->flash[i]);
    }
#endif
    Font_FlushAll();
#ifdef PORT
    if(arenaShow)return;
#endif
    IconWin_Draw();
#ifdef PORT
    if (PortCharSel_Shown(CHARSEL_PORT_STAGE())) {
        Font_FlushAll();
        PortCharSel_Draw();
        PortCharSel_MuteOn(); /* the item panel's movie still runs; the screen draws its own */
        ItemPanel_Draw(0);
        ItemPanel_Draw(1);
        Font_FlushAll();
        PortCharSel_DrawItems();
        ItemHelp_Draw(gCharSel->itemInfo);
        Font_FlushAll();
        PortCharSel_DrawEnd();
        Port_MenuPage(0);
        return;
    }
#endif
    ItemPanel_Draw(0);
    ItemPanel_Draw(1);
    ItemHelp_Draw(gCharSel->itemInfo);
#ifdef PORT
    if (CHARSEL_PORT_HOLD()) {
        PortCharSel_MuteOff(); /* (the hold of the map first: all of it ran, none of it was shown) */
    }
    Port_MenuPage(0);
#endif
}

/* Advances the movies and the two side panels, and drops the "hidden" marks once the movies say so. */
void CharSel_Update(void) {
    s32 i;

    for (i = 0; i < CHARSEL_FLASH_NUM; i++) {
        Flash_Advance(&gCharSel->flash[i]);
    }
    ItemPanel_Update(0);
    ItemPanel_Update(1);
    for (i = 0; i < CHARSEL_SIDES; i++) {
        if (gCharSel->side[i]->mask != 0) {
            if ((&gCharSel->flash[1])[i].trig & 1) {
                gCharSel->side[i]->mask = 0;
            }
        }
    }
    if (gCharSel->stage->mask != 0) {
        if (gCharSel->flash[0].trig & 1) {
            gCharSel->stage->mask = 0;
        }
    }
    if (gCharSel->faceMask != 0) {
        if ((s32)gCharSel->flash[0].trig < 0) {
            gCharSel->faceMask = 0;
        }
    }
}

/* The side a pad is choosing for, its number and its movies. */
#define CS_N (i + gCharSel->turn)
#define CS_SIDE (gCharSel->side[CS_N])
#define CS_REEL (&gCharSel->flash[1 + CS_N])
#define CS_PLATE (&gCharSel->flash[3 + CS_N])
#define CS_CELL (gCharSel->cells[CS_N][CS_SIDE->col + CS_SIDE->row * 7])
#define CS_CUSTOM_CELL (gCharSel->custom[CS_N][CS_SIDE->customCol + CS_SIDE->customRow * 7])

/* Handles the pads: the stage / music choice (pad 0) once both sides are done, otherwise each side's own state
   machine (grid, form reel, saved custom characters, item set, item panel, costume, done). `*running` is
   cleared when the screen is left with cancel. */
/* Integration step 11: this function only matches compiled inside the merged object (this file); in the old
   menu_d.c half it differed in 3 instructions (a `lui` in a delay slot). */
/* Not matching (as a separate menu_d.c): 3 of 3097 instructions differ, all in the cancel arm of CHARSEL_ST_FORM. Both arms of its
   `if (flags & CHARSEL_SIDE_CUSTOM)` begin with the same CharSel_ClipGoto(n + 1, n, 1, "fl_off_start"); the
   original loads the upper half of that string's address once, in front of the branch (its delay slot), and
   starts both arms with `move a1,a2`, while this compiles with `move a1,a2` in the delay slot and the `lui` at
   the start of each arm. Everything else, including every branch, is the original's code. */
#ifdef PORT
extern int Port_NetSession(void);

enum { CHARSEL_RANDOM_REVEAL_FRAMES = 36 };
enum { CHARSEL_RANKED_SELECT_FRAMES = 60 * 60 };
static s32 sRankedSelectFrames;
extern int Port_NetRankedSelectTimer(void);

/* A lobby's match (port/src/gs/net_lobby.c): going back from the character select is its owner's way back to the
   lobby (the session ends for everyone, as "Back to the Lobby" in a fight); the other player's triangle does
   nothing there. The owner's side travels with the rules, so every copy decides the same. */
static s32 CharSel_PortLobbyHold(s32 pad) {
    extern int Port_NetLobbyOwnerSide(void);
    s32 owner;

    if (!Port_NetSession()) {
        return 0;
    }
    owner = Port_NetLobbyOwnerSide();
    return owner >= 0 && pad != owner;
}
#endif

#ifdef PORT
static s32 CharSel_RankedPicks(s32 count) {
    extern int Port_RankedQueuedPicks(int picks[2]);
    s32 picks[2], cellIndex[2] = {-1, -1}, formIndex[2] = {0, 0}, side;
    const char *fixture = getenv("BT4_RENDER_TEST") ? getenv("BT4_RANKED_PICKS_TEST") : NULL;
    if (count != 2) return 0;
    if (fixture) {
        if (sscanf(fixture, "%d,%d", &picks[0], &picks[1]) != 2) return 0;
    } else if (!Port_RankedQueuedPicks(picks)) return 0;
    for (side = 0; side < 2; ++side) {
        for (s32 n = 0; n < gCharSel->cellCount[side] && cellIndex[side] < 0; ++n) {
            MChrCell *cell = &gCharSel->cells[side][n];
            if (!ChrGrid_IsSelectable(gCharSel->cells[side], n)) continue;
            if (!cell->formCount && cell->id == picks[side]) cellIndex[side] = n;
            for (s32 f = 0; f < cell->formCount && f < 7; ++f) {
                if (cell->form[f] == picks[side]) { cellIndex[side] = n; formIndex[side] = f; break; }
            }
        }
        if (cellIndex[side] < 0) return 0;
    }
    for (side = 0; side < 2; ++side) {
        CharSelSide *sel = gCharSel->side[side];
        s32 n = cellIndex[side];
        if (sel->state == CHARSEL_ST_GRID) {
            CharSel_ClipGoto(side + 1, side, CHARSEL_CLIP_CHIP, "fl_off_start");
            sel->row = n / MCHR_COLS; sel->col = n % MCHR_COLS;
            sel->form = formIndex[side]; sel->customPlate = 0; sel->colorPlate = 0;
            CharSel_SetRowChips(side);
            sel->chara = gCharSel->cells[side][n].id;
            CharSel_RequestFace(side);
            CharSel_ClipGoto(side + 1, side, CHARSEL_CLIP_CHIP, "fl_on_start");
        }
    }
    return 1;
}
#endif

void CharSel_Input(s32 *running) {
    s32 count = 0;
    s32 i;
    s32 j;
    s32 n;
    s32 id;
    s32 chara;
    s32 r;

#ifdef PORT
    if (getenv("BT4_RENDER_TEST") && getenv("BT4_ZW_TEST_DUEL") &&
        (gCharSel->flash[0].flags & MFLASH_PAD) && (gCharSel->flags & CHARSEL_STARTED)) {
        static unsigned tick;

        if (tick++ == 0) {
            fprintf(stderr, "BT4 Z Warriors: duel selector has %d warriors\n", sZwRoster[0].count);
        }
        if (tick % 24 == 0 && (sZwRoster[0].count > 0 || sZwRoster[1].count > 0)) {
            if (gCharSel->flags & CHARSEL_STAGE_PHASE) {
                gPad[0].gamePressed = PADG_CROSS;
            } else {
                for (i = 0; i < CHARSEL_SIDES; ++i) {
                    CharSelSide *side = gCharSel->side[i];
                    if (side->state == CHARSEL_ST_GRID && !PortZw_OnTile(i)) {
                        for (j = 0; j < gCharSel->cellCount[i]; ++j) {
                            if (gCharSel->cells[i][j].id == MCHR_ZW) {
                                side->row = j / MCHR_COLS;
                                side->col = j % MCHR_COLS;
                                CharSel_SetRowChips(i);
                                break;
                            }
                        }
                    }
                    gPad[i].gamePressed = PADG_CROSS;
                }
            }
        }
    }
    if(getenv("BT4_RENDER_TEST") && getenv("BT4_ARENA_DEMO") && gProgress->mode==45 &&
       (gCharSel->flash[0].flags&MFLASH_PAD) && (gCharSel->flags&CHARSEL_STARTED)){
        extern int Arena_Demo(void);
        int t=Arena_Demo();
        static int last=-1,side=-1,sideStart;
        if(side!=gCharSel->turn){side=gCharSel->turn;sideStart=t;}
        int k=side?t-sideStart:t-254;
        if(t!=last && t>0){
            last=t;
            if(t%15==0)fprintf(stderr,"demo %d side=%d k=%d state=%d char=%d map=%d\n",t,side,k,gCharSel->side[side]->state,gCharSel->side[side]->chara,gCharSel->stage->stage);
            if(gCharSel->flags&CHARSEL_STAGE_PHASE){
                if(t%48==0)gPad[0].gamePressed=PADG_CROSS;
            }else if(k==60 || k==111 || (side && k==158))gPad[0].gameRepeat=PADG_RIGHT;
            else if(k>=220 && (k-220)%44==0)gPad[0].gamePressed=PADG_CROSS;
        }
    }
    /* Offline render regression. Exercise the regular selector using only its controller buttons. */
    if (getenv("BT4_RENDER_TEST") && getenv("BT4_ARENA_3D_TEST") && arenaOpen &&
        (gCharSel->flash[0].flags & MFLASH_PAD) && (gCharSel->flags & CHARSEL_STARTED)) {
        static int tick;
        ++tick;
        switch (tick) {
        case 75: case 210: case 250: gPad[0].gamePressed = PADG_CROSS; break;
        case 110: case 290: case 435: case 510: gPad[0].gameRepeat = PADG_RIGHT; break;
        case 361: case 382: case 403: gPad[0].gamePressed = PADG_TRIANGLE; break;
        }
        if(tick%10==0)fprintf(stderr,"Arena 3D tick=%d state=%d id=%d color=%d viewer=%d map=%d match=%d\n",
            tick,gCharSel->side[0]->state,gCharSel->side[0]->chara,gCharSel->side[0]->colorPlate,
            Mm_ViewKey(),arenaPic?arenaMap:-1,gCharSel->stage->stage);
        if(tick==610)exit(0);
    }
    if (getenv("BT4_RENDER_TEST") && getenv("BT4_FIGHTER_SELECTION_TEST") &&
        (gCharSel->flash[0].flags & MFLASH_PAD) && (gCharSel->flags & CHARSEL_STARTED)) {
        static int frame, positioned;
        s32 wanted = atoi(getenv("BT4_FIGHTER_SELECTION_TEST"));
        const char *costumeTest = getenv("BT4_FIGHTER_SELECTION_COSTUME");
        s32 wantedCostume = costumeTest ? atoi(costumeTest) : -1;
        if (!positioned) {
            for (j = 0; j < gCharSel->masterCount[0]; ++j) {
                MChrCell *cell = &gCharSel->cells[0][j];
                if (cell->id != wanted) continue;
                CharSel_ClipGoto(1, 0, CHARSEL_CLIP_CHIP, "fl_off_start");
                gCharSel->side[0]->col = j % 7;
                gCharSel->side[0]->row = j / 7;
                CharSel_SetRowChips(0);
                gCharSel->side[0]->chara = cell->id;
                CharSel_RequestFace(0);
                CharSel_ClipGoto(1, 0, CHARSEL_CLIP_CHIP, "fl_on_start");
                {
                    u8 *table = gCharSel->nameText;
                    u16 *name = (u16 *)(table + (((u32 *)table)[wanted + 1] & ~3));
                    fprintf(stderr, "fighter selection: requested=%d slot=%d forms=%d name=", wanted, j, cell->formCount);
                    for (n = 0; n < 40 && name[n]; ++n) if (name[n] < 128) fputc(name[n], stderr);
                    fputc('\n', stderr);
                }
                positioned = 1;
                break;
            }
            if (!positioned) exit(3);
        }
        if (gCharSel->turn == 1 || gCharSel->side[0]->state == CHARSEL_ST_DONE) {
            fprintf(stderr, "fighter selection: confirmed=%d costume=%d\n", gCharSel->side[0]->picked, gCharSel->side[0]->colorPlate);
            exit(gCharSel->side[0]->picked != wanted ||
                 (costumeTest && gCharSel->side[0]->colorPlate != wantedCostume));
        }
        if (++frame % 30 == 0) {
            const char *stale = getenv("BT4_FIGHTER_SELECTION_STALE");
            CharSelSide *side = gCharSel->side[0];
            if (stale && side->state == CHARSEL_ST_COLOR) side->chip[side->col] = atoi(stale);
            if (costumeTest && side->state == CHARSEL_ST_COLOR && side->colorPlate != wantedCostume) {
                if (wantedCostume < 0 || wantedCostume >= gCharSel->colorCount[0]) exit(3);
                gPad[0].gameRepeat = PADG_RIGHT;
            } else {
                gPad[0].gamePressed = PADG_CROSS;
            }
        }
    }
    if(getenv("BT4_RENDER_TEST")&&getenv("BT4_HP35_BATTLE_TEST")&&(gCharSel->flash[0].flags&MFLASH_PAD)){
        static s32 hpBattleInputTick;
        if(getenv("BT4_RADIAL36_DUEL")&&hpBattleInputTick==0){
            /* Menu fixture selects Goku (End) on the real native reel; no battle
             * identity, HP, Ki, stock, prerequisites or CPU input is changed. */
            for(s32 j=0;j<gCharSel->masterCount[0];j++)if(gCharSel->cells[0][j].id==3){
                gCharSel->side[0]->col=j%7;gCharSel->side[0]->row=j/7;CharSel_SetRowChips(0);
                gCharSel->side[0]->chara=3;CharSel_RequestFace(0);break;
            }
        }
        if(++hpBattleInputTick%25==0)gPad[0].gamePressed=PADG_CROSS;
    }
    /* Opt-in render regression: traverse the real training selector, then capture its map reel. */
    if (getenv("BT4_RENDER_TEST") && (getenv("BT4_MAP_SELECTOR_TEST") || getenv("BT4_COSTUME_SELECTOR_TEST"))) {
        static int fixtureTick, fixtureSelected, fixtureShot;
        static int costumeTick;
        int costumeOnly = getenv("BT4_COSTUME_SELECTOR_TEST") != NULL;
        extern void Port_TagUiCapture(int index);
        gPad[0].gamePressed = gPad[0].gameRepeat = gPad[0].gameHeld = 0;
        if ((gCharSel->flags & CHARSEL_STAGE_PHASE) && !fixtureSelected) {
            const char *map = getenv("BT4_MAP_SELECTOR_TEST");
            const char *song = getenv("BT4_MAP_SELECTOR_SONG");
            int wanted = map ? atoi(map) : 0;
            if (map && !strcmp(map, "default")) {
                if (gCharSel->stage->stage != CHARSEL_STAGE_RANDOM) exit(4);
                fprintf(stderr, "map selector fixture: Random highlighted, preset song=%d\n",
                        gCharSel->bgmIds[gCharSel->stage->bgmPlaying]);
                wanted = gCharSel->stage->stage;
            }
            for (j = 0; j < gCharSel->stageCount; ++j) {
                if (gCharSel->stageIds[j] == wanted) {
                    CharSel_ClipGoto(0, 0, CHARSEL_CLIP_STAGE_CHIP, "fl_off_start");
                    gCharSel->stage->row = j / STGGRID_COLS;
                    gCharSel->stage->col = j % STGGRID_COLS;
                    gCharSel->stage->stage = wanted;
                    CharSel_SetStageChips();
                    CharSel_ClipGoto(0, 0, CHARSEL_CLIP_STAGE_CHIP, "fl_on_start");
                    CharSel_RequestStage();
                    fprintf(stderr, "map selector fixture: stage=%d index=%d count=%d row=%d col=%d\n",
                            wanted, j, gCharSel->stageCount, gCharSel->stage->row, gCharSel->stage->col);
                    fixtureSelected = 1;
                    fixtureTick = 0;
                    break;
                }
            }
            if (song && fixtureSelected) {
                for (j = 0; j < gCharSel->bgmCount; ++j) {
                    if (gCharSel->bgmIds[j] != atoi(song)) continue;
                    gCharSel->stage->bgm = gCharSel->stage->bgmPlaying = j;
                    fprintf(stderr, "map selector fixture: confirmed song=%d\n", atoi(song));
                    break;
                }
                if (j == gCharSel->bgmCount) exit(5);
            }
        }
        if (costumeOnly && gCharSel->side[0]->state == CHARSEL_ST_COLOR) {
            if (++costumeTick == 60) Port_TagUiCapture(21);
        } else if (gCharSel->flags & CHARSEL_STAGE_PHASE) {
            if (fixtureSelected && getenv("BT4_MAP_SELECTOR_SONG") && fixtureTick >= 150 &&
                !(gCharSel->flags & CHARSEL_LEAVING)) gPad[0].gamePressed = PADG_CROSS;
            if(fixtureSelected&&getenv("BT4_MAP_BROWSE_TEST")&&fixtureTick>=170&&(fixtureTick-170)%40==0){
                int step=(fixtureTick-170)/40;
                gPad[0].gameRepeat=step<10?2:step<20?1:step<40?4:8;
                if(step==60){fprintf(stderr,"map browse fixture: complete\n");exit(0);}
            }
            if (fixtureSelected && ++fixtureTick >= 150 && !fixtureShot) {
                Port_TagUiCapture(20);
                fixtureShot = 1;
            }
        } else if ((gCharSel->flash[0].flags & MFLASH_PAD) && ++fixtureTick % 30 == 0) {
            gPad[0].gamePressed = PADG_CROSS;
        }
    }
#endif

    if (!(gCharSel->flash[0].flags & MFLASH_PAD)) {
        return;
    }
    switch (gCharSel->players) {
    case 0:
    case 2:
        count = 1;
        break;
    case 1:
        count = 2;
        break;
    }
    if (!(gCharSel->flags & CHARSEL_STARTED)) {
#ifdef PORT
        if (sPortStageFirst != 1) /* (the map first: the name chips come in once the map is chosen, not over it) */
#endif
        for (i = 0; i < count; i++) {
            CharSel_ClipGoto(i + 1, i, CHARSEL_CLIP_CHIP, "fl_on_start");
        }
        gCharSel->flags |= CHARSEL_STARTED;
    }

#ifdef PORT
    if (sPortStageFirst == 1 && !(gCharSel->flags & CHARSEL_STAGE_PHASE)) { /* the map first: its reel as the screen is ready */
        Flash_GotoLabel(&gCharSel->flash[0], "fl_map", 1);
        IconWin_Open();
        CharSel_ClipGoto(0, 0, CHARSEL_CLIP_STAGE_CHIP, "fl_on_start");
        gCharSel->flags |= CHARSEL_STAGE_PHASE;
        gCharSel->stage->state = CHARSEL_ST_STAGE;
        gCharSel->faceMask = 1;
        sPortStageFirst = 3;
        return;
    }
    if (sPortStageFirst == 3 && (gCharSel->flags & CHARSEL_STAGE_PHASE) && gCharSel->stage->state == CHARSEL_ST_STAGE &&
        (gPad[0].gamePressed & 0x400)) { /* back from the first map: the screen is left */
        IconWin_Close();
        ColorFade_StartOut(0, 0, 0, 20);
        *running = 0;
        Snd_PlaySe(1, 2);
        return;
    }
#endif
    if (gCharSel->flags & CHARSEL_STAGE_PHASE) {
#ifdef PORT
        if (!Port_NetActive() && !Port_NetSession()) {
            if (gPad[0].repeat & PAD_LSTICK_UP) gPad[0].gameRepeat |= PADG_UP;
            if (gPad[0].repeat & PAD_LSTICK_DOWN) gPad[0].gameRepeat |= PADG_DOWN;
            if (gPad[0].repeat & PAD_LSTICK_LEFT) gPad[0].gameRepeat |= PADG_LEFT;
            if (gPad[0].repeat & PAD_LSTICK_RIGHT) gPad[0].gameRepeat |= PADG_RIGHT;
        }
#endif
        switch (gCharSel->stage->state) {
        case CHARSEL_ST_STAGE:
            if (gPad[0].gameRepeat & 1) {
                CharSel_ClipGoto(0, 0, CHARSEL_CLIP_STAGE_CHIP, "fl_off_start");
                StgGrid_MoveLeft(gCharSel->stageIds, &gCharSel->stage->col, gCharSel->stage->row);
                CharSel_ClipGoto(0, 0, CHARSEL_CLIP_STAGE_CHIP, "fl_on_start");
                if (gCharSel->stage->col != CHARSEL_STAGE_BGM_COL) {
                    gCharSel->stage->stage = gCharSel->stageIds[gCharSel->stage->col + gCharSel->stage->row * 6];
                    CharSel_RequestStage();
                }
                Snd_PlaySe(2, 0);
            } else if (gPad[0].gameRepeat & 2) {
                CharSel_ClipGoto(0, 0, CHARSEL_CLIP_STAGE_CHIP, "fl_off_start");
                StgGrid_MoveRight(gCharSel->stageIds, &gCharSel->stage->col, gCharSel->stage->row);
                CharSel_ClipGoto(0, 0, CHARSEL_CLIP_STAGE_CHIP, "fl_on_start");
                if (gCharSel->stage->col != CHARSEL_STAGE_BGM_COL) {
                    gCharSel->stage->stage = gCharSel->stageIds[gCharSel->stage->col + gCharSel->stage->row * 6];
                    CharSel_RequestStage();
                }
                Snd_PlaySe(2, 0);
            } else if ((gPad[0].gameRepeat & 8) && gCharSel->stage->col != CHARSEL_STAGE_BGM_COL) {
                if (gCharSel->stageRows < 2) {
                    return;
                }
                Flash_GotoLabel(&gCharSel->flash[0], "fl_reel_down", 1);
                gCharSel->stage->mask = 1;
                CharSel_ClipGoto(0, 0, CHARSEL_CLIP_STAGE_CHIP, "fl_off_start");
                StgGrid_MoveUp(gCharSel->stageIds, &gCharSel->stage->col, &gCharSel->stage->row, gCharSel->stageRows);
                CharSel_ClipGoto(0, 0, CHARSEL_CLIP_STAGE_CHIP, "fl_on_start");
                CharSel_SetStageChips();
                gCharSel->stage->stage = gCharSel->stageIds[gCharSel->stage->col + gCharSel->stage->row * 6];
                CharSel_RequestStage();
                Snd_PlaySe(2, 2);
            } else if ((gPad[0].gameRepeat & 4) && gCharSel->stage->col != CHARSEL_STAGE_BGM_COL) {
                if (gCharSel->stageRows < 2) {
                    return;
                }
                Flash_GotoLabel(&gCharSel->flash[0], "fl_reel_up", 1);
                gCharSel->stage->mask = 1;
                CharSel_ClipGoto(0, 0, CHARSEL_CLIP_STAGE_CHIP, "fl_off_start");
                StgGrid_MoveDown(gCharSel->stageIds, &gCharSel->stage->col, &gCharSel->stage->row, gCharSel->stageRows);
                CharSel_ClipGoto(0, 0, CHARSEL_CLIP_STAGE_CHIP, "fl_on_start");
                CharSel_SetStageChips();
                gCharSel->stage->stage = gCharSel->stageIds[gCharSel->stage->col + gCharSel->stage->row * 6];
                CharSel_RequestStage();
                Snd_PlaySe(2, 1);
            } else if (gPad[0].gamePressed & 0x200) {
                gCharSel->stage->mask = 0;
                CharSel_ClipGoto(0, 0, CHARSEL_CLIP_STAGE_CHIP, "fl_ok");
                if (gCharSel->stage->col == CHARSEL_STAGE_BGM_COL) {
                    Flash_GotoLabel(&gCharSel->flash[0], "fl_bgm", 1);
                    IconWin_SetIcon(1);
                    CharSel_ClipGoto(0, 0, CHARSEL_CLIP_NONE, "fl_on_start");
                    gCharSel->stage->bgm = gCharSel->stage->bgmPlaying;
                    gCharSel->stage->state = CHARSEL_ST_BGM;
#ifdef PORT
                } else if (sPortStageFirst == 3) {
                    /* the map first: kept, and on to the fighters, in front of it (the select's world made with it) */
                    sPortFirstRow = gCharSel->stage->row;
                    sPortFirstCol = gCharSel->stage->col;
                    sPortFirstStage = gCharSel->stage->stage;
                    PortCharSel_SetStage(sPortFirstStage);
                    gCharSel->flags &= ~CHARSEL_STAGE_PHASE;
                    Flash_GotoLabel(&gCharSel->flash[0], "fl_map_cansel", 1);
                    IconWin_Close();
                    CharSel_ClipGoto(0, 0, CHARSEL_CLIP_STAGE_CHIP, "fl_off_start");
                    gCharSel->faceMask = 0;
                    sPortStageFirst = 2;
                    {   /* the name chips held back while the map was chosen: in now, for the fighters */
                        s32 q;

                        for (q = 0; q < count; q++) {
                            CharSel_ClipGoto(q + 1, q, CHARSEL_CLIP_CHIP, "fl_on_start");
                        }
                    }
#endif
                } else {
                    Flash_GotoLabel(&gCharSel->flash[0], "fl_vs", 1);
                    IconWin_Close();
                    gCharSel->faceMask = 0;
                    gCharSel->flags |= CHARSEL_LEAVING;
                    gCharSel->flags |= CHARSEL_FLAG10;
                    gCharSel->timer = 60;
                }
                Snd_PlaySe(1, 1);
            } else if (gPad[0].gamePressed & 0x400) {
                gCharSel->stage->mask = 0;
                gCharSel->flags ^= CHARSEL_STAGE_PHASE;
                Flash_GotoLabel(&gCharSel->flash[0], "fl_map_cansel", 1);
                IconWin_Close();
                CharSel_ClipGoto(0, 0, CHARSEL_CLIP_STAGE_CHIP, "fl_off_start");
                if (gCharSel->players != 1) {
                    Flash_GotoLabel(&gCharSel->flash[2], "fl_in", 1);
                    if (gCharSel->side[1]->flags & CHARSEL_SIDE_FORMS) {
                        CharSel_ClipGoto(2, 1, CHARSEL_CLIP_FORM_CHIP, "fl_on_start");
                        gCharSel->side[1]->state = CHARSEL_ST_FORM;
                    } else if (gCharSel->side[1]->flags & CHARSEL_SIDE_CUSTOM) {
                        CharSel_ClipGoto(2, 1, CHARSEL_CLIP_CUSTOM_CHIP, "fl_on_start");
                        gCharSel->side[1]->state = CHARSEL_ST_FORM;
                    } else {
                        CharSel_ClipGoto(2, 1, CHARSEL_CLIP_CHIP, "fl_on_start");
                        gCharSel->side[1]->state = CHARSEL_ST_GRID;
                    }
                } else {
                    for (j = 0; j < CHARSEL_SIDES; j++) {
                        Flash_GotoLabel(&gCharSel->flash[1 + j], "fl_in", 1);
                        if (gCharSel->side[j]->flags & CHARSEL_SIDE_FORMS) {
                            CharSel_ClipGoto(j + 1, j, CHARSEL_CLIP_FORM_CHIP, "fl_on_start");
                            gCharSel->side[j]->state = CHARSEL_ST_FORM;
                        } else if (gCharSel->side[j]->flags & CHARSEL_SIDE_CUSTOM) {
                            /* original: goes back to the form state, not to CHARSEL_ST_CUSTOM */
                            CharSel_ClipGoto(j + 1, j, CHARSEL_CLIP_CUSTOM_CHIP, "fl_on_start");
                            gCharSel->side[j]->state = CHARSEL_ST_FORM;
                        } else {
                            CharSel_ClipGoto(j + 1, j, CHARSEL_CLIP_CHIP, "fl_on_start");
                            gCharSel->side[j]->state = CHARSEL_ST_GRID;
#ifdef PORT
                            /* Returning from the map unconfirms the pick and shows the random tile again. */
                            CharSelSide *side = gCharSel->side[j];
                            if (Port_NetSession() &&
                                gCharSel->cells[j][side->col + side->row * MCHR_COLS].id == MCHR_RANDOM &&
                                side->chara != MCHR_RANDOM) {
                                side->chara = MCHR_RANDOM;
                                CharSel_RequestFace(j);
                            }
#endif
                        }
                    }
                }
                Snd_PlaySe(1, 2);
            }
            break;
        case CHARSEL_ST_BGM:
            if (gPad[0].gameRepeat & 8) {
                gCharSel->stage->bgm--;
                if (gCharSel->stage->bgm < 0) {
                    gCharSel->stage->bgm = gCharSel->bgmCount - 1;
                }
                Snd_PlaySe(1, 0);
            } else if (gPad[0].gameRepeat & 4) {
                gCharSel->stage->bgm++;
                if (gCharSel->stage->bgm > gCharSel->bgmCount - 1) {
                    gCharSel->stage->bgm = 0;
                }
                Snd_PlaySe(1, 0);
            } else if (gPad[0].gamePressed & 0x200) {
                if (gCharSel->bgmIds[gCharSel->stage->bgm] != CHARSEL_BGM_LOCKED) {
                    Flash_GotoLabel(&gCharSel->flash[0], "fl_bgm_cansel", 1);
                    IconWin_SetIcon(0);
                    CharSel_ClipGoto(0, 0, CHARSEL_CLIP_NONE, "fl_off_start");
                    CharSel_ClipGoto(0, 0, CHARSEL_CLIP_STAGE_CHIP, "fl_on_start");
                    gCharSel->stage->bgmPlaying = gCharSel->stage->bgm;
                    if (gCharSel->bgmIds[gCharSel->stage->bgmPlaying] != CHARSEL_BGM_RANDOM) {
                        Bgm_Play(CHARSEL_BGM_FILE(gCharSel->bgmIds[gCharSel->stage->bgmPlaying]));
                    }
                    gCharSel->stage->state = CHARSEL_ST_STAGE;
                    Snd_PlaySe(1, 1);
                } else {
                    Snd_PlaySe(1, 7);
                }
            } else if (gPad[0].gamePressed & 0x400) {
                Flash_GotoLabel(&gCharSel->flash[0], "fl_bgm_cansel", 1);
                IconWin_SetIcon(0);
                CharSel_ClipGoto(0, 0, CHARSEL_CLIP_NONE, "fl_off_start");
                CharSel_ClipGoto(0, 0, CHARSEL_CLIP_STAGE_CHIP, "fl_on_start");
                gCharSel->stage->bgm = gCharSel->stage->bgmPlaying;
                gCharSel->stage->state = CHARSEL_ST_STAGE;
                Snd_PlaySe(1, 2);
            }
            break;
        }
    } else {
#ifdef PORT
    const s32 rankedPicks = CharSel_RankedPicks(count);
    const s32 rankedClock = Port_NetSession() && Port_NetRankedSelectTimer();
    if (rankedClock && sRankedSelectFrames > 0) --sRankedSelectFrames;
    if (PortCharSel_Shown(0)) {
        PortCharSel_Touch();
    }
#endif
    for (i = 0; i < count; i++) {
#ifdef PORT
        if (rankedPicks) {
            gPad[i].gameRepeat = 0;
            gPad[i].gamePressed = PADG_CROSS;
        }
        if (rankedClock && !sRankedSelectFrames) {
            if (CS_SIDE->state == CHARSEL_ST_GRID &&
                (!ChrGrid_IsSelectable(gCharSel->cells[CS_N], CS_SIDE->col + CS_SIDE->row * MCHR_COLS) ||
                 CS_CELL.id == MCHR_CUSTOM || CS_CELL.id == MCHR_ZW)) {
                for (s32 n = 0; n < gCharSel->cellCount[CS_N]; ++n) {
                    if (gCharSel->cells[CS_N][n].id != MCHR_RANDOM) continue;
                    CS_SIDE->row = n / MCHR_COLS;
                    CS_SIDE->col = n % MCHR_COLS;
                    CharSel_SetRowChips(CS_N);
                    CS_SIDE->chara = CS_SIDE->chip[CS_SIDE->col];
                    break;
                }
            }
            gPad[i].gameRepeat = 0;
            gPad[i].gamePressed = CS_SIDE->state == CHARSEL_ST_ITEMS ||
                CS_SIDE->state == CHARSEL_ST_ITEMINFO ? PADG_TRIANGLE :
                CS_SIDE->state == CHARSEL_ST_DONE ? 0 : PADG_CROSS;
        }
#endif
        if (gCharSel->side[CS_N ^ 1]->flags & CHARSEL_SIDE_ITEMS) {
            continue;
        }
        switch (CS_SIDE->state) {
        case CHARSEL_ST_GRID:
#ifdef PORT
            if (!PortZw_OnTile(CS_N)) {
                gPortSelSkin[CS_N] = 0;
            }
            /* PC: the CUSTOM tile opens the custom characters' reel, as a fighter opens into its forms */
            if ((gPad[i].gamePressed & 0x200) && CS_CELL.id == MCHR_ZW && sZwRoster[CS_N].count > 0) {
                sZwRow[CS_N] = 0;
                sZwCol[CS_N] = 0;
                sZwPick[CS_N] = 0;
                CS_SIDE->customCol = 0;
                Flash_GotoLabel(CS_REEL, "fl_form", 1);
                CS_SIDE->mask = 1;
                CharSel_ClipGoto(CS_N + 1, CS_N, CHARSEL_CLIP_CHIP, "fl_off_start");
                CharSel_ClipGoto(CS_N + 1, CS_N, CHARSEL_CLIP_CUSTOM_CHIP, "fl_on_start");
                PortZw_SetChips(CS_N, 0);
                PortZw_Hover(CS_N, 0);
                CS_SIDE->state = PORT_ST_ZW;
                Snd_PlaySe(2, 0x29);
                break;
            }
#endif
            if (gPad[i].gameRepeat & 1) {
                CharSel_ClipGoto(CS_N + 1, CS_N, CHARSEL_CLIP_CHIP, "fl_off_start");
                ChrGrid_MoveLeft(gCharSel->cells[CS_N], &CS_SIDE->col, CS_SIDE->row);
                CharSel_ClipGoto(CS_N + 1, CS_N, CHARSEL_CLIP_CHIP, "fl_on_start");
                CS_SIDE->chara = CS_SIDE->chip[CS_SIDE->col];
                CharSel_RequestFace(CS_N);
                Snd_PlaySe(2, 0);
            } else if (gPad[i].gameRepeat & 2) {
                CharSel_ClipGoto(CS_N + 1, CS_N, CHARSEL_CLIP_CHIP, "fl_off_start");
                ChrGrid_MoveRight(gCharSel->cells[CS_N], &CS_SIDE->col, CS_SIDE->row);
                CharSel_ClipGoto(CS_N + 1, CS_N, CHARSEL_CLIP_CHIP, "fl_on_start");
                CS_SIDE->chara = CS_SIDE->chip[CS_SIDE->col];
                CharSel_RequestFace(CS_N);
                Snd_PlaySe(2, 0);
            } else if (gPad[i].gameRepeat & 8) {
                if (gCharSel->rows[CS_N] < 2) {
                    continue;
                }
                Flash_GotoLabel(CS_REEL, "fl_reel_down", 1);
                CS_SIDE->mask = 1;
                CharSel_ClipGoto(CS_N + 1, CS_N, CHARSEL_CLIP_CHIP, "fl_off_start");
                ChrGrid_MoveUp(gCharSel->cells[CS_N], &CS_SIDE->col, &CS_SIDE->row, gCharSel->rows[CS_N]);
                CharSel_ClipGoto(CS_N + 1, CS_N, CHARSEL_CLIP_CHIP, "fl_on_start");
                CharSel_SetRowChips(CS_N);
                CS_SIDE->chara = CS_SIDE->chip[CS_SIDE->col];
                CharSel_RequestFace(CS_N);
                Snd_PlaySe(2, 2);
            } else if (gPad[i].gameRepeat & 4) {
                if (gCharSel->rows[CS_N] < 2) {
                    continue;
                }
                Flash_GotoLabel(CS_REEL, "fl_reel_up", 1);
                CS_SIDE->mask = 1;
                CharSel_ClipGoto(CS_N + 1, CS_N, CHARSEL_CLIP_CHIP, "fl_off_start");
                ChrGrid_MoveDown(gCharSel->cells[CS_N], &CS_SIDE->col, &CS_SIDE->row, gCharSel->rows[CS_N]);
                CharSel_ClipGoto(CS_N + 1, CS_N, CHARSEL_CLIP_CHIP, "fl_on_start");
                CharSel_SetRowChips(CS_N);
                CS_SIDE->chara = CS_SIDE->chip[CS_SIDE->col];
                CharSel_RequestFace(CS_N);
                Snd_PlaySe(2, 1);
            } else if (gPad[i].gamePressed & 0x200) {
                if (CS_CELL.id == MCHR_RANDOM) {
                    Flash_GotoLabel(CS_PLATE, "fl_custom_in", 1);
                    CharSel_ClipGoto(CS_N + 1, CS_N, CHARSEL_CLIP_CHIP, "fl_ok");
                    gCharSel->customRows[CS_N] = 4;
                    gCharSel->colorCount[CS_N] = 2;
                    if (!(CS_SIDE->colorPlate < gCharSel->colorCount[CS_N])) {
                        CS_SIDE->colorPlate = 0;
                    }
                    CharSel_ClipGoto(CS_N + 3, CS_N, CHARSEL_CLIP_CUSTOM_PLATE, "fl_on_start");
                    CS_SIDE->state = CHARSEL_ST_ITEMSET;
                    Snd_PlaySe(1, 1);
                } else if (CS_CELL.id == MCHR_CUSTOM) {
                    if (gCharSel->customCount[CS_N] != 0) {
                        ChrGrid_FixCursor(gCharSel->custom[CS_N], &CS_SIDE->customCol, &CS_SIDE->customRow, 2);
                        CS_SIDE->flags |= CHARSEL_SIDE_CUSTOM;
                        Flash_GotoLabel(CS_REEL, "fl_form", 1);
                        CS_SIDE->mask = 1;
                        CharSel_ClipGoto(CS_N + 1, CS_N, CHARSEL_CLIP_CHIP, "fl_off_start");
                        CharSel_ClipGoto(CS_N + 1, CS_N, CHARSEL_CLIP_CUSTOM_CHIP, "fl_on_start");
                        CharSel_SetCustomChips(CS_N);
                        CS_SIDE->chara = CS_SIDE->chip[CS_SIDE->customCol];
                        CharSel_RequestFace(CS_N);
                        CS_SIDE->state = CHARSEL_ST_CUSTOM;
                        Snd_PlaySe(2, 0x29);
                    } else {
                        Snd_PlaySe(1, 7);
                    }
                } else if (CS_CELL.formCount != 0) {
                    CS_SIDE->flags |= CHARSEL_SIDE_FORMS;
                    if (!(CS_SIDE->form < CS_CELL.formCount)) {
                        CS_SIDE->form = 0;
                    }
                    Flash_GotoLabel(CS_REEL, "fl_form", 1);
                    CS_SIDE->mask = 1;
                    CharSel_ClipGoto(CS_N + 1, CS_N, CHARSEL_CLIP_CHIP, "fl_off_start");
                    CharSel_ClipGoto(CS_N + 1, CS_N, CHARSEL_CLIP_FORM_CHIP, "fl_on_start");
                    CharSel_SetCellFormChips(CS_N);
                    CS_SIDE->chara = CS_SIDE->chip[CS_SIDE->form];
                    CharSel_RequestFace(CS_N);
                    CS_SIDE->state = CHARSEL_ST_FORM;
                    Snd_PlaySe(2, 0x29);
                } else {
                    Flash_GotoLabel(CS_PLATE, "fl_custom_in", 1);
                    CharSel_ClipGoto(CS_N + 1, CS_N, CHARSEL_CLIP_CHIP, "fl_ok");
                    gCharSel->customRows[CS_N] = 4;
                    gCharSel->colorCount[CS_N] = ChrTbl_WrapCostumeForSide(CS_N, CS_SIDE->chara, &CS_SIDE->colorPlate);
                    CharSel_ClipGoto(CS_N + 3, CS_N, CHARSEL_CLIP_CUSTOM_PLATE, "fl_on_start");
                    CS_SIDE->state = CHARSEL_ST_ITEMSET;
                    Snd_PlaySe(1, 1);
                }
            } else if (gPad[i].gamePressed & 0x400) {
                s32 turn;

                if (gCharSel->players != 1 && (turn = gCharSel->turn) != 0) {
                    if (turn == 1) {
                        CharSel_ClipGoto(i + 2, i + turn, CHARSEL_CLIP_CHIP, "fl_off_start");
                        gCharSel->turn = 0;
                        Flash_GotoLabel(CS_REEL, "fl_in", 1);
                        if (CS_SIDE->flags & CHARSEL_SIDE_FORMS) {
                            CharSel_ClipGoto(CS_N + 1, CS_N, CHARSEL_CLIP_FORM_CHIP, "fl_on_start");
                            CS_SIDE->state = turn; /* CHARSEL_ST_FORM */
                        } else if (CS_SIDE->flags & CHARSEL_SIDE_CUSTOM) {
                            CharSel_ClipGoto(CS_N + 1, CS_N, CHARSEL_CLIP_CUSTOM_CHIP, "fl_on_start");
                            CS_SIDE->state = CHARSEL_ST_CUSTOM;
                        } else {
                            CharSel_ClipGoto(CS_N + 1, CS_N, CHARSEL_CLIP_CHIP, "fl_on_start");
                            CS_SIDE->state = CHARSEL_ST_GRID;
                        }
                    }
                } else {
#ifdef PORT
                    if (CharSel_PortLobbyHold(i)) { /* a lobby's match: only its owner leaves the select */
                        Snd_PlaySe(1, 2);
                        break;
                    }
                    if (sPortStageFirst == 2) { /* the map was chosen first: back to it, not out of the screen */
                        sPortStageFirst = 1;
                        Snd_PlaySe(1, 2);
                        break;
                    }
#endif
                    ColorFade_StartOut(0, 0, 0, 20);
                    *running = 0;
                }
                Snd_PlaySe(1, 2);
            }
            break;

        case CHARSEL_ST_FORM:
            if (gPad[i].gameRepeat & 1) {
                CharSel_ClipGoto(CS_N + 1, CS_N, CHARSEL_CLIP_FORM_CHIP, "fl_off_start");
                ChrGrid_PrevForm(CS_SIDE->chip, &CS_SIDE->form);
                CharSel_ClipGoto(CS_N + 1, CS_N, CHARSEL_CLIP_FORM_CHIP, "fl_on_start");
                CS_SIDE->chara = CS_SIDE->chip[CS_SIDE->form];
                CharSel_RequestFace(CS_N);
                Snd_PlaySe(2, 0);
            } else if (gPad[i].gameRepeat & 2) {
                CharSel_ClipGoto(CS_N + 1, CS_N, CHARSEL_CLIP_FORM_CHIP, "fl_off_start");
                ChrGrid_NextForm(CS_SIDE->chip, &CS_SIDE->form);
                CharSel_ClipGoto(CS_N + 1, CS_N, CHARSEL_CLIP_FORM_CHIP, "fl_on_start");
                CS_SIDE->chara = CS_SIDE->chip[CS_SIDE->form];
                CharSel_RequestFace(CS_N);
                Snd_PlaySe(2, 0);
#ifdef PORT
            } else if ((gPad[i].gameRepeat & 0xC) && CharSel_PortFormRow(CS_N)) {
                Snd_PlaySe(2, 0);
#endif
            } else if (gPad[i].gamePressed & 0x200) {
                Flash_GotoLabel(CS_PLATE, "fl_custom_in", 1);
                CharSel_ClipGoto(CS_N + 1, CS_N, CHARSEL_CLIP_FORM_CHIP, "fl_ok");
                if (CS_SIDE->flags & CHARSEL_SIDE_CUSTOM) {
                    gCharSel->customRows[CS_N] = 2;
                    if (!(CS_SIDE->customPlate < gCharSel->customRows[CS_N])) {
                        CS_SIDE->customPlate = 0;
                    }
                } else {
                    gCharSel->customRows[CS_N] = 4;
                }
                CharSel_ClipGoto(CS_N + 3, CS_N, CHARSEL_CLIP_CUSTOM_PLATE, "fl_on_start");
                gCharSel->colorCount[CS_N] = ChrTbl_WrapCostumeForSide(CS_N, CS_SIDE->chara, &CS_SIDE->colorPlate);
                CS_SIDE->state = CHARSEL_ST_ITEMSET;
                Snd_PlaySe(1, 1);
            } else if (gPad[i].gamePressed & 0x400) {
                CS_SIDE->flags ^= CHARSEL_SIDE_FORMS;
                Flash_GotoLabel(CS_REEL, "fl_form", 1);
                CS_SIDE->mask = 1;
                if (CS_SIDE->flags & CHARSEL_SIDE_CUSTOM) {
                    CharSel_ClipGoto(CS_N + 1, CS_N, CHARSEL_CLIP_FORM_CHIP, "fl_off_start");
                    CharSel_ClipGoto(CS_N + 1, CS_N, CHARSEL_CLIP_CUSTOM_CHIP, "fl_on_start");
                    CharSel_SetCustomChips(CS_N);
                    CS_SIDE->chara = CS_SIDE->chip[CS_SIDE->customCol];
                    CharSel_RequestFace(CS_N);
                    CS_SIDE->state = CHARSEL_ST_CUSTOM;
                } else {
                    CharSel_ClipGoto(CS_N + 1, CS_N, CHARSEL_CLIP_FORM_CHIP, "fl_off_start");
                    CharSel_ClipGoto(CS_N + 1, CS_N, CHARSEL_CLIP_CHIP, "fl_on_start");
                    CharSel_SetRowChips(CS_N);
                    CS_SIDE->chara = CS_SIDE->chip[CS_SIDE->col];
                    CharSel_RequestFace(CS_N);
                    CS_SIDE->state = CHARSEL_ST_GRID;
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
            case CHARSEL_ST_ITEMSET:
            if (gPad[i].gameRepeat & (R6_SETS ? 9 : 8)) {
                CharSel_ClipGoto(CS_N + 3, CS_N, CHARSEL_CLIP_CUSTOM_PLATE, "fl_off_start");
                CS_SIDE->customPlate--;
                if (CS_SIDE->customPlate < 0) {
                    CS_SIDE->customPlate = gCharSel->customRows[CS_N] - 1;
                }
                CharSel_ClipGoto(CS_N + 3, CS_N, CHARSEL_CLIP_CUSTOM_PLATE, "fl_on_start");
                Snd_PlaySe(1, 0);
            } else if (gPad[i].gameRepeat & (R6_SETS ? 6 : 4)) {
                CharSel_ClipGoto(CS_N + 3, CS_N, CHARSEL_CLIP_CUSTOM_PLATE, "fl_off_start");
                CS_SIDE->customPlate++;
                if (!(CS_SIDE->customPlate < gCharSel->customRows[CS_N])) {
                    CS_SIDE->customPlate = 0;
                }
                CharSel_ClipGoto(CS_N + 3, CS_N, CHARSEL_CLIP_CUSTOM_PLATE, "fl_on_start");
                Snd_PlaySe(1, 0);
            } else {
                    u32 pressed = gPad[i].gamePressed;

                    if (R6_SETS ? (pressed & 0x800) : CS_N == 0 ? (pressed & 2) : (pressed & 1)) {
                    /* towards the middle of the screen: look at the item set */
                    if (CS_SIDE->customPlate <= 0) {
                        continue;
                    }
                    if (CS_CELL.id == MCHR_RANDOM) {
                        continue;
                    }
                    CharSel_ClipGoto(CS_N + 3, CS_N, CHARSEL_CLIP_CUSTOM_PLATE, "fl_ok");
                    if (CS_CELL.id == MCHR_CUSTOM) {
                        ItemPanel_SetChara(CS_N, CS_SIDE->chara, CS_SIDE->customCol + CS_SIDE->customRow * 7, 0, 1);
                    } else {
                        ItemPanel_SetChara(CS_N, CS_SIDE->chara, CS_SIDE->col + CS_SIDE->row * 7, CS_SIDE->customPlate - 1, 0);
                    }
                    ItemPanel_Show(CS_N);
                    CS_SIDE->flags |= CHARSEL_SIDE_ITEMS;
                    CS_SIDE->state = CHARSEL_ST_ITEMS;
                } else if (gPad[i].gamePressed & 0x200) {
                    Flash_GotoLabel(CS_PLATE, "fl_color_in", 1);
                    CharSel_ClipGoto(CS_N + 3, CS_N, CHARSEL_CLIP_CUSTOM_PLATE, "fl_ok");
                    CharSel_ClipGoto(CS_N + 3, CS_N, CHARSEL_CLIP_COLOR_PLATE, "fl_on_start");
                    CS_SIDE->state = CHARSEL_ST_COLOR;
                    Snd_PlaySe(1, 1);
                } else if (gPad[i].gamePressed & 0x400) {
                    Flash_GotoLabel(CS_PLATE, "fl_custom_cansel", 1);
                    CharSel_ClipGoto(CS_N + 3, CS_N, CHARSEL_CLIP_CUSTOM_PLATE, "fl_off_start");
#ifdef PORT
                    if (sZwSel[CS_N] >= 0) { /* (a custom character: back to the reel) */
                        CharSel_ClipGoto(CS_N + 1, CS_N, sZwClip[CS_N], "fl_on_start");
                        CS_SIDE->state = sZwFrom[CS_N];
                        sZwSel[CS_N] = -1;
                        PortZw_Hover(CS_N, CS_SIDE->state == PORT_ST_ZWFORM);
                    } else
#endif
                    if (CS_SIDE->flags & CHARSEL_SIDE_FORMS) {
                        CharSel_ClipGoto(CS_N + 1, CS_N, CHARSEL_CLIP_FORM_CHIP, "fl_on_start");
                        CS_SIDE->state = CHARSEL_ST_FORM;
                    } else if (CS_SIDE->flags & CHARSEL_SIDE_CUSTOM) {
                        CharSel_ClipGoto(CS_N + 1, CS_N, CHARSEL_CLIP_CUSTOM_CHIP, "fl_on_start");
                        CS_SIDE->state = CHARSEL_ST_CUSTOM;
                    } else {
                        CharSel_ClipGoto(CS_N + 1, CS_N, CHARSEL_CLIP_CHIP, "fl_on_start");
                        CS_SIDE->state = CHARSEL_ST_GRID;
                    }
                    Snd_PlaySe(1, 2);
                }
            }
            break;

        case CHARSEL_ST_ITEMS:
            r = ItemPanel_Input(CS_N, i);
            if (r > 0) {
                ItemHelp_Open();
                gCharSel->itemInfo = r - 1;
                CS_SIDE->state = CHARSEL_ST_ITEMINFO;
            } else if (r < 0) {
                ItemPanel_Hide(CS_N);
                CS_SIDE->flags &= ~CHARSEL_SIDE_ITEMS;
                CharSel_ClipGoto(CS_N + 3, CS_N, CHARSEL_CLIP_CUSTOM_PLATE, "fl_on_start");
                CS_SIDE->state = CHARSEL_ST_ITEMSET;
            }
            break;

        case CHARSEL_ST_ITEMINFO:
            if (gPad[i].gamePressed & 0x600) {
                ItemHelp_Close();
                CS_SIDE->state = CHARSEL_ST_ITEMS;
                Snd_PlaySe(1, 2);
            }
            break;

        case CHARSEL_ST_COLOR:
#ifdef PORT
            if((gPad[i].gamePressed & 0x800) && (unsigned)CS_N<2 ){
                outfitDamage[CS_N]^=1; Snd_PlaySe(1,0);break;
            }
#endif
            if (gPad[i].gameRepeat & 1) {
                CharSel_ClipGoto(CS_N + 3, CS_N, CHARSEL_CLIP_COLOR_PLATE, "fl_off_start");
                
#ifdef PORT
                    CS_SIDE->colorPlate=Bt4_Cycle(sZwSel[CS_N]<0?CS_SIDE->chara:-1,CS_SIDE->colorPlate,gCharSel->colorCount[CS_N],-1);
#else
                    CS_SIDE->colorPlate--;
                if (CS_SIDE->colorPlate < 0) {
                    CS_SIDE->colorPlate = gCharSel->colorCount[CS_N] - 1;
                }
#endif
                CharSel_ClipGoto(CS_N + 3, CS_N, CHARSEL_CLIP_COLOR_PLATE, "fl_on_start");
#ifdef PORT
                if (sZwSel[CS_N] >= 0) { /* (a custom character's costume: its portrait) */
                    gPortSelSkin[CS_N] = PORT_SKIN_CODE(sZwSel[CS_N], CS_SIDE->colorPlate);
                    CharSel_RequestFace(CS_N);
                }
#endif
                Snd_PlaySe(1, 0);
            } else if (gPad[i].gameRepeat & 2) {
                CharSel_ClipGoto(CS_N + 3, CS_N, CHARSEL_CLIP_COLOR_PLATE, "fl_off_start");
                
#ifdef PORT
                    CS_SIDE->colorPlate=Bt4_Cycle(sZwSel[CS_N]<0?CS_SIDE->chara:-1,CS_SIDE->colorPlate,gCharSel->colorCount[CS_N],1);
#else
                    CS_SIDE->colorPlate++;
                if (!(CS_SIDE->colorPlate < gCharSel->colorCount[CS_N])) {
                    CS_SIDE->colorPlate = 0;
                }
#endif
                CharSel_ClipGoto(CS_N + 3, CS_N, CHARSEL_CLIP_COLOR_PLATE, "fl_on_start");
#ifdef PORT
                if (sZwSel[CS_N] >= 0) {
                    gPortSelSkin[CS_N] = PORT_SKIN_CODE(sZwSel[CS_N], CS_SIDE->colorPlate);
                    CharSel_RequestFace(CS_N);
                }
#endif
                Snd_PlaySe(1, 0);
            } else if (gPad[i].gamePressed & 0x200) {
                CS_SIDE->mask = 0;
                Flash_GotoLabel(CS_PLATE, "fl_color_ok", 1);
                Flash_GotoLabel(CS_REEL, "fl_out", 1);
                CharSel_ClipGoto(CS_N + 3, CS_N, CHARSEL_CLIP_COLOR_PLATE, "fl_ok");
                CharSel_ClipGoto(CS_N + 3, CS_N, CHARSEL_CLIP_CUSTOM_PLATE, "fl_off_start");
                if (CS_SIDE->flags & CHARSEL_SIDE_FORMS) {
                    CS_SIDE->picked = CS_SIDE->chip[CS_SIDE->form];
                    if (CS_SIDE->customPlate != 0) {
                        if (CS_CELL.id == MCHR_CUSTOM) {
                            CS_SIDE->items = CSSAVE->rec[CS_SIDE->customCol + CS_SIDE->customRow * 7].items;
                        } else {
                            CS_SIDE->items = CSSAVE->custom[CS_SIDE->col + CS_SIDE->row * 7].set[CS_SIDE->customPlate - 1];
                        }
                    } else {
                        memset(&CS_SIDE->items, 0, 0x10);
                    }
                    CharSel_ClipGoto(CS_N + 1, CS_N, CHARSEL_CLIP_FORM_CHIP, "fl_off_start");
                } else if (CS_SIDE->flags & CHARSEL_SIDE_CUSTOM) {
                    CS_SIDE->picked = CS_SIDE->chip[CS_SIDE->customCol];
                    if (CS_SIDE->customPlate != 0) {
                        CS_SIDE->items = CSSAVE->rec[CS_SIDE->customCol + CS_SIDE->customRow * 7].items;
                    } else {
                        memset(&CS_SIDE->items, 0, 0x10);
                    }
                    CharSel_ClipGoto(CS_N + 1, CS_N, CHARSEL_CLIP_CUSTOM_CHIP, "fl_off_start");
                } else {
                    if (CS_CELL.id == MCHR_RANDOM) {
#ifdef PORT
                        chara = ChrGrid_Random(gCharSel->cells[CS_N], gCharSel->masterCount[CS_N], CS_N, NULL, &n);
                        if (chara < 0) {
                            Snd_PlaySe(1, 7);
                            continue;
                        }
#else
                        /* the random cell: draw a cell that is a character, then one of its forms */
                        for (;;) {
                            n = Rand_Range(gCharSel->masterCount[CS_N]);
                            id = gCharSel->cells[CS_N][n].id;
                            if (id < MCHR_RANDOM) {
                                chara = id;
                                break;
                            }
                        }
                        if (gCharSel->cells[CS_N][n].formCount != 0) {
                            chara = gCharSel->cells[CS_N][n].form[Rand_Range(gCharSel->cells[CS_N][n].formCount)];
                        }
#endif
                        CS_SIDE->picked = chara;
#ifdef PORT
                        if (Port_NetSession()) {
                            CS_SIDE->chara = chara;
                            CS_SIDE->randomRevealFrames = CHARSEL_RANDOM_REVEAL_FRAMES;
                            CharSel_RequestFace(CS_N);
                        }
#endif
                    } else {
                        /* The reel can still contain the previous row or form. */
                        CS_SIDE->picked = CS_CELL.id;
                        n = CS_SIDE->col + CS_SIDE->row * 7;
                    }
                    if (CS_SIDE->customPlate != 0) {
                        CS_SIDE->items = CSSAVE->custom[n].set[CS_SIDE->customPlate - 1];
                    } else {
                        memset(&CS_SIDE->items, 0, 0x10);
                    }
                    CharSel_ClipGoto(CS_N + 1, CS_N, CHARSEL_CLIP_CHIP, "fl_off_start");
                }
#ifdef PORT
                if (sZwSel[CS_N] >= 0) { /* a custom character: it, in its costume, with the capsules chosen (the tile's sets) */
                    s32 chara = Port_SkinChara(sZwSel[CS_N]);

                    CS_SIDE->picked = chara >= 0 && chara < 250 && (chara < MCHR_RANDOM || chara > MCHR_EMPTY) ? chara : 0;
                    CS_SIDE->chara = CS_SIDE->picked;
                    CS_SIDE->colorPlate = PORT_SKIN_CODE(sZwSel[CS_N], CS_SIDE->colorPlate);
                    gPortSelSkin[CS_N] = CS_SIDE->colorPlate;
                    if (getenv("BT4_RENDER_TEST") && getenv("BT4_ZW_TEST_DUEL")) {
                        fprintf(stderr, "BT4 Z Warriors: duel side %d picked custom fighter %d\n", CS_N, chara);
                    }
                    CharSel_ClipGoto(CS_N + 1, CS_N, sZwClip[CS_N], "fl_off_start");
                    sZwSel[CS_N] = -1;
                }
#endif
                CS_SIDE->state = CHARSEL_ST_DONE;
                if (gCharSel->players != 1 && gCharSel->turn == 0) {
                    /* one pad: now choose for the other side */
                    gCharSel->turn = 1;
                    CharSel_ClipGoto(CS_N + 1, CS_N, CHARSEL_CLIP_CHIP, "fl_on_start");
                    CS_SIDE->state = CHARSEL_ST_GRID;
                }
                Snd_PlaySe(1, 1);
            } else if (gPad[i].gamePressed & 0x400) {
                Flash_GotoLabel(CS_PLATE, "fl_color_cansel", 1);
                CharSel_ClipGoto(CS_N + 3, CS_N, CHARSEL_CLIP_COLOR_PLATE, "fl_off_start");
                CharSel_ClipGoto(CS_N + 3, CS_N, CHARSEL_CLIP_CUSTOM_PLATE, "fl_on_start");
                CS_SIDE->state = CHARSEL_ST_ITEMSET;
                Snd_PlaySe(1, 2);
            }
            break;

#ifdef PORT
        case PORT_ST_ZW: /* the custom characters' reel */
        case PORT_ST_ZWFORM: { /* one's forms */
            s32 forms = CS_SIDE->state == PORT_ST_ZWFORM;
            s32 at = sZwRow[CS_N] * 7 + sZwCol[CS_N];
            s32 clip = forms ? CHARSEL_CLIP_FORM_CHIP : CHARSEL_CLIP_CUSTOM_CHIP;
            s32 rows = (sZwRoster[CS_N].count + 6) / 7;

            CS_SIDE->customCol = sZwCol[CS_N]; /* (the reel's cursor: the game's clip of the chip is found by these) */
            CS_SIDE->form = sZwPick[CS_N];
            if (gPad[i].gameRepeat & 3) { /* along the row (or the forms) */
                s32 len = forms && at < sZwRoster[CS_N].count ? sZwRoster[CS_N].forms[at] : PortZw_RowLen(CS_N, sZwRow[CS_N]);
                s32 *c = forms ? &sZwPick[CS_N] : &sZwCol[CS_N];

                if (len > 1) {
                    CharSel_ClipGoto(CS_N + 1, CS_N, clip, "fl_off_start");
                    *c = (*c + ((gPad[i].gameRepeat & 1) ? len - 1 : 1)) % len;
                    CS_SIDE->customCol = sZwCol[CS_N];
                    CS_SIDE->form = sZwPick[CS_N];
                    CharSel_ClipGoto(CS_N + 1, CS_N, clip, "fl_on_start");
                    PortZw_Hover(CS_N, forms);
                    Snd_PlaySe(2, 0);
                }
            } else if (!forms && (gPad[i].gameRepeat & 0xC) && rows > 1) { /* another row */
                s32 up = (gPad[i].gameRepeat & 8) != 0;

                Flash_GotoLabel(CS_REEL, up ? "fl_reel_down" : "fl_reel_up", 1);
                CS_SIDE->mask = 1;
                CharSel_ClipGoto(CS_N + 1, CS_N, clip, "fl_off_start");
                sZwRow[CS_N] = (sZwRow[CS_N] + (up ? rows - 1 : 1)) % rows;
                if (sZwCol[CS_N] >= PortZw_RowLen(CS_N, sZwRow[CS_N])) {
                    sZwCol[CS_N] = PortZw_RowLen(CS_N, sZwRow[CS_N]) - 1;
                }
                CS_SIDE->customCol = sZwCol[CS_N];
                CharSel_ClipGoto(CS_N + 1, CS_N, clip, "fl_on_start");
                PortZw_SetChips(CS_N, 0);
                PortZw_Hover(CS_N, 0);
                Snd_PlaySe(2, up ? 2 : 1);
            } else if (gPad[i].gamePressed & 0x200) {
                if (!forms && at < sZwRoster[CS_N].count && sZwRoster[CS_N].forms[at] > 1) { /* into its forms */
                    sZwPick[CS_N] = 0;
                    Flash_GotoLabel(CS_REEL, "fl_form", 1);
                    CS_SIDE->mask = 1;
                    CharSel_ClipGoto(CS_N + 1, CS_N, CHARSEL_CLIP_CUSTOM_CHIP, "fl_off_start");
                    CS_SIDE->form = 0;
                    CharSel_ClipGoto(CS_N + 1, CS_N, CHARSEL_CLIP_FORM_CHIP, "fl_on_start");
                    PortZw_SetChips(CS_N, 1);
                    PortZw_Hover(CS_N, 1);
                    CS_SIDE->state = PORT_ST_ZWFORM;
                    Snd_PlaySe(2, 0x29);
                } else if (at < sZwRoster[CS_N].count) { /* chosen: its capsules, then its costume, as the game does a fighter */
                    s32 skin = forms ? sZwRoster[CS_N].form[at][sZwPick[CS_N] < sZwRoster[CS_N].forms[at] ? sZwPick[CS_N] : 0]
                                     : sZwRoster[CS_N].skin[at];

                    sZwSel[CS_N] = skin;
                    sZwFrom[CS_N] = CS_SIDE->state;
                    sZwClip[CS_N] = clip;
                    CS_SIDE->flags &= ~(CHARSEL_SIDE_FORMS | CHARSEL_SIDE_CUSTOM);
                    Flash_GotoLabel(CS_PLATE, "fl_custom_in", 1);
                    CharSel_ClipGoto(CS_N + 1, CS_N, clip, "fl_ok");
                    gCharSel->customRows[CS_N] = 4;
                    if (!(CS_SIDE->customPlate < gCharSel->customRows[CS_N])) {
                        CS_SIDE->customPlate = 0;
                    }
                    CharSel_ClipGoto(CS_N + 3, CS_N, CHARSEL_CLIP_CUSTOM_PLATE, "fl_on_start");
                    gCharSel->colorCount[CS_N] = Port_SkinCostumes(skin);
                    CS_SIDE->colorPlate = 0;
                    CS_SIDE->state = CHARSEL_ST_ITEMSET;
                    Snd_PlaySe(1, 1);
                }
            } else if (gPad[i].gamePressed & 0x400) { /* back: from the forms to the reel, from the reel to the grid */
                Flash_GotoLabel(CS_REEL, "fl_form", 1);
                CS_SIDE->mask = 1;
                CharSel_ClipGoto(CS_N + 1, CS_N, clip, "fl_off_start");
                if (forms) {
                    CharSel_ClipGoto(CS_N + 1, CS_N, CHARSEL_CLIP_CUSTOM_CHIP, "fl_on_start");
                    PortZw_SetChips(CS_N, 0);
                    PortZw_Hover(CS_N, 0);
                    CS_SIDE->state = PORT_ST_ZW;
                } else {
                    CharSel_ClipGoto(CS_N + 1, CS_N, CHARSEL_CLIP_CHIP, "fl_on_start");
                    CharSel_SetRowChips(CS_N);
                    gPortSelSkin[CS_N] = 0;
                    CS_SIDE->chara = CS_SIDE->chip[CS_SIDE->col];
                    CharSel_RequestFace(CS_N);
                    CS_SIDE->state = CHARSEL_ST_GRID;
                }
                Snd_PlaySe(2, 0x29);
            }
            break;
        }
#endif
        case CHARSEL_ST_CUSTOM:
            if (gPad[i].gameRepeat & 1) {
                CharSel_ClipGoto(CS_N + 1, CS_N, CHARSEL_CLIP_CUSTOM_CHIP, "fl_off_start");
                ChrGrid_MoveLeft(gCharSel->custom[CS_N], &CS_SIDE->customCol, CS_SIDE->customRow);
                CharSel_ClipGoto(CS_N + 1, CS_N, CHARSEL_CLIP_CUSTOM_CHIP, "fl_on_start");
                CS_SIDE->chara = CS_SIDE->chip[CS_SIDE->customCol];
                CharSel_RequestFace(CS_N);
                Snd_PlaySe(2, 0);
            } else if (gPad[i].gameRepeat & 2) {
                CharSel_ClipGoto(CS_N + 1, CS_N, CHARSEL_CLIP_CUSTOM_CHIP, "fl_off_start");
                ChrGrid_MoveRight(gCharSel->custom[CS_N], &CS_SIDE->customCol, CS_SIDE->customRow);
                CharSel_ClipGoto(CS_N + 1, CS_N, CHARSEL_CLIP_CUSTOM_CHIP, "fl_on_start");
                CS_SIDE->chara = CS_SIDE->chip[CS_SIDE->customCol];
                CharSel_RequestFace(CS_N);
                Snd_PlaySe(2, 0);
            } else if (gPad[i].gameRepeat & 8) {
                Flash_GotoLabel(CS_REEL, "fl_reel_down", 1);
                CS_SIDE->mask = 1;
                CharSel_ClipGoto(CS_N + 1, CS_N, CHARSEL_CLIP_CUSTOM_CHIP, "fl_off_start");
                ChrGrid_MoveUp(gCharSel->custom[CS_N], &CS_SIDE->customCol, &CS_SIDE->customRow, 2);
                CharSel_ClipGoto(CS_N + 1, CS_N, CHARSEL_CLIP_CUSTOM_CHIP, "fl_on_start");
                CharSel_SetCustomChips(CS_N);
                CS_SIDE->chara = CS_SIDE->chip[CS_SIDE->customCol];
                CharSel_RequestFace(CS_N);
                Snd_PlaySe(2, 2);
            } else if (gPad[i].gameRepeat & 4) {
                Flash_GotoLabel(CS_REEL, "fl_reel_up", 1);
                CS_SIDE->mask = 1;
                CharSel_ClipGoto(CS_N + 1, CS_N, CHARSEL_CLIP_CUSTOM_CHIP, "fl_off_start");
                ChrGrid_MoveDown(gCharSel->custom[CS_N], &CS_SIDE->customCol, &CS_SIDE->customRow, 2);
                CharSel_ClipGoto(CS_N + 1, CS_N, CHARSEL_CLIP_CUSTOM_CHIP, "fl_on_start");
                CharSel_SetCustomChips(CS_N);
                CS_SIDE->chara = CS_SIDE->chip[CS_SIDE->customCol];
                CharSel_RequestFace(CS_N);
                Snd_PlaySe(2, 1);
            } else if (gPad[i].gamePressed & 0x200) {
                if (CS_CUSTOM_CELL.formCount != 0) {
                    CS_SIDE->flags |= CHARSEL_SIDE_FORMS;
                    if (!(CS_SIDE->form < CS_CUSTOM_CELL.formCount)) {
                        CS_SIDE->form = 0;
                    }
                    Flash_GotoLabel(CS_REEL, "fl_form", 1);
                    CS_SIDE->mask = 1;
                    CharSel_ClipGoto(CS_N + 1, CS_N, CHARSEL_CLIP_CUSTOM_CHIP, "fl_off_start");
                    CharSel_ClipGoto(CS_N + 1, CS_N, CHARSEL_CLIP_FORM_CHIP, "fl_on_start");
                    CharSel_SetFormChips(CS_N);
                    CS_SIDE->chara = CS_SIDE->chip[CS_SIDE->form];
                    CharSel_RequestFace(CS_N);
                    CS_SIDE->state = CHARSEL_ST_FORM;
                    Snd_PlaySe(2, 0x29);
                } else {
                    Flash_GotoLabel(CS_PLATE, "fl_custom_in", 1);
                    CharSel_ClipGoto(CS_N + 1, CS_N, CHARSEL_CLIP_CUSTOM_CHIP, "fl_ok");
                    gCharSel->customRows[CS_N] = 2;
                    if (!(CS_SIDE->customPlate < gCharSel->customRows[CS_N])) {
                        CS_SIDE->customPlate = 0;
                    }
                    CharSel_ClipGoto(CS_N + 3, CS_N, CHARSEL_CLIP_CUSTOM_PLATE, "fl_on_start");
                    gCharSel->colorCount[CS_N] = ChrTbl_WrapCostumeForSide(CS_N, CS_SIDE->chara, &CS_SIDE->colorPlate);
                    CS_SIDE->state = CHARSEL_ST_ITEMSET;
                    Snd_PlaySe(1, 1);
                }
            } else if (gPad[i].gamePressed & 0x400) {
                CS_SIDE->flags ^= CHARSEL_SIDE_CUSTOM;
                Flash_GotoLabel(CS_REEL, "fl_form", 1);
                CS_SIDE->mask = 1;
                CharSel_ClipGoto(CS_N + 1, CS_N, CHARSEL_CLIP_CUSTOM_CHIP, "fl_off_start");
                CharSel_ClipGoto(CS_N + 1, CS_N, CHARSEL_CLIP_CHIP, "fl_on_start");
                CharSel_SetRowChips(CS_N);
                CS_SIDE->chara = CS_SIDE->chip[CS_SIDE->col];
                CharSel_RequestFace(CS_N);
                CS_SIDE->state = CHARSEL_ST_GRID;
                Snd_PlaySe(2, 0x29);
            }
            break;

        case CHARSEL_ST_DONE:
            if (gCharSel->flags & CHARSEL_STAGE_PHASE) {
                continue;
            }
#ifdef PORT
            if (CS_SIDE->randomRevealFrames > 0) {
                --CS_SIDE->randomRevealFrames;
            }
            if (gCharSel->side[CS_N ^ 1]->state == CHARSEL_ST_DONE && sPortStageFirst == 2) {
                /* both sides are done, the map chosen first: the battle there, by the new select's way to it (the
                   camera to the fighter, round him, his opponent in front: PortCharSel_CinemaStart), else after the
                   game's VS of 60 frames */
                gCharSel->stage->row = sPortFirstRow;
                gCharSel->stage->col = sPortFirstCol;
                gCharSel->stage->stage = sPortFirstStage;
                gCharSel->faceMask = 0;
                /* (the way starts from this machine's own fighter and shows his opponent: online the local side, offline the first) */
                if (PortCharSel_CinemaStart(gCharSel->side[PortCharSel_NetSide(0) ^ 1]->chara, gCharSel->side[PortCharSel_NetSide(0) ^ 1]->colorPlate,
                                            gCharSel->side[PortCharSel_NetSide(0)]->chara, gCharSel->side[PortCharSel_NetSide(0)]->colorPlate)) {
                    gCharSel->flags |= CHARSEL_STAGE_PHASE | CHARSEL_LEAVING;
                } else {
                    Flash_GotoLabel(&gCharSel->flash[0], "fl_vs", 1);
                    gCharSel->flags |= CHARSEL_STAGE_PHASE | CHARSEL_LEAVING | CHARSEL_FLAG10;
                    gCharSel->timer = 60;
                }
                Snd_PlaySe(1, 1);
            } else
#endif
            if (gCharSel->side[CS_N ^ 1]->state == CHARSEL_ST_DONE) {
#ifdef PORT
                /* Use input frames so both peers enter stage selection together. */
                if (CS_SIDE->randomRevealFrames || gCharSel->side[CS_N ^ 1]->randomRevealFrames) {
                    continue;
                }
#endif
                /* both sides are done: on to the stage */
                Flash_GotoLabel(&gCharSel->flash[0], "fl_map", 1);
                IconWin_Open();
#ifdef PORT
                for (j = 0; j < gCharSel->stageCount; ++j) {
                    if (gCharSel->stageIds[j] != CHARSEL_STAGE_RANDOM) continue;
                    gCharSel->stage->col = j % STGGRID_COLS;
                    gCharSel->stage->row = j / STGGRID_COLS;
                    gCharSel->stage->stage = CHARSEL_STAGE_RANDOM;
                    CharSel_SetStageChips();
                    CharSel_RequestStage();
                    break;
                }
#endif
                CharSel_ClipGoto(0, 0, CHARSEL_CLIP_STAGE_CHIP, "fl_on_start");
                gCharSel->flags |= CHARSEL_STAGE_PHASE;
                gCharSel->stage->state = CHARSEL_ST_STAGE;
                gCharSel->faceMask = 1;
#ifdef PORT
                if (rankedPicks && getenv("BT4_RENDER_TEST") && getenv("BT4_RANKED_PICKS_TEST")) {
                    s32 a, b;
                    const char *fixture = getenv("BT4_RANKED_PICKS_TEST");
                    if (sscanf(fixture, "%d,%d", &a, &b) != 2) exit(5);
                    fprintf(stderr, "ranked picks: %d versus %d; map selector opened\n",
                            gCharSel->side[0]->picked, gCharSel->side[1]->picked);
                    exit(gCharSel->side[0]->picked != a || gCharSel->side[1]->picked != b);
                }
#endif
            } else if (gPad[i].gamePressed & 0x400) {
                Flash_GotoLabel(CS_REEL, "fl_in", 1);
                CharSel_ClipGoto(CS_N + 1, CS_N, CHARSEL_CLIP_CHIP, "fl_on_start");
                CharSel_SetRowChips(CS_N);
                CS_SIDE->chara = CS_SIDE->chip[CS_SIDE->col];
                CharSel_RequestFace(CS_N);
#ifdef PORT
                CS_SIDE->randomRevealFrames = 0;
#endif
                CS_SIDE->state = CHARSEL_ST_GRID;
                Snd_PlaySe(1, 2);
            }
            break;
        }
    }
    }
}

/* ---- the frame loop (0x348710) ---- */

extern void Battle_ClearWork(void);
extern void BattleSetup_SetRule(s32 screenMode, s32 mode, s32 bgm, s32 timeLimit, s32 announcer, s32 stage, s32 unk10);
extern void BattleSetup_SetSide(s32 sideNo, s32 control, s32 pad, s32 memberCount, s32 unk1FC, s32 unk200, s32 lead,
                                void *bits);
extern void BattleSetup_SetMember(s32 sideNo, s32 idx, s32 chara, s32 costume, s32 variant, s32 cpuLevel, f32 health,
                                  void *items);
extern void BattleSetup_Finish(void);
extern s32 CpuLevel_FromSetting(u32 setting);

/* The song a chosen "random" stands for: one of the nine battle songs. PC build, with songs added from outside
   the disc: any entry of the music list before "random", the disc's and the added ones alike. */
#ifdef PORT
#define CHARSEL_RANDOM_BGM() Bt4_BgmRandom(gCharSel->bgmCount,gCharSel->bgmIds)
#else
#define CHARSEL_RANDOM_BGM() (Rand_Range(9) + 8)
#endif

/* Runs the screen. Returns 0 when it was cancelled, otherwise non-zero with the battle set up. */
s32 CharSel_Run(s32 section) {
    s32 result = 1;
    s32 screenMode;
    s32 bgm;
    s32 timeLimit;
    s32 announcer;
    s32 stage;
    s32 unk10;
    s32 cpuLevel;
    s32 i;

    CharSel_Init(section);
#ifdef PORT
    sRankedSelectFrames = CHARSEL_RANKED_SELECT_FRAMES;
    if (gCharSel == NULL) {
        extern void Port_UiNotice(const char *);
        Port_UiNotice("Could not load the character selector. Returning to the menu.");
        return 0;
    }
    if (getenv("BT4_RENDER_TEST") && gProgress->mode == 0x2D)
        fprintf(stderr, "Character selector: Practice ready.\n");
#endif
#ifdef PORT
    Arena_Start();
    PortCharSel_Begin(1); /* (BT4decomp: the new screen, src/menu/port_charsel.c) */
    {   /* the map first (the setting select_stage_first, 1 by default): offline, with the new screen */
        extern int Port_Setting(const char *name, int def), Port_NetSession(void), Port_NetActive(void), Port_TagNetwork(void);
        /* online too: the same order on both copies (the setting is this device's: online it does not decide), the map chosen first by the one whose
           pad it is as ever, then each at his side; the way to the battle after, from the local fighter */
        sPortStageFirst = PortSelFlow_StageFirst(Port_NetSession() || Port_NetActive(), Port_TagNetwork(), PortCharSel_On(),
                                                 Port_Setting("select_stage_first", 1)); /* (include/menu/port_selflow.h: online it does not depend on the screen) */
#ifdef __ANDROID__
        {   /* Ranked (Android only, so both copies are this game): the map first, then the fighters and the way to the battle with no
               loading screen, as it was before the online order went back to the game's own. Both players need this build. */
            extern int Port_RankedActive(void);

            if (!Port_TagNetwork() && Port_RankedActive()) {
                sPortStageFirst = 1;
            }
        }
#endif
        PortSelDiag_Flow("duel", Port_NetSession() || Port_NetActive(), sPortStageFirst, PortCharSel_On());
    }
#endif
    ColorFade_StartIn(0, 0, 0, 0x14);
    while (1) {
        Gfx_BeginFrame();
#ifdef PORT
        if(!arenaBusy)
#endif
        {
            CharSel_UpdateFaceLoad();
            CharSel_UpdateStageLoad();
        }
        Pad_Update();
        Snd_Update();
        ColorFade_Update();
        if (!(gProgress->flags & MPROG_FREEZE)) {
            CharSel_Update();
        }
#ifdef PORT
        CharSel_PortFrame();
#endif
        CharSel_Draw();
#ifdef PORT
        if (Port_NetSession() && Port_NetRankedSelectTimer() && !(gCharSel->flags & CHARSEL_STAGE_PHASE)) {
            extern void Font_PrintAsciiAt(s32 x, s32 y, char *str);
            char clock[8];
            const s32 seconds = (sRankedSelectFrames + 59) / 60;
            snprintf(clock, sizeof(clock), "%d:%02d", seconds / 60, seconds % 60);
            Font_PrintAsciiAt(240, 30, clock);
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
#ifdef PORT
            /* Local portrait reads must not extend the network timeline. */
            { extern int Port_NetActive(void); if (Port_NetActive()) break; }
#endif
            if (gCharSel->faceState == CHARSEL_LOAD_IDLE || gCharSel->stageState == CHARSEL_LOAD_IDLE) {
                break;
            }
            continue;
        }
#ifdef PORT
        if (PortCharSel_InCinema() && !(gCharSel->flags & CHARSEL_FLAG10)) { /* the way to the battle: to its end, then out */
            PortCharSel_CineBlank();
            if ((gPad[0].gamePressed | gPad[1].gamePressed) & (PADG_CROSS | PADG_START)) {
                PortCharSel_CinemaSkip(); /* (a press of either player skips it: online the pads are the two copies', the same on both) */
            }
            if (PortCharSel_CinemaDone()) {
                gCharSel->flags |= CHARSEL_FLAG10;
                gCharSel->timer = 0;
            }
            continue;
        }
#endif
        if (gCharSel->flags & CHARSEL_FLAG10) {
            if (--gCharSel->timer == -1) {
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
                CSPROG->side[0].pick = *(CharSelPick *)gCharSel->side[0];
                CSPROG->side[1].pick = *(CharSelPick *)gCharSel->side[1];
                CSPROG->stage = gCharSel->stage->col + gCharSel->stage->row * CHARSEL_STAGE_COLS;
                CSPROG->bgm = gCharSel->bgmIds[gCharSel->stage->bgmPlaying];
#ifdef PORT
                {   /* diagnostics only (BT3_SELECT_DIAG): the canonical result of the select, the same from either screen */
                    PortSelCanon canon;

                    PortSelCanon_Clear(&canon);
                    canon.kind = 1;
                    canon.players = CSPROG->players;
                    canon.stage = CSPROG->stage;
                    canon.bgm = CSPROG->bgm;
                    PortSelCanon_PutMember(&canon, 0, 0, CSPROG->side[0].pick.unk0);
                    PortSelCanon_PutMember(&canon, 1, 0, CSPROG->side[1].pick.unk0);
                    PortSelDiag_Leave("duel", &canon);
                }
                if (PortHold_Active()) {
                    break; /* no fade to black: the picture goes straight on into the loading (stg_b.c PortHold_*) */
                }
#endif
            }
        } else {
            CharSel_Input(&result);
        }
    }
#ifdef PORT
    /* Tear down the viewer before random stage selection and Battle_ClearWork.
     * Native face/stage reads can still be queued when the fade completes. */
    Arena_Stop();
    File_CancelRequests();
    PortCharSel_End();
    sPortStageFirst = 0;
#endif
    if (result != 0) {
        s32 flag[2] = { 1, 1 };
        s32 mode;

#ifdef PORT
        /* PC build: "random" also draws the stages added from outside the disc. The game's own draw leaves out the
           list's last entry (its "random") and anything numbered from "random" up, which is every added stage; with
           stages added the whole list is drawn from, and only "random" itself and the locked / empty markers are
           drawn again. With nothing added (and in an online session, where nothing is) the draw is the game's. */
        if (gCharSel->stage->stage == CHARSEL_STAGE_RANDOM && sPortStagesAdded) {
            do {
                gCharSel->stage->stage = gCharSel->stageIds[Rand_Range(gCharSel->stageCount)];
            } while (gCharSel->stage->stage == CHARSEL_STAGE_RANDOM || !((gCharSel->stage->stage < CHARSEL_STAGE_RANDOM) || (gCharSel->stage->stage >= 0x27 && gCharSel->stage->stage < 0x63)));
        }
#endif
        if (gCharSel->stage->stage == CHARSEL_STAGE_RANDOM) {
            do {
                gCharSel->stage->stage = gCharSel->stageIds[Rand_Range(gCharSel->stageCount - 1)];
            } while (!((gCharSel->stage->stage < CHARSEL_STAGE_RANDOM) || (gCharSel->stage->stage >= 0x27 && gCharSel->stage->stage < 0x63)));
        }
        if (gProgress->mode == 0x2D) {
            mode = 6;
            bgm = gCharSel->bgmIds[gCharSel->stage->bgmPlaying];
            screenMode = 0;
            if (bgm == CHARSEL_BGM_RANDOM) {
                bgm = CHARSEL_RANDOM_BGM();
            }
            announcer = 1;
            timeLimit = 0;
            unk10 = 0;
            stage = gCharSel->stage->stage;
            cpuLevel = -1;
            flag[0] = 1;
            flag[1] = 1;
        } else {
            mode = 0;
            bgm = gCharSel->bgmIds[gCharSel->stage->bgmPlaying];
            screenMode = gCharSel->players == 1;
            if (bgm == CHARSEL_BGM_RANDOM) {
                bgm = CHARSEL_RANDOM_BGM();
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
            stage = gCharSel->stage->stage;
            unk10 = gSaveData->rule[5] ^ 1;
            announcer = gSaveData->rule[2];
            cpuLevel = CpuLevel_FromSetting(gSaveData->rule[1]);
            flag[0] = gSaveData->rule[3] ^ 1;
            flag[1] = gSaveData->rule[4] ^ 1;
        }
        Battle_ClearWork();
        BattleSetup_SetRule(screenMode, mode, bgm, timeLimit, announcer, stage, unk10);
        switch (gCharSel->players) {
        case 0:
            BattleSetup_SetSide(0, 0, 0, 1, 1, 1, 0, NULL);
            BattleSetup_SetSide(1, 2, 1, 1, flag[1], 1, 0, NULL);
            break;
        case 1:
            BattleSetup_SetSide(0, 0, 0, 1, 1, 1, 0, NULL);
            BattleSetup_SetSide(1, 0, 1, 1, 1, 1, 0, NULL);
            break;
        case 2:
            BattleSetup_SetSide(0, 2, 0, 1, flag[0], 1, 0, NULL);
            BattleSetup_SetSide(1, 2, 1, 1, flag[1], 1, 0, NULL);
            break;
        }
        for (i = 0; i < 2; i++) {
            BattleSetup_SetMember(i, 0, gCharSel->side[i]->picked, gCharSel->side[i]->colorPlate, outfitDamage[i], cpuLevel, 100.0f,
                                  gCharSel->side[i]->items.id);
        }
        BattleSetup_Finish();
    }
    CharSel_Term();
    Dma_ResetBuffers();
    return result;
}

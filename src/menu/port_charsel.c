#include "common.h"
#include "menu/menu_a.h"
#include "menu/port_charsel.h"
#include "menu/port_mods.h"
#include "menu/port_screen.h"
#include "menu/menu_g.h"
#include "sys/pad.h"

#ifdef PORT
/*
 * The character select drawn as a roster on the left, the fighter in the middle and its details on the right.
 *
 * Both selects (one on one, menu_c_e.c; teams, menu_e_b.c) describe themselves in a CsView each frame. Only the drawing is new. Their Input, Update and Draw still run as they always did, so the cursors,
 * the forms, the costumes, the item sets and what goes to the battle are the game's own. What CharSel_Draw puts in
 * the frame is left out by two markers in the display list (Port_GsMarker 0x22, 0x23: textures are still uploaded,
 * nothing is drawn). The stage and music choice is the game's screen as it is.
 *
 * The fighter is the character reference's viewer, in a world of its own (src/battle/view_a_d.c): in every mode, online
 * too, it leaves the game's state as it found it. While none is up the portrait the game loads anyway stands in.
 *
 * The chips are the disc's 48 x 41: the renderer enlarges them when it decodes them (Scale2x twice, markers 0x26, 0x27).
 *
 * BT3_SELECT_CLASSIC=1 or the setting select_classic = 1: the game's own screen.
 *
 * (No characters outside ASCII in this file: the ptr32 step breaks on them. Use \x escapes.)
 */

#include <stdio.h>
#include <stdlib.h>
/* (as port/src/port_host.h, which the game's sources do not see: left out of the game's state) */
#ifdef __APPLE__
#define PORT_HOST __attribute__((section("__DATA,__porthst")))
#else
#define PORT_HOST __attribute__((section(".porthst")))
#endif

extern int Port_Setting(const char *name, int def);
extern int Port_NetActive(void), Port_NetSession(void), Port_NetMe(void);
extern int Port_PageAspectMilli(void);
extern void Port_MenuScene3D(int on);
extern void Port_GsMarker(s32 effect);
extern s32 ChrTbl_GetCost(s32 chara);
extern void ChrView_PortFrame(f32 *screenX, f32 *yaw, s32 *chara, s32 *costume, s32 split);
extern s32 ChrView_PortVisible(s32 side);
extern void ChrView_PortEnd(void);
extern int Port_NetListShown(void);
extern int Port_WorldCan(void);
extern s32 ChrView_PortPedestal(s32 side, f32 *cx, f32 *cy, f32 *rx, f32 *ry);
extern f32 sinf(f32), cosf(f32);
extern s32 ChrTbl_WrapCostume(s32 chara, s32 *costume);
#define MCHR_COLS 7
#define MCHR_RANDOM 0xA1
#define MCHR_LOCKED 0xA2
#define MCHR_CUSTOM 0xA3
#define MCHR_EMPTY 0xA4
#ifdef DRAGONRAGE_BTBR
extern int PortGame_IsCharacter(int chara);
#define CS_IS_CHARA(id) PortGame_IsCharacter(id)
#else
#define CS_IS_CHARA(id) ((id) >= 0 && (id) < MCHR_RANDOM)
#endif

/* (sys/loading.h and sys/sprite.h have these, with a gProgress of another type than the menus') */
#define LOAD_SPR_DRAW 1
#define LOAD_SPR_END 2
typedef struct CsSprite {
    s32 flags, x0, y0, x1, y1, u0, v0, u1, v1, tex, r, g, b, a;
} CsSprite; /* LoadSprite: 0x38 bytes */
extern void Sprite_DrawList(void *res, s32 x, s32 y, CsSprite *list);

#define GS_MUTE_ON 0x22
#define GS_MUTE_OFF 0x23
#define GS_WHOLE_ON 0x24 /* 2D is laid out on the whole window (the scene mode would narrow it to 3/4) */
#define GS_WHOLE_OFF 0x25
#define GS_CHIP_ON 0x26 /* the chips drawn from here are enlarged when decoded */
#define GS_CHIP_OFF 0x27

#define CS_VIS_ROWS 6
#define CS_RB_VIS_ROWS 8
#define CS_MAX_VIS_ROWS 8
#define CS_WAIT 10 /* frames the cursor rests on a fighter before its model is read */

/* Host variables: what one machine shows (its own side, its timers) is not part of the game's state. */
static PORT_HOST s32 sOn;       /* the new screen (or BT3 Rebuild screen) is in use */
static PORT_HOST s32 sRebuild;  /* 1: faithful BT3 Rebuild character select (select_classic == 2) */
static PORT_HOST s32 s3D;       /* with the viewer */
static PORT_HOST s32 sTick;
static PORT_HOST s32 sSplit;    /* two people choosing: the screen in two halves */
static PORT_HOST s32 sNow;      /* the half being drawn */
static PORT_HOST s32 sTopRowOf[2];
static PORT_HOST s32 sWantChara[2], sWantCostume[2], sShownChara[2], sShownCostume[2];
static PORT_HOST s32 sRest[2];
static PORT_HOST CsView sViews[2];
/* BT3 Rebuild: remember both sides so P1 stays rendered on the left while choosing COM on the right. */
static PORT_HOST s32 sRbChara[2], sRbCostume[2], sRbRow[2], sRbCol[2], sRbHas[2];
static PORT_HOST char sRbName[2][128], sRbForm[2][128];
/* the roster's place: set for each half */
static PORT_HOST f32 CS_CELL_H = 47.0f, CS_GAP = 3.0f, CS_GRID_X = 10.0f, CS_GRID_Y = 62.0f;
static PORT_HOST s32 sInScene;
static PORT_HOST CsView sV;
static PORT_HOST f32 sYawOf[2];
static PORT_HOST f32 sTabOf[2];  /* the personalization tab: 0 out of the screen, 1 in */
static PORT_HOST f32 sItemOf[2]; /* the item panel */
static PORT_HOST s32 sRed;           /* what is drawn now is the rival's: the blue goes red */
static PORT_HOST f32 sFormOf[2]; /* the list of forms: 0 closed, 1 open */
static PORT_HOST s32 sFormCell[2]; /* the roster's cell that list is of */
static PORT_HOST f32 sAlpha = 1.0f;
static PORT_HOST f32 sShift;  /* what is drawn now is this far to the right */

/* Direct native touchscreen hitboxes (in 512 x 448 screen units, recorded each frame as drawn). */
typedef struct CsRect4 { f32 x0, y0, x1, y1; } CsRect4;
static PORT_HOST CsRect4 sHitGrid;
static PORT_HOST CsRect4 sHitCell[CS_MAX_VIS_ROWS][MCHR_COLS];
static PORT_HOST s32 sHitCellValid[CS_MAX_VIS_ROWS][MCHR_COLS];
static PORT_HOST s32 sHitVisRows = CS_VIS_ROWS;
static PORT_HOST CsRect4 sHitForm[7];
static PORT_HOST s32 sHitFormCount;
static PORT_HOST CsRect4 sHitPlate[4];
static PORT_HOST s32 sHitPlateCount;
static PORT_HOST CsRect4 sHitColor[10];
static PORT_HOST s32 sHitColorCount;
static PORT_HOST CsRect4 sHitItem[8];
static PORT_HOST s32 sHitItemCount;
static PORT_HOST CsRect4 sHitFootOk, sHitFootBack, sHitEnd;
static PORT_HOST s32 sHitEndValid;
static PORT_HOST s32 sTouchGoalKind; /* 0 none, 1 grid, 2 form, 3 plate, 4 color, 5 item */
static PORT_HOST s32 sTouchGoalRow, sTouchGoalCol, sTouchGoalIdx, sTouchAutoOk;
static PORT_HOST f32 sTouchDragY;
static PORT_HOST s32 sTouchGoalFrames;

static s32 Cs_Hit(const CsRect4 *r, f32 x, f32 y) {
    return x >= r->x0 && x <= r->x1 && y >= r->y0 && y <= r->y1;
}

static const char *Cs_Words(s32 id) {
    enum { LANGS = 3 };
    static const char *const kWords[][LANGS] = {
        { "Player 1", "Jogador 1", "Jugador 1" },
        { "Player 2", "Jogador 2", "Jugador 2" },
        { "CPU", "CPU", "CPU" },
        { "Choose your fighter", "Escolha seu lutador", "Elige tu luchador" },
        { "Transformations", "Transforma\xC3\xA7\xC3\xB5" "es", "Transformaciones" },
        { "Costume", "Traje", "Traje" },
        { "Customization", "Personaliza\xC3\xA7\xC3\xA3o", "Personalizaci\xC3\xB3n" },
        { "Normal", "Normal", "Normal" },
        { "Custom 1", "Personal 1", "Personal 1" },
        { "Custom 2", "Personal 2", "Personal 2" },
        { "Custom 3", "Personal 3", "Personal 3" },
        { "Battle cost", "Custo em batalha", "Coste en batalla" },
        { "Confirm", "Confirmar", "Confirmar" },
        { "Back", "Voltar", "Volver" },
        { "Random", "Aleat\xC3\xB3rio", "Aleatorio" },
        { "Locked", "Bloqueado", "Bloqueado" },
        { "Saved characters", "Personagens salvos", "Personajes guardados" },
        { "Right stick: rotate", "Anal\xC3\xB3gico direito: girar", "Stick derecho: girar" },
        { "Items", "Itens", "Objetos" },
        { "Empty", "Vazio", "Vac\xC3\xADo" },
        { "Team", "Time", "Equipo" },
        { "Ready!", "Pronto!", "\xC2\xA1Listo!" },
        { "End", "Fim", "Fin" },
    };
    s32 lang = Port_Setting("dr_lang", 0);

    return kWords[id][lang >= 0 && lang < LANGS ? lang : 0];
}
enum { W_P1, W_P2, W_CPU, W_CHOOSE, W_FORMS, W_COSTUME, W_CUSTOM, W_NORMAL, W_C1, W_C2, W_C3, W_COST, W_OK, W_BACK,
       W_RANDOM, W_LOCKED, W_SAVED, W_ROTATE, W_ITEMS, W_EMPTY, W_TEAM, W_READY, W_END };

/* The side a screen is about online (this machine's); otherwise the one its caller worked out. */
s32 PortCharSel_NetSide(s32 fallback) {
    if (Port_NetActive() || Port_NetSession()) {
        return Port_NetMe() & 1;
    }
    return fallback;
}

/* Line n of one of the game's text files as UTF-8; its tags left out. */
static void Cs_Line(char *out, s32 cap, u32 *file, s32 n) {
    u32 ofs;
    u16 *str;
    s32 len = 0;
    s32 tag = 0;
    s32 swap = 0;
    u32 limit;

    out[0] = 0;
    if (file == NULL || n < 0) {
        return;
    }
    limit = file[1] >> 2;
    if (file[0] > 0 && file[0] < 0x10000 && file[0] < limit) {
        limit = file[0];
    }
    if ((u32)n >= limit && (u32)n + 1 >= (file[1] >> 2)) {
        return;
    }
    ofs = file[n + 1] >> 2 << 2;
    if (ofs == 0 || ofs >= 0x200000) {
        return;
    }
    str = (u16 *)((u8 *)file + ofs);
    if (str[0] == 0xFEFF) {
        str++;
    } else if (str[0] == 0xFFFE) {
        swap = 1;
        str++;
    } else {
        /* Support BOM-less UTF-16LE/BE (common in PT-BR/BTBR text packs) and raw 8-bit Latin-1/UTF-8 */
        const u8 *b = (const u8 *)str;
        if (b[0] == 0 && b[1] == 0) {
            return;
        }
        if (b[0] == 0 && b[1] >= 0x20 && b[1] < 0x80) {
            swap = 1;
        } else if (b[0] >= 0x20 && b[1] >= 0x20 && b[1] < 0x80) {
            /* Two consecutive printable ASCII bytes -> 8-bit text */
            for (; *b != 0 && len < cap - 4; b++) {
                u32 c = *b;
                if (c == '<') {
                    tag = 1;
                } else if (c == '>') {
                    tag = 0;
                } else if (tag) {
                } else if (c == '\n' || c == '\r') {
                    out[len++] = ' ';
                } else if (c < 0x20 || (c >= 0x7F && c <= 0x9F)) {
                    /* skip PS2 text control codes so menu_text_codes never rejects the line */
                } else if (c < 0x80) {
                    out[len++] = (char)c;
                } else {
                    out[len++] = (char)(0xC0 | (c >> 6));
                    out[len++] = (char)(0x80 | (c & 0x3F));
                }
            }
            out[len] = 0;
            return;
        }
    }
    for (; *str != 0 && len < cap - 4; str++) {
        u32 c = *str;
        if (swap) {
            c = ((c & 0xFFu) << 8) | ((c >> 8) & 0xFFu);
        }

        if (c == '<') {
            tag = 1;
        } else if (c == '>') {
            tag = 0;
        } else if (tag) {
        } else if (c == '\n' || c == '\r') {
            out[len++] = ' ';
        } else if (c < 0x20 || (c >= 0x7F && c <= 0x9F) || c == 0xFEFF || c == 0xFFFE) {
            /* skip control codes / stray BOMs */
        } else if (c < 0x80) {
            out[len++] = (char)c;
        } else if (c < 0x800) {
            out[len++] = (char)(0xC0 | (c >> 6));
            out[len++] = (char)(0x80 | (c & 0x3F));
        } else {
            out[len++] = (char)(0xE0 | (c >> 12));
            out[len++] = (char)(0x80 | ((c >> 6) & 0x3F));
            out[len++] = (char)(0x80 | (c & 0x3F));
        }
    }
    out[len] = 0;
}

/* A fighter's name or form subtitle: the added skin's own when active, else the disc's. */
static void Cs_SkinText(char *out, s32 cap, void *table, s32 chara, s32 code, s32 which, s32 side) {
    u16 *own = code >= 8 ? PortMods_SkinName(code, which, side, table) : NULL;
    s32 len = 0;

    if (own == NULL) {
        Cs_Line(out, cap, (u32 *)table, chara);
        return;
    }
    for (; *own != 0 && len < cap - 4; own++) {
        u32 c = *own;

        if (c == 0xFEFF) {
        } else if (c == '\n' || c == '\r') {
            out[len++] = ' ';
        } else if (c < 0x20 || (c >= 0x7F && c <= 0x9F) || c == 0xFEFF || c == 0xFFFE) {
            /* skip control codes / stray BOMs */
        } else if (c < 0x80) {
            out[len++] = (char)c;
        } else if (c < 0x800) {
            out[len++] = (char)(0xC0 | (c >> 6));
            out[len++] = (char)(0x80 | (c & 0x3F));
        } else {
            out[len++] = (char)(0xE0 | (c >> 12));
            out[len++] = (char)(0x80 | ((c >> 6) & 0x3F));
            out[len++] = (char)(0x80 | (c & 0x3F));
        }
    }
    out[len] = 0;
}

void PortCharSel_Name(char *out, s32 cap, void *table, s32 chara, s32 code, s32 side) {
    Cs_SkinText(out, cap, table, chara, code, 0, side);
}

/* ---- shapes, in the window's 512 x 448 (the whole window, whatever its shape) ---- */

/* (worked out once a frame: these screens ask for it some hundreds of times, in soft floats on many phones) */
static PORT_HOST f32 sAcrossPerDown = 1.0f;
static PORT_HOST s32 sNarrow; /* no room for roster, fighter and details side by side: the details go under the roster */

static void Cs_MeasureWindow(void) {
    s32 aspect = Port_PageAspectMilli();

    sAcrossPerDown = (512.0f / 448.0f) * 1000.0f / (f32)aspect;
    sNarrow = aspect < 1900;
}

static f32 Cs_UnitsAcross(f32 unitsDown) { /* so many units across are as long as this many down */
    return unitsDown * sAcrossPerDown;
}

static u32 Cs_A(u32 c) {
    return (c & 0xFFFFFF) | ((u32)((f32)(c >> 24) * sAlpha) << 24);
}

static void Cs_Rect(f32 x0, f32 y0, f32 x1, f32 y1, u32 top, u32 bottom) {
    top = Cs_A(top);
    bottom = Cs_A(bottom);
    Ps_ScreenQuad(x0 + sShift, y0, x1 + sShift, y0, x0 + sShift, y1, x1 + sShift, y1, top, top, bottom, bottom);
}

/* A plate with a slanted right end, lit along its top. */
static void Cs_Plate(f32 x0, f32 y0, f32 x1, f32 y1, u32 top, u32 bottom) {
    f32 cut = Cs_UnitsAcross((y1 - y0) * 0.45f);
    u32 t = Cs_A(top);
    u32 b = Cs_A(bottom);

    Ps_ScreenQuad(x0 + sShift, y0, x1 + sShift, y0, x0 + sShift, y1, x1 - cut + sShift, y1, t, t, b, b);
    Cs_Rect(x0, y0, x1 - cut * 0.1f, y0 + 1.2f, Ps_Rgba(255, 255, 255, 0x38), Ps_Rgba(255, 255, 255, 0x10));
}

static void Cs_Frame(f32 x0, f32 y0, f32 x1, f32 y1, f32 t, u32 c) {
    f32 tx = Cs_UnitsAcross(t);

    Cs_Rect(x0, y0, x1, y0 + t, c, c);
    Cs_Rect(x0, y1 - t, x1, y1, c, c);
    Cs_Rect(x0, y0, x0 + tx, y1, c, c);
    Cs_Rect(x1 - tx, y0, x1, y1, c, c);
}

/* Between two colours; t from 0 to 256. */
static u32 Cs_Mix(u32 a, u32 b, s32 t) {
    u32 out = 0;
    s32 k;

    for (k = 0; k < 32; k += 8) {
        s32 x = (s32)((a >> k) & 0xFF);
        s32 y = (s32)((b >> k) & 0xFF);

        out |= (u32)(x + ((y - x) * t >> 8)) << k;
    }
    return out;
}

/* The look of these screens: a panel of blue glass with round corners and a line of light around it. Some thirty flat
   quads, no texture. */
static void Cs_Glass(f32 x0, f32 y0, f32 x1, f32 y1, f32 r, u32 top, u32 bottom, u32 line) {
    static const f32 kBend = 0.29f;
    static const f32 kDir[12][2] = { { -1.0f, 0.0f }, { -0.7f, -0.7f }, { 0.0f, -1.0f }, { 0.0f, -1.0f }, { 0.7f, -0.7f }, { 1.0f, 0.0f },
                                     { 1.0f, 0.0f }, { 0.7f, 0.7f }, { 0.0f, 1.0f }, { 0.0f, 1.0f }, { -0.7f, 0.7f }, { -1.0f, 0.0f } };
    f32 unit = sAcrossPerDown;
    f32 rx = r * unit;
    u32 soft;
    f32 xs[12];
    f32 ys[12];
    f32 levelY[6];
    f32 levelX[6];
    f32 tall = y1 - y0;
    u32 off;
    s32 i;

    x0 += sShift;
    x1 += sShift;
    xs[0] = x0; ys[0] = y0 + r;
    xs[1] = x0 + rx * kBend; ys[1] = y0 + r * kBend;
    xs[2] = x0 + rx; ys[2] = y0;
    xs[3] = x1 - rx; ys[3] = y0;
    xs[4] = x1 - rx * kBend; ys[4] = y0 + r * kBend;
    xs[5] = x1; ys[5] = y0 + r;
    xs[6] = x1; ys[6] = y1 - r;
    xs[7] = x1 - rx * kBend; ys[7] = y1 - r * kBend;
    xs[8] = x1 - rx; ys[8] = y1;
    xs[9] = x0 + rx; ys[9] = y1;
    xs[10] = x0 + rx * kBend; ys[10] = y1 - r * kBend;
    xs[11] = x0; ys[11] = y1 - r;
    levelY[0] = y0; levelX[0] = rx;
    levelY[1] = y0 + r * kBend; levelX[1] = rx * kBend;
    levelY[2] = y0 + r; levelX[2] = 0.0f;
    levelY[3] = y1 - r; levelX[3] = 0.0f;
    levelY[4] = y1 - r * kBend; levelX[4] = rx * kBend;
    levelY[5] = y1; levelX[5] = rx;
    top = Cs_A(top);
    bottom = Cs_A(bottom);
    line = Cs_A(line);
    off = line & 0xFFFFFF;
    soft = Cs_Mix(off, line, 115);
    for (i = 0; i < 5; i++) {
        u32 c0 = Cs_Mix(top, bottom, (s32)((levelY[i] - y0) * 256.0f / tall));
        u32 c1 = Cs_Mix(top, bottom, (s32)((levelY[i + 1] - y0) * 256.0f / tall));

        Ps_ScreenQuad(x0 + levelX[i], levelY[i], x1 - levelX[i], levelY[i], x0 + levelX[i + 1], levelY[i + 1], x1 - levelX[i + 1], levelY[i + 1], c0, c0, c1, c1);
    }
    for (i = 0; i < 12; i++) {
        s32 n = (i + 1) % 12;
        f32 ax = xs[i] + kDir[i][0] * unit * 3.5f;
        f32 ay = ys[i] + kDir[i][1] * 3.5f;
        f32 bx = xs[n] + kDir[n][0] * unit * 3.5f;
        f32 by = ys[n] + kDir[n][1] * 3.5f;
        f32 cx = xs[i] + kDir[i][0] * unit * 1.1f;
        f32 cy = ys[i] + kDir[i][1] * 1.1f;
        f32 dx = xs[n] + kDir[n][0] * unit * 1.1f;
        f32 dy = ys[n] + kDir[n][1] * 1.1f;

        /* the soft light going out, then the line itself */
        Ps_ScreenQuad(xs[i], ys[i], xs[n], ys[n], ax, ay, bx, by, soft, soft, off, off);
        Ps_ScreenQuad(xs[i], ys[i], xs[n], ys[n], cx, cy, dx, dy, line, line, line, line);
    }
}

#define CS_GLASS_TOP (sRed ? Ps_Rgba(0xA8, 0x14, 0x1C, 0x5C) : Ps_Rgba(0x12, 0x40, 0xA8, 0x5C))
#define CS_GLASS_LOW (sRed ? Ps_Rgba(0x58, 0x06, 0x0C, 0x6C) : Ps_Rgba(0x04, 0x16, 0x58, 0x6C))
#define CS_GLASS_LINE (sRed ? Ps_Rgba(0xFF, 0x60, 0x50, 0x80) : Ps_Rgba(0x5C, 0xCC, 0xFF, 0x80))
#define CS_GLASS_GOLD Ps_Rgba(0xFF, 0xD0, 0x50, 0x80)

/* Text placed in window units: Ps_TextEx works in the page's. */
static f32 Cs_PageX(f32 x) {
    return (x - Ps_X(0.0f)) * 512.0f / (Ps_X(512.0f) - Ps_X(0.0f));
}
static f32 Cs_PageY(f32 y) {
    return (y - Ps_Y(0.0f)) * 448.0f / (Ps_Y(448.0f) - Ps_Y(0.0f));
}
static void Cs_Text(f32 x, f32 y, char *s, f32 scale, f32 width, s32 align, u32 top, u32 bottom) {
    f32 pageW = Cs_PageX(width) - Cs_PageX(0.0f);

    Ps_Align(align);
    Ps_TextExOuter(Cs_PageX(x + sShift), Cs_PageY(y), s, scale, pageW, Cs_A(top), Cs_A(bottom), Cs_A(Ps_Rgba(0x06, 0x12, 0x38, 0x80)),
                   Cs_A(Ps_Rgba(0x06, 0x12, 0x38, 0x48)), 2.0f);
    Ps_Align(0);
}

/* The game's heading lettering: gold into red, with its bevel. For what the eye goes to first. */
static void Cs_Title(f32 x, f32 y, char *s, f32 scale, f32 width, s32 align) {
    f32 pageW = Cs_PageX(width) - Cs_PageX(0.0f);

    Ps_Align(align);
    Ps_Heading(Cs_PageX(x + sShift), Cs_PageY(y), s, scale, pageW, (s32)(128.0f * sAlpha));
    Ps_Align(0);
}

/* A texture of the game's, or a part of it: u, v in texels; the sprite in window units. */
static void Cs_Tex(MTexRes *res, f32 x0, f32 y0, f32 x1, f32 y1, s32 u0, s32 v0, s32 u1, s32 v1, s32 grey, s32 alpha) {
    CsSprite list[2];

    if (res == NULL || res->tex == NULL) {
        return;
    }
    list[0].flags = LOAD_SPR_DRAW;
    list[0].x0 = (s32)(x0 + sShift);
    list[0].y0 = (s32)y0;
    list[0].x1 = (s32)(x1 + sShift);
    list[0].y1 = (s32)y1;
    list[0].u0 = u0;
    list[0].v0 = v0;
    list[0].u1 = u1;
    list[0].v1 = v1;
    list[0].tex = 0;
    list[0].r = grey;
    list[0].g = grey;
    list[0].b = grey;
    list[0].a = alpha;
    list[1].flags = LOAD_SPR_END;
    list[1].a = 0;
    Sprite_DrawList(res, 0, 0, list);
}

#ifdef DRAGONRAGE_BTBR
extern int Btbr_PortraitFile(int chara, int costume);

#define CS_BTBR_CHIPS 48
typedef struct CsBtbrChip {
    s32 chara; /* -1 = unused */
    u32 stamp;
    void *data;
    MTexRes *pic;
    s32 w, h;
} CsBtbrChip;
static PORT_HOST CsBtbrChip sBtbrChips[CS_BTBR_CHIPS];
static PORT_HOST s32 sBtbrChipsInit;
static PORT_HOST u32 sBtbrChipTick;
static PORT_HOST s32 sBtbrLoadBudget;

static void Cs_BtbrChipsClear(void) {
    s32 i;
    int had = 0;
    if (!sBtbrChipsInit) {
        for (i = 0; i < CS_BTBR_CHIPS; i++) {
            sBtbrChips[i].chara = -1;
        }
        sBtbrChipsInit = 1;
        return;
    }
    for (i = 0; i < CS_BTBR_CHIPS; i++) {
        if (sBtbrChips[i].data != NULL) {
            had = 1;
            break;
        }
    }
    if (had) {
        sceGsSyncPath(0, 0);
    }
    for (i = 0; i < CS_BTBR_CHIPS; i++) {
        if (sBtbrChips[i].data != NULL) {
            Heap_Free(sBtbrChips[i].data);
        }
        sBtbrChips[i].chara = -1;
        sBtbrChips[i].stamp = 0;
        sBtbrChips[i].data = NULL;
        sBtbrChips[i].pic = NULL;
        sBtbrChips[i].w = 0;
        sBtbrChips[i].h = 0;
    }
    sBtbrChipTick = 0;
}

static CsBtbrChip *Cs_BtbrChipGet(s32 id) {
    s32 i, slot = 0;
    u32 oldest = 0xFFFFFFFFu;
    void *packed, *unpacked;
    MTexRes *res;
    u64 tex0;
    int fileId;

    if (!sBtbrChipsInit) {
        for (i = 0; i < CS_BTBR_CHIPS; i++) {
            sBtbrChips[i].chara = -1;
        }
        sBtbrChipsInit = 1;
    }
    for (i = 0; i < CS_BTBR_CHIPS; i++) {
        if (sBtbrChips[i].chara == id) {
            sBtbrChips[i].stamp = ++sBtbrChipTick;
            return sBtbrChips[i].pic != NULL ? &sBtbrChips[i] : NULL;
        }
    }
    if (sBtbrLoadBudget <= 0) {
        return NULL;
    }
    sBtbrLoadBudget--;
    for (i = 0; i < CS_BTBR_CHIPS; i++) {
        if (sBtbrChips[i].chara < 0) {
            slot = i;
            break;
        }
        if (sBtbrChips[i].stamp < oldest) {
            oldest = sBtbrChips[i].stamp;
            slot = i;
        }
    }
    if (sBtbrChips[slot].data != NULL) {
        sceGsSyncPath(0, 0);
        Heap_Free(sBtbrChips[slot].data);
        sBtbrChips[slot].data = NULL;
        sBtbrChips[slot].pic = NULL;
    }
    fileId = Btbr_PortraitFile(id, 0);
    if (fileId < 0 || fileId == 0x399) {
        sBtbrChips[slot].chara = id;
        sBtbrChips[slot].stamp = ++sBtbrChipTick;
        return NULL;
    }
    packed = File_LoadSync(fileId, NULL, 0);
    if (packed == NULL) {
        /* Temporary heap/I/O pressure: leave slot uncached (-1) so it retries cleanly next frame. */
        sBtbrChips[slot].chara = -1;
        return NULL;
    }
    unpacked = Sprite_Unpack(packed, NULL, NULL);
    Heap_Free(packed);
    if (unpacked == NULL) {
        sBtbrChips[slot].chara = -1;
        return NULL;
    }
    res = (MTexRes *)unpacked;
    Res_RelocateOffsets(&res, res, res);
    if (res->tex == NULL) {
        Heap_Free(unpacked);
        sBtbrChips[slot].chara = -1;
        return NULL;
    }
    tex0 = *(u64 *)(res->tex + 0x30);
    sBtbrChips[slot].chara = id;
    sBtbrChips[slot].stamp = ++sBtbrChipTick;
    sBtbrChips[slot].data = unpacked;
    sBtbrChips[slot].pic = res;
    sBtbrChips[slot].w = 1 << (s32)((tex0 >> 26) & 0xF);
    sBtbrChips[slot].h = 1 << (s32)((tex0 >> 30) & 0xF);
    return &sBtbrChips[slot];
}
#endif

/* A roster chip: the disc's chips hold their picture in 48 x 41 of their 64 x 64 (x 8..55, y 11..51). */
static void Cs_ChipAlpha(s32 id, f32 x0, f32 y0, f32 x1, f32 y1, s32 grey, s32 alpha) {
#ifdef DRAGONRAGE_BTBR
    const s32 zwTileId = 0x200;
#else
    const s32 zwTileId = 0xA5;
#endif
    if (id == zwTileId) {
        /* Golden ADDON / Studio Custom Characters tile */
        Cs_Plate(x0, y0, x1, y1, Ps_Rgba(0x88, 0x4A, 0x06, alpha), Ps_Rgba(0x38, 0x1A, 0x04, alpha));
        Cs_Frame(x0, y0, x1, y1, 2.0f, Ps_Rgba(0xFF, 0xD2, 0x40, alpha));
        Cs_Text(x0 + 2.0f, (y0 + y1) * 0.5f - 10.0f, "ADDON", 0.50f, x1 - x0 - 4.0f, 1,
                Ps_Rgba(0xFF, 0xF4, 0xB8, alpha), Ps_Rgba(0xFF, 0xB8, 0x28, alpha));
        return;
    }
    if (id > zwTileId) {
        /* Individual Studio Addon character inside the Addon grid: draw template chip + gold border */
        extern s32 Port_SkinChara(s32 skin);
        s32 ch = Port_SkinChara(id - zwTileId - 1);
        if (ch >= 0) {
            Cs_ChipAlpha(ch, x0, y0, x1, y1, grey, alpha);
        }
        Cs_Frame(x0 + 1.0f, y0 + 1.0f, x1 - 1.0f, y1 - 1.0f, 2.0f, Ps_Rgba(0xFF, 0xD2, 0x40, alpha));
        Cs_Plate(x0 + 2.0f, y0 + 2.0f, x0 + 18.0f, y0 + 15.0f, Ps_Rgba(0xA8, 0x62, 0x08, alpha), Ps_Rgba(0x64, 0x34, 0x04, alpha));
        Cs_Text(x0 + 2.0f, y0 - 1.0f, "+", 0.52f, 16.0f, 1, Ps_Rgba(0xFF, 0xF4, 0xB8, alpha), Ps_Rgba(0xFF, 0xC8, 0x40, alpha));
        return;
    }
#ifdef DRAGONRAGE_BTBR
    if (id < 0 || sV.chipPack == NULL) {
        return;
    }
    {
        u32 packCount = *(u32 *)sV.chipPack;
        MTexRes *chip = ((u32)(id + 1) < packCount) ? (MTexRes *)MPACK_AT(sV.chipPack, id + 1) : NULL;
        /* PAK3BR4 extra fighters (ID >= 165) or missing/empty chipPack slots fall back to their PAK3BR4 portrait crop. */
        if (id >= 165 || chip == NULL || chip->tex == NULL) {
            if (CS_IS_CHARA(id)) {
                CsBtbrChip *c = Cs_BtbrChipGet(id);
                if (c != NULL && c->pic != NULL && c->w > 0 && c->h > 0) {
                    s32 u0 = c->w / 8;
                    s32 u1 = c->w - c->w / 8;
                    s32 v0 = c->h / 24;
                    s32 v1 = (c->h * 42) / 100;
                    Cs_Tex(c->pic, x0, y0, x1, y1, u0, v0, u1, v1, grey, alpha);
                    return;
                }
            }
            if (chip == NULL || chip->tex == NULL) {
                return;
            }
        }
        Cs_Tex(chip, x0, y0, x1, y1, 8, 11, 56, 52, grey, alpha);
        return;
    }
#else
    if (id < 0 || id >= 0xA5) { /* (MCHR_ZW, menu/menu_d.h, and past it) */
        return;
    }
#endif
    Cs_Tex((MTexRes *)MPACK_AT(sV.chipPack, id + 1), x0, y0, x1, y1, 8, 11, 56, 52, grey, alpha);
}

static void Cs_Chip(s32 id, f32 x0, f32 y0, f32 x1, f32 y1, s32 grey) {
    Cs_ChipAlpha(id, x0, y0, x1, y1, grey, 0x80);
}

/* ---- the parts of the screen ---- */

/* reds: 0 all blue, 1 all red, 2 the rival's half red */
/* Once: the sines the round things take, kept apart from the game's state. */
enum { CS_SIDES = 12, CS_RAYS = 12, CS_RAYS2 = 20, CS_MARKS = 12 };
static PORT_HOST f32 sRoundC[CS_SIDES + 1], sRoundS[CS_SIDES + 1];
static PORT_HOST f32 sRayC[CS_RAYS][2], sRayS[CS_RAYS][2], sMarkC[CS_MARKS][2], sMarkS[CS_MARKS][2];
static PORT_HOST f32 sRay2C[CS_RAYS2][2], sRay2S[CS_RAYS2][2]; /* the two players' blend: more, thinner rays */
static PORT_HOST s32 sRoundReady;

static void Cs_RoundInit(void) {
    s32 i;

    if (sRoundReady) {
        return;
    }
    sRoundReady = 1;
    for (i = 0; i <= CS_SIDES; i++) {
        f32 a = (f32)i * (6.2831853f / CS_SIDES);

        sRoundC[i] = cosf(a);
        sRoundS[i] = sinf(a);
    }
    for (i = 0; i < CS_RAYS; i++) {
        f32 a = (f32)i * (6.2831853f / CS_RAYS);

        sRayC[i][0] = cosf(a);
        sRayS[i][0] = sinf(a);
        sRayC[i][1] = cosf(a + 0.16f);
        sRayS[i][1] = sinf(a + 0.16f);
    }
    for (i = 0; i < CS_RAYS2; i++) {
        f32 a = (f32)i * (6.2831853f / CS_RAYS2);

        sRay2C[i][0] = cosf(a);
        sRay2S[i][0] = sinf(a);
        sRay2C[i][1] = cosf(a + 0.11f);
        sRay2S[i][1] = sinf(a + 0.11f);
    }
    for (i = 0; i < CS_MARKS; i++) {
        f32 a = (f32)i * (6.2831853f / CS_MARKS);

        sMarkC[i][0] = cosf(a);
        sMarkS[i][0] = sinf(a);
        sMarkC[i][1] = cosf(a + 0.10f);
        sMarkS[i][1] = sinf(a + 0.10f);
    }
}

static void Cs_Ellipse(f32 cx, f32 cy, f32 rx, f32 ry, u32 mid, u32 edge);

/* Rays from (cx, cy), turned by the angle whose cosine and sine are tc, ts, fading out at r. */
static void Cs_Rays(s32 n, f32 (*rc)[2], f32 (*rs)[2], f32 cx, f32 cy, f32 tc, f32 ts, f32 r, u32 mid, u32 end) {
    s32 i;

    for (i = 0; i < n; i++) {
        Ps_ScreenQuad(cx, cy, cx, cy, cx + (rc[i][0] * tc - rs[i][0] * ts) * r, cy + (rs[i][0] * tc + rc[i][0] * ts) * r,
                      cx + (rc[i][1] * tc - rs[i][1] * ts) * r, cy + (rs[i][1] * tc + rc[i][1] * ts) * r, mid, mid, end, end);
    }
}

static void Cs_Backdrop(f32 cx, s32 reds) {
    f32 cy = 215.0f;
    u32 blueTop = Ps_Rgba(0x06, 0x28, 0x86, 0x80);
    u32 blueLow = Ps_Rgba(0x12, 0x68, 0xD0, 0x80);
    u32 redTop = Ps_Rgba(0x7A, 0x08, 0x10, 0x80);
    u32 redLow = Ps_Rgba(0xD4, 0x1C, 0x1C, 0x80);

    if (reds == 2) {
        /* two players: one blend, blue on the left going through violet in the middle to red on the right, no line
           between them, lighter at mid height (the colours of the user's picture) */
        static const f32 at[5] = {0.0f, 190.0f, 256.0f, 322.0f, 512.0f};
        static const f32 high[3] = {0.0f, 215.0f, 448.0f};
#define CS_RGB(r, g, b) ((u32)(r) | ((u32)(g) << 8) | ((u32)(b) << 16) | 0x80000000u)
        static const u32 tone[3][5] = {
            {CS_RGB(0x22, 0x62, 0xD2), CS_RGB(0x2A, 0x6C, 0xCE), CS_RGB(0x6E, 0x64, 0xA6), CS_RGB(0xB0, 0x42, 0x5E), CS_RGB(0xC4, 0x26, 0x36)},
            {CS_RGB(0x4A, 0x9C, 0xEC), CS_RGB(0x4A, 0x92, 0xE8), CS_RGB(0x7E, 0x78, 0xBC), CS_RGB(0xC0, 0x40, 0x60), CS_RGB(0xD6, 0x36, 0x40)},
            {CS_RGB(0x18, 0x58, 0xCC), CS_RGB(0x2A, 0x62, 0xC4), CS_RGB(0x6A, 0x5C, 0x98), CS_RGB(0xB0, 0x44, 0x66), CS_RGB(0xC4, 0x22, 0x32)},
        };
#undef CS_RGB
        s32 row;
        s32 col;

        for (row = 0; row < 2; row++) {
            for (col = 0; col < 4; col++) {
                Ps_ScreenQuad(at[col], high[row], at[col + 1], high[row], at[col], high[row + 1], at[col + 1], high[row + 1],
                              Cs_A(tone[row][col]), Cs_A(tone[row][col + 1]), Cs_A(tone[row + 1][col]), Cs_A(tone[row + 1][col + 1]));
            }
        }
        Cs_Ellipse(cx, cy, 150.0f, 170.0f, Cs_A(Ps_Rgba(0xFF, 0xFF, 0xFF, 0x16)), Cs_A(Ps_Rgba(0xFF, 0xFF, 0xFF, 0x00)));
    } else {
        Cs_Rect(0.0f, 0.0f, 512.0f, 448.0f, reds == 1 ? redTop : blueTop, reds == 1 ? redLow : blueLow);
    }
    /* rays behind the fighter, turning slowly */
    {
        f32 turn = (f32)sTick * 0.0025f;
        f32 tc = cosf(turn);
        f32 ts = sinf(turn);
        f32 r = 620.0f;
        u32 mid = Ps_Rgba(0xFF, 0xFF, 0xFF, reds == 2 ? 0x10 : 0x12);
        u32 end = Ps_Rgba(0xFF, 0xFF, 0xFF, 0x00);

        /* (each table by its own call: a pointer chosen by `cond ? a : b` breaks the 32-bit pointer step of the build) */
        if (reds == 2) {
            Cs_Rays(CS_RAYS2, sRay2C, sRay2S, cx, cy, tc, ts, r, mid, end);
        } else {
            Cs_Rays(CS_RAYS, sRayC, sRayS, cx, cy, tc, ts, r, mid, end);
        }
    }
    /* (the shade at the foot: lighter on the two players' blend, which stays bright down to the edge) */
    Cs_Rect(0.0f, 340.0f, 512.0f, 448.0f, Ps_Rgba(0x04, 0x08, 0x20, 0x00), Ps_Rgba(0x04, 0x08, 0x20, reds == 2 ? 0x20 : 0x50));
}

/* A filled ellipse, the colour going from its middle to its edge. */
static void Cs_Ellipse(f32 cx, f32 cy, f32 rx, f32 ry, u32 mid, u32 edge) {
    s32 i;

    for (i = 0; i < CS_SIDES; i++) {
        Ps_ScreenQuad(cx, cy, cx, cy, cx + sRoundC[i] * rx, cy + sRoundS[i] * ry, cx + sRoundC[i + 1] * rx, cy + sRoundS[i + 1] * ry, mid, mid, edge, edge);
    }
}

/* The band between two ellipses around one middle. */
static void Cs_Ring(f32 cx, f32 cy, f32 rx0, f32 ry0, f32 rx1, f32 ry1, u32 c) {
    s32 i;

    for (i = 0; i < CS_SIDES; i++) {
        Ps_ScreenQuad(cx + sRoundC[i] * rx0, cy + sRoundS[i] * ry0, cx + sRoundC[i + 1] * rx0, cy + sRoundS[i + 1] * ry0,
                      cx + sRoundC[i] * rx1, cy + sRoundS[i] * ry1, cx + sRoundC[i + 1] * rx1, cy + sRoundS[i + 1] * ry1, c, c, c, c);
    }
}

/* The round pedestal: its side, its top, a gold rim, marks that turn with the fighter, and a soft shadow. */
static void Cs_Pedestal(s32 side) {
    f32 cx;
    f32 cy;
    f32 rx;
    f32 ry;
    f32 h;
    s32 i;

    if (!s3D || !ChrView_PortPedestal(side, &cx, &cy, &rx, &ry)) {
        return;
    }
    if (ry < rx * 0.16f) {
        ry = rx * 0.16f; /* the camera is low: seen almost from the side it would not read as a disc */
    }
    h = ry * 0.55f;
    /* a ring of light on the floor, its dark side, its top, gold and blue rims */
    if (sRed) {
        Cs_Ellipse(cx, cy + h + 4.0f, rx * 1.3f, ry * 1.3f, Ps_Rgba(0xFF, 0x50, 0x40, 0x48), Ps_Rgba(0xFF, 0x50, 0x40, 0x00));
        Cs_Ellipse(cx, cy + h, rx, ry, Ps_Rgba(0x60, 0x0A, 0x10, 0x80), Ps_Rgba(0x3C, 0x04, 0x08, 0x80));
        Ps_ScreenQuad(cx - rx, cy, cx + rx, cy, cx - rx, cy + h, cx + rx, cy + h, Ps_Rgba(0x78, 0x0C, 0x14, 0x80),
                      Ps_Rgba(0x78, 0x0C, 0x14, 0x80), Ps_Rgba(0x3C, 0x04, 0x08, 0x80), Ps_Rgba(0x3C, 0x04, 0x08, 0x80));
        Cs_Ellipse(cx, cy, rx, ry, Ps_Rgba(0xE0, 0x28, 0x24, 0x80), Ps_Rgba(0x70, 0x08, 0x10, 0x80));
    } else {
        Cs_Ellipse(cx, cy + h + 4.0f, rx * 1.3f, ry * 1.3f, Ps_Rgba(0x50, 0xC8, 0xFF, 0x48), Ps_Rgba(0x50, 0xC8, 0xFF, 0x00));
        Cs_Ellipse(cx, cy + h, rx, ry, Ps_Rgba(0x0A, 0x1E, 0x60, 0x80), Ps_Rgba(0x04, 0x10, 0x3C, 0x80));
        Ps_ScreenQuad(cx - rx, cy, cx + rx, cy, cx - rx, cy + h, cx + rx, cy + h, Ps_Rgba(0x0C, 0x28, 0x78, 0x80),
                      Ps_Rgba(0x0C, 0x28, 0x78, 0x80), Ps_Rgba(0x04, 0x10, 0x3C, 0x80), Ps_Rgba(0x04, 0x10, 0x3C, 0x80));
        Cs_Ellipse(cx, cy, rx, ry, Ps_Rgba(0x24, 0x70, 0xE0, 0x80), Ps_Rgba(0x08, 0x20, 0x70, 0x80));
    }
    Cs_Ring(cx, cy, rx, ry, rx * 0.95f, ry * 0.93f, Ps_Rgba(0xFF, 0xD0, 0x50, 0x80));
    Cs_Ring(cx, cy, rx * 0.86f, ry * 0.85f, rx * 0.83f, ry * 0.81f, sRed ? Ps_Rgba(0xFF, 0x90, 0x70, 0x80) : Ps_Rgba(0x70, 0xE0, 0xFF, 0x80));
    {
        f32 tc = cosf(sYawOf[side]);
        f32 ts = sinf(sYawOf[side]);
        u32 c = Ps_Rgba(0xFF, 0xE4, 0x90, 0x70);

        for (i = 0; i < CS_MARKS; i++) {
            f32 ac = sMarkC[i][0] * tc - sMarkS[i][0] * ts;
            f32 as = sMarkS[i][0] * tc + sMarkC[i][0] * ts;
            f32 bc = sMarkC[i][1] * tc - sMarkS[i][1] * ts;
            f32 bs = sMarkS[i][1] * tc + sMarkC[i][1] * ts;

            Ps_ScreenQuad(cx + ac * rx * 0.94f, cy + as * ry * 0.92f, cx + bc * rx * 0.94f, cy + bs * ry * 0.92f,
                          cx + ac * rx * 0.88f, cy + as * ry * 0.87f, cx + bc * rx * 0.88f, cy + bs * ry * 0.87f, c, c, c, c);
        }
    }
    if (sRed) {
        Cs_Ellipse(cx, cy, rx * 0.62f, ry * 0.62f, Ps_Rgba(0xFF, 0xA8, 0x80, 0x30), Ps_Rgba(0xFF, 0xA8, 0x80, 0x00));
    } else {
        Cs_Ellipse(cx, cy, rx * 0.62f, ry * 0.62f, Ps_Rgba(0x90, 0xE8, 0xFF, 0x30), Ps_Rgba(0x90, 0xE8, 0xFF, 0x00));
    }
}

static void Cs_Portrait(f32 middle, f32 height) {
    MTexRes *res = sV.face;
    u64 tex0;
    s32 w;
    s32 h;
    f32 across;

    if (!sV.faceReady || res == NULL || res->tex == NULL) {
        return;
    }
#ifdef DRAGONRAGE_BTBR
    if ((uintptr_t)res->tex < 0x100000u || (uintptr_t)res->tex >= 0x70000000u) {
        return;
    }
#endif
    tex0 = *(u64 *)(res->tex + 0x30); /* the entry's GS TEX0: its size */
    w = 1 << (s32)((tex0 >> 26) & 0xF);
    h = 1 << (s32)((tex0 >> 30) & 0xF);
    across = Cs_UnitsAcross(height) * (f32)w / (f32)h;
    Cs_Tex(res, middle - across * 0.5f, 34.0f, middle + across * 0.5f, 34.0f + height, 0, 0, w, h, 0x80, (s32)(sV.faceAlpha * 128.0f));
}

static void Cs_Grid(void) {
    s32 custom = sV.showCustom;
    CsCell *cells = custom ? sV.custom : sV.cells;
    s32 count = custom ? sV.customCount : sV.cellCount;
    s32 rows = (count + MCHR_COLS - 1) / MCHR_COLS;
    s32 col = custom ? sV.customCol : sV.col;
    s32 row = custom ? sV.customRow : sV.row;
    f32 cellW = Cs_UnitsAcross(CS_CELL_H) * 48.0f / 41.0f;
    f32 gapW = Cs_UnitsAcross(CS_GAP);
    f32 panelR = CS_GRID_X + (cellW + gapW) * MCHR_COLS + gapW;
    u32 pulse;
    s32 r;
    s32 c;

    if (row < sTopRowOf[sNow]) {
        sTopRowOf[sNow] = row;
    }
    if (row >= sTopRowOf[sNow] + CS_VIS_ROWS) {
        sTopRowOf[sNow] = row - CS_VIS_ROWS + 1;
    }
    if (sTopRowOf[sNow] > rows - CS_VIS_ROWS) {
        sTopRowOf[sNow] = rows - CS_VIS_ROWS;
    }
    if (sTopRowOf[sNow] < 0) {
        sTopRowOf[sNow] = 0;
    }
    Port_GsMarker(GS_CHIP_ON);
    Port_GsMarker(GS_CHIP_OFF);
    Cs_Glass(CS_GRID_X - gapW * 2.0f, CS_GRID_Y - CS_GAP - 2.0f, panelR + gapW * 3.0f, CS_GRID_Y + (CS_CELL_H + CS_GAP) * CS_VIS_ROWS + CS_GAP + 1.0f, 7.0f,
             CS_GLASS_TOP, CS_GLASS_LOW, CS_GLASS_LINE);
    if (sNow == 0) {
        sHitGrid.x0 = CS_GRID_X - gapW * 2.0f;
        sHitGrid.y0 = CS_GRID_Y - CS_GAP - 2.0f;
        sHitGrid.x1 = panelR + gapW * 3.0f;
        sHitGrid.y1 = CS_GRID_Y + (CS_CELL_H + CS_GAP) * CS_VIS_ROWS + CS_GAP + 1.0f;
    }
    Port_GsMarker(GS_CHIP_ON);
    for (r = 0; r < CS_VIS_ROWS; r++) {
        for (c = 0; c < MCHR_COLS; c++) {
            s32 at = c + (r + sTopRowOf[sNow]) * MCHR_COLS;
            f32 x0 = CS_GRID_X + gapW + c * (cellW + gapW);
            f32 y0 = CS_GRID_Y + r * (CS_CELL_H + CS_GAP);

            if (sNow == 0) {
                sHitCellValid[r][c] = 0;
            }
            if (at >= count || cells[at].id == MCHR_EMPTY) {
                continue;
            }
            if (sNow == 0) {
                sHitCell[r][c].x0 = x0;
                sHitCell[r][c].y0 = y0;
                sHitCell[r][c].x1 = x0 + cellW;
                sHitCell[r][c].y1 = y0 + CS_CELL_H;
                sHitCellValid[r][c] = 1;
            }
            Cs_Chip(cells[at].id, x0, y0, x0 + cellW, y0 + CS_CELL_H, 0x80);
        }
    }
    Port_GsMarker(GS_CHIP_OFF);
    /* A DP battle: each fighter's cost on its chip, as the game's own screen shows it (only the one under the cursor
       had it, in the details), so a team can be put together at a glance. */
    if (sV.dpMax > 0) {
        for (r = 0; r < sHitVisRows; r++) {
            for (c = 0; c < MCHR_COLS; c++) {
                s32 at = c + (r + sTopRowOf[sNow]) * MCHR_COLS;
                f32 x0 = CS_GRID_X + gapW + c * (cellW + gapW);
                f32 y0 = CS_GRID_Y + r * (CS_CELL_H + CS_GAP);
                char dp[8];

                if (at >= count || !CS_IS_CHARA(cells[at].id)) {
                    continue;
                }
                snprintf(dp, sizeof(dp), "%d", (int)ChrTbl_GetCost(cells[at].id));
                Cs_Text(x0, y0 + CS_CELL_H - 19.0f, dp, 0.52f, cellW - Cs_UnitsAcross(2.0f), 2, Ps_Rgba(0xFF, 0xEC, 0xA8, 0x80),
                        Ps_Rgba(0xFF, 0xC0, 0x50, 0x80));
            }
        }
    }
    /* the cursor over the chips, and how far down the list is */
    if (row >= sTopRowOf[sNow] && row < sTopRowOf[sNow] + CS_VIS_ROWS) {
        f32 x0 = CS_GRID_X + gapW + col * (cellW + gapW);
        f32 y0 = CS_GRID_Y + (row - sTopRowOf[sNow]) * (CS_CELL_H + CS_GAP);
        s32 glow = 0x50 + ((sTick & 31) < 16 ? (sTick & 31) : 31 - (sTick & 31)) * 3;

        pulse = Ps_Rgba(0xFF, 0xD8, 0x30, 0x80);
        Cs_Rect(x0, y0, x0 + cellW, y0 + CS_CELL_H, Ps_Rgba(0xFF, 0xE8, 0x80, glow / 4), Ps_Rgba(0xFF, 0xE8, 0x80, 0));
        Cs_Frame(x0 - 1.0f, y0 - 1.0f, x0 + cellW + 1.0f, y0 + CS_CELL_H + 1.0f, 3.0f, pulse);
    }
    if (sSplit && sV.done) {
        f32 tall = (CS_CELL_H + CS_GAP) * CS_VIS_ROWS;

        Cs_Rect(CS_GRID_X - gapW, CS_GRID_Y - CS_GAP, panelR, CS_GRID_Y + tall + CS_GAP, Ps_Rgba(0x02, 0x08, 0x20, 0x58), Ps_Rgba(0x02, 0x08, 0x20, 0x58));
        Cs_Title((CS_GRID_X + panelR) * 0.5f, CS_GRID_Y + tall * 0.5f - 24.0f, (char *)Cs_Words(W_READY), 1.2f, panelR - CS_GRID_X, 1);
    }
    if (rows > CS_VIS_ROWS) {
        f32 top = CS_GRID_Y;
        f32 tall = (CS_CELL_H + CS_GAP) * CS_VIS_ROWS;
        f32 x = panelR + gapW;
        f32 w = Cs_UnitsAcross(4.0f);

        Cs_Rect(x, top, x + w, top + tall, Ps_Rgba(0, 0, 0, 0x30), Ps_Rgba(0, 0, 0, 0x30));
        Cs_Rect(x, top + tall * sTopRowOf[sNow] / rows, x + w, top + tall * (sTopRowOf[sNow] + CS_VIS_ROWS) / rows,
                Ps_Rgba(0xFF, 0xFF, 0xFF, 0x70), Ps_Rgba(0xFF, 0xFF, 0xFF, 0x70));
    }
}

static f32 Cs_Heading(f32 x0, f32 x1, f32 y, s32 word) {
    Cs_Plate(x0, y, x1, y + 19.0f, sRed ? Ps_Rgba(0x70, 0x10, 0x14, 0x78) : Ps_Rgba(0x0C, 0x2C, 0x70, 0x78),
             sRed ? Ps_Rgba(0x4C, 0x08, 0x0C, 0x60) : Ps_Rgba(0x06, 0x1C, 0x4C, 0x60));
    Cs_Rect(x0, y, x0 + Cs_UnitsAcross(3.0f), y + 19.0f, Ps_Rgba(0xFF, 0xC8, 0x40, 0x80), Ps_Rgba(0xE0, 0x80, 0x10, 0x80));
    Cs_Text(x0 + Cs_UnitsAcross(8.0f), y - 3.0f, (char *)Cs_Words(word), 0.58f, x1 - x0 - 10.0f, 0,
            Ps_Rgba(0xFF, 0xEC, 0xA8, 0x80), Ps_Rgba(0xFF, 0xC0, 0x50, 0x80));
    return y + 23.0f;
}

/* The list of forms has two rows only where it has the room for them: six or seven on the screen of one. */
s32 PortCharSel_FormRowSize(s32 count, s32 split, s32 team) {
    return !split && !team && count >= 6 ? (count + 1) / 2 : count;
}

s32 PortCharSel_FormOtherRow(s32 count, s32 form, s32 split, s32 team) {
    s32 size = PortCharSel_FormRowSize(count, split, team);
    s32 other;

    if (size >= count || form < 0 || form >= count) {
        return -1;
    }
    other = form < size ? form + size : form - size;
    return other < count ? other : count - 1;
}

/* The height of the chips, for that many in a row, so that they fit in the room there is.
   unit: how many units across a chip is for each unit of its height; gapW: the gap across, gapH: down. */
#define CS_FORM_TALL 36.0f
static f32 Cs_FormFit(s32 n, s32 perRow, f32 width, f32 room, f32 unit, f32 gapW, f32 gapH) {
    s32 rows = (n + perRow - 1) / perRow;
    f32 byWidth = (width - gapW * (f32)(perRow - 1)) / (f32)perRow / unit;
    f32 byRoom = (room - gapH * (f32)(rows - 1)) / (f32)rows;
    f32 tall = byWidth < byRoom ? byWidth : byRoom;

    return tall < CS_FORM_TALL ? tall : CS_FORM_TALL;
}

/* One row of a list, or a cell of a row. */
static void Cs_Choice(f32 a, f32 b, f32 y, f32 tall, char *text, s32 lit, s32 active, f32 scale) {
    Cs_Plate(a, y, b, y + tall, lit ? Ps_Rgba(0xFF, 0xD0, 0x40, 0x80) : sRed ? Ps_Rgba(0xA4, 0x18, 0x1C, 0x70) : Ps_Rgba(0x16, 0x4C, 0xA4, 0x70),
             lit ? Ps_Rgba(0xE0, 0x80, 0x10, 0x80) : sRed ? Ps_Rgba(0x68, 0x0C, 0x10, 0x70) : Ps_Rgba(0x08, 0x28, 0x68, 0x70));
    if (lit && active) {
        s32 glow = (sTick & 31) < 16 ? (sTick & 31) : 31 - (sTick & 31);

        Cs_Rect(a, y, b, y + 2.0f, Ps_Rgba(255, 255, 255, 0x50 + glow * 3), Ps_Rgba(255, 255, 255, 0x50 + glow * 3));
        Cs_Rect(a, y + tall - 2.0f, b, y + tall, Ps_Rgba(255, 255, 255, 0x50 + glow * 3), Ps_Rgba(255, 255, 255, 0x50 + glow * 3));
    }
    Cs_Text((a + b) * 0.5f, y + tall * 0.5f - PS_CELL_UNITS * scale * 0.5f, text, scale, b - a - 6.0f, 1,
            Ps_Rgba(255, 255, 255, 0x80), lit ? Ps_Rgba(0xFF, 0xF4, 0xD0, 0x80) : Ps_Rgba(0xC8, 0xDC, 0xFF, 0x80));
}

static void Cs_Details(f32 x0, f32 x1, f32 y, f32 tabY) {
    s32 chara = sV.chara;
    s32 stack = sSplit || sNarrow; /* the details under the roster */
    f32 inset = Cs_UnitsAcross(4.0f);
    f32 tx = stack && sNow == 0 ? x0 + inset : x1 - inset; /* inner breathing room so text never touches glass edge */
    f32 tw = x1 - x0 - inset * 2.0f;
    s32 al = stack && sNow == 0 ? 0 : 2;
    f32 small = stack ? 0.8f : 1.0f;
    char name[128];
    char form[128];
    char line[64];
    s32 who;
    s32 want = sV.tabWant;

    /* the panel of who it is; then the one of what follows, as far down as it goes (the same sums as below) */
    {
        f32 pad = Cs_UnitsAcross(4.0f);
        f32 nameEnd = y + (17.0f + 35.0f + 20.0f) * small;
        f32 end = nameEnd + 6.0f + 21.0f * small;
        s32 at = sV.col + sV.row * MCHR_COLS;

        Cs_Glass(x0 - pad, y - 3.0f, x1 + pad, nameEnd + 1.0f, 6.0f, CS_GLASS_TOP, CS_GLASS_LOW, CS_GLASS_LINE);
        if (sV.isTeam) {
            end += 23.0f + 34.0f + 6.0f + (sV.dpMax > 0 ? 18.0f : 0.0f) + 22.0f;
        }
        /* (stretches as the list of forms opens, and back) */
        if (sFormOf[sNow] > 0.0f && !sV.showCustom && sV.col >= 0 && sV.row >= 0 && at < sV.cellCount) {
            CsCell *cell = &sV.cells[at];

            if (cell->formCount > 0 && cell->id != MCHR_RANDOM && cell->id != MCHR_LOCKED && cell->id != MCHR_EMPTY) {
                s32 n = cell->formCount < 7 ? cell->formCount : 7;
                s32 per = PortCharSel_FormRowSize(n, sSplit, sV.isTeam);
                f32 topY = end + 23.0f;
                f32 chip = Cs_FormFit(n, per, x1 - x0, (stack ? 444.0f : 253.0f) - topY, sAcrossPerDown * 48.0f / 41.0f, Cs_UnitsAcross(3.0f), 3.0f);
                s32 rows = (n + per - 1) / per;
                f32 open = topY + (f32)rows * chip + (f32)(rows - 1) * 3.0f + 6.0f;
                f32 t = sFormOf[sNow];

                end += (open - end) * t * t * (3.0f - 2.0f * t);
            }
        }
        Cs_Glass(x0 - pad, nameEnd + 5.0f, x1 + pad, end, 6.0f, CS_GLASS_TOP, CS_GLASS_LOW, sV.formActive ? CS_GLASS_GOLD : CS_GLASS_LINE);
    }
    who = sV.players == 2 ? W_CPU : sV.side == 0 ? W_P1 : sV.players == 0 ? W_CPU : W_P2;
    Cs_Text(tx, y, (char *)Cs_Words(who), 0.6f, tw, al, Ps_Rgba(0xD8, 0xEE, 0xFF, 0x80), Ps_Rgba(0x98, 0xCC, 0xFF, 0x80));
    y += 17.0f * small;
    name[0] = form[0] = 0;
    if (chara == MCHR_RANDOM) {
        Ps_Copy(name, Cs_Words(W_RANDOM), sizeof(name));
    } else if (chara == MCHR_LOCKED) {
        Ps_Copy(name, Cs_Words(W_LOCKED), sizeof(name));
    } else if (chara == MCHR_CUSTOM) {
        Ps_Copy(name, Cs_Words(W_SAVED), sizeof(name));
    } else if (CS_IS_CHARA(chara)) {
        Cs_SkinText(name, sizeof(name), sV.nameText, chara, sV.color, 0, sV.side);
        Cs_SkinText(form, sizeof(form), sV.formText, chara, sV.color, 1, sV.side);
    }
    Cs_Title(tx, y, name, 1.15f * small, tw, al);
    y += 35.0f * small;
    if (form[0] != 0) {
        Cs_Text(tx, y, form, 0.62f, tw, al, Ps_Rgba(0xFF, 0xEC, 0xA8, 0x80), Ps_Rgba(0xFF, 0xC0, 0x50, 0x80));
    }
    y += 20.0f * small + 6.0f;
    if (CS_IS_CHARA(chara)) {
        snprintf(line, sizeof(line), "%s: %d DP", Cs_Words(W_COST), (int)ChrTbl_GetCost(chara));
        Cs_Text(tx, y, line, 0.56f, tw, al, Ps_Rgba(255, 255, 255, 0x80), Ps_Rgba(0xD8, 0xE8, 0xFF, 0x80));
    }
    y += 21.0f * small;

    /* a team's fighters, the one being chosen lit */
    if (sV.isTeam) {
        f32 tall = 34.0f;
        f32 w = Cs_UnitsAcross(tall) * 48.0f / 41.0f;
        s32 i;

        y = Cs_Heading(x0, x1, y, W_TEAM);
        Port_GsMarker(GS_CHIP_ON);
        for (i = 0; i < CS_TEAM_MAX; i++) {
            f32 a = x0 + i * (w + Cs_UnitsAcross(3.0f));

            Cs_Rect(a, y, a + w, y + tall, Ps_Rgba(0x06, 0x1C, 0x4C, 0x60), Ps_Rgba(0x06, 0x1C, 0x4C, 0x40));
            if (CS_IS_CHARA(sV.teamChara[i])) {
                Cs_Chip(sV.teamChara[i], a, y, a + w, y + tall, 0x80);
            }
            if (i == sV.cur) {
                Cs_Frame(a - 1.0f, y - 1.0f, a + w + 1.0f, y + tall + 1.0f, 2.0f,
                         sV.teamActive ? Ps_Rgba(0xFF, 0xFF, 0xFF, 0x80) : Ps_Rgba(0xFF, 0xD8, 0x30, 0x80));
            }
        }
        Port_GsMarker(GS_CHIP_OFF);
        y += tall + 6.0f;
        /* the game's own End plate (cursor past the last slot): X there closes the team */
        {
            f32 b = x0 + CS_TEAM_MAX * w + (CS_TEAM_MAX - 1) * Cs_UnitsAcross(3.0f);
            f32 ex1 = b < x1 ? b : x1;

            if (sNow == 0) {
                sHitEnd.x0 = x0; sHitEnd.y0 = y; sHitEnd.x1 = ex1; sHitEnd.y1 = y + 18.0f;
                sHitEndValid = 1;
            }
            Cs_Choice(x0, ex1, y, 18.0f, (char *)Cs_Words(W_END), sV.cur >= CS_TEAM_MAX, sV.teamActive, 0.5f);
            y += 22.0f;
        }
        if (sV.dpMax > 0) {
            snprintf(line, sizeof(line), "DP %d / %d", (int)sV.cost, (int)sV.dpMax);
            Cs_Text(tx, y - 2.0f, line, 0.56f, x1 - x0, al, Ps_Rgba(0xFF, 0xEC, 0xA8, 0x80), Ps_Rgba(0xFF, 0xC0, 0x50, 0x80));
            y += 18.0f;
        }
    }

    /* The forms of the cell under the cursor: only once it is chosen (the game's own step, with its sound), opening
       from the first chip. Their room is kept while closed, so nothing below moves as they open. */
    {
        CsCell *cell = NULL;
        s32 at = sV.col + sV.row * MCHR_COLS;
        s32 open;

        if (!sV.showCustom && sV.col >= 0 && sV.row >= 0 && at < sV.cellCount) {
            cell = &sV.cells[at];
            if (cell->formCount <= 0 || cell->id == MCHR_RANDOM || cell->id == MCHR_LOCKED || cell->id == MCHR_EMPTY) {
                cell = NULL;
            }
        }
        /* (two teams on one screen have no room for it but in its own step) */
        open = cell != NULL && (sV.formActive || (!(stack && sV.isTeam) && (sV.tabWant || sV.done)));
        if (cell == NULL || (!open && at != sFormCell[sNow])) {
            sFormOf[sNow] = 0.0f; /* the list closing is not to show another fighter's forms */
        }
        sFormCell[sNow] = at;
        sFormOf[sNow] += open ? 0.16f : -0.25f;
        if (sFormOf[sNow] < 0.0f) {
            sFormOf[sNow] = 0.0f;
        } else if (sFormOf[sNow] > 1.0f) {
            sFormOf[sNow] = 1.0f;
        }
        if (cell != NULL && !(stack && sV.isTeam && !open && sFormOf[sNow] <= 0.0f)) {
            s32 n = cell->formCount < 7 ? cell->formCount : 7;
            f32 gapW = Cs_UnitsAcross(3.0f);
            f32 t = sFormOf[sNow];
            s32 perRow;
            s32 rows;
            s32 i;
            f32 tall;
            f32 w;
            f32 top = y + 23.0f;

            /* (over a whole screen the tab comes under the list and has to end on the screen too) */
            perRow = PortCharSel_FormRowSize(n, sSplit, sV.isTeam);
            tall = Cs_FormFit(n, perRow, x1 - x0, (stack ? 444.0f : 253.0f) - top, Cs_UnitsAcross(1.0f) * 48.0f / 41.0f, gapW, 3.0f);
            w = Cs_UnitsAcross(tall) * 48.0f / 41.0f;
            rows = (n + perRow - 1) / perRow;
            if (t > 0.0f) {
                sAlpha = t * t * (3.0f - 2.0f * t);
                Cs_Heading(x0, x1, y, W_FORMS);
                Port_GsMarker(GS_CHIP_ON);
                for (i = 0; i < n; i++) {
                    /* one after the other */
                    f32 p = (t * (f32)(n + 2) - (f32)i) * 0.5f;
                    f32 a;
                    f32 b = top + (f32)(i / perRow) * (tall + 3.0f);

                    if (p <= 0.0f) {
                        continue;
                    }
                    p = p > 1.0f ? 1.0f : p * p * (3.0f - 2.0f * p);
                    a = x0 + (f32)(i % perRow) * (w + gapW) * p;
                    if (sNow == 0 && i < 7) {
                        sHitForm[i].x0 = a; sHitForm[i].y0 = b; sHitForm[i].x1 = a + w; sHitForm[i].y1 = b + tall;
                        sHitFormCount = n;
                    }
                    Cs_ChipAlpha(cell->form[i], a, b, a + w, b + tall, cell->form[i] == chara ? 0x80 : 0x50, (s32)(128.0f * p));
                    if (cell->form[i] == chara) {
                        sAlpha = p;
                        Cs_Frame(a - 1.0f, b - 1.0f, a + w + 1.0f, b + tall + 1.0f, 2.0f,
                                 sV.formActive ? Ps_Rgba(0xFF, 0xFF, 0xFF, 0x80) : Ps_Rgba(0xFF, 0xD8, 0x30, 0x80));
                        sAlpha = t * t * (3.0f - 2.0f * t);
                    }
                }
                Port_GsMarker(GS_CHIP_OFF);
                sAlpha = 1.0f;
            }
            y = top + (f32)rows * tall + (f32)(rows - 1) * 3.0f + 8.0f;
        }
    }

    /* The tab of what the step asks for: it comes in from the screen's edge when the fighter is chosen and goes back
       with the triangle. The item sets are chosen with up and down, as a list; the costume with left and right. */
    sTabOf[sNow] += ((want ? 1.0f : 0.0f) - sTabOf[sNow]) * 0.2f;
    if (sTabOf[sNow] > 0.01f) {
        f32 t = sTabOf[sNow];
        f32 e = t * t * (3.0f - 2.0f * t);
        s32 i;

        if (tabY > 0.0f) {
            y = tabY; /* (in a half: over the roster) */
        }
        sShift = (1.0f - e) * (x1 - x0 + 14.0f) * (stack && sNow == 0 ? -1.0f : 1.0f);
        sAlpha = e;
        Cs_Glass(x0 - Cs_UnitsAcross(4.0f), y - 4.0f, x1 + Cs_UnitsAcross(4.0f), y + 188.0f, 6.0f, CS_GLASS_TOP, CS_GLASS_LOW, CS_GLASS_GOLD);
        y = Cs_Heading(x0, x1, y, W_CUSTOM);
        if (sNow == 0) sHitPlateCount = sV.plateCount < 4 ? sV.plateCount : 4;
        for (i = 0; i < sV.plateCount && i < 4; i++) {
            if (sNow == 0) {
                sHitPlate[i].x0 = x0; sHitPlate[i].y0 = y; sHitPlate[i].x1 = x1; sHitPlate[i].y1 = y + 25.0f;
            }
            Cs_Choice(x0, x1, y, 25.0f, (char *)Cs_Words(W_NORMAL + i), i == sV.plate, sV.plateActive, 0.56f);
            y += 27.0f;
        }
        y += 3.0f;
        y = Cs_Heading(x0, x1, y, W_COSTUME);
        {
            s32 cMax = sV.colorCount < 10 ? sV.colorCount : 10;
            s32 perRow = cMax > 5 ? (cMax + 1) / 2 : (cMax > 0 ? cMax : 1);
            f32 rowH = cMax > 5 ? 19.0f : 28.0f;
            f32 rowStep = cMax > 5 ? 21.0f : 30.0f;
            f32 tScale = cMax > 5 ? 0.56f : 0.72f;
            if (sNow == 0) sHitColorCount = cMax;
            for (i = 0; i < cMax; i++) {
                s32 r = i / perRow;
                s32 c = i % perRow;
                s32 rowCols = (r == 0) ? perRow : (cMax - perRow);
                f32 w = (x1 - x0) / (f32)(rowCols > 0 ? rowCols : 1);
                f32 cy = y + (f32)r * rowStep;
                char digit[4];

                if (sNow == 0) {
                    sHitColor[i].x0 = x0 + w * c; sHitColor[i].y0 = cy;
                    sHitColor[i].x1 = x0 + w * (c + 1) - Cs_UnitsAcross(3.0f); sHitColor[i].y1 = cy + rowH;
                }
                s32 activeCol = (sV.color >= 8 && sV.color >= cMax) ? ((sV.color - 8) & 3) : sV.color;
                snprintf(digit, sizeof(digit), "%d", (int)(i + 1));
                Cs_Choice(x0 + w * c, x0 + w * (c + 1) - Cs_UnitsAcross(3.0f), cy, rowH, digit, i == activeCol, sV.colorActive, tScale);
            }
        }
        sShift = 0.0f;
        sAlpha = 1.0f;
    }
}

/* The buttons and their words, all on the middle line of their box. */
static void Cs_Foot(f32 at) {
    f32 mid = 426.0f;
    f32 y = Cs_PageY(mid);
    f32 x = Cs_PageX(at);
    f32 step = Ps_X(82.0f) - Ps_X(0.0f);
    u32 top = Ps_Rgba(255, 255, 255, 0x80);
    u32 bottom = Ps_Rgba(0xD8, 0xE8, 0xFF, 0x80);
    f32 textY = mid - PS_CELL_UNITS * 0.6f * 0.5f;
    f32 word = at + Cs_UnitsAcross(26.0f);
    f32 okW = Ps_TextWidth((char *)Cs_Words(W_OK), 0.6f) * (Ps_X(1.0f) - Ps_X(0.0f));
    f32 backW = Ps_TextWidth((char *)Cs_Words(W_BACK), 0.6f) * (Ps_X(1.0f) - Ps_X(0.0f));
    f32 right = word + step + backW;

    /* Lean footer faithful to original BT3 menu bar, with direct touch hitboxes for Confirm and Back. */
    Cs_Glass(at - Cs_UnitsAcross(10.0f), 409.0f, right + Cs_UnitsAcross(14.0f), 443.0f, 12.0f, CS_GLASS_TOP, CS_GLASS_LOW, CS_GLASS_GOLD);
    Ps_Button(0, x + 8.0f, y, 22.0f);
    Cs_Text(word, textY, (char *)Cs_Words(W_OK), 0.6f, 0.0f, 0, top, bottom);
    Ps_Button(2, x + 90.0f, y, 22.0f);
    Cs_Text(word + step, textY, (char *)Cs_Words(W_BACK), 0.6f, 0.0f, 0, top, bottom);
    sHitFootOk.x0 = at - Cs_UnitsAcross(10.0f);
    sHitFootOk.y0 = 406.0f;
    sHitFootOk.x1 = word + okW + Cs_UnitsAcross(10.0f);
    sHitFootOk.y1 = 446.0f;
    sHitFootBack.x0 = word + step - Cs_UnitsAcross(22.0f);
    sHitFootBack.y0 = 406.0f;
    sHitFootBack.x1 = right + Cs_UnitsAcross(14.0f);
    sHitFootBack.y1 = 446.0f;
}

/* The items of a set, in the screen's own look (the panel's movie still runs behind, not shown: its input is the
   game's). */
static void Cs_Items(s32 side) {
    ItemPanel *p = gItemPanel[side];
    s32 want = (p->flags & ITEMPANEL_SHOWN) && !(p->flags & ITEMPANEL_CLOSING);
    f32 x1 = sSplit && side == 0 ? 250.0f : 502.0f;
    f32 x0 = x1 - Cs_UnitsAcross(sSplit ? 235.0f : 300.0f);
    f32 y = 48.0f;
    f32 e;
    s32 i;
    char line[96];

    sItemOf[side] += ((want ? 1.0f : 0.0f) - sItemOf[side]) * 0.2f;
    if (sItemOf[side] <= 0.01f) {
        return;
    }
    e = sItemOf[side] * sItemOf[side] * (3.0f - 2.0f * sItemOf[side]);
    sAlpha = e;
    if (sSplit) {
        Cs_Rect(side ? 256.0f : 0.0f, 0.0f, side ? 512.0f : 256.0f, 448.0f, Ps_Rgba(0x02, 0x08, 0x20, 0x48), Ps_Rgba(0x02, 0x08, 0x20, 0x58));
    } else {
        Cs_Rect(0.0f, 0.0f, 512.0f, 448.0f, Ps_Rgba(0x02, 0x08, 0x20, 0x48), Ps_Rgba(0x02, 0x08, 0x20, 0x58));
    }
    sShift = (1.0f - e) * (x1 - x0 + 14.0f) * (sSplit && side == 0 ? -1.0f : 1.0f);
    Cs_Glass(x0 - Cs_UnitsAcross(6.0f), y - 8.0f, x1 + Cs_UnitsAcross(6.0f), y + 352.0f, 8.0f, Ps_Rgba(0x12, 0x40, 0xA8, 0x78), Ps_Rgba(0x04, 0x16, 0x58, 0x7C), CS_GLASS_LINE);
    Cs_Title(x0, y - 8.0f, (char *)Cs_Words(W_NORMAL + (p->set >= 0 && p->set <= 3 ? p->set : 0)), 0.8f, (x1 - x0) * 0.5f, 0);
    /* how many of the slots the items take */
    snprintf(line, sizeof(line), "%d / %d", (int)p->used, (int)p->limit);
    Cs_Text(x1, y - 6.0f, line, 0.7f, 0.0f, 2, Ps_Rgba(0xFF, 0xEC, 0xA8, 0x80), Ps_Rgba(0xFF, 0xC0, 0x50, 0x80));
    y += 24.0f;
    if (side == sViews[0].side) sHitItemCount = ITEMPANEL_ROWS < 8 ? ITEMPANEL_ROWS : 8;
    for (i = 0; i < ITEMPANEL_ROWS; i++) {
        s32 id = p->item.id[i];
        s32 lit = p->cursor == i;
        s32 usable = i < p->count || i == ITEMPANEL_BACK;

        if (side == sViews[0].side && i < 8) {
            sHitItem[i].x0 = x0; sHitItem[i].y0 = y; sHitItem[i].x1 = x1; sHitItem[i].y1 = y + 34.0f;
        }

        line[0] = 0;
        if (i == ITEMPANEL_BACK) {
            Ps_Copy(line, Cs_Words(W_BACK), sizeof(line));
        } else if (id != 0) {
            Cs_Line(line, sizeof(line), (u32 *)p->text[2], id - 1);
        } else if (usable) {
            Ps_Copy(line, Cs_Words(W_EMPTY), sizeof(line));
        }
        if (!usable) {
            f32 keep = sAlpha;

            sAlpha = keep * 0.4f;
            Cs_Choice(x0, x1, y, 34.0f, line, 0, 0, 0.56f);
            sAlpha = keep;
        } else {
            Cs_Choice(x0, x1, y, 34.0f, line, lit, lit, 0.56f);
        }
        /* its cost in slots, as pips */
        if (i != ITEMPANEL_BACK && id != 0) {
            s32 cost = p->items[id - 1].slots;
            s32 n;

            for (n = 0; n < cost && n < 7; n++) {
                f32 px = x1 - Cs_UnitsAcross(22.0f) - n * Cs_UnitsAcross(9.0f);

                Cs_Rect(px, y + 13.0f, px + Cs_UnitsAcross(6.0f), y + 21.0f, Ps_Rgba(0xFF, 0xE4, 0x90, 0x80), Ps_Rgba(0xE0, 0x90, 0x20, 0x80));
            }
        }
        y += 36.0f;
    }
    sShift = 0.0f;
    sAlpha = 1.0f;
}

/* ---- what menu_c_e.c calls ---- */

/* Whether the select about to open is the new one (roster, fighter in 3D). The Z Warriors' CUSTOM tile is then left
   out of the grid: the new screen cannot draw it (the game stopped there, a phone's log, 2026-11-27); the editor's own
   "Character select" preview keeps the game's screen, with the tile. */
s32 PortCharSel_UsesNew(void) {
    extern s32 gPortZwSelPreview; /* menu/port_zw.c */
    const char *env = getenv("BT3_SELECT_CLASSIC");
    s32 mode = env != NULL ? atoi(env) : Port_Setting("select_classic", 0);

    return !PortGame_IsBT4() && !gPortZwSelPreview && mode != 1;
}

/* Right after the screen's Init. allow: this game and this moment take the new screen at all (not a fight's practice
   roster, which runs inside a fight on every peer). */
void PortCharSel_Begin(s32 allow) {
    const char *env = getenv("BT3_SELECT_CLASSIC");
    s32 mode = env != NULL ? atoi(env) : Port_Setting("select_classic", 0);
    s32 i;

    {
        extern s32 gPortZwSelPreview;

        sOn = allow && !gPortZwSelPreview && mode != 1;
        sRebuild = sOn && mode == 2;
    }
    s3D = sOn && Port_WorldCan();
    sTick = 0;
    sSplit = 0;
    sInScene = 0;
    sHitVisRows = sRebuild ? CS_RB_VIS_ROWS : CS_VIS_ROWS;
    for (i = 0; i < 2; i++) {
        sTopRowOf[i] = 0;
        sWantChara[i] = sWantCostume[i] = sShownChara[i] = sShownCostume[i] = -1;
        sRest[i] = 0;
        sYawOf[i] = 0.0f;
        sTabOf[i] = 0.0f;
        sItemOf[i] = 0.0f;
        sFormOf[i] = 0.0f;
        sFormCell[i] = -1;
        sRbChara[i] = (i == 1) ? 0 : -1;
        sRbCostume[i] = 0;
        sRbRow[i] = 0;
        sRbCol[i] = 0;
        sRbHas[i] = 0;
        sRbName[i][0] = 0;
        sRbForm[i][0] = 0;
    }
}

/* Right before the screen's Term (and before the battle is set up). */
void PortCharSel_End(void) {
#ifdef DRAGONRAGE_BTBR
    Cs_BtbrChipsClear();
#endif
    if (sInScene) {
        Port_MenuScene3D(0);
        sInScene = 0;
    }
    if (s3D) {
        ChrView_PortEnd();
    }
    s3D = 0;
    sOn = 0;
    sRebuild = 0;
    sSplit = 0;
}

/* A session was left with the screen up: the game's state goes back to before it (Port_SessionReturn), past the End
   of the screen, and what is here is the machine's, not put back with it. Only that is cleared: the state that
   comes back has its own idea of the 3D view. */
void PortCharSel_Abandon(void) {
    extern void PortStageSel_Off(void); /* menu/port_stagesel.c */

#ifdef DRAGONRAGE_BTBR
    Cs_BtbrChipsClear();
#endif
    PortStageSel_Off();
    if (s3D) {
        ChrView_PortEnd();
    }
    s3D = 0;
    sOn = 0;
    sRebuild = 0;
    sSplit = 0;
    sInScene = 0;
}

/* Non-zero: the screen's Draw shows this one instead of its own (asked with the screen in its stage choice or leaving). */
s32 PortCharSel_Shown(s32 stagePhase) {
    return sOn && !stagePhase;
}

void PortCharSel_MuteOn(void) {
    Port_GsMarker(GS_MUTE_ON);
}

/* Once a frame, before the screen is drawn: what it shows now, which models are wanted, and the 3D view on or off. */
void PortCharSel_Frame(const CsView *view, s32 split, s32 stagePhase) {
    s32 scene = s3D && PortCharSel_Shown(stagePhase);
    s32 i;

    sSplit = split != 0;
    sViews[0] = view[0];
    if (sSplit) {
        sViews[1] = view[1];
    }
    sV = sViews[0];
    sNow = 0;
    sTick++;
#ifdef DRAGONRAGE_BTBR
    /* Cap to 1 uncached portrait chip load per frame so 250+ roster scrolling stays locked at 60 FPS on Mali/Adreno. */
    sBtbrLoadBudget = 1;
#endif
    sInScene = scene;
    Port_MenuScene3D(scene);
    if (!scene) {
        return;
    }
    for (i = 0; i < (sSplit ? 2 : 1); i++) {
        s32 slot = (sRebuild && !sSplit) ? (sViews[0].side == 1 ? 1 : 0) : i;
        if (sViews[i].chara != sWantChara[slot] || sViews[i].color != sWantCostume[slot]) {
            sWantChara[slot] = sViews[i].chara;
            sWantCostume[slot] = sViews[i].color;
            sRest[slot] = 0;
        } else if (sRest[slot] < CS_WAIT) {
            sRest[slot]++;
        }
        if (sRest[slot] >= CS_WAIT) {
            sShownChara[slot] = sWantChara[slot];
            /* (the cursor keeps the last fighter's costume: a number this one may not have, whose file is empty) */
            sShownCostume[slot] = sWantCostume[slot];
            if (CS_IS_CHARA(sWantChara[slot])) {
#ifdef DRAGONRAGE_BTBR
                /* Keep Studio Addon skin codes intact while still wrapping disc costumes (up to 10 on char 79, 8 on others). */
                s32 discMax = (sWantChara[slot] == 79) ? 10 : 8;
                if (sShownCostume[slot] < discMax) {
                    ChrTbl_WrapCostume(sWantChara[slot], &sShownCostume[slot]);
                }
#else
                if (sShownCostume[slot] < 8) {
                    ChrTbl_WrapCostume(sWantChara[slot], &sShownCostume[slot]);
                }
#endif
            } else {
                sShownChara[slot] = -1;
            }
        }
        if (sRebuild) {
            sRbChara[slot] = sViews[i].chara;
            sRbCostume[slot] = sViews[i].color;
            sRbRow[slot] = sViews[i].row;
            sRbCol[slot] = sViews[i].col;
            sRbHas[slot] = 1;
            if (CS_IS_CHARA(sViews[i].chara)) {
                Cs_SkinText(sRbName[slot], sizeof(sRbName[slot]), sViews[i].nameText, sViews[i].chara, sViews[i].color, 0, slot);
                Cs_SkinText(sRbForm[slot], sizeof(sRbForm[slot]), sViews[i].formText, sViews[i].chara, sViews[i].color, 1, slot);
            } else if (sViews[i].chara == MCHR_RANDOM) {
                Ps_Copy(sRbName[slot], Cs_Words(W_RANDOM), sizeof(sRbName[slot]));
                sRbForm[slot][0] = 0;
            }
            if (!sSplit && slot == 0 && !sRbHas[1]) {
                /* Default rival preview on the right side (Goku Early, matching BT3 Rebuild's layout) */
                sRbChara[1] = 0;
                sRbCostume[1] = 0;
                sShownChara[1] = 0;
                sShownCostume[1] = 0;
                Cs_Line(sRbName[1], sizeof(sRbName[1]), (u32 *)sViews[0].nameText, 0);
                Cs_Line(sRbForm[1], sizeof(sRbForm[1]), (u32 *)sViews[0].formText, 0);
            }
        }
    }
}

/* Faithful BT3 Rebuild character select: split dark navy/crimson backdrop, 3D fighters on left & right,
   centered 7x8 portrait grid with orange scrollbar, top Select Color / Battle-damaged box, team slots
   at top corners, and bottom gradient name + transformation banners. */
static void Cs_DrawRebuild(void) {
    f32 middle[2] = { 82.0f, 430.0f };
    s32 act = sSplit ? 0 : (sViews[0].side == 1 ? 1 : 0);
    s32 visRows = CS_RB_VIS_ROWS;
    f32 cellH = sNarrow ? 34.0f : 38.0f;
    f32 gap = 2.0f;
    f32 cellW = Cs_UnitsAcross(cellH) * 48.0f / 41.0f;
    f32 gapW = Cs_UnitsAcross(gap);
    f32 gridW = (cellW + gapW) * MCHR_COLS + gapW;
    if (gridW > 218.0f) {
        f32 shrink = 218.0f / gridW;
        cellW *= shrink;
        gapW *= shrink;
        gridW = (cellW + gapW) * MCHR_COLS + gapW;
    }
    f32 gridX = 256.0f - gridW * 0.5f;
    f32 gridY = 62.0f;
    f32 gridH = (cellH + gap) * visRows;
    s32 i, r, c;

    sHitVisRows = visRows;
    sHitFormCount = 0;
    sHitPlateCount = 0;
    sHitColorCount = 0;
    sHitItemCount = 0;
    sHitEndValid = 0;

    /* 1. BT3 Rebuild split dark navy (left) / deep crimson (right) backdrop + subtle center beam */
    Ps_ScreenQuad(0.0f, 0.0f, 256.0f, 0.0f, 0.0f, 448.0f, 256.0f, 448.0f,
                  Ps_Rgba(0x0A, 0x14, 0x34, 0x80), Ps_Rgba(0x16, 0x26, 0x52, 0x80),
                  Ps_Rgba(0x06, 0x0C, 0x22, 0x80), Ps_Rgba(0x12, 0x1C, 0x42, 0x80));
    Ps_ScreenQuad(256.0f, 0.0f, 512.0f, 0.0f, 256.0f, 448.0f, 512.0f, 448.0f,
                  Ps_Rgba(0x36, 0x10, 0x1A, 0x80), Ps_Rgba(0x4E, 0x14, 0x20, 0x80),
                  Ps_Rgba(0x22, 0x08, 0x0E, 0x80), Ps_Rgba(0x30, 0x0C, 0x14, 0x80));
    Cs_Ellipse(middle[0], 250.0f, 110.0f, 165.0f, Ps_Rgba(0x30, 0x70, 0xFF, 0x24), Ps_Rgba(0x30, 0x70, 0xFF, 0x00));
    Cs_Ellipse(middle[1], 250.0f, 110.0f, 165.0f, Ps_Rgba(0xFF, 0x38, 0x30, 0x24), Ps_Rgba(0xFF, 0x38, 0x30, 0x00));
    Ps_ScreenQuad(255.0f, 0.0f, 257.0f, 0.0f, 255.0f, 448.0f, 257.0f, 448.0f,
                  Ps_Rgba(0xC8, 0xDC, 0xFF, 0x2C), Ps_Rgba(0xFF, 0xC8, 0xC8, 0x2C),
                  Ps_Rgba(0xC8, 0xDC, 0xFF, 0x0A), Ps_Rgba(0xFF, 0xC8, 0xC8, 0x0A));

    /* 2. 3D fighter model (active side in 1P vs COM -> cuts 3D draws in half for locked 60 FPS; both in 2P split) */
    if (s3D) {
        for (i = 0; i < 2; i++) {
            f32 turn = gPad[(sSplit || Port_NetActive() || Port_NetSession()) ? i : 0].gameRight[0];
            if ((sSplit || i == act) && (turn > 0.1f || turn < -0.1f)) {
                sYawOf[i] += turn * 0.06f;
                if (sYawOf[i] > 3.14159265f) sYawOf[i] -= 6.2831853f;
                else if (sYawOf[i] < -3.14159265f) sYawOf[i] += 6.2831853f;
            }
            /* Subtle ground glow under each fighter (clean Rebuild look, no bulky disc pedestal) */
            Cs_Ellipse(middle[i], 376.0f, 52.0f, 12.0f,
                       i == 0 ? Ps_Rgba(0x38, 0x98, 0xFF, 0x38) : Ps_Rgba(0xFF, 0x48, 0x38, 0x38),
                       Ps_Rgba(0x00, 0x00, 0x00, 0x00));
        }
        if (Port_NetListShown()) {
            if (sSplit) {
                ChrView_PortFrame(middle, sYawOf, sShownChara, sShownCostume, 1);
            } else {
                f32 oneMid[2] = { middle[act], 0.0f };
                f32 oneYaw[2] = { sYawOf[act], 0.0f };
                s32 oneChr[2] = { sShownChara[act], -1 };
                s32 oneCos[2] = { sShownCostume[act], 0 };
                ChrView_PortFrame(oneMid, oneYaw, oneChr, oneCos, 0);
            }
        }
    }
    for (i = 0; i < 2; i++) {
        s32 has3d = s3D && (sSplit ? ChrView_PortVisible(i) : (i == act && ChrView_PortVisible(0)));
        if (!has3d) {
            if (sSplit || i == act) {
                sV = sSplit ? sViews[i] : sViews[0];
                Cs_Portrait(middle[i], 280.0f);
            }
        }
    }

    /* 3. Centered 7x8 Portrait Grid with dark backing and signature orange scrollbar */
    {
        CsView *av = &sViews[0];
        s32 custom = av->showCustom;
        CsCell *cells = custom ? av->custom : av->cells;
        s32 count = custom ? av->customCount : av->cellCount;
        s32 rows = (count + MCHR_COLS - 1) / MCHR_COLS;
        s32 col = custom ? av->customCol : av->col;
        s32 row = custom ? av->customRow : av->row;

        if (row < sTopRowOf[0]) sTopRowOf[0] = row;
        if (row >= sTopRowOf[0] + visRows) sTopRowOf[0] = row - visRows + 1;
        if (sTopRowOf[0] > rows - visRows) sTopRowOf[0] = rows - visRows;
        if (sTopRowOf[0] < 0) sTopRowOf[0] = 0;

        Cs_Rect(gridX - gapW * 2.0f, gridY - gap - 2.0f, gridX + gridW + gapW * 4.0f, gridY + gridH + gap + 2.0f,
                Ps_Rgba(0x04, 0x08, 0x16, 0x52), Ps_Rgba(0x04, 0x08, 0x16, 0x64));
        sHitGrid.x0 = gridX - gapW * 2.0f;
        sHitGrid.y0 = gridY - gap - 2.0f;
        sHitGrid.x1 = gridX + gridW + gapW * 4.0f;
        sHitGrid.y1 = gridY + gridH + gap + 2.0f;

        sV = *av;
        Port_GsMarker(GS_CHIP_ON);
        for (r = 0; r < visRows; r++) {
            for (c = 0; c < MCHR_COLS; c++) {
                s32 at = c + (r + sTopRowOf[0]) * MCHR_COLS;
                f32 x0 = gridX + gapW + c * (cellW + gapW);
                f32 y0 = gridY + r * (cellH + gap);

                sHitCellValid[r][c] = 0;
                if (at >= count || cells[at].id == MCHR_EMPTY) continue;
                sHitCell[r][c].x0 = x0; sHitCell[r][c].y0 = y0;
                sHitCell[r][c].x1 = x0 + cellW; sHitCell[r][c].y1 = y0 + cellH;
                sHitCellValid[r][c] = 1;
                Cs_Chip(cells[at].id, x0, y0, x0 + cellW, y0 + cellH, 0x80);
            }
        }
        Port_GsMarker(GS_CHIP_OFF);

        /* DP costs on chips in DP battle */
        if (av->dpMax > 0) {
            for (r = 0; r < visRows; r++) {
                for (c = 0; c < MCHR_COLS; c++) {
                    s32 at = c + (r + sTopRowOf[0]) * MCHR_COLS;
                    f32 x0 = gridX + gapW + c * (cellW + gapW);
                    f32 y0 = gridY + r * (cellH + gap);
                    char dp[8];
                    if (at >= count || !CS_IS_CHARA(cells[at].id)) continue;
                    snprintf(dp, sizeof(dp), "%d", (int)ChrTbl_GetCost(cells[at].id));
                    Cs_Text(x0, y0 + cellH - 16.0f, dp, 0.48f, cellW - Cs_UnitsAcross(2.0f), 2,
                            Ps_Rgba(0xFF, 0xEC, 0xA8, 0x80), Ps_Rgba(0xFF, 0xC0, 0x50, 0x80));
                }
            }
        }

        /* Draw rival cursor first, then active side's cursor on top so 1P stays visible when both start on cell (0,0) */
        for (i = 0; i < 2; i++) {
            s32 whoIdx = (i == 0) ? (1 - act) : act;
            s32 cr = sSplit ? sViews[whoIdx].row : (whoIdx == act ? row : (sRbHas[whoIdx] ? sRbRow[whoIdx] : 0));
            s32 cc = sSplit ? sViews[whoIdx].col : (whoIdx == act ? col : (sRbHas[whoIdx] ? sRbCol[whoIdx] : 0));
            if (cr >= sTopRowOf[0] && cr < sTopRowOf[0] + visRows && (sSplit || whoIdx == act || sRbHas[whoIdx])) {
                f32 x0 = gridX + gapW + cc * (cellW + gapW);
                f32 y0 = gridY + (cr - sTopRowOf[0]) * (cellH + gap);
                u32 rim = (whoIdx == 0) ? Ps_Rgba(0x70, 0xD8, 0xFF, 0x80) : Ps_Rgba(0xFF, 0x58, 0x48, 0x80);
                char *tag = (whoIdx == 0) ? "1P" : (av->players == 1 ? "2P" : "COM");

                Cs_Frame(x0 - 1.5f, y0 - 1.5f, x0 + cellW + 1.5f, y0 + cellH + 1.5f, 2.5f, Ps_Rgba(0xFF, 0xFF, 0xFF, 0x80));
                Cs_Frame(x0 - 0.5f, y0 - 0.5f, x0 + cellW + 0.5f, y0 + cellH + 0.5f, 1.5f, rim);
                Cs_Rect(x0, y0, x0 + Cs_UnitsAcross(21.0f), y0 + 12.0f,
                        whoIdx == 0 ? Ps_Rgba(0x10, 0x48, 0xB8, 0x7A) : Ps_Rgba(0xA8, 0x18, 0x18, 0x7A),
                        whoIdx == 0 ? Ps_Rgba(0x08, 0x28, 0x78, 0x7A) : Ps_Rgba(0x68, 0x0C, 0x0C, 0x7A));
                Cs_Text(x0 + Cs_UnitsAcross(2.0f), y0 - 2.0f, tag, 0.38f, Cs_UnitsAcross(20.0f), 0,
                        Ps_Rgba(0xFF, 0xFF, 0xFF, 0x80), Ps_Rgba(0xE8, 0xF4, 0xFF, 0x80));
            }
        }

        /* Signature thin orange vertical scrollbar on right edge of grid */
        if (rows > visRows) {
            f32 sx = gridX + gridW + gapW * 1.5f;
            f32 sw = Cs_UnitsAcross(3.0f);
            Cs_Rect(sx, gridY, sx + sw, gridY + gridH, Ps_Rgba(0x18, 0x14, 0x10, 0x50), Ps_Rgba(0x18, 0x14, 0x10, 0x50));
            Cs_Rect(sx, gridY + gridH * sTopRowOf[0] / rows, sx + sw, gridY + gridH * (sTopRowOf[0] + visRows) / rows,
                    Ps_Rgba(0xFF, 0xA8, 0x38, 0x80), Ps_Rgba(0xE8, 0x78, 0x18, 0x80));
        }
    }

    /* 4. Top Team Slots (in Team / DP Battle) */
    for (i = 0; i < (sSplit ? 2 : 1); i++) {
        CsView *tv = &sViews[i];
        s32 side = sSplit ? i : act;
        if (tv->isTeam) {
            f32 tall = 28.0f;
            f32 tw = Cs_UnitsAcross(tall) * 48.0f / 41.0f;
            f32 g = Cs_UnitsAcross(2.0f);
            f32 totalW = CS_TEAM_MAX * tw + (CS_TEAM_MAX - 1) * g;
            f32 bx0 = (side == 0) ? 10.0f : (502.0f - totalW);
            f32 by0 = 12.0f;
            s32 k;

            sV = *tv;
            Port_GsMarker(GS_CHIP_ON);
            for (k = 0; k < CS_TEAM_MAX; k++) {
                f32 a = bx0 + k * (tw + g);
                Cs_Rect(a, by0, a + tw, by0 + tall, Ps_Rgba(0x08, 0x14, 0x2C, 0x6C), Ps_Rgba(0x04, 0x0A, 0x1C, 0x6C));
                if (CS_IS_CHARA(tv->teamChara[k])) {
                    Cs_Chip(tv->teamChara[k], a, by0, a + tw, by0 + tall, 0x80);
                }
                if (k == tv->cur) {
                    Cs_Frame(a - 1.0f, by0 - 1.0f, a + tw + 1.0f, by0 + tall + 1.0f, 2.0f,
                             Ps_Rgba(0xFF, 0xD8, 0x30, 0x80));
                }
            }
            Port_GsMarker(GS_CHIP_OFF);
            if (i == 0) {
                sHitEnd.x0 = bx0; sHitEnd.y0 = by0 + tall + 3.0f;
                sHitEnd.x1 = bx0 + totalW; sHitEnd.y1 = by0 + tall + 19.0f;
                sHitEndValid = 1;
            }
            Cs_Choice(bx0, bx0 + totalW, by0 + tall + 3.0f, 16.0f, (char *)Cs_Words(W_END),
                      tv->cur >= CS_TEAM_MAX, tv->teamActive, 0.46f);
        }
    }

    /* 5. Top Select Color (1 2 3 4) + Customization box on active side (exact BT3 Rebuild box!) */
    for (i = 0; i < (sSplit ? 2 : 1); i++) {
        CsView *cv = &sViews[i];
        s32 side = sSplit ? i : act;
        f32 bx0 = (side == 0) ? 10.0f : (502.0f - 146.0f);
        f32 bx1 = bx0 + 146.0f;
        f32 by0 = cv->isTeam ? 62.0f : 12.0f;

        /* Forms popup when selecting transformation */
        if (!cv->showCustom && cv->col >= 0 && cv->row >= 0) {
            s32 at = cv->col + cv->row * MCHR_COLS;
            if (at < cv->cellCount && cv->cells[at].formCount > 0 && cv->formActive) {
                CsCell *cell = &cv->cells[at];
                s32 n = cell->formCount < 7 ? cell->formCount : 7;
                f32 fh = 32.0f;
                f32 fw = Cs_UnitsAcross(fh) * 48.0f / 41.0f;
                f32 fg = Cs_UnitsAcross(3.0f);
                s32 per = n > 4 ? 4 : n;
                s32 frows = (n + per - 1) / per;
                f32 pw = per * (fw + fg) + fg;
                f32 px0 = (side == 0) ? 10.0f : (502.0f - pw);
                f32 py0 = by0;
                s32 k;

                sV = *cv;
                Cs_Glass(px0 - 3.0f, py0 - 3.0f, px0 + pw + 3.0f, py0 + 22.0f + frows * (fh + 3.0f) + 4.0f, 6.0f,
                         Ps_Rgba(0x0E, 0x20, 0x46, 0x76), Ps_Rgba(0x06, 0x10, 0x26, 0x7A), Ps_Rgba(0x48, 0xB8, 0xFF, 0x80));
                Cs_Text(px0 + 4.0f, py0, (char *)Cs_Words(W_FORMS), 0.52f, pw - 8.0f, 0,
                        Ps_Rgba(0xFF, 0xEC, 0xA8, 0x80), Ps_Rgba(0xFF, 0xC0, 0x50, 0x80));
                Port_GsMarker(GS_CHIP_ON);
                for (k = 0; k < n; k++) {
                    f32 cx = px0 + fg + (k % per) * (fw + fg);
                    f32 cy = py0 + 20.0f + (k / per) * (fh + 3.0f);
                    if (i == 0 && k < 7) {
                        sHitForm[k].x0 = cx; sHitForm[k].y0 = cy; sHitForm[k].x1 = cx + fw; sHitForm[k].y1 = cy + fh;
                        sHitFormCount = n;
                    }
                    Cs_Chip(cell->form[k], cx, cy, cx + fw, cy + fh, cell->form[k] == cv->chara ? 0x80 : 0x50);
                    if (cell->form[k] == cv->chara) {
                        Cs_Frame(cx - 1.0f, cy - 1.0f, cx + fw + 1.0f, cy + fh + 1.0f, 2.0f, Ps_Rgba(0xFF, 0xD8, 0x30, 0x80));
                    }
                }
                Port_GsMarker(GS_CHIP_OFF);
            }
        }

        if (cv->tabWant) {
            s32 k;
            /* Place Costume + Customization panel centered over the inactive roster grid so BOTH 3D fighters and their outfits remain 100% visible! */
            f32 tbx0 = 178.0f;
            f32 tbx1 = 334.0f;
            f32 tby0 = 112.0f;
            f32 colY = tby0 + 26.0f;
            s32 cMax = cv->colorCount > 0 ? (cv->colorCount < 10 ? cv->colorCount : 10) : 1;
            s32 perRow = cMax > 5 ? (cMax + 1) / 2 : cMax;
            s32 cRows = (cMax + perRow - 1) / perRow;
            f32 rowH = cRows > 1 ? 22.0f : 26.0f;
            f32 rowStep = cRows > 1 ? 24.0f : 28.0f;
            f32 panelH = 34.0f + (f32)cRows * rowStep;

            /* Rounded dark navy Select Color panel with glowing cyan double border */
            Cs_Glass(tbx0, tby0, tbx1, tby0 + panelH, 7.0f,
                     Ps_Rgba(0x0E, 0x22, 0x4A, 0x7A), Ps_Rgba(0x08, 0x14, 0x2E, 0x7E),
                     Ps_Rgba(0x48, 0xBA, 0xFF, 0x80));
            Cs_Text((tbx0 + tbx1) * 0.5f, tby0 + 2.0f, (char *)Cs_Words(W_COSTUME), 0.62f, tbx1 - tbx0 - 10.0f, 1,
                    Ps_Rgba(0xB8, 0xE4, 0xFF, 0x80), Ps_Rgba(0x50, 0xA8, 0xFF, 0x80));

            if (i == 0) sHitColorCount = cMax;
            for (k = 0; k < cMax; k++) {
                s32 rr = k / perRow;
                s32 cc = k % perRow;
                s32 rowCols = (rr == 0) ? perRow : (cMax - perRow);
                f32 cw = (tbx1 - tbx0 - 16.0f) / (f32)(rowCols > 0 ? rowCols : 1);
                f32 cx0 = tbx0 + 8.0f + (f32)cc * cw;
                f32 cx1 = cx0 + cw - 3.0f;
                f32 cy0 = colY + (f32)rr * rowStep;
                char digit[4];
                s32 activeCol = (cv->color >= 8 && cv->color >= cMax) ? ((cv->color - 8) & 3) : cv->color;
                s32 lit = (k == activeCol);

                snprintf(digit, sizeof(digit), "%d", (int)(k + 1));
                if (i == 0) {
                    sHitColor[k].x0 = cx0; sHitColor[k].y0 = cy0; sHitColor[k].x1 = cx1; sHitColor[k].y1 = cy0 + rowH + 2.0f;
                }
                if (lit) {
                    Cs_Glass(cx0, cy0, cx1, cy0 + rowH, 8.0f,
                             Ps_Rgba(0x40, 0xC8, 0xE8, 0x7C), Ps_Rgba(0x1C, 0x78, 0xB8, 0x7C),
                             Ps_Rgba(0xB0, 0xF0, 0xFF, 0x80));
                }
                Cs_Text((cx0 + cx1) * 0.5f, cy0 + (cRows > 1 ? 0.0f : 1.0f), digit, cRows > 1 ? 0.62f : 0.78f, cw, 1,
                        lit ? Ps_Rgba(0xFF, 0xC0, 0x48, 0x80) : Ps_Rgba(0xE0, 0xD8, 0xF8, 0x80),
                        lit ? Ps_Rgba(0xFF, 0x78, 0x20, 0x80) : Ps_Rgba(0x98, 0x84, 0xD0, 0x80));
            }

            /* Customization pills underneath (golden-rimmed pills matching Battle-damaged / Custom) */
            if (i == 0) sHitPlateCount = cv->plateCount < 4 ? cv->plateCount : 4;
            for (k = 0; k < cv->plateCount && k < 4; k++) {
                f32 py = tby0 + panelH + 6.0f + k * 23.0f;
                s32 lit = (k == cv->plate);
                if (i == 0) {
                    sHitPlate[k].x0 = tbx0 + 6.0f; sHitPlate[k].y0 = py;
                    sHitPlate[k].x1 = tbx1 - 6.0f; sHitPlate[k].y1 = py + 20.0f;
                }
                Cs_Glass(tbx0 + 6.0f, py, tbx1 - 6.0f, py + 20.0f, 6.0f,
                         lit ? Ps_Rgba(0x52, 0x40, 0x14, 0x7A) : Ps_Rgba(0x16, 0x18, 0x26, 0x6E),
                         lit ? Ps_Rgba(0x34, 0x26, 0x0A, 0x7A) : Ps_Rgba(0x0C, 0x0E, 0x18, 0x6E),
                         lit ? Ps_Rgba(0xFF, 0xD8, 0x50, 0x80) : Ps_Rgba(0x98, 0x84, 0x48, 0x60));
                Cs_Text((tbx0 + tbx1) * 0.5f, py - 2.0f, (char *)Cs_Words(W_NORMAL + k), 0.50f, tbx1 - tbx0 - 20.0f, 1,
                        lit ? Ps_Rgba(0xFF, 0xF2, 0xB8, 0x80) : Ps_Rgba(0xC8, 0xD4, 0xE8, 0x80),
                        lit ? Ps_Rgba(0xFF, 0xC8, 0x48, 0x80) : Ps_Rgba(0x90, 0xA0, 0xC0, 0x80));
            }
        }
    }

    /* 6. Bottom Gradient Fighter Name + Transformation Banners on BOTH sides (exact BT3 Rebuild footer!) */
    for (i = 0; i < 2; i++) {
        f32 x0 = (i == 0) ? 10.0f : 352.0f;
        f32 x1 = (i == 0) ? 160.0f : 502.0f;
        f32 y0 = 356.0f, y1 = 408.0f;
        char *who = (i == 0) ? (char *)Cs_Words(W_P1) : (sViews[0].players == 1 ? (char *)Cs_Words(W_P2) : "COM");
        const char *nm = sRbName[i][0] ? sRbName[i] : "";
        const char *fm = sRbForm[i][0] ? sRbForm[i] : "";

        /* Label Player 1 / COM above banner */
        Cs_Text(i == 0 ? x0 + 6.0f : x1 - 6.0f, y0 - 21.0f, who, 0.56f, x1 - x0 - 12.0f, i == 0 ? 0 : 2,
                Ps_Rgba(0xFF, 0xFF, 0xFF, 0x80), i == 0 ? Ps_Rgba(0xB8, 0xE0, 0xFF, 0x80) : Ps_Rgba(0xFF, 0xB8, 0xB0, 0x80));

        /* Horizontal fade banner: blue on left, red on right + crisp white top edge */
        if (i == 0) {
            Ps_ScreenQuad(x0, y0, x1, y0, x0, y1, x1, y1,
                          Ps_Rgba(0x2A, 0x62, 0xDC, 0x74), Ps_Rgba(0x2A, 0x62, 0xDC, 0x06),
                          Ps_Rgba(0x16, 0x42, 0xB8, 0x7A), Ps_Rgba(0x16, 0x42, 0xB8, 0x06));
            Ps_ScreenQuad(x0, y0, x1, y0, x0, y0 + 2.0f, x1, y0 + 2.0f,
                          Ps_Rgba(0xFF, 0xFF, 0xFF, 0x80), Ps_Rgba(0xFF, 0xFF, 0xFF, 0x08),
                          Ps_Rgba(0xFF, 0xFF, 0xFF, 0x80), Ps_Rgba(0xFF, 0xFF, 0xFF, 0x08));
        } else {
            Ps_ScreenQuad(x0, y0, x1, y0, x0, y1, x1, y1,
                          Ps_Rgba(0xD8, 0x36, 0x2C, 0x06), Ps_Rgba(0xD8, 0x36, 0x2C, 0x74),
                          Ps_Rgba(0xA8, 0x20, 0x1A, 0x06), Ps_Rgba(0xA8, 0x20, 0x1A, 0x7A));
            Ps_ScreenQuad(x0, y0, x1, y0, x0, y0 + 2.0f, x1, y0 + 2.0f,
                          Ps_Rgba(0xFF, 0xFF, 0xFF, 0x08), Ps_Rgba(0xFF, 0xFF, 0xFF, 0x80),
                          Ps_Rgba(0xFF, 0xFF, 0xFF, 0x08), Ps_Rgba(0xFF, 0xFF, 0xFF, 0x80));
        }

        if (nm[0]) {
            Cs_Text(i == 0 ? x0 + 6.0f : x1 - 6.0f, y0 + 4.0f, (char *)nm, 0.64f, x1 - x0 - 12.0f, i == 0 ? 0 : 2,
                    Ps_Rgba(0xFF, 0xFF, 0xFF, 0x80), Ps_Rgba(0xE8, 0xF0, 0xFF, 0x80));
        }
        if (fm[0]) {
            Cs_Text(i == 0 ? x0 + 6.0f : x1 - 6.0f, y0 + 26.0f, (char *)fm, 0.54f, x1 - x0 - 12.0f, i == 0 ? 0 : 2,
                    Ps_Rgba(0xFF, 0xEC, 0x70, 0x80), Ps_Rgba(0xFF, 0xB8, 0x28, 0x80));
        }
    }

    /* 7. Compact bottom-left action legend (with direct touch hitboxes) */
    sRed = 0;
    sNow = 0;
    sV = sViews[0];
    Cs_Foot(10.0f);
    Font_FlushAll();
}

static f32 Cs_GridWidth(void) {
    return (Cs_UnitsAcross(CS_CELL_H) * 48.0f / 41.0f + Cs_UnitsAcross(CS_GAP)) * MCHR_COLS + Cs_UnitsAcross(CS_GAP);
}

/* The roster's measures: beside the fighter on a wide window; on a narrower one, or in a half, smaller with the details
   under it, and as small as it takes to leave a fighter its room (a chip is 48 across for 41 down). */
static void Cs_Place(s32 side) {
    if (sSplit || sNarrow) {
        f32 room = sSplit ? 150.0f : 235.0f; /* across, in the window's units */
        f32 tall = ((room / sAcrossPerDown - 2.0f) / (f32)MCHR_COLS - 2.0f) * 41.0f / 48.0f;

        CS_CELL_H = tall < 31.0f ? tall : 31.0f;
        if (!sSplit && !sV.isTeam && tall > 36.0f) {
            CS_CELL_H = 36.0f; /* (alone and with no team to show, there is room under it for more) */
        } else if (!sSplit && !sV.isTeam && tall > 31.0f) {
            CS_CELL_H = tall;
        }
        CS_GAP = 2.0f;
        CS_GRID_Y = 34.0f;
        CS_GRID_X = sSplit && side != 0 ? 506.0f - Cs_GridWidth() : 6.0f;
    } else {
        CS_CELL_H = 47.0f;
        CS_GAP = 3.0f;
        CS_GRID_Y = 62.0f;
        CS_GRID_X = 10.0f;
    }
}

/* In the screen's Draw's place. */
void PortCharSel_Draw(void) {
    f32 middle[2];
    s32 sides;
    s32 i;

    Port_GsMarker(GS_MUTE_OFF);
    Port_GsMarker(GS_WHOLE_ON);
    Cs_MeasureWindow();
    Cs_RoundInit();
    /* (Always drawn, also on a blank run again: the game's own picture is off, and the list of the last such blank is
       shown. Left out it was a black picture at every rollback. The renderer discards the others.) */
    Ps_PageSet();
    if (sRebuild) {
        Cs_DrawRebuild();
        return;
    }
    sHitVisRows = CS_VIS_ROWS;
    sides = sSplit ? 2 : 1;
    /* each fighter in the middle of the room next to its roster */
    if (sSplit) {
        Cs_Place(0);
        middle[0] = (CS_GRID_X + Cs_GridWidth() + 256.0f) * 0.5f;
        Cs_Place(1);
        middle[1] = (256.0f + CS_GRID_X) * 0.5f;
    } else if (sNarrow) {
        Cs_Place(0);
        middle[0] = (CS_GRID_X + Cs_GridWidth() + 512.0f) * 0.5f;
        middle[1] = 0.0f;
    } else {
        Cs_Place(0);
        middle[0] = (CS_GRID_X + Cs_GridWidth() + 502.0f - Cs_UnitsAcross(205.0f)) * 0.5f;
        middle[1] = 0.0f;
    }
    Cs_Backdrop(sSplit ? 256.0f : middle[0], sSplit ? 2 : sViews[0].side == 1 ? 1 : 0);
    if (s3D) {
        sHitFormCount = 0;
    sHitPlateCount = 0;
    sHitColorCount = 0;
    sHitItemCount = 0;
    sHitEndValid = 0;
    for (i = 0; i < sides; i++) {
            f32 turn = gPad[sSplit || Port_NetActive() || Port_NetSession() ? sViews[i].side : 0].gameRight[0];

            if (turn > 0.1f || turn < -0.1f) {
                sYawOf[i] += turn * 0.06f;
                /* (the game's rotation holds only from -pi to pi: past that its matrix is no rotation at all, and the
                   fighter came out huge and bent) */
                if (sYawOf[i] > 3.14159265f) {
                    sYawOf[i] -= 6.2831853f;
                } else if (sYawOf[i] < -3.14159265f) {
                    sYawOf[i] += 6.2831853f;
                }
            }
            sRed = sViews[i].side == 1;
            Cs_Pedestal(i);
            sRed = 0;
        }
        if (Port_NetListShown()) {
            ChrView_PortFrame(middle, sYawOf, sShownChara, sShownCostume, sSplit);
        }
    }
    /* (nothing of the viewer's 3D yet, a fighter with no model of its own, a marker: the portrait stands in) */
    sHitFormCount = 0;
    sHitPlateCount = 0;
    sHitColorCount = 0;
    sHitItemCount = 0;
    sHitEndValid = 0;
    for (i = 0; i < sides; i++) {
        if (!s3D || !ChrView_PortVisible(i)) {
            sV = sViews[i];
            Cs_Portrait(middle[i], sSplit ? 230.0f : 330.0f);
        }
    }
    if (!sSplit && !sNarrow) {
        Cs_Title(CS_GRID_X, 18.0f, (char *)Cs_Words(W_CHOOSE), 0.95f, 0.0f, 0);
    }
    sHitFormCount = 0;
    sHitPlateCount = 0;
    sHitColorCount = 0;
    sHitItemCount = 0;
    sHitEndValid = 0;
    for (i = 0; i < sides; i++) {
        sNow = i;
        sV = sViews[i];
        sRed = sV.side == 1;
        Cs_Place(i);
        Cs_Grid();
        if (sSplit || sNarrow) {
            f32 w = Cs_GridWidth();

            Cs_Details(CS_GRID_X, CS_GRID_X + w, CS_GRID_Y + (CS_CELL_H + CS_GAP) * CS_VIS_ROWS + 4.0f, CS_GRID_Y);
        } else {
            Cs_Details(502.0f - Cs_UnitsAcross(205.0f), 502.0f, 20.0f, 0.0f);
        }
    }
    sRed = 0;
    sNow = 0;
    sV = sViews[0];
    if (sSplit) {
        Cs_Foot(256.0f - (Ps_X(82.0f) - Ps_X(0.0f)) - 6.0f);
    } else if (sNarrow) {
        Cs_Place(0);
        Cs_Foot(CS_GRID_X + Cs_GridWidth() + Cs_UnitsAcross(16.0f));
    } else {
        Cs_Foot(14.0f);
    }
    Font_FlushAll();
}

/* The item panel over everything (after the game's panel's movie, which is not shown). */
void PortCharSel_DrawItems(void) {
    s32 i;

    Port_GsMarker(GS_MUTE_OFF);
    Cs_MeasureWindow();
    Ps_PageSet();
    for (i = 0; i < (sSplit ? 2 : 1); i++) {
        sRed = sViews[i].side == 1;
        Cs_Items(sViews[i].side);
    }
    sRed = 0;
    Font_FlushAll();
}

void PortCharSel_DrawEnd(void) {
    Port_GsMarker(GS_WHOLE_OFF);
}

/* Direct native touchscreen for BT3's new character select: tap grid cells, forms, customization, costumes, items,
   or footer buttons directly; drag vertically INSIDE the roster grid to scroll rows (never swipe-anywhere). */
void PortCharSel_Touch(void) {
    extern s32 Port_MenuTap(u32 out);
    extern s32 Port_MenuScroll(u32 out);
    static s32 at[2], sc[4];
    s32 r, c, i;
    ItemPanel *ip;
    s32 itemOpen;

    if (!sOn || sSplit) {
        return;
    }
    /* Physical controller or d-pad input cancels any in-flight touch glide immediately. */
    if ((gPad[0].gamePressed | gPad[0].gameRepeat) & (PADG_UP | PADG_DOWN | PADG_LEFT | PADG_RIGHT | PADG_CROSS | PADG_TRIANGLE | PADG_START)) {
        sTouchGoalKind = 0;
    }
    ip = gItemPanel[sViews[0].side];
    itemOpen = ip != NULL && (ip->flags & ITEMPANEL_SHOWN) && !(ip->flags & ITEMPANEL_CLOSING);

    if (Port_MenuScroll((u32)sc)) {
        f32 ox = (f32)sc[0], oy = (f32)sc[1], dy = (f32)sc[3];
        if (!itemOpen && !sViews[0].tabWant && !sViews[0].formActive && Cs_Hit(&sHitGrid, ox, oy)) {
            sTouchGoalKind = 0;
            sTouchDragY += dy;
            if (sTouchDragY <= -28.0f) {
                gPad[0].gameRepeat |= PADG_DOWN;
                sTouchDragY += 28.0f;
            } else if (sTouchDragY >= 28.0f) {
                gPad[0].gameRepeat |= PADG_UP;
                sTouchDragY -= 28.0f;
            }
        } else {
            sTouchDragY = 0.0f;
        }
    }

    if (Port_MenuTap((u32)at)) {
        f32 tx = (f32)at[0], ty = (f32)at[1];
        sTouchDragY = 0.0f;
        if (Cs_Hit(&sHitFootBack, tx, ty)) {
            sTouchGoalKind = 0;
            gPad[0].gamePressed |= PADG_TRIANGLE;
            return;
        }
        if (Cs_Hit(&sHitFootOk, tx, ty)) {
            sTouchGoalKind = 0;
            gPad[0].gamePressed |= PADG_CROSS;
            return;
        }
        if (itemOpen) {
            for (i = 0; i < sHitItemCount; i++) {
                if (Cs_Hit(&sHitItem[i], tx, ty)) {
                    if (ip->cursor == i) {
                        gPad[0].gamePressed |= PADG_CROSS;
                    } else {
                        sTouchGoalKind = 5;
                        sTouchGoalIdx = i;
                        sTouchAutoOk = 1;
                        sTouchGoalFrames = 24;
                    }
                    return;
                }
            }
            return;
        }
        if (sViews[0].tabWant) {
            if (sViews[0].plateActive) {
                for (i = 0; i < sHitPlateCount; i++) {
                    if (Cs_Hit(&sHitPlate[i], tx, ty)) {
                        if (sViews[0].plate == i) {
                            gPad[0].gamePressed |= PADG_CROSS;
                        } else {
                            sTouchGoalKind = 3;
                            sTouchGoalIdx = i;
                            sTouchAutoOk = 1;
                            sTouchGoalFrames = 16;
                        }
                        return;
                    }
                }
            }
            if (sViews[0].colorActive) {
                for (i = 0; i < sHitColorCount; i++) {
                    if (Cs_Hit(&sHitColor[i], tx, ty)) {
                        if (sViews[0].color == i) {
                            gPad[0].gamePressed |= PADG_CROSS;
                        } else {
                            sTouchGoalKind = 4;
                            sTouchGoalIdx = i;
                            sTouchAutoOk = 1;
                            sTouchGoalFrames = 16;
                        }
                        return;
                    }
                }
            }
            return;
        }
        if (sViews[0].formActive) {
            for (i = 0; i < sHitFormCount; i++) {
                if (Cs_Hit(&sHitForm[i], tx, ty)) {
                    CsCell *cell = &sViews[0].cells[sViews[0].col + sViews[0].row * MCHR_COLS];
                    if (i < cell->formCount && cell->form[i] == sViews[0].chara) {
                        gPad[0].gamePressed |= PADG_CROSS;
                    } else {
                        sTouchGoalKind = 2;
                        sTouchGoalIdx = i;
                        sTouchAutoOk = 0;
                        sTouchGoalFrames = 18;
                    }
                    return;
                }
            }
            return;
        }
        if (sHitEndValid && Cs_Hit(&sHitEnd, tx, ty)) {
            sTouchGoalKind = 0;
            gPad[0].gamePressed |= PADG_START;
            return;
        }
        for (r = 0; r < sHitVisRows; r++) {
            for (c = 0; c < MCHR_COLS; c++) {
                if (sHitCellValid[r][c] && Cs_Hit(&sHitCell[r][c], tx, ty)) {
                    s32 tr = sTopRowOf[0] + r;
                    s32 curR = sViews[0].showCustom ? sViews[0].customRow : sViews[0].row;
                    s32 curC = sViews[0].showCustom ? sViews[0].customCol : sViews[0].col;
                    if (tr == curR && c == curC) {
                        sTouchGoalKind = 0;
                        gPad[0].gamePressed |= PADG_CROSS;
                    } else {
                        sTouchGoalKind = 1;
                        sTouchGoalRow = tr;
                        sTouchGoalCol = c;
                        sTouchAutoOk = 0;
                        sTouchGoalFrames = 96;
                    }
                    return;
                }
            }
        }
    }

    if (sTouchGoalKind != 0) {
        if (--sTouchGoalFrames <= 0) {
            sTouchGoalKind = 0;
            return;
        }
        if (sTouchGoalKind == 1 && !itemOpen && !sViews[0].tabWant && !sViews[0].formActive) {
            s32 curR = sViews[0].showCustom ? sViews[0].customRow : sViews[0].row;
            s32 curC = sViews[0].showCustom ? sViews[0].customCol : sViews[0].col;
            if (curR < sTouchGoalRow) {
                gPad[0].gamePressed |= PADG_DOWN;
                gPad[0].gameRepeat |= PADG_DOWN;
            } else if (curR > sTouchGoalRow) {
                gPad[0].gamePressed |= PADG_UP;
                gPad[0].gameRepeat |= PADG_UP;
            } else if (curC < sTouchGoalCol) {
                gPad[0].gamePressed |= PADG_RIGHT;
                gPad[0].gameRepeat |= PADG_RIGHT;
            } else if (curC > sTouchGoalCol) {
                gPad[0].gamePressed |= PADG_LEFT;
                gPad[0].gameRepeat |= PADG_LEFT;
            } else {
                sTouchGoalKind = 0;
            }
        } else if (sTouchGoalKind == 2 && sViews[0].formActive) {
            CsCell *cell = &sViews[0].cells[sViews[0].col + sViews[0].row * MCHR_COLS];
            s32 cur = 0;
            for (i = 0; i < cell->formCount; i++) {
                if (cell->form[i] == sViews[0].chara) { cur = i; break; }
            }
            if (cur < sTouchGoalIdx) { gPad[0].gamePressed |= PADG_RIGHT; gPad[0].gameRepeat |= PADG_RIGHT; }
            else if (cur > sTouchGoalIdx) { gPad[0].gamePressed |= PADG_LEFT; gPad[0].gameRepeat |= PADG_LEFT; }
            else sTouchGoalKind = 0;
        } else if (sTouchGoalKind == 3 && sViews[0].tabWant && sViews[0].plateActive) {
            if (sViews[0].plate < sTouchGoalIdx) { gPad[0].gamePressed |= PADG_DOWN; gPad[0].gameRepeat |= PADG_DOWN; }
            else if (sViews[0].plate > sTouchGoalIdx) { gPad[0].gamePressed |= PADG_UP; gPad[0].gameRepeat |= PADG_UP; }
            else {
                sTouchGoalKind = 0;
                if (sTouchAutoOk) gPad[0].gamePressed |= PADG_CROSS;
            }
        } else if (sTouchGoalKind == 4 && sViews[0].tabWant && sViews[0].colorActive) {
            if (sViews[0].color < sTouchGoalIdx) { gPad[0].gamePressed |= PADG_RIGHT; gPad[0].gameRepeat |= PADG_RIGHT; }
            else if (sViews[0].color > sTouchGoalIdx) { gPad[0].gamePressed |= PADG_LEFT; gPad[0].gameRepeat |= PADG_LEFT; }
            else {
                sTouchGoalKind = 0;
                if (sTouchAutoOk) gPad[0].gamePressed |= PADG_CROSS;
            }
        } else if (sTouchGoalKind == 5 && itemOpen) {
            if (ip->cursor < sTouchGoalIdx) { gPad[0].gamePressed |= PADG_DOWN; gPad[0].gameRepeat |= PADG_DOWN; }
            else if (ip->cursor > sTouchGoalIdx) { gPad[0].gamePressed |= PADG_UP; gPad[0].gameRepeat |= PADG_UP; }
            else {
                sTouchGoalKind = 0;
                if (sTouchAutoOk) gPad[0].gamePressed |= PADG_CROSS;
            }
        } else {
            sTouchGoalKind = 0;
        }
    }
}
#endif

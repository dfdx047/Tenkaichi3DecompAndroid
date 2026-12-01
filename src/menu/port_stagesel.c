#include "common.h"
#include "menu/menu_a.h"
#include "menu/menu_d.h"
#include "menu/port_screen.h"
#include "menu/port_stagesel.h"
#include "menu/tbo_art.h"

#ifdef PORT
typedef struct SsLoadSprite { s32 flags, x0, y0, x1, y1, u0, v0, u1, v1, tex, r, g, b, a; } SsLoadSprite;
extern void Sprite_DrawList(void *, s32, s32, SsLoadSprite *);
/*
 * The stage and music choice as the approved Scouter screen (previas-mapas-scouter/filme.py, the film the user
 * approved on 2026-11-28): the stage moving in a large frame on the left, the stages in a column on the right with the
 * Scouter over the chosen one, the music in a list of its own (Square), and the animations of the film: the screen
 * coming in, the column turning, the Scouter analysing and locking on, the stage taking the screen when confirmed.
 *
 * Only the drawing is new. The choice is the select's (src/menu/menu_c_e.c), read once a frame (SsView); nothing here
 * writes the game's state, and every variable here is the machine's own (online the state can go back and forth).
 * The times are the clock's, not frames: a frame run again (rollback) does not speed anything up.
 *
 * Pictures (tbo/ui, not in git: made from the disc, previas-mapas-scouter/arte_jogo.py): stg_00..34 the stages (the
 * picture 512 x 448 and under it the same small and blurred, for the background), stg_scouter the Scouter without its
 * picture. Without them the cards are plain and the Scouter is not drawn.
 *
 * Positions are those of the film's 2000 x 900 frame: the left part kept at the window's left edge, the right part at
 * its right edge (on a window narrower than 20:9 the whole is smaller).
 *
 * (No characters outside ASCII in this file: the ptr32 step breaks on them. Use \x escapes.)
 */
#ifdef __APPLE__
#define PORT_HOST __attribute__((section("__DATA,__porthst")))
#else
#define PORT_HOST __attribute__((section(".porthst")))
#endif

extern int Port_Setting(const char *name, int def);
extern int Port_TboArtState(int id);
extern void Port_GsMarker(s32 effect);
extern void GsDraw_ScreenScaleFloor(int floor4);
extern int GsDraw_ScreenScaleFloorGet(void);
extern void Port_TboArtFreeStage(void);
extern u64 SDL_GetTicks(void);
extern void Port_StageSelName(int kind, int v, char *out, int cap); /* port/src/a11y_game.c */
extern s32 PortGame_IsBT4(void);
extern void Ps_SetAnim(s32 cascade, s32 glint, s32 pop);
extern void Font_FlushAll(void);
extern char *getenv(const char *);
extern int atoi(const char *);

#define GS_MUTE_OFF 0x23
#define GS_WHOLE_ON 0x24
#define GS_WHOLE_OFF 0x25

#define SS_STAGES 35      /* the disc's stages with a picture (ids 0..34) */
#define SS_RANDOM 0x23    /* the "random" stage */
#define SS_LOCKED 0x3E    /* from here on: locked, empty */
#define SS_MAX 72         /* cells of the grid at most */
#define SS_SONGS 72
#define SS_NAME 48

static PORT_HOST SsView sV;
static PORT_HOST s32 sUp;          /* the choice is up this frame */
static PORT_HOST s32 sWasUp;
static PORT_HOST s32 sClassic = -1;
static PORT_HOST s32 sFloor;       /* the resolution floor is ours */
static PORT_HOST u64 sNowMs, sBeginMs, sLastMs, sChangeMs, sMusicMs, sLeaveMs;
static PORT_HOST f32 sDt;
static PORT_HOST s32 sList[SS_MAX], sListN; /* the cells that can be chosen, in the grid's order */
static PORT_HOST s32 sCur;         /* the cursor's place in that list */
static PORT_HOST f32 sPos, sTarget; /* the column: where it is, where it goes (not wrapped) */
static PORT_HOST s32 sStage, sPrevStage;
static PORT_HOST s32 sMusicOpen;
static PORT_HOST f32 sBgmPos;
static PORT_HOST s32 sLeaving;
static PORT_HOST s32 sOnMusicCol;
static PORT_HOST char sStageName[SS_MAX][SS_NAME];
static PORT_HOST s32 sStageNameOf[SS_MAX];
static PORT_HOST char sSongName[SS_SONGS][SS_NAME];
static PORT_HOST s32 sSongNameOf[SS_SONGS];
static PORT_HOST f32 sKx, sKy, sL, sR, sTop;

/* ------------------------------------------------------------------------------------------------ words */
enum { W_TITLE, W_MUSIC, W_CHANGE, W_OK, W_BACK, W_TURN, W_PICKMUSIC, W_PICK, W_SCAN, W_LOCK, W_CHOSEN, W_COUNT };
static const char *Ss_Word(s32 id) {
    static const char *const kWords[W_COUNT][3] = {
        { "SELECT ARENA", "SELECIONAR ARENA", "SELECCIONAR ARENA" },
        { "Music: ", "M\xC3\xBAsica: ", "M\xC3\xBAsica: " },
        { "Change", "Trocar", "Cambiar" },
        { "Confirm", "Confirmar", "Confirmar" },
        { "Back", "Voltar", "Volver" },
        { "Turn", "Girar", "Girar" },
        { "CHOOSE THE MUSIC", "ESCOLHA A M\xC3\x9ASICA", "ELIGE LA M\xC3\x9ASICA" },
        { "Choose", "Escolher", "Elegir" },
        { "SCANNING", "ANALISANDO", "ANALIZANDO" },
        { "TARGET LOCKED", "ALVO TRAVADO", "OBJETIVO FIJADO" },
        { "ARENA CHOSEN", "ARENA ESCOLHIDA", "ARENA ELEGIDA" },
    };
    s32 lang = Port_Setting("dr_lang", 0);

    return kWords[id][lang >= 0 && lang < 3 ? lang : 0];
}

/* ------------------------------------------------------------------------------------------------ small maths */
static f32 Ss_Clamp(f32 v) {
    return v < 0.0f ? 0.0f : v > 1.0f ? 1.0f : v;
}
static f32 Ss_Abs(f32 v) {
    return v < 0.0f ? -v : v;
}
static f32 Ss_Out(f32 u) { /* ease out (cubic) */
    u = 1.0f - Ss_Clamp(u);
    return 1.0f - u * u * u;
}
static f32 Ss_InOut(f32 u) {
    u = Ss_Clamp(u);
    return u * u * (3.0f - 2.0f * u);
}
static f32 Ss_Back(f32 u) { /* ease out past the end and back */
    f32 s = 1.6f;

    u = Ss_Clamp(u) - 1.0f;
    return u * u * ((s + 1.0f) * u + s) + 1.0f;
}
/* A sine without the game's slow one (a parabola, corrected: within 0.001). */
static f32 Ss_Sin(f32 x) {
    f32 y;
    s32 n = (s32)(x / 6.2831853f);

    x -= (f32)n * 6.2831853f;
    if (x > 3.1415927f) {
        x -= 6.2831853f;
    } else if (x < -3.1415927f) {
        x += 6.2831853f;
    }
    y = 1.2732395f * x - 0.4052847f * x * Ss_Abs(x);
    return 0.225f * (y * Ss_Abs(y) - y) + y;
}
static f32 Ss_Cos(f32 x) {
    return Ss_Sin(x + 1.5707963f);
}
static f32 Ss_Sqrt(f32 v) {
    f32 g;
    s32 i;

    if (v <= 0.0f) {
        return 0.0f;
    }
    g = v > 1.0f ? v : 1.0f;
    for (i = 0; i < 8; i++) {
        g = 0.5f * (g + v / g);
    }
    return g;
}
static f32 Ss_Hash(s32 k) { /* 0..1, the same for the same k */
    u32 h = (u32)k * 2654435761u;

    h ^= h >> 15;
    h *= 2246822519u;
    h ^= h >> 13;
    return (f32)(h & 0xFFFF) / 65536.0f;
}
static f32 Ss_Sec(u64 since) { /* seconds since a moment */
    return sNowMs >= since ? (f32)(sNowMs - since) / 1000.0f : 0.0f;
}
static u32 Ss_C(s32 r, s32 g, s32 b, s32 a) { /* a colour, alpha 0..255 */
    if (a < 0) {
        a = 0;
    } else if (a > 255) {
        a = 255;
    }
    return Ps_Rgba(r, g, b, (a * 128 + 127) / 255);
}

/* ------------------------------------------------------------------------------------------------ the frame's measures */
/* the film's 2000 x 900: the left part at the window's left edge, the right part at its right edge */
#define LX(x) (sL + (x) * sKx)
#define RX(x) (sR - (2000.0f - (x)) * sKx)
#define TY(y) (sTop + (y) * sKy)

static void Ss_Measure(void) {
    f32 w, f;

    Ps_PageSet();
    sL = Ps_Left();
    sR = 512.0f - sL;
    w = sR - sL;
    sKy = 448.0f / 900.0f;
    sKx = sKy * PS_UNIT_X;
    f = w < 2000.0f * sKx ? w / (2000.0f * sKx) : 1.0f;
    sKx *= f;
    sKy *= f;
    sTop = (448.0f - 900.0f * sKy) * 0.5f;
}

/* ------------------------------------------------------------------------------------------------ shapes */
static const f32 kQc[7] = {1.0f, 0.9659258f, 0.8660254f, 0.7071068f, 0.5f, 0.2588190f, 0.0f};
static const f32 kQs[7] = {0.0f, 0.2588190f, 0.5f, 0.7071068f, 0.8660254f, 0.9659258f, 1.0f};

static void Ss_Tri(f32 ax, f32 ay, f32 bx, f32 by, f32 cx, f32 cy, u32 c) {
    Ps_Quad(ax, ay, ax, ay, bx, by, cx, cy, c, c, c, c);
}

/* A rounded box (page units; r in the film's pixels). */
static void Ss_Round(f32 x0, f32 y0, f32 x1, f32 y1, f32 r, u32 c) {
    f32 rx = r * sKx, ry = r * sKy;
    f32 cx[4], cy[4], sx[4], sy[4];
    s32 k, q;

    if (x1 <= x0 || y1 <= y0) {
        return;
    }
    if (rx * 2.0f > x1 - x0) {
        rx = (x1 - x0) * 0.5f;
    }
    if (ry * 2.0f > y1 - y0) {
        ry = (y1 - y0) * 0.5f;
    }
    Ps_Rect(x0 + rx, y0, x1 - rx, y1, c, c);
    Ps_Rect(x0, y0 + ry, x0 + rx, y1 - ry, c, c);
    Ps_Rect(x1 - rx, y0 + ry, x1, y1 - ry, c, c);
    cx[0] = x0 + rx; cy[0] = y0 + ry; sx[0] = -1.0f; sy[0] = -1.0f;
    cx[1] = x1 - rx; cy[1] = y0 + ry; sx[1] = 1.0f; sy[1] = -1.0f;
    cx[2] = x0 + rx; cy[2] = y1 - ry; sx[2] = -1.0f; sy[2] = 1.0f;
    cx[3] = x1 - rx; cy[3] = y1 - ry; sx[3] = 1.0f; sy[3] = 1.0f;
    for (q = 0; q < 4; q++) {
        for (k = 0; k < 6; k++) {
            Ss_Tri(cx[q], cy[q], cx[q] + sx[q] * kQc[k] * rx, cy[q] + sy[q] * kQs[k] * ry,
                   cx[q] + sx[q] * kQc[k + 1] * rx, cy[q] + sy[q] * kQs[k + 1] * ry, c);
        }
    }
}

/* A line between two points, `w` pixels of the film thick. */
static void Ss_Line(f32 ax, f32 ay, f32 bx, f32 by, f32 w, u32 c) {
    f32 dx = (bx - ax) / sKx, dy = (by - ay) / sKy; /* (in the film's pixels, where a circle is round) */
    f32 len = Ss_Sqrt(dx * dx + dy * dy);
    f32 nx, ny;

    if (len < 0.01f) {
        return;
    }
    nx = -dy / len * w * 0.5f * sKx;
    ny = dx / len * w * 0.5f * sKy;
    Ps_Quad(ax + nx, ay + ny, bx + nx, by + ny, ax - nx, ay - ny, bx - nx, by - ny, c, c, c, c);
}

/* A part of a ring around (cx, cy): radius and thickness in the film's pixels, angles in radians. */
static void Ss_Arc(f32 cx, f32 cy, f32 r, f32 w, f32 a0, f32 a1, s32 segs, u32 c) {
    s32 k;
    f32 ro = r + w * 0.5f, ri = r - w * 0.5f;

    for (k = 0; k < segs; k++) {
        f32 t0 = a0 + (a1 - a0) * (f32)k / (f32)segs, t1 = a0 + (a1 - a0) * (f32)(k + 1) / (f32)segs;
        f32 c0 = Ss_Cos(t0), s0 = Ss_Sin(t0), c1 = Ss_Cos(t1), s1 = Ss_Sin(t1);

        Ps_Quad(cx + c0 * ro * sKx, cy + s0 * ro * sKy, cx + c1 * ro * sKx, cy + s1 * ro * sKy,
                cx + c0 * ri * sKx, cy + s0 * ri * sKy, cx + c1 * ri * sKx, cy + s1 * ri * sKy, c, c, c, c);
    }
}

/* ------------------------------------------------------------------------------------------------ letters */
/* A line of letters `px` pixels of the film tall (as the film's fonts: capitals 0.7 of it), its middle at y. */
static void Ss_Text(f32 x, f32 y, const char *s, f32 px, f32 maxw, s32 align, u32 top, u32 bottom, u32 line, u32 outer, f32 ow) {
    f32 scale = 0.7f * px * sKy / (PS_CELL_UNITS * PS_CAP_OF_CELL);

    if (s == NULL || s[0] == 0) {
        return;
    }
    Ps_Align(align);
    Ps_TextExOuter(x, Ps_TextTop(y, scale), (char *)s, scale, maxw, top, bottom, line, outer, ow);
    Ps_Align(0);
}
static f32 Ss_TextW(const char *s, f32 px) {
    return Ps_TextWidth((char *)s, 0.7f * px * sKy / (PS_CELL_UNITS * PS_CAP_OF_CELL));
}
static void Ss_White(f32 x, f32 y, const char *s, f32 px, f32 maxw, s32 align, s32 a) {
    Ss_Text(x, y, s, px, maxw, align, Ss_C(255, 255, 255, a), Ss_C(232, 244, 255, a), Ss_C(10, 24, 50, a), Ss_C(10, 24, 50, a), 1.4f);
}
/* Dark letters on the light panels: navy, outlined in white (outlined in their own colour they came out thick and too
   black, the user, 2026-11-29). */
static void Ss_Ink(f32 x, f32 y, const char *s, f32 px, f32 maxw, s32 align, s32 a) {
    Ss_Text(x, y, s, px, maxw, align, Ss_C(44, 58, 104, a), Ss_C(32, 44, 86, a), Ss_C(255, 255, 255, a), 0, 0.0f);
}

/* ------------------------------------------------------------------------------------------------ names */
static const char *Ss_StageName(s32 id) {
    s32 slot = id >= 0 && id < SS_MAX ? id : SS_MAX - 1;

    if (sStageNameOf[slot] != id + 1) {
        Port_StageSelName(0, id, sStageName[slot], SS_NAME);
        sStageNameOf[slot] = id + 1;
    }
    return sStageName[slot];
}
static const char *Ss_SongName(s32 k) {
    s32 v = sV.bgmIds != NULL && k >= 0 && k < sV.bgmCount ? sV.bgmIds[k] : -1;
    s32 slot = k >= 0 && k < SS_SONGS ? k : SS_SONGS - 1;

    if (sSongNameOf[slot] != v + 1) {
        Port_StageSelName(1, v, sSongName[slot], SS_NAME);
        sSongNameOf[slot] = v + 1;
    }
    return sSongName[slot];
}
/* The name in capitals (ASCII and the accented letters of Latin-1, as UTF-8). */
static void Ss_Upper(char *out, const char *in, s32 cap) {
    s32 i;

    for (i = 0; in[i] != 0 && i < cap - 1; i++) {
        u8 c = (u8)in[i];

        if (c >= 'a' && c <= 'z') {
            c -= 0x20;
        } else if (i > 0 && (u8)in[i - 1] == 0xC3 && c >= 0xA0 && c <= 0xBE && c != 0xB7) {
            c -= 0x20;
        }
        out[i] = (char)c;
    }
    out[i] = 0;
}

/* ------------------------------------------------------------------------------------------------ pictures */
#define SS_ISO_CACHE 10   /* LRU cache of real stage preview MTexRes loaded straight from the active ISO (supports any modded ISO) */
typedef struct SsIsoSlot {
    s32 stage;
    s32 fail;
    u32 stamp;
    void *data;
    MTexRes *pic;
} SsIsoSlot;
static PORT_HOST SsIsoSlot sIso[SS_ISO_CACHE];
static PORT_HOST u32 sIsoTick;

static void Ss_IsoFreeAll(void) {
    s32 i;
    s32 any = 0;

    for (i = 0; i < SS_ISO_CACHE; i++) {
        if (sIso[i].data != NULL) {
            any = 1;
            break;
        }
    }
    if (any) {
        sceGsSyncPath(0, 0);
    }
    for (i = 0; i < SS_ISO_CACHE; i++) {
        if (sIso[i].data != NULL) {
            Heap_Free(sIso[i].data);
        }
        sIso[i].data = NULL;
        sIso[i].pic = NULL;
        sIso[i].stage = -1;
        sIso[i].fail = 0;
        sIso[i].stamp = 0;
    }
    sIsoTick = 0;
}

static MTexRes *Ss_IsoGet(s32 stage) {
    s32 i;

    if (stage == SS_RANDOM) {
        s32 ready[SS_ISO_CACHE], n = 0;
        for (i = 0; i < SS_ISO_CACHE; i++) {
            if (sIso[i].pic != NULL) {
                ready[n++] = i;
            }
        }
        if (n > 0) {
            return sIso[ready[(s32)(sNowMs / 220) % n]].pic;
        }
        return NULL;
    }
    if (stage < 0 || stage >= SS_LOCKED) {
        return NULL;
    }
    for (i = 0; i < SS_ISO_CACHE; i++) {
        if (sIso[i].stage == stage && sIso[i].pic != NULL) {
            sIso[i].stamp = ++sIsoTick;
            return sIso[i].pic;
        }
    }
    return NULL;
}

static s32 Ss_IsoAsk(s32 stage) {
    s32 i, slot = -1;
    u32 oldest = 0xFFFFFFFFu;
    void *file, *unpacked;
    MTexRes *res;

    if (stage < 0 || stage >= SS_LOCKED || stage == SS_RANDOM) {
        return 0;
    }
    for (i = 0; i < SS_ISO_CACHE; i++) {
        if (sIso[i].stage == stage) {
            sIso[i].stamp = ++sIsoTick;
            return 0; /* already cached or already known missing */
        }
        if (sIso[i].stage < 0 && slot < 0) {
            slot = i;
        }
    }
    if (slot < 0) {
        for (i = 0; i < SS_ISO_CACHE; i++) {
            if (sIso[i].stage != sStage && sIso[i].stage != sPrevStage && sIso[i].stamp < oldest) {
                oldest = sIso[i].stamp;
                slot = i;
            }
        }
        if (slot < 0) {
            slot = 0;
        }
    }
    if (sIso[slot].data != NULL) {
        sceGsSyncPath(0, 0);
        Heap_Free(sIso[slot].data);
        sIso[slot].data = NULL;
        sIso[slot].pic = NULL;
    }
    sIso[slot].stage = stage;
    sIso[slot].fail = 0;
    sIso[slot].stamp = ++sIsoTick;
    file = File_LoadSync(CHARSEL_STAGE_FILE_ID(stage), NULL, 0);
    if (file == NULL) {
        sIso[slot].fail = 1;
        return 1;
    }
    unpacked = Sprite_Unpack(file, NULL, NULL);
    Heap_Free(file);
    if (unpacked == NULL) {
        sIso[slot].fail = 1;
        return 1;
    }
    res = (MTexRes *)unpacked;
    Res_RelocateOffsets(&res, res, res);
    sIso[slot].data = unpacked;
    sIso[slot].pic = res;
    return 1;
}

/* Draw UV subrect [u0..u1] x [v0..v1] of an ISO stage MTexRes (8 tiles of 128x256 forming 512x512). */
static void Ss_IsoDrawRect(MTexRes *pic, f32 x0, f32 y0, f32 x1, f32 y1, f32 u0, f32 v0, f32 u1, f32 v1, u32 tint, s32 alpha) {
    f32 su0 = u0 * 512.0f, sv0 = v0 * 512.0f, su1 = u1 * 512.0f, sv1 = v1 * 512.0f;
    f32 du = su1 - su0, dv = sv1 - sv0;
    s32 r = (s32)((tint >> 16) & 0xFF), g = (s32)((tint >> 8) & 0xFF), b = (s32)(tint & 0xFF);
    s32 row, col;

    if (pic == NULL || du <= 0.001f || dv <= 0.001f || x1 <= x0 || y1 <= y0) {
        return;
    }
    for (row = 0; row < 2; row++) {
        f32 tv0 = (f32)(row * 256), tv1 = tv0 + 256.0f;
        f32 cy0 = sv0 > tv0 ? sv0 : tv0, cy1 = sv1 < tv1 ? sv1 : tv1;
        if (cy1 <= cy0) continue;
        for (col = 0; col < 4; col++) {
            f32 tu0 = (f32)(col * 128), tu1 = tu0 + 128.0f;
            f32 cx0 = su0 > tu0 ? su0 : tu0, cx1 = su1 < tu1 ? su1 : tu1;
            SsLoadSprite list[2];
            f32 px0, py0, px1, py1;

            if (cx1 <= cx0) continue;
            px0 = x0 + (x1 - x0) * (cx0 - su0) / du;
            px1 = x0 + (x1 - x0) * (cx1 - su0) / du;
            py0 = y0 + (y1 - y0) * (cy0 - sv0) / dv;
            py1 = y0 + (y1 - y0) * (cy1 - sv0) / dv;
            memset(list, 0, sizeof(list));
            list[0].flags = 1;
            list[0].tex = col + row * 4;
            list[0].x0 = (s32)Ps_X(px0);
            list[0].y0 = (s32)Ps_Y(py0);
            list[0].x1 = (s32)Ps_X(px1);
            list[0].y1 = (s32)Ps_Y(py1);
            list[0].u0 = (s32)(cx0 - tu0);
            list[0].v0 = (s32)(cy0 - tv0);
            list[0].u1 = (s32)(cx1 - tu0);
            list[0].v1 = (s32)(cy1 - tv0);
            list[0].r = r;
            list[0].g = g;
            list[0].b = b;
            list[0].a = alpha;
            list[1].flags = 2;
            Sprite_DrawList(pic, 0, 0, list);
        }
    }
}

static s32 Ss_Pic(s32 stage) { /* fallback static stage picture id, -1: none */
    s32 id;

    if (stage == SS_RANDOM) {
        /* Pick only among already-loaded stage pictures so Random never flashes blue "?" placeholders. */
        s32 ready[SS_STAGES], n = 0, k;
        for (k = 0; k < SS_STAGES; k++) {
            if (Port_TboArtState(STG_PIC_00 + k) > 0) {
                ready[n++] = k;
            }
        }
        if (n <= 0) {
            return -1;
        }
        return STG_PIC_00 + ready[(s32)(sNowMs / 220) % n];
    }
    if (stage < 0 || stage >= SS_STAGES) {
        return -1;
    }
    id = STG_PIC_00 + stage;
    return Port_TboArtState(id) > 0 ? id : -1;
}
static s32 Ss_HasPic(s32 stage) {
    return Ss_IsoGet(stage) != NULL || Ss_Pic(stage) >= 0;
}
static void Ss_DrawStageRect(s32 stage, f32 x0, f32 y0, f32 x1, f32 y1, f32 u0, f32 v0, f32 u1, f32 v1, u32 tint, s32 alpha) {
    MTexRes *iso = Ss_IsoGet(stage);

    if (iso != NULL) {
        Ss_IsoDrawRect(iso, x0, y0, x1, y1, u0, v0, u1, v1, tint, alpha);
    } else {
        s32 id = Ss_Pic(stage);
        if (id >= 0) {
            Ps_Sprite(id, x0, y0, x1, y1, u0, v0, u1, v1, tint, alpha);
        }
    }
}
static s32 Ss_Ask(s32 id) { /* request at most one uncached picture per frame to avoid multi-PNG CPU stalls */
    if (id >= 0 && Port_TboArtState(id) == 0) {
        Ps_SpriteScreen(id, 0.0f, 0.0f, 1.0f, 1.0f, 0.0f, 0.0f, 0.01f, 0.01f, PS_PLAIN, 1);
        return 1;
    }
    return 0;
}

/* The part of the stage's picture a box of this shape shows (the picture is 4:3 on the screen, in the upper 448 of
   its 512 rows), slowly flown over: `t` seconds, `still` 1 holds it in the middle. */
static void Ss_Flight(s32 stage, f32 t, f32 w, f32 h, s32 still, f32 *u0, f32 *v0, f32 *u1, f32 *v1) {
    f32 aspect = w / PS_UNIT_X / h; /* (the box's shape on the screen) */
    f32 kind = (f32)(stage % 3);
    f32 z = 1.02f, a, b, cx, cy;

    if (!still) {
        f32 u = 0.5f - 0.5f * Ss_Cos((t < 12.0f ? t : 12.0f) * 0.34f);

        z = 1.02f + 0.22f * (kind == 1.0f ? 1.0f - u : u);
    }
    a = 1.0f / z;
    b = a * 4.0f / 3.0f / aspect;
    if (b > 1.0f) {
        a /= b;
        b = 1.0f;
    }
    cx = 0.5f;
    cy = 0.42f;
    if (!still) {
        cx = 0.5f + (1.0f - a) * 0.5f * Ss_Sin(t * (kind == 2.0f ? -0.5f : 0.42f) + (f32)stage);
        cy = 0.45f + (1.0f - b) * 0.35f * Ss_Sin(t * 0.31f + (f32)stage * 2.0f);
    }
    if (cy - b * 0.5f < 0.0f) {
        cy = b * 0.5f;
    } else if (cy + b * 0.5f > 1.0f) {
        cy = 1.0f - b * 0.5f;
    }
    if (cx - a * 0.5f < 0.0f) {
        cx = a * 0.5f;
    } else if (cx + a * 0.5f > 1.0f) {
        cx = 1.0f - a * 0.5f;
    }
    *u0 = cx - a * 0.5f;
    *u1 = cx + a * 0.5f;
    *v0 = (cy - b * 0.5f) * 0.875f;
    *v1 = (cy + b * 0.5f) * 0.875f;
}

/* A stage picture over a rounded box, in horizontal bands (prefers real ISO MTexRes, falls back to static PNG). */
static void Ss_PicBox(s32 stage, f32 x0, f32 y0, f32 x1, f32 y1, f32 r, f32 u0, f32 v0, f32 u1, f32 v1, u32 tint, s32 alpha,
                      f32 cutTop, f32 cutBot, s32 bands) {
    f32 rx = r * sKx, ry = r * sKy;
    s32 k;

    if (rx * 2.0f > x1 - x0) {
        rx = (x1 - x0) * 0.5f;
    }
    if (ry * 2.0f > y1 - y0) {
        ry = (y1 - y0) * 0.5f;
    }
    for (k = 0; k < bands; k++) {
        f32 a = y0 + (y1 - y0) * (f32)k / (f32)bands, b = y0 + (y1 - y0) * (f32)(k + 1) / (f32)bands;
        f32 m = (a + b) * 0.5f, in = 0.0f, l, rr, d;

        if (m < y0 + ry) {
            d = (y0 + ry - m) / ry;
            in = rx * (1.0f - Ss_Sqrt(1.0f - d * d));
        } else if (m > y1 - ry) {
            d = (m - (y1 - ry)) / ry;
            in = rx * (1.0f - Ss_Sqrt(1.0f - d * d));
        }
        l = x0 + in;
        rr = x1 - in;
        if (cutTop < x1 + 1000.0f) {
            f32 cut = cutTop + (cutBot - cutTop) * (m - y0) / (y1 - y0);

            if (cut < rr) {
                rr = cut;
            }
        }
        if (rr <= l) {
            continue;
        }
        Ss_DrawStageRect(stage, l, a, rr, b, u0 + (u1 - u0) * (l - x0) / (x1 - x0), v0 + (v1 - v0) * (a - y0) / (y1 - y0),
                         u0 + (u1 - u0) * (rr - x0) / (x1 - x0), v0 + (v1 - v0) * (b - y0) / (y1 - y0), tint, alpha);
    }
}

/* A stage's card: the picture in a white (or gold) frame; no picture: a plain card with its name. */
static void Ss_Card(s32 stage, f32 cx, f32 cy, f32 w, f32 h, f32 r, f32 line, u32 lineCol, s32 alpha, s32 dim, s32 label) {
    f32 x0 = cx - w * 0.5f * sKx, x1 = cx + w * 0.5f * sKx, y0 = cy - h * 0.5f * sKy, y1 = cy + h * 0.5f * sKy;
    f32 lx = line * 0.5f * sKx, ly = line * 0.5f * sKy;
    f32 u0, v0, u1, v1;

    Ss_Round(x0 - lx, y0 - ly + 12.0f * sKy, x1 + lx, y1 + ly + 12.0f * sKy, r + line * 0.5f, Ss_C(0, 20, 40, alpha * 45 / 128));
    Ss_Round(x0 - lx, y0 - ly, x1 + lx, y1 + ly, r + line * 0.5f, lineCol);
    if (Ss_HasPic(stage)) {
        Ss_Flight(stage, 0.0f, x1 - x0, y1 - y0, 1, &u0, &v0, &u1, &v1);
        Ss_PicBox(stage, x0 + lx, y0 + ly, x1 - lx, y1 - ly, r - line * 0.5f, u0, v0, u1, v1, PS_PLAIN, alpha, 1e9f, 1e9f, 12);
    } else {
        Ss_Round(x0 + lx, y0 + ly, x1 - lx, y1 - ly, r - line * 0.5f, Ss_C(20, 60, 90, alpha * 255 / 128));
        if (stage == SS_RANDOM || !label) {
            Ss_White((x0 + x1) * 0.5f, (y0 + y1) * 0.5f, stage == SS_RANDOM ? "?" : Ss_StageName(stage), stage == SS_RANDOM ? 110.0f : 34.0f, x1 - x0 - 20.0f * sKx, 1, 255);
        }
    }
    if (dim > 0) {
        Ss_Round(x0 + lx, y0 + ly, x1 - lx, y1 - ly, r - line * 0.5f, Ss_C(10, 30, 60, dim));
    }
    if (label) {
        Ss_White((x0 + x1) * 0.5f, label < 0 ? y0 + 34.0f * sKy : y1 - 32.0f * sKy, Ss_StageName(stage), 28.0f, x1 - x0 - 30.0f * sKx, 1, 255);
    }
}

/* ------------------------------------------------------------------------------------------------ the film of the stage */
/* What floats in each stage's air: colour, how many, which way (pixels a second), size. */
static void Ss_FxOf(s32 stage, s32 *rgb, s32 *n, f32 *vx, f32 *vy, f32 *size) {
    *rgb = 0xFFFFFF; *n = 30; *vx = 10.0f; *vy = -8.0f; *size = 3.0f;
    switch (stage) {
    case 0: *rgb = 0xF0FFAA; *n = 46; *vx = 36.0f; *vy = 14.0f; break;
    case 1: *rgb = 0xFFD6A0; *n = 70; *vx = 120.0f; *vy = 10.0f; break;
    case 2: *rgb = 0xD2FFBE; *n = 46; *vx = 22.0f; *vy = -14.0f; break;
    case 3: case 18: *rgb = 0xFF9628; *n = 90; *vx = 14.0f; *vy = -80.0f; *size = 4.0f; break;
    case 4: *rgb = 0xFFF0AA; *n = 36; *vx = -40.0f; *vy = 30.0f; *size = 4.0f; break;
    case 5: *n = 50; *vx = -70.0f; *vy = 4.0f; break;
    case 9: case 15: *rgb = 0xBEBEC8; *n = 60; *vx = 20.0f; *vy = 24.0f; break;
    case 11: case 12: *n = 34; *vx = 18.0f; *vy = -6.0f; break;
    case 14: *n = 110; *vx = -30.0f; *vy = 90.0f; *size = 4.0f; break;
    case 16: *n = 60; *vx = 0.0f; *vy = 0.0f; *size = 2.5f; break;
    case 19: *rgb = 0xFFDCA0; *n = 70; *vx = 110.0f; *vy = 6.0f; break;
    }
}

static void Ss_Particles(s32 stage, f32 t, f32 x0, f32 y0, f32 x1, f32 y1, s32 alpha) {
    s32 rgb, n, k;
    f32 vx, vy, size;
    f32 w = (x1 - x0) / sKx, h = (y1 - y0) / sKy; /* the film's pixels */

    if (stage == SS_RANDOM) {
        return;
    }
    Ss_FxOf(stage, &rgb, &n, &vx, &vy, &size);
    for (k = 0; k < n; k++) {
        f32 sx = Ss_Hash(stage * 977 + k * 3), sy = Ss_Hash(stage * 977 + k * 3 + 1), sp = 0.5f + Ss_Hash(stage * 977 + k * 3 + 2);
        f32 ph = sp * 6.28f;
        f32 x = sx * w + vx * sp * t + 14.0f * Ss_Sin(t * 1.7f + ph);
        f32 y = sy * h + vy * sp * t;
        f32 r = size * (0.5f + sp * 0.5f);
        s32 a = (s32)((110.0f + 100.0f * Ss_Abs(Ss_Sin(t * 2.0f + ph))) * (f32)alpha / 128.0f);
        u32 c = Ss_C(rgb >> 16, (rgb >> 8) & 0xFF, rgb & 0xFF, a);

        x -= (f32)(s32)(x / w) * w;
        y -= (f32)(s32)(y / h) * h;
        if (x < 0.0f) {
            x += w;
        }
        if (y < 0.0f) {
            y += h;
        }
        if (x < r + 4.0f || x > w - r - 4.0f || y < r + 4.0f || y > h - r - 4.0f) {
            continue;
        }
        Ps_Rect(x0 + (x - r) * sKx, y0 + (y - r) * sKy, x0 + (x + r) * sKx, y0 + (y + r) * sKy, c, c);
    }
}

/* The large frame: the stage in flight, what floats in it, a light passing; a new stage cut in across the old. */
static void Ss_Movie(s32 stage, s32 prev, f32 t, f32 cut, f32 x0, f32 y0, f32 x1, f32 y1, f32 r, s32 alpha) {
    f32 u0, v0, u1, v1, sw;

    if (cut < 1.0f && prev != stage && Ss_HasPic(prev)) {
        Ss_Flight(prev, 3.0f, x1 - x0, y1 - y0, 0, &u0, &v0, &u1, &v1);
        Ss_PicBox(prev, x0, y0, x1, y1, r, u0, v0, u1, v1, PS_PLAIN, alpha, 1e9f, 1e9f, 24);
    } else {
        cut = 1.0f;
    }
    if (!Ss_HasPic(stage)) {
        Ss_Round(x0, y0, x1, y1, r, Ss_C(20, 60, 90, alpha * 255 / 128));
        Ss_White((x0 + x1) * 0.5f, (y0 + y1) * 0.5f, stage == SS_RANDOM ? "?" : Ss_StageName(stage), 70.0f, x1 - x0, 1, 255);
        return;
    }
    Ss_Flight(stage, t + 0.4f, x1 - x0, y1 - y0, 0, &u0, &v0, &u1, &v1);
    if (cut < 1.0f) {
        f32 e = Ss_Out(cut), w = x1 - x0, slant = 130.0f * sKx;
        f32 cx = x0 - 260.0f * sKx + e * (w + 520.0f * sKx);

        Ss_PicBox(stage, x0, y0, x1, y1, r, u0, v0, u1, v1, PS_PLAIN, alpha, cx + slant, cx - slant, 24);
        if (cx - slant < x1 && cx + slant > x0) {
            Ss_Line(cx + slant, y0, cx - slant, y1, 14.0f, Ss_C(220, 255, 235, 255));
        }
    } else {
        Ss_PicBox(stage, x0, y0, x1, y1, r, u0, v0, u1, v1, PS_PLAIN, alpha, 1e9f, 1e9f, 24);
    }
    Ss_Particles(stage, t, x0, y0, x1, y1, alpha);
    /* the light that passes (kept inside the frame's straight part) */
    sw = (t * 0.22f) - (f32)(s32)(t * 0.22f / 1.6f) * 1.6f - 0.3f;
    sw = x0 + sw * (x1 - x0 + 500.0f * sKx) - 250.0f * sKx;
    if (sw > x0 + r * sKx && sw - 210.0f * sKx < x1 - r * sKx) {
        f32 a = sw, b = sw + 150.0f * sKx, c = sw - 60.0f * sKx, d = sw - 210.0f * sKx;
        f32 lo = x0 + r * sKx, hi = x1 - r * sKx;
        u32 col = Ss_C(255, 255, 255, 24 * alpha / 128);

        a = a < lo ? lo : a > hi ? hi : a;
        b = b < lo ? lo : b > hi ? hi : b;
        c = c < lo ? lo : c > hi ? hi : c;
        d = d < lo ? lo : d > hi ? hi : d;
        Ps_Quad(a, y0, b, y0, d, y1, c, y1, col, col, col, col);
    }
}

/* ------------------------------------------------------------------------------------------------ the Scouter */
/* Inner glass opening of stg_scouter.png (20 slices from film y 317 to 570, inside the bright-green rim). */
static const f32 kLens[20][2] = {
    {1324.0f, 1726.0f}, {1306.0f, 1738.0f}, {1295.0f, 1744.0f}, {1292.0f, 1745.0f}, {1292.0f, 1745.0f},
    {1292.0f, 1745.0f}, {1292.0f, 1745.0f}, {1291.0f, 1745.0f}, {1291.0f, 1745.0f}, {1291.0f, 1745.0f},
    {1291.0f, 1745.0f}, {1291.0f, 1745.0f}, {1291.0f, 1745.0f}, {1291.0f, 1745.0f}, {1290.0f, 1745.0f},
    {1290.0f, 1745.0f}, {1293.0f, 1745.0f}, {1302.0f, 1743.0f}, {1317.0f, 1734.0f}, {1332.0f, 1720.0f},
};

/* Signs of the Scouter's writing: n of them from (x, y), `size` pixels of the film tall. */
static void Ss_Glyphs(f32 x, f32 y, s32 n, f32 size, u32 c, s32 seed) {
    s32 k;
    f32 w = size * 0.62f * sKx, h = size * sKy, lw = size * 0.16f;

    for (k = 0; k < n; k++) {
        f32 gx = x + (f32)k * (w + size * 0.3f * sKx);
        u32 bits = (u32)(Ss_Hash(seed * 31 + k) * 65535.0f) | 0x11;

        if (bits & 1) Ss_Line(gx, y, gx + w, y, lw, c);
        if (bits & 2) Ss_Line(gx, y, gx, y + h, lw, c);
        if (bits & 4) Ss_Line(gx + w, y, gx + w, y + h, lw, c);
        if (bits & 8) Ss_Line(gx, y + h * 0.5f, gx + w, y + h * 0.5f, lw, c);
        if (bits & 16) Ss_Line(gx, y + h, gx + w, y + h * 0.35f, lw, c);
        if (bits & 32) Ss_Line(gx, y + h, gx + w, y + h, lw, c);
        if (bits & 64) Ss_Line(gx + w * 0.5f, y, gx + w * 0.5f, y + h * 0.6f, lw, c);
    }
}

static void Ss_Scouter(s32 stage, f32 dx, f32 dy, f32 t, f32 since, s32 alpha) {
    s32 hasPic = Ss_HasPic(stage), k;
    f32 u0, v0, u1, v1;
    f32 bx0 = RX(1290.0f) + dx, bx1 = RX(1745.0f) + dx, by0 = TY(317.0f) + dy, by1 = TY(570.0f) + dy;
    u32 lensTintTop = Ss_C(36, 220, 118, 86 * alpha / 128);
    u32 lensTintBot = Ss_C(18, 180, 92, 92 * alpha / 128);
    u32 lensEmpty = Ss_C(18, 95, 62, 235 * alpha / 128);

    if (Port_TboArtState(STG_SCOUTER) <= 0) {
        Ss_Ask(STG_SCOUTER);
        return;
    }
    /* Draw the Scouter frame first (its lens pixels in stg_scouter.png are opaque), then project the currently
       selected stage live inside the inner glass opening with a translucent green Scouter tint on top. */
    Ps_Sprite(STG_SCOUTER, RX(1240.0f) + dx, TY(200.0f) + dy, RX(2000.0f) + dx, TY(720.0f) + dy, 0.0f, 0.0f, 1.0f, 1.0f, PS_PLAIN, alpha);
    if (hasPic) {
        Ss_Flight(stage, t + 1.3f, bx1 - bx0, by1 - by0, 0, &u0, &v0, &u1, &v1);
    }
    for (k = 0; k < 20; k++) {
        f32 a = TY(317.0f + 12.65f * (f32)k) + dy, b = TY(317.0f + 12.65f * (f32)(k + 1)) + dy;
        f32 l = RX(kLens[k][0]) + dx, r = RX(kLens[k][1]) + dx;

        if (hasPic) {
            Ss_DrawStageRect(stage, l, a, r, b, u0 + (u1 - u0) * (l - bx0) / (bx1 - bx0), v0 + (v1 - v0) * (a - by0) / (by1 - by0),
                             u0 + (u1 - u0) * (r - bx0) / (bx1 - bx0), v0 + (v1 - v0) * (b - by0) / (by1 - by0), 0x7A9080, alpha);
            Ps_Rect(l, a, r, b, lensTintTop, lensTintBot);
        } else {
            Ps_Rect(l, a, r, b, lensEmpty, lensEmpty);
        }
    }
    /* the sight: arcs closing in and turning, the four marks, the sweep, the writing, the reading */
    {
        f32 cx = RX(1512.0f) + dx, cy = TY(446.0f) + dy;
        f32 lock = Ss_Clamp(since / 0.6f);
        f32 r = 86.0f + 90.0f * (1.0f - Ss_Out(lock));
        f32 spin = t * 1.9f + (1.0f - lock) * 5.2f;
        u32 g = Ss_C(236, 255, 220, 235 * alpha / 128);
        u32 gold = Ss_C(255, 236, 90, 255 * alpha / 128);
        f32 sw;
        char text[40];

        for (k = 0; k < 4; k++) {
            f32 a0 = spin + (f32)k * 1.5707963f;

            Ss_Arc(cx, cy, r, 7.0f, a0, a0 + 1.22f, 8, g);
        }
        for (k = 0; k < 4; k++) {
            f32 ux = k == 0 ? 1.0f : k == 1 ? -1.0f : 0.0f, uy = k == 2 ? 1.0f : k == 3 ? -1.0f : 0.0f;

            Ss_Tri(cx + ux * 100.0f * sKx, cy + uy * 100.0f * sKy, cx + (ux * 126.0f - uy * 17.0f) * sKx, cy + (uy * 126.0f + ux * 17.0f) * sKy,
                   cx + (ux * 126.0f + uy * 17.0f) * sKx, cy + (uy * 126.0f - ux * 17.0f) * sKy, g);
        }
        Ps_Rect(cx - 6.0f * sKx, cy - 6.0f * sKy, cx + 6.0f * sKx, cy + 6.0f * sKy, g, g);
        sw = t * 380.0f - (f32)(s32)(t * 380.0f / 460.0f) * 460.0f;
        Ss_Line(cx - 230.0f * sKx + (sw + 20.0f) * sKx, cy - 118.0f * sKy, cx - 230.0f * sKx + (sw - 36.0f) * sKx, cy + 112.0f * sKy, 12.0f,
                Ss_C(230, 255, 230, 70 * alpha / 128));
        Ss_Glyphs(RX(1610.0f) + dx, TY(330.0f) + dy, 5, 22.0f, g, lock < 1.0f ? (s32)(t * 16.0f) : stage * 3);
        Ss_Glyphs(RX(1626.0f) + dx, TY(372.0f) + dy, 4, 14.0f, g, lock < 1.0f ? (s32)(t * 16.0f) + 7 : stage * 3 + 1);
        Ss_Glyphs(RX(1330.0f) + dx, TY(526.0f) + dy, 6, 15.0f, g, lock < 1.0f ? (s32)(t * 16.0f) + 3 : stage * 3 + 2);
        if (lock < 1.0f) {
            s32 pct = (s32)(lock * 10.0f) * 10, n = 0;
            const char *w = Ss_Word(W_SCAN);

            while (w[n] != 0 && n < 30) {
                text[n] = w[n];
                n++;
            }
            text[n++] = ' ';
            if (pct >= 100) {
                text[n++] = '1';
            }
            if (pct >= 10) {
                text[n++] = (char)('0' + (pct / 10) % 10);
            }
            text[n++] = '0';
            text[n++] = '%';
            text[n] = 0;
            Ss_Text(RX(1326.0f) + dx, TY(337.0f) + dy, text, 24.0f, 0.0f, 0, g, g, Ss_C(0, 60, 30, 255), 0, 0.0f);
        } else {
            Ss_Text(RX(1326.0f) + dx, TY(337.0f) + dy, Ss_Word(W_LOCK), 24.0f, 0.0f, 0, gold, gold, Ss_C(0, 60, 30, 255), 0, 0.0f);
        }
        if (since >= 0.6f && since < 0.95f) {
            f32 q = (since - 0.6f) / 0.35f;

            Ss_Arc(cx, cy, 96.0f + 120.0f * q, 9.0f, 0.0f, 6.2831853f, 24, Ss_C(200, 255, 210, (s32)(220.0f * (1.0f - q)) * alpha / 128));
        }
    }
}

/* ------------------------------------------------------------------------------------------------ the music list */
static void Ss_Eq(f32 x, f32 y, f32 t, s32 n, f32 w, f32 hmax, u32 c, s32 seed) {
    s32 k;

    for (k = 0; k < n; k++) {
        f32 v = Ss_Abs(Ss_Sin(t * (5.5f + (f32)((k * 17 + seed * 7) % 40) * 0.1f) + (f32)k * 0.9f + (f32)seed)) * 0.75f +
                0.25f * Ss_Abs(Ss_Sin(t * 9.0f + (f32)k * 2.3f));
        f32 h = 6.0f + hmax * v;

        Ps_Rect(x + (f32)k * (w + 6.0f) * sKx, y - h * sKy, x + ((f32)k * (w + 6.0f) + w) * sKx, y, c, c);
    }
}

static void Ss_Button(s32 kind, f32 x, f32 y, f32 px) {
    Ps_Button(kind, x, y, px * sKy);
}

static void Ss_MusicPanel(f32 open, f32 t) {
    f32 x, y, x1, y1;
    s32 k, n = sV.bgmCount, first;
    f32 cur = sBgmPos;

    if (open <= 0.001f || n <= 0) {
        return;
    }
    Ps_Rect(LX(0.0f), 0.0f, RX(1222.0f), 448.0f, Ss_C(6, 24, 40, (s32)(120.0f * Ss_Clamp(open))), Ss_C(6, 24, 40, (s32)(120.0f * Ss_Clamp(open))));
    x = LX(-1150.0f + 1198.0f * open);
    y = TY(130.0f);
    x1 = x + 1146.0f * sKx;
    y1 = TY(780.0f);
    Ss_Round(x, y + 14.0f * sKy, x1, y1 + 14.0f * sKy, 40.0f, Ss_C(0, 20, 45, 70));
    Ss_Round(x, y, x1, y1, 40.0f, Ss_C(250, 255, 252, 250));
    Ss_Round(x, y, x1, y + 108.0f * sKy, 40.0f, Ss_C(0, 165, 125, 255));
    Ps_Rect(x, y + 60.0f * sKy, x1, y + 108.0f * sKy, Ss_C(0, 165, 125, 255), Ss_C(0, 165, 125, 255));
    Ss_White(x + 44.0f * sKx, y + 54.0f * sKy, Ss_Word(W_PICKMUSIC), 50.0f, 820.0f * sKx, 0, 255);
    Ss_Eq(x + 890.0f * sKx, y + 88.0f * sKy, t, 14, 10.0f, 56.0f, Ss_C(190, 255, 220, 255), 0);
    first = (s32)(cur + 0.5f) - 2;
    if (first > n - 6) {
        first = n - 6;
    }
    if (first < 0) {
        first = 0;
    }
    for (k = first; k < n && k < first + 6; k++) {
        f32 ry = y + (130.0f + (f32)(k - first) * 80.0f) * sKy;
        f32 near = Ss_Clamp(1.0f - Ss_Abs((f32)k - cur));
        s32 on = near > 0.5f;
        char num[4];

        if (near > 0.02f) {
            f32 off = 18.0f * near * sKx;

            Ss_Round(x + 24.0f * sKx + off, ry, x1 - 18.0f * sKx + off, ry + 72.0f * sKy, 22.0f, Ss_C(0, 165, 125, (s32)(255.0f * near)));
        }
        Ps_Disc(x + 74.0f * sKx, ry + 36.0f * sKy, 22.0f * sKy, on ? Ss_C(255, 205, 40, 255) : Ss_C(214, 236, 228, 255),
                on ? Ss_C(255, 205, 40, 255) : Ss_C(214, 236, 228, 255));
        if (on) {
            Ss_Tri(x + 66.0f * sKx, ry + 24.0f * sKy, x + 66.0f * sKx, ry + 48.0f * sKy, x + 86.0f * sKx, ry + 36.0f * sKy, Ss_C(18, 34, 72, 255));
            Ss_White(x + 124.0f * sKx, ry + 36.0f * sKy, Ss_SongName(k), 40.0f, 760.0f * sKx, 0, 255);
            Ss_Eq(x + 930.0f * sKx, ry + 58.0f * sKy, t, 9, 10.0f, 36.0f, Ss_C(190, 255, 220, 255), k);
        } else {
            num[0] = (char)('0' + ((k + 1) / 10) % 10);
            num[1] = (char)('0' + (k + 1) % 10);
            num[2] = 0;
            Ss_Ink(x + 74.0f * sKx, ry + 36.0f * sKy, (k + 1) >= 10 ? num : num + 1, 24.0f, 0.0f, 1, 255);
            Ss_Ink(x + 124.0f * sKx, ry + 36.0f * sKy, Ss_SongName(k), 34.0f, 760.0f * sKx, 0, 255);
        }
    }
    Ss_Button(0, x + 64.0f * sKx, y + 616.0f * sKy, 36.0f);
    Ss_Ink(x + 92.0f * sKx, y + 616.0f * sKy, Ss_Word(W_PICK), 28.0f, 0.0f, 0, 200);
    Ss_Button(2, x + 300.0f * sKx, y + 616.0f * sKy, 36.0f);
    Ss_Ink(x + 328.0f * sKx, y + 616.0f * sKy, Ss_Word(W_BACK), 28.0f, 0.0f, 0, 200);
}

/* ------------------------------------------------------------------------------------------------ the frame */
s32 PortStageSel_UsesNew(void) {
    if (sClassic < 0) {
        const char *env = getenv("BT3_STAGE_CLASSIC");

        sClassic = env != NULL ? atoi(env) : Port_Setting("stage_select_classic", 0);
    }
    return !sClassic; /* works for vanilla BT3, BT4 and any modified ISO */
}

void PortStageSel_Off(void) {
    if (sUp || sWasUp) {
        Ss_IsoFreeAll();
        Port_TboArtFreeStage();
    }
    sUp = 0;
    sWasUp = 0;
    if (sFloor) {
        GsDraw_ScreenScaleFloor(0); /* (the player's own resolution again: the select's 3D and the fights are theirs) */
        sFloor = 0;
    }
}

s32 PortStageSel_Shown(void) {
    return sUp;
}

static s32 Ss_ListIndex(s32 col, s32 row) {
    s32 cell = col + row * 6, k;

    for (k = 0; k < sListN; k++) {
        if (sList[k] == cell) {
            return k;
        }
    }
    return -1;
}

void PortStageSel_Frame(const SsView *v) {
    s32 k, idx, n;

    sV = *v;
    sNowMs = SDL_GetTicks();
    if (!sWasUp) { /* the choice comes up: everything from its start */
        Ss_IsoFreeAll();
        sBeginMs = sChangeMs = sNowMs;
        sLastMs = sNowMs;
        sMusicOpen = 0;
        sMusicMs = 0;
        sLeaving = 0;
        sStage = sPrevStage = v->stage;
        sOnMusicCol = 0;
        for (k = 0; k < SS_SONGS; k++) {
            sSongNameOf[k] = 0; /* (the list may be another: added songs) */
        }
        for (k = 0; k < SS_MAX; k++) {
            sStageNameOf[k] = 0;
        }
        if (!sFloor && GsDraw_ScreenScaleFloorGet() == 0) {
            GsDraw_ScreenScaleFloor(12); /* (at least 3x: no 3D on this screen, the letters and pictures sharp; never clobber Online's 4x floor) */
            sFloor = 1;
        }
    }
    sDt = (f32)(sNowMs - sLastMs) / 1000.0f;
    if (sDt > 0.1f || sDt < 0.0f) {
        sDt = 0.1f;
    }
    sLastMs = sNowMs;
    /* the list of cells that can be chosen, in the grid's order */
    n = v->count < SS_MAX ? v->count : SS_MAX;
    sListN = 0;
    for (k = 0; k < n && v->ids != NULL; k++) {
        if (v->ids[k] < SS_LOCKED) {
            sList[sListN++] = k;
        }
    }
    sOnMusicCol = v->col >= 6;
    idx = sOnMusicCol ? sCur : Ss_ListIndex(v->col, v->row);
    if (idx < 0) {
        idx = 0;
    }
    if (!sWasUp) {
        sCur = idx;
        sPos = sTarget = (f32)idx;
    } else if (idx != sCur && sListN > 0) {
        s32 d = idx - sCur;

        if (d > sListN / 2) {
            d -= sListN;
        } else if (d < -sListN / 2) {
            d += sListN;
        }
        sTarget += (f32)d;
        sCur = idx;
    }
    if (!sOnMusicCol && v->stage != sStage) {
        sPrevStage = sStage;
        sStage = v->stage;
        sChangeMs = sNowMs;
    }
    {
        f32 k2 = sDt * 13.0f;

        sPos += (sTarget - sPos) * (k2 > 1.0f ? 1.0f : k2);
        if (Ss_Abs(sTarget - sPos) < 0.002f) {
            sPos = sTarget;
        }
        if (sListN > 0 && (sPos > (f32)(sListN * 4) || sPos < -(f32)(sListN * 4))) {
            f32 shift = (f32)((s32)(sPos / (f32)sListN) * sListN);

            sPos -= shift;
            sTarget -= shift;
        }
    }
    if (v->inMusic != sMusicOpen) {
        sMusicOpen = v->inMusic;
        sMusicMs = sNowMs;
        if (sMusicOpen) {
            sBgmPos = (f32)v->bgm;
        }
    }
    {
        f32 k2 = sDt * 16.0f;

        sBgmPos += ((f32)v->bgm - sBgmPos) * (k2 > 1.0f ? 1.0f : k2);
    }
    if (v->leaving && !sLeaving) {
        sLeaving = 1;
        sLeaveMs = sNowMs;
    } else if (!v->leaving && sLeaving) {
        /* Online rollback may revert a predicted confirmation; clear the overlay immediately. */
        sLeaving = 0;
    }
    sUp = 1;
    sWasUp = 1;
}

void PortStageSel_Draw(void) {
    f32 t = Ss_Sec(sBeginMs), since = Ss_Sec(sChangeMs);
    f32 changed = sChangeMs > sBeginMs ? 1.0f : 0.0f;
    s32 k, base, stage = sStage;
    f32 pu, ou, su, bob, kick, sdx, tu, nu, mu, music;
    char text[SS_NAME + 8];

    Port_GsMarker(GS_MUTE_OFF);
    Port_GsMarker(GS_WHOLE_ON);
    Ps_SetAnim(-1, -1, 0);
    Ps_SetShift(0.0f);
    Ss_Measure();
    if (!changed) {
        since = t - 1.6f; /* (the first lock: once the Scouter is in) */
        if (since < 0.0f) {
            since = 0.0f;
        }
    }
    /* Preload at most ONE uncached picture per frame (Scouter first, then real ISO preview for current stage &
       nearest neighbors so any modified ISO shows its own stages, falling back to static PNG only if missing). */
    if (!Ss_Ask(STG_SCOUTER) && sListN > 0) {
        static const s32 kOrder[7] = {0, 1, -1, 2, -2, 3, -3};
        for (k = 0; k < 7; k++) {
            s32 cell = sList[((sCur + kOrder[k]) % sListN + sListN) % sListN];
            s32 id = sV.ids[cell];

            if (id >= 0 && id < SS_LOCKED && id != SS_RANDOM) {
                if (Ss_IsoAsk(id)) {
                    break;
                }
                if (Ss_IsoGet(id) == NULL && id < SS_STAGES && Ss_Ask(STG_PIC_00 + id)) {
                    break;
                }
            }
        }
    }
    /* the background: the stage (real ISO texture or blurred fallback), the old one fading */
    {
        MTexRes *isoCur = Ss_IsoGet(stage), *isoPrev = Ss_IsoGet(sPrevStage);
        s32 id = Ss_Pic(stage), pid = Ss_Pic(sPrevStage);
        f32 f = changed ? Ss_InOut(since / 0.35f) : 1.0f;
        u32 veil = Ss_C(255, 255, 255, 34);

        Ps_Rect(LX(0.0f), 0.0f, RX(2000.0f), 448.0f, Ss_C(110, 190, 170, 255), Ss_C(60, 150, 140, 255));
        if (f < 1.0f) {
            if (isoPrev != NULL) {
                Ss_IsoDrawRect(isoPrev, sL, 0.0f, sR, 448.0f, 0.0f, 0.0f, 1.0f, 0.875f, 0x526468, 0x80);
            } else if (pid >= 0) {
                Ps_Sprite(pid, sL, 0.0f, sR, 448.0f, 1.0f / 512.0f, 449.0f / 512.0f, 72.0f / 512.0f, 511.0f / 512.0f, 0x878787, 0x80);
            }
        }
        if (isoCur != NULL) {
            Ss_IsoDrawRect(isoCur, sL, 0.0f, sR, 448.0f, 0.0f, 0.0f, 1.0f, 0.875f, 0x526468, (s32)(128.0f * f));
        } else if (id >= 0) {
            Ps_Sprite(id, sL, 0.0f, sR, 448.0f, 1.0f / 512.0f, 449.0f / 512.0f, 72.0f / 512.0f, 511.0f / 512.0f, 0x878787, (s32)(128.0f * f));
        }
        Ps_Rect(sL, 0.0f, sR, 448.0f, veil, veil);
    }
    /* the green band on the right, its scale running with the column */
    pu = Ss_Out((t - 0.15f) / 0.6f);
    {
        f32 px = (1.0f - pu) * 820.0f * sKx, off;
        u32 teal = Ss_C(0, 165, 125, 228), edge = Ss_C(235, 255, 244, 255), faint = Ss_C(210, 255, 230, 140), mark = Ss_C(220, 255, 235, 200);

        Ps_Rect(RX(1222.0f) + px, 0.0f, sR + px, 448.0f, teal, teal);
        Ps_Rect(RX(1222.0f) + px, 0.0f, RX(1232.0f) + px, 448.0f, edge, edge);
        Ps_Rect(RX(1244.0f) + px, 0.0f, RX(1247.0f) + px, 448.0f, faint, faint);
        off = sPos * 214.0f + t * 12.0f;
        off -= (f32)(s32)(off / 100.0f) * 100.0f;
        if (off < 0.0f) {
            off += 100.0f;
        }
        for (k = -5; k < 52; k++) {
            f32 yy = (f32)k * 20.0f + off - 100.0f;

            if (yy < -10.0f || yy > 910.0f) {
                continue;
            }
            Ps_Rect(RX(1250.0f) + px, TY(yy) - 1.5f * sKy, RX(k % 5 == 0 ? 1280.0f : 1264.0f) + px, TY(yy) + 1.5f * sKy, mark, mark);
        }
    }
    /* the column of stages */
    base = (s32)(sPos < 0.0f ? sPos - 1.0f : sPos);
    if (sListN > 0) {
        s32 pass;

        for (pass = 0; pass < 2; pass++) { /* the others, then the chosen one over them */
            for (k = base - 3; k <= base + 4; k++) {
                f32 off = (f32)k - sPos, a, y, x, near;
                s32 cell = sList[(k % sListN + sListN) % sListN], id = sV.ids[cell];

                if (off > 2.8f || off < -2.8f) {
                    continue;
                }
                near = Ss_Clamp(1.0f - Ss_Abs(off) * 1.4f);
                if ((pass == 1) != (near > 0.02f)) {
                    continue;
                }
                a = Ss_Back((t - 0.8f - 0.1f * (off + 2.5f)) / 0.5f);
                if (a <= 0.0f) {
                    continue;
                }
                y = 450.0f + off * 214.0f + 24.0f * (off > 1.0f ? 1.0f : off < -1.0f ? -1.0f : off);
                x = RX(1512.0f) + 620.0f * sKx * (1.0f - a);
                if (pass == 0) {
                    Ss_Card(id, x, TY(y), 364.0f, 192.0f, 40.0f, 7.0f, Ss_C(255, 255, 255, 255), 0x80,
                            off > 1.5f || off < -1.5f ? 55 : 8, off < 0.0f ? -1 : 1);
                } else {
                    f32 s = 0.8f + 0.2f * near;

                    Ss_Card(id, x, TY(y), 504.0f * s, 256.0f * s, 34.0f, 12.0f,
                            sOnMusicCol ? Ss_C(210, 220, 230, 255) : Ss_C(255, 208, 40, 255), 0x80, sOnMusicCol ? 70 : 0, 0);
                }
            }
        }
    }
    /* the Scouter: comes flying in, bounces, floats, kicks at each change */
    su = (t - 1.35f) / 0.8f;
    bob = 5.0f * Ss_Sin(t * 2.1f);
    kick = changed && since < 0.28f ? Ss_Sin(3.1415927f * since / 0.28f) : 0.0f;
    sdx = 820.0f * (1.0f - Ss_Back(su)) + 24.0f * kick;
    if (su > 0.0f) {
        Ss_Scouter(stage, sdx * sKx, bob * sKy, t, su >= 1.0f ? since : 0.0f, 0x80);
    }
    if (t > 2.0f) { /* the arrows */
        f32 b = 7.0f * Ss_Abs(Ss_Sin(t * 4.2f));

        for (k = 0; k < 2; k++) {
            f32 yy = k == 0 ? 270.0f - b : 628.0f + b, s = k == 0 ? -1.0f : 1.0f;
            f32 cx = RX(1512.0f);

            Ss_Tri(cx - 40.0f * sKx, TY(yy + 6.0f), cx + 40.0f * sKx, TY(yy + 6.0f), cx, TY(yy + 6.0f + s * 36.0f), Ss_C(0, 40, 40, 200));
            Ss_Tri(cx - 46.0f * sKx, TY(yy - s * 4.0f), cx + 46.0f * sKx, TY(yy - s * 4.0f), cx, TY(yy + s * 42.0f), Ss_C(255, 255, 255, 255));
            Ss_Tri(cx - 40.0f * sKx, TY(yy), cx + 40.0f * sKx, TY(yy), cx, TY(yy + s * 36.0f), Ss_C(255, 190, 20, 255));
        }
    }
    /* the title */
    tu = Ss_Back((t - 0.35f) / 0.6f);
    {
        f32 dy = -190.0f * (1.0f - tu) * sKy;

        Ss_Round(LX(30.0f), TY(24.0f) + dy + 10.0f * sKy, LX(668.0f), TY(104.0f) + dy + 10.0f * sKy, 40.0f, Ss_C(0, 30, 40, 60));
        Ss_Round(LX(30.0f), TY(24.0f) + dy, LX(668.0f), TY(104.0f) + dy, 40.0f, Ss_C(0, 165, 125, 255));
        Ss_White(LX(349.0f), TY(65.0f) + dy, Ss_Word(W_TITLE), 52.0f, 580.0f * sKx, 1, 255);
    }
    /* the large frame: opens from its middle */
    ou = Ss_Out((t - 0.5f) / 0.7f);
    if (ou > 0.01f) {
        f32 x0 = LX(48.0f), x1 = LX(1194.0f), y0 = TY(128.0f), y1 = TY(632.0f);
        f32 lx = 6.0f * sKx, ly = 6.0f * sKy;
        f32 cut = changed ? since / 0.42f : 1.0f;

        if (ou < 0.999f) {
            f32 mid = (x0 + x1) * 0.5f, half = (x1 - x0) * 0.5f * ou;
            f32 u0, v0, u1, v1;

            if (Ss_HasPic(stage)) {
                Ss_Flight(stage, 0.4f, x1 - x0, y1 - y0, 0, &u0, &v0, &u1, &v1);
                Ss_DrawStageRect(stage, mid - half, y0, mid + half, y1, u0 + (u1 - u0) * (0.5f - 0.5f * ou), v0, u0 + (u1 - u0) * (0.5f + 0.5f * ou), v1, PS_PLAIN, 0x80);
            }
            Ps_Rect(mid - half - lx, y0, mid - half + lx, y1, Ss_C(255, 255, 255, 255), Ss_C(255, 255, 255, 255));
            Ps_Rect(mid + half - lx, y0, mid + half + lx, y1, Ss_C(255, 255, 255, 255), Ss_C(255, 255, 255, 255));
        } else {
            Ss_Round(x0 - lx, y0 - ly + 18.0f * sKy, x1 + lx, y1 + ly + 18.0f * sKy, 52.0f, Ss_C(0, 20, 45, 60));
            Ss_Round(x0 - lx, y0 - ly, x1 + lx, y1 + ly, 52.0f, Ss_C(255, 255, 255, 255));
            Ss_Movie(stage, sPrevStage, since, cut, x0 + lx, y0 + ly, x1 - lx, y1 - ly, 40.0f, 0x80);
        }
    }
    /* the name */
    nu = Ss_Out((t - 1.0f) / 0.5f);
    {
        f32 dx = -1300.0f * (1.0f - nu) * sKx + 2.0f * kick * sKx;
        f32 na = changed ? Ss_Out(since / 0.3f) : Ss_Clamp((t - 1.4f) / 0.4f);
        s32 pos = sCur + 1, total = sListN;

        Ss_Round(LX(48.0f) + dx, TY(618.0f), LX(1194.0f) + dx, TY(704.0f), 43.0f, Ss_C(18, 34, 72, 244));
        if (nu > 0.98f) {
            Ss_White(LX(620.0f) - 24.0f * (1.0f - na) * sKx, TY(661.0f), sOnMusicCol ? Ss_Word(W_MUSIC) : Ss_StageName(stage), 60.0f, 840.0f * sKx, 1, (s32)(255.0f * na));
            text[0] = (char)('0' + (pos / 10) % 10);
            text[1] = (char)('0' + pos % 10);
            text[2] = '/';
            text[3] = (char)('0' + (total / 10) % 10);
            text[4] = (char)('0' + total % 10);
            text[5] = 0;
            Ss_White(LX(1122.0f), TY(661.0f), text, 30.0f, 0.0f, 2, 255);
        }
    }
    /* the music */
    mu = Ss_Back((t - 1.2f) / 0.5f);
    {
        f32 dy = 300.0f * (1.0f - mu) * sKy;
        f32 flash = sMusicMs != 0 && !sMusicOpen ? Ss_Clamp((Ss_Sec(sMusicMs) - 0.35f) / 0.6f) : 0.0f;
        f32 pop = 1.0f + 0.06f * Ss_Sin(3.1415927f * flash);
        f32 cx = LX(404.0f), cy = TY(761.0f) + dy, hw = 356.0f * sKx * pop, hh = 35.0f * sKy * pop;
        s32 i;

        if (sOnMusicCol) { /* (online: the music entry is the grid's column) */
            f32 g = 0.5f + 0.5f * Ss_Sin(t * 6.0f);

            Ss_Round(cx - hw - 6.0f * sKx, cy - hh - 6.0f * sKy, cx + hw + 6.0f * sKx, cy + hh + 6.0f * sKy, 26.0f, Ss_C(255, 205, 40, (s32)(150.0f + 105.0f * g)));
        }
        Ss_Round(cx - hw, cy - hh, cx + hw, cy + hh, 20.0f, Ss_C(255, 255, 255, 242));
        if (mu > 0.98f) {
            i = 0;
            while (Ss_Word(W_MUSIC)[i] != 0 && i < SS_NAME) {
                text[i] = Ss_Word(W_MUSIC)[i];
                i++;
            }
            text[i] = 0;
            Ps_Cat(text, (char *)Ss_SongName(sV.bgmPlaying), sizeof(text));
            Ss_Ink(LX(80.0f), cy, text, 34.0f, 480.0f * sKx, 0, 255);
            if (!sV.online) {
                Ss_Button(1, LX(600.0f), cy, 34.0f);
                Ss_Text(LX(730.0f), cy, Ss_Word(W_CHANGE), 30.0f, 0.0f, 2, Ss_C(235, 70, 170, 255), Ss_C(215, 50, 150, 255), Ss_C(255, 255, 255, 255), 0, 0.0f);
            } else if (sOnMusicCol) {
                Ss_Button(0, LX(600.0f), cy, 34.0f);
                Ss_Text(LX(730.0f), cy, Ss_Word(W_CHANGE), 30.0f, 0.0f, 2, Ss_C(235, 70, 170, 255), Ss_C(215, 50, 150, 255), Ss_C(255, 255, 255, 255), 0, 0.0f);
            }
        }
    }
    /* the buttons */
    {
        static const s32 kKind[3] = {0, 2, -1};
        static const s32 kWord[3] = {W_OK, W_BACK, W_TURN};
        f32 x = LX(48.0f);

        for (k = 0; k < 3; k++) {
            f32 bu = Ss_Back((t - 1.45f - 0.1f * (f32)k) / 0.45f), dy = 200.0f * (1.0f - bu) * sKy;
            f32 w = 100.0f * sKx + Ss_TextW(Ss_Word(kWord[k]), 32.0f), cy = TY(850.0f) + dy;

            Ss_Round(x, cy - 32.0f * sKy, x + w, cy + 32.0f * sKy, 32.0f, Ss_C(255, 255, 255, 246));
            if (kKind[k] >= 0) {
                Ss_Button(kKind[k], x + 32.0f * sKx, cy, 46.0f);
            } else if (sV.online) { /* online keeps the classic 6xN grid: Left/Right steps 1 & enters Music, Up/Down steps a row */
                Ps_Disc(x + 32.0f * sKx, cy, 24.0f * sKy, Ss_C(255, 150, 0, 255), Ss_C(255, 150, 0, 255));
                Ss_Tri(x + 25.0f * sKx, cy - 5.0f * sKy, x + 39.0f * sKx, cy - 5.0f * sKy, x + 32.0f * sKx, cy - 16.0f * sKy, Ss_C(255, 255, 255, 255));
                Ss_Tri(x + 25.0f * sKx, cy + 5.0f * sKy, x + 39.0f * sKx, cy + 5.0f * sKy, x + 32.0f * sKx, cy + 16.0f * sKy, Ss_C(255, 255, 255, 255));
                Ss_Tri(x + 26.0f * sKx, cy - 7.0f * sKy, x + 26.0f * sKx, cy + 7.0f * sKy, x + 15.0f * sKx, cy, Ss_C(255, 255, 255, 255));
                Ss_Tri(x + 38.0f * sKx, cy - 7.0f * sKy, x + 38.0f * sKx, cy + 7.0f * sKy, x + 49.0f * sKx, cy, Ss_C(255, 255, 255, 255));
            } else { /* up and down */
                Ps_Disc(x + 32.0f * sKx, cy, 24.0f * sKy, Ss_C(255, 150, 0, 255), Ss_C(255, 150, 0, 255));
                Ss_Tri(x + 22.0f * sKx, cy - 3.0f * sKy, x + 42.0f * sKx, cy - 3.0f * sKy, x + 32.0f * sKx, cy - 15.0f * sKy, Ss_C(255, 255, 255, 255));
                Ss_Tri(x + 22.0f * sKx, cy + 3.0f * sKy, x + 42.0f * sKx, cy + 3.0f * sKy, x + 32.0f * sKx, cy + 15.0f * sKy, Ss_C(255, 255, 255, 255));
            }
            Ss_Ink(x + 70.0f * sKx, cy, Ss_Word(kWord[k]), 32.0f, 0.0f, 0, 255);
            x += w + 24.0f * sKx;
        }
    }
    /* the music list */
    if (sMusicMs != 0) {
        f32 s = Ss_Sec(sMusicMs);

        music = sMusicOpen ? Ss_Back(s / 0.55f) : 1.0f - Ss_InOut(s / 0.45f);
        Ss_MusicPanel(music, t);
    }
    /* coming in: a light green flash, a line of light across */
    if (t < 0.6f) {
        f32 a = 1.0f - Ss_Out(t / 0.6f), q = Ss_Clamp((t - 0.15f) / 0.4f), half = 448.0f * Ss_Clamp(t / 0.35f) * 0.2f + 1.5f;

        Ps_Rect(sL, 0.0f, sR, 448.0f, Ss_C(190, 255, 222, (s32)(255.0f * a)), Ss_C(190, 255, 222, (s32)(255.0f * a)));
        Ps_Rect(sL, 224.0f - half, sR, 224.0f + half, Ss_C(255, 255, 255, (s32)(220.0f * (1.0f - q))), Ss_C(255, 255, 255, (s32)(220.0f * (1.0f - q))));
    }
    /* confirmed: the Scouter's pulse, the stage takes the screen, its name across it */
    if (sLeaving) {
        f32 l = Ss_Sec(sLeaveMs), q = Ss_InOut((l - 0.12f) / 0.6f);
        f32 cx = RX(1512.0f), cy = TY(446.0f);

        if (l < 0.7f) {
            f32 p = l / 0.7f;

            Ss_Arc(cx, cy, 120.0f + 1800.0f * p, 46.0f, 0.0f, 6.2831853f, 40, Ss_C(220, 255, 230, (s32)(235.0f * (1.0f - p))));
        }
        if (q > 0.0f) {
            f32 x0 = LX(48.0f) + (sL - LX(48.0f)) * q, x1 = LX(1194.0f) + (sR - LX(1194.0f)) * q;
            f32 y0 = TY(128.0f) * (1.0f - q), y1 = TY(632.0f) + (448.0f - TY(632.0f)) * q;

            Ss_Movie(stage, stage, 3.0f + l, 1.0f, x0, y0, x1, y1, 40.0f * (1.0f - q), 0x80);
        }
        if (l > 0.55f) {
            f32 nq = Ss_Back((l - 0.55f) / 0.4f), dx = -(sR - sL) * (1.0f - nq);
            u32 navy = Ss_C(18, 34, 72, 220), gold = Ss_C(255, 205, 40, 255);

            Ps_Rect(sL + dx, TY(560.0f), sR + dx, TY(740.0f), navy, navy);
            Ps_Rect(sL + dx, TY(740.0f), sR + dx, TY(752.0f), gold, gold);
            Ss_Upper(text, Ss_StageName(stage), sizeof(text));
            Ss_White((sL + sR) * 0.5f + dx, TY(628.0f), text, 104.0f, (sR - sL) * 0.9f, 1, 255);
            Ss_Text((sL + sR) * 0.5f + dx, TY(710.0f), Ss_Word(W_CHOSEN), 34.0f, 0.0f, 1, Ss_C(190, 255, 220, 255), Ss_C(190, 255, 220, 255),
                    Ss_C(0, 40, 30, 255), 0, 0.0f);
        }
    }
    Font_FlushAll();
    Port_GsMarker(GS_WHOLE_OFF);
}
#endif

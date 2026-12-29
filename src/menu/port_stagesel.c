#include <stdint.h>
#include "common.h"
#include "menu/menu_a.h"
#include "menu/menu_d.h"
#include "menu/port_screen.h"
#include "menu/port_stagesel.h"
#include "menu/tbo_art.h"
#include "sys/pad.h"

#ifdef PORT
typedef struct SsLoadSprite { s32 flags, x0, y0, x1, y1, u0, v0, u1, v1, tex, r, g, b, a; } SsLoadSprite;
extern void Sprite_DrawListFine(void *, SsLoadSprite *); /* sys/sprite.c: corners in sixteenths */
extern s32 ChrView_PortStageFrame(s32 stage); /* battle/view_a_d.c: the arena in 3D, by its intro cameras */
extern void ChrView_PortStageEnd(void);
extern void Port_MenuScene3D(int on);
extern s32 Port_NetActive(void);
extern s32 Port_NetSession(void);
/*
 * The stage and music choice as the approved "Cinema" screen (previas-mapas-scouter/arena_cinema.py, approved on
 * 2026-12-03): the stage filling the window, the two fighters chosen with their auras, the VS between them, the
 * stages in a row at the foot, the music in a screen of its own, and the film's animations and sounds.
 *
 * Only the drawing is new. The choice is the select's (src/menu/menu_c_e.c, menu_e_b.c), read once a frame (SsView);
 * nothing here writes the game's state, and every variable here is the machine's own (online the state can go back and
 * forth). The times are the clock's, not frames.
 *
 * Pictures: the stages and the fighters are read from the disc in use (any disc, added skins, Z Warriors); tbo/ui has
 * arena_vs.png (the VS) and, when made, stg_00..34 as a fallback.
 *
 * Positions are the film's 1600 x 720 (FL, FR, FC, FY).
 *
 * (No characters outside ASCII in this file: the ptr32 step breaks on them. Use \x escapes.)
 */
#ifdef __APPLE__
#define PORT_HOST __attribute__((section("__DATA,__porthst")))
#else
#define PORT_HOST __attribute__((section(".porthst")))
#endif

extern void Port_ArenaSfx(s32 kind); /* port/src/gs/arena_sfx.c */
enum { SFX_ENTER, SFX_IMPACT, SFX_MOVE, SFX_OPEN, SFX_MUSIC_IN, SFX_MUSIC_MOVE, SFX_MUSIC_PICK, SFX_CONFIRM, SFX_BACK };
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
#ifdef DRAGONRAGE_BTBR
extern int Btbr_StageSelectable(int id);
extern int PortStages_Count(void);
#define SS_LOCKED 0x4C    /* BTBR has 76 native stages (0..75); 0x24/0x25 are locked/empty; Studio Addons start at 0x4C */
#define SS_MAX 96         /* cells of the grid at most */
#define SS_VALID_STAGE(id) ((id) >= 0 && ((id) == SS_RANDOM || ((id) < SS_LOCKED && Btbr_StageSelectable(id)) || ((id) >= SS_LOCKED && (id) < SS_LOCKED + PortStages_Count())))
#else
#define SS_LOCKED 0x3E    /* from here on: locked, empty */
#define SS_MAX 72         /* cells of the grid at most */
#define SS_VALID_STAGE(id) ((id) >= 0 && (id) < SS_LOCKED)
#endif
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

/* Direct native touchscreen hitboxes for Cinema Stage Select (in Ps_Tap page units). */
typedef struct SsRect4 { f32 x0, y0, x1, y1; } SsRect4;
static PORT_HOST SsRect4 sHitStrip, sHitFight, sHitBack, sHitMusicBtn;
static PORT_HOST SsRect4 sHitCard[12];
static PORT_HOST s32 sHitCardStep[12]; /* relative offset in sList (-4..+4) */
static PORT_HOST s32 sHitCardCount;
static PORT_HOST SsRect4 sHitSong[7], sHitMusicBox, sHitMusicPick, sHitMusicBack;
static PORT_HOST s32 sHitSongIdx[7], sHitSongCount;
static PORT_HOST s32 sSsGoalSteps; /* pending left/right stage steps from a card tap */
static PORT_HOST s32 sSsGoalSong, sSsGoalSongActive;
static PORT_HOST f32 sSsDragX, sSsDragY;

static s32 Ss_Hit(const SsRect4 *r, f32 x, f32 y) {
    return x >= r->x0 && x <= r->x1 && y >= r->y0 && y <= r->y1;
}

/* ------------------------------------------------------------------------------------------------ words */
enum { W_ARENA, W_BACK, W_FIGHT, W_SWAP, W_MUSIC_SHORT, W_PICKMUSIC, W_PICK, W_PLAYING, W_BATTLE, W_P1, W_P2, W_CPU, W_FOE, W_TEAM1, W_TEAM2, W_COUNT };
static const char *Ss_Word(s32 id) {
    static const char *const kWords[W_COUNT][3] = {
        { "ARENA", "ARENA", "ARENA" },
        { "Back", "Voltar", "Volver" },
        { "FIGHT HERE", "LUTAR AQUI", "LUCHAR AQU\xC3\x8D" },
        { "CHANGE MUSIC", "TROCAR M\xC3\x9ASICA", "CAMBIAR M\xC3\x9ASICA" },
        { "MUSIC", "M\xC3\x9ASICA", "M\xC3\x9ASICA" },
        { "CHOOSE THE MUSIC", "ESCOLHA A M\xC3\x9ASICA", "ELIGE LA M\xC3\x9ASICA" },
        { "Choose", "Escolher", "Elegir" },
        { "PLAYING", "TOCANDO", "SONANDO" },
        { "LET THE BATTLE BEGIN!", "QUE COMECE A BATALHA!", "\xC2\xA1QUE EMPIECE LA BATALLA!" },
        { "PLAYER 1", "JOGADOR 1", "JUGADOR 1" },
        { "PLAYER 2", "JOGADOR 2", "JUGADOR 2" },
        { "CPU", "CPU", "CPU" },
        { "OPPONENT", "ADVERS\xC3\x81RIO", "RIVAL" },
        { "TEAM 1", "EQUIPE 1", "EQUIPO 1" },
        { "TEAM 2", "EQUIPE 2", "EQUIPO 2" },
    };
    s32 lang = Port_Setting("dr_lang", 0);

    return kWords[id][lang >= 0 && lang < 3 ? lang : 0];
}

/* ------------------------------------------------------------------------------------------------ small maths */
static const char *const kBlurb[35] = {
    "Terra aberta sob o sol do meio-dia.",
    "Montanhas de pedra, palco de duelos antigos.",
    "C\xC3\xA9u verde, \xC3\xA1guas calmas e uma batalha lend\xC3\xA1ria.",
    "Cinco minutos para o planeta explodir.",
    "O maior torneio do mundo, sob o sol.",
    "Acima das nuvens, onde os guerreiros treinam.",
    "O ringue de Cell sob o c\xC3\xA9u da tarde.",
    "O mundo sagrado dos deuses.",
    "Um dia l\xC3\xA1 fora vale um ano aqui dentro.",
    "O que restou depois da passagem dos androides.",
    "Estrada entre picos, sem lugar para fugir.",
    "Pequenas ilhas cercadas pelo mar.",
    "A ilha do Mestre Kame, no meio do oceano.",
    "Um planeta distante mergulhado na noite.",
    "Um campo de gelo que n\xC3\xA3o perdoa um passo em falso.",
    "A Terra devastada pela batalha.",
    "Sem ch\xC3\xA3o, sem c\xC3\xA9u: s\xC3\xB3 o poder dos lutadores.",
    "A vila mais animada de todas.",
    "O outro mundo, onde os vil\xC3\xB5" "es ainda lutam.",
    "Areia sem fim sob um sol impiedoso.",
    "O castelo do Rei, cen\xC3\xA1rio de uma invas\xC3\xA3o.",
    "A torre onde a Fita Vermelha se escondeu.",
    "O lar onde a aventura come\xC3\xA7ou.",
    "O entardecer cobre a terra aberta.",
    "A noite cai sobre a terra aberta.",
    "Pedras douradas pelo fim de tarde.",
    "Duelo entre rochas sob as estrelas.",
    "A grande final ao p\xC3\xB4r do sol.",
    "O ringue onde o destino da Terra foi decidido.",
    "A cidade destru\xC3\xAD" "da ao entardecer.",
    "Luzes apagadas, s\xC3\xB3 restam as ru\xC3\xADnas.",
    "O deserto em brasa no fim do dia.",
    "Dunas frias sob a lua.",
    "A estrada da montanha ao p\xC3\xB4r do sol.",
    "Um planeta distante no crep\xC3\xBAsculo.",
};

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
    f32 w, f, safe = 0.0f;
    s32 aspect = Port_PageAspectMilli();

    Ps_PageSet();
    sL = Ps_Left();
    sR = 512.0f - sL;
    /* Keep interactive side plates clear of Ultrawide (19.5:9 / 20:9 / 21:9 / 32:9) display cutouts
       while the 3D stage/backdrop continues edge-to-edge behind them. */
    if (aspect >= 1950) {
        safe = (sR - sL) * (aspect >= 2500 ? 0.06f : 0.035f);
        sL += safe;
        sR -= safe;
    }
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
#define SS_ISO_CACHE 8    /* Covers all 5 preloaded carousel cards + neighbors -> zero eviction thrashing/flicker while staying compact */
typedef struct SsIsoSlot {
    s32 stage;
    s32 fail;
    u32 stamp;
    void *data;
    MTexRes *pic;
} SsIsoSlot;
static PORT_HOST SsIsoSlot sIso[SS_ISO_CACHE];
static PORT_HOST u32 sIsoTick;
static PORT_HOST u32 sIsoCooldown;

/* Evict non-active ISO thumbnails before loading a heavy 3D arena so PS2 EE heap never fragments/OOMs. */
static void Ss_IsoTrimForArena(s32 keepStage) {
    s32 i, any = 0;

    for (i = 0; i < SS_ISO_CACHE; i++) {
        if (sIso[i].data != NULL && sIso[i].stage != keepStage) {
            any = 1;
            break;
        }
    }
    if (!any) {
        return;
    }
    sceGsSyncPath(0, 0);
    for (i = 0; i < SS_ISO_CACHE; i++) {
        if (sIso[i].data != NULL && sIso[i].stage != keepStage) {
            Heap_Free(sIso[i].data);
            sIso[i].data = NULL;
            sIso[i].pic = NULL;
            sIso[i].stage = -1;
            sIso[i].fail = 0;
            sIso[i].stamp = 0;
        }
    }
}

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
            return sIso[ready[(s32)(sNowMs / 1600) % n]].pic;
        }
        return NULL;
    }
    if (!SS_VALID_STAGE(stage)) {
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

    if (!SS_VALID_STAGE(stage) || stage == SS_RANDOM) {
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

/* A picture's texture list that was made ready points past itself. One nobody prepared keeps whatever bytes were there
   (0x53484254 in a log), and reading through it closed the game on this screen (PortStageSel_Draw). */
static s32 Ss_TexReady(const void *res, const void *tex) {
    return tex != NULL && (uintptr_t)tex >= (uintptr_t)res && (uintptr_t)tex - (uintptr_t)res <= 0x400000;
}

/* Draw UV subrect [u0..u1] x [v0..v1] of an ISO stage MTexRes (8 tiles of 128x256 forming 512x512, or 1-tile extra BTBR preview). */
static void Ss_IsoDrawRect(MTexRes *pic, f32 x0, f32 y0, f32 x1, f32 y1, f32 u0, f32 v0, f32 u1, f32 v1, u32 tint, s32 alpha) {
    f32 su0 = u0 * 512.0f, sv0 = v0 * 512.0f, su1 = u1 * 512.0f, sv1 = v1 * 512.0f;
    f32 du = su1 - su0, dv = sv1 - sv0;
    s32 r = (s32)((tint >> 16) & 0xFF), g = (s32)((tint >> 8) & 0xFF), b = (s32)(tint & 0xFF);
    s32 row, col;

    if (pic == NULL || du <= 0.001f || dv <= 0.001f || x1 <= x0 || y1 <= y0) {
        return;
    }
    if (*(u32 *)pic < 8 && Ss_TexReady(pic, pic->tex)) {
        u64 tex0 = *(u64 *)(pic->tex + 0x30);
        f32 tw = (f32)(1 << (s32)((tex0 >> 26) & 0xF));
        f32 th = (f32)(1 << (s32)((tex0 >> 30) & 0xF));
        SsLoadSprite list[2];
        memset(list, 0, sizeof(list));
        list[0].flags = 1;
        list[0].tex = 0;
        list[0].x0 = (s32)(Ps_X(x0) * 16.0f);
        list[0].y0 = (s32)(Ps_Y(y0) * 16.0f);
        list[0].x1 = (s32)(Ps_X(x1) * 16.0f);
        list[0].y1 = (s32)(Ps_Y(y1) * 16.0f);
        list[0].u0 = (s32)(u0 * tw);
        list[0].v0 = (s32)(v0 * th);
        list[0].u1 = (s32)(u1 * tw);
        list[0].v1 = (s32)(v1 * th);
        list[0].r = r;
        list[0].g = g;
        list[0].b = b;
        list[0].a = alpha;
        list[1].flags = 2;
        Sprite_DrawListFine(pic, list);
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
            list[0].x0 = (s32)(Ps_X(px0) * 16.0f);
            list[0].y0 = (s32)(Ps_Y(py0) * 16.0f);
            list[0].x1 = (s32)(Ps_X(px1) * 16.0f);
            list[0].y1 = (s32)(Ps_Y(py1) * 16.0f);
            list[0].u0 = (s32)(cx0 - tu0);
            list[0].v0 = (s32)(cy0 - tv0);
            list[0].u1 = (s32)(cx1 - tu0);
            list[0].v1 = (s32)(cy1 - tv0);
            list[0].r = r;
            list[0].g = g;
            list[0].b = b;
            list[0].a = alpha;
            list[1].flags = 2;
            Sprite_DrawListFine(pic, list);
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
        return STG_PIC_00 + ready[(s32)(sNowMs / 1600) % n];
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
#ifdef DRAGONRAGE_BTBR
    /* BTBR Beta 5 replaces disc stage art across 0..75: prefer the real ISO preview over vanilla BT3 static PNGs. */
    if (stage != SS_RANDOM) {
        MTexRes *iso = Ss_IsoGet(stage);
        if (iso != NULL) {
            Ss_IsoDrawRect(iso, x0, y0, x1, y1, u0, v0, u1, v1, tint, alpha);
            return;
        }
    }
    {
        s32 id = Ss_Pic(stage);
        if (id >= 0) {
            Ps_Sprite(id, x0, y0, x1, y1, u0, v0, u1, v1, tint, alpha);
        }
    }
#else
    /* Prefer stable pre-rendered stage thumbnail (stg_00..34) when available so cards never flicker/swap mid-scroll. */
    s32 id = Ss_Pic(stage);
    if (id >= 0) {
        Ps_Sprite(id, x0, y0, x1, y1, u0, v0, u1, v1, tint, alpha);
        return;
    }
    MTexRes *iso = Ss_IsoGet(stage);
    if (iso != NULL) {
        Ss_IsoDrawRect(iso, x0, y0, x1, y1, u0, v0, u1, v1, tint, alpha);
    }
#endif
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

/* ------------------------------------------------------------------------------------------------ the fighters */
#define SS_FACES 6
typedef struct SsFaceSlot {
    s32 file;      /* file id + 1 (0 empty) */
    u32 stamp;
    void *data;
    MTexRes *pic;
} SsFaceSlot;
static PORT_HOST SsFaceSlot sFace[SS_FACES];
static PORT_HOST u32 sFaceTick;

static void Ss_FaceFreeAll(void) {
    s32 i, any = 0;

    for (i = 0; i < SS_FACES; i++) {
        any |= sFace[i].data != NULL;
    }
    if (any) {
        sceGsSyncPath(0, 0);
    }
    for (i = 0; i < SS_FACES; i++) {
        if (sFace[i].data != NULL) {
            Heap_Free(sFace[i].data);
        }
        memset(&sFace[i], 0, sizeof(sFace[i]));
    }
}

static MTexRes *Ss_FaceGet(s32 file) {
    s32 i;

    for (i = 0; i < SS_FACES; i++) {
        if (file >= 0 && sFace[i].file == file + 1) {
            sFace[i].stamp = ++sFaceTick;
            return sFace[i].pic;
        }
    }
    return NULL;
}

/* Reads one portrait: the very file the character select shows, so any disc (modded too), an added skin and a Z
   Warriors fighter with an imported picture come out as they do there. 1: something was read this call. */
static s32 Ss_FaceAsk(s32 file) {
    s32 i, slot = 0;
    u32 oldest = 0xFFFFFFFFu;
    void *packed, *unpacked;
    MTexRes *res;

    if (file < 0) {
        return 0;
    }
    for (i = 0; i < SS_FACES; i++) {
        if (sFace[i].file == file + 1) {
            return 0;
        }
    }
    for (i = 0; i < SS_FACES; i++) {
        if (sFace[i].file == 0) {
            slot = i;
            break;
        }
        if (sFace[i].stamp < oldest) {
            oldest = sFace[i].stamp;
            slot = i;
        }
    }
    if (sFace[slot].data != NULL) {
        sceGsSyncPath(0, 0);
        Heap_Free(sFace[slot].data);
    }
    memset(&sFace[slot], 0, sizeof(sFace[slot]));
    sFace[slot].file = file + 1;
    sFace[slot].stamp = ++sFaceTick;
    packed = File_LoadSync(file, NULL, 0);
    if (packed == NULL) {
        return 1;
    }
    unpacked = Sprite_Unpack(packed, NULL, NULL);
    Heap_Free(packed);
    if (unpacked == NULL) {
        return 1;
    }
    res = (MTexRes *)unpacked;
    Res_RelocateOffsets(&res, res, res);
    sFace[slot].data = unpacked;
    sFace[slot].pic = res;
    return 1;
}

/* The part [a0..a1] x [b0..b1] (fractions) of a portrait into a box of the page. */
static void Ss_FaceDraw(MTexRes *res, f32 x0, f32 y0, f32 x1, f32 y1, f32 a0, f32 b0, f32 a1, f32 b1, s32 flip, s32 r, s32 g, s32 b, s32 alpha) {
    SsLoadSprite list[2];
    u64 tex0;
    s32 w, h;

    if (res == NULL || !Ss_TexReady(res, res->tex) || alpha <= 0 || x1 <= x0 || y1 <= y0) {
        return;
    }
    tex0 = *(u64 *)(res->tex + 0x30);
    w = 1 << (s32)((tex0 >> 26) & 0xF);
    h = 1 << (s32)((tex0 >> 30) & 0xF);
    memset(list, 0, sizeof(list));
    list[0].flags = 1;
    list[0].x0 = (s32)(Ps_X(x0) * 16.0f);
    list[0].y0 = (s32)(Ps_Y(y0) * 16.0f);
    list[0].x1 = (s32)(Ps_X(x1) * 16.0f);
    list[0].y1 = (s32)(Ps_Y(y1) * 16.0f);
    list[0].u0 = (s32)((f32)w * (flip ? a1 : a0));
    list[0].u1 = (s32)((f32)w * (flip ? a0 : a1));
    list[0].v0 = (s32)((f32)h * b0);
    list[0].v1 = (s32)((f32)h * b1);
    list[0].r = r;
    list[0].g = g;
    list[0].b = b;
    list[0].a = alpha > 128 ? 128 : alpha;
    list[1].flags = 2;
    Sprite_DrawListFine(res, list);
}
static f32 Ss_FaceAspect(MTexRes *res) { /* width over height */
    u64 tex0;

    if (res == NULL || !Ss_TexReady(res, res->tex)) {
        return 0.5f;
    }
    tex0 = *(u64 *)(res->tex + 0x30);
    return (f32)(1 << (s32)((tex0 >> 26) & 0xF)) / (f32)(1 << (s32)((tex0 >> 30) & 0xF));
}

static void Ss_FaceFreeAll(void);
static PORT_HOST s32 sImpact;
static PORT_HOST s32 sPrevBgm, sPrevPlaying;
/* ------------------------------------------------------------------------------------------------ the frame */
s32 PortStageSel_UsesNew(void) {
    const char *env = getenv("BT3_STAGE_CLASSIC");

    if (env != NULL) {
        return !atoi(env);
    }
    return !Port_Setting("stage_select_classic", 0); /* live toggle without restart; works for BT3, BT4 and BTBR */
}

/* The arena in 3D: once the cursor has rested on a stage (reading its file holds a frame), the stage's own intro,
   coming in over its picture. Not online (that held frame would be the other player's wait too). arena_3d = 0: never. */
static PORT_HOST s32 sArena;       /* 1 while the 3D is ours */
static PORT_HOST s32 sArenaStage;
static PORT_HOST u64 sArenaMs;     /* since when it is up */
static void Ss_ArenaOff(void) {
    if (sArena) {
        ChrView_PortStageEnd();
        Port_MenuScene3D(0);
    }
    sArena = 0;
}
/* Draws it: how much of the dark still lies over it (0 none), -1 no arena this frame. */
static f32 Ss_Arena(s32 stage, f32 since) {
    if (!Port_Setting("arena_3d", 1) || Port_NetActive() || Port_NetSession() || since < 0.70f) {
        Ss_ArenaOff();
        return -1.0f;
    }
    Port_MenuScene3D(1); /* (every frame: the character select under this one says 0) */
    if (!sArena) {
        sArena = 1;
        sArenaStage = -1;
    }
    if (sArenaStage != stage) {
        /* Keep visible carousel cards cached so switching to 3D never flashes blank cards. */
        sArenaStage = -1;
    }
    if (!ChrView_PortStageFrame(stage)) {
        Ss_ArenaOff();
        return -1.0f;
    }
    if (sArenaStage != stage) {
        sArenaStage = stage;
        sArenaMs = sNowMs;
    }
    return 1.0f - Ss_Clamp((Ss_Sec(sArenaMs) - 0.1f) / 0.4f);
}

void PortStageSel_Off(void) {
    if (sUp || sWasUp) {
        if (sWasUp && !sLeaving) {
            Port_ArenaSfx(SFX_BACK);
        }
        Ss_IsoFreeAll();
        Ss_FaceFreeAll();
        Port_TboArtFreeStage();
    }
    Ss_ArenaOff();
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
        Ss_FaceFreeAll();
        sImpact = 0;
        sPrevBgm = v->bgm;
        sPrevPlaying = v->bgmPlaying;
        Port_ArenaSfx(SFX_ENTER);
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
#ifndef __ANDROID__
        if (!sFloor && GsDraw_ScreenScaleFloorGet() == 0) {
            GsDraw_ScreenScaleFloor(6); /* (desktop: 1.5x floor; Android respects the player's own resolution for 60 FPS on Mali/Adreno) */
            sFloor = 1;
        }
#endif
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
        if (SS_VALID_STAGE(v->ids[k])) {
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
        if (sWasUp) {
            Port_ArenaSfx(SFX_MOVE);
            Port_ArenaSfx(SFX_OPEN);
        }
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
            sPrevBgm = v->bgm;
        }
        Port_ArenaSfx(sMusicOpen ? SFX_MUSIC_IN : v->bgmPlaying != sPrevPlaying ? SFX_MUSIC_PICK : SFX_BACK);
        sPrevPlaying = v->bgmPlaying;
    } else if (sMusicOpen && v->bgm != sPrevBgm) {
        sPrevBgm = v->bgm;
        Port_ArenaSfx(SFX_MUSIC_MOVE);
    }
    {
        f32 k2 = sDt * 16.0f;

        sBgmPos += ((f32)v->bgm - sBgmPos) * (k2 > 1.0f ? 1.0f : k2);
    }
    if (v->leaving && !sLeaving) {
        sLeaving = 1;
        sLeaveMs = sNowMs;
        Port_ArenaSfx(SFX_CONFIRM);
    } else if (!v->leaving && sLeaving) {
        /* Online rollback may revert a predicted confirmation; clear the overlay immediately. */
        sLeaving = 0;
    }
    sUp = 1;
    sWasUp = 1;
}

/* ------------------------------------------------------------------------------------------------ the film's measures */
/* The approved film is 1600 x 720: these are its coordinates (x from the left edge, from the right edge, from the
   middle), with the shake of the impacts. */
#define KU (1.25f * sKx)
#define KV (1.25f * sKy)
#define FL(x) (sL + (x) * KU + sShX)
#define FR(x) (sR - (1600.0f - (x)) * KU + sShX)
#define FC(x) (256.0f + ((x) - 800.0f) * KU + sShX)
#define FY(y) (sTop + (y) * KV + sShY)
static PORT_HOST f32 sShX, sShY;

static void Ss_Glow(f32 cx, f32 cy, f32 rx, f32 ry, s32 r, s32 g, s32 b, s32 a) {
    u32 mid = Ss_C(r, g, b, a), edge = Ss_C(r, g, b, 0);
    f32 t0, t1;
    s32 k;

    for (k = 0; k < 28; k++) {
        t0 = (f32)k * 0.2243995f;
        t1 = (f32)(k + 1) * 0.2243995f;
        Ps_Quad(cx, cy, cx, cy, cx + Ss_Cos(t0) * rx, cy + Ss_Sin(t0) * ry, cx + Ss_Cos(t1) * rx, cy + Ss_Sin(t1) * ry, mid, mid, edge, edge);
    }
}
/* A slanted band: top edge from (x0, y0) to (x1, y0), the bottom one moved left by `slant`. */
static void Ss_Slant(f32 x0, f32 x1, f32 y0, f32 y1, f32 slantL, f32 slantR, u32 top, u32 bottom) {
    Ps_Quad(x0, y0, x1, y0, x0 - slantL, y1, x1 - slantR, y1, top, top, bottom, bottom);
}
static void Ss_Say(f32 x, f32 y, const char *s, f32 px, f32 maxw, s32 align, s32 r, s32 g, s32 b, s32 a, f32 ow) {
    Ss_Text(x, y, s, px * 1.25f, maxw, align, Ss_C(r, g, b, a), Ss_C(r * 9 / 10, g * 9 / 10, b * 9 / 10, a), Ss_C(6, 8, 18, a), Ss_C(6, 8, 18, a), ow);
}
static s32 Ss_A(f32 v) { /* 0..1 -> 0..255 */
    return (s32)(255.0f * Ss_Clamp(v));
}

/* ------------------------------------------------------------------------------------------------ the stage behind */
static void Ss_Backdrop(s32 stage, f32 t) {
    f32 u0, v0, u1, v1;

    if (!Ss_HasPic(stage)) {
        Ps_Rect(sL, 0.0f, sR, 448.0f, Ss_C(22, 40, 76, 255), Ss_C(6, 8, 20, 255));
        return;
    }
    Ss_Flight(stage, 2.0f + t * 0.8f, sR - sL, 448.0f, 0, &u0, &v0, &u1, &v1);
    Ss_DrawStageRect(stage, sL, 0.0f, sR, 448.0f, u0, v0, u1, v1, PS_PLAIN, 0x80);
}
static void Ss_Shade(void) { /* the film's darkening: top, bottom and the sides */
    u32 no = Ss_C(5, 7, 16, 0), base = Ss_C(5, 7, 16, 22), top = Ss_C(5, 7, 16, 190), bot = Ss_C(5, 7, 16, 232), side = Ss_C(5, 7, 16, 105);

    Ps_Rect(sL, 0.0f, sR, 448.0f, base, base);
    Ps_Rect(sL, 0.0f, sR, 160.0f, top, no);
    Ps_Rect(sL, 250.0f, sR, 448.0f, no, bot);
    Ps_Quad(sL, 0.0f, sL + 110.0f, 0.0f, sL, 448.0f, sL + 110.0f, 448.0f, side, no, side, no);
    Ps_Quad(sR - 110.0f, 0.0f, sR, 0.0f, sR - 110.0f, 448.0f, sR, 448.0f, no, side, no, side);
}
static void Ss_Embers(f32 t) {
    s32 k;

    for (k = 0; k < 80; k++) {
        f32 sx = Ss_Hash(k * 5 + 1), sy = Ss_Hash(k * 5 + 2), v = 0.5f + 1.7f * Ss_Hash(k * 5 + 3), r = 0.7f + 1.7f * Ss_Hash(k * 5 + 4);
        f32 py = sy - t * v * 0.11f, px = sx + 0.02f * Ss_Sin(t * 1.7f + sy * 30.0f), x, y;
        u32 c;

        py -= (f32)(s32)py;
        if (py < 0.0f) {
            py += 1.0f;
        }
        c = Ss_C(255, 190 + (s32)(18.0f * v), 80, (s32)(220.0f * Ss_Abs(Ss_Sin(3.1415927f * py))));
        x = sL + px * (sR - sL);
        y = py * 448.0f;
        Ss_Glow(x, y, r * 2.2f * KU, r * 2.2f * KV, 255, 160, 40, (s32)(90.0f * Ss_Abs(Ss_Sin(3.1415927f * py))));
        Ps_Rect(x - r * 0.6f * KU, y - r * 0.6f * KV, x + r * 0.6f * KU, y + r * 0.6f * KV, c, c);
    }
}

/* ------------------------------------------------------------------------------------------------ aura and fighters */
static void Ss_Aura(f32 cx, s32 r, s32 g, s32 b, f32 t, f32 p, s32 seed) {
    s32 k;

    if (p <= 0.0f) {
        return;
    }
    Ss_Glow(cx, FY(560.0f), 330.0f * KU, 330.0f * KV, r, g, b, (s32)(150.0f * p));
    Ss_Glow(cx, FY(400.0f), 250.0f * KU, 340.0f * KV, r, g, b, (s32)((105.0f + 25.0f * Ss_Sin(t * 7.0f)) * p));
    for (k = 0; k < 7; k++) { /* tongues of the flame */
        f32 x = cx + ((f32)k - 3.0f) * 58.0f * KU;
        f32 h = 330.0f + 170.0f * Ss_Hash(seed + k) - 38.0f * Ss_Abs((f32)k - 3.0f) + 45.0f * Ss_Sin(t * 6.0f + (f32)k * 1.9f);
        f32 tip = x + 24.0f * KU * Ss_Sin(t * 4.3f + (f32)k);
        u32 low = Ss_C(r, g, b, (s32)(72.0f * p)), high = Ss_C(r, g, b, 0);

        Ps_Quad(tip, FY(720.0f - h - 60.0f), tip, FY(720.0f - h - 60.0f), x - 55.0f * KU, FY(760.0f), x + 55.0f * KU, FY(760.0f), high, high, low, low);
    }
    for (k = 0; k < 22; k++) { /* the streaks going up */
        f32 x = cx + (Ss_Hash(seed * 3 + k) - 0.5f) * 460.0f * KU;
        f32 ph = Ss_Hash(seed * 7 + k) + t * (0.7f + 0.8f * Ss_Hash(seed * 11 + k));
        f32 y, len = 60.0f + 90.0f * Ss_Hash(seed * 13 + k);
        s32 a;

        ph -= (f32)(s32)ph;
        y = 740.0f - ph * 700.0f;
        a = (s32)(190.0f * Ss_Abs(Ss_Sin(3.1415927f * ph)) * p);
        Ps_Rect(x - 1.6f * KU, FY(y), x + 1.6f * KU, FY(y + len), Ss_C(r + 90 > 255 ? 255 : r + 90, g + 90 > 255 ? 255 : g + 90, b + 90 > 255 ? 255 : b + 90, a), Ss_C(r, g, b, 0));
    }
}

static void Ss_Fighter(s32 side, f32 t, f32 p, f32 win) {
    const SsFighter *f = &sV.team[side][0];
    MTexRes *res = Ss_FaceGet(f->file);
    f32 s = side == 0 ? -1.0f : 1.0f;
    f32 hover = t * 1.55f + (side == 0 ? 0.0f : 2.4f);
    f32 k = 1.0f + 0.008f * Ss_Sin(hover * 1.3f) + 0.07f * win, h = 600.0f * k, w, cx, top, x0, x1, y0, y1;
    s32 n;
    static const f32 kOff[8][2] = {{1, 0}, {-1, 0}, {0, 1}, {0, -1}, {.7f, .7f}, {-.7f, .7f}, {.7f, -.7f}, {-.7f, -.7f}};

    if (p <= 0.0f) {
        return;
    }
    cx = (side == 0 ? FL(255.0f) : FR(1345.0f)) + (s * (1.0f - Ss_Back(p)) * 760.0f - s * 38.0f * win + 9.0f * s * Ss_Sin(hover * 0.55f)) * KU;
    if (res == NULL) {
        if (f->file < 0) {
            Ss_Say(cx, FY(400.0f), "?", 260.0f, 0.0f, 1, 255, 255, 255, 255, 3.0f);
        }
        return;
    }
    w = h * Ss_FaceAspect(res);
    top = 744.0f - h + 17.0f * Ss_Sin(hover) + 3.0f * Ss_Sin(hover * 2.1f);
    x0 = cx - w * 0.5f * KU;
    x1 = cx + w * 0.5f * KU;
    y0 = FY(top);
    y1 = FY(top + h);
    for (n = 0; n < 8; n++) { /* the lit edge */
        f32 dx = kOff[n][0] * 7.0f * KU, dy = kOff[n][1] * 7.0f * KV;

        Ss_FaceDraw(res, x0 + dx, y0 + dy, x1 + dx, y1 + dy, 0.0f, 0.0f, 1.0f, 1.0f, side, side == 0 ? 40 : 255, side == 0 ? 150 : 90, side == 0 ? 255 : 40, 30);
    }
    Ss_FaceDraw(res, x0, y0, x1, y1, 0.0f, 0.0f, 1.0f, 1.0f, side, 128, 128, 128, 128);
}

/* The rest of a team: small portraits in a column between the leader and the VS. */
static void Ss_Mates(s32 side, f32 t, f32 p) {
    s32 n = sV.teamCount[side], k;
    u32 line = side == 0 ? Ss_C(80, 170, 255, 255) : Ss_C(255, 115, 80, 255);

    for (k = 1; k < n && k < 5; k++) {
        f32 q = Ss_Back((p - 0.12f * (f32)k) / 0.6f), s = side == 0 ? -1.0f : 1.0f;
        f32 y = 245.0f + 82.0f * (f32)(k - 1) + 5.0f * Ss_Sin(t * 1.55f + (f32)k * 1.3f);
        f32 cx = (side == 0 ? FL(500.0f) : FR(1100.0f)) + s * (1.0f - q) * 700.0f * KU;
        MTexRes *res = Ss_FaceGet(sV.team[side][k].file);

        if (p - 0.12f * (f32)k <= 0.0f) {
            continue;
        }
        Ss_Round(cx - 42.0f * KU, FY(y - 38.0f), cx + 42.0f * KU, FY(y + 38.0f), 16.0f, line);
        Ss_Round(cx - 38.0f * KU, FY(y - 34.0f), cx + 38.0f * KU, FY(y + 34.0f), 13.0f, Ss_C(10, 14, 32, 255));
        if (res != NULL) {
            f32 b = Ss_FaceAspect(res) * 0.76f * 68.0f / 76.0f; /* the head and shoulders */

            Ss_FaceDraw(res, cx - 38.0f * KU, FY(y - 34.0f), cx + 38.0f * KU, FY(y + 34.0f), 0.12f, 0.02f, 0.88f, 0.02f + b, side, 128, 128, 128, 128);
        } else {
            Ss_Say(cx, FY(y), "?", 40.0f, 0.0f, 1, 255, 255, 255, 255, 1.5f);
        }
    }
}

/* A lightning from a to b: a path broken in halves again and again, drawn as one ribbon that thins to its ends, with a
   wide soft glow under a thin white heart, and a branch or two. */
#define SS_BOLT 17
static void Ss_Ribbon(const f32 *x, const f32 *y, s32 n, f32 w0, f32 w1, u32 c) { /* x, y: film's pixels */
    f32 lx = 0.0f, ly = 0.0f, rx = 0.0f, ry = 0.0f;
    s32 k;

    for (k = 0; k < n; k++) {
        s32 a = k > 0 ? k - 1 : 0, b = k < n - 1 ? k + 1 : n - 1;
        f32 dx = x[b] - x[a], dy = y[b] - y[a], len = Ss_Sqrt(dx * dx + dy * dy);
        f32 w = (w0 + (w1 - w0) * (f32)k / (f32)(n - 1)) * 0.5f;
        f32 nx = len > 0.01f ? -dy / len * w : w, ny = len > 0.01f ? dx / len * w : 0.0f;
        f32 plx = FC(x[k] + nx), ply = FY(y[k] + ny), prx = FC(x[k] - nx), pry = FY(y[k] - ny);

        if (k > 0) {
            Ps_Quad(lx, ly, plx, ply, rx, ry, prx, pry, c, c, c, c);
        }
        lx = plx; ly = ply; rx = prx; ry = pry;
    }
}
static void Ss_Path(f32 *x, f32 *y, f32 ax, f32 ay, f32 bx, f32 by, f32 spread, s32 seed) {
    f32 dx = bx - ax, dy = by - ay, len = Ss_Sqrt(dx * dx + dy * dy), nx, ny;
    s32 step, k;

    if (len < 1.0f) {
        len = 1.0f;
    }
    nx = -dy / len;
    ny = dx / len;
    x[0] = ax; y[0] = ay; x[SS_BOLT - 1] = bx; y[SS_BOLT - 1] = by;
    for (step = SS_BOLT - 1; step > 1; step /= 2) {
        for (k = step / 2; k < SS_BOLT; k += step) {
            f32 d = (Ss_Hash(seed + k * 7) - 0.5f) * spread * (f32)step / (f32)(SS_BOLT - 1);

            x[k] = (x[k - step / 2] + x[k + step / 2]) * 0.5f + nx * d;
            y[k] = (y[k - step / 2] + y[k + step / 2]) * 0.5f + ny * d;
        }
    }
}
static void Ss_Bolt(f32 ax, f32 ay, f32 bx, f32 by, s32 seed, s32 r, s32 g, s32 b, f32 alpha) {
    f32 x[SS_BOLT], y[SS_BOLT], u[SS_BOLT], v[SS_BOLT];
    s32 k;

    Ss_Path(x, y, ax, ay, bx, by, 95.0f, seed);
    Ss_Ribbon(x, y, SS_BOLT, 24.0f, 6.0f, Ss_C(r, g, b, (s32)(34.0f * alpha)));
    Ss_Ribbon(x, y, SS_BOLT, 11.0f, 2.5f, Ss_C(r, g, b, (s32)(105.0f * alpha)));
    Ss_Ribbon(x, y, SS_BOLT, 4.5f, 0.6f, Ss_C(r, g, b, (s32)(235.0f * alpha)));
    Ss_Ribbon(x, y, SS_BOLT, 1.8f, 0.2f, Ss_C(255, 255, 255, (s32)(255.0f * alpha)));
    for (k = 0; k < 2; k++) { /* the branches */
        s32 from = 4 + k * 6;
        f32 ex = x[from] + (Ss_Hash(seed + 91 + k) - 0.5f) * 150.0f, ey = y[from] + (by - ay) * (0.18f + 0.2f * Ss_Hash(seed + 95 + k));

        Ss_Path(u, v, x[from], y[from], ex, ey, 45.0f, seed + 200 + k * 50);
        Ss_Ribbon(u, v, SS_BOLT, 8.0f, 1.0f, Ss_C(r, g, b, (s32)(70.0f * alpha)));
        Ss_Ribbon(u, v, SS_BOLT, 2.4f, 0.2f, Ss_C((r + 255) / 2, (g + 255) / 2, (b + 255) / 2, (s32)(220.0f * alpha)));
    }
}

static void Ss_Versus(f32 t, f32 p, f32 win) {
    f32 cx = FC(800.0f), cy = FY(322.0f), k;
    s32 a = Ss_A(p), n, j;

    if (p <= 0.0f) {
        return;
    }
    k = Ss_Back(p) * (1.0f + 0.045f * Ss_Sin(t * 5.2f) + 0.18f * win);
    Ss_Glow(cx, cy, 215.0f * k * KU, 215.0f * k * KV, 255, 150, 30, a / 2);
    for (n = 0; n < 3; n++) { /* three above and three below, each flashing and fading on its own beat */
        for (j = 0; j < 2; j++) {
            f32 beat = t * (5.0f + 0.9f * (f32)n) + (f32)(n * 2 + j) * 0.37f;
            s32 turn = (s32)beat, seed = turn * 131 + n * 977 + j * 4099;
            f32 fade = (1.0f - (beat - (f32)turn)) * Ss_Clamp(p);
            f32 far = 800.0f + (Ss_Hash(seed) - 0.5f) * 210.0f;

            if (j == 0) {
                Ss_Bolt(800.0f, 322.0f - 70.0f * k, far, 176.0f + 30.0f * Ss_Hash(seed + 1), seed, 105, 190, 255, fade);
            } else {
                Ss_Bolt(800.0f, 322.0f + 70.0f * k, far, 462.0f + 35.0f * Ss_Hash(seed + 1), seed, 255, 140, 60, fade);
            }
        }
    }
    for (n = 0; n < 20; n++) { /* rays of light: long pointed ones, turning and breathing */
        f32 q = (f32)n * 0.31416f + t * 0.45f, wide = n % 2 ? 0.028f : 0.05f;
        f32 r1 = (n % 2 ? 150.0f : 205.0f) * k * (0.85f + 0.15f * Ss_Sin(t * 3.1f + (f32)n * 2.3f)), r0 = 62.0f * k;
        u32 in = Ss_C(255, 214, 110, a * 150 / 255), out = Ss_C(255, 170, 40, 0);

        Ps_Quad(cx + r0 * Ss_Cos(q - wide) * KU, cy + r0 * Ss_Sin(q - wide) * KV, cx + r0 * Ss_Cos(q + wide) * KU, cy + r0 * Ss_Sin(q + wide) * KV,
                cx + r1 * Ss_Cos(q) * KU, cy + r1 * Ss_Sin(q) * KV, cx + r1 * Ss_Cos(q) * KU, cy + r1 * Ss_Sin(q) * KV, in, in, out, out);
    }
    for (n = 0; n < 2; n++) { /* two rings of energy, circling against each other */
        f32 rot = n == 0 ? t * 2.1f : -t * 1.6f + 1.4f, r = (n == 0 ? 105.0f : 119.0f) * k;

        for (j = 0; j < 2; j++) {
            f32 q = rot + (f32)j * 3.1415927f;

            Ss_Arc(cx, cy, r * 1.25f, 12.0f, q, q + 1.9f, 20, n == 0 ? Ss_C(90, 170, 255, a / 4) : Ss_C(255, 110, 60, a / 4));
            Ss_Arc(cx, cy, r * 1.25f, 4.0f, q, q + 1.9f, 20, n == 0 ? Ss_C(165, 215, 255, a) : Ss_C(255, 170, 120, a));
        }
    }
    for (n = 0; n < 14; n++) { /* sparks thrown off */
        f32 life = t * (0.9f + 0.5f * Ss_Hash(n * 3 + 5)) + Ss_Hash(n * 3 + 6);
        f32 q = Ss_Hash(n * 7 + (s32)life * 13) * 6.2831853f, r;

        life -= (f32)(s32)life;
        r = (90.0f + 150.0f * Ss_Out(life)) * k;
        Ss_Glow(cx + r * Ss_Cos(q) * KU, cy + r * Ss_Sin(q) * KV, 9.0f * KU, 9.0f * KV, 255, 225, 140, (s32)(235.0f * (1.0f - life) * Ss_Clamp(p)));
    }
    if (Port_TboArtState(ARENA_VS) > 0) {
        f32 half = 117.0f * k;

        Ps_Sprite(ARENA_VS, cx - half * KU, cy - half * KV, cx + half * KU, cy + half * KV, 0.0f, 0.0f, 1.0f, 1.0f, PS_PLAIN, a / 2);
    } else {
        Ss_Say(cx, cy, "VS", 88.0f * (k > 0.1f ? k : 0.1f), 0.0f, 1, 255, 238, 150, a, 3.0f);
    }
}

static void Ss_Plate(s32 side, f32 t, f32 p) {
    f32 s = side == 0 ? -1.0f : 1.0f, ox = s * (1.0f - Ss_Out(p)) * 460.0f * KU, sw;
    f32 x = (side == 0 ? FL(0.0f) : FR(1600.0f)) + ox;
    u32 fill = Ss_C(7, 10, 24, 232), line = side == 0 ? Ss_C(80, 170, 255, 255) : Ss_C(255, 115, 80, 255);
    f32 d = -s; /* inwards */

    if (p <= 0.0f) {
        return;
    }
    if (side == 0) {
        Ss_Slant(x - 40.0f * KU, x + 350.0f * KU, FY(448.0f), FY(520.0f), 0.0f, 28.0f * KU, fill, fill);
    } else {
        Ss_Slant(x - 350.0f * KU, x + 40.0f * KU, FY(448.0f), FY(520.0f), -28.0f * KU, 0.0f, fill, fill);
    }
    Ss_Line(x, FY(448.0f), x + d * 350.0f * KU, FY(448.0f), 4.0f, line);
    Ss_Line(x, FY(520.0f), x + d * 322.0f * KU, FY(520.0f), 4.0f, line);
    Ss_Line(x + d * 350.0f * KU, FY(448.0f), x + d * 322.0f * KU, FY(520.0f), 4.0f, line);
    sw = t * 330.0f + (side ? 400.0f : 0.0f);
    sw = sw - (f32)(s32)(sw / 900.0f) * 900.0f - 100.0f;
    if (sw > 0.0f && sw < 290.0f) {
        f32 a = x + d * sw * KU;
        u32 c = Ss_C(255, 255, 255, 55);

        Ps_Quad(a, FY(450.0f), a + d * 30.0f * KU, FY(450.0f), a - d * 26.0f * KU, FY(518.0f), a + d * 4.0f * KU, FY(518.0f), c, c, c, c);
    }
    Ss_Say(x + d * 30.0f * KU, FY(475.0f), sV.team[side][0].name, 44.0f, 290.0f * KU, side ? 2 : 0, 255, 255, 255, 255, 1.6f);
    Ss_Say(x + d * 32.0f * KU, FY(507.0f), Ss_Word(W_P1 + sV.role[side]), 18.0f, 270.0f * KU, side ? 2 : 0,
           side ? 255 : 90, side ? 125 : 175, side ? 90 : 255, 255, 1.0f);
}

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

/* ------------------------------------------------------------------------------------------------ title and arenas */
static void Ss_Heading(s32 stage, f32 since, f32 intro) {
    char name[SS_NAME], pre[SS_NAME], one[8], num[24];
    f32 px = 90.0f, x, p = Ss_Out(since / 0.5f) * Ss_Out(intro), w, sweep = since * 900.0f - 200.0f;
    s32 i = 0, pos = sCur + 1, n = 0;
    const char *word = Ss_Word(W_ARENA);

    while (word[n] != 0 && n < 12) {
        num[n] = word[n];
        n++;
    }
    num[n++] = ' ';
    num[n++] = (char)('0' + (pos / 10) % 10);
    num[n++] = (char)('0' + pos % 10);
    num[n++] = ' ';
    num[n++] = '/';
    num[n++] = ' ';
    num[n++] = (char)('0' + (sListN / 10) % 10);
    num[n++] = (char)('0' + sListN % 10);
    num[n] = 0;
    Ss_Say(FC(800.0f), FY(28.0f - (1.0f - Ss_Out(intro)) * 60.0f), num, 23.0f, 0.0f, 1, 255, 165, 30, 255, 1.4f);
    Ss_Upper(name, Ss_StageName(stage), sizeof(name));
    while (px > 40.0f && Ss_TextW(name, px * 1.25f) > 860.0f * KU) {
        px -= 4.0f;
    }
    w = Ss_TextW(name, px * 1.25f);
    x = FC(800.0f) - w * 0.5f;
    for (n = 0; name[i] != 0; n++) { /* the letters fall one by one */
        s32 len = 1, j;
        f32 q, at;

        while ((name[i + len] & 0xC0) == 0x80) {
            len++;
        }
        for (j = 0; j < len && j < 6; j++) {
            one[j] = name[i + j];
        }
        one[j] = 0;
        for (j = 0; j < i; j++) {
            pre[j] = name[j];
        }
        pre[i] = 0;
        q = Ss_Out((since - (f32)n * 0.022f) / 0.3f) * Ss_Out(intro);
        at = i > 0 ? Ss_TextW(pre, px * 1.25f) : 0.0f;
        if (q > 0.01f && one[0] != ' ') {
            f32 lx = (x + at - FC(0.0f)) / KU;
            s32 gold = Ss_Abs(lx - sweep) < 55.0f;

            Ss_Say(x + at, FY(90.0f - (1.0f - q) * 55.0f), one, px, 0.0f, 0, 255, gold ? 210 : 255, gold ? 90 : 255, Ss_A(q), 2.6f);
        }
        i += len;
    }
    w = 330.0f * Ss_Out(since / 0.6f) * Ss_Out(intro);
    Ss_Slant(FC(800.0f - w), FC(800.0f + w), FY(142.0f), FY(147.0f), -8.0f * KU, 8.0f * KU, Ss_C(255, 165, 30, 255), Ss_C(255, 165, 30, 255));
    if (stage >= 0 && stage < 35 && Port_Setting("dr_lang", 0) == 1) {
        Ss_Say(FC(800.0f), FY(170.0f + (1.0f - p) * 14.0f), kBlurb[stage], 24.0f, 900.0f * KU, 1, 225, 232, 248, Ss_A(p), 1.4f);
    }
}

static void Ss_Strip(f32 t, f32 intro, f32 out) {
    f32 y = 584.0f + (1.0f - Ss_Out((intro - 0.35f) / 0.65f)) * 200.0f + (1.0f - out) * 220.0f;
    s32 base = (s32)(sPos < 0.0f ? sPos - 1.0f : sPos), pass, k;

    sHitCardCount = 0;
    sHitStrip.x0 = sL; sHitStrip.y0 = FY(y - 68.0f); sHitStrip.x1 = sR; sHitStrip.y1 = FY(y + 68.0f);
    if (sListN <= 0 || out <= 0.0f) {
        return;
    }
    for (pass = 0; pass < 2; pass++) {
        for (k = base - 4; k <= base + 5; k++) {
            f32 off = (f32)k - sPos, near = Ss_Clamp(1.0f - Ss_Abs(off)), w, h, x, cy, u0, v0, u1, v1;
            s32 id = sV.ids[sList[(k % sListN + sListN) % sListN]];

            if (off > 4.4f || off < -4.4f || (pass == 1) != (near > 0.02f)) {
                continue;
            }
            if (sListN < 9 && (off > (f32)sListN * 0.5f || off <= -(f32)sListN * 0.5f)) {
                continue; /* a short list: no card twice */
            }
            w = 152.0f + 56.0f * near;
            h = 84.0f + 30.0f * near;
            x = FC(800.0f + off * 172.0f + (off > 1.0f ? 1.0f : off < -1.0f ? -1.0f : off) * 30.0f * (1.0f - near));
            cy = y + 6.0f - 10.0f * near;
            if (sHitCardCount < 12) {
                sHitCard[sHitCardCount].x0 = x - w * 0.5f * KU;
                sHitCard[sHitCardCount].y0 = FY(cy - h * 0.5f);
                sHitCard[sHitCardCount].x1 = x + w * 0.5f * KU;
                sHitCard[sHitCardCount].y1 = FY(cy + h * 0.5f);
                sHitCardStep[sHitCardCount] = k - (s32)(sTarget >= 0.0f ? sTarget + 0.5f : sTarget - 0.5f);
                sHitCardCount++;
            }
            if (pass == 1) {
                f32 g = 0.6f + 0.4f * Ss_Sin(t * 5.0f);

                Ss_Glow(x, FY(cy), (w * 0.5f + 46.0f) * KU, (h * 0.5f + 40.0f) * KV, 255, 180, 40, (s32)(170.0f * near * g));
                Ss_Round(x - (w * 0.5f + 5.0f) * KU, FY(cy - h * 0.5f - 5.0f), x + (w * 0.5f + 5.0f) * KU, FY(cy + h * 0.5f + 5.0f), 20.0f,
                         sOnMusicCol ? Ss_C(180, 190, 210, 255) : Ss_C(255, 190, 50, 255));
            }
            if (Ss_HasPic(id)) {
                Ss_Flight(id, 0.0f, w * KU, h * KV, 1, &u0, &v0, &u1, &v1);
                Ss_PicBox(id, x - w * 0.5f * KU, FY(cy - h * 0.5f), x + w * 0.5f * KU, FY(cy + h * 0.5f), 15.0f, u0, v0, u1, v1, PS_PLAIN, 0x80, 1e9f, 1e9f, 8);
            } else {
                Ss_Round(x - w * 0.5f * KU, FY(cy - h * 0.5f), x + w * 0.5f * KU, FY(cy + h * 0.5f), 15.0f, Ss_C(24, 40, 70, 255));
                Ss_Say(x, FY(cy), id == SS_RANDOM ? "?" : Ss_StageName(id), id == SS_RANDOM ? 56.0f : 18.0f, (w - 12.0f) * KU, 1, 255, 255, 255, 255, 1.0f);
            }
            if (near < 0.98f) {
                Ss_Round(x - w * 0.5f * KU, FY(cy - h * 0.5f), x + w * 0.5f * KU, FY(cy + h * 0.5f), 15.0f, Ss_C(4, 6, 16, (s32)(115.0f * (1.0f - near))));
            }
            if (pass == 1 && near > 0.5f) {
                f32 ay = cy - h * 0.5f - 20.0f + 5.0f * Ss_Sin(t * 6.0f);

                Ss_Tri(x - 13.0f * KU, FY(ay - 8.0f), x + 13.0f * KU, FY(ay - 8.0f), x, FY(ay + 8.0f), Ss_C(255, 215, 80, 255));
            }
        }
    }
}

static void Ss_Footer(f32 t, f32 intro, f32 press, f32 out) {
    f32 p = Ss_Out((intro - 0.6f) / 0.4f), k = 1.0f + 0.03f * Ss_Sin(t * 4.5f) - 0.08f * press;
    f32 y = 678.0f + (1.0f - p) * 80.0f + (1.0f - out) * 150.0f, w = 168.0f * k, h = 27.0f * k, sw, tx;
    char text[SS_NAME + 24];

    if (p <= 0.0f || out <= 0.0f) {
        return;
    }
    Ss_Glow(FC(800.0f), FY(y), (w + 70.0f) * KU, (h + 36.0f) * KV, 255, 140, 0, (s32)(150.0f + 90.0f * Ss_Sin(t * 4.5f)));
    Ss_Slant(FC(800.0f - w + 14.0f), FC(800.0f + w + 14.0f), FY(y - h), FY(y + h), 28.0f * KU, 28.0f * KU, Ss_C(255, 182, 48, 255), Ss_C(255, 148, 14, 255));
    sw = t * 420.0f - (f32)(s32)(t * 420.0f / 760.0f) * 760.0f - 230.0f;
    if (sw > -w && sw < w - 40.0f) {
        u32 c = Ss_C(255, 255, 255, 105);

        Ss_Slant(FC(800.0f + sw + 14.0f), FC(800.0f + sw + 40.0f), FY(y - h), FY(y + h), 28.0f * KU, 28.0f * KU, c, c);
    }
    Ss_Button(0, FC(800.0f - w + 42.0f), FY(y), 40.0f);
    Ss_Text(FC(818.0f), FY(y), sOnMusicCol ? Ss_Word(W_SWAP) : Ss_Word(W_FIGHT), 31.0f * k * 1.25f, (w * 2.0f - 96.0f) * KU, 1, Ss_C(50, 20, 0, 255),
            Ss_C(40, 14, 0, 255), Ss_C(255, 232, 170, 255), 0, 0.0f);
    sHitFight.x0 = FC(800.0f - w); sHitFight.y0 = FY(y - h - 6.0f);
    sHitFight.x1 = FC(800.0f + w + 28.0f); sHitFight.y1 = FY(y + h + 6.0f);
    Ss_Button(2, FC(446.0f), FY(y), 36.0f);
    Ss_Say(FC(470.0f), FY(y), Ss_Word(W_BACK), 20.0f, 130.0f * KU, 0, 235, 238, 250, 255, 1.3f);
    sHitBack.x0 = FC(416.0f); sHitBack.y0 = FY(y - 28.0f);
    sHitBack.x1 = FC(610.0f); sHitBack.y1 = FY(y + 28.0f);
    sHitMusicBtn.x0 = sHitMusicBtn.x1 = 0.0f;
    if (sV.noMusic) {
        return;
    }
    if (!sV.online) {
        Ss_Button(1, FC(1010.0f), FY(y), 36.0f);
        sHitMusicBtn.x0 = FC(980.0f); sHitMusicBtn.y0 = FY(y - 30.0f);
        sHitMusicBtn.x1 = FC(1320.0f); sHitMusicBtn.y1 = FY(y + 30.0f);
    }
    tx = sV.online ? 1000.0f : 1038.0f;
    Ss_Say(FC(tx), FY(y - 13.0f), Ss_Word(W_MUSIC_SHORT), 18.0f, 200.0f * KU, 0, 255, 185, 70, 255, 1.2f);
    Ps_Copy(text, (char *)Ss_SongName(sV.bgmPlaying), sizeof(text));
    Ss_Say(FC(tx), FY(y + 13.0f), text, 20.0f, 270.0f * KU, 0, 235, 238, 250, 255, 1.3f);
}

/* ------------------------------------------------------------------------------------------------ the music */
static void Ss_MusicScreen(f32 open, f32 t) {
    f32 dy, cur = sBgmPos, o = Ss_Clamp(open);
    s32 k, n = sV.bgmCount, first;
    char num[4];

    if (open <= 0.001f || n <= 0) {
        return;
    }
    Ps_Rect(sL, 0.0f, sR, 448.0f, Ss_C(3, 5, 14, (s32)(190.0f * o)), Ss_C(3, 5, 14, (s32)(215.0f * o)));
    dy = (1.0f - open) * 760.0f;
    Ss_Glow(FC(800.0f), FY(360.0f + dy), 620.0f * KU, 420.0f * KV, 255, 140, 20, 70);
    Ss_Round(FC(440.0f), FY(40.0f + dy), FC(1160.0f), FY(680.0f + dy), 30.0f, Ss_C(255, 165, 30, 255));
    Ss_Round(FC(444.0f), FY(44.0f + dy), FC(1156.0f), FY(676.0f + dy), 27.0f, Ss_C(9, 12, 28, 248));
    Ss_Say(FC(480.0f), FY(88.0f + dy), Ss_Word(W_PICKMUSIC), 40.0f, 520.0f * KU, 0, 255, 255, 255, 255, 1.6f);
    Ss_Eq(FC(1022.0f), FY(112.0f + dy), t, 7, 9.0f * 0.8f, 52.0f, Ss_C(255, 185, 55, 255), 0);
    Ss_Slant(FC(478.0f), FC(1122.0f), FY(126.0f + dy), FY(130.0f + dy), 6.0f * KU, 6.0f * KU, Ss_C(255, 165, 30, 255), Ss_C(255, 165, 30, 255));
    first = (s32)(cur + 0.5f) - 3;
    if (first > n - 7) {
        first = n - 7;
    }
    if (first < 0) {
        first = 0;
    }
    sHitSongCount = 0;
    sHitMusicBox.x0 = FC(444.0f); sHitMusicBox.y0 = FY(136.0f + dy);
    sHitMusicBox.x1 = FC(1156.0f); sHitMusicBox.y1 = FY(604.0f + dy);
    for (k = first; k < n && k < first + 7; k++) {
        f32 y = 178.0f + (f32)(k - first) * 64.0f + dy, near = Ss_Clamp(1.0f - Ss_Abs((f32)k - cur));
        s32 on = near > 0.5f, playing = k == sV.bgmPlaying;

        if (sHitSongCount < 7) {
            sHitSong[sHitSongCount].x0 = FC(474.0f); sHitSong[sHitSongCount].y0 = FY(y - 30.0f);
            sHitSong[sHitSongCount].x1 = FC(1130.0f); sHitSong[sHitSongCount].y1 = FY(y + 30.0f);
            sHitSongIdx[sHitSongCount] = k;
            sHitSongCount++;
        }

        Ss_Slant(FC(480.0f), FC(1124.0f), FY(y - 28.0f), FY(y + 28.0f), 10.0f * KU, 10.0f * KU, Ss_C(255, 255, 255, 16), Ss_C(255, 255, 255, 10));
        if (near > 0.02f) {
            Ss_Slant(FC(480.0f - 14.0f * near), FC(1124.0f + 14.0f * near), FY(y - 30.0f), FY(y + 30.0f), 10.0f * KU, 10.0f * KU,
                     Ss_C(255, 182, 48, (s32)(255.0f * near)), Ss_C(240, 128, 10, (s32)(255.0f * near)));
        }
        num[0] = (char)('0' + ((k + 1) / 10) % 10);
        num[1] = (char)('0' + (k + 1) % 10);
        num[2] = 0;
        Ss_Say(FC(520.0f), FY(y), num, 24.0f, 0.0f, 1, 255, on ? 255 : 185, on ? 255 : 70, 255, 1.2f);
        Ss_Say(FC(566.0f), FY(y), Ss_SongName(k), on ? 30.0f : 25.0f, (playing ? 390.0f : 520.0f) * KU, 0, 255, 255, 255, on ? 255 : 215, 1.4f);
        if (playing) {
            Ss_Eq(FC(1060.0f), FY(y + 18.0f), t, 4, 6.0f, 28.0f, on ? Ss_C(40, 16, 0, 255) : Ss_C(120, 230, 160, 255), k);
            Ss_Say(FC(1046.0f), FY(y), Ss_Word(W_PLAYING), 15.0f, 110.0f * KU, 2, on ? 255 : 120, on ? 255 : 230, on ? 255 : 160, 255, 1.0f);
        }
    }
    if (first > 0) {
        f32 y = 138.0f + dy - 3.0f * Ss_Sin(t * 6.0f);

        Ss_Tri(FC(786.0f), FY(y + 10.0f), FC(814.0f), FY(y + 10.0f), FC(800.0f), FY(y - 2.0f), Ss_C(255, 215, 80, 255));
    }
    if (first + 7 < n) {
        f32 y = 600.0f + dy + 3.0f * Ss_Sin(t * 6.0f);

        Ss_Tri(FC(786.0f), FY(y), FC(814.0f), FY(y), FC(800.0f), FY(y + 12.0f), Ss_C(255, 215, 80, 255));
    }
    Ss_Button(0, FC(540.0f), FY(642.0f + dy), 38.0f);
    Ss_Say(FC(566.0f), FY(642.0f + dy), Ss_Word(W_PICK), 22.0f, 200.0f * KU, 0, 255, 255, 255, 255, 1.3f);
    sHitMusicPick.x0 = FC(500.0f); sHitMusicPick.y0 = FY(614.0f + dy);
    sHitMusicPick.x1 = FC(780.0f); sHitMusicPick.y1 = FY(672.0f + dy);
    Ss_Button(2, FC(960.0f), FY(642.0f + dy), 38.0f);
    Ss_Say(FC(986.0f), FY(642.0f + dy), Ss_Word(W_BACK), 22.0f, 150.0f * KU, 0, 255, 255, 255, 255, 1.3f);
    sHitMusicBack.x0 = FC(920.0f); sHitMusicBack.y0 = FY(614.0f + dy);
    sHitMusicBack.x1 = FC(1145.0f); sHitMusicBack.y1 = FY(672.0f + dy);
}

/* ------------------------------------------------------------------------------------------------ the screen */
static void Ss_Preload(void) {
    static const s32 kOrder[5] = {0, 1, -1, 2, -2};
    s32 s, k;
    s32 rapid = sNowMs > sChangeMs && (sNowMs - sChangeMs) < 120;

    if (Ss_Ask(ARENA_VS)) {
        return;
    }
    for (k = 0; k < 5; k++) {
        for (s = 0; s < 2; s++) {
            if (k < sV.teamCount[s] && Ss_FaceAsk(sV.team[s][k].file)) {
                return;
            }
        }
    }
    if (sIsoCooldown > 0) {
        sIsoCooldown--;
    }
    for (k = 0; k < 5 && sListN > 0; k++) {
        s32 id = sV.ids[sList[((sCur + kOrder[k]) % sListN + sListN) % sListN]];

        /* While scrolling rapidly, only ever load the currently highlighted card (k==0) after cooldown. */
        if (rapid && k > 0) {
            break;
        }
        if (SS_VALID_STAGE(id) && id != SS_RANDOM) {
            if (sIsoCooldown == 0 && Ss_IsoAsk(id)) {
                sIsoCooldown = (k == 0) ? 2 : 5;
                return;
            }
            if (Ss_IsoGet(id) == NULL && id < SS_STAGES && Ss_Ask(STG_PIC_00 + id)) {
                return;
            }
        }
    }
}

void PortStageSel_Draw(void) {
    f32 t = Ss_Sec(sBeginMs), since = Ss_Sec(sChangeMs), intro = Ss_Clamp(t / 1.4f);
    s32 changed = sChangeMs > sBeginMs, stage = sStage, s;
    f32 win = 0.0f, l = 0.0f, fp, out, shake, flash;

    /* Render 3D arena BEFORE enabling GS_WHOLE_ON so 3D perspective & depth stay clean and never glitch 2D overlays. */
    Port_GsMarker(GS_MUTE_OFF);
    Port_GsMarker(GS_WHOLE_OFF);
    Ps_SetAnim(-1, -1, 0);
    Ps_SetShift(0.0f);
    Ss_Measure();
    Ss_Preload();
    if (sLeaving) {
        l = Ss_Sec(sLeaveMs);
        win = Ss_Out(l / 0.45f);
    }
    if (!sImpact && t >= 1.08f) {
        sImpact = 1;
        Port_ArenaSfx(SFX_IMPACT);
    }
    shake = Ss_Clamp(1.0f - Ss_Abs(t - 1.18f) / 0.22f);
    if (sLeaving) {
        f32 q = Ss_Clamp(1.0f - Ss_Abs(l - 0.2f) / 0.3f);

        shake = q > shake ? q : shake;
    }
    /* behind everything, one thing only: the arena in 3D, or (until it is up) the stage's picture. From one to the
       other, and from stage to stage, through the dark. */
    sShX = sShY = 0.0f;
    {
        f32 dark = Ss_Arena(stage, changed ? since : t - 0.9f);

        Port_GsMarker(GS_WHOLE_ON);
        if (dark < 0.0f) {
            Ss_Backdrop(stage, t);
            dark = changed ? 1.0f - Ss_Clamp(since / 0.22f) : 0.0f;
        }
        if (dark > 0.0f) {
            u32 c = Ss_C(0, 0, 0, Ss_A(dark));

            Ps_Rect(sL, 0.0f, sR, 448.0f, c, c);
        }
    }
    Ss_Shade();
    sShX = 13.0f * shake * Ss_Sin(t * 90.0f) * KU;
    sShY = 9.0f * shake * Ss_Cos(t * 77.0f) * KV;
    fp = Ss_Clamp((t - 0.15f) / 0.85f);
    Ss_Aura(FL(255.0f), 50, 140, 255, t, Ss_Out(fp), 101);
    Ss_Aura(FR(1345.0f), 255, 75, 40, t, Ss_Out(fp), 211);
    Ss_Embers(t);
    for (s = 0; s < 2; s++) {
        Ss_Fighter(s, t, fp, win);
    }
    for (s = 0; s < 2; s++) {
        Ss_Mates(s, t, Ss_Clamp((t - 0.7f) / 1.0f));
    }
    Ss_Versus(t, Ss_Clamp((t - 0.85f) / 0.5f), win);
    Font_FlushAll();
    for (s = 0; s < 2; s++) {
        Ss_Plate(s, t, Ss_Clamp((t - 0.7f) / 0.6f));
    }
    Ss_Heading(stage, changed ? since : (t > 0.55f ? t - 0.55f : 0.0f), intro);
    out = sLeaving ? 1.0f - Ss_Out(l / 0.3f) : 1.0f;
    Ss_Strip(t, intro, out);
    Ss_Footer(t, intro, sLeaving ? Ss_Clamp(1.0f - l / 0.2f) : 0.0f, out);
    Font_FlushAll();
    if (sMusicMs != 0 && !sLeaving) {
        f32 m = Ss_Sec(sMusicMs);

        Ss_MusicScreen(sMusicOpen ? Ss_Back(m / 0.45f) : 1.0f - Ss_InOut(m / 0.35f), t);
        Font_FlushAll();
    }
    if (sLeaving) { /* confirmed */
        f32 q = Ss_Out((l - 0.12f) / 0.35f);
        u32 c = Ss_C(255, 160, 16, Ss_A(q) * 235 / 255), edge = Ss_C(255, 242, 190, Ss_A(q));

        if (q > 0.0f) {
            Ps_Quad(sL, FY(600.0f), sR, FY(574.0f), sL, FY(694.0f), sR, FY(668.0f), c, c, c, c);
            Ss_Line(sL, FY(600.0f), sR, FY(574.0f), 6.0f, edge);
            Ss_Line(sL, FY(694.0f), sR, FY(668.0f), 6.0f, edge);
            Ss_Text(FC(800.0f), FY(634.0f), Ss_Word(W_BATTLE), 58.0f * (2.0f - q) * 1.25f, (sR - sL) * 0.92f, 1, Ss_C(255, 255, 255, Ss_A(q)),
                    Ss_C(255, 240, 200, Ss_A(q)), Ss_C(125, 30, 0, Ss_A(q)), Ss_C(125, 30, 0, Ss_A(q)), 3.0f);
        }
    }
    flash = Ss_Clamp(1.0f - Ss_Abs(t - 1.1f) / 0.13f);
    if (sLeaving) {
        f32 q = Ss_Clamp(1.0f - Ss_Abs(l - 0.06f) / 0.14f);

        flash = q > flash ? q : flash;
    }
    if (flash > 0.0f) {
        Ps_Rect(sL, 0.0f, sR, 448.0f, Ss_C(255, 248, 225, (s32)(215.0f * flash)), Ss_C(255, 248, 225, (s32)(215.0f * flash)));
    }
    if (t < 0.25f) {
        Ps_Rect(sL, 0.0f, sR, 448.0f, Ss_C(0, 0, 0, Ss_A(1.0f - t / 0.25f)), Ss_C(0, 0, 0, Ss_A(1.0f - t / 0.25f)));
    }
    Font_FlushAll();
    Port_GsMarker(GS_WHOLE_OFF);
}

/* Direct native touchscreen for BT3 Cinema Stage Select & Music Picker: tap any visible arena card, FIGHT HERE,
   CHANGE MUSIC, Back, or song row directly; drag horizontally INSIDE the stage strip or vertically INSIDE the song list. */
void PortStageSel_Touch(void) {
    extern s32 Ps_Tap(f32 *x, f32 *y);
    extern s32 Ps_Scroll(f32 *ox, f32 *oy, f32 *dx, f32 *dy);
    f32 x, y, ox, oy, dx, dy;
    s32 i;

    if (!sUp || sLeaving) {
        return;
    }
    if ((gPad[0].gamePressed | gPad[0].gameRepeat) & (PADG_UP | PADG_DOWN | PADG_LEFT | PADG_RIGHT | PADG_CROSS | PADG_TRIANGLE | PADG_SQUARE)) {
        sSsGoalSteps = 0;
        sSsGoalSongActive = 0;
    }
    if (Ps_Scroll(&ox, &oy, &dx, &dy)) {
        if (sMusicOpen) {
            if (Ss_Hit(&sHitMusicBox, ox, oy)) {
                sSsGoalSongActive = 0;
                sSsDragY += dy;
                if (sSsDragY <= -24.0f) {
                    gPad[0].gameRepeat |= PADG_DOWN;
                    sSsDragY += 24.0f;
                } else if (sSsDragY >= 24.0f) {
                    gPad[0].gameRepeat |= PADG_UP;
                    sSsDragY -= 24.0f;
                }
            } else {
                sSsDragY = 0.0f;
            }
        } else if (Ss_Hit(&sHitStrip, ox, oy)) {
            sSsGoalSteps = 0;
            sSsDragX += dx;
            if (sSsDragX <= -36.0f) {
                gPad[0].gameRepeat |= PADG_RIGHT;
                sSsDragX += 36.0f;
            } else if (sSsDragX >= 36.0f) {
                gPad[0].gameRepeat |= PADG_LEFT;
                sSsDragX -= 36.0f;
            }
        } else {
            sSsDragX = 0.0f;
        }
    }
    if (Ps_Tap(&x, &y)) {
        sSsDragX = sSsDragY = 0.0f;
        if (sMusicOpen) {
            if (Ss_Hit(&sHitMusicBack, x, y)) {
                sSsGoalSongActive = 0;
                gPad[0].gamePressed |= PADG_TRIANGLE;
                return;
            }
            if (Ss_Hit(&sHitMusicPick, x, y)) {
                sSsGoalSongActive = 0;
                gPad[0].gamePressed |= PADG_CROSS;
                return;
            }
            for (i = 0; i < sHitSongCount; i++) {
                if (Ss_Hit(&sHitSong[i], x, y)) {
                    if (sV.bgm == sHitSongIdx[i]) {
                        gPad[0].gamePressed |= PADG_CROSS;
                    } else {
                        sSsGoalSong = sHitSongIdx[i];
                        sSsGoalSongActive = 1;
                    }
                    return;
                }
            }
            return;
        }
        if (Ss_Hit(&sHitFight, x, y)) {
            sSsGoalSteps = 0;
            gPad[0].gamePressed |= PADG_CROSS;
            return;
        }
        if (Ss_Hit(&sHitBack, x, y)) {
            sSsGoalSteps = 0;
            gPad[0].gamePressed |= PADG_TRIANGLE;
            return;
        }
        if (sHitMusicBtn.x1 > sHitMusicBtn.x0 && Ss_Hit(&sHitMusicBtn, x, y)) {
            sSsGoalSteps = 0;
            gPad[0].gamePressed |= PADG_SQUARE;
            return;
        }
        /* Check from center card outward (pass 1 drew center last) */
        for (i = sHitCardCount - 1; i >= 0; i--) {
            if (Ss_Hit(&sHitCard[i], x, y)) {
                if (sHitCardStep[i] == 0) {
                    sSsGoalSteps = 0;
                    gPad[0].gamePressed |= PADG_CROSS;
                } else {
                    sSsGoalSteps = sHitCardStep[i];
                }
                return;
            }
        }
    }
    if (sMusicOpen && sSsGoalSongActive) {
        if (sV.bgm < sSsGoalSong) gPad[0].gameRepeat |= PADG_DOWN;
        else if (sV.bgm > sSsGoalSong) gPad[0].gameRepeat |= PADG_UP;
        else {
            sSsGoalSongActive = 0;
            gPad[0].gamePressed |= PADG_CROSS;
        }
    } else if (!sMusicOpen && sSsGoalSteps != 0) {
        if (sSsGoalSteps > 0) {
            gPad[0].gameRepeat |= PADG_RIGHT;
            sSsGoalSteps--;
        } else {
            gPad[0].gameRepeat |= PADG_LEFT;
            sSsGoalSteps++;
        }
    }
}
#endif

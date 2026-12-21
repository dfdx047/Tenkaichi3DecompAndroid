#include <stdio.h>
#include "common.h"
#include "menu/menu_a.h"
#include "menu/menu_e.h"
#include "sys/pad.h"
#include "menu/port_screen.h"
#include "../../port/src/gs/online_language.h"

#ifdef PORT
#include <stdio.h>
#include <stdlib.h>
#include "menu/bt4_title_event.h"
#include "plat_songs.h"
/*
 * PC only: the progress mode of the port's own screens (include/menu/port_screen.h, docs/port/menus.md). The game
 * has no mode to spare for a new screen, so the screens run in one that Progress_Main (menu_a_b.c) hands to
 * PortScreen_Main; gPortScreen says which. A screen reads what it needs itself: the windows of the game's menus come
 * from the versus mode's archive (gMenuArc5, as Duel_Main reads it).
 */

extern s32 PortTbo_Run(void); /* menu/port_tbo.c: 1 = left for "Train While Waiting" (its fight is set up) */
extern void PortTbo_TagEntry(s32 entry),PortTbo_TagOfflineMode(s32 mode);
extern void Port_TagClose(void);
extern s32 Port_TagPhase(void),Port_TagOfflineMode(void),TagBattle_TakeReturn(void);
static s32 sTagMenuOrigin;
enum { TAG_FROM_TBO=-1 };

extern s32 TeamSel_TagRun(s32 section);

s32 gPortScreen;
s32 PortTag_DedicatedMenu(void){
    return gPortScreen==PORT_SCREEN_TAG_OFFLINE||gPortScreen==PORT_SCREEN_TAG_ONLINE;
}

/* ---------------------------------------------------------------------------------------------- how a screen draws
   The kit every screen of the port's own draws with (it began as Tenkaichi Budokai Online's, menu/port_tbo.c): the
   shapes, the pictures of tbo/ui, the lines of letters, the pad's buttons and their prompts, on a page of the game's
   512 x 448 units in the middle of the window. */
#include "menu/tbo_art.h"
#include "menu/tbo_sizes.h"

extern f32 cosf(f32 x);
extern f32 sinf(f32 x);

extern u64 *Dma_BeginDirect(void);
extern void Dma_EndDirect(u64 *end);

/* A colour for the shapes and the letters' tints: 0..255 a channel. */
u32 Ps_Rgba(s32 r, s32 g, s32 b, s32 a) {
    return (u32)r | ((u32)g << 8) | ((u32)b << 16) | ((u32)a << 24);
}

/* Any four-cornered plain shape, in the screen's 512 x 448 (corners in the order of a strip: top left, top right,
   bottom left, bottom right); the radar is drawn of these. */
/* Everything the screens draw, scaled and moved as a whole (screen units: the 512 x 448): the select in two halves draws each half's screen as
   the one player's, at half the size (Ps_SetAffine(0.5, 0 or 256, 0)), and back to as it was (1, 0, 0). Only these two places put anything on the
   screen (flat shapes; pictures, which the letters are too), so the letters, the cards and the chips all follow. */
static f32 sPsAfK = 1.0f, sPsAfX, sPsAfY;

void Ps_SetAffine(f32 k, f32 ox, f32 oy) {
    sPsAfK = k;
    sPsAfX = ox;
    sPsAfY = oy;
}
/* The same for what the game's own sprite drawing is given (a texture's part, Cs_Tex in menu/port_charsel.c): it does not pass through the two places below. */
f32 Ps_AffX(f32 x) {
    return x * sPsAfK + sPsAfX;
}
f32 Ps_AffY(f32 y) {
    return y * sPsAfK + sPsAfY;
}

void Ps_ScreenQuad(f32 x0, f32 y0, f32 x1, f32 y1, f32 x2, f32 y2, f32 x3, f32 y3, u32 c0, u32 c1, u32 c2, u32 c3) {
    u64 *p = Dma_BeginDirect();

    if (sPsAfK != 1.0f || sPsAfX != 0.0f || sPsAfY != 0.0f) {
        x0 = x0 * sPsAfK + sPsAfX; y0 = y0 * sPsAfK + sPsAfY;
        x1 = x1 * sPsAfK + sPsAfX; y1 = y1 * sPsAfK + sPsAfY;
        x2 = x2 * sPsAfK + sPsAfX; y2 = y2 * sPsAfK + sPsAfY;
        x3 = x3 * sPsAfK + sPsAfX; y3 = y3 * sPsAfK + sPsAfY;
    }

    p[0] = 4 | (1ULL << 15) | (1ULL << 60);
    p[1] = 0xE;
    p += 2;
    p[0] = 0x01BF000001FF0000ULL;
    p[1] = 0x40;
    p += 2;
    p[0] = 0x44;
    p[1] = 0x42;
    p += 2;
    p[0] = 0x30000;
    p[1] = 0x47;
    p += 2;
    p[0] = 0x4C;
    p[1] = 0x00;
    p += 2;
    p[0] = 4 | (1ULL << 15) | (1ULL << 58) | (2ULL << 60);
    p[1] = 0x51;
    p += 2;
    p[0] = (u64)c0 | (0x3F800000ULL << 32);
    p[1] = (u64)((s32)(x0 * 16.0f) + 0x7000) | ((u64)((s32)(y0 * 16.0f) + 0x7200) << 16);
    p += 2;
    p[0] = (u64)c1 | (0x3F800000ULL << 32);
    p[1] = (u64)((s32)(x1 * 16.0f) + 0x7000) | ((u64)((s32)(y1 * 16.0f) + 0x7200) << 16);
    p += 2;
    p[0] = (u64)c2 | (0x3F800000ULL << 32);
    p[1] = (u64)((s32)(x2 * 16.0f) + 0x7000) | ((u64)((s32)(y2 * 16.0f) + 0x7200) << 16);
    p += 2;
    p[0] = (u64)c3 | (0x3F800000ULL << 32);
    p[1] = (u64)((s32)(x3 * 16.0f) + 0x7000) | ((u64)((s32)(y3 * 16.0f) + 0x7200) << 16);
    p += 2;
    Dma_EndDirect(p);
}

extern int Port_TrLine(const char *original, char *out, int size); /* port/src/gs/menu_translation.c */

/* (`src` in the chosen language when it is a line of the menus' translation file: the pieces a line is put together
   from, with Ps_Cat; a whole line is translated where it is drawn, port/src/gs/tbo_text.c) */
void Ps_Copy(char *dst, const char *src, s32 max) {
    static char tr[512];
    s32 i;

    if (src != dst && src != tr && Port_TrLine(src, tr, sizeof(tr))) {
        src = tr;
    }
    for (i = 0; i < max - 1 && src[i] != 0; i++) {
        dst[i] = src[i];
    }
    dst[i] = 0;
}

/* `src` after what `dst` (`max` bytes) holds. (No sprintf "%s" in this file: the game's code has 32-bit pointers,
   and one passed through sprintf's "..." can reach the C library with garbage in its upper half.) */
void Ps_Cat(char *dst, const char *src, s32 max) {
    s32 n = 0;

    while (n < max - 1 && dst[n] != 0) {
        n++;
    }
    Ps_Copy(dst + n, src, max - n);
}

s32 Ps_Len(const char *s) {
    s32 n = 0;

    while (s[n] != 0) {
        n++;
    }
    return n;
}

s32 Ps_Move(s32 *cur, s32 count) {
    Pad *pad = &gPad[0];
    s32 was = *cur;

    if (pad->gameRepeat & (PADG_DOWN | PADG_DOWN2)) {
        *cur = (*cur + 1) % count;
    } else if (pad->gameRepeat & (PADG_UP | PADG_UP2)) {
        *cur = (*cur + count - 1) % count;
    }
    if (*cur != was) {
        Snd_PlaySe(1, 0);
    }
    return *cur != was;
}

s32 Ps_Side(void) {
    Pad *pad = &gPad[0];

    if (pad->gameRepeat & (PADG_RIGHT | PADG_RIGHT2)) {
        return 1;
    }
    if (pad->gameRepeat & (PADG_LEFT | PADG_LEFT2)) {
        return -1;
    }
    return 0;
}

s32 Ps_Wrap(s32 v, s32 lo, s32 hi) {
    return v < lo ? hi : v > hi ? lo : v;
}

/* ---------------------------------------------------------------------------------------------- the pictures */
/* Everything on these screens is drawn from tbo/ui/*.png at the pictures' own resolution (include/menu/tbo_art.h:
   the renderer reads them, port/src/gs/gs_draw.c tbo_texture), on a 4:3 page in the middle of the window so that
   nothing is stretched on a wide one; the tournament grounds fill the whole window behind it. Positions below are
   in the game's 512 x 448 units of that page (a unit is 7:6 wide, hence the 0.857s). */
extern int Port_PageAspectMilli(void); /* port/src/plat_stub.c: the shape the menus are shown in (4:3 with "4:3 in menus", else the window's), width / height * 1000 */

static f32 sPsPx, sPsPy, sPsPw = 512.0f, sPsPh = 448.0f; /* the page on the screen, set once a frame */
static s32 sPsAlign;                                      /* 0 a line starts at its x, 1 is centred on it, 2 ends there */

void Ps_PageSet(void) {
    f32 aspect = (f32)Port_PageAspectMilli() / 1000.0f;
    f32 page = 4.0f / 3.0f;
    if (aspect >= page) { /* wider: the whole height, the grounds at the sides */
        sPsPh = 448.0f;
        sPsPw = 512.0f * page / aspect;
    } else {
        sPsPw = 512.0f;
        sPsPh = 448.0f * aspect / page;
    }
    sPsPx = (512.0f - sPsPw) * 0.5f;
    sPsPy = (448.0f - sPsPh) * 0.5f;
}

/* A page coming in (Tb_PageIn): what it draws is moved this far right (from the left, as the hub's bars come). */
static f32 sPsShift;

void Ps_SetShift(f32 x) {
    sPsShift = x;
}

f32 Ps_X(f32 x) {
    return sPsPx + (x + sPsShift) * sPsPw / 512.0f;
}


/* Where the window's left edge is, in the page's units (0 on a 4:3 window, less on a wider one). */
f32 Ps_Left(void) {
    return -sPsPx * 512.0f / sPsPw;
}

static f32 sPsShiftY;
void Ps_SetShiftY(f32 y) { /* what is drawn on the page is moved this far down (a layout set in a window lower down) */
    sPsShiftY = y;
}

f32 Ps_Y(f32 y) {
    return sPsPy + (y + sPsShiftY) * sPsPh / 448.0f;
}

/* 0..1 of the picture as a UV coordinate: 1024 texels in 1/16ths, held to the register's 14 bits */
u32 Ps_Uv(f32 t) {
    s32 v = (s32)(t * 1024.0f * 16.0f);

    return v < 0 ? 0 : v > 0x3FFF ? 0x3FFF : (u32)v;
}

/* A picture's part (u, v in 0..1) over a box of the SCREEN, tinted (0x80 per channel = as it is). */
static void Ps_SpriteScreenFiltered(s32 id, f32 x0, f32 y0, f32 x1, f32 y1, f32 u0, f32 v0, f32 u1, f32 v1, u32 tint, s32 alpha,s32 mips) {
    u64 *p;

    if (alpha <= 0 || x1 <= x0 || y1 <= y0) {
        return;
    }
    if (alpha > 0x80) {
        alpha = 0x80;
    }
    if (sPsAfK != 1.0f || sPsAfX != 0.0f || sPsAfY != 0.0f) {
        x0 = x0 * sPsAfK + sPsAfX; y0 = y0 * sPsAfK + sPsAfY;
        x1 = x1 * sPsAfK + sPsAfX; y1 = y1 * sPsAfK + sPsAfY;
    }
    p = Dma_BeginDirect();
    p[0] = 4 | (1ULL << 15) | (1ULL << 60); /* A+D x 4 */
    p[1] = 0xE;
    p += 2;
    p[0] = 0x44;
    p[1] = 0x42; /* ALPHA_1: blended by the source's alpha */
    p += 2;
    p[0] = mips?0x60:0x61; /* fixed base LOD for an extremely compressed bar centre */
    p[1] = 0x14; /* TEX1_1: bilinear */
    p += 2;
    p[0] = 0x30000;
    p[1] = 0x47; /* TEST_1: no alpha test, depth always passes */
    p += 2;
    p[0] = 5;
    p[1] = 0x08; /* CLAMP_1: clamped both ways */
    p += 2;
    p[0] = 1 | (1ULL << 15) | (1ULL << 58) | (8ULL << 60);
    p[1] = 0x535306E1; /* RGBAQ, (A+D: nothing), TEX0_1, PRIM, UV, XYZ2, UV, XYZ2 */
    p += 2;
    p[0] = (u64)(tint & 0xFFFFFF) | ((u64)alpha << 24);
    p[1] = 0;
    p += 2;
    /* TEX0: base 1, width 1, format TBO_PSM, 1024 x 1024, the texture's alpha, modulated, the picture's number where
       the palette address goes */
    p[0] = 1ULL | (1ULL << 14) | ((u64)TBO_PSM << 20) | (10ULL << 26) | (10ULL << 30) | (1ULL << 34) | ((u64)(id & 0x3FFF) << 37);
    p[1] = 0x156; /* PRIM: sprite, textured, blended, UV */
    p += 2;
    p[0] = (u64)Ps_Uv(u0) | ((u64)Ps_Uv(v0) << 16);
    p[1] = (u64)((s32)(x0 * 16.0f) + 0x7000) | ((u64)((s32)(y0 * 16.0f) + 0x7200) << 16);
    p += 2;
    p[0] = (u64)Ps_Uv(u1) | ((u64)Ps_Uv(v1) << 16);
    p[1] = (u64)((s32)(x1 * 16.0f) + 0x7000) | ((u64)((s32)(y1 * 16.0f) + 0x7200) << 16);
    p += 2;
    Dma_EndDirect(p);
}
void Ps_SpriteScreen(s32 id, f32 x0, f32 y0, f32 x1, f32 y1, f32 u0, f32 v0, f32 u1, f32 v1, u32 tint, s32 alpha){
    Ps_SpriteScreenFiltered(id,x0,y0,x1,y1,u0,v0,u1,v1,tint,alpha,1);
}

/* The same over a box of the page. */
void Ps_Sprite(s32 id, f32 x0, f32 y0, f32 x1, f32 y1, f32 u0, f32 v0, f32 u1, f32 v1, u32 tint, s32 alpha) {
    Ps_SpriteScreen(id, Ps_X(x0), Ps_Y(y0), Ps_X(x1), Ps_Y(y1), u0, v0, u1, v1, tint, alpha);
}


f32 Ps_PicW(s32 id) {
    return (f32)sTboSize[id][0];
}

f32 Ps_PicH(s32 id) {
    return (f32)sTboSize[id][1];
}


/* A picture standing on `feet`, centred on cx, `height` units tall (its own shape kept). */
void Ps_Stand(s32 id, f32 cx, f32 feet, f32 height, s32 alpha) {
    f32 w = height * Ps_PicW(id) / Ps_PicH(id) * 0.857f;

    Ps_Sprite(id, cx - w * 0.5f, feet - height, cx + w * 0.5f, feet, 0.0f, 0.0f, 1.0f, 1.0f, PS_PLAIN, alpha);
}

/* A picture centred on (cx, cy), `height` units tall. */
void Ps_Icon(s32 id, f32 cx, f32 cy, f32 height, s32 alpha) {
    Ps_Stand(id, cx, cy + height * 0.5f, height, alpha);
}


/* A piece of the kit as a bar: its round ends keep their shape, its middle stretches. */
void Ps_Pill(s32 id, f32 x0, f32 y0, f32 x1, f32 y1, s32 alpha) {
    f32 w = Ps_PicW(id);
    f32 h = Ps_PicH(id);
    f32 c = (f32)sTboSize[id][2];
    f32 cap = c * (y1 - y0) / h * 0.857f;
    f32 cu = c / w;

    if ((id==TBO_KIT_BAR || id==TBO_KIT_SEL) && x1-x0<(y1-y0)*2.5f) {
        Ps_Sprite(id==TBO_KIT_BAR?TBO_KIT_BAR_COMPACT:TBO_KIT_SEL_COMPACT,
            x0,y0,x1,y1,0,0,1,1,PS_PLAIN,alpha);
        return;
    }
    if (cap * 2.0f > x1 - x0) {
        cap = (x1 - x0) * 0.5f;
    }
    Ps_Sprite(id, x0, y0, x0 + cap, y1, 0.0f, 0.0f, cu, 1.0f, PS_PLAIN, alpha);
    /* The centre samples almost the full 1,280-pixel bar. On short keys its
     * horizontal minification selected a mip that erased the top/bottom rim,
     * leaving an opaque vertical stripe. Keep its vertical detail at base LOD. */
    Ps_SpriteScreenFiltered(id,Ps_X(x0+cap),Ps_Y(y0),Ps_X(x1-cap),Ps_Y(y1),cu,0,1-cu,1,PS_PLAIN,alpha,
        x1-x0-2*cap>=(y1-y0)*4);
    Ps_Sprite(id, x1 - cap, y0, x1, y1, 1.0f - cu, 0.0f, 1.0f, 1.0f, PS_PLAIN, alpha);
}

/* A piece of the kit as a box: its corners keep their shape, its sides and middle stretch. (kit_window's inside is
   made one teal when it is read: port/src/gs/gs_draw.c, tbo_texture.) */

void Ps_Panel(s32 id, f32 x0, f32 y0, f32 x1, f32 y1, s32 alpha) {
    f32 w = Ps_PicW(id);
    f32 h = Ps_PicH(id);
    f32 c = (f32)sTboSize[id][2];
    f32 cy = c * 0.22f;
    f32 cx;
    f32 us[4];
    f32 vs[4];
    f32 xs[4];
    f32 ys[4];
    s32 i;
    s32 j;

    if (cy > (y1 - y0) * 0.34f) {
        cy = (y1 - y0) * 0.34f;
    }
    cx = cy * 0.857f;
    us[0] = 0.0f;
    us[1] = c / w;
    us[2] = 1.0f - c / w;
    us[3] = 1.0f;
    vs[0] = 0.0f;
    vs[1] = c / h;
    vs[2] = 1.0f - c / h;
    vs[3] = 1.0f;
    xs[0] = x0;
    xs[1] = x0 + cx;
    xs[2] = x1 - cx;
    xs[3] = x1;
    ys[0] = y0;
    ys[1] = y0 + cy;
    ys[2] = y1 - cy;
    ys[3] = y1;
    for (j = 0; j < 3; j++) {
        for (i = 0; i < 3; i++) {
            Ps_Sprite(id, xs[i], ys[j], xs[i + 1], ys[j + 1], us[i], vs[j], us[i + 1], vs[j + 1], PS_PLAIN, alpha);
        }
    }
}

/* The shapes of the radar, on the page. */
void Ps_Quad(f32 x0, f32 y0, f32 x1, f32 y1, f32 x2, f32 y2, f32 x3, f32 y3, u32 c0, u32 c1, u32 c2, u32 c3) {
    Ps_ScreenQuad(Ps_X(x0), Ps_Y(y0), Ps_X(x1), Ps_Y(y1), Ps_X(x2), Ps_Y(y2), Ps_X(x3), Ps_Y(y3), c0, c1, c2, c3);
}

void Ps_Rect(f32 x0, f32 y0, f32 x1, f32 y1, u32 top, u32 bottom) {
    Ps_Quad(x0, y0, x1, y0, x0, y1, x1, y1, top, top, bottom, bottom);
}

/* ---- the letters: lines written with the TrueType fonts of the font list (port/src/gs/tbo_text.c): the headings
   and buttons in the Menu font, the hosts' talk in the Dialogue / UI font (F1 > UI; on "Original" the first font of
   fonts.tsv for each) ---- */
extern int PortTbo_TextId(const char *text, int kind);      /* a line's number for Ps_Sprite, -1: not written */
extern int PortTbo_TextInfo(int id, int what);              /* its measures, in thousandths of its capitals */
extern int PortTbo_TextMeasure(const char *text, int kind); /* how far the pen goes, without keeping it */

void Ps_Align(s32 align) {
    sPsAlign = align;
}


/* Across, a letter's share of the page: the page is stretched to the picture's width, so with the menu layout
   "Widescreen" in a wider picture the letters are narrowed by as much, and keep their shape (plat_stub.c) */
extern float Port_MenuTextNarrow(void);

/* Ps_SetDisplayFont(1): the letters drawn from here on (Ps_Text*, Ps_Heading) in the online screens' display font
   (gs/tbo_text.c kind 3: comic capitals), 0 in the Menu font */
static s32 sPsTextKind;
void Ps_SetDisplayFont(s32 on) {
    sPsTextKind = on ? 3 : 0;
}
/* the letters from here on in a font of gs/tbo_text.c: 0 the Menu font, 3 the display font, 4 the screens' texts */
void Ps_SetTextKind(s32 kind) {
    sPsTextKind = kind;
}
s32 Ps_TextKind(void) {
    return sPsTextKind;
}
/* Ps_SetTextExact(1): the letters exactly as large as asked (none of the menus' enlargements: the redesigned
   screens size their own from their mock-ups) */
static s32 sPsTextExact;
void Ps_SetTextExact(s32 on) {
    sPsTextExact = on;
}

f32 Ps_TextWidth(char *str, f32 scale) {
    return (f32)PortTbo_TextMeasure(str, sPsTextKind) / 1000.0f * PS_CELL_UNITS * scale * PS_CAP_OF_CELL * PS_UNIT_X * Port_MenuTextNarrow();
}

/* Where a line of `scale` starts (its y) for its capitals to be centred on `middle`. */
f32 Ps_TextTop(f32 middle, f32 scale) {
    f32 cell = PS_CELL_UNITS * scale;

    return middle - cell * (PS_BASE_OF_CELL - PS_CAP_OF_CELL * 0.5f);
}

/* Colour of Ps_Rgba (0..255 per channel) as a tint of the white letters (0x80 = as they are). */
u32 Ps_Tint(u32 c) {
    return ((c & 0xFF) >> 1) | ((((c >> 8) & 0xFF) >> 1) << 8) | ((((c >> 16) & 0xFF) >> 1) << 16);
}

u32 Ps_Mix(u32 a, u32 b, f32 t) {
    s32 k;
    u32 out = 0;

    for (k = 0; k < 24; k += 8) {
        f32 ca = (f32)((a >> k) & 0xFF);
        f32 cb = (f32)((b >> k) & 0xFF);

        out |= (u32)(ca + (cb - ca) * t) << k;
    }
    return out;
}

/* A line's picture (the line filled above, outlined below) over the page: the pen starting at x, the baseline at
   `base`, capitals `cap` units high, squeezed across by `fit`. bands 0: the outline in `line`; else the fill from
   `top` to `bottom` in that many bands. */
void Ps_Line(s32 id, f32 x, f32 base, f32 cap, f32 fit, u32 top, u32 bottom, u32 line, s32 bands, s32 alpha) {
    f32 ky = cap / 1000.0f;
    f32 kx = ky * fit * PS_UNIT_X * Port_MenuTextNarrow();
    f32 x0 = x - (f32)PortTbo_TextInfo(id, 4) * kx;
    f32 x1 = x0 + (f32)PortTbo_TextInfo(id, 1) * kx;
    f32 y0 = base - (f32)PortTbo_TextInfo(id, 3) * ky;
    f32 h = (f32)PortTbo_TextInfo(id, 2) * ky;
    s32 band;

    if (bands == 0) {
        Ps_Sprite(id, x0, y0, x1, y0 + h, 0.0f, 0.5f, 1.0f, 1.0f, Ps_Tint(line), alpha);
        return;
    }
    for (band = 0; band < bands; band++) {
        f32 t0 = (f32)band / (f32)bands;
        f32 t1 = (f32)(band + 1) / (f32)bands;

        Ps_Sprite(id, x0, y0 + h * t0, x1, y0 + h * t1, 0.0f, t0 * 0.5f, 1.0f, t1 * 0.5f,
                  Ps_Tint(Ps_Mix(top, bottom, ((f32)band + 0.5f) / (f32)bands)), alpha);
    }
}

/* Ps_SetTextBoost: the letters drawn from here on this much larger (1: as asked), each line about the same middle
   (the online pages, menu/port_tbo.c: their letters larger than the sizes they were laid out with) */
static f32 sPsTextBoost = 1.0f;
void Ps_SetTextBoost(f32 boost) {
    sPsTextBoost = boost;
}

/* A line of letters with independent horizontal and vertical size, and an optional outer border. */
void Ps_TextExOuterXY(f32 x, f32 y, char *str, f32 scaleX, f32 scaleY, f32 width,
                      u32 top, u32 bottom, u32 line, u32 outer, f32 outerWidth) {
    extern int Port_MenusWide(void),gPortMenuMode;
    extern int Port_UpdateMenuScreen(void);
    /* Every online submenu uses this path, not just the hub's six buttons.
       Preserve the centre of each row while enlarging small labels. */
    if (sPsTextBoost != 1.0f && !sPsTextExact) { /* (the capitals' middle, 0.499 of a line down, stays where it was) */
        y -= PS_CELL_UNITS * scaleY * (sPsTextBoost - 1.0f) * (PS_BASE_OF_CELL - PS_CAP_OF_CELL * 0.5f);
        scaleX *= sPsTextBoost;
        scaleY *= sPsTextBoost;
    }
    if(!sPsTextExact&&gPortMenuMode&&Port_UpdateMenuScreen()==52&&scaleY<.85f){
        y-=PS_CELL_UNITS*scaleY*.10f;scaleX*=1.20f;scaleY*=1.20f;
    }
    if(!sPsTextExact&&gPortMenuMode&&Port_MenusWide()&&Port_PageAspectMilli()>=2000){
        y-=PS_CELL_UNITS*scaleY*.08f;scaleX*=1.20f;scaleY*=1.20f;
    }
    f32 cell = PS_CELL_UNITS * scaleY;
    f32 cap = cell * PS_CAP_OF_CELL;
    f32 fit = 1.0f;
    f32 lineFit;
    f32 w;
    s32 alpha = (s32)((top >> 24) & 0xFF);
    s32 id;

    if (str[0] == 0 || (id = PortTbo_TextId(str, sPsTextKind)) < 0) {
        return;
    }
    w = (f32)PortTbo_TextInfo(id, 0) / 1000.0f * PS_CELL_UNITS * scaleX * PS_CAP_OF_CELL * PS_UNIT_X * Port_MenuTextNarrow();
    if (width > 0.0f && w > width) {
        fit = width / w;
        if (fit < 0.6f) {
            fit = 0.6f;
        }
        w *= fit;
    }
    if (sPsAlign == 1) {
        x -= w * 0.5f;
    } else if (sPsAlign == 2) {
        x -= w;
    }
    lineFit = scaleX == scaleY ? fit : fit * scaleX / scaleY;
    if (outerWidth > 0.0f) {
        static const f32 offset[8][2] = {
            {-1.0f, 0.0f}, {1.0f, 0.0f}, {0.0f, -1.0f}, {0.0f, 1.0f},
            {-0.707f, -0.707f}, {0.707f, -0.707f}, {-0.707f, 0.707f}, {0.707f, 0.707f}
        };
        s32 i;
        for (i = 0; i < 8; i++) {
            Ps_Line(id, x + offset[i][0] * outerWidth,
                    y + cell * PS_BASE_OF_CELL + offset[i][1] * outerWidth,
                    cap, lineFit, top, bottom, outer, 0, alpha);
        }
    }
    if ((line >> 24) != 0) { /* (an outline of no alpha: none) */
        Ps_Line(id, x, y + cell * PS_BASE_OF_CELL, cap, lineFit, top, bottom, line, 0, alpha); /* the outline under the fill */
    }
    Ps_Line(id, x, y + cell * PS_BASE_OF_CELL, cap, lineFit, top, bottom, line, 3, alpha);
}

/* A line of letters with an optional second border outside its dark outline. */
void Ps_TextExOuter(f32 x, f32 y, char *str, f32 scale, f32 width, u32 top, u32 bottom,
                    u32 line, u32 outer, f32 outerWidth) {
    Ps_TextExOuterXY(x, y, str, scale, scale, width, top, bottom, line, outer, outerWidth);
}

/* A line of letters: filled from `top` to `bottom` (a gradient), outlined in `line`; squeezed to `width` if it is
   wider (0: no limit). The alpha is the top colour's. */
void Ps_TextEx(f32 x, f32 y, char *str, f32 scale, f32 width, u32 top, u32 bottom, u32 line) {
    Ps_TextExOuter(x, y, str, scale, width, top, bottom, line, 0, 0.0f);
}

/* A heading in the main menu's heading style (gold to red, a brown bevelled outline, a light rim: one picture in
   its own colours), its capitals as Ps_TextEx's of that scale; squeezed to `width` if it is wider (0: no limit). */
void Ps_Heading(f32 x, f32 y, char *str, f32 scale, f32 width, s32 alpha) {
    if (sPsTextKind == 3) { /* (the display font: gold to orange in a dark red edge and a night-blue rim, as the titles) */
        Ps_TextExOuter(x, y, str, scale, width, Ps_Rgba(0xFF, 0xF8, 0xC8, alpha), Ps_Rgba(0xFF, 0x98, 0x18, alpha), Ps_Rgba(0x6A, 0x18, 0x00, alpha),
                       Ps_Rgba(0x10, 0x04, 0x28, alpha), 1.0f);
        return;
    }
    f32 cell = PS_CELL_UNITS * scale;
    f32 cap = cell * PS_CAP_OF_CELL;
    f32 ky = cap / 1000.0f;
    f32 kx;
    f32 fit = 1.0f;
    f32 w;
    f32 x0;
    f32 y0;
    s32 id;

    if (str[0] == 0 || (id = PortTbo_TextId(str, 2)) < 0) {
        return;
    }
    w = (f32)PortTbo_TextInfo(id, 0) / 1000.0f * cap * PS_UNIT_X * Port_MenuTextNarrow();
    if (width > 0.0f && w > width) {
        fit = width / w;
        if (fit < 0.6f) {
            fit = 0.6f;
        }
        w *= fit;
    }
    if (sPsAlign == 1) {
        x -= w * 0.5f;
    } else if (sPsAlign == 2) {
        x -= w;
    }
    kx = ky * fit * PS_UNIT_X * Port_MenuTextNarrow();
    x0 = x - (f32)PortTbo_TextInfo(id, 4) * kx;
    y0 = y + cell * PS_BASE_OF_CELL - (f32)PortTbo_TextInfo(id, 3) * ky;
    Ps_Sprite(id, x0, y0, x0 + (f32)PortTbo_TextInfo(id, 1) * kx, y0 + (f32)PortTbo_TextInfo(id, 2) * ky, 0.0f, 0.0f, 1.0f, 1.0f,
              Ps_Tint(0xFFFFFF), alpha);
}

/* ---- the talk box's letters: capitals 11.5 units high, the baseline 18.25 down (about the size of the main
   menu's own), white with a thin dark edge ---- */

f32 Ps_MsgWidth(char *str, f32 scale) {
    return (f32)PortTbo_TextMeasure(str, 1) / 1000.0f * PS_MSG_CAP * scale * PS_UNIT_X * Port_MenuTextNarrow();
}

extern int PortTbo_TextIdLiteral(const char *,int),PortTbo_TextMeasureLiteral(const char *,int);
f32 Ps_MsgWidthLiteral(char *str,f32 scale){
    return (f32)PortTbo_TextMeasureLiteral(str,1)/1000.0f*PS_MSG_CAP*scale*PS_UNIT_X*Port_MenuTextNarrow();
}
static void Ps_MsgDraw(f32 x, f32 y, char *str, f32 scale, s32 alpha,s32 literal) {
    s32 id;

    if (str[0] == 0 || (id = literal?PortTbo_TextIdLiteral(str,1):PortTbo_TextId(str, 1)) < 0) {
        return;
    }
    Ps_Line(id, x, y + PS_MSG_BASE * scale, PS_MSG_CAP * scale, 1.0f, 0, 0, Ps_Rgba(16, 20, 40, 255), 0, alpha);
    Ps_Line(id, x, y + PS_MSG_BASE * scale, PS_MSG_CAP * scale, 1.0f, Ps_Rgba(255, 255, 255, 255),
            Ps_Rgba(255, 255, 255, 255), 0, 1, alpha);
}
void Ps_Msg(f32 x,f32 y,char *str,f32 scale,s32 alpha){Ps_MsgDraw(x,y,str,scale,alpha,0);}
void Ps_MsgLiteral(f32 x,f32 y,char *str,f32 scale,s32 alpha){Ps_MsgDraw(x,y,str,scale,alpha,1);}

/* ---- the pad's buttons ---- */
/* kind: 0 cross, 1 square, 2 triangle, 3 left / right, 4 circle, 7 START */
s32 Ps_ButtonPic(s32 kind) {
#ifdef PORT
    extern int PortInput_XboxGlyphs(int player);
    if (PortInput_XboxGlyphs(0)) {
        switch (kind) {
        case 0: return TBO_BTN_XBOX_A;
        case 1: return TBO_BTN_XBOX_X;
        case 2: return TBO_BTN_XBOX_Y;
        case 4: return TBO_BTN_XBOX_B;
        case 7: return TBO_BTN_XBOX_MENU;
        }
    }
#endif
    switch (kind) {
    case 1:
        return TBO_BTN_SQUARE;
    case 2:
        return TBO_BTN_TRIANGLE;
    case 3:
        return TBO_BTN_LEFTRIGHT;
    case 4:
        return TBO_BTN_CIRCLE;
    case 7:
        return TBO_BTN_START;
    }
    return TBO_BTN_CROSS;
}

f32 Ps_ButtonW(s32 kind, f32 size) {
    if (kind == 8) return size * 1.75f;
    s32 id = Ps_ButtonPic(kind);

    return size * Ps_PicW(id) / Ps_PicH(id) * 0.857f;
}

void Ps_Button(s32 kind, f32 cx, f32 cy, f32 size) {
    if (kind == 8) {
        const f32 scale = size / 19.0f;
        Ps_Msg(cx - size * 0.82f, cy - 6.0f * scale, "Select", 0.66f * scale, 0x80);
        return;
    }
    Ps_Icon(Ps_ButtonPic(kind), cx, cy, size, 0x80);
}

/* The buttons the screen that is up answers to, at the foot of the hosts' box (bottom right, as in the mockups). */
#define PS_PROMPTS 6
static s32 sPsPromptKind[PS_PROMPTS];
static char *sPsPromptLabel[PS_PROMPTS];
static s32 sPsPromptCount;

void Ps_PromptsClear(void) {
    sPsPromptCount = 0;
}

void Ps_Prompt(s32 kind, char *label) {
    if (sPsPromptCount < PS_PROMPTS) {
        sPsPromptKind[sPsPromptCount] = kind;
        sPsPromptLabel[sPsPromptCount++] = label;
    }
}

static f32 Ps_PromptX(s32 first, f32 right, f32 scale) {
    for (s32 i = sPsPromptCount - 1; i >= first; i--) {
        right -= (Ps_MsgWidth(sPsPromptLabel[i], 1.0f) +
                  Ps_ButtonW(sPsPromptKind[i], 19.0f) + 16.0f) * scale;
    }
    return right;
}

/* the prompts of this frame, for a screen that lays them out itself */
s32 Ps_PromptCount(void) {
    return sPsPromptCount;
}
s32 Ps_PromptKind(s32 k) {
    return sPsPromptKind[k];
}
char *Ps_PromptLabel(s32 k) {
    return sPsPromptLabel[k];
}

/* where each prompt was drawn last, for a finger (Ps_PromptTap) */
static f32 sPsTapX0[PS_PROMPTS], sPsTapX1[PS_PROMPTS];
static s32 sPsTapKind[PS_PROMPTS];
static s32 sPsTapCount;

void Ps_PromptsDrawAt(f32 right) {
    /* (as the PC: narrowed to fit when the prompts are wider than the screen) */
    const f32 width = right - Ps_PromptX(0, right, 1.0f);
    const f32 available = right - 12.0f;
    const f32 scale = width > available && available > 0.0f ? available / width : 1.0f;
    s32 k;

    for (k = 0; k < sPsPromptCount; k++) {
        f32 bw = Ps_ButtonW(sPsPromptKind[k], 19.0f * scale);
        f32 x = Ps_PromptX(k, right, scale);

        sPsTapKind[k] = sPsPromptKind[k];
        sPsTapX0[k] = x - 6.0f * scale;
        sPsTapX1[k] = x + bw + (5.0f + 8.0f) * scale + Ps_MsgWidth(sPsPromptLabel[k], 1.0f) * scale;
        sPsTapCount = k + 1;
        Ps_Button(sPsPromptKind[k], x + bw * 0.5f, 425.0f, 19.0f * scale);
        Ps_Msg(x + bw + 5.0f * scale, 425.0f - (PS_MSG_BASE - PS_MSG_CAP * 0.5f) * scale, sPsPromptLabel[k], scale, 0x80); /* its capitals beside the button's middle */
    }
}

void Ps_PromptsDraw(void) {
    Ps_PromptsDrawAt(470.0f);
}

void Ps_Text(f32 x, f32 y, char *s, f32 scale, f32 width, s32 style) {
    switch (style) {
    case 1: /* gold: under the cursor */
        Ps_TextEx(x, y, s, scale, width, Ps_Rgba(0xFF, 0xEC, 0xB8, 0x80), Ps_Rgba(0xFF, 0x94, 0x30, 0x80), Ps_Rgba(0x5C, 0x24, 0x08, 0x80));
        break;
    case 2: /* a heading: as the lines (gold is the cursor's alone, as in the game's menus) */
        Ps_TextEx(x, y, s, scale, width, Ps_Rgba(0xFF, 0xFF, 0xFF, 0x80), Ps_Rgba(0xE4, 0xD8, 0xFF, 0x80), Ps_Rgba(0x40, 0x14, 0x64, 0x80));
        break;
    case 3: /* cyan: a value */
        Ps_TextEx(x, y, s, scale, width, Ps_Rgba(0xD0, 0xFC, 0xFF, 0x80), Ps_Rgba(0x70, 0xE0, 0xFF, 0x80), Ps_Rgba(0x08, 0x28, 0x50, 0x80));
        break;
    case 4: /* grey: not open yet */
        Ps_TextEx(x, y, s, scale, width, Ps_Rgba(0xC8, 0xC8, 0xD4, 0x80), Ps_Rgba(0x98, 0x98, 0xAC, 0x80), Ps_Rgba(0x30, 0x30, 0x44, 0x80));
        break;
    case 5: /* green: online */
        Ps_TextEx(x, y, s, scale, width, Ps_Rgba(0xD8, 0xFF, 0xC0, 0x80), Ps_Rgba(0x60, 0xE8, 0x50, 0x80), Ps_Rgba(0x08, 0x40, 0x10, 0x80));
        break;
    default:
        Ps_TextEx(x, y, s, scale, width, Ps_Rgba(0xFF, 0xFF, 0xFF, 0x80), Ps_Rgba(0xE4, 0xD8, 0xFF, 0x80), Ps_Rgba(0x40, 0x14, 0x64, 0x80));
        break;
    }
}

/* A filled circle, as a fan of quads. */
void Ps_Disc(f32 cx, f32 cy, f32 r, u32 mid, u32 edge) {
    s32 k;
    f32 rx = r * 0.857f; /* (a round thing is this much narrower in the screen's pixels) */

    for (k = 0; k < 32; k++) {
        f32 a0 = (f32)k * 6.2831853f / 32.0f;
        f32 a1 = (f32)(k + 1) * 6.2831853f / 32.0f;

        Ps_Quad(cx, cy, cx, cy, cx + cosf(a0) * rx, cy + sinf(a0) * r, cx + cosf(a1) * rx, cy + sinf(a1) * r, mid, mid, edge, edge);
    }
}



/* Both entry points use the same Tag Team menu and return to their caller. */
static void Ps_OnlineMusic(void) {
    extern void Port_SettingText(const char *, const char *, char *, int);
    extern void Port_AdxOnlineMusicLoop(int);
    char selected[96];
    Port_SettingText("online_menu_music","default",selected,sizeof(selected));
    s32 id = PortSongs_OnlineSelection(selected);
    if (!strcmp(selected,"fukkatsu")) {
        char path[512];
        if (Port_TitleEventPath(BT4_TITLE_OST,0,path,sizeof(path))) id = BT4_TITLE_OST;
    }
    if (getenv("BT3_BGM_DEBUG")) fprintf(stderr,"Online menu soundtrack: %d\n",id);
    Port_AdxOnlineMusicLoop(1);
    Bgm_Play(id);
    Port_AdxOnlineMusicLoop(0);
}

static s32 PortTag_Run(s32 section,s32 origin,s32 reselect){
    s32 result;
    sTagMenuOrigin=origin;
    if(reselect&&Port_TagPhase()==2&&TeamSel_TagRun(2))goto fight;
    do{
        if(Port_TagOfflineMode())Port_TagClose();
        PortTbo_TagEntry(section);
        if (origin == TAG_FROM_TBO) Ps_OnlineMusic();
        else Bgm_Play(0x816+2);
        result=PortTbo_Run();
        if(result==2){
            if(TeamSel_TagRun(2))goto fight;
            s32 mode=Port_TagOfflineMode();
            section=mode==3?3:mode?1:2;
        }
    }while(result==2);
    PortTbo_TagEntry(0);
    Adx_StopAll();
    return 0;
fight:
    PortTbo_TagEntry(0);
    Adx_StopAll();
    gProgress->mode=MPROG_MODE_PORT_SCREEN;
    gPortScreen=Port_TagOfflineMode()?PORT_SCREEN_TAG_OFFLINE:PORT_SCREEN_TAG_ONLINE;
    return 3;
}

s32 PortTagOffline_Run(s32 mode,s32 origin,s32 reselect){
    if(getenv("BT4_RENDER_TEST")&&getenv("BT4_TAG_OFFLINE_TEST")&&atoi(getenv("BT4_TAG_OFFLINE_TEST"))==4)mode=4;
    PortTbo_TagOfflineMode(mode);
    return PortTag_Run(mode==3?3:1,origin,reselect);
}

s32 PortScreen_Main(void) {
    s32 screen = gPortScreen;
    s32 result = 0;

    gPortScreen = PORT_SCREEN_NONE;
    if (gMenuArc5 == NULL) {
        gMenuArc5 = File_LoadSync(gProgress->baseFile, NULL, 0);
    }
    switch (screen) {
    case PORT_SCREEN_TAG_ONLINE:
    case PORT_SCREEN_TAG_OFFLINE:{
        s32 back=TagBattle_TakeReturn();
        s32 section=screen==PORT_SCREEN_TAG_ONLINE?2:Port_TagOfflineMode()==3?3:1;
        if(back==2&&screen==PORT_SCREEN_TAG_ONLINE)Port_TagClose();
        if(getenv("BT4_RENDER_TEST")&&getenv("BT4_TAG_OFFLINE_TEST"))
            fprintf(stderr,"tag offline: back=%d origin=%d\n",back,sTagMenuOrigin);
        if(PortTag_Run(section,sTagMenuOrigin,back==1))return 3;
        if(sTagMenuOrigin==TAG_FROM_TBO){
            gProgress->mode=MPROG_MODE_PORT_SCREEN;
            gPortScreen=PORT_SCREEN_TBO;
        }else gProgress->mode=sTagMenuOrigin==MPROG_MODE_PORT_SCREEN?4:sTagMenuOrigin;
        return 0;}
    case PORT_SCREEN_TAG:
        if(PortTag_Run(1,MPROG_MODE_PORT_SCREEN,0))return 3;
        gProgress->mode=4;
        break;
    case PORT_SCREEN_TBO:
        PortTbo_TagEntry(0);
        {extern s32 Port_TagNetwork(void),Port_TagPhase(void),Port_TagResultChoice(void),TagBattle_ConfigureLocal(void);
        /* Back from an online Tag Team fight whose room already chose what comes next (0 the rematch: the room
           loading, 3; 1 the select: 2): that phase can reach this copy some frames after its fight ended, a slow
           phone's or a guest's. It was not there yet: none of the ways below matched and the player fell to the
           room's page (the old online screen, 1.1.0: "sometimes"). Waited for here, polling the room, 3 s at most. */
        {extern void Port_TagPoll(void),Gfx_BeginFrame(void),Gfx_EndFrame(s32);
            s32 n,choice=Port_TagResultChoice();
            for(n=0;n<180&&Port_TagNetwork()&&(choice==0||choice==1)&&Port_TagPhase()!=(choice==0?3:2);n++){
                Gfx_BeginFrame();Snd_Update();Port_TagPoll();Gfx_EndFrame(1);Dma_Flush();
                choice=Port_TagResultChoice();
            }
            if(n>0)fprintf(stderr,"bt4: tag team: back from the fight, waited %d frames for the room (phase %d, choice %d)\n",(int)n,(int)Port_TagPhase(),(int)choice);
        }
        if(Port_TagNetwork()&&Port_TagPhase()==3&&Port_TagResultChoice()==0&&TagBattle_ConfigureLocal()){
            gProgress->mode=80;gPortScreen=PORT_SCREEN_TBO;return 3;
        }}
        {extern s32 TagBattle_TakeReturn(void);
        extern void Port_TagClose(void);
        s32 back=TagBattle_TakeReturn();
        /* Returning nonzero here starts a battle. Leave the menu dispatcher
           running and open the online hub after a room exit instead. */
        if(back==2)Port_TagClose();
        if(back==1 || (Port_TagPhase()==2 && Port_TagResultChoice()==1)) {
            if(TeamSel_TagRun(2)){result=3;gProgress->mode=80;gPortScreen=PORT_SCREEN_TBO;break;}
            Adx_StopAll(); /* (back from the select: its music stops before the Online menu's starts) */
        }}
        /* the Online menu's music from its start: SUPER SURVIVOR, the last song of the music list before "random" (list
           id 0xD5: file 0x816 + 0xD5, read from the select's own list, BT3_BGM_DEBUG). Was 0x816 + 2. */
        Bgm_Play(0x816 + 0xD5);
        do {
            result = PortTbo_Run();
            if(result==PORT_TBO_OPEN_TAG){
                Adx_StopAll();
                if(PortTag_Run(2,TAG_FROM_TBO,0))return 3;
                Ps_OnlineMusic();
                continue;
            }
            if (result == 2 && TeamSel_TagRun(2)) { result=3; break; }
            if (result == 2) { /* back from the Tag Team's select to the Online menu: the select's music off, the menu's again */
                Adx_StopAll();
                Bgm_Play(0x816 + 0xD5);
            }
        } while (result == 2 || result == PORT_TBO_OPEN_TAG);
        Adx_StopAll();
        if(result==3||result==PORT_TBO_DIOS_REPLAY){gProgress->mode=80;gPortScreen=PORT_SCREEN_TBO;result=3;}
        else if(result==PORT_TBO_NATIVE_TRAINING){gProgress->mode=44;result=0;}
        else gProgress->mode = result ? 45 : 4; /* training, or back to the main menu */
        break;
    default:
        gProgress->mode = 4;
        break;
    }
    return result;
}
#endif

#ifdef PORT
void Ps_TextRaw(f32 x,f32 y,char *s,f32 scale,f32 width,s32 style){
    PortOnline_Raw(1);Ps_Text(x,y,s,scale,width,style);PortOnline_Raw(0);
}
#endif

/* A tap on the screen, in the page's units (as everything here is laid out). 1 once per tap. */
extern s32 Port_MenuTap(u32 out); /* port/src/gs/gs_input.c */
extern s32 Port_MenuScroll(u32 out); /* port/src/gs/gs_input.c */

s32 Ps_Tap(f32 *x, f32 *y) {
    static s32 at[2];

    if (!Port_MenuTap((u32)at)) {
        return 0;
    }
    *x = ((f32)at[0] - sPsPx) * 512.0f / sPsPw;
    *y = ((f32)at[1] - sPsPy) * 448.0f / sPsPh;
    return 1;
}

/* Direct in-menu drag/scroll in the page's units (origin ox, oy and delta dx, dy). 1 once per scroll step. */
s32 Ps_Scroll(f32 *ox, f32 *oy, f32 *dx, f32 *dy) {
    static s32 sc[4];

    if (!Port_MenuScroll((u32)sc)) {
        return 0;
    }
    *ox = ((f32)sc[0] - sPsPx) * 512.0f / sPsPw;
    *oy = ((f32)sc[1] - sPsPy) * 448.0f / sPsPh;
    *dx = (f32)sc[2] * 512.0f / sPsPw;
    *dy = (f32)sc[3] * 448.0f / sPsPh;
    return 1;
}

/* The pad button of the prompt at (x, y), 0 none: a prompt is pressed by touching it. */
u32 Ps_PromptTap(f32 x, f32 y) {
    s32 k;

    if (y < 405.0f || y > 448.0f) {
        return 0;
    }
    for (k = 0; k < sPsTapCount && k < PS_PROMPTS; k++) {
        if (x >= sPsTapX0[k] && x <= sPsTapX1[k]) {
            switch (sPsTapKind[k]) {
            case 1:
                return PADG_SQUARE;
            case 2:
                return PADG_TRIANGLE;
            case 3:
                return 0; /* (left / right: touch the value's row) */
            case 4:
                return PADG_CIRCLE;
            case 7:
                return PADG_START;
            default:
                return PADG_CROSS;
            }
        }
    }
    return 0;
}

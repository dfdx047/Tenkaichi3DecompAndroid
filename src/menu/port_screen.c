#include <math.h>
#include "common.h"
#include "menu/menu_a.h"
#include "menu/menu_e.h"
#include "sys/pad.h"
#include "menu/port_screen.h"

#ifdef PORT
/*
 * PC only: the progress mode of the port's own screens (include/menu/port_screen.h, docs/port/menus.md). The game
 * has no mode to spare for a new screen, so the screens run in one that Progress_Main (menu_a_b.c) hands to
 * PortScreen_Main; gPortScreen says which. A screen reads what it needs itself: the windows of the game's menus come
 * from the versus mode's archive (gMenuArc5, as Duel_Main reads it).
 */

extern s32 PortTbo_Run(void); /* menu/port_tbo.c: 1 = left for "Train While Waiting" (its fight is set up) */

s32 gPortScreen;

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
void Ps_ScreenQuad(f32 x0, f32 y0, f32 x1, f32 y1, f32 x2, f32 y2, f32 x3, f32 y3, u32 c0, u32 c1, u32 c2, u32 c3) {
    u64 *p = Dma_BeginDirect();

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

    if ((pad->gameRepeat & (PADG_DOWN | PADG_DOWN2)) || (pad->repeat & PAD_LSTICK_DOWN)) {
        *cur = (*cur + 1) % count;
    } else if ((pad->gameRepeat & (PADG_UP | PADG_UP2)) || (pad->repeat & PAD_LSTICK_UP)) {
        *cur = (*cur + count - 1) % count;
    }
    if (*cur != was) {
        Snd_PlaySe(1, 0);
    }
    return *cur != was;
}

s32 Ps_Side(void) {
    Pad *pad = &gPad[0];

    if ((pad->gameRepeat & (PADG_RIGHT | PADG_RIGHT2)) || (pad->repeat & PAD_LSTICK_RIGHT)) {
        return 1;
    }
    if ((pad->gameRepeat & (PADG_LEFT | PADG_LEFT2)) || (pad->repeat & PAD_LSTICK_LEFT)) {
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
/* The Dragon Net screens' animations (the approved film, previas-bt4/dragonnet-2v2): the page's pieces coming in one
   after another down the screen, a light band over the chosen plate, its jump when confirmed. Off (-1, 0) for every
   other screen. */
static s32 sPsCascade = -1, sPsGlint = -1, sPsPop;

void Ps_SetAnim(s32 cascade, s32 glint, s32 pop) {
    sPsCascade = cascade;
    sPsGlint = glint;
    sPsPop = pop;
}

/* How far left a piece at height y still is. */
f32 Ps_Cascade(f32 y) {
    f32 t;

    if (sPsCascade < 0) {
        return 0.0f;
    }
    /* (the film's pace: each row some 4 frames after the one above, half a second on its way, from off the screen) */
    t = ((f32)sPsCascade - y / 9.0f) / 28.0f;
    t = t < 0.0f ? 0.0f : t > 1.0f ? 1.0f : t;
    t = 1.0f - t;
    return -460.0f * t * t * t;
}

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

f32 Ps_Y(f32 y) {
    return sPsPy + y * sPsPh / 448.0f;
}

/* 0..1 of the picture as a UV coordinate: 1024 texels in 1/16ths, held to the register's 14 bits */
u32 Ps_Uv(f32 t) {
    s32 v = (s32)(t * 1024.0f * 16.0f);

    return v < 0 ? 0 : v > 0x3FFF ? 0x3FFF : (u32)v;
}

/* A picture's part (u, v in 0..1) over a box of the SCREEN, tinted (0x80 per channel = as it is). */
void Ps_SpriteScreen(s32 id, f32 x0, f32 y0, f32 x1, f32 y1, f32 u0, f32 v0, f32 u1, f32 v1, u32 tint, s32 alpha) {
    u64 *p;

    if (alpha <= 0 || x1 <= x0 || y1 <= y0) {
        return;
    }
    if (alpha > 0x80) {
        alpha = 0x80;
    }
    p = Dma_BeginDirect();
    p[0] = 4 | (1ULL << 15) | (1ULL << 60); /* A+D x 4 */
    p[1] = 0xE;
    p += 2;
    p[0] = 0x44;
    p[1] = 0x42; /* ALPHA_1: blended by the source's alpha */
    p += 2;
    p[0] = 0x60;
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
static void Ps_PillRaw(s32 id, f32 x0, f32 y0, f32 x1, f32 y1, s32 alpha) {
    f32 w = Ps_PicW(id);
    f32 h = Ps_PicH(id);
    f32 c = (f32)sTboSize[id][2];
    f32 cap = c * (y1 - y0) / h * 0.857f;
    f32 cu = c / w;

    if (cap * 2.0f > x1 - x0) {
        cap = (x1 - x0) * 0.5f;
    }
    Ps_Sprite(id, x0, y0, x0 + cap, y1, 0.0f, 0.0f, cu, 1.0f, PS_PLAIN, alpha);
    Ps_Sprite(id, x0 + cap, y0, x1 - cap, y1, cu, 0.0f, 1.0f - cu, 1.0f, PS_PLAIN, alpha);
    Ps_Sprite(id, x1 - cap, y0, x1, y1, 1.0f - cu, 0.0f, 1.0f, 1.0f, PS_PLAIN, alpha);
}

void Ps_Pill(s32 id, f32 x0, f32 y0, f32 x1, f32 y1, s32 alpha) {
    f32 shift = sPsShift;
    f32 w = Ps_PicW(id);
    f32 cu = (f32)sTboSize[id][2] / w;
    f32 cap = (f32)sTboSize[id][2] * (y1 - y0) / Ps_PicH(id) * 0.857f;

    sPsShift += Ps_Cascade(y0);
    if (id != TBO_KIT_SEL || sPsGlint < 0) {
        Ps_PillRaw(id, x0, y0, x1, y1, alpha);
    } else {
        f32 k = sPsPop > 0 ? sinf(3.14159265f * (f32)(12 - sPsPop) / 12.0f) : 0.0f; /* the jump */
        f32 gx = (x1 - x0) * 0.0225f * k, gy = (y1 - y0) * 0.0225f * k;
        s32 ph = sPsGlint % 108;

        Ps_PillRaw(id, x0 - gx, y0 - gy, x1 + gx, y1 + gy, alpha);
        if (k > 0.0f) {
            Ps_Sprite(id, x0 - gx + cap, y0 - gy, x1 + gx - cap, y1 + gy, cu, 0.0f, 1.0f - cu, 1.0f, 0xFFFFFF, (s32)(0x58 * k));
        } else if (ph < 65 && x1 - x0 > cap * 2.0f + 8.0f) { /* the light passing over it */
            f32 a = x0 + cap, b = x1 - cap, c = a - 30.0f + (b - a + 60.0f) * (f32)ph / 65.0f;
            s32 n;

            for (n = 0; n < 10; n++) { /* (many thin steps over one another, brightest in the middle: no stripes) */
                f32 half = 30.0f - 2.8f * (f32)n;
                f32 l = c - half < a ? a : c - half, r = c + half > b ? b : c + half;

                if (r > l) {
                    Ps_Sprite(id, l, y0, r, y1, 0.45f, 0.0f, 0.55f, 1.0f, 0xFFFFFF, 0x08);
                }
            }
        }
    }
    sPsShift = shift;
}

/* A piece of the kit as a box: its corners keep their shape, its sides and middle stretch. (kit_window's inside is
   made one teal when it is read: port/src/gs/gs_draw.c, tbo_texture.) */

static void Ps_PanelRaw(s32 id, f32 x0, f32 y0, f32 x1, f32 y1, s32 alpha) {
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

void Ps_Panel(s32 id, f32 x0, f32 y0, f32 x1, f32 y1, s32 alpha) {
    f32 shift = sPsShift;

    sPsShift += Ps_Cascade(y0);
    Ps_PanelRaw(id, x0, y0, x1, y1, alpha);
    sPsShift = shift;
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


f32 Ps_TextWidth(char *str, f32 scale) {
    str=(char *)Port_TagText(str);
    return (f32)PortTbo_TextMeasure(str, 0) / 1000.0f * PS_CELL_UNITS * scale * PS_CAP_OF_CELL * PS_UNIT_X;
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
    f32 kx = ky * fit * PS_UNIT_X;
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

/* A line of letters with independent horizontal and vertical size, and an optional outer border. */
void Ps_TextExOuterXY(f32 x, f32 y, char *str, f32 scaleX, f32 scaleY, f32 width,
                      u32 top, u32 bottom, u32 line, u32 outer, f32 outerWidth) {
    f32 cell = PS_CELL_UNITS * scaleY;
    f32 casc = Ps_Cascade(y);
    f32 cap = cell * PS_CAP_OF_CELL;
    f32 fit = 1.0f;
    f32 lineFit;
    f32 w;
    s32 alpha = (s32)((top >> 24) & 0xFF);
    s32 id;

    str=(char *)Port_TagText(str);
    if (str[0] == 0 || (id = PortTbo_TextId(str, 0)) < 0) {
        return;
    }
    w = (f32)PortTbo_TextInfo(id, 0) / 1000.0f * PS_CELL_UNITS * scaleX * PS_CAP_OF_CELL * PS_UNIT_X;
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
    x += casc;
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
    Ps_Line(id, x, y + cell * PS_BASE_OF_CELL, cap, lineFit, top, bottom, line, 0, alpha); /* the outline under the fill */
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
    f32 cell = PS_CELL_UNITS * scale;
    f32 cap = cell * PS_CAP_OF_CELL;
    f32 ky = cap / 1000.0f;
    f32 kx;
    f32 fit = 1.0f;
    f32 w;
    f32 x0;
    f32 y0;
    s32 id;

    str=(char *)Port_TagText(str);
    if (str[0] == 0) {
        return;
    }
    if ((id = PortTbo_TextId(str, 2)) < 0) {
        /* Fallback to outlined gradient text if beveled heading rasterization is unavailable */
        Ps_TextExOuter(x, y, str, scale, width,
                       Ps_Rgba(0xFF, 0xCC, 0x38, alpha), Ps_Rgba(0xFF, 0x30, 0x24, alpha),
                       Ps_Rgba(0x64, 0x18, 0x0C, alpha), Ps_Rgba(0xFF, 0xEE, 0xD8, alpha), 2.0f);
        return;
    }
    w = (f32)PortTbo_TextInfo(id, 0) / 1000.0f * cap * PS_UNIT_X;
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
    kx = ky * fit * PS_UNIT_X;
    x0 = x - (f32)PortTbo_TextInfo(id, 4) * kx;
    y0 = y + cell * PS_BASE_OF_CELL - (f32)PortTbo_TextInfo(id, 3) * ky;
    Ps_Sprite(id, x0, y0, x0 + (f32)PortTbo_TextInfo(id, 1) * kx, y0 + (f32)PortTbo_TextInfo(id, 2) * ky, 0.0f, 0.0f, 1.0f, 1.0f,
              Ps_Tint(0xFFFFFF), alpha);
}

/* ---- the talk box's letters: capitals 11.5 units high, the baseline 18.25 down (about the size of the main
   menu's own), white with a thin dark edge ---- */

f32 Ps_MsgWidth(char *str, f32 scale) {
    return (f32)PortTbo_TextMeasure(str, 1) / 1000.0f * PS_MSG_CAP * scale * PS_UNIT_X;
}

void Ps_Msg(f32 x, f32 y, char *str, f32 scale, s32 alpha) {
    s32 id;

    if (str[0] == 0 || (id = PortTbo_TextId(str, 1)) < 0) {
        return;
    }
    Ps_Line(id, x, y + PS_MSG_BASE * scale, PS_MSG_CAP * scale, 1.0f, 0, 0, Ps_Rgba(16, 20, 40, 255), 0, alpha);
    Ps_Line(id, x, y + PS_MSG_BASE * scale, PS_MSG_CAP * scale, 1.0f, Ps_Rgba(255, 255, 255, 255),
            Ps_Rgba(255, 255, 255, 255), 0, 1, alpha);
}

/* ---- the pad's buttons ---- */
/* kind: 0 cross, 1 square, 2 triangle, 3 left / right, 4 circle, 7 START */
s32 Ps_ButtonPic(s32 kind) {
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
    s32 id = Ps_ButtonPic(kind);

    return size * Ps_PicW(id) / Ps_PicH(id) * 0.857f;
}

static void Ps_ButtonRaw(s32 kind, f32 cx, f32 cy, f32 size) {
    Ps_Icon(Ps_ButtonPic(kind), cx, cy, size, 0x80);
}

void Ps_Button(s32 kind, f32 cx, f32 cy, f32 size) {
    f32 shift = sPsShift;

    sPsShift += Ps_Cascade(cy);
    Ps_ButtonRaw(kind, cx, cy, size);
    sPsShift = shift;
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
    label=(char *)Port_TagText(label);
    if (sPsPromptCount < PS_PROMPTS) {
        sPsPromptKind[sPsPromptCount] = kind;
        sPsPromptLabel[sPsPromptCount++] = label;
    }
}

f32 Ps_PromptX(s32 k) { /* where prompt k starts: laid from the right edge leftwards */
    f32 x = 470.0f;
    s32 i;

    for (i = sPsPromptCount - 1; i >= k; i--) {
        x -= Ps_MsgWidth(sPsPromptLabel[i], 1.0f) + Ps_ButtonW(sPsPromptKind[i], 19.0f) + 16.0f;
    }
    return x;
}

/* where each prompt was drawn last, for a finger (Ps_PromptTap) */
static f32 sPsTapX0[PS_PROMPTS], sPsTapX1[PS_PROMPTS];
static s32 sPsTapKind[PS_PROMPTS];
static s32 sPsTapCount;
static f32 sPsTapY0 = 405.0f, sPsTapY1 = 448.0f;

/* The Tenkaichi Budokai Online screens' prompts as their approved templates (previas-bt3-tbo-trunks/tbo.py,
   prompts()): laid out on the template's 2000 x 900 over the window, from x 1910 leftwards, the buttons 48 high, the
   labels in the screens' letters (38), 40 between two; "back" (triangle) shown as the circle, which those screens
   take for it too. `y` the template's line (718 above the box; 0 off: the prompts as before). */
static f32 sPsTplY;

void Ps_PromptsTemplate(f32 y) {
    sPsTplY = y;
}

#define PS_TPL_W(v) ((f32)(v) * (512.0f - 2.0f * Ps_Left()) / 2000.0f)
#define PS_TPL_X(v) (Ps_Left() + PS_TPL_W(v))
#define PS_TPL_Y(v) ((f32)(v) * 448.0f / 900.0f)
static void Ps_PromptsDrawTemplate(void) {
    f32 unit = 2000.0f / (512.0f - 2.0f * Ps_Left()); /* (the template's pixels in a unit across) */
    f32 w[PS_PROMPTS], total = 0.0f, x;
    f32 sc = 38.0f / 42.0f; /* (the screens' letters: a size of the template / 42) */
    s32 k;

    for (k = 0; k < sPsPromptCount; k++) {
        w[k] = 62.0f + (sPsPromptLabel[k][0] != 0 ? Ps_TextWidth(sPsPromptLabel[k], sc) * unit : -14.0f);
        total += w[k] + (k > 0 ? 40.0f : 0.0f);
    }
    x = 1910.0f - total;
    sPsTapY0 = PS_TPL_Y(sPsTplY - 30.0f);
    sPsTapY1 = PS_TPL_Y(sPsTplY + 30.0f);
    for (k = 0; k < sPsPromptCount; k++) {
        s32 kind = sPsPromptKind[k] == 2 ? 4 : sPsPromptKind[k];

        sPsTapKind[k] = sPsPromptKind[k];
        sPsTapX0[k] = PS_TPL_X(x - 8.0f);
        sPsTapX1[k] = PS_TPL_X(x + w[k] + 8.0f);
        sPsTapCount = k + 1;
        Ps_Icon(Ps_ButtonPic(kind), PS_TPL_X(x + 24.0f), PS_TPL_Y(sPsTplY), PS_TPL_Y(48.0f), 0x80);
        if (sPsPromptLabel[k][0] != 0) {
            Ps_TextEx(PS_TPL_X(x + 60.0f), Ps_TextTop(PS_TPL_Y(sPsTplY + 1.0f + 0.031f * 38.0f), sc), sPsPromptLabel[k], sc, 0.0f,
                      Ps_Rgba(225, 238, 255, 0x80), Ps_Rgba(225, 238, 255, 0x80), Ps_Rgba(10, 20, 60, 0x80));
        }
        x += w[k] + 40.0f;
    }
}

void Ps_PromptsDraw(void) {
    s32 k;

    if (sPsTplY > 0.0f) {
        Ps_PromptsDrawTemplate();
        return;
    }
    sPsTapY0 = 405.0f;
    sPsTapY1 = 448.0f;
    for (k = 0; k < sPsPromptCount; k++) {
        f32 bw = Ps_ButtonW(sPsPromptKind[k], 19.0f);
        f32 x = Ps_PromptX(k);

        sPsTapKind[k] = sPsPromptKind[k];
        sPsTapX0[k] = x - 6.0f;
        sPsTapX1[k] = x + bw + 5.0f + Ps_MsgWidth(sPsPromptLabel[k], 1.0f) + 8.0f;
        sPsTapCount = k + 1;
        Ps_Button(sPsPromptKind[k], x + bw * 0.5f, 425.0f, 19.0f);
        Ps_Msg(x + bw + 5.0f, 425.0f - (PS_MSG_BASE - PS_MSG_CAP * 0.5f), sPsPromptLabel[k], 1.0f, 0x80); /* its capitals beside the button's middle */
    }
}

void Ps_Text(f32 x, f32 y, char *s, f32 scale, f32 width, s32 style) {
    switch (style) {
    case 1: /* under the cursor: white on the gold plate, a dark brown outline */
        Ps_TextEx(x, y, s, scale, width, Ps_Rgba(0xFF, 0xFF, 0xFF, 0x80), Ps_Rgba(0xFF, 0xF2, 0xD0, 0x80), Ps_Rgba(0x5C, 0x1C, 0x00, 0x80));
        break;
    case 2: /* a heading: gold over the blue plates and windows */
        Ps_TextEx(x, y, s, scale, width, Ps_Rgba(0xFF, 0xF0, 0x90, 0x80), Ps_Rgba(0xFF, 0x9C, 0x28, 0x80), Ps_Rgba(0x30, 0x10, 0x00, 0x80));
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
    default: /* white, a pale blue foot, a navy outline: the blue plates' */
        Ps_TextEx(x, y, s, scale, width, Ps_Rgba(0xFF, 0xFF, 0xFF, 0x80), Ps_Rgba(0xD8, 0xE6, 0xFF, 0x80), Ps_Rgba(0x06, 0x10, 0x3C, 0x80));
        break;
    }
}

/* A filled circle, as a fan of quads. */
/* The 33 points of a circle (k * 2 pi / 32), worked out once, here: the cosines and sines of every disc of every frame
   were 128 calls of the game's slow float functions each (a dozen discs on some pages). */
static const f32 kPsDiscCos[33] = {1.0000000f, 0.9807853f, 0.9238795f, 0.8314696f, 0.7071068f, 0.5555702f, 0.3826834f, 0.1950903f, 0.0000000f, -0.1950903f, -0.3826834f, -0.5555702f, -0.7071068f, -0.8314696f, -0.9238795f, -0.9807853f, -1.0000000f, -0.9807853f, -0.9238795f, -0.8314696f, -0.7071068f, -0.5555702f, -0.3826834f, -0.1950903f, -0.0000000f, 0.1950903f, 0.3826834f, 0.5555702f, 0.7071068f, 0.8314696f, 0.9238795f, 0.9807853f, 1.0000000f};
static const f32 kPsDiscSin[33] = {0.0000000f, 0.1950903f, 0.3826834f, 0.5555702f, 0.7071068f, 0.8314696f, 0.9238795f, 0.9807853f, 1.0000000f, 0.9807853f, 0.9238795f, 0.8314696f, 0.7071068f, 0.5555702f, 0.3826834f, 0.1950903f, 0.0000000f, -0.1950903f, -0.3826834f, -0.5555702f, -0.7071068f, -0.8314696f, -0.9238795f, -0.9807853f, -1.0000000f, -0.9807853f, -0.9238795f, -0.8314696f, -0.7071068f, -0.5555702f, -0.3826834f, -0.1950903f, -0.0000000f};

void Ps_Disc(f32 cx, f32 cy, f32 r, u32 mid, u32 edge) {
    s32 k;
    f32 rx = r * 0.857f; /* (a round thing is this much narrower in the screen's pixels) */

    for (k = 0; k < 32; k++) {
        Ps_Quad(cx, cy, cx, cy, cx + kPsDiscCos[k] * rx, cy + kPsDiscSin[k] * r, cx + kPsDiscCos[k + 1] * rx, cy + kPsDiscSin[k + 1] * r, mid, mid, edge, edge);
    }
}



s32 PortScreen_Main(void) {
    s32 screen = gPortScreen;
    s32 result = 0;

    gPortScreen = PORT_SCREEN_NONE;
    if (gMenuArc5 == NULL) {
        gMenuArc5 = File_LoadSync(gProgress->baseFile, NULL, 0);
    }
    {   /* Tag Team's screens: at least 3x (at 4x, mobile GPUs drop to 50% / 30 FPS) */
        extern void GsDraw_ScreenScaleFloor(int floor4); /* port/src/gs/gs_draw.c */

        if (screen == PORT_SCREEN_TAG_TEAM || screen == PORT_SCREEN_TAG_ONLINE || screen == PORT_SCREEN_TAG_LOBBY) {
            GsDraw_ScreenScaleFloor(12);
        }
    }
    switch (screen) {
    case PORT_SCREEN_TAG_TEAM:
        { extern s32 TagSession_Run(void);
          extern int Port_Setting(const char *name, int def);
          if (!Port_Setting("online_lobby_mute", 0)) Bgm_Play(0x10B1C); /* pure instrumental menu theme */
          result=TagSession_Run(); Adx_StopAll(); }
        break;
    case PORT_SCREEN_TAG_ONLINE:
    case PORT_SCREEN_TAG_LOBBY:
        { extern void TagNet_Enable(s32),TagNet_Party(s32),Port_TagOnlineSetup(void);
          extern s32 TagNet_Room(void);
          extern int Port_Setting(const char *name, int def);
          if (!Port_Setting("online_lobby_mute", 0)) Bgm_Play(0x10B1C); /* pure instrumental menu theme */
          TagNet_Party(screen==PORT_SCREEN_TAG_LOBBY);TagNet_Enable(1);result=TagNet_Room();
          Adx_StopAll();
          if(result==1)Port_TagOnlineSetup();else {result=0;TagMenu_Request(1);gProgress->mode=4;}
        }
        break;
    case PORT_SCREEN_TBO:
        { extern int Port_Setting(const char *name, int def);
          if (!Port_Setting("online_lobby_mute", 0)) Bgm_Play(0x10B1C); /* pure instrumental menu theme (no vocals) */
        }
        result = PortTbo_Run();
        Adx_StopAll();
        { /* the quick 2 vs 2 found its room: the Tag Team's own room opens next, 2 against 2 (tag_net.c TagNet_QuickRoom), as the main menu's
             Online room does */
          extern s32 PortTbo_QuickTake(void);
          extern void TagNet_Enable(s32),TagNet_Party(s32),Port_TagOnlineSetup(void);
          extern s32 TagNet_Room(void);
          if(!result && PortTbo_QuickTake()) {
              extern void GsDraw_ScreenScaleFloor(int floor4); /* port/src/gs/gs_draw.c */

              GsDraw_ScreenScaleFloor(12);
              TagNet_Party(0);TagNet_Enable(1);result=TagNet_Room();
              if(result==1)Port_TagOnlineSetup();else {result=0;TagMenu_Request(1);gProgress->mode=4;}
              break;
          }
        }
        gProgress->mode = result ? 45 : 4; /* the Ultimate Training's fight, or back to the main menu */
        break;
    default:
        gProgress->mode = 4;
        break;
    }
    {
        extern void GsDraw_ScreenScaleFloor(int floor4); /* port/src/gs/gs_draw.c */

        GsDraw_ScreenScaleFloor(0); /* (whatever screen it was: the player's own resolution for what comes next) */
    }
    return result;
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

    if (y < sPsTapY0 || y > sPsTapY1) {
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

/* ------------------------------------------------------------------------------------- the redesigned screens
   Tenkaichi Budokai Online as its approved mock-ups (previas-bt4/redesign: a 2712 x 1220 phone screen) have it: the
   places, sizes and colours below are those mock-ups' pixels, mapped onto the page (Td_X / Td_Y: the window's whole
   width, its whole height). Their pieces are port/tools/tbo_redesign.py's pictures (td_*.png), their letters Bangers
   (titles, menus, buttons: gs/tbo_text.c kind 3) and Chakra Petch (texts: kind 4). Included by port_tbo.c; only what
   is drawn is here, what the screens do is port_tbo.c's. */

#define TD_W 2712.0f
#define TD_H 1220.0f
#define TD_B 3 /* Bangers */
#define TD_C 4 /* Chakra Petch */

static f32 Td_X(f32 px) {
    f32 l = Ps_Left();
    return l + px * (512.0f - 2.0f * l) / TD_W;
}
/* (sTdBody: a page laid out for the old top bar, its content from y 230 down to 950, moved under the templates' taller
   head, 360 to 1040: see Td_Draw) */
static s32 sTdBody;
#define TD_BODY_K (680.0f / 720.0f)
static f32 Td_Y(f32 py) {
    if (sTdBody) py = 360.0f + (py - 230.0f) * TD_BODY_K;
    return py * 448.0f / TD_H;
}
static f32 Td_Wd(f32 px) { /* a width */
    return px * (512.0f - 2.0f * Ps_Left()) / TD_W;
}
static f32 Td_Ht(f32 py) { /* a height */
    return (sTdBody ? py * TD_BODY_K : py) * 448.0f / TD_H;
}
/* a colour as the mock-ups give it (alpha 0..255) */
static u32 Td_Rgba(s32 r, s32 g, s32 b, s32 a) {
    return Ps_Rgba(r, g, b, (a * 128 + 127) / 255);
}
#define TD_RGB(r, g, b) Td_Rgba(r, g, b, 255)
#define TD_NONE Ps_Rgba(0, 0, 0, 0)

static void Td_Pic(s32 id, f32 x0, f32 y0, f32 x1, f32 y1, f32 u0, f32 v0, f32 u1, f32 v1, s32 alpha) {
    Ps_Sprite(id, Td_X(x0), Td_Y(y0), Td_X(x1), Td_Y(y1), u0, v0, u1, v1, PS_PLAIN, alpha);
}

/* A piece stretched over a box (x0..y1: the shape; `pad`: the piece's room for its glow or shadow round it) keeping
   its corners (`c` texels, one texel one pixel of the mock-ups) as they are. */
static void Td_Nine(s32 id, f32 x0, f32 y0, f32 x1, f32 y1, f32 pad, f32 c, s32 alpha) {
    f32 w = Ps_PicW(id), h = Ps_PicH(id);
    f32 xs[4], ys[4], us[4], vs[4];
    s32 i, j;

    x0 -= pad;
    y0 -= pad;
    x1 += pad;
    y1 += pad;
    if (c * 2.0f > x1 - x0) {
        c = (x1 - x0) * 0.5f;
    }
    if (c * 2.0f > y1 - y0) {
        c = (y1 - y0) * 0.5f;
    }
    xs[0] = x0; xs[1] = x0 + c; xs[2] = x1 - c; xs[3] = x1;
    ys[0] = y0; ys[1] = y0 + c; ys[2] = y1 - c; ys[3] = y1;
    us[0] = 0.0f; us[1] = c / w; us[2] = 1.0f - c / w; us[3] = 1.0f;
    vs[0] = 0.0f; vs[1] = c / h; vs[2] = 1.0f - c / h; vs[3] = 1.0f;
    for (j = 0; j < 3; j++) {
        for (i = 0; i < 3; i++) {
            Td_Pic(id, xs[i], ys[j], xs[i + 1], ys[j + 1], us[i], vs[j], us[i + 1], vs[j + 1], alpha);
        }
    }
}

/* A piece stretched across (its ends, `capL` / `capR` texels, keep their shape at the height it is drawn): the box
   it fills, x0..y1, is the whole picture's. */
static void Td_Three(s32 id, f32 x0, f32 y0, f32 x1, f32 y1, f32 capL, f32 capR, s32 alpha) {
    f32 w = Ps_PicW(id), h = Ps_PicH(id);
    f32 s = (y1 - y0) / h;
    f32 l = capL * s, r = capR * s;

    if (l + r > x1 - x0) {
        f32 k = (x1 - x0) / (l + r);
        l *= k;
        r *= k;
    }
    Td_Pic(id, x0, y0, x0 + l, y1, 0.0f, 0.0f, capL / w, 1.0f, alpha);
    Td_Pic(id, x0 + l, y0, x1 - r, y1, capL / w, 0.0f, 1.0f - capR / w, 1.0f, alpha);
    Td_Pic(id, x1 - r, y0, x1, y1, 1.0f - capR / w, 0.0f, 1.0f, 1.0f, alpha);
}

/* a filled shape (its corners in order round it), coloured from `top` at its highest point to `bottom` at its lowest */
static void Td_Poly(const f32 *pts, s32 n, u32 top, u32 bottom) {
    f32 cx = 0.0f, cy = 0.0f, y0 = 1e9f, y1 = -1e9f;
    s32 i;

    for (i = 0; i < n; i++) {
        cx += pts[i * 2];
        cy += pts[i * 2 + 1];
        if (pts[i * 2 + 1] < y0) y0 = pts[i * 2 + 1];
        if (pts[i * 2 + 1] > y1) y1 = pts[i * 2 + 1];
    }
    cx /= (f32)n;
    cy /= (f32)n;
    for (i = 0; i < n; i++) {
        f32 ax = pts[i * 2], ay = pts[i * 2 + 1];
        f32 bx = pts[((i + 1) % n) * 2], by = pts[((i + 1) % n) * 2 + 1];
        f32 d = y1 > y0 ? y1 - y0 : 1.0f;
        u32 ca = Ps_Mix(top, bottom, (ay - y0) / d), cb = Ps_Mix(top, bottom, (by - y0) / d), cc = Ps_Mix(top, bottom, (cy - y0) / d);
        u32 aa = ((top >> 24) & 0xFF) + (u32)((f32)((s32)((bottom >> 24) & 0xFF) - (s32)((top >> 24) & 0xFF)) * (ay - y0) / d);
        u32 ab = ((top >> 24) & 0xFF) + (u32)((f32)((s32)((bottom >> 24) & 0xFF) - (s32)((top >> 24) & 0xFF)) * (by - y0) / d);
        u32 ac = ((top >> 24) & 0xFF) + (u32)((f32)((s32)((bottom >> 24) & 0xFF) - (s32)((top >> 24) & 0xFF)) * (cy - y0) / d);

        ca = (ca & 0xFFFFFFu) | (aa << 24);
        cb = (cb & 0xFFFFFFu) | (ab << 24);
        cc = (cc & 0xFFFFFFu) | (ac << 24);
        Ps_Quad(Td_X(cx), Td_Y(cy), Td_X(ax), Td_Y(ay), Td_X(bx), Td_Y(by), Td_X(bx), Td_Y(by), cc, ca, cb, cb);
    }
}

static void Td_Chamfer(f32 *p, f32 x0, f32 y0, f32 x1, f32 y1, f32 c) {
    f32 q[16] = {x0 + c, y0, x1 - c, y0, x1, y0 + c, x1, y1 - c, x1 - c, y1, x0 + c, y1, x0, y1 - c, x0, y0 + c};
    s32 i;
    for (i = 0; i < 16; i++) p[i] = q[i];
}
static void Td_Skew(f32 *p, f32 x0, f32 y0, f32 x1, f32 y1, f32 s) {
    p[0] = x0 + s; p[1] = y0; p[2] = x1 + s; p[3] = y0; p[4] = x1 - s; p[5] = y1; p[6] = x0 - s; p[7] = y1;
}
static void Td_Rect(f32 x0, f32 y0, f32 x1, f32 y1, u32 top, u32 bottom) {
    Ps_Rect(Td_X(x0), Td_Y(y0), Td_X(x1), Td_Y(y1), top, bottom);
}
#ifdef __ANDROID__
#include "menu/tbo_flags.h"
/* A country's flag (port/tbo/ui/flags.png) over the box x0, y0 .. x0 + w, y0 + h (3:2) on a thin dark frame; nothing
   for a code the picture has not ("": the service does not know where the player is). */
static void Td_Flag(const char *code, f32 x0, f32 y0, f32 w, f32 h, s32 alpha) {
    f32 u, v, k = 1.0f / (f32)TBO_FLAG_SIZE;
    s32 i;

    if (code == NULL || code[0] == 0 || code[1] == 0) {
        return;
    }
    for (i = 0; i < TBO_FLAG_COUNT; i++) {
        if (kTboFlagCodes[i][0] == code[0] && kTboFlagCodes[i][1] == code[1]) {
            break;
        }
    }
    if (i == TBO_FLAG_COUNT) {
        return;
    }
    u = (f32)((i % TBO_FLAG_COLS) * TBO_FLAG_CELL_W);
    v = (f32)((i / TBO_FLAG_COLS) * TBO_FLAG_CELL_H);
    Td_Rect(x0 - 3.0f, y0 - 3.0f, x0 + w + 3.0f, y0 + h + 3.0f, Td_Rgba(6, 4, 20, 220), Td_Rgba(6, 4, 20, 220));
    Td_Pic(TBO_FLAGS, x0, y0, x0 + w, y0 + h, (u + 1.0f) * k, (v + 1.0f) * k, (u + (f32)TBO_FLAG_CELL_W - 1.0f) * k,
           (v + (f32)TBO_FLAG_CELL_H - 1.0f) * k, alpha);
}
#endif
/* a line `w` pixels wide */
static void Td_Line(f32 x0, f32 y0, f32 x1, f32 y1, f32 w, u32 c) {
    f32 dx = x1 - x0, dy = y1 - y0, n = sqrtf(dx * dx + dy * dy), ox, oy;

    if (n < 0.01f) {
        return;
    }
    ox = -dy / n * w * 0.5f;
    oy = dx / n * w * 0.5f;
    Ps_Quad(Td_X(x0 - ox), Td_Y(y0 - oy), Td_X(x0 + ox), Td_Y(y0 + oy), Td_X(x1 - ox), Td_Y(y1 - oy), Td_X(x1 + ox), Td_Y(y1 + oy), c, c, c, c);
}
static void Td_Outline(const f32 *pts, s32 n, f32 w, u32 c) {
    s32 i;
    for (i = 0; i < n; i++) {
        Td_Line(pts[i * 2], pts[i * 2 + 1], pts[((i + 1) % n) * 2], pts[((i + 1) % n) * 2 + 1], w, c);
    }
}
static void Td_Disc(f32 cx, f32 cy, f32 r, u32 mid, u32 edge) {
    Ps_Disc(Td_X(cx), Td_Y(cy), Td_Ht(r), mid, edge);
}
static void Td_Tri(f32 ax, f32 ay, f32 bx, f32 by, f32 cx, f32 cy, u32 c) {
    Ps_Quad(Td_X(ax), Td_Y(ay), Td_X(bx), Td_Y(by), Td_X(cx), Td_Y(cy), Td_X(cx), Td_Y(cy), c, c, c, c);
}

/* ---- letters: `size` the mock-ups' font size in pixels; (x, y) where the mock-ups anchor them, the capitals' middle
   on y; align 0 left, 1 middle, 2 right; `width` (pixels, 0 none) the most they take across (squeezed to it) ---- */
static f32 Td_Scale(s32 kind, f32 size) {
    return size * (kind == TD_C ? 0.70f : 0.742f) * 448.0f / TD_H / (PS_CELL_UNITS * PS_CAP_OF_CELL);
}
typedef struct {
    u32 top, bottom, line, outer;
    f32 outerW;
} TdInk;
extern float Port_MenuTextNarrow(void);
extern int PortTbo_TextMeasure(const char *text, int kind);
/* the capitals' height in pixels of the mock-ups */
static f32 Td_Cap(s32 kind, f32 size) {
    return size * (kind == TD_C ? 0.70f : 0.742f);
}
/* Across, the letters as wide as in the mock-ups: their width is set from the screen's pixels (one pixel across is
   one down), not from the page's units and the menus' narrowing, which squeezed them to about half on a phone. */
static f32 Td_ScaleX(s32 kind, f32 size) {
    return Td_Wd(Td_Cap(kind, size)) / (PS_CELL_UNITS * PS_CAP_OF_CELL * PS_UNIT_X * Port_MenuTextNarrow());
}
static void Td_Words(f32 x, f32 y, char *s, s32 kind, f32 size, TdInk ink, s32 align, f32 width, s32 raw) {
    f32 sc = Td_Scale(kind, size), sx = Td_ScaleX(kind, size);
    s32 was = Ps_TextKind();

    if (s == NULL || s[0] == 0) {
        return;
    }
    Ps_SetTextKind(kind == TD_B && size >= 100.0f ? 5 : kind); /* (the largest from a picture twice as sharp) */
    Ps_SetTextExact(1);
    Ps_Align(align);
    if (raw) {
        PortOnline_Raw(1);
    }
    Ps_TextExOuterXY(Td_X(x), Ps_TextTop(Td_Y(y), sc), s, sx, sc, width > 0.0f ? Td_Wd(width) : 0.0f, ink.top, ink.bottom, ink.line, ink.outer,
                     ink.outerW > 0.0f ? Td_Ht(ink.outerW) : 0.0f);
    if (raw) {
        PortOnline_Raw(0);
    }
    Ps_Align(0);
    Ps_SetTextExact(0);
    Ps_SetTextKind(was);
}
/* how wide a line is, in pixels */
static f32 Td_WordsW(char *s, s32 kind, f32 size) {
    return (f32)PortTbo_TextMeasure(s, kind) / 1000.0f * Td_Cap(kind, size);
}
static TdInk Td_Ink(u32 top, u32 bottom, u32 line) {
    TdInk k;
    k.top = top;
    k.bottom = bottom;
    k.line = line;
    k.outer = TD_NONE;
    k.outerW = 0.0f;
    return k;
}
static TdInk Td_InkOuter(u32 top, u32 bottom, u32 line, u32 outer, f32 w) {
    TdInk k = Td_Ink(top, bottom, line);
    k.outer = outer;
    k.outerW = w;
    return k;
}
#define TD_GOLD Td_InkOuter(TD_RGB(255, 246, 200), TD_RGB(248, 178, 48), TD_RGB(96, 24, 8), TD_RGB(16, 6, 10), 4.0f) /* the titles */
#define TD_GOLD_FLAT Td_Ink(TD_RGB(255, 244, 196), TD_RGB(246, 172, 44), TD_RGB(88, 22, 8))
#define TD_GREEN Td_Ink(TD_RGB(255, 246, 238), TD_RGB(236, 218, 206), TD_RGB(18, 8, 12)) /* clean warm ivory on obsidian glass */
#define TD_AGE Td_Ink(TD_RGB(150, 255, 170), TD_RGB(80, 224, 120), TD_RGB(2, 30, 12))
#define TD_DARK Td_Ink(TD_RGB(24, 10, 12), TD_RGB(48, 20, 18), TD_NONE) /* deep obsidian ink on amber-gold plates */
#define TD_DARK_FLAT Td_Ink(TD_RGB(24, 10, 12), TD_RGB(48, 20, 18), TD_NONE)
#define TD_WHITE Td_Ink(TD_RGB(255, 252, 248), TD_RGB(240, 226, 216), TD_RGB(20, 8, 12))
#define TD_CYAN Td_Ink(TD_RGB(255, 236, 176), TD_RGB(248, 186, 72), TD_RGB(48, 16, 8))
#define TD_ORANGE Td_Ink(TD_RGB(255, 236, 184), TD_RGB(255, 148, 48), TD_RGB(92, 36, 8))
#define TD_SKY(a) Td_Ink(Td_Rgba(248, 212, 186, a), Td_Rgba(248, 212, 186, a), TD_NONE) /* warm readable secondary text */
#define TD_TEXT(r, g, b) Td_Ink(TD_RGB(r, g, b), TD_RGB(r, g, b), TD_NONE)
#define TD_TEXT_EDGE(r, g, b) Td_Ink(TD_RGB(r, g, b), TD_RGB(r, g, b), TD_RGB(18, 6, 10))

/* ---- the pieces ---- */
/* a window: its shape x0..y1, its title on a gold tab over its top edge (NULL: none) */
static void Td_Window(f32 x0, f32 y0, f32 x1, f32 y1, char *title) {
    Td_Nine(TBO_TD_WIN, x0, y0, x1, y1, 24.0f, 88.0f, 0x80);
    if (title != NULL && title[0] != 0) { /* (the template: the title in gold inside the glass, at its top left) */
        Td_Words(x0 + 40.0f, y0 + 44.0f, title, TD_B, 50.0f, TD_GOLD_FLAT, 0, x1 - x0 - 80.0f, 0);
    }
}

/* a Capsule Corp. capsule, `r` its half height... as the mock-ups' r: it is 2.7 r long; n 1..7 its colour and number */
static void Td_Capsule(f32 cx, f32 cy, f32 r, s32 n) {
    f32 s = r / 40.0f, w = 136.0f * s, h = 78.0f * s;
    f32 u0 = (f32)(n - 1) / 7.0f;

    Td_Pic(TBO_TD_CAPS, cx - w * 0.5f, cy - h * 0.5f, cx + w * 0.5f, cy + h * 0.5f, u0, 0.0f, u0 + 1.0f / 7.0f, 1.0f, 0x80);
}

/* an option: its capsule, its name, what it does (on the one under the cursor), its value in a box between arrows,
   where it is among its choices (`total` dots); `value` NULL: a plain entry */
static void Td_Option(f32 x0, f32 y0, f32 x1, f32 y1, char *label, char *value, s32 idx, s32 total, s32 on, s32 icon, char *hint, s32 raw) {
    f32 h = y1 - y0, s = h / 126.0f, cy = (y0 + y1) * 0.5f;
    f32 r = h * 0.26f, lx = x0 + 44.0f; /* (the template: no capsule before the name) */
    f32 vw = value != NULL ? (x1 - x0) * 0.40f : 0.0f, vx1 = x1 - 36.0f, vx0 = vx1 - vw;
    f32 room;

    if (vw > 470.0f) {
        vw = 470.0f;
        vx0 = vx1 - vw;
    }
    if (on) {
        f32 g = 18.0f * s;
        Td_Three(TBO_TD_OPT_ON, x0 - 16.0f * s - g, y0 - g, x1 + 16.0f * s + g, y1 + g, 18.0f + 42.0f, 18.0f + 42.0f, 0x80);
        Td_Tri(x0 - 50.0f, cy - 22.0f, x0 - 16.0f, cy, x0 - 50.0f, cy + 22.0f, TD_RGB(255, 200, 80));
    } else {
        f32 g = 6.0f * s;
        Td_Three(TBO_TD_OPT, x0 - 16.0f * s - g, y0 - g, x1 + 16.0f * s + g, y1 + g, 6.0f + 42.0f, 6.0f + 42.0f, 0x80);
    }
    (void)r;
    (void)icon;
    room = (value != NULL ? vx0 : x1 - 40.0f) - lx - 24.0f;
    if (on && hint != NULL && hint[0] != 0 && Td_WordsW(hint, TD_C, 28.0f) <= room) {
        Td_Words(lx, cy - 18.0f, label, TD_B, 56.0f, TD_DARK, 0, room, 0);
        Td_Words(lx + 2.0f, cy + 30.0f, hint, TD_C, 28.0f, TD_TEXT(40, 50, 96), 0, room, 0);
    } else {
        Td_Words(lx, cy + 2.0f, label, TD_B, 56.0f, on ? TD_DARK : TD_GREEN, 0, room, 0);
    }
    if (value == NULL) {
        return;
    }
    Td_Words((vx0 + vx1) * 0.5f, cy, value, TD_B, 50.0f,
             on ? Td_Ink(TD_RGB(16, 26, 62), TD_RGB(28, 44, 100), TD_NONE) : Td_Ink(TD_RGB(255, 226, 120), TD_RGB(255, 190, 50), TD_RGB(10, 6, 30)),
             1, vw - 110.0f, raw);
    if (total > 1) { /* (the template: the value between two arrows, gold; navy on the chosen row; no dots) */
        u32 a = on ? TD_RGB(16, 26, 62) : TD_RGB(255, 204, 64);
        f32 dw = 22.0f, d0 = (vx0 + vx1) * 0.5f - (f32)(total - 1) * dw * 0.5f;
        s32 k;

        Td_Tri(vx0 + 16.0f, cy, vx0 + 40.0f, cy - 18.0f, vx0 + 40.0f, cy + 18.0f, a);
        Td_Tri(vx1 - 16.0f, cy, vx1 - 40.0f, cy - 18.0f, vx1 - 40.0f, cy + 18.0f, a);
        if (0 && total <= 12 && idx >= 0) { /* (idx < 0: the arrows alone, where the place among the choices is not known) */
            for (k = 0; k < total; k++) {
                u32 c = k == idx ? TD_RGB(255, 200, 80) : TD_RGB(90, 90, 120);
                Td_Disc(d0 + (f32)k * dw, y1 - 30.0f, k == idx ? 6.0f : 4.0f, c, c);
            }
        }
    }
}

static void Td_Key(f32 x0, f32 y0, f32 x1, f32 y1, char *label, s32 on, f32 size, s32 raw) {
    if (on) {
        Td_Nine(TBO_TD_KEY_ON, x0, y0, x1, y1, 14.0f, 14.0f + 22.0f, 0x80);
        Td_Words((x0 + x1) * 0.5f, (y0 + y1) * 0.5f + 2.0f, label, TD_B, size, Td_Ink(TD_RGB(255, 255, 240), TD_RGB(255, 226, 170), TD_RGB(110, 30, 0)), 1,
                 x1 - x0 - 16.0f, raw);
    } else {
        Td_Nine(TBO_TD_KEY, x0, y0, x1, y1, 2.0f, 24.0f, 0x80);
        Td_Words((x0 + x1) * 0.5f, (y0 + y1) * 0.5f + 2.0f, label, TD_B, size, TD_GREEN, 1, x1 - x0 - 16.0f, raw);
    }
}

static void Td_Chip(f32 x0, f32 y0, f32 x1, f32 y1, char *label, s32 on, f32 size, s32 alpha) {
    if (on) {
        Td_Nine(TBO_TD_CHIP_ON, x0, y0, x1, y1, 14.0f, 14.0f + 18.0f, alpha);
        Td_Words((x0 + x1) * 0.5f, (y0 + y1) * 0.5f + 2.0f, label, TD_B, size, Td_Ink(TD_RGB(255, 255, 240), TD_RGB(255, 226, 170), TD_RGB(100, 20, 0)), 1,
                 x1 - x0 - 20.0f, 0);
    } else {
        Td_Nine(TBO_TD_CHIP, x0, y0, x1, y1, 2.0f, 20.0f, alpha);
        Td_Words((x0 + x1) * 0.5f, (y0 + y1) * 0.5f + 2.0f, label, TD_B, size,
                 alpha < 0x80 ? Td_Ink(TD_RGB(150, 150, 170), TD_RGB(120, 120, 140), TD_RGB(10, 10, 30)) : Td_Ink(TD_RGB(220, 230, 255), TD_RGB(160, 180, 230), TD_RGB(10, 10, 30)),
                 1, x1 - x0 - 20.0f, 0);
    }
}

/* the big orange button; `on` it is under the cursor (it glows brighter), `alpha` lower: it cannot be pressed */
static void Td_BigButton(f32 x0, f32 y0, f32 x1, f32 y1, char *label, f32 size, s32 on, s32 alpha) {
    f32 s = (y1 - y0) / 120.0f, g = 20.0f * s, sk = 24.0f * s;

    Td_Three(TBO_TD_BTN, x0 - sk - g, y0 - g, x1 + sk + g, y1 + g, 20.0f + 48.0f + 10.0f, 20.0f + 48.0f + 10.0f, alpha);
    if (on) {
        f32 p[8];
        Td_Skew(p, x0 - 4.0f, y0 - 4.0f, x1 + 4.0f, y1 + 4.0f, sk);
        Td_Outline(p, 4, 5.0f, TD_RGB(255, 250, 220));
        Td_Tri(x0 - 70.0f, (y0 + y1) * 0.5f - 24.0f, x0 - 30.0f, (y0 + y1) * 0.5f, x0 - 70.0f, (y0 + y1) * 0.5f + 24.0f, TD_RGB(255, 200, 80));
    }
    Td_Words((x0 + x1) * 0.5f, (y0 + y1) * 0.5f + 2.0f, label, TD_B, size,
             Td_Ink(Td_Rgba(255, 255, 240, alpha * 2 - 1), Td_Rgba(255, 220, 150, alpha * 2 - 1), Td_Rgba(100, 10, 0, alpha * 2 - 1)), 1, x1 - x0 - 40.0f, 0);
}

/* Planet Vegeta animated backdrop dimmed with a clean warm obsidian veil for inner pages */
static void Td_Back(s32 dim) {
    s32 veil = 152 + (dim > 0 ? dim / 2 : 0);
    u32 topC, botC;

    if (veil > 235) veil = 235;
    Td_Pic(TBO_HUB_BG, 0.0f, 0.0f, TD_W, TD_H, 0.0f, 0.0f, 1.0f, 1.0f, 0x80);
    topC = Td_Rgba(18, 7, 11, veil);
    botC = Td_Rgba(10, 4, 7, veil + 14 > 245 ? 245 : veil + 14);
    Td_Rect(0.0f, 0.0f, TD_W, TD_H, topC, botC);
}

/* the title at the top left (the game's name small over the screen's), the player's plate */
static void Td_TopBar(char *page, char *sub) {
    static char rating[32];
    Bt4RankedView rv = {0};
    f32 fs = 108.0f, tw;

    /* (the template: the BT4 ONLINE seal small at the top left, the page's name on the gold tab under it) */
    (void)sub;
    Td_Pic(TBO_HUB_LOGO, 28.0f, 6.0f, 28.0f + 700.0f * 0.6f, 6.0f + 150.0f * 0.6f, 0.0f, 0.0f, 1.0f, 0.75f, 0x80);
    fs = 66.0f;
    tw = Td_WordsW(page, TD_B, fs);
    if (tw > 900.0f) {
        fs *= 900.0f / tw;
        tw = 900.0f;
    }
    Td_Three(TBO_TD_TAB, 0.0f, 98.0f, 40.0f + tw + 130.0f, 98.0f + 112.0f, 106.0f, 46.0f, 0x80);
    Td_Words(66.0f, 156.0f, page, TD_B, fs, TD_DARK_FLAT, 0, 0.0f, 0);
    Td_Pic(TBO_TD_PLATE, 1510.0f, 22.0f, 2105.0f, 150.0f, 0.0f, 0.0f, 1.0f, 1.0f, 0x80);
    Td_Words(1636.0f, 62.0f, "FIGHTER", TD_C, 26.0f, TD_TEXT(255, 214, 90), 0, 0.0f, 0);
    Td_Words(1634.0f, 106.0f, (char *)Port_NetNameGet(), TD_B, 62.0f, TD_GREEN, 0, 330.0f, 1);
    if (!getenv("BT4_RENDER_TEST")) {
        Port_RankedView(&rv);
    }
    if (rv.state == 1) {
        sprintf(rating, Tb_Fmt("RATING %d"), rv.rating);
        Td_Words(2079.0f, 62.0f, rating, TD_C, 24.0f, Td_Ink(TD_RGB(255, 220, 120), TD_RGB(255, 170, 60), TD_NONE), 2, 0.0f, 1);
    }
}

/* a caption's lines, broken where they fit `room` pixels at `size` */
static s32 Td_Wrap(char *text, char lines[3][160], f32 size, f32 room) {
    s32 at = 0, row = 0, used = 0, k;
    char trial[160];

    for (k = 0; k < 3; k++) lines[k][0] = 0;
    while (text[at] != 0) {
        s32 end, n = used;
        while (text[at] == ' ') at++;
        if (text[at] == 0) break;
        end = at;
        while (text[end] != 0 && text[end] != ' ') end++;
        for (k = 0; k < used; k++) trial[k] = lines[row][k];
        if (n > 0 && n < 158) trial[n++] = ' ';
        for (k = at; k < end && n < 158; k++) trial[n++] = text[k];
        trial[n] = 0;
        PortOnline_Raw(1);
        if (used > 0 && Td_WordsW(trial, TD_C, size) > room) {
            PortOnline_Raw(0);
            if (++row >= 3) return 4;
            used = 0;
            continue;
        }
        PortOnline_Raw(0);
        for (k = 0; k <= n; k++) lines[row][k] = trial[k];
        used = n;
        at = end;
    }
    return row + 1;
}

/* the box at the foot: what the screen's guide says, and the buttons the screen answers to (its prompts, from the
   right), the hub's Discord button under them. Sets the Discord button's place for the touch screen. */
static void Td_BottomBox(char *caption, s32 discord, s32 live) {
    static char lines[3][160];
    static char last[TB_BOX_LINE];
    static s32 count;
    static f32 size;
    static f32 lastRoom;
    static unsigned lastGen;
    f32 x0 = 18.0f, y0 = 968.0f, x1 = 2694.0f, y1 = 1206.0f;
    f32 x = x1 - 40.0f, left = x1, py, room;
    s32 k, same = 1;

    Td_Nine(TBO_TD_BOX, x0, y0, x1, y1, 14.0f, 54.0f, 0x80);
    if (discord) {
        static char label[96];
        extern int Port_TrLine(const char *original, char *out, int size);
        f32 tw, bx0, p[16];

        if (!Port_TrLine("Join our Discord Server!", label, sizeof(label))) {
            Ps_Copy(label, (char *)PortOnline_Text("Join our Discord Server!"), sizeof(label));
        }
        tw = Td_WordsW(label, TD_B, 40.0f);
        bx0 = x - tw - 110.0f;
        Td_Chamfer(p, bx0, y0 + 148.0f, x, y0 + 214.0f, 14.0f);
        Td_Poly(p, 8, TD_RGB(120, 110, 255), TD_RGB(70, 60, 200));
        Ps_Icon(TBO_DISCORD, Td_X(bx0 + 45.0f), Td_Y(y0 + 181.0f), Td_Ht(50.0f), 0x80);
        Td_Words(x - 24.0f, y0 + 182.0f, label, TD_B, 40.0f, Td_Ink(TD_RGB(255, 255, 255), TD_RGB(220, 220, 255), TD_RGB(30, 20, 90)), 2, 0.0f, 1);
        PortTbo_CommunityBounds(live && !sTb->leaving, Ps_X(Td_X(bx0)), Ps_Y(Td_Y(y0 + 148.0f)), Ps_X(Td_X(x)), Ps_Y(Td_Y(y0 + 214.0f)));
        left = bx0;
    }
    py = discord ? y0 + 70.0f : y0 + 118.0f;
    for (k = Ps_PromptCount() - 1; k >= 0; k--) {
        char *lab = Ps_PromptLabel(k);
        s32 id = Ps_ButtonPic(Ps_PromptKind(k));
        f32 tw = Td_WordsW(lab, TD_B, 46.0f), bw = 64.0f * Ps_PicW(id) / Ps_PicH(id);

        Td_Words(x, py, lab, TD_B, 46.0f, Td_Ink(TD_RGB(255, 255, 255), TD_RGB(220, 230, 255), TD_RGB(10, 6, 30)), 2, 0.0f, 0);
        x -= tw + 14.0f;
        Ps_Icon(id, Td_X(x - bw * 0.5f), Td_Y(py), Td_Ht(64.0f), 0x80);
        x -= bw + 34.0f;
    }
    left = discord ? (x < left ? x : left) : x;
    Td_Line(left - 10.0f, y0 + 40.0f, left - 10.0f, y1 - 40.0f, 3.0f, Td_Rgba(255, 210, 120, 160));
    room = left - 60.0f - 70.0f;
    if (caption == NULL) {
        return;
    }
    for (k = 0; k < TB_BOX_LINE - 1 && (caption[k] != 0 || last[k] != 0); k++) { /* (as far as `last` holds: a longer line is
                                                                                    the same when its start is) */
        if (caption[k] != last[k]) {
            same = 0;
            break;
        }
    }
    if (!same || room != lastRoom || PortTbo_TextGeneration() != lastGen) {
        for (k = 0; caption[k] != 0 && k < TB_BOX_LINE - 1; k++) last[k] = caption[k];
        last[k] = 0;
        lastRoom = room;
        lastGen = PortTbo_TextGeneration();
        size = 50.0f;
        count = Td_Wrap(caption, lines, size, room);
        if (count > 2) {
            size = 42.0f;
            count = Td_Wrap(caption, lines, size, room);
        }
        if (count > 3) {
            count = 3;
        }
    }
    for (k = 0; k < count; k++) {
        f32 ly = count == 1 ? y0 + 118.0f : count == 2 ? y0 + 82.0f + 72.0f * (f32)k : y0 + 52.0f + 66.0f * (f32)k;
        Td_Words(70.0f, ly, lines[k], TD_C, size, TD_TEXT_EDGE(240, 244, 255), 0, room, 1);
    }
}

/* a page's guide line, as the box has said it (the game's box keeps it for the screen reader) */
static char *Td_Caption(void) {
    static char translated[TB_BOX_LINE];
    extern int Port_TrLine(const char *, char *, int);
    /* what the hosts say just now (a warning of the room, a service's answer), else the page's guide */
    char *text = (char *)PortOnline_Text(sTb->say > 0 && sTb->sayLine[0] != 0 ? sTb->sayLine : Tb_Help());

    if (Port_TrLine(text, translated, sizeof(translated))) {
        text = translated;
    }
    return text;
}

static void Td_Card(f32 x0, f32 y0, f32 x1, f32 y1, char *title, char *sub, s32 icon, s32 on, f32 big) {
    f32 ty = (y0 + y1) * 0.5f;
    if (on) {
        f32 p[16];
        Td_Chamfer(p, x0 - 10.0f, y0 - 10.0f, x1 + 10.0f, y1 + 10.0f, 34.0f);
        Td_Poly(p, 8, Td_Rgba(255, 210, 90, 90), Td_Rgba(255, 210, 90, 90));
    }
    Td_Window(x0, y0, x1, y1, NULL);
    if (on) {
        f32 p[16];
        Td_Chamfer(p, x0, y0, x1, y1, 30.0f);
        Td_Outline(p, 8, 6.0f, TD_RGB(255, 214, 90));
    }
    Td_Capsule(x0 + 130.0f, ty, 62.0f, icon);
    Td_Words(x0 + 250.0f, ty - 34.0f, title, TD_B, big, on ? TD_GOLD_FLAT : TD_GREEN, 0, x1 - x0 - 290.0f, 0);
    Td_Words(x0 + 254.0f, ty + 50.0f, sub, TD_C, 36.0f, TD_SKY(255), 0, x1 - x0 - 290.0f, 0);
}

static void Td_Radar(f32 cx, f32 cy, f32 h) {
    s32 f = (sTb->frames * 5 / 24) % TB_RADAR_FRAMES;
    f32 w = h * 549.0f / 618.0f, u = 1.0f / (f32)TB_RADAR_COLS, v = 248.0f / 2728.0f;
    f32 cu = (f32)(f % TB_RADAR_COLS) * u, cv = (f32)(f / TB_RADAR_COLS) * v;

    Td_Disc(cx, cy + h * 0.05f, h * 0.55f, Td_Rgba(80, 255, 120, 90), Td_Rgba(80, 255, 120, 0));
    Td_Pic(TBO_RADAR, cx - w * 0.5f, cy - h * 0.5f, cx + w * 0.5f, cy + h * 0.5f, cu, cv, cu + u, cv + v, 0x80);
}

static void Td_Keypad(f32 x0, f32 y0, s32 rows, char (*keys)[KEY_COLS + 1], const TbKeyBtn *b, s32 nb, f32 kw, f32 kh, f32 gap, f32 size, s32 skipRow) {
    char one[2] = {0, 0};
    s32 r, c, k;
    f32 by = y0 + (f32)rows * (kh + gap) + 6.0f;

    for (r = 0; r < rows; r++) {
        for (c = 0; c < KEY_COLS; c++) {
            f32 x = x0 + (f32)c * (kw + gap), y = y0 + (f32)r * (kh + gap);
            if (keys[r][c] == ' ') continue;
            one[0] = keys[r][c];
            Td_Key(x, y, x + kw, y + kh, one, r == sTb->keyRow && c == sTb->keyCol, size, 1);
        }
    }
    for (k = 0; k < nb; k++) {
        f32 x = x0 + (f32)b[k].c0 * (kw + gap), xe = x0 + (f32)b[k].c1 * (kw + gap) + kw;
        f32 y = by + (f32)b[k].row * (kh + gap);
        s32 on = sTb->keyRow == rows + b[k].row && sTb->keyCol >= b[k].c0 && sTb->keyCol <= b[k].c1;
        if (b[k].row == skipRow) continue;
        Td_Key(x, y, xe, y + kh, b[k].label, on, size * 0.8f, 0);
    }
}

/* the champion or a player's plate (the rival found) */
static void Td_Plate(f32 x0, f32 y0, f32 x1, f32 y1, char *tag, char *name, char *sub, u32 col) {
    Td_Window(x0, y0, x1, y1, NULL);
    Td_Disc(x0 + 120.0f, y0 + 120.0f, 80.0f, TD_RGB(255, 220, 120), TD_RGB(255, 220, 120));
    Td_Disc(x0 + 120.0f, y0 + 120.0f, 70.0f, col, col);
    Td_Words(x0 + 120.0f, y0 + 122.0f, tag, TD_B, 84.0f, Td_Ink(TD_RGB(255, 255, 255), TD_RGB(220, 230, 255), TD_RGB(10, 10, 40)), 1, 0.0f, 1);
    Td_Words(x0 + 240.0f, y0 + 100.0f, name, TD_B, 86.0f, TD_WHITE, 0, x1 - x0 - 280.0f, 1);
    Td_Words(x0 + 244.0f, y0 + 170.0f, sub, TD_C, 34.0f, TD_SKY(255), 0, x1 - x0 - 280.0f, 1);
}

/* ------------------------------------------------------------------------------------------------ the hub */

/* ---------------------------------------------------------------------------- the main screen, its new look
   The approved preview (previas-bt4/online-bt4/01-principal: the Tag Team's new screen look): the
   meadow (hub_bg), Trunks large beside the menu from his thighs up (his film, trunks.mpg), the BT4 ONLINE seal, the
   seven modes as navy glass rows with their badges and the chosen one on a gold plate that glides, under it the
   chosen mode's facts as chips, and the buttons' prompts along the foot. The pictures are port/tools/tbo_hub_art.py's
   (the previews' own drawing), the letters the game's own (Bangers, Chakra Petch), in the chosen language. */
static const char *const sTdHubChips[HUB_COUNT][2] = {
    {"1 VS 1 OR TEAMS", "RIVAL NEAR YOU"}, {"ANDROID VS PC - QUICK", "ROOMS & LOBBIES"},
    {"WEEKLY SEASON", "MEDALS AND TROPHIES"}, {"YOU ARE THE HOST", "6-LETTER CODE"},
    {"CODE OR ADDRESS", NULL}, {"PLAYERS AND CPU", "SIMULTANEOUS BATTLES"},
    {"BRACKET", "2 TO 8 PLAYERS"}, {"PLAYER CARD", "LEADERBOARD"}};

static void Td_HubFoot(void) {
    f32 x = 2712.0f - 70.0f, py = 1170.0f;
    s32 k;

    Ps_Quad(Td_X(0.0f), Td_Y(1095.0f), Td_X(2712.0f), Td_Y(1095.0f), Td_X(0.0f), Td_Y(1220.0f), Td_X(2712.0f), Td_Y(1220.0f),
            Td_Rgba(14, 5, 8, 0), Td_Rgba(14, 5, 8, 0), Td_Rgba(14, 5, 8, 228), Td_Rgba(14, 5, 8, 228));
    for (k = Ps_PromptCount() - 1; k >= 0; k--) {
        char *lab = Ps_PromptLabel(k);
        s32 id = Ps_ButtonPic(Ps_PromptKind(k));
        f32 tw = Td_WordsW(lab, TD_C, 40.0f), bw = 64.0f * Ps_PicW(id) / Ps_PicH(id);

        Td_Words(x, py, lab, TD_C, 40.0f, TD_TEXT_EDGE(255, 248, 242), 2, 0.0f, 0);
        x -= tw + 16.0f;
        Ps_Icon(id, Td_X(x - bw * 0.5f), Td_Y(py), Td_Ht(64.0f), 0x80);
        x -= bw + 44.0f;
    }
}

static void Td_Panel(f32 x0, f32 y0, f32 x1, f32 y1, s32 gold, char *title);

static void Td_Hub(s32 live) {
    f32 in = Tb_In(0), slide = (1.0f - in) * -700.0f;
    f32 warp = sTb->warp > 0 ? (f32)sTb->warp / (f32)TB_WARP_FRAMES : 0.0f;
    f32 x0 = 80.0f + slide, y0 = 252.0f, rowh = 96.0f, step = 108.0f, wide = 1060.0f;
    f32 target = (f32)sTb->hubCur, gy, cx;
    s32 online = getenv("BT4_RENDER_TEST") ? -1 : Port_OnlinePresence(1), i;
    static char line[64];

    (void)live;
    if (!sTb->tmInit) {
        sTb->tmInit = 1;
        sTb->tmRow = target;
    }
    sTb->tmRow += (target - sTb->tmRow) * 0.35f;
    /* Planet Vegeta animated backdrop, subtle left glass shade for crisp legibility, and Bardock standing right beside the menu */
    Td_Pic(TBO_HUB_BG, 0.0f, 0.0f, 2712.0f, 1220.0f, 0.0f, 0.0f, 1.0f, 1.0f, 0x80);
    Ps_Quad(Td_X(0.0f), 0.0f, Td_X(1060.0f), 0.0f, Td_X(0.0f), 448.0f, Td_X(1060.0f), 448.0f, Td_Rgba(16, 6, 10, 206), Td_Rgba(16, 6, 10, 96),
            Td_Rgba(16, 6, 10, 218), Td_Rgba(16, 6, 10, 104));
    Ps_Quad(Td_X(1060.0f), 0.0f, Td_X(1480.0f), 0.0f, Td_X(1060.0f), 448.0f, Td_X(1480.0f), 448.0f, Td_Rgba(16, 6, 10, 96), Td_Rgba(16, 6, 10, 0),
            Td_Rgba(16, 6, 10, 104), Td_Rgba(16, 6, 10, 0));
    /* Bardock (672 x 912, aspect 0.7368): full hair cleanly framed on the right beside the menu */
    {
        f32 bx = 1600.0f - slide * 0.25f;
        Td_Pic(TBO_TRUNKS, bx, 24.0f, bx + 882.0f, 24.0f + 1196.0f, 0.0f, 0.0f, 1.0f, 1.0f, (s32)(0x80 * in));
        /* Clean compact speech bubble for Bardock (dynamic per hovered option, or server alert) */
        {
            static char *bardockSay[HUB_COUNT] = {
                "Find a rival fast and fight!",
                "Mobile vs PC on the dedicated CrossPlay server!",
                "Climb the weekly ranks for trophies.",
                "Set your own rules and open a room.",
                "Got a room code? Jump right in!",
                "Team up in 2v2, 5v5 or Free for All.",
                "Enter the bracket and claim the belt.",
                "Check your record, medals and code."
            };
            static char lines[3][160];
            char *msg = sTb->say > 0 ? sTb->sayLine : Tb_Fmt(bardockSay[sTb->hubCur >= 0 && sTb->hubCur < HUB_COUNT ? sTb->hubCur : 0]);
            f32 b0 = 1236.0f - slide * 0.2f, b1 = 1796.0f - slide * 0.2f, by0 = 76.0f, by1 = 176.0f;
            s32 n;

            Td_Panel(b0, by0, b1, by1, 1, NULL);
            Td_Tri(b1 - 72.0f, by1 - 2.0f, b1 - 26.0f, by1 - 2.0f, b1 + 8.0f, by1 + 32.0f, TD_RGB(255, 198, 64));
            Td_Tri(b1 - 68.0f, by1 - 6.0f, b1 - 30.0f, by1 - 6.0f, b1 + 2.0f, by1 + 24.0f, Td_Rgba(26, 12, 16, 240));
            n = Td_Wrap(msg, lines, 24.0f, b1 - b0 - 52.0f);
            if (n > 2) n = 2;
            if (n == 1) {
                Td_Words(b0 + 28.0f, (by0 + by1) * 0.5f, lines[0], TD_C, 24.0f, TD_TEXT(248, 234, 224), 0, b1 - b0 - 52.0f, 1);
            } else {
                Td_Words(b0 + 28.0f, by0 + 36.0f, lines[0], TD_C, 23.0f, TD_TEXT(248, 234, 224), 0, b1 - b0 - 52.0f, 1);
                Td_Words(b0 + 28.0f, by0 + 68.0f, lines[1], TD_C, 23.0f, TD_TEXT(248, 234, 224), 0, b1 - b0 - 52.0f, 1);
            }
        }
    }
    /* the seal, and the fighters online beside it */
    Td_Pic(TBO_HUB_LOGO, x0 - 20.0f, 30.0f, x0 + 680.0f, 230.0f, 0.0f, 0.0f, 1.0f, 1.0f, 0x80);
    Ps_Copy(line, (char *)PortOnline_Text("Fighters online: "), sizeof(line));
    if (online < 0) {
        Ps_Cat(line, "...", sizeof(line));
    } else {
        static char n[16];
        sprintf(n, "%d", online);
        Ps_Cat(line, n, sizeof(line));
    }
    {
        f32 w = Td_WordsW(line, TD_C, 28.0f) + 84.0f, cx0 = x0 + 700.0f;
        Td_Three(TBO_HUB_CHIP, cx0 - 12.0f, 110.0f - 40.0f, cx0 + w + 12.0f, 110.0f + 40.0f, 40.0f, 40.0f, 0x80);
        Td_Disc(cx0 + 34.0f, 110.0f, 10.0f, TD_RGB(80, 255, 130), TD_RGB(80, 255, 130));
        Td_Words(cx0 + 58.0f, 110.0f, line, TD_C, 28.0f, TD_TEXT_EDGE(236, 255, 236), 0, 0.0f, 1);
    }
    /* the rows: smoked obsidian glass, the amber-gold plate gliding to the chosen one, the badges and the names */
    for (i = 0; i < HUB_COUNT; i++) {
        f32 y = y0 + (f32)i * step;
        Td_Three(TBO_HUB_ROW, x0 - 40.0f, y - 40.0f, x0 + wide + 40.0f, y + rowh + 40.0f, 96.0f, 96.0f, 0x80);
    }
    gy = y0 + sTb->tmRow * step;
    Td_Three(TBO_HUB_ROW_ON, x0 - 40.0f, gy - 40.0f, x0 + wide + 50.0f + 40.0f, gy + rowh + 40.0f, 96.0f, 96.0f, 0x80);
    for (i = 0; i < HUB_COUNT; i++) {
        static const s32 kHubIcon[HUB_COUNT] = {0, 3, 1, 2, 3, 4, 5, 6};
        f32 y = y0 + (f32)i * step, cy = y + rowh * 0.5f;
        s32 on = i == sTb->hubCur && fabsf(sTb->tmRow - (f32)i) < 0.5f;
        f32 u0 = (f32)kHubIcon[i] / 7.0f, u1 = (f32)(kHubIcon[i] + 1) / 7.0f;

        if (i == HUB_CROSSPLAY && !on) {
            Ps_Quad(Td_X(x0), Td_Y(y + 6.0f), Td_X(x0 + 8.0f), Td_Y(y + 6.0f), Td_X(x0), Td_Y(y + rowh - 6.0f), Td_X(x0 + 8.0f), Td_Y(y + rowh - 6.0f),
                    TD_RGB(64, 224, 255), TD_RGB(64, 224, 255), TD_RGB(255, 198, 64), TD_RGB(255, 198, 64));
        }
        Td_Pic(TBO_HUB_ICONS, x0, y, x0 + rowh, y + rowh, u0, on ? 0.5f : 0.0f, u1, on ? 1.0f : 0.5f, 0x80);
        Td_Words(x0 + rowh + 30.0f, cy + 2.0f, sTbHubName[i], TD_B, on ? 62.0f : 56.0f,
                 on ? TD_DARK_FLAT : (i == HUB_CROSSPLAY ? Td_Ink(TD_RGB(120, 240, 255), TD_RGB(255, 220, 120), TD_NONE) : TD_GREEN),
                 0, wide - rowh - 140.0f, 0);
        if (on) {
            cx = x0 + wide + 50.0f - 52.0f;
            Td_Tri(cx - 14.0f, cy - 20.0f, cx + 14.0f, cy, cx - 14.0f, cy + 20.0f, TD_RGB(24, 10, 12));
        }
    }
    /* the chosen mode's facts */
    {
        f32 x = x0, cy = y0 + (f32)HUB_COUNT * step + 18.0f;
        for (i = 0; i < 2; i++) {
            const char *t = sTdHubChips[sTb->hubCur][i];
            static char chip[2][64];
            f32 w;
            if (t == NULL) {
                break;
            }
            Ps_Copy(chip[i], (char *)PortOnline_Text(t), sizeof(chip[i]));
            w = Td_WordsW(chip[i], TD_C, 28.0f) + 44.0f;
            Td_Three(TBO_HUB_CHIP, x - 12.0f, cy - 40.0f, x + w + 12.0f, cy + 40.0f, 40.0f, 40.0f, 0x80);
            Td_Words(x + w * 0.5f, cy, chip[i], TD_C, 28.0f, TD_TEXT_EDGE(255, 244, 232), 1, 0.0f, 1);
            x += w + 14.0f;
        }
    }
    Td_HubFoot();
    if (warp > 0.72f) {
        u32 c = Ps_Rgba(0xFF, 0xF0, 0xDC, (s32)(0x80 * (warp - 0.72f) / 0.28f));
        Ps_Rect(Ps_Left(), 0.0f, 512.0f - Ps_Left(), 448.0f, c, c);
    }
}

/* ------------------------------------------------------------------------- the inner pages, as the templates
   The approved templates of the inner screens (previas-bt4/online-bt4/online_bt4.py, 02..10, the places and sizes
   below are theirs): the small BT4 ONLINE seal, the path under it, the screen's name on a gold tab; navy glass windows
   (the screen's main one with a gold edge), their titles in gold; light cells inside them; the chosen item a gold
   plate; the buttons' prompts along the foot, on its shade. A page that shows its guide line itself (in a window of
   its own) says so (sTdOwnCaption), the others have it at the foot's left. */
#define TD_GOLDC Td_Ink(TD_RGB(255, 232, 138), TD_RGB(248, 184, 54), TD_NONE) /* warm amber-gold panel titles */
#define TD_SOFT TD_TEXT(226, 202, 190)                                       /* warm muted secondary text */
#define TD_PALE TD_TEXT(248, 234, 224)                                       /* crisp warm ivory body text */
#define TD_NAVY TD_TEXT(24, 10, 12)                                          /* deep obsidian ink on gold */
#define TD_NAVY2 TD_TEXT(54, 24, 22)
enum { TD_IC_FFA, TD_IC_CUP, TD_IC_TEAM, TD_IC_ONLINE, TD_IC_TT, TD_IC_GAUNTLET, TD_IC_PERSON }; /* hub_icons, in order */
static s32 sTdOwnCaption;

/* the seal, the path (crumb: "ONLINE ›" and further), the name on its gold tab (x 80, y 210, 104 tall, its end slanted) */
static void Td_Head(char *title, char *crumb) {
    static char path[96];
    f32 s = 0.72f, fs = 70.0f, w, p[8];

    /* hub_logo: its pill at (20, 20)..(660, 140) of the picture, here at (80, 50) and 0.72 as large; its line left out */
    Td_Pic(TBO_HUB_LOGO, 80.0f - 20.0f * s, 50.0f - 20.0f * s, 80.0f + 680.0f * s, 50.0f + 140.0f * s, 0.0f, 0.0f, 1.0f, 0.8f, 0x80);
    Ps_Copy(path, (char *)PortOnline_Text("ONLINE"), sizeof(path));
    Ps_Cat(path, "  \xE2\x80\xBA", sizeof(path));
    if (crumb != NULL && crumb[0] != 0) {
        Ps_Cat(path, "  ", sizeof(path));
        Ps_Cat(path, (char *)PortOnline_Text(crumb), sizeof(path));
        Ps_Cat(path, "  \xE2\x80\xBA", sizeof(path));
    }
    Td_Words(84.0f, 170.0f, path, TD_C, 30.0f, TD_TEXT_EDGE(246, 214, 192), 0, 0.0f, 1);
    w = Td_WordsW(title, TD_B, fs);
    if (w > 1300.0f) {
        fs *= 1300.0f / w;
        w = 1300.0f;
    }
    w += 90.0f;
    p[0] = 80.0f + 8.0f; p[1] = 210.0f + 14.0f; p[2] = 80.0f + w + 8.0f; p[3] = 210.0f + 14.0f; /* its shadow */
    p[4] = 80.0f + w - 36.0f + 8.0f; p[5] = 314.0f + 14.0f; p[6] = 80.0f + 8.0f; p[7] = 314.0f + 14.0f;
    Td_Poly(p, 4, Td_Rgba(0, 0, 0, 105), Td_Rgba(0, 0, 0, 105));
    p[0] = 80.0f; p[1] = 210.0f; p[2] = 80.0f + w; p[3] = 210.0f; p[4] = 80.0f + w - 36.0f; p[5] = 314.0f; p[6] = 80.0f; p[7] = 314.0f;
    Td_Poly(p, 4, TD_RGB(255, 240, 176), TD_RGB(216, 122, 22));
    Td_Outline(p, 4, 3.0f, TD_RGB(255, 248, 222));
    Td_Words(114.0f, 264.0f, title, TD_B, fs, TD_DARK_FLAT, 0, 0.0f, 0);
}

/* the foot: its shade, the buttons' prompts from the right (the templates' bottom_bar), the guide line at the left */
static void Td_PageFoot(char *caption) {
    f32 x = 2712.0f - 70.0f, py = 1170.0f;
    s32 k;

    Ps_Quad(Td_X(0.0f), Td_Y(1095.0f), Td_X(2712.0f), Td_Y(1095.0f), Td_X(0.0f), Td_Y(1220.0f), Td_X(2712.0f), Td_Y(1220.0f),
            Td_Rgba(14, 5, 8, 0), Td_Rgba(14, 5, 8, 0), Td_Rgba(14, 5, 8, 228), Td_Rgba(14, 5, 8, 228));
    for (k = Ps_PromptCount() - 1; k >= 0; k--) {
        char *lab = Ps_PromptLabel(k);
        s32 id = Ps_ButtonPic(Ps_PromptKind(k));
        f32 tw = Td_WordsW(lab, TD_C, 38.0f), bw = 64.0f * Ps_PicW(id) / Ps_PicH(id);

        Td_Words(x, py, lab, TD_C, 38.0f, TD_TEXT_EDGE(255, 248, 242), 2, 0.0f, 0);
        x -= tw + 16.0f;
        Ps_Icon(id, Td_X(x - bw * 0.5f), Td_Y(py), Td_Ht(64.0f), 0x80);
        x -= bw + 44.0f;
    }
    /* the guide line: after the app's microphone button (bottom left), before its "Show controls" button (the middle of
       the foot, about 1160 to 1540) and the prompts; in two lines when it is long */
    if (caption != NULL && caption[0] != 0) {
        static char lines[3][160];
        f32 room = (x - 60.0f < 1130.0f ? x - 60.0f : 1130.0f) - 110.0f;
        s32 n = Td_Wrap(caption, lines, 28.0f, room), k;
        if (n > 2) n = 2;
        for (k = 0; k < n; k++) {
            Td_Words(110.0f, n == 1 ? py : py - 22.0f + 44.0f * (f32)k, lines[k], TD_C, 28.0f, TD_TEXT_EDGE(246, 232, 220), 0, room, 1);
        }
    }
}

/* a window: navy glass, the gold edge on the screen's main one; its title gold at its top left (NULL none) */
static void Td_Panel(f32 x0, f32 y0, f32 x1, f32 y1, s32 gold, char *title) {
    Td_Nine(gold ? TBO_TD_WIN_GOLD : TBO_TD_WIN, x0, y0, x1, y1, 24.0f, 88.0f, 0x80);
    if (title != NULL && title[0] != 0) {
        Td_Words(x0 + 50.0f, y0 + 62.0f, title, TD_B, 50.0f, TD_GOLDC, 0, x1 - x0 - 100.0f, 0);
    }
}
/* a light cell inside a window, a white tile with a gold edge (`alpha` 0x80 whole, less: an empty one), a card */
static void Td_Cell(f32 x0, f32 y0, f32 x1, f32 y1) {
    Td_Nine(TBO_TD_CELL, x0, y0, x1, y1, 2.0f, 30.0f, 0x80);
}
static void Td_Tile(f32 x0, f32 y0, f32 x1, f32 y1, s32 alpha) {
    Td_Nine(TBO_TD_TILE, x0, y0, x1, y1, 2.0f, 26.0f, alpha);
}
static void Td_BigCard(f32 x0, f32 y0, f32 x1, f32 y1, s32 lit) {
    Td_Nine(lit ? TBO_TD_CARD_ON : TBO_TD_WIN, x0, y0, x1, y1, 24.0f, 88.0f, 0x80);
}
/* a mode's round badge (hub_icons: its disc 45 of the cell's 56 unlit, 47 lit), `r` the disc's */
static void Td_Badge(s32 icon, f32 cx, f32 cy, f32 r, s32 lit) {
    f32 h = r * 56.0f / (lit ? 47.0f : 45.0f), u0 = (f32)icon / 7.0f;
    Td_Pic(TBO_HUB_ICONS, cx - h, cy - h, cx + h, cy + h, u0, lit ? 0.5f : 0.0f, u0 + 1.0f / 7.0f, lit ? 1.0f : 0.5f, 0x80);
}
/* a row as the main screen's (the templates' row()): glass or the gold plate, its badge, its name, ▶ on the chosen */
static void Td_Row(f32 x0, f32 y0, f32 x1, f32 y1, s32 lit, char *name, s32 icon, f32 size) {
    f32 rh = y1 - y0, pad = 40.0f * rh / 112.0f, cy = (y0 + y1) * 0.5f;

    Td_Three(lit ? TBO_HUB_ROW_ON : TBO_HUB_ROW, x0 - pad, y0 - pad, x1 + pad, y1 + pad, 96.0f, 96.0f, 0x80);
    if (icon >= 0) {
        Td_Badge(icon, x0 + rh * 0.5f, cy, rh * 0.5f - (lit ? 9.0f : 11.0f), lit);
    }
    Td_Words(x0 + (icon >= 0 ? rh + 30.0f : 50.0f), cy + 2.0f, name, TD_B, lit ? size : size - 6.0f,
             lit ? TD_DARK_FLAT : TD_GREEN, 0, x1 - x0 - rh - 120.0f, 0);
    if (lit) {
        f32 ax = x1 - 46.0f;
        Td_Tri(ax - 16.0f, cy - 20.0f, ax + 12.0f, cy, ax - 16.0f, cy + 20.0f, TD_RGB(24, 10, 12));
    }
}
/* a setting's row (the templates' Create Room): its name at the left, its value between ◀ ▶ at the right */
static void Td_SetRow(f32 x0, f32 y0, f32 x1, f32 y1, s32 lit, char *label, char *value, s32 arrows, s32 raw) {
    f32 rh = y1 - y0, pad = 40.0f * rh / 112.0f, cy = (y0 + y1) * 0.5f, vw = 0.0f;

    Td_Three(lit ? TBO_HUB_ROW_ON : TBO_HUB_ROW, x0 - pad, y0 - pad, x1 + pad, y1 + pad, 96.0f, 96.0f, 0x80);
    if (value != NULL && value[0] != 0) {
        TdInk ink = lit ? TD_NAVY : TD_TEXT(250, 212, 80);
        f32 vx = x1 - 50.0f;
        if (arrows) {
            Td_Words(vx, cy, "\xE2\x96\xB6", TD_C, 30.0f, ink, 2, 0.0f, 1);
            vx -= 30.0f + 34.0f;
        }
        if (raw) PortOnline_Raw(1);
        vw = Td_WordsW(value, TD_C, 40.0f);
        if (raw) PortOnline_Raw(0);
        if (vw > (x1 - x0) * 0.45f) vw = (x1 - x0) * 0.45f;
        Td_Words(vx, cy, value, TD_C, 40.0f, ink, 2, vw, raw);
        vx -= vw + 34.0f;
        if (arrows) {
            Td_Words(vx, cy, "\xE2\x97\x80", TD_C, 30.0f, ink, 2, 0.0f, 1);
            vx -= 30.0f;
        }
        vw = x1 - vx;
    }
    Td_Words(x0 + 50.0f, cy, label, TD_C, 42.0f, lit ? TD_NAVY : TD_TEXT_EDGE(255, 255, 255), 0, x1 - x0 - vw - 100.0f, 0);
}
/* a ring of `w` pixels, its middle cx, cy and radius r */
static void Td_Ring(f32 cx, f32 cy, f32 r, f32 w, u32 c) {
    s32 k;
    for (k = 0; k < 64; k++) {
        f32 a0 = (f32)k * 0.0981748f, a1 = (f32)(k + 1) * 0.0981748f;
        f32 ri = r - w * 0.5f, ro = r + w * 0.5f;
        Ps_Quad(Td_X(cx + cosf(a0) * ri), Td_Y(cy + sinf(a0) * ri), Td_X(cx + cosf(a0) * ro), Td_Y(cy + sinf(a0) * ro), Td_X(cx + cosf(a1) * ri),
                Td_Y(cy + sinf(a1) * ri), Td_X(cx + cosf(a1) * ro), Td_Y(cy + sinf(a1) * ro), c, c, c, c);
    }
}
/* a slice of a disc from angle a0 to a1 (degrees, 0 to the right, clockwise as the screen goes) */
static void Td_Slice(f32 cx, f32 cy, f32 r, f32 a0, f32 a1, u32 c) {
    s32 k, n = (s32)((a1 - a0) / 4.0f) + 1;
    for (k = 0; k < n; k++) {
        f32 b0 = (a0 + (a1 - a0) * (f32)k / (f32)n) * 0.0174533f, b1 = (a0 + (a1 - a0) * (f32)(k + 1) / (f32)n) * 0.0174533f;
        Td_Tri(cx, cy, cx + cosf(b0) * r, cy + sinf(b0) * r, cx + cosf(b1) * r, cy + sinf(b1) * r, c);
    }
}
/* the guide line in a window's lines, `size` its letters, at most `n` lines from y, `step` apart */
static void Td_Guide(char *text, f32 x, f32 y, f32 room, f32 size, f32 step, s32 n) {
    static char lines[3][160];
    s32 count = Td_Wrap(text, lines, size, room), k;
    if (count > n) count = n;
    for (k = 0; k < count; k++) {
        Td_Words(x, y + step * (f32)k, lines[k], TD_C, size, TD_PALE, 0, room, 1);
    }
    sTdOwnCaption = 1;
}

/* ------------------------------------------------------------------------------------------------ the pages */

static void Td_Page(char *title, s32 gohan, s32 dim) {
    s32 body = sTdBody;

    sTdBody = 0; /* (the backdrop and the head where the templates have them, whatever the page's layout) */
    Td_Back(dim);
    (void)gohan; /* (the template's pages have no fighter: Future Gohan is no longer drawn on them) */
    Td_Head(title, NULL);
    sTdBody = body;
}

static void Td_Trophy(f32 cx, f32 cy, f32 s, s32 kind);
static void Td_Medal(f32 cx, f32 cy, f32 s, s32 kind);
static void Td_Ranked(void) {
    static char line[96];
    Bt4RankedView rv = {0};
    s32 i;

    if (!getenv("BT4_RENDER_TEST")) {
        Port_RankedView(&rv);
    }
#ifdef __ANDROID__
    else { /* (the picture of the table for a review: five made-up rows) */
        static char *names[5] = {"Kakarotto", "Principe", "Namekuseijin", "TrunksBR", "Lawliet"};
        static const s32 rating[5] = {1248, 1192, 1131, 1088, 1064};
        rv.count = 5; rv.pages = 3; rv.topState = 1;
        for (i = 0; i < 5; i++) {
            Ps_Copy(rv.top[i].name, names[i], sizeof(rv.top[i].name));
            rv.top[i].rating = rating[i];
        }
    }
#endif
    Td_Page(sTbTitle[TB_RANKED], 1, 0);
#ifdef __ANDROID__
    if (sTb->rankedPage == 0) { /* the template (03): the season's card, the actions on the right, the week's top 3 */
        static char season[64], ends[96], pts[32], place[64], cell[3][16], race[128];
        static char *cellName[3] = {"Wins", "Losses", "Rank"};
        static const s32 icon[3] = {TD_IC_FFA, TD_IC_CUP, TD_IC_GAUNTLET};
        Bt4ProfileStats st;

        memset(&st, 0, sizeof(st));
        if (!getenv("BT4_RENDER_TEST")) {
            Bt4Profile_Stats(&st);
        } else {
            st.state = 1; st.seasonNumber = 3; st.hoursLeft = 52; st.rating = 1128; st.rwins = 24; st.rlosses = 11; st.rank = 37; st.players = 120;
            st.rated = 4; st.opponents = 2;
        }
        Td_Panel(80.0f, 380.0f, 1180.0f, 1040.0f, 1, NULL);
        if (st.seasonNumber > 0) sprintf(season, Tb_Fmt("SEASON %d  \xC2\xB7  WEEKLY"), st.seasonNumber);
        else Ps_Copy(season, (char *)PortOnline_Text("WEEKLY SEASON"), sizeof(season));
        Td_Words(130.0f, 440.0f, season, TD_B, 46.0f, TD_GOLDC, 0, 1000.0f, 1);
        if (st.state == 1) sprintf(ends, Tb_Fmt("Week ends Monday 00:00 (UTC-3): %dh left"), st.hoursLeft);
        else Ps_Copy(ends, Tb_Fmt("Week ends Monday 00:00 (UTC-3)"), sizeof(ends));
        Td_Words(130.0f, 494.0f, ends, TD_C, 28.0f, TD_SOFT, 0, 1000.0f, 1);
        if (st.state == 1) sprintf(pts, "%d", st.rating > 0 ? st.rating : rv.rating);
        else Ps_Copy(pts, "...", sizeof(pts));
        Td_Words(130.0f, 640.0f, pts, TD_B, 150.0f, Td_Ink(TD_RGB(255, 248, 210), TD_RGB(214, 146, 28), TD_RGB(60, 30, 0)), 0, 500.0f, 1);
        Td_Words(650.0f, 620.0f, "POINTS", TD_B, 44.0f, TD_WHITE, 0, 480.0f, 0);
        if (st.state == 1 && st.rank > 0) sprintf(place, Tb_Fmt("#%d of %d this week"), st.rank, st.players);
        else Ps_Copy(place, (char *)PortOnline_Text(st.state == 1 ? "Not ranked this week" : st.state < 0 ? "Ranked service unavailable" : "Loading Ranked status..."),
                     sizeof(place));
        Td_Words(650.0f, 672.0f, place, TD_C, 30.0f, TD_TEXT(120, 230, 150), 0, 500.0f, 1);
        if (st.state == 1) {
            sprintf(cell[0], "%d", st.rwins);
            sprintf(cell[1], "%d", st.rlosses);
            if (st.rank > 0) sprintf(cell[2], "#%d", st.rank);
            else Ps_Copy(cell[2], "-", sizeof(cell[2]));
        } else {
            for (i = 0; i < 3; i++) Ps_Copy(cell[i], "-", sizeof(cell[i]));
        }
        for (i = 0; i < 3; i++) {
            f32 x = 130.0f + 340.0f * (f32)i;
            Td_Cell(x, 760.0f, x + 310.0f, 900.0f);
            Td_Words(x + 155.0f, 810.0f, cell[i], TD_B, 56.0f, TD_WHITE, 1, 280.0f, 1);
            Td_Words(x + 155.0f, 870.0f, cellName[i], TD_C, 28.0f, TD_SOFT, 1, 280.0f, 0);
        }
        Ps_Copy(race, (char *)PortOnline_Text("Trophy race"), sizeof(race));
        Ps_Cat(race, ": ", sizeof(race));
        if (st.state == 1 && st.eligible) {
            Ps_Cat(race, (char *)PortOnline_Text("QUALIFIED"), sizeof(race));
        } else if (st.state == 1) {
            static char n[64];
            sprintf(n, Tb_Fmt("%d/5 battles, %d/3 rivals"), st.rated < 5 ? st.rated : 5, st.opponents < 3 ? st.opponents : 3);
            Ps_Cat(race, n, sizeof(race));
        } else {
            Ps_Copy(race, (char *)PortOnline_Text("Top 3 of the week win trophies"), sizeof(race));
        }
        Td_Words(130.0f, 980.0f, race, TD_C, 28.0f, TD_PALE, 0, 1000.0f, 1);
        /* the actions */
        for (i = 0; i < 3; i++) {
            f32 y = 380.0f + 125.0f * (f32)i;
            Td_Row(1260.0f, y, 2630.0f, y + 110.0f, i == sTb->rankedCur, sTbRankedActions[i], icon[i], 58.0f);
        }
        /* the week's first three */
        Td_Panel(1260.0f, 775.0f, 2630.0f, 1040.0f, 0, "TOP OF THE WEEK");
        {
            static Bt4RankedEntry top[10];
            s32 n = getenv("BT4_RENDER_TEST") ? rv.count : Port_RankedTopTen(top);
            if (getenv("BT4_RENDER_TEST")) {
                for (i = 0; i < n && i < 5; i++) top[i] = rv.top[i];
            }
            for (i = 0; i < n && i < 3; i++) {
                static char num[3][8], score[3][16];
                f32 y = 880.0f + 54.0f * (f32)i;
                sprintf(num[i], "%d", i + 1);
                sprintf(score[i], "%d", top[i].rating);
                Td_Words(1310.0f, y, num[i], TD_B, 38.0f, TD_GOLDC, 0, 0.0f, 1);
                Td_Words(1380.0f, y, top[i].name, TD_C, 36.0f, TD_WHITE, 0, 1000.0f, 1);
                Td_Words(2580.0f, y, score[i], TD_C, 34.0f, TD_SOFT, 2, 0.0f, 1);
            }
            if (n <= 0) {
                Td_Words(1310.0f, 930.0f, n == -2 ? "Loading Global Top..." : n == -1 ? "Global Top unavailable" : "No ranking published yet.",
                         TD_C, 34.0f, TD_SOFT, 0, 1270.0f, 0);
            }
        }
        return;
    }
#endif
    if (sTb->rankedPage == 0) {
#ifdef __ANDROID__
        static char *hint[3] = {"ONE ON ONE, 240 SECONDS", "THE BEST OF THE WEEK", "POINTS, MEDALS, TROPHIES"};
#else
        static char *hint[3] = {"ONE ON ONE OR NATIVE TEAMS", "THE BEST OF THE WEEK", "POINTS, SEASONS, RESETS"};
#endif
        f32 cx = 1570.0f, cy = 520.0f, r = 190.0f, k;
        Td_Window(40.0f, 230.0f, 1100.0f, 920.0f, "SEASON MENU");
        for (i = 0; i < 3; i++) {
            f32 y = 310.0f + 190.0f * (f32)i;
            Td_Option(110.0f, y, 1040.0f, y + 150.0f, sTbRankedActions[i], NULL, 0, 1, i == sTb->rankedCur, i + 1, hint[i], 0);
        }
        Td_Window(1150.0f, 230.0f, 1990.0f, 920.0f, "COMPETITIVE SEASON");
        Td_Disc(cx, cy, r + 30.0f, Td_Rgba(255, 170, 60, 70), Td_Rgba(255, 170, 60, 0));
        Td_Disc(cx, cy, r, TD_RGB(255, 210, 120), TD_RGB(255, 210, 120));
        Td_Disc(cx, cy, r - 8.0f, TD_RGB(20, 14, 50), TD_RGB(20, 14, 50));
        for (k = 0.0f; k < 54.0f; k += 1.0f) { /* the season's ring: 270 degrees, the part reached orange */
            f32 a0 = (135.0f + 5.0f * k) * 0.0174533f, a1 = (135.0f + 5.0f * (k + 1.0f)) * 0.0174533f, ri = r - 46.0f, ro = r - 24.0f;
            f32 reach = rv.state == 1 ? (f32)(rv.rating > 2000 ? 2000 : rv.rating < 0 ? 0 : rv.rating) / 2000.0f * 54.0f : 0.0f;
            u32 c = k < reach ? TD_RGB(255, 150, 40) : TD_RGB(60, 50, 110);
            Ps_Quad(Td_X(cx + cosf(a0) * ri), Td_Y(cy + sinf(a0) * ri), Td_X(cx + cosf(a0) * ro), Td_Y(cy + sinf(a0) * ro), Td_X(cx + cosf(a1) * ri),
                    Td_Y(cy + sinf(a1) * ri), Td_X(cx + cosf(a1) * ro), Td_Y(cy + sinf(a1) * ro), c, c, c, c);
        }
        Td_Words(cx, cy - 70.0f, "RATING", TD_C, 34.0f, TD_SKY(255), 1, 0.0f, 0);
        if (rv.state == 1) {
            sprintf(line, "%d", rv.rating);
        } else {
            Ps_Copy(line, "...", sizeof(line));
        }
        Td_Words(cx, cy + 20.0f, line, TD_B, 150.0f, TD_GOLD, 1, 320.0f, 1);
        sprintf(line, Tb_Fmt("W %d  L %d"), rv.wins, rv.losses);
#ifdef __ANDROID__
        {   /* this week's medals, either side of the ring (the career's are in Profile) */
            static char num[2][16];
            Bt4ProfileStats ms;
            s32 m;
            memset(&ms, 0, sizeof(ms));
            if (!getenv("BT4_RENDER_TEST")) Bt4Profile_Stats(&ms);
            else { ms.state = 1; ms.seasonGold = 3; ms.seasonSilver = 1; }
            for (m = 0; m < 2; m++) {
                f32 mx = m == 0 ? 1245.0f : 1895.0f;
                Td_Medal(mx, cy + 40.0f, 0.62f, m);
                if (ms.state == 1) sprintf(num[m], "%d", m == 0 ? ms.seasonGold : ms.seasonSilver);
                else Ps_Copy(num[m], "-", sizeof(num[m]));
                Td_Words(mx, cy + 120.0f, num[m], TD_B, 60.0f, (m == 0 ? ms.seasonGold : ms.seasonSilver) > 0 ? TD_GOLD : TD_WHITE, 1, 170.0f, 1);
                Td_Words(mx, cy + 168.0f, "THIS WEEK", TD_C, 22.0f, TD_TEXT(190, 210, 240), 1, 170.0f, 0);
            }
        }
#endif
        Td_Words(cx, cy + 112.0f, rv.state == 1 ? line : rv.state < 0 ? "Ranked service unavailable" : "Loading Ranked status...", TD_C, 32.0f,
                 TD_TEXT(200, 200, 230), 1, 330.0f, rv.state == 1);
#ifdef __ANDROID__
        {   /* the trophy race: battles that moved points this week, and the rivals in them (profile service rules) */
            static char race[96];
            Bt4ProfileStats rs;
            memset(&rs, 0, sizeof(rs));
            if (!getenv("BT4_RENDER_TEST")) Bt4Profile_Stats(&rs);
            Td_Words(1220.0f, 760.0f, "Trophy race", TD_C, 38.0f, TD_SKY(255), 0, 300.0f, 0);
            if (rs.state == 1 && rs.eligible) {
                Td_Words(1930.0f, 760.0f, "QUALIFIED", TD_C, 38.0f, TD_TEXT(140, 255, 160), 2, 380.0f, 0);
            } else if (rs.state == 1) {
                sprintf(race, Tb_Fmt("%d/5 battles, %d/3 rivals"), rs.rated < 5 ? rs.rated : 5, rs.opponents < 3 ? rs.opponents : 3);
                Td_Words(1930.0f, 760.0f, race, TD_C, 34.0f, TD_TEXT(255, 230, 170), 2, 420.0f, 1);
            } else {
                Td_Words(1930.0f, 760.0f, "One on One", TD_C, 38.0f, TD_TEXT(255, 230, 170), 2, 380.0f, 0);
            }
        }
#else
        Td_Words(1220.0f, 760.0f, "Battle", TD_C, 38.0f, TD_SKY(255), 0, 300.0f, 0);
        Td_Words(1930.0f, 760.0f, "One on One", TD_C, 38.0f, TD_TEXT(255, 230, 170), 2, 380.0f, 0);
#endif
#ifdef __ANDROID__
        {   /* the weekly season of the profile service (gs/bt4_profile.c): when it ends, and last week's champion */
            static char ends[96], champ[96];
            Bt4ProfileStats st;
            memset(&st, 0, sizeof(st));
            if (!getenv("BT4_RENDER_TEST")) Bt4Profile_Stats(&st);
            if (st.state == 1 && st.rank > 0) {
                sprintf(line, "#%d", st.rank);
                Td_Words(cx, cy - 128.0f, line, TD_B, 50.0f, TD_WHITE, 1, 200.0f, 1);
            }
            if (st.state == 1) sprintf(ends, Tb_Fmt("Week ends Monday 00:00 (UTC-3): %dh left"), st.hoursLeft);
            else Ps_Copy(ends, Tb_Fmt("Week ends Monday 00:00 (UTC-3)"), sizeof(ends));
            Td_Words(1220.0f, 812.0f, ends, TD_C, 32.0f, TD_SKY(255), 0, 720.0f, 1);
            if (st.last[0][0]) {
                sprintf(champ, Tb_Fmt("Last week's champion: %s"), st.last[0]);
                Td_Trophy(1240.0f, 862.0f, 0.42f, 0);
                Td_Words(1280.0f, 860.0f, champ, TD_C, 32.0f, TD_TEXT(255, 230, 170), 0, 680.0f, 1);
            } else {
                Td_Words(1220.0f, 860.0f, "Top 3 of the week win trophies", TD_C, 32.0f, TD_TEXT(255, 230, 170), 0, 720.0f, 0);
            }
        }
#else
        Td_Words(1220.0f, 812.0f, "Weekly reset: Sunday 23:59", TD_C, 34.0f, TD_SKY(255), 0, 700.0f, 0);
        Td_Words(1220.0f, 860.0f, "Argentina time (UTC-3)", TD_C, 34.0f, TD_TEXT(255, 230, 170), 0, 700.0f, 0);
#endif
    } else if (sTb->rankedPage == 1) {
#ifdef __ANDROID__
        static const f32 col[5] = {1440.0f, 1600.0f, 1790.0f, 1950.0f, 2110.0f}; /* medals gold, silver; trophies */
        Td_Panel(80.0f, 344.0f, 2632.0f, 1064.0f, 1, "THIS WEEK'S RANKING");
        Td_Medal(col[0], 438.0f, 0.42f, 0);
        Td_Medal(col[1], 438.0f, 0.42f, 1);
        for (i = 0; i < 3; i++) Td_Trophy(col[2 + i], 442.0f, 0.42f, i);
#else
        Td_Panel(80.0f, 344.0f, 2632.0f, 1064.0f, 1, "GLOBAL TOP");
#endif
        Td_Words(154.0f, 438.0f, "#", TD_C, 30.0f, TD_SOFT, 1, 0.0f, 1);
        Td_Words(260.0f, 438.0f, "FIGHTER", TD_C, 30.0f, TD_SOFT, 0, 0.0f, 0);
        Td_Words(2568.0f, 438.0f, "POINTS", TD_C, 30.0f, TD_SOFT, 2, 0.0f, 0);
        Td_Rect(120.0f, 468.0f, 2592.0f, 472.0f, Td_Rgba(255, 214, 128, 70), Td_Rgba(255, 214, 128, 18));
        if (rv.count > 0) {
            for (i = 0; i < rv.count && i < 5; i++) {
                f32 y = 486.0f + 98.0f * (f32)i;
                s32 place = rv.page * 5 + i + 1;
                Td_Cell(120.0f, y, 2592.0f, y + 84.0f);
                if (place <= 3) {
                    Td_Rect(124.0f, y + 6.0f, 134.0f, y + 78.0f,
                            place == 1 ? TD_RGB(255, 214, 72) : place == 2 ? TD_RGB(224, 232, 244) : TD_RGB(224, 144, 78),
                            place == 1 ? TD_RGB(218, 136, 22) : place == 2 ? TD_RGB(154, 166, 188) : TD_RGB(156, 78, 30));
                }
                sprintf(line, "%d", place);
#ifdef __ANDROID__
                if (place <= 3) {
                    Td_Trophy(174.0f, y + 46.0f, 0.56f, place - 1);
                } else
#endif
                if (place <= 3) {
                    u32 mc = place == 1 ? TD_RGB(255, 210, 60) : place == 2 ? TD_RGB(210, 220, 235) : TD_RGB(220, 140, 70);
                    Td_Disc(174.0f, y + 42.0f, 28.0f, mc, mc);
                    Td_Words(174.0f, y + 44.0f, line, TD_B, 42.0f, TD_DARK_FLAT, 1, 0.0f, 1);
                } else {
                    Td_Words(174.0f, y + 44.0f, line, TD_B, 44.0f, TD_SOFT, 1, 0.0f, 1);
                }
#ifdef __ANDROID__
                {
                    static char cnt[5][5][12];
                    s32 x[5], k;
                    Bt4Profile_TopRow(i, x);
                    for (k = 0; k < 5; k++) {
                        sprintf(cnt[i][k], "%d", x[k]);
                        Td_Words(col[k], y + 44.0f, cnt[i][k], TD_C, 36.0f, x[k] ? TD_GOLDC : TD_SOFT, 1, 120.0f, 1);
                    }
                }
                {
                    char cc[4];
                    static const char *test[5] = {"BR", "AR", "MX", "PT", "BR"};
                    if (getenv("BT4_RENDER_TEST")) Ps_Copy(cc, (char *)test[i], sizeof(cc));
                    else Bt4Profile_TopCountry(i, cc);
                    if (cc[0]) {
                        Td_Flag(cc, 260.0f, y + 19.0f, 69.0f, 46.0f, 0x80);
                        Td_Words(352.0f, y + 44.0f, rv.top[i].name, TD_B, 52.0f, TD_WHITE, 0, 960.0f, 1);
                    } else {
                        Td_Words(260.0f, y + 44.0f, rv.top[i].name, TD_B, 52.0f, TD_WHITE, 0, 1060.0f, 1);
                    }
                }
#else
                Td_Words(260.0f, y + 44.0f, rv.top[i].name, TD_B, 52.0f, TD_WHITE, 0, 1800.0f, 1);
#endif
                sprintf(line, "%d", rv.top[i].rating);
                Td_Words(2568.0f, y + 44.0f, line, TD_B, 54.0f, TD_GOLDC, 2, 0.0f, 1);
            }
            sprintf(line, Tb_Fmt("Page %d/%d"), rv.page + 1, rv.pages);
            Td_Words(126.0f, 1020.0f, line, TD_C, 28.0f, TD_PALE, 0, 0.0f, 1);
#ifdef __ANDROID__
            Td_Words(2586.0f, 1020.0f, "This week's table: the top 3 win trophies.", TD_C, 28.0f, TD_SOFT, 2, 1600.0f, 0);
#else
            Td_Words(2586.0f, 1020.0f, "Updates every 10 minutes.", TD_C, 28.0f, TD_SOFT, 2, 1200.0f, 0);
#endif
        } else {
            Td_Words(1356.0f, 690.0f, rv.topState == 0 ? "Loading Global Top..." : rv.topState < 0 ? "Global Top unavailable" : "No ranking published yet.",
                     TD_B, 64.0f, TD_GOLDC, 1, 2200.0f, 0);
#ifdef __ANDROID__
            Td_Words(1356.0f, 770.0f, "This week's table: the top 3 win trophies.", TD_C, 34.0f, TD_PALE, 1, 2200.0f, 0);
#else
            Td_Words(1356.0f, 770.0f, "Updates every 10 minutes.", TD_C, 34.0f, TD_PALE, 1, 2200.0f, 0);
#endif
        }
    } else {
#ifdef __ANDROID__
        static char *big[4] = {"1000", "+ / -", "MEDALS", "TOP 3"};
        static char *a[4] = {"Every week starts at 1000 points.", "Win to gain points; lose to drop.", "A win gives a gold medal.", "Monday 00:00 (UTC-3): the week ends."};
        static char *b[4] = {"The table resets each Monday.", "A match + 3 rematches a day per rival count.", "A loss gives a silver medal.", "Top 3 with 5+ battles vs 3+ rivals."};
#else
        static char *big[4] = {"1000", "+ / -", "10 MIN", "SUN"};
        static char *a[4] = {"Start at 1000 points.", "Win to gain points; lose to drop.", "Updates every 10 minutes.", "Weekly reset: Sunday 23:59"};
        static char *b[4] = {"Your points carry over each week.", "Points depend on your rival's rating.", "Global Top", "Argentina time (UTC-3)"};
#endif
        static char *step[4] = {"01", "02", "03", "04"};
        for (i = 0; i < 4; i++) {
            f32 x0 = 80.0f + 646.0f * (f32)i, cx = x0 + 306.0f;
            Td_Panel(x0, 356.0f, x0 + 612.0f, 1036.0f, 1, NULL);
            Td_Nine(TBO_TD_CHIP_ON, cx - 54.0f, 404.0f, cx + 54.0f, 456.0f, 14.0f, 30.0f, 0x80);
            Td_Words(cx, 430.0f, step[i], TD_B, 34.0f, TD_NAVY, 1, 0.0f, 1);
            Td_Words(cx, 574.0f, big[i], TD_B, i == 0 || i == 3 ? 114.0f : 94.0f, TD_GOLDC, 1, 540.0f, i != 2);
            Td_Rect(x0 + 56.0f, 668.0f, x0 + 556.0f, 672.0f, Td_Rgba(255, 214, 128, 70), Td_Rgba(255, 214, 128, 18));
            Td_Guide((char *)PortOnline_Text(a[i]), x0 + 52.0f, 736.0f, 508.0f, 30.0f, 42.0f, 2);
            Td_Guide((char *)PortOnline_Text(b[i]), x0 + 52.0f, 860.0f, 508.0f, 28.0f, 40.0f, 3);
        }
        sTdOwnCaption = 0;
    }
}

/* Create Room as the template (04): the rules one under the other, the room's code on the right (it is given when the
   room opens) with the button that opens it */
static void Td_Create(void) {
    static char value[CR_COUNT][32];
    static const s32 raw[CR_COUNT] = {0, 0, 0, 1, 1, 0, 0, 0};
    s32 i;

    for (i = 0; i < CR_COUNT; i++) {
        Tb_CreateValue(value[i], i);
    }
    Td_Page(sTb->crossplay ? "CrossPlay - New Room" : sTbTitle[TB_CREATE], 0, 0);
    for (i = 0; i < CR_OPEN; i++) {
        f32 y = 360.0f + 96.0f * (f32)i;
        s32 r = raw[i] || (i == CR_DELAY && sTb->delay >= 0) || (i == CR_ADDR && sTb->createAddress);
        Td_SetRow(80.0f, y, 1560.0f, y + 84.0f, i == sTb->crCur, sTbCreateLabel[i], value[i], i != CR_ADDR || sTb->createAddress, r);
    }
    Td_Panel(1640.0f, 360.0f, 2630.0f, 1040.0f, 1, sTb->createAddress ? "YOUR ADDRESS" : "ROOM CODE");
    if (sTb->createAddress) {
        static char port[32];
        sprintf(port, Tb_Fmt("PORT %d"), sTb->port);
        Td_Words(1690.0f, 484.0f, "Your rival joins by your address and port", TD_C, 28.0f, TD_SOFT, 0, 900.0f, 0);
        Td_Words(2135.0f, 610.0f, port, TD_B, 90.0f, TD_GOLDC, 1, 880.0f, 1);
    } else {
        Td_Words(1690.0f, 484.0f, "Pass the code to the others", TD_C, 28.0f, TD_SOFT, 0, 900.0f, 0);
        for (i = 0; i < 6; i++) {
            f32 x = 1700.0f + 150.0f * (f32)i;
            Td_Tile(x, 540.0f, x + 130.0f, 680.0f, 0x30);
            Td_Words(x + 65.0f, 610.0f, "?", TD_B, 70.0f, TD_SOFT, 1, 0.0f, 1);
        }
    }
    Td_Row(1700.0f, 740.0f, 2570.0f, 852.0f, sTb->crCur == CR_OPEN, sTbCreateLabel[CR_OPEN], TD_IC_TEAM, 58.0f);
    Td_Words(1690.0f, 920.0f, "The rules do not change", TD_C, 32.0f, TD_PALE, 0, 900.0f, 0);
    Td_Words(1690.0f, 970.0f, "during a match.", TD_C, 32.0f, TD_PALE, 0, 900.0f, 0);
    sTdOwnCaption = 1;
}

#define TD_CODE_KEYS 6
/* Join as the template (05): the code's six tiles, the keyboard under them, the other ways on the right */
static void Td_Join(void) {
    char one[2] = {0, 0};
    s32 c, rows = KEY_ROWS;
    const TbKeyBtn *b = sTb->tagJoin ? sTagJoinBtn : sTbJoinBtn;
    s32 nb = sTb->tagJoin ? 3 : 4;

    Td_Page((char *)((sTb->mode == TB_JOIN && sTb->tagJoin) ? "Join Room" : sTb->crossplay ? "CrossPlay - Join X Code" : sTbTitle[TB_JOIN]), 1, 0);
    Td_Panel(80.0f, 360.0f, 1700.0f, 560.0f, 1, NULL);
    Td_Words(130.0f, 410.0f, sTb->tagJoin ? "ROOM CODE" : "CODE (6 LETTERS AND NUMBERS)", TD_C, 30.0f, TD_SOFT, 0, 1500.0f, 0);
    for (c = 0; c < CODE_LEN && c < 6; c++) {
        f32 x = 130.0f + 160.0f * (f32)c;
        s32 on = c == sTb->codeLen;
        Td_Tile(x, 440.0f, x + 140.0f, 540.0f, c < sTb->codeLen ? 0x80 : 0x20);
        if (on) {
            f32 p[16];
            Td_Chamfer(p, x - 2.0f, 438.0f, x + 142.0f, 542.0f, 12.0f);
            Td_Outline(p, 8, 5.0f, TD_RGB(250, 212, 80));
        }
        one[0] = c < sTb->codeLen ? sTb->code[c] : (on && (sTb->frames / 16) & 1 ? '_' : 0);
        Td_Words(x + 70.0f, 490.0f, one, TD_B, 72.0f, c < sTb->codeLen ? TD_DARK_FLAT : TD_GOLDC, 1, 0.0f, 1);
    }
    Td_Keypad(80.0f, 580.0f, rows, sTbKeys, b, nb, 164.0f, 80.0f, 16.0f, 56.0f, 1);
    Td_Panel(1760.0f, 360.0f, 2630.0f, 1040.0f, 0, "OTHER WAYS");
    if (!sTb->tagJoin) { /* By Address: the keypad's second row of buttons */
        s32 on = sTb->keyRow == rows + 1;
        if (on) {
            Td_Nine(TBO_TD_CARD_ON, 1800.0f, 480.0f, 2590.0f, 630.0f, 24.0f, 88.0f, 0x80);
        } else {
            Td_Cell(1800.0f, 480.0f, 2590.0f, 630.0f);
        }
        Td_Badge(TD_IC_ONLINE, 1880.0f, 555.0f, 52.0f, on);
        Td_Words(1960.0f, 536.0f, "BY ADDRESS", TD_B, 44.0f, on ? TD_DARK_FLAT : TD_WHITE, 0, 600.0f, 0);
        Td_Words(1960.0f, 588.0f, "IP:port (port 7000)", TD_C, 28.0f, on ? TD_NAVY2 : TD_SOFT, 0, 600.0f, 0);
        Td_Guide(Td_Caption(), 1810.0f, 700.0f, 770.0f, 30.0f, 46.0f, 3);
    } else {
        Td_Guide(Td_Caption(), 1810.0f, 480.0f, 770.0f, 30.0f, 46.0f, 3);
    }
}

static void Td_Addr(void) {
    static char line[ADDR_LEN + 2];

    Td_Page(sTbTitle[TB_ADDR], 1, 0);
    Td_Panel(80.0f, 344.0f, 2632.0f, 520.0f, 1, "THE OWNER'S ADDRESS:PORT");
    Td_Cell(124.0f, 420.0f, 2588.0f, 496.0f);
    Ps_Copy(line, sTb->addr, ADDR_LEN + 2);
    Ps_Cat(line, (sTb->frames / 16) & 1 ? "_" : " ", ADDR_LEN + 2);
    Td_Words(156.0f, 458.0f, line, TD_B, 56.0f, TD_GOLDC, 0, 1780.0f, 1);
    Td_Words(2556.0f, 458.0f, "NO :PORT TYPED: PORT 7000", TD_C, 26.0f, TD_SOFT, 2, 620.0f, 0);
    Td_Keypad(204.0f, 544.0f, ADDR_ROWS, sTbAddrKeys, sTbAddrBtn, 3, 240.0f, 70.0f, 16.0f, 50.0f, -1);
}

/* The profile's medals and trophies (Android: gs/bt4_profile.c), drawn from shapes. kind 0 gold, 1 silver, 2 bronze;
   (cx, cy) the middle, s the size (1: about 110 pixels high). */
static void Td_Medal(f32 cx, f32 cy, f32 s, s32 kind) {
    static const u8 face[3][6] = {{255, 236, 120, 214, 150, 20}, {244, 248, 255, 160, 170, 190}, {240, 170, 110, 170, 90, 40}};
    const u8 *f = face[kind < 0 ? 0 : kind > 2 ? 2 : kind];
    f32 l[8] = {cx - 34.0f * s, cy - 60.0f * s, cx - 12.0f * s, cy - 60.0f * s, cx + 8.0f * s, cy - 8.0f * s, cx - 14.0f * s, cy - 8.0f * s};
    f32 r[8] = {cx + 12.0f * s, cy - 60.0f * s, cx + 34.0f * s, cy - 60.0f * s, cx + 14.0f * s, cy - 8.0f * s, cx - 8.0f * s, cy - 8.0f * s};
    Td_Poly(l, 4, TD_RGB(70, 120, 255), TD_RGB(30, 60, 170));
    Td_Poly(r, 4, TD_RGB(255, 80, 80), TD_RGB(170, 30, 30));
    Td_Disc(cx, cy + 14.0f * s, 38.0f * s, TD_RGB(f[3] / 2, f[4] / 2, f[5] / 2), TD_RGB(f[3] / 2, f[4] / 2, f[5] / 2));
    Td_Disc(cx, cy + 14.0f * s, 33.0f * s, TD_RGB(f[3], f[4], f[5]), TD_RGB(f[3], f[4], f[5]));
    Td_Disc(cx, cy + 14.0f * s, 25.0f * s, TD_RGB(f[0], f[1], f[2]), TD_RGB(f[3], f[4], f[5]));
    Td_Tri(cx, cy - 2.0f * s, cx + 9.0f * s, cy + 24.0f * s, cx - 9.0f * s, cy + 24.0f * s, TD_RGB(f[3], f[4], f[5]));
    Td_Tri(cx - 14.0f * s, cy + 8.0f * s, cx + 14.0f * s, cy + 8.0f * s, cx, cy + 20.0f * s, TD_RGB(f[3], f[4], f[5]));
}
static void Td_Trophy(f32 cx, f32 cy, f32 s, s32 kind) {
    /* gold, silver, bronze; 3: none won yet (the templates' locked one: navy grey); 4: the achievements' crystal blue */
    static const u8 metal[5][6] = {{255, 236, 120, 214, 140, 10}, {250, 252, 255, 150, 160, 180}, {244, 176, 112, 160, 84, 34}, {96, 106, 140, 52, 60, 92},
                                   {170, 236, 255, 40, 112, 220}};
    const u8 *m = metal[kind < 0 ? 0 : kind > 4 ? 4 : kind];
    u32 light = TD_RGB(m[0], m[1], m[2]), dark = TD_RGB(m[3], m[4], m[5]);
    f32 cup[8] = {cx - 38.0f * s, cy - 50.0f * s, cx + 38.0f * s, cy - 50.0f * s, cx + 16.0f * s, cy + 8.0f * s, cx - 16.0f * s, cy + 8.0f * s};
    f32 hw = 7.0f * s;
    Td_Line(cx - 34.0f * s, cy - 40.0f * s, cx - 54.0f * s, cy - 40.0f * s, hw, dark); /* the handles */
    Td_Line(cx - 54.0f * s, cy - 43.0f * s, cx - 54.0f * s, cy - 18.0f * s, hw, dark);
    Td_Line(cx - 56.0f * s, cy - 20.0f * s, cx - 24.0f * s, cy - 2.0f * s, hw, dark);
    Td_Line(cx + 34.0f * s, cy - 40.0f * s, cx + 54.0f * s, cy - 40.0f * s, hw, dark);
    Td_Line(cx + 54.0f * s, cy - 43.0f * s, cx + 54.0f * s, cy - 18.0f * s, hw, dark);
    Td_Line(cx + 56.0f * s, cy - 20.0f * s, cx + 24.0f * s, cy - 2.0f * s, hw, dark);
    Td_Poly(cup, 4, light, dark);
    Td_Rect(cx - 41.0f * s, cy - 54.0f * s, cx + 41.0f * s, cy - 46.0f * s, light, light);
    Td_Rect(cx - 6.0f * s, cy + 8.0f * s, cx + 6.0f * s, cy + 26.0f * s, light, dark);
    Td_Rect(cx - 24.0f * s, cy + 26.0f * s, cx + 24.0f * s, cy + 34.0f * s, light, dark);
    Td_Rect(cx - 32.0f * s, cy + 34.0f * s, cx + 32.0f * s, cy + 46.0f * s, TD_RGB(90, 50, 20), TD_RGB(50, 26, 8));
    Td_Rect(cx - 10.0f * s, cy - 40.0f * s, cx - 4.0f * s, cy - 8.0f * s, Td_Rgba(255, 255, 255, 150), Td_Rgba(255, 255, 255, 40)); /* shine */
}

#ifdef __ANDROID__
/* The card's avatar, at the left of the name: the face of the player's most used character in the online battles
   (the profile service's `fav`), cut from the character select's own portrait (TBO_FAV_PORTRAIT, gs/gs_draw.c) and
   framed by the point of the face the fight panels use. Before the first online battle, or while the portrait is
   read, the "1P" disc as before. */
static void Td_Avatar(void) {
    static const f32 cx = 220.0f, cy = 420.0f, half = 106.0f;
    Bt4ProfileStats st;
    f32 face[3], side, fx, fy, u0, v0, p[16];

    memset(&st, 0, sizeof(st));
    if (!getenv("BT4_RENDER_TEST")) {
        Bt4Profile_Stats(&st);
    } else {
        st.state = 1;
        st.favChara = getenv("BT4_TEST_FAV") ? atoi(getenv("BT4_TEST_FAV")) : 4;
    }
    Port_TboFavWant(st.state == 1 ? st.favChara : -1);
    if (st.state != 1 || st.favChara < 0 || !Port_TboFavFace(st.favChara, face)) {
        Td_Disc(cx, cy, 110.0f, TD_RGB(255, 220, 120), TD_RGB(255, 220, 120));
        Td_Disc(cx, cy, 98.0f, TD_RGB(40, 100, 220), TD_RGB(40, 100, 220));
        Td_Words(cx, cy + 2.0f, "1P", TD_B, 110.0f, Td_Ink(TD_RGB(255, 255, 255), TD_RGB(210, 230, 255), TD_RGB(10, 30, 90)), 1, 0.0f, 1);
        return;
    }
    /* the square of the portrait (256 x 512 pixels) shown: the head and a little of the shoulders */
    side = face[2] * 1.55f;
    side = side < 110.0f ? 110.0f : side > 220.0f ? 220.0f : side;
    fx = face[0] - side * 0.5f;
    fy = face[1] - side * 0.42f;
    fx = fx < 0.0f ? 0.0f : fx + side > 256.0f ? 256.0f - side : fx;
    fy = fy < 0.0f ? 0.0f : fy + side > 512.0f ? 512.0f - side : fy;
    u0 = fx / 256.0f;
    v0 = fy / 512.0f;
    Td_Chamfer(p, cx - half - 6.0f, cy - half - 6.0f, cx + half + 6.0f, cy + half + 6.0f, 30.0f); /* gold frame */
    Td_Poly(p, 8, TD_RGB(255, 232, 140), TD_RGB(214, 150, 40));
    Td_Chamfer(p, cx - half, cy - half, cx + half, cy + half, 26.0f); /* the ground behind the portrait */
    Td_Poly(p, 8, TD_RGB(70, 110, 230), TD_RGB(16, 26, 80));
    Td_Pic(TBO_FAV_PORTRAIT, cx - half + 8.0f, cy - half + 8.0f, cx + half - 8.0f, cy + half - 8.0f, u0, v0, u0 + side / 256.0f,
           v0 + side / 512.0f, 0x80);
    Td_Outline(p, 8, 3.0f, Td_Rgba(255, 240, 190, 200));
}

/* the card's row of medals and trophies, and the line under the name */
static void Td_ProfileStats(void) {
    static char line[96], wl[64], num[5][16];
    static char *label[5] = {"GOLD MEDALS", "SILVER MEDALS", "GOLD TROPHIES", "SILVER TROPHIES", "BRONZE TROPHIES"};
    Bt4ProfileStats st;
    s32 i, n[5];

    memset(&st, 0, sizeof(st));
    if (!getenv("BT4_RENDER_TEST")) {
        Bt4Profile_Stats(&st);
    } else {
        st.state = 1; st.gold = 12; st.silver = 7; st.wins = 12; st.losses = 7; st.rating = 1064; st.rank = 2; st.players = 14;
        st.trophies[0] = 1; st.trophies[2] = 2;
        Ps_Copy(st.country, "BR", sizeof(st.country));
        Ps_Copy(st.countryName, "Brasil", sizeof(st.countryName));
        st.favChara = 4; st.favBattles = 23;
        Ps_Copy(st.favName, "Goku (End), Super Saiyan", sizeof(st.favName));
    }
    if (st.state == 1) { /* top right of the card: the country (flag and name), and the most used character */
        static char fav[96];
        if (st.country[0]) {
            Td_Flag(st.country, 1814.0f, 307.0f, 96.0f, 64.0f, 0x80);
            Td_Words(1790.0f, 340.0f, st.countryName[0] ? st.countryName : st.country, TD_C, 40.0f, TD_WHITE, 2, 560.0f, 1);
        }
        Td_Words(1910.0f, 398.0f, "MOST USED", TD_C, 24.0f, TD_SKY(255), 2, 400.0f, 0);
        if (st.favChara >= 0) {
            if (st.favName[0]) Ps_Copy(fav, st.favName, sizeof(fav));
            else sprintf(fav, Tb_Fmt("Character %d"), st.favChara);
            Td_Words(1910.0f, 432.0f, fav, TD_C, 34.0f, TD_GOLD, 2, 640.0f, 1);
        } else {
            Td_Words(1910.0f, 432.0f, "No online battles yet", TD_C, 30.0f, TD_TEXT(190, 210, 240), 2, 640.0f, 0);
        }
    }
    if (st.state == 1) {
        if (st.rank > 0) sprintf(line, Tb_Fmt("RATING %d  -  RANK #%d OF %d THIS WEEK"), st.rating, st.rank, st.players);
        else sprintf(line, Tb_Fmt("RATING %d  -  NOT RANKED THIS WEEK"), st.rating);
        Td_Words(376.0f, 470.0f, line, TD_C, 36.0f, TD_SKY(255), 0, 1100.0f, 1);
        sprintf(wl, Tb_Fmt("%d WINS  %d LOSSES"), st.wins, st.losses);
        Td_Words(1910.0f, 470.0f, wl, TD_C, 36.0f, TD_TEXT(255, 230, 170), 2, 420.0f, 1);
    } else {
        Td_Words(376.0f, 470.0f, st.state == -2 ? "Choose a nickname to win medals and play Ranked." : st.state < 0 ? "Profile service unavailable" : "Loading your profile...",
                 TD_C, 36.0f, st.state == -2 ? TD_TEXT(255, 230, 170) : TD_SKY(255), 0, 1500.0f, 0);
    }
    n[0] = st.gold; n[1] = st.silver; n[2] = st.trophies[0]; n[3] = st.trophies[1]; n[4] = st.trophies[2];
    for (i = 0; i < 5; i++) {
        f32 x = 120.0f + 362.0f * (f32)i, p[8];
        Td_Skew(p, x, 520.0f, x + 340.0f, 640.0f, 10.0f);
        Td_Poly(p, 4, Td_Rgba(30, 26, 76, 220), Td_Rgba(12, 10, 36, 230));
        Td_Outline(p, 4, 2.0f, Td_Rgba(200, 165, 85, 160));
        if (i < 2) Td_Medal(x + 72.0f, 572.0f, 0.82f, i);
        else Td_Trophy(x + 72.0f, 580.0f, 0.85f, i - 2);
        if (st.state == 1 || getenv("BT4_RENDER_TEST")) sprintf(num[i], "%d", n[i]);
        else Ps_Copy(num[i], "-", sizeof(num[i]));
        Td_Words(x + 145.0f, 568.0f, num[i], TD_B, 74.0f, n[i] > 0 ? TD_GOLD : TD_WHITE, 0, 180.0f, 1);
        Td_Words(x + 180.0f, 622.0f, label[i], TD_C, 22.0f, TD_TEXT(190, 210, 240), 1, 310.0f, 0);
    }
}
#endif

#ifdef __ANDROID__
/* the most used character's card: its portrait (the character select's, TBO_FAV_PORTRAIT) cut tall round the face */
static void Td_FavCard(f32 x0, f32 y0, f32 x1, f32 y1, Bt4ProfileStats *st) {
    static char name[64], line[96];
    f32 face[3], p[16], w, h, fx, fy;
    s32 total = st->wins + st->losses;

    Td_Chamfer(p, x0 - 5.0f, y0 - 5.0f, x1 + 5.0f, y1 + 5.0f, 30.0f); /* the gold frame, the ground */
    Td_Poly(p, 8, TD_RGB(255, 232, 140), TD_RGB(214, 150, 40));
    Td_Chamfer(p, x0, y0, x1, y1, 26.0f);
    Td_Poly(p, 8, TD_RGB(120, 40, 50), TD_RGB(30, 20, 60));
    Port_TboFavWant(st->state == 1 ? st->favChara : -1);
    if (st->state == 1 && st->favChara >= 0 && Port_TboFavFace(st->favChara, face)) {
        w = face[2] * 3.2f; /* (the portrait is 256 x 512: the head and the chest, as tall as the card) */
        if (w > 256.0f) w = 256.0f;
        if (w < 140.0f) w = 140.0f;
        h = w * (y1 - y0) / (x1 - x0);
        if (h > 512.0f) { h = 512.0f; w = h * (x1 - x0) / (y1 - y0); }
        fx = face[0] - w * 0.5f;
        fy = face[1] - h * 0.28f;
        fx = fx < 0.0f ? 0.0f : fx + w > 256.0f ? 256.0f - w : fx;
        fy = fy < 0.0f ? 0.0f : fy + h > 512.0f ? 512.0f - h : fy;
        Td_Pic(TBO_FAV_PORTRAIT, x0 + 6.0f, y0 + 6.0f, x1 - 6.0f, y1 - 6.0f, fx / 256.0f, fy / 512.0f, (fx + w) / 256.0f, (fy + h) / 512.0f, 0x80);
        Ps_Quad(Td_X(x0 + 6.0f), Td_Y(y1 - 170.0f), Td_X(x1 - 6.0f), Td_Y(y1 - 170.0f), Td_X(x0 + 6.0f), Td_Y(y1 - 6.0f), Td_X(x1 - 6.0f), Td_Y(y1 - 6.0f),
                Td_Rgba(10, 8, 30, 0), Td_Rgba(10, 8, 30, 0), Td_Rgba(10, 8, 30, 230), Td_Rgba(10, 8, 30, 230));
        if (st->favName[0]) Ps_Copy(name, st->favName, sizeof(name));
        else sprintf(name, Tb_Fmt("Character %d"), st->favChara);
        Td_Words(x0 + 26.0f, y1 - 82.0f, name, TD_B, 58.0f, TD_GOLD, 0, x1 - x0 - 50.0f, 1);
        if (total > 0) sprintf(line, Tb_Fmt("%d battles  \xC2\xB7  %d%% of the matches"), st->favBattles, st->favBattles * 100 / total);
        else sprintf(line, Tb_Fmt("%d battles"), st->favBattles);
        Td_Words(x0 + 26.0f, y1 - 30.0f, line, TD_C, 26.0f, TD_TEXT_EDGE(240, 244, 255), 0, x1 - x0 - 50.0f, 1);
    } else {
        Td_Words((x0 + x1) * 0.5f, (y0 + y1) * 0.5f, "1P", TD_B, 160.0f, Td_Ink(TD_RGB(255, 255, 255), TD_RGB(210, 230, 255), TD_RGB(10, 30, 90)), 1, 0.0f, 1);
        Td_Words((x0 + x1) * 0.5f, y1 - 40.0f, "No online battles yet", TD_C, 26.0f, TD_SOFT, 1, x1 - x0 - 40.0f, 0);
    }
    Td_Outline(p, 8, 3.0f, Td_Rgba(255, 240, 190, 200));
    {   /* "MOST USED" on a gold chip at its top left */
        f32 cw = Td_WordsW("MOST USED", TD_C, 24.0f) + 44.0f;
        Td_Nine(TBO_TD_CHIP_ON, x0 + 16.0f, y0 + 16.0f, x0 + 16.0f + cw, y0 + 66.0f, 14.0f, 14.0f + 18.0f, 0x80);
        Td_Words(x0 + 16.0f + cw * 0.5f, y0 + 42.0f, "MOST USED", TD_C, 24.0f, TD_NAVY, 1, 0.0f, 0);
    }
}

/* the hexagon of the week's place */
static void Td_Hex(f32 cx, f32 cy, f32 r, char *label) {
    f32 p[12], q[12];
    s32 k;
    for (k = 0; k < 6; k++) {
        f32 a = (-90.0f + 60.0f * (f32)k) * 0.0174533f;
        p[k * 2] = cx + cosf(a) * r; p[k * 2 + 1] = cy + sinf(a) * r;
        q[k * 2] = cx + cosf(a) * (r - 12.0f); q[k * 2 + 1] = cy + sinf(a) * (r - 12.0f);
    }
    Td_Poly(p, 6, TD_RGB(40, 30, 10), TD_RGB(40, 30, 10));
    Td_Poly(q, 6, TD_RGB(255, 236, 140), TD_RGB(214, 146, 28));
    Td_Outline(q, 6, 3.0f, TD_RGB(255, 252, 230));
    Td_Words(cx, cy + 4.0f, label, TD_B, r * 0.62f, TD_DARK_FLAT, 1, r * 1.5f, 1);
}

/* "All achievements" (the approved template of 2026-11-27): a card each, how to earn it and how far it is. */
static void Td_AllAchievements(const Bt4ProfileStats *st) {
    static char *name[10] = {"First victory", "10 wins in a row", "100 Ranked wins", "50 online battles", "Top 10 of a week",
                             "Unbeaten week", "5 weeks played", "Rematch won", "500 online battles", "Rivals of 3 continents"};
    static char *how[10] = {"Win your first Ranked battle.", "Win ten Ranked battles with no loss between them.", "Win a hundred Ranked 1 vs 1 battles.",
                            "Play fifty Ranked battles.", "End a weekly season among the first ten.", "End a week without a loss, with 5 battles or more.",
                            "Play Ranked in five different weeks.", "Lose a battle and win the rematch.", "Play five hundred Ranked battles.",
                            "Face rivals from three continents."};
    static const u8 metal[10] = {2, 1, 4, 2, 1, 0, 1, 2, 0, 4};
    static const s32 target[10] = {1, 10, 100, 50, 1, 1, 5, 1, 500, 3};
    static char total[32], part[10][24];
    s32 i, got = 0;

    for (i = 0; i < 10; i++) {
        s32 col = i % 2, row = i / 2;
        f32 x0 = 49.0f + 1319.0f * (f32)col, y0 = 274.0f + 168.0f * (f32)row;
        s32 earned = st->state == 1 && (s32)strlen(st->ach) > i && st->ach[i] == '1';
        s32 v = earned ? target[i] : st->state == 1 ? st->achP[i] : 0;
        f32 full = (f32)(v < target[i] ? v : target[i]) / (f32)target[i];

        got += earned;
        Td_Panel(x0, y0, x0 + 1294.0f, y0 + 153.0f, earned, NULL);
        Td_Trophy(x0 + 96.0f, y0 + 72.0f, 0.95f, earned ? metal[i] : 3);
        Td_Words(x0 + 197.0f, y0 + 44.0f, name[i], TD_B, 42.0f, earned ? TD_WHITE : TD_SOFT, 0, 760.0f, 0);
        Td_Words(x0 + 197.0f, y0 + 93.0f, how[i], TD_C, 26.0f, earned ? TD_PALE : TD_SOFT, 0, 1040.0f, 0);
        if (earned) {
            Td_Nine(TBO_TD_CHIP_ON, x0 + 1010.0f, y0 + 20.0f, x0 + 1260.0f, y0 + 68.0f, 14.0f, 32.0f, 0x80);
            Td_Words(x0 + 1135.0f, y0 + 44.0f, "EARNED", TD_C, 24.0f, TD_NAVY, 1, 220.0f, 0);
        } else {
            Td_Nine(TBO_TD_CHIP, x0 + 1080.0f, y0 + 20.0f, x0 + 1260.0f, y0 + 68.0f, 2.0f, 18.0f, 0x80);
            if (target[i] > 1) {
                sprintf(part[i], "%d / %d", v, target[i]);
                Td_Words(x0 + 1170.0f, y0 + 44.0f, part[i], TD_C, 24.0f, TD_WHITE, 1, 170.0f, 1);
            } else {
                Td_Words(x0 + 1170.0f, y0 + 44.0f, "LOCKED", TD_C, 24.0f, TD_SOFT, 1, 160.0f, 0);
            }
        }
        Td_Rect(x0 + 197.0f, y0 + 122.0f, x0 + 1260.0f, y0 + 136.0f, Td_Rgba(255, 255, 255, 40), Td_Rgba(255, 255, 255, 40));
        if (full > 0.0f) {
            Td_Rect(x0 + 197.0f, y0 + 122.0f, x0 + 197.0f + 1063.0f * full, y0 + 136.0f, earned ? TD_RGB(255, 220, 100) : TD_RGB(224, 102, 82),
                    earned ? TD_RGB(230, 142, 24) : TD_RGB(168, 44, 48));
        }
    }
    sprintf(total, Tb_Fmt("%d of 10"), got);
    Td_Panel(2095.0f, 74.0f, 2662.0f, 242.0f, 1, NULL);
    Td_Words(2378.0f, 130.0f, total, TD_B, 64.0f, TD_GOLDC, 1, 520.0f, 1);
    Td_Rect(2145.0f, 185.0f, 2612.0f, 205.0f, Td_Rgba(255, 255, 255, 45), Td_Rgba(255, 255, 255, 45));
    Td_Rect(2145.0f, 185.0f, 2145.0f + 46.7f * (f32)got, 205.0f, TD_RGB(255, 220, 100), TD_RGB(255, 160, 30));
}

/* Profile, the clean template approved on 2026-12-03 (previas-bt4/perfil-clean): a dark ground with two soft lights,
   the player's card fixed at the left (face, name, country, Name, Language, recovery code), three tabs, flat rounded
   cards. Its places are the template's 2000 x 900 times 1.356. The touch boxes are in port_tbo.c (Tb_Touch). */
static void Td_PfShape(f32 *p, f32 x0, f32 y0, f32 x1, f32 y1, f32 r) {
    static const f32 c[4] = {1.0f, 0.9239f, 0.7071f, 0.3827f};
    static const f32 s[4] = {0.0f, 0.3827f, 0.7071f, 0.9239f};
    s32 k, n = 0;
    for (k = 0; k < 4; k++) { p[n++] = x1 - r + r * s[k]; p[n++] = y0 + r - r * c[k]; }
    for (k = 0; k < 4; k++) { p[n++] = x1 - r + r * c[k]; p[n++] = y1 - r + r * s[k]; }
    for (k = 0; k < 4; k++) { p[n++] = x0 + r - r * s[k]; p[n++] = y1 - r + r * c[k]; }
    for (k = 0; k < 4; k++) { p[n++] = x0 + r - r * c[k]; p[n++] = y0 + r - r * s[k]; }
}
static void Td_PfBox(f32 x0, f32 y0, f32 x1, f32 y1, f32 r, u32 fill, u32 line, f32 w) {
    f32 p[32];
    Td_PfShape(p, x0, y0, x1, y1, r);
    Td_Poly(p, 16, fill, fill);
    if (w > 0.0f) Td_Outline(p, 16, w, line);
}
static void Td_PfCard(f32 x0, f32 y0, f32 x1, f32 y1) {
    Td_PfBox(x0, y0, x1, y1, 35.0f, Td_Rgba(255, 255, 255, 13), Td_Rgba(255, 255, 255, 26), 2.0f);
}
static void Td_PfBar(f32 x0, f32 y0, f32 x1, f32 h, f32 full, u32 col) {
    f32 r = h * 0.5f;
    Td_PfBox(x0, y0, x1, y0 + h, r, TD_RGB(38, 44, 66), 0, 0.0f);
    if (full > 0.0f) {
        f32 e = x0 + (x1 - x0) * (full > 1.0f ? 1.0f : full);
        Td_PfBox(x0, y0, e < x0 + h ? x0 + h : e, y0 + h, r, col, 0, 0.0f);
    }
}
#define PF_WHITE Td_Ink(TD_RGB(246, 248, 255), TD_RGB(232, 236, 248), TD_RGB(8, 10, 20))
#define PF_SOFT Td_Ink(TD_RGB(158, 168, 194), TD_RGB(142, 152, 180), TD_RGB(8, 10, 20))
#define PF_DIM Td_Ink(TD_RGB(112, 122, 152), TD_RGB(104, 114, 144), TD_RGB(8, 10, 20))
#define PF_GOLD Td_Ink(TD_RGB(255, 204, 76), TD_RGB(255, 188, 52), TD_RGB(20, 10, 0))
#define PF_GREEN Td_Ink(TD_RGB(90, 222, 150), TD_RGB(74, 204, 134), TD_RGB(0, 20, 10))
#define PF_ONGOLD Td_Ink(TD_RGB(34, 24, 6), TD_RGB(30, 20, 4), TD_RGB(255, 214, 110))

static void Td_PfFace(const Bt4ProfileStats *st) {
    static const f32 cx = 421.0f, cy = 366.0f, half = 170.0f;
    f32 face[3], side, fx, fy;

    Td_PfBox(cx - half - 6.0f, cy - half - 6.0f, cx + half + 6.0f, cy + half + 6.0f, 46.0f, TD_RGB(255, 196, 64), 0, 0.0f);
    Td_PfBox(cx - half, cy - half, cx + half, cy + half, 40.0f, TD_RGB(40, 52, 90), 0, 0.0f);
    Port_TboFavWant(st->state == 1 ? st->favChara : -1);
    if (st->state != 1 || st->favChara < 0 || !Port_TboFavFace(st->favChara, face)) {
        Td_Words(cx, cy, "1P", TD_B, 170.0f, PF_WHITE, 1, 0.0f, 1);
        return;
    }
    side = face[2] * 1.55f;
    side = side < 110.0f ? 110.0f : side > 220.0f ? 220.0f : side;
    fx = face[0] - side * 0.5f;
    fy = face[1] - side * 0.42f;
    fx = fx < 0.0f ? 0.0f : fx + side > 256.0f ? 256.0f - side : fx;
    fy = fy < 0.0f ? 0.0f : fy + side > 512.0f ? 512.0f - side : fy;
    Td_Pic(TBO_FAV_PORTRAIT, cx - half + 14.0f, cy - half + 14.0f, cx + half - 14.0f, cy + half - 14.0f, fx / 256.0f, fy / 512.0f,
           (fx + side) / 256.0f, (fy + side) / 512.0f, 0x80);
}

static void Td_Profile(void) {
    extern int MenuTranslation_TboLanguage(void);
    static char *languages[4] = {"Automatic", "English", "Portugu\xC3\xAAs", "Espa\xC3\xB1ol"};
    static char *places[3] = {"1st place", "2nd place", "3rd place"};
    static char *tabName[3] = {"OVERVIEW", "TROPHIES & MEDALS", "ACHIEVEMENTS"};
    static const f32 tabX[4] = {900.0f, 1250.0f, 1830.0f, 2270.0f};
    static char value[32], line[128], big[4][24], small[96], count[3][16], medal[2][16], code[24];
    s32 language = MenuTranslation_TboLanguage(), i, total, achGot = 0;
    Bt4ProfileStats st;

    memset(&st, 0, sizeof(st));
    if (!getenv("BT4_RENDER_TEST")) {
        Bt4Profile_Stats(&st);
    } else {
        st.state = 1; st.gold = 201; st.silver = 111; st.wins = 201; st.losses = 111; st.rating = 1088; st.rank = 37; st.players = 214;
        st.trophies[0] = 1; st.trophies[1] = 2; st.seasonNumber = 3; st.rated = 7; st.opponents = 4; st.eligible = 1; st.seasonGold = 5; st.seasonSilver = 2;
        Ps_Copy(st.ach, "1111100000", sizeof(st.ach));
        Ps_Copy(st.recent, "VVDVVVVDVV", sizeof(st.recent));
        Ps_Copy(st.usedName[0], "Bardock", 24); Ps_Copy(st.usedName[1], "Goku", 24); Ps_Copy(st.usedName[2], "Vegeta", 24);
        st.usedBattles[0] = 47; st.usedBattles[1] = 29; st.usedBattles[2] = 24; st.usedTotal = 100;
        st.achP[6] = 2; st.achP[8] = 312; st.achP[9] = 2;
        Ps_Copy(st.country, "BR", sizeof(st.country));
        Ps_Copy(st.countryName, "Brasil", sizeof(st.countryName));
        st.favChara = 4;
    }
    total = st.wins + st.losses;
    for (i = 0; i < 10; i++) achGot += (st.state == 1 && (s32)strlen(st.ach) > i && st.ach[i] == '1');
    if (sTbAllAch) {
        Td_Page("ALL ACHIEVEMENTS", 1, 0);
        Td_AllAchievements(&st);
        sTdOwnCaption = 1;
        return;
    }
    /* the ground */
    Td_Rect(0.0f, 0.0f, 2712.0f, 1220.0f, TD_RGB(12, 15, 28), TD_RGB(10, 13, 25));
    Td_Disc(220.0f, 0.0f, 760.0f, Td_Rgba(255, 150, 30, 62), Td_Rgba(255, 150, 30, 0));
    Td_Disc(2560.0f, 1220.0f, 820.0f, Td_Rgba(60, 110, 255, 58), Td_Rgba(60, 110, 255, 0));
    /* the head: the title, the tabs */
    Td_Words(82.0f, 76.0f, sTbTitle[TB_PROFILE], TD_B, 74.0f, PF_WHITE, 0, 760.0f, 0);
    for (i = 0; i < 3; i++) {
        s32 on = sTbProfTab == i;
        if (on) Td_PfBox(tabX[i], 40.0f, tabX[i + 1] - 18.0f, 114.0f, 37.0f, TD_RGB(255, 196, 64), 0, 0.0f);
        Td_Words((tabX[i] + tabX[i + 1] - 18.0f) * 0.5f, 77.0f, tabName[i], TD_C, 40.0f, on ? PF_ONGOLD : PF_SOFT, 1, tabX[i + 1] - tabX[i] - 70.0f, 0);
    }
    Td_Words(2630.0f, 77.0f, "L1 / R1", TD_C, 32.0f, PF_DIM, 2, 0.0f, 1);
    /* the player's card */
    Td_PfCard(82.0f, 150.0f, 760.0f, 1105.0f);
    Td_PfFace(&st);
    Td_Words(421.0f, 608.0f, (char *)Port_NetNameGet(), TD_B, 84.0f, PF_WHITE, 1, 620.0f, 1);
    if (st.state == 1 && st.country[0]) {
        f32 w = Td_WordsW(st.countryName[0] ? st.countryName : st.country, TD_C, 38.0f);
        if (w > 480.0f) w = 480.0f;
        Td_Flag(st.country, 421.0f - (w + 74.0f) * 0.5f, 668.0f, 54.0f, 36.0f, 0x80);
        Td_Words(421.0f - (w + 74.0f) * 0.5f + 74.0f, 686.0f, st.countryName[0] ? st.countryName : st.country, TD_C, 38.0f, PF_SOFT, 0, w, 1);
    } else if (st.state != 1) {
        Td_Words(421.0f, 686.0f, st.state == -2 ? "Choose a nickname to play Ranked." : st.state < 0 ? "Profile service unavailable" : "Loading your profile...",
                 TD_C, 30.0f, PF_SOFT, 1, 620.0f, 0);
    }
    if (language == 0) Ps_Copy(value, Tb_Fmt("Automatic"), sizeof(value));
    else Ps_Copy(value, languages[language], sizeof(value));
    for (i = 0; i < 2; i++) {
        s32 on = sTb->prCur == (i == 0 ? PR_NAME : PR_LANG);
        f32 y = i == 0 ? 780.0f : 902.0f;
        Td_PfBox(129.0f, y - 48.0f, 713.0f, y + 48.0f, 30.0f, Td_Rgba(255, 255, 255, on ? 24 : 14), on ? TD_RGB(255, 196, 64) : Td_Rgba(255, 255, 255, 26), on ? 5.0f : 2.0f);
        Td_Words(165.0f, y, i == 0 ? "Name" : "Language", TD_C, 38.0f, on ? PF_GOLD : PF_SOFT, 0, 240.0f, 0);
        Td_Words(678.0f, y, i == 0 ? (char *)Port_NetNameGet() : value, TD_C, 40.0f, PF_WHITE, 2, 280.0f, 1);
    }
    code[0] = 0;
    if (!getenv("BT4_RENDER_TEST")) Bt4Profile_RecoveryCode(code);
    else Ps_Copy(code, "ABCD-EFGH-JKMN-PQRS", sizeof(code));
    if (code[0]) {
        sprintf(small, Tb_Fmt("Recovery code: %s"), sTbShowCode ? code : "****-****-****-****");
        Td_Words(421.0f, 1016.0f, small, TD_C, 28.0f, sTbShowCode ? PF_GOLD : PF_SOFT, 1, 630.0f, 1);
        Td_Words(421.0f, 1062.0f, "SELECT / Tap", TD_C, 26.0f, PF_DIM, 1, 400.0f, 0);
    }

    if (sTbProfTab == 0) {
        static char *lab[4] = {"POINTS", NULL, "WIN RATE", "BATTLES"};
        for (i = 0; i < 4; i++) Ps_Copy(big[i], "-", sizeof(big[i]));
        Ps_Copy(small, Tb_Fmt("Not ranked this week"), sizeof(small));
        if (st.state == 1) {
            sprintf(big[0], "%d", st.rating);
            if (st.rank > 0) { sprintf(big[1], "#%d", st.rank); sprintf(small, Tb_Fmt("#%d of %d this week"), st.rank, st.players); }
            if (total > 0) sprintf(big[2], "%d%%", st.wins * 100 / total);
            sprintf(big[3], "%d", total);
        }
        for (i = 0; i < 4; i++) {
            f32 x = 800.0f + 461.0f * (f32)i;
            Td_PfCard(x, 150.0f, x + 434.0f, 408.0f);
            Td_Words(x + 217.0f, 256.0f, big[i], TD_B, 108.0f, i == 0 ? PF_GOLD : i == 2 ? PF_GREEN : PF_WHITE, 1, 390.0f, 1);
            Td_Words(x + 217.0f, 354.0f, i == 1 ? small : lab[i], TD_C, 30.0f, PF_SOFT, 1, 390.0f, i == 1);
        }
        Td_PfCard(800.0f, 441.0f, 2617.0f, 651.0f);
        Td_Words(848.0f, 495.0f, "LAST 10", TD_C, 36.0f, PF_SOFT, 0, 500.0f, 0);
        if (st.state == 1) {
            sprintf(small, Tb_Fmt("%d WINS  %d LOSSES"), st.wins, st.losses);
            Td_Words(2570.0f, 495.0f, small, TD_C, 34.0f, PF_SOFT, 2, 800.0f, 1);
        }
        if (st.state == 1 && st.recent[0]) {
            static char mark[10][2];
            s32 n = (s32)strlen(st.recent);
            for (i = 0; i < n && i < 10; i++) {
                s32 won = st.recent[n - 1 - i] == 'V';
                f32 x = 848.0f + 173.5f * (f32)i;
                Td_PfBox(x, 540.0f, x + 152.0f, 611.0f, 20.0f, won ? TD_RGB(20, 56, 40) : TD_RGB(62, 24, 32), won ? TD_RGB(80, 214, 140) : TD_RGB(240, 96, 100), 3.0f);
                Ps_Copy(mark[i], Tb_Fmt(won ? "W" : "L"), 2);
                Td_Words(x + 76.0f, 576.0f, mark[i], TD_B, 44.0f, won ? PF_GREEN : Td_Ink(TD_RGB(250, 110, 112), TD_RGB(232, 90, 96), TD_RGB(20, 0, 0)), 1, 0.0f, 1);
            }
        }
        Td_PfCard(800.0f, 685.0f, 1695.0f, 1105.0f);
        Td_Words(848.0f, 744.0f, "MOST USED", TD_C, 36.0f, PF_SOFT, 0, 500.0f, 0);
        for (i = 0; i < 3; i++) {
            static char pct[3][8];
            f32 y = 832.0f + 98.0f * (f32)i;
            s32 part = st.state == 1 && st.usedTotal > 0 ? st.usedBattles[i] * 100 / st.usedTotal : 0;
            if (st.state != 1 || !st.usedName[i][0]) continue;
            sprintf(pct[i], "%d%%", part);
            Td_Words(848.0f, y, st.usedName[i], TD_C, 42.0f, PF_WHITE, 0, 620.0f, 1);
            Td_Words(1647.0f, y, pct[i], TD_C, 40.0f, PF_GOLD, 2, 0.0f, 1);
            Td_PfBar(848.0f, y + 32.0f, 1647.0f, 13.0f, (f32)part / 100.0f, TD_RGB(255, 196, 64));
        }
        if (st.state == 1 && !st.usedName[0][0]) Td_Words(1247.0f, 920.0f, "No online battles yet", TD_C, 34.0f, PF_SOFT, 1, 800.0f, 0);
        Td_PfCard(1728.0f, 685.0f, 2617.0f, 1105.0f);
        Td_Words(1776.0f, 744.0f, "TOP OF THE WEEK", TD_C, 36.0f, PF_SOFT, 0, 700.0f, 0);
        {
            static Bt4RankedEntry top[10];
            static char num[3][8], pts[3][16];
            static const u8 ball[3][3] = {{255, 196, 64}, {205, 214, 228}, {214, 138, 82}};
            s32 n = 0;
            if (!getenv("BT4_RENDER_TEST")) n = Port_RankedTopTen(top);
            else for (n = 0; n < 3; n++) { Ps_Copy(top[n].name, n == 0 ? "YAMI" : n == 1 ? "Geovany" : "EndyGer", sizeof(top[n].name)); top[n].rating = 1342 - 34 * n; }
            for (i = 0; i < n && i < 3; i++) {
                f32 y = 836.0f + 98.0f * (f32)i;
                char cc[4] = "";
                if (!getenv("BT4_RENDER_TEST")) Bt4Profile_TopCountryAt(i, cc);
                sprintf(num[i], "%d", i + 1);
                sprintf(pts[i], "%d", top[i].rating);
                Td_Disc(1811.0f, y, 35.0f, TD_RGB(ball[i][0], ball[i][1], ball[i][2]), TD_RGB(ball[i][0], ball[i][1], ball[i][2]));
                Td_Words(1811.0f, y + 2.0f, num[i], TD_B, 38.0f, PF_ONGOLD, 1, 0.0f, 1);
                if (cc[0]) Td_Flag(cc, 1872.0f, y - 17.0f, 51.0f, 34.0f, 0x80);
                Td_Words(cc[0] ? 1946.0f : 1882.0f, y, top[i].name, TD_C, 42.0f, PF_WHITE, 0, 440.0f, 1);
                Td_Words(2570.0f, y, pts[i], TD_B, 48.0f, PF_WHITE, 2, 0.0f, 1);
            }
            if (n <= 0) Td_Words(2172.0f, 920.0f, n == -2 ? "Loading Global Top..." : n == -1 ? "Global Top unavailable" : "No ranking published yet.", TD_C, 34.0f, PF_SOFT, 1, 800.0f, 0);
        }
    } else if (sTbProfTab == 1) {
        Td_PfCard(800.0f, 150.0f, 2617.0f, 638.0f);
        Td_Words(848.0f, 210.0f, "WEEKLY TROPHIES", TD_C, 38.0f, PF_SOFT, 0, 800.0f, 0);
        if (st.state == 1) {
            sprintf(small, Tb_Fmt("This week: %d/5 battles  \xC2\xB7  %d/3 rivals"), st.rated < 5 ? st.rated : 5, st.opponents < 3 ? st.opponents : 3);
            Td_Words(2570.0f, 210.0f, small, TD_C, 30.0f, st.eligible ? PF_GREEN : PF_DIM, 2, 900.0f, 1);
        }
        for (i = 0; i < 3; i++) {
            f32 cx = 1105.0f + 603.0f * (f32)i;
            s32 n = st.state == 1 ? st.trophies[i] : 0;
            Td_Trophy(cx, 384.0f, 1.8f, n > 0 ? i : 3);
            sprintf(count[i], "\xC3\x97%d", n);
            Td_Words(cx, 532.0f, count[i], TD_B, 68.0f, n == 0 ? PF_DIM : i == 0 ? PF_GOLD : PF_WHITE, 1, 0.0f, 1);
            Td_Words(cx, 598.0f, places[i], TD_C, 32.0f, PF_SOFT, 1, 400.0f, 0);
        }
        for (i = 0; i < 2; i++) {
            f32 x = 800.0f + 922.0f * (f32)i;
            s32 n = st.state == 1 ? (i == 0 ? st.gold : st.silver) : 0;
            Td_PfCard(x, 671.0f, x + 895.0f, 1105.0f);
            Td_Medal(x + 210.0f, 902.0f, 2.55f, i);
            sprintf(medal[i], "%d", n);
            Td_Words(x + 406.0f, 826.0f, medal[i], TD_B, 138.0f, i == 0 ? PF_GOLD : PF_WHITE, 0, 450.0f, 1);
            Td_Words(x + 408.0f, 952.0f, i == 0 ? "GOLD MEDALS" : "SILVER MEDALS", TD_C, 38.0f, PF_WHITE, 0, 450.0f, 0);
            Td_Words(x + 408.0f, 1010.0f, i == 0 ? "GOLD  \xC2\xB7  Wins" : "SILVER  \xC2\xB7  Losses", TD_C, 30.0f, PF_SOFT, 0, 450.0f, 0);
        }
    } else {
        static char *name[10] = {"First victory", "10 wins in a row", "100 Ranked wins", "50 online battles", "Top 10 of a week",
                                 "Unbeaten week", "5 weeks played", "Rematch won", "500 online battles", "Rivals of 3 continents"};
        static const s32 target[10] = {1, 10, 100, 50, 1, 1, 5, 1, 500, 3};
        static char part[10][24];
        sprintf(small, Tb_Fmt("%d of 10"), achGot);
        Td_Words(800.0f, 184.0f, small, TD_C, 46.0f, PF_WHITE, 0, 360.0f, 1);
        Td_PfBar(1220.0f, 176.0f, 2617.0f, 19.0f, (f32)achGot / 10.0f, TD_RGB(255, 196, 64));
        for (i = 0; i < 10; i++) {
            f32 x = 800.0f + 922.0f * (f32)(i % 2), y = 237.0f + 175.0f * (f32)(i / 2);
            s32 got = st.state == 1 && (s32)strlen(st.ach) > i && st.ach[i] == '1';
            s32 v = got ? target[i] : st.state == 1 ? st.achP[i] : 0;
            Td_PfBox(x, y, x + 895.0f, y + 152.0f, 30.0f, got ? Td_Rgba(255, 196, 64, 26) : Td_Rgba(255, 255, 255, 12),
                     got ? Td_Rgba(255, 196, 64, 120) : Td_Rgba(255, 255, 255, 26), 2.0f);
            Td_Trophy(x + 84.0f, y + 80.0f, 0.82f, got ? 0 : 3);
            Td_Words(x + 170.0f, y + 54.0f, name[i], TD_C, 42.0f, got ? PF_WHITE : PF_SOFT, 0, 540.0f, 0);
            if (got) {
                Td_Words(x + 855.0f, y + 54.0f, "EARNED", TD_C, 28.0f, PF_GREEN, 2, 170.0f, 0);
            } else {
                sprintf(part[i], "%d / %d", v, target[i]);
                Td_Words(x + 855.0f, y + 54.0f, part[i], TD_C, 32.0f, PF_SOFT, 2, 180.0f, 1);
            }
            Td_PfBar(x + 170.0f, y + 103.0f, x + 855.0f, 13.0f, (f32)v / (f32)target[i], got ? TD_RGB(255, 196, 64) : TD_RGB(120, 134, 172));
        }
    }
    sTdOwnCaption = sTb->mode != TB_NAME;
}
#else
static void Td_Profile(void) {
    extern int MenuTranslation_TboLanguage(void);
    static char *languages[4] = {"Automatic", "English", "Portugu\xC3\xAAs", "Espa\xC3\xB1ol"};
    static char value[32];
    s32 language = MenuTranslation_TboLanguage();

    Td_Page(sTbTitle[TB_PROFILE], 1, 0);
#ifdef __ANDROID__
    Td_Window(40.0f, 230.0f, 1990.0f, 950.0f, "PLAYER CARD");
#else
    Td_Window(40.0f, 230.0f, 1990.0f, 920.0f, "PLAYER CARD");
#endif
#ifdef __ANDROID__
    Td_Avatar(); /* (the face of the most used character; "1P" until there is one) */
#else
    Td_Disc(220.0f, 420.0f, 110.0f, TD_RGB(255, 220, 120), TD_RGB(255, 220, 120));
    Td_Disc(220.0f, 420.0f, 98.0f, TD_RGB(40, 100, 220), TD_RGB(40, 100, 220));
    Td_Words(220.0f, 422.0f, "1P", TD_B, 110.0f, Td_Ink(TD_RGB(255, 255, 255), TD_RGB(210, 230, 255), TD_RGB(10, 30, 90)), 1, 0.0f, 1);
#endif
    Td_Words(370.0f, 380.0f, (char *)Port_NetNameGet(), TD_B, 110.0f, Td_InkOuter(TD_RGB(240, 255, 242), TD_RGB(156, 244, 180), TD_RGB(0, 30, 10), TD_RGB(14, 4, 36), 3.0f), 0,
#ifdef __ANDROID__
             880.0f, 1); /* (room on the right for the country and the most used character) */
#else
             1500.0f, 1);
#endif
#ifdef __ANDROID__
    Td_ProfileStats();
    if (0)
#endif
    {   /* under the name: the rating, as the mock-up (when the ranked service has said it) */
        static char line[64];
        Bt4RankedView rv = {0};
        if (!getenv("BT4_RENDER_TEST")) {
            Port_RankedView(&rv);
        }
        if (rv.state == 1) {
            sprintf(line, Tb_Fmt("RATING %d"), rv.rating);
            Td_Words(376.0f, 470.0f, line, TD_C, 36.0f, TD_SKY(255), 0, 1500.0f, 1);
        } else {
            Td_Words(376.0f, 470.0f, "Loading Ranked status...", TD_C, 36.0f, TD_SKY(255), 0, 1500.0f, 0);
        }
    }
    if (language == 0) {
        Ps_Copy(value, (char *)PortOnline_Text("Automatic"), sizeof(value));
    } else {
        Ps_Copy(value, languages[language], sizeof(value));
    }
#ifdef __ANDROID__
    {   /* the Name row's hint: masked by default so screenshots/streams never leak the recovery code (press R1 to show) */
        static char hint[96];
        char code[24] = "";
        if (!getenv("BT4_RENDER_TEST")) Bt4Profile_RecoveryCode(code);
        if (code[0]) sprintf(hint, Tb_Fmt("Recovery code: %s"), sTbShowCode ? code : "****-****-****-**** (R1)");
        else Ps_Copy(hint, "Type Name", sizeof(hint));
        Td_Option(110.0f, 670.0f, 1910.0f, 780.0f, "Name", (char *)Port_NetNameGet(), 0, 1, sTb->prCur == PR_NAME, 1, hint, 1);
    }
    Td_Option(110.0f, 805.0f, 1910.0f, 915.0f, "Language", value, language, 4, sTb->prCur == PR_LANG, 2, "AUTOMATIC, ENGLISH, PORTUGU\xC3\x8AS, ESPA\xC3\x91OL", 1);
#else
    Td_Option(110.0f, 580.0f, 1910.0f, 710.0f, "Name", (char *)Port_NetNameGet(), 0, 1, sTb->prCur == PR_NAME, 1, "Type Name", 1);
    Td_Option(110.0f, 750.0f, 1910.0f, 880.0f, "Language", value, language, 4, sTb->prCur == PR_LANG, 2, "AUTOMATIC, ENGLISH, PORTUGU\xC3\x8AS, ESPA\xC3\x91OL", 1);
#endif
}

#endif

static void Td_Name(void) {
    static char line[40];
    static char count[16];

    Td_Back(150);
    Td_Panel(220.0f, 190.0f, 2492.0f, 1020.0f, 1, sTb->recovering ? "TYPE YOUR RECOVERY CODE" : "TYPE YOUR NAME");
    Td_Cell(280.0f, 286.0f, 2432.0f, 384.0f);
    Ps_Copy(line, sTb->typed, 40);
    Ps_Cat(line, (sTb->frames / 16) & 1 ? "_" : " ", 40);
    Td_Words(320.0f, 335.0f, line, TD_B, 70.0f, TD_GOLDC, 0, 1860.0f, 1);
    sprintf(count, "%d / %d", (int)sTb->typedLen, sTb->recovering ? 16 : TB_NAME_MAX);
    Td_Words(2396.0f, 335.0f, count, TD_C, 30.0f, TD_SOFT, 2, 0.0f, 1);
    Td_Keypad(340.0f, 420.0f, NAME_ROWS, NAME_PAD_KEYS, NAME_PAD_BTNS, NAME_PAD_NB, 212.0f, 70.0f, 16.0f, 54.0f, -1);
}

/* Quick Match as the template (02): the battles as two big cards (the Tag Team's three), the guide line under them,
   and the search's radar on the right; `searching` (the page of the search under way, TB_WAIT): its sweep turns, the
   time runs. */
static void Td_QuickLayout(s32 searching) {
    static char line[128], count[48];
    static char *cards[2][2] = {{"1 VS 1", "Single battle"}, {"TEAMS", "Team battle (up to 5 vs 5)"}};
    static char *tagCards[3] = {"FREE FOR ALL (6)", "2 VS 2", "5 VS 5"};
    s32 n = sTb->quickFromTag ? 3 : 2, i, secs = (sTb->frames - sTb->waitFrom) / 60;
    f32 cw = n == 3 ? 453.0f : 680.0f, gap = n == 3 ? 20.0f : 40.0f, px = 1560.0f, rx = px + 535.0f, ry = 720.0f, sweep;

    Td_Back(0);
    Td_Head(sTb->crossplay ? "CrossPlay - Mobile vs PC" : sTbTitle[TB_QUICK], sTb->crossplay ? "CrossPlay" : NULL);
    for (i = 0; i < n; i++) {
        f32 x = 80.0f + (f32)i * (cw + gap), y = 380.0f;
        s32 q = sTb->quickFromTag ? i + 1 : i, lit = q == sTb->queue;
        s32 waiting = getenv("BT4_RENDER_TEST") ? -1 : sTb->quickFromTag ? Port_TagQueueWaiting(i) : Port_LobbyQueueWaiting(i);

        if (searching && !lit) {
            continue; /* (while it searches: only the battle it searches for) */
        }
        Td_BigCard(x, y, x + cw, y + 480.0f, lit);
        Td_Badge(sTb->quickFromTag ? TD_IC_TT : i == 0 ? TD_IC_FFA : TD_IC_TEAM, x + cw * 0.5f, y + 160.0f, 100.0f, lit);
        Td_Words(x + cw * 0.5f, y + 330.0f, sTb->quickFromTag ? tagCards[i] : cards[i][0], TD_B, n == 3 ? 56.0f : 64.0f, lit ? TD_DARK_FLAT : TD_WHITE, 1,
                 cw - 60.0f, 0);
        if (waiting >= 0) {
            sprintf(count, Tb_Fmt("%d WAITING"), waiting);
            Td_Words(x + cw * 0.5f, y + 400.0f, count, TD_C, 32.0f, lit ? TD_NAVY2 : TD_SOFT, 1, cw - 60.0f, 1);
        } else if (!sTb->quickFromTag) {
            Td_Words(x + cw * 0.5f, y + 400.0f, cards[i][1], TD_C, 32.0f, lit ? TD_NAVY2 : TD_SOFT, 1, cw - 60.0f, 0);
        }
        if (lit && !searching && sTb->qkCur == 0) { /* (the cursor on the battles: ◀ ▶ on the chosen card) */
            Td_Words(x + 40.0f, y + 330.0f, "\xE2\x97\x80", TD_C, 34.0f, TD_NAVY, 1, 0.0f, 1);
            Td_Words(x + cw - 40.0f, y + 330.0f, "\xE2\x96\xB6", TD_C, 34.0f, TD_NAVY, 1, 0.0f, 1);
        }
    }
    /* the guide line */
    Td_Panel(80.0f, 900.0f, 1480.0f, 1040.0f, 0, NULL);
    Td_Guide(Td_Caption(), 120.0f, 945.0f, 1320.0f, 32.0f, 50.0f, 2);
    /* the radar */
    Td_Panel(px, 380.0f, 2630.0f, 1040.0f, 1, searching ? (sTb->crossplay ? "LOOKING FOR A PC RIVAL" : "LOOKING FOR A RIVAL") : (sTb->crossplay ? "MOBILE VS PC - DEDICATED" : "WAITING RIGHT NOW"));
    for (i = 0; i < 3; i++) {
        static const f32 r[3] = {220.0f, 160.0f, 100.0f};
        Td_Ring(rx, ry, r[i], 4.0f, Td_Rgba(255, 255, 255, 60 + 50 * i));
    }
    sweep = searching ? (f32)((sTb->frames * 3) % 360) : 0.0f;
    Td_Slice(rx, ry, 220.0f, -90.0f + sweep, -30.0f + sweep, Td_Rgba(250, 212, 80, 90));
    Td_Badge(TD_IC_ONLINE, rx, ry, 50.0f, 1);
    if (sTb->quickFromTag) {
        Ps_Copy(line, (char *)PortOnline_Text("Tag Team"), sizeof(line));
    } else {
        Ps_Copy(line, (char *)PortOnline_Text(sTb->region == 0 ? "Near you first" : sTbRegionName[sTb->region]), sizeof(line));
    }
    if (searching) {
        sprintf(count, "  \xC2\xB7  %d:%02d", (int)(secs / 60), (int)(secs % 60));
        Ps_Cat(line, count, sizeof(line));
    }
    if (!searching && !sTb->quickFromTag && sTb->qkCur == 1) { /* (the cursor on the region: its line on a gold chip, ◀ ▶) */
        f32 w = Td_WordsW(line, TD_C, 30.0f) + 140.0f;
        Td_Nine(TBO_TD_CHIP_ON, rx - w * 0.5f, 980.0f - 34.0f, rx + w * 0.5f, 980.0f + 34.0f, 14.0f, 14.0f + 18.0f, 0x80);
        Td_Words(rx - w * 0.5f + 34.0f, 980.0f, "\xE2\x97\x80", TD_C, 28.0f, TD_NAVY, 1, 0.0f, 1);
        Td_Words(rx + w * 0.5f - 34.0f, 980.0f, "\xE2\x96\xB6", TD_C, 28.0f, TD_NAVY, 1, 0.0f, 1);
        Td_Words(rx, 980.0f, line, TD_C, 30.0f, TD_NAVY, 1, 0.0f, 1);
    } else {
        Td_Words(rx, 980.0f, line, TD_C, 30.0f, TD_SOFT, 1, 1000.0f, 1);
    }
}

static void Td_Quick(void) {
    Td_QuickLayout(0);
}

/* clean animated radar panel shared across search/wait/spar screens */
static void Td_RadarPanel(f32 x0, f32 y0, f32 x1, f32 y1, char *title, char *status, s32 spin) {
    f32 cx = (x0 + x1) * 0.5f, cy = (y0 + y1) * 0.5f + 10.0f, sweep;
    s32 i;

    Td_Panel(x0, y0, x1, y1, 1, title);
    for (i = 0; i < 3; i++) {
        static const f32 r[3] = {206.0f, 148.0f, 92.0f};
        Td_Ring(cx, cy, r[i], 4.0f, Td_Rgba(255, 224, 160, 56 + 44 * i));
    }
    sweep = spin ? (f32)((sTb->frames * 3) % 360) : 0.0f;
    Td_Slice(cx, cy, 206.0f, -90.0f + sweep, -30.0f + sweep, Td_Rgba(255, 198, 72, 92));
    Td_Badge(TD_IC_ONLINE, cx, cy, 48.0f, 1);
    if (status != NULL && status[0] != 0) {
        Td_Nine(TBO_TD_CHIP_ON, cx - 230.0f, y1 - 88.0f, cx + 230.0f, y1 - 28.0f, 14.0f, 30.0f, 0x80);
        Td_Words(cx, y1 - 58.0f, status, TD_C, 30.0f, TD_NAVY, 1, 420.0f, 1);
    }
}

/* searching, a room open, joining one; the rival found */
static void Td_Wait(void) {
    static char line[96], region[64];
    s32 secs = (sTb->frames - sTb->waitFrom) / 60, i;
    const char *code = Port_LobbyCode();
    char *title = sTbTitle[TB_WAIT];

    if (sTb->mode == TB_WAIT && !sTb->found && sTb->host != 2) {
        title = sTb->host ? "Room Open" : "Joining Room";
    }
    if (sTb->host == 2) {
        title = sTb->waitBack == TB_RANKED ? "Ranked" : "Quick Match";
    }
    if (sTb->found) { /* the rival is here: clean VS clash */
        const char *from = Port_LobbyRivalRegion();
        Td_Page(title, 0, 0);
        Td_Words(1356.0f, 388.0f, "YOUR RIVAL IS HERE!", TD_B, 96.0f, Td_Ink(TD_RGB(200, 255, 180), TD_RGB(96, 232, 130), TD_RGB(14, 52, 24)), 1, 2400.0f, 0);
        Td_Disc(1356.0f, 690.0f, 320.0f, Td_Rgba(255, 174, 48, 120), Td_Rgba(255, 174, 48, 0));
        Td_Panel(80.0f, 480.0f, 1130.0f, 900.0f, 1, NULL);
        Td_Nine(TBO_TD_CHIP_ON, 136.0f, 528.0f, 260.0f, 584.0f, 14.0f, 30.0f, 0x80);
        Td_Words(198.0f, 556.0f, "1P", TD_B, 38.0f, TD_NAVY, 1, 0.0f, 1);
        Td_Words(136.0f, 692.0f, (char *)Port_NetNameGet(), TD_B, 96.0f, TD_GOLDC, 0, 940.0f, 1);
        Td_Words(136.0f, 792.0f, "READY FOR BATTLE", TD_C, 30.0f, TD_PALE, 0, 940.0f, 0);

        Td_Panel(1582.0f, 480.0f, 2632.0f, 900.0f, 1, NULL);
        Td_Nine(TBO_TD_CHIP, 2452.0f, 528.0f, 2576.0f, 584.0f, 2.0f, 18.0f, 0x80);
        Td_Words(2514.0f, 556.0f, "2P", TD_B, 38.0f, TD_WHITE, 1, 0.0f, 1);
        Td_Words(2576.0f, 650.0f, "YOUR RIVAL IS FROM", TD_C, 32.0f, TD_SOFT, 2, 940.0f, 0);
        Tb_Upper(region, from, sizeof(region));
        Td_Words(2576.0f, 756.0f, region[0] ? region : "ONLINE", TD_B, 92.0f, TD_WHITE, 2, 940.0f, 1);

        Td_Words(1356.0f, 696.0f, "VS", TD_B, 250.0f, Td_InkOuter(TD_RGB(255, 250, 210), TD_RGB(255, 132, 24), TD_RGB(110, 22, 6), TD_RGB(24, 8, 12), 6.0f), 1, 0.0f, 1);
        return;
    }
    if (sTb->host == 2 && sTb->waitBack != TB_RANKED) { /* the Quick Match search: its page, the radar turning */
        Td_QuickLayout(1);
        return;
    }
    Td_Page(title, 1, 0);
    if (sTb->host == 2) {
        s32 n = sTb->waitBack == TB_RANKED ? TB_RANKED_WAITING : Port_LobbyQueueWaiting(sTb->queue), widen = Port_LobbyWiden();
        char *l1 = "THE SERVICE PAIRS YOU", *l2 = "WITH THE NEXT RIVAL";
        Td_Panel(80.0f, 360.0f, 1480.0f, 1040.0f, 1, "SEARCHING");
        Td_Words(140.0f, 510.0f, sTb->waitBack != TB_RANKED && sTb->queue ? "TEAMS" : "ONE ON ONE", TD_B, 110.0f, TD_GOLDC, 0, 1280.0f, 0);
        if (sTb->region > 0 && sTb->region < QK_REGIONS - 1 && widen > 0 && secs >= widen) {
            l1 = "NO ONE THERE:"; l2 = "SEARCHING EVERYWHERE";
        } else if (sTb->region > 0 && sTb->region < QK_REGIONS - 1) {
            l1 = "PLAYERS IN"; l2 = sTbRegionName[sTb->region];
        } else if (sTb->region == 0 && widen > 0 && secs >= widen) {
            l1 = "NO ONE NEARBY:"; l2 = "SEARCHING EVERYWHERE";
        } else if (sTb->region == 0 && widen > 0) {
            l1 = "LOOKING FOR A RIVAL"; l2 = "NEAR YOU FIRST";
        }
        Td_Cell(140.0f, 608.0f, 1420.0f, 770.0f);
        Td_Words(184.0f, 666.0f, l1, TD_C, 38.0f, TD_WHITE, 0, 1200.0f, 0);
        Td_Words(184.0f, 722.0f, l2, TD_C, 36.0f, TD_GOLDC, 0, 1200.0f, 0);
        if (n > 0) {
            sprintf(line, Tb_Fmt("%d IN THIS QUEUE"), (int)n);
            Td_Words(140.0f, 846.0f, line, TD_C, 38.0f, TD_TEXT(126, 240, 162), 0, 1280.0f, 1);
        }
        Td_Words(140.0f, 946.0f, "The match starts the moment your rival arrives.", TD_C, 28.0f, TD_SOFT, 0, 1280.0f, 0);
        sprintf(line, Tb_Fmt("SEARCHING...  %d:%02d"), (int)(secs / 60), (int)(secs % 60));
    } else if (sTb->host) {
        Td_Panel(80.0f, 360.0f, 1480.0f, 1040.0f, 1, "ROOM CODE");
        if (code[0] != 0) {
            char ch[2] = {0, 0};
            for (i = 0; i < 6; i++) {
                f32 tx = 140.0f + 216.0f * (f32)i;
                Td_Tile(tx, 500.0f, tx + 194.0f, 690.0f, 0x80);
                ch[0] = code[i];
                Td_Words(tx + 97.0f, 598.0f, ch, TD_B, 110.0f, TD_DARK_FLAT, 1, 0.0f, 1);
            }
            Td_Words(140.0f, 776.0f, "GIVE THIS CODE TO YOUR RIVAL", TD_C, 36.0f, TD_PALE, 0, 1280.0f, 0);
        } else {
            Td_Words(140.0f, 560.0f, "GETTING A CODE...", TD_B, 86.0f, TD_GOLDC, 0, 1280.0f, 0);
            Td_Words(140.0f, 670.0f, "ASKING THE MATCHMAKING SERVICE", TD_C, 34.0f, TD_SOFT, 0, 1280.0f, 0);
        }
        if (Port_LobbyOther()) {
            Td_Words(140.0f, 860.0f, "ANOTHER VERSION TRIED", TD_C, 32.0f, TD_TEXT(255, 160, 120), 0, 1280.0f, 0);
        }
        sprintf(line, Tb_Fmt("WAITING...  %d:%02d"), (int)(secs / 60), (int)(secs % 60));
    } else {
        char ch[2] = {0, 0};
        Td_Panel(80.0f, 360.0f, 1480.0f, 1040.0f, 1, "JOINING ROOM");
        for (i = 0; i < 6; i++) {
            f32 tx = 140.0f + 216.0f * (f32)i;
            Td_Tile(tx, 500.0f, tx + 194.0f, 690.0f, sTb->code[i] ? 0x80 : 0x30);
            ch[0] = sTb->code[i];
            Td_Words(tx + 97.0f, 598.0f, ch, TD_B, 110.0f, TD_DARK_FLAT, 1, 0.0f, 1);
        }
        Td_Words(140.0f, 776.0f, "LOOKING FOR THE HOST...", TD_C, 38.0f, TD_PALE, 0, 1280.0f, 0);
        sprintf(line, Tb_Fmt("WAITING...  %d:%02d"), (int)(secs / 60), (int)(secs % 60));
    }
    Td_RadarPanel(1560.0f, 360.0f, 2632.0f, 1040.0f, sTb->host == 2 ? "LOOKING FOR A RIVAL" : "CONNECTION", line, 1);
}

static void Td_Spar(void) {
    static char line[64];
    s32 secs = (sTb->frames - sTb->waitFrom) / 60;

    Td_Page("SPARRING AT THE TOURNAMENT", 1, 0);
    Td_Panel(80.0f, 360.0f, 1480.0f, 1040.0f, 0, "SPARRING AT THE TOURNAMENT");
    Td_SetRow(130.0f, 476.0f, 1430.0f, 586.0f, sTb->spCur == 0, "You", Tb_Fighter(sTb->spMe), 1, 1);
    Td_SetRow(130.0f, 616.0f, 1430.0f, 726.0f, sTb->spCur == 1, "Partner", Tb_Fighter(sTb->spFoe), 1, 1);
    Td_Row(130.0f, 780.0f, 1430.0f, 896.0f, sTb->spCur == 2, "Start Training", TD_IC_FFA, 58.0f);
    Td_Words(136.0f, 960.0f, "The match starts the moment your rival arrives.", TD_C, 28.0f, TD_SOFT, 0, 1280.0f, 0);
    sprintf(line, Tb_Fmt("SEARCHING  %d:%02d"), (int)(secs / 60), (int)(secs % 60));
    Td_RadarPanel(1560.0f, 360.0f, 2632.0f, 1040.0f, sTb->host == 2 ? "QUICK MATCH SEARCH" : "JOINING A LOBBY", line, 1);
}

static void Td_Tag(void) {
    static char value[48], summary[64];
    s32 i;

    Td_Page(sTbTitle[TB_TAG], 1, 0);
    if (!sTb->tagSetup) {
        static char *entry[4] = {"Quick Match", "Create Room", "Join Room", "Local Room"};
        static char *sub[4] = {"FIND A TEAM BATTLE NOW", "YOUR RULES, YOUR TEAMS", "ENTER A ROOM CODE", "PLAY ON THIS DEVICE"};
        static const s32 icon[4] = {TD_IC_FFA, TD_IC_TEAM, TD_IC_ONLINE, TD_IC_TT};
        for (i = 0; i < Tb_TagEntries(); i++) {
            f32 x0 = 80.0f + 1304.0f * (f32)(i % 2), y0 = 364.0f + 356.0f * (f32)(i / 2);
            s32 lit = i == sTb->tagCur;
            Td_BigCard(x0, y0, x0 + 1248.0f, y0 + 316.0f, lit);
            Td_Badge(icon[i], x0 + 144.0f, y0 + 158.0f, 84.0f, lit);
            Td_Words(x0 + 272.0f, y0 + 128.0f, entry[i], TD_B, 72.0f, lit ? TD_DARK_FLAT : TD_WHITE, 0, 910.0f, 0);
            Td_Words(x0 + 272.0f, y0 + 204.0f, sub[i], TD_C, 30.0f, lit ? TD_NAVY2 : TD_SOFT, 0, 910.0f, 0);
        }
        return;
    }
    {
        static char *labels[8] = {"Mode", "Team 1", "Team 2", "Time Limit", "Empty Slots", "CPU Difficulty", "Create Room", "Join Room"};
        static char *modes[4] = {"2 vs 2", "5 vs 5", "Free for All", "Custom Teams"};
        s32 slot = 0, squads = Tb_TagSquads();
        for (i = 0; i < 8; i++) {
            s32 arrows = 1;
            char *label = labels[i];
            if (i == 6) continue; /* (Create Room: the right-panel primary button) */
            if (sTb->tagPreset != 3 && !squads && (i == 1 || i == 2)) continue;
            value[0] = 0;
            if (i == 0) Ps_Copy(value, modes[sTb->tagPreset], 48);
            if ((i == 1 || i == 2) && !squads) sprintf(value, (char *)PortOnline_Text("%d slots"), i == 1 ? sTb->tagLeft : sTb->tagRight);
            if (i == 1 && squads) {
                label = "Teams";
                sprintf(value, "%d", (int)sTb->tagTeams);
            }
            if (i == 2 && squads) {
                label = "Team Size";
                sprintf(value, Tb_Fmt(sTb->tagTeamSize == 1 ? "%d fighter" : "%d fighters"), (int)sTb->tagTeamSize);
            }
            if (i == 3) Ps_Copy(value, sTagTime[sTb->time], 48);
            if (i == 4) Ps_Copy(value, sTb->tagCPU ? "CPU" : "Open", 48);
            if (i == 5) Ps_Copy(value, sTagDifficulty[sTb->tagDifficulty], 48);
            if (i == 7) arrows = 0;
            {
                f32 y = 360.0f + 96.0f * (f32)slot;
                Td_SetRow(80.0f, y, 1560.0f, y + 84.0f, i == sTb->tagCur, label, i == 7 ? NULL : value, arrows, 1);
            }
            slot++;
        }
        Td_Panel(1640.0f, 360.0f, 2632.0f, 1040.0f, 1, sTb->tagLocal ? "LOCAL MATCH" : "CREATE MATCH");
        Td_Words(1696.0f, 496.0f, modes[sTb->tagPreset], TD_B, 78.0f, TD_GOLDC, 0, 880.0f, 0);
        if (sTb->tagPreset == 2) {
            Ps_Copy(summary, (char *)PortOnline_Text("FREE FOR ALL (6)"), sizeof(summary));
        } else {
            s32 l = sTb->tagPreset == 0 ? 2 : sTb->tagPreset == 1 ? 5 : sTb->tagLeft;
            s32 r = sTb->tagPreset == 0 ? 2 : sTb->tagPreset == 1 ? 5 : sTb->tagRight;
            sprintf(summary, "%d vs %d  \xC2\xB7  %s", (int)l, (int)r, PortOnline_Text(sTagTime[sTb->time]));
        }
        Td_Cell(1696.0f, 558.0f, 2576.0f, 680.0f);
        Td_Words(1734.0f, 600.0f, summary, TD_C, 34.0f, TD_WHITE, 0, 810.0f, 1);
        Td_Words(1734.0f, 648.0f, sTb->tagCPU ? "Empty Slots: CPU" : "Empty Slots: Open", TD_C, 26.0f, TD_SOFT, 0, 810.0f, 0);
        Td_Row(1696.0f, 740.0f, 2576.0f, 852.0f, sTb->tagCur == 6, labels[6], TD_IC_TT, 58.0f);
        Td_Words(1696.0f, 924.0f, "2 vs 2, 5 vs 5, Free for All or Custom Teams.", TD_C, 28.0f, TD_PALE, 0, 880.0f, 0);
        sTdOwnCaption = 1;
    }
}

static f32 sTdTagStep = 94.0f; /* the room's places, one from the next (pixels) */
/* the colour of a team of a Local Room's Free for All in teams (Port_TagSquad): blue and red as Team 1 and 2, then
   green, gold and violet */
static u32 Td_SquadColor(s32 squad) {
    static const u8 rgb[5][3] = {{60, 120, 255}, {255, 70, 60}, {70, 200, 90}, {240, 190, 40}, {170, 90, 240}};
    const u8 *c = rgb[squad % 5];

    return TD_RGB(c[0], c[1], c[2]);
}
static void Td_TagRoom(void) {
    static char line[128];
    s32 i, team, local = !strcmp(Port_TagCode(), "LOCAL0");

    if (sTb->tagQuick && Port_TagPhase() < 2) {
        s32 seconds = sTb->modeT / 60;
        Td_Page("Quick Match", 1, 0);
        Td_Panel(80.0f, 360.0f, 1480.0f, 1040.0f, 1, "QUICK MATCH");
        Td_Words(140.0f, 520.0f, Port_TagFreeForAll() ? "FREE FOR ALL" : "TAG TEAM", TD_B, 110.0f, TD_GOLDC, 0, 1280.0f, 0);
        Td_Cell(140.0f, 620.0f, 1420.0f, 750.0f);
        Td_Words(184.0f, 685.0f, Port_TagPhase() ? "Connecting players..." : "Searching for players...", TD_C, 40.0f, TD_WHITE, 0, 1200.0f, 0);
        sprintf(line, "%d:%02d", seconds / 60, seconds % 60);
        Td_RadarPanel(1560.0f, 360.0f, 2632.0f, 1040.0f, "LOOKING FOR A RIVAL", line, 1);
        return;
    }
    Td_Page(sTbTitle[TB_TAG_ROOM], 0, 0);
    if (sTb->tagChatTyping) {
        Td_Panel(160.0f, 344.0f, 2552.0f, 1040.0f, 1, "ROOM CHAT");
        for (i = 0; i < Port_TagChatCount(); i++) {
            Td_Words(216.0f, 444.0f + 58.0f * (f32)i, (char *)Port_TagChatLine(i), TD_C, 34.0f, TD_PALE, 0, 2280.0f, 1);
        }
        Td_Cell(216.0f, 904.0f, 2496.0f, 996.0f);
        if (sTb->tagChatLen) {
            Td_Words(256.0f, 950.0f, sTb->tagChat, TD_C, 40.0f, TD_GOLDC, 0, 2180.0f, 1);
        } else {
            Td_Words(256.0f, 950.0f, "Type a message...", TD_C, 40.0f, TD_SOFT, 0, 2180.0f, 0);
        }
        return;
    }
    for (team = 0; team < 2; team++) {
        f32 x0 = team ? 1392.0f : 80.0f;
        Td_Panel(x0, 344.0f, x0 + 1240.0f, 892.0f, team == 0, Port_TagSquad(0) >= 0 ? "TEAMS" : Port_TagFreeForAll() ? "FIGHTERS" : team ? "TEAM 2" : "TEAM 1");
        sprintf(line, Tb_Fmt(Port_TagTeamCount(team) == 1 ? "%d fighter" : "%d fighters"), Port_TagTeamCount(team));
        Td_Words(x0 + 1196.0f, 400.0f, line, TD_C, 28.0f, TD_PALE, 2, 0.0f, 1);
    }
    {
        s32 a = Port_TagTeamSlots(0), b = Port_TagTeamSlots(1), rows = a > b ? a : b;
        sTdTagStep = rows > 5 ? 430.0f / (f32)rows : 86.0f;
    }
    for (i = 0; i < Port_TagSlots(); i++) {
        const char *name = Port_TagPlayerName(i);
        s32 t = Port_TagTeam(i), k = Port_TagTeamIndex(i), occupied = name[0] != 0, cpu = Port_TagCPU(i);
        s32 on = !sTb->tagRoomAction && i == sTb->tagRoomCur, moving = i == sTb->tagMoving, squad = Port_TagSquad(i);
        f32 step = sTdTagStep, h = step - 12.0f, y = 442.0f + step * (f32)k, x0 = t ? 1392.0f : 80.0f;
        u32 col = squad >= 0 ? Td_SquadColor(squad) : t ? TD_RGB(224, 72, 68) : TD_RGB(246, 178, 56), dim = TD_RGB(92, 64, 72);
        static char tag[8];

        if (on || moving) {
            Td_Nine(TBO_TD_CHIP_ON, x0 + 40.0f, y, x0 + 1200.0f, y + h, 10.0f, 26.0f, 0x80);
        } else {
            Td_Cell(x0 + 40.0f, y, x0 + 1200.0f, y + h);
            Td_Rect(x0 + 44.0f, y + 6.0f, x0 + 54.0f, y + h - 6.0f, occupied && !cpu ? col : dim, occupied && !cpu ? col : dim);
        }
        if (squad >= 0) {
            Td_Rect(x0 + 78.0f, y + h * 0.16f, x0 + 134.0f, y + h * 0.84f, col, col);
            sprintf(tag, "%d", (int)squad + 1);
            Td_Words(x0 + 106.0f, y + h * 0.5f, tag, TD_B, 34.0f * (h < 56.0f ? h / 56.0f : 1.0f), Td_Ink(TD_RGB(255, 255, 255), TD_RGB(230, 230, 255), TD_NONE), 1, 0.0f, 1);
        } else {
            sprintf(tag, "%dP", k + 1);
            Td_Words(x0 + 106.0f, y + h * 0.5f, tag, TD_B, 34.0f * (h < 56.0f ? h / 56.0f : 1.0f), on || moving ? TD_DARK_FLAT : occupied && !cpu ? TD_GOLDC : TD_SOFT, 1, 0.0f, 1);
        }
        if (cpu) {
            sprintf(line, "CPU %02d", k + 1);
        } else {
            Ps_Copy(line, name[0] ? (char *)name : (char *)PortOnline_Text("Empty"), sizeof(line));
        }
        Td_Words(x0 + 170.0f, y + h * 0.5f, line, TD_B, 46.0f * (h < 64.0f ? h / 64.0f : 1.0f),
                 on || moving ? TD_DARK_FLAT : occupied ? TD_WHITE : TD_SOFT, 0, 720.0f, 1);
        if (cpu) {
            Td_Words(x0 + 1168.0f, y + h * 0.5f, sTagDifficulty[Port_TagDifficulty(i)], TD_C, 28.0f, on || moving ? TD_NAVY : TD_PALE, 2, 240.0f, 0);
        }
    }
    if (!local) {
        Td_Panel(80.0f, 924.0f, 1320.0f, 1044.0f, 0, NULL);
        Td_Words(132.0f, 984.0f, "ROOM CODE", TD_C, 30.0f, TD_SOFT, 0, 0.0f, 0);
        Td_Words(430.0f, 984.0f, (char *)Port_TagCode(), TD_B, 70.0f, TD_GOLDC, 0, 840.0f, 1);
    }
    Td_Row(local ? 740.0f : 1392.0f, 928.0f, local ? 1972.0f : 2632.0f, 1040.0f, sTb->tagRoomAction,
           Port_TagHost() ? "Choose Fighters" : "Waiting for host", TD_IC_TT, 56.0f);
}

static void Td_Block(void) {
    s32 tag = sTb->blockBack == TB_TAG || (sTb->blockBack == TB_JOIN && sTb->tagJoin);
    static char parts[96];

    Td_Back(160);
    Td_Panel(356.0f, 240.0f, 2356.0f, 980.0f, 1, tag ? "Unable to Connect" : "Cannot Go Online");
    Td_Tri(536.0f, 404.0f, 646.0f, 600.0f, 426.0f, 600.0f, TD_RGB(110, 40, 12));
    Td_Tri(536.0f, 418.0f, 634.0f, 592.0f, 438.0f, 592.0f, TD_RGB(255, 194, 54));
    Td_Words(536.0f, 548.0f, "!", TD_B, 114.0f, TD_DARK_FLAT, 1, 0.0f, 1);
    if (tag) {
        Td_Words(720.0f, 430.0f, "Tag Team requires matching BT4 builds", TD_C, 40.0f, TD_WHITE, 0, 1560.0f, 0);
        Td_Words(720.0f, 492.0f, "and the same B14 Rev2 data on every computer.", TD_C, 40.0f, TD_WHITE, 0, 1560.0f, 0);
        Td_Words(720.0f, 564.0f, "Game data verification has not passed.", TD_C, 38.0f, TD_GOLDC, 0, 1560.0f, 0);
        Td_Words(720.0f, 626.0f, "Check your game files, then try again.", TD_C, 34.0f, TD_PALE, 0, 1560.0f, 0);
    } else {
        const char *t = Port_DataFingerprintText(), *m = t;
        s32 n;
        while (*m != 0 && strncmp(m, "modified:", 9) != 0) m++;
        if (*m != 0) {
            Ps_Copy(parts, "Changed: ", 96);
            Ps_Cat(parts, m + 10, 9 + 81);
        } else if (Port_DataFingerprint(NULL) == 1) {
            Ps_Copy(parts, "Your data differs from BT4 B14 Rev2.", 96);
        } else {
            Ps_Copy(parts, "BT4 data verification has not passed.", 96);
        }
        for (n = 0; parts[n] != 0; n++) if (parts[n] == ',') parts[n] = ' ';
        Td_Words(720.0f, 420.0f, "Online matches are only between", TD_C, 40.0f, TD_WHITE, 0, 1560.0f, 0);
        Td_Words(720.0f, 478.0f, "two matching BT4 B14 Rev2 builds.", TD_C, 40.0f, TD_WHITE, 0, 1560.0f, 0);
        Td_Words(720.0f, 546.0f, parts, TD_C, 36.0f, TD_GOLDC, 0, 1560.0f, 0);
        Td_Words(720.0f, 610.0f, "Use this BT4 build on both computers.", TD_C, 34.0f, TD_PALE, 0, 1560.0f, 0);
        Td_Words(720.0f, 668.0f, "(Original BT3 and other mods use different data.)", TD_C, 30.0f, TD_SOFT, 0, 1560.0f, 0);
    }
    Td_Row(996.0f, 804.0f, 1716.0f, 916.0f, 1, "BACK", -1, 58.0f);
}

/* the lobby (Versus or Tournament): clean 3-column widescreen layout (Rules | Players | Code & Actions) */
static void Td_Lobby(void) {
    static char line[96];
    PortLobbyView *v = &sTbLv;
    s32 i, k, watch = 0;

    Td_Page(v->mode ? "Tournament" : sTbTitle[TB_LOBBY], 0, 0);
    if (v->state != 2) {
        return;
    }
    for (i = v->entrants; i < LB_ROWS; i++) watch += v->taken[i];
    /* column 1: rules */
    Td_Panel(80.0f, 344.0f, 980.0f, 1048.0f, 0, v->owner ? "RULES" : "RULES (THE OWNER'S)");
    for (i = 0; i < LB_RULES; i++) {
        f32 y = 436.0f + 98.0f * (f32)i;
        s32 on = sTb->lbCol == 1 && sTb->lbRight == i && !sTb->lbChat;
        s32 canEdit = v->owner && v->phase == 0 && !Tb_RuleFixed(i);
        Tb_RuleValue(line, i);
        Td_SetRow(112.0f, y, 948.0f, y + 84.0f, on, Tb_RuleName(i), line, canEdit, 1);
    }
    /* column 2: players & spectators */
    if (v->mode) {
        sprintf(line, Tb_Fmt("PLAYERS  %d / %d"), (int)v->entrantCount, (int)v->entrants);
    } else {
        Ps_Copy(line, "PLAYERS", sizeof(line));
    }
    Td_Panel(1016.0f, 344.0f, 1988.0f, 1048.0f, 1, line);
    for (i = 0; i < LB_ROWS; i++) {
        f32 y = 436.0f + 72.0f * (f32)i;
        s32 on = sTb->lbCol == 0 && i == sTb->lbPlace && !sTb->lbChat;
        static char tag[8];
        if (i < v->entrants) {
            sprintf(tag, v->mode ? "%d" : "%dP", (int)(i + 1));
        } else {
            sprintf(tag, "%d", (int)(i - v->entrants + 1));
        }
        if (on) {
            Td_Nine(TBO_TD_CHIP_ON, 1052.0f, y, 1952.0f, y + 60.0f, 10.0f, 24.0f, 0x80);
        } else if (i == sTb->lbPicked) {
            Td_Nine(TBO_TD_CHIP_ON, 1052.0f, y, 1952.0f, y + 60.0f, 12.0f, 26.0f, 0x80);
        } else {
            Td_Cell(1052.0f, y, 1952.0f, y + 60.0f);
        }
        Td_Words(1100.0f, y + 30.0f, tag, TD_B, 34.0f, on || i == sTb->lbPicked ? TD_DARK_FLAT : i < v->entrants ? TD_GOLDC : TD_SOFT, 1, 0.0f, 1);
        if (v->taken[i]) {
            Td_Words(1152.0f, y + 30.0f, v->name[i], TD_B, 42.0f, on || i == sTb->lbPicked ? TD_DARK_FLAT : i == v->me ? TD_GOLDC : TD_WHITE, 0, 520.0f, 1);
            if (v->isOwner[i]) {
                Td_Nine(TBO_TD_CHIP_ON, 1712.0f, y + 10.0f, 1852.0f, y + 50.0f, 10.0f, 22.0f, 0x80);
                Td_Words(1782.0f, y + 30.0f, "OWNER", TD_C, 22.0f, TD_NAVY, 1, 120.0f, 0);
            }
            if (v->ready[i] && !v->mode) {
                Td_Disc(1908.0f, y + 30.0f, 12.0f, TD_RGB(80, 240, 126), TD_RGB(50, 200, 96));
            }
        } else {
            Td_Words(1152.0f, y + 30.0f, i == sTb->lbPicked ? "" : "EMPTY", TD_C, 30.0f, TD_SOFT, 0, 0.0f, 0);
        }
        if (i == v->entrants - 1 && v->entrants < LB_ROWS) {
            sprintf(line, Tb_Fmt("SPECTATORS  %d / %d"), (int)watch, (int)(LB_ROWS - v->entrants));
            Td_Words(1944.0f, 400.0f, line, TD_C, 24.0f, TD_PALE, 2, 0.0f, 1);
        }
    }
    /* column 3: room code & action buttons */
    Td_Panel(2024.0f, 344.0f, 2632.0f, 540.0f, 1, NULL);
    if (v->code[0] != 0) {
        Td_Words(2066.0f, 392.0f, "LOBBY CODE", TD_C, 26.0f, TD_SOFT, 0, 0.0f, 0);
        Td_Words(2066.0f, 464.0f, v->code, TD_B, 78.0f, TD_GOLDC, 0, 520.0f, 1);
    } else if (v->owner && v->port > 0) {
        const char *lan = Port_NetLanAddress();
        Td_Words(2066.0f, 392.0f, "PORT", TD_C, 26.0f, TD_SOFT, 0, 0.0f, 0);
        sprintf(line, "%d", (int)v->port);
        Td_Words(2066.0f, 456.0f, line, TD_B, 64.0f, TD_GOLDC, 0, 220.0f, 1);
        Td_Words(2066.0f, 506.0f, lan[0] != 0 ? (char *)lan : "-", TD_C, 28.0f, TD_TEXT(126, 240, 162), 0, 520.0f, 1);
    } else {
        Td_Words(2066.0f, 444.0f, "JOINED BY ADDRESS", TD_B, 46.0f, TD_GOLDC, 0, 520.0f, 0);
    }
    if (v->phase || v->tour != 0) {
        Td_Words(2590.0f, 392.0f, v->phase ? "A MATCH IS ON" : v->tour == 1 ? "TOURNAMENT ON" : "TOURNAMENT OVER", TD_C, 22.0f, TD_TEXT(126, 240, 162), 2, 0.0f, 0);
    }
    for (k = 0; k < 4; k++) {
        s32 act = Tb_LobbyAct(k), on = sTb->lbCol == 1 && sTb->lbRight == LB_BTN + k && !sTb->lbChat;
        f32 y = 572.0f + 122.0f * (f32)k;
        if (act == 0) continue;
        Td_Row(2024.0f, y, 2632.0f, y + 104.0f, on, Tb_LobbyActName(act), -1, 48.0f);
    }
}

/* a lobby's windows over its page: connecting or closed, a place's menu, the yes / no questions; the chat's keypad */
static void Td_LobbyWin(void) {
    PortLobbyView *v = &sTbLv;
    static char line[256];
    s32 i;

    if (v->state == 1 || v->state == 3) {
        Td_Back(150);
        Td_Panel(556.0f, 310.0f, 2156.0f, 890.0f, 1, v->state == 1 ? (v->owner ? "Opening the Lobby" : "Joining the Lobby") : "No Longer in the Lobby");
        if (v->state == 1) {
            Td_Words(1356.0f, 600.0f, !v->owner ? "Looking for the lobby's owner..." : v->port > 0 ? "Opening the port..." : "Asking the matchmaking service for a code...",
                     TD_C, 42.0f, TD_WHITE, 1, 1460.0f, 0);
        } else {
            static char lines[3][160];
            s32 n;
            if (v->error[0] != 0) {
                Tb_LobbyLine(line, 256, v->error);
            } else {
                Tb_LobbyLine(line, 256, "The lobby is closed.");
            }
            n = Td_Wrap(line, lines, 40.0f, 1420.0f);
            for (i = 0; i < n && i < 3; i++) {
                Td_Words(1356.0f, 540.0f + 64.0f * (f32)i, lines[i], TD_C, 40.0f, TD_WHITE, 1, 1460.0f, 1);
            }
        }
        return;
    }
    if (sTb->lbPop == LB_POP_MEMBER || sTb->lbPop == LB_POP_LEAVE || sTb->lbPop == LB_POP_CALLOFF) {
        s32 count = Tb_LobbyPopCount(), ask = sTb->lbPop != LB_POP_MEMBER;
        f32 in = Tb_LobbyPopIn(), y0 = 280.0f, x0 = 606.0f, x1 = 2106.0f;
        f32 y1 = y0 + 270.0f + 122.0f * (f32)count;

        Ps_SetShift((1.0f - in) * -200.0f);
        Td_Back(160);
        if (sTb->lbPop == LB_POP_CALLOFF) {
            Td_Panel(x0, y0, x1, y1, 1, "Call Off the Tournament?");
            Td_Words(1356.0f, y0 + 150.0f, "Its bracket is lost; the lobby is Versus again.", TD_C, 38.0f, TD_PALE, 1, 1380.0f, 0);
        } else if (sTb->lbPop == LB_POP_LEAVE) {
            Td_Panel(x0, y0, x1, y1, 1, v->owner ? "Close the Lobby?" : "Leave the Lobby?");
            Td_Words(1356.0f, y0 + 150.0f, v->owner ? "Everyone in it goes back to the menus." : "You go back to the online menu.", TD_C, 38.0f, TD_PALE, 1,
                     1380.0f, 0);
        } else {
            Td_Panel(x0, y0, x1, y1, 1, NULL);
            Td_Words(x0 + 64.0f, y0 + 116.0f, v->name[sTb->lbPopPlace], TD_B, 72.0f, TD_GOLDC, 0, 1340.0f, 1);
        }
        (void)ask;
        for (i = 0; i < count; i++) {
            f32 y = y0 + 230.0f + 122.0f * (f32)i;
            Td_Row(x0 + 90.0f, y, x1 - 90.0f, y + 100.0f, i == sTb->lbPopCur, Tb_LobbyPopItem(i), -1, 54.0f);
        }
        Ps_SetShift(0.0f);
    }
    if (sTb->lbChat) {
        static char typed[TB_CHAT_MAX + 2];
        s32 from = 0;
        Td_Back(150);
        Td_Panel(220.0f, 190.0f, 2492.0f, 1020.0f, 1, "SAY SOMETHING TO THE LOBBY");
        Td_Cell(280.0f, 286.0f, 2432.0f, 384.0f);
        Ps_Copy(typed, sTb->chat, TB_CHAT_MAX + 2);
        Ps_Cat(typed, (sTb->frames / 16) & 1 ? "_" : " ", TB_CHAT_MAX + 2);
        PortOnline_Raw(1);
        while (typed[from] != 0 && Td_WordsW(typed + from, TD_C, 46.0f) > 2020.0f) from++;
        PortOnline_Raw(0);
        Td_Words(320.0f, 335.0f, typed + from, TD_C, 46.0f, TD_GOLDC, 0, 0.0f, 1);
        Td_Keypad(340.0f, 420.0f, NAME_ROWS, sTbNameKeys[sTb->lower], sTbNameBtn, 4, 212.0f, 70.0f, 16.0f, 54.0f, -1);
    }
}

static void Td_CrossPlay(void) {
    static const char *const titles[4] = {
        "QUICK MATCH - MOBILE VS PC",
        "CREATE PRIVATE ROOM",
        "CREATE CROSSPLAY LOBBY",
        "JOIN BY X CODE"
    };
    static const char *const subs[4] = {
        "MOBILE VS PC ONLY - 1V1 OR TEAMS",
        "PRIVATE X CODE - ANY PLATFORM",
        "UP TO 8 PLAYERS + SPECTATORS",
        "JOIN PC OR ANDROID ROOM / LOBBY"
    };
    static const char *const badges[4] = {
        "ANDROID VS PC",
        "ALL PLATFORMS",
        "MULTI-PLATFORM",
        "CODE X*****"
    };
    static const f32 bx0[4] = {80.0f, 1392.0f, 80.0f, 1392.0f};
    static const f32 by0[4] = {350.0f, 350.0f, 715.0f, 715.0f};
    s32 i;

    Td_Page("CROSSPLAY", 0, 1);
    /* Dedicated server status badge on the top right (approved Dual Dimension header) */
    {
        f32 px0 = 1760.0f, px1 = 2632.0f, py0 = 212.0f, py1 = 296.0f;
        Td_Panel(px0, py0, px1, py1, 1, NULL);
        Td_Disc(px0 + 38.0f, (py0 + py1) * 0.5f, 11.0f, TD_RGB(64, 232, 255), TD_RGB(64, 232, 255));
        Td_Words(px0 + 66.0f, (py0 + py1) * 0.5f, "DEDICATED SERVER - BT4-CROSSPLAY", TD_C, 28.0f,
                 Td_Ink(TD_RGB(140, 244, 255), TD_RGB(255, 224, 128), TD_NONE), 0, px1 - px0 - 90.0f, 0);
    }
    for (i = 0; i < 4; i++) {
        f32 x0 = bx0[i], y0 = by0[i], x1 = x0 + 1240.0f, y1 = y0 + 325.0f;
        s32 on = sTb->cxCur == i;
        u32 barTop = (i == 0 || i == 3) ? TD_RGB(64, 224, 255) : TD_RGB(255, 198, 64);
        u32 barBot = (i == 0 || i == 3) ? TD_RGB(24, 140, 220) : TD_RGB(220, 120, 32);

        Td_Panel(x0, y0, x1, y1, on, NULL);
        Ps_Quad(Td_X(x0 + 4.0f), Td_Y(y0 + 12.0f), Td_X(x0 + 18.0f), Td_Y(y0 + 12.0f),
                Td_X(x0 + 4.0f), Td_Y(y1 - 12.0f), Td_X(x0 + 18.0f), Td_Y(y1 - 12.0f),
                barTop, barTop, barBot, barBot);
        Td_Words(x0 + 48.0f, y0 + 78.0f, (char *)titles[i], TD_B, on ? 56.0f : 50.0f,
                 on ? TD_GOLDC : TD_PALE, 0, 1140.0f, 0);
        Td_Words(x0 + 48.0f, y0 + 162.0f, (char *)subs[i], TD_C, 30.0f,
                 on ? TD_PALE : TD_SOFT, 0, 1140.0f, 0);
        /* Platform badge pill */
        {
            const char *bt = PortOnline_Text(badges[i]);
            f32 bw = Td_WordsW((char *)bt, TD_C, 26.0f) + 54.0f;
            Td_Three(TBO_HUB_CHIP, x0 + 40.0f, y1 - 102.0f, x0 + 40.0f + bw, y1 - 30.0f, 36.0f, 36.0f, 0x80);
            Td_Words(x0 + 40.0f + bw * 0.5f, y1 - 66.0f, (char *)badges[i], TD_C, 26.0f,
                     on ? TD_GOLDC : Td_Ink(TD_RGB(140, 244, 255), TD_RGB(220, 248, 255), TD_NONE), 1, 0.0f, 0);
        }
        if (on) {
            Td_Tri(x1 - 58.0f, y0 + 144.0f, x1 - 30.0f, y0 + 162.0f, x1 - 58.0f, y0 + 180.0f, TD_RGB(255, 210, 80));
        }
    }
}

/* Draws the whole screen in its redesign; 0: not this page (the old drawing does it) */
static s32 Td_Draw(s32 live) {
    s32 mode = sTb->mode;

    if (mode == TB_BRACKET) { /* the bracket: its own layout, in a clean widescreen panel */
        Td_Page("Tournament", 0, 0);
        Td_Panel(80.0f, 344.0f, 2632.0f, 1048.0f, 1, "BRACKET");
        Ps_SetShiftY(Td_Y(410.0f) - 70.0f);
        Tb_DrawBracket();
        Tb_DrawBracketText();
        Ps_SetShiftY(0.0f);
        Td_PageFoot(Td_Caption());
        return 1;
    }
    if (mode == TB_HUB) {
        Td_Hub(live);
        return 1;
    }
    sTdOwnCaption = 0;
    sTdBody = 0; /* all screens now use the unified 2712x1220 clean widescreen layout */
    Tb_PageIn(1);
    switch (mode) {
    case TB_RANKED: Td_Ranked(); break;
    case TB_CROSSPLAY: Td_CrossPlay(); break;
    case TB_CREATE: Td_Create(); break;
    case TB_JOIN: Td_Join(); break;
    case TB_ADDR: Td_Addr(); break;
    case TB_WAIT: Td_Wait(); break;
    case TB_QUICK: Td_Quick(); break;
    case TB_SPAR: Td_Spar(); break;
    case TB_TAG: Td_Tag(); break;
    case TB_TAG_ROOM: Td_TagRoom(); break;
    case TB_LOBBY: Td_Lobby(); break;
    case TB_BLOCK: Td_Block(); break;
    case TB_NAME: Td_Profile(); break;
    default: Td_Profile(); break;
    }
    Tb_PageIn(0);
    sTdBody = 0;
    if (mode == TB_NAME) {
        Tb_PageIn(2);
        Td_Name();
        Tb_PageIn(0);
    }
    Td_PageFoot(sTdOwnCaption ? NULL : Td_Caption());
    (void)live;
    if (mode == TB_LOBBY) {
        Td_LobbyWin();
    }
    if (sTb->note > 0) {
        s32 a = sTb->note > 16 ? 0x80 : sTb->note * 8;
        Td_Words(1356.0f, 930.0f, sTb->noteLine, TD_B, 50.0f, Td_Ink(Ps_Rgba(0xFF, 0xF8, 0xB0, a), Ps_Rgba(0xFF, 0xC8, 0x30, a), Ps_Rgba(0x5C, 0x24, 0x08, a)), 1,
                 2400.0f, 0); /* (through the online screens' language: a note can be any of their lines) */
    }
    return 1;
}

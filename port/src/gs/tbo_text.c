/*
 * Tenkaichi Budokai Online's letters (src/menu/port_tbo.c), written with the TrueType fonts of the font list
 * (menu_text.c, MenuText_Line*): its headings and buttons in the Menu font, its talk box in the Dialogue / UI font,
 * each on "Original" the first font of fonts.tsv for that use. A font added to fonts.tsv is a choice in F1 > UI and
 * so a look for these screens too; any character the font has can be written.
 *
 * The game's side asks for a line each frame it draws it (PortTbo_TextId, on the game's thread) and gets a number
 * for it and its measures; it then draws it as one of the screens' pictures (TBO_PSM, the number in CBP). The
 * renderer asks here for the picture of that number (TboText_Pixels) the first time and whenever the line or the
 * font changed (its version). The picture is the line twice: filled above, outlined below, white, so the game
 * tints and blends it as it did its letter sheet; a heading (kind 2) is one picture in its colours, the main
 * menu's heading style (MenuText_Heading*). Kinds 3 and 4 are a line and a heading in the lettering of the game's
 * menus (Tahoma Bold: the Mod Manager).
 *
 * Nothing here is game state: the screens are a menu of the PC's, before and outside an online match.
 */
#include "menu_text.h"
#include "menu_translation.h" /* the online menus' lines in the chosen language */
#include "../../../include/menu/tbo_art.h"
#include <SDL3/SDL.h>
#include <pthread.h>
#include <stdint.h>
#include <stdlib.h>
#include <string.h>

#define TEXT_MAX 128
#define IDLE_MS 1000 /* a line not asked for that long gives its place to another */

typedef struct {
    char text[TEXT_MAX];
    int kind;
    uint32_t generation; /* of the fonts it was measured with */
    uint32_t version;    /* changes whenever what the place holds changes (0: never used) */
    uint64_t askedMs;
    int advance, w, h, base, pad, cap, outline;
} TboLine;

static TboLine sLines[TBO_TEXT_SLOTS];
static uint32_t sVersion;
static pthread_mutex_t sLock = PTHREAD_MUTEX_INITIALIZER;
static uint32_t *sPic, sPicW, sPicH, sPicVersion; /* (TBO_PICTURE) */

/* All TBO labels use the chosen tbo/<locale>.json text here. English is the source and fallback. */
static const char *line_text(const char *text) {
    const char *translated = MenuTranslation_Line(text);
    return translated != NULL ? translated : text;
}

/* The size the letters are drawn at, by kind (capitals, in pixels: the screens show them smaller, from smaller
   copies), and the outline's thickness: as the letter sheet had it, about a 16th of the capitals. */
static int line_cap(int kind) { return kind == 1 ? 48 : 80; }
static int line_outline(int kind) { return kind == 1 ? 3 : kind == 3 ? 7 : 5; } /* (the game's lettering: its thicker outline) */
/* Kinds 3 and 4 are 0 and 2 in the lettering of the game's menus (MenuText kind 2). */
static int line_font(int kind) { return kind == 3 ? 2 : kind; }

static int line_measure(TboLine *l, uint32_t generation) {
    l->generation = generation;
    l->version = ++sVersion;
    if (sVersion == 0) {
        l->version = sVersion = 1;
    }
    if (l->kind == 2 || l->kind == 4) {
        l->outline = 0;
        l->advance = MenuText_HeadingMeasureKind(l->kind == 4 ? 2 : 0, l->text, &l->cap, &l->w, &l->h, &l->base, &l->pad);
        return l->advance > 0;
    }
    l->cap = line_cap(l->kind);
    l->outline = line_outline(l->kind);
    l->pad = l->outline + 2;
    l->advance = MenuText_LineMeasure(line_font(l->kind), l->text, l->cap, l->pad, &l->w, &l->h, &l->base);
    if (l->advance == 0 && l->cap > 32) {
        l->cap = l->cap / 2;
        l->outline = (l->outline + 1) / 2;
        l->pad = l->outline + 2;
        l->advance = MenuText_LineMeasure(line_font(l->kind), l->text, l->cap, l->pad, &l->w, &l->h, &l->base);
    }
    return l->advance > 0;
}

/* The number of a line (TBO_TEXT_BASE and on), -1 if it cannot be written (no font, no text, no room). */
int PortTbo_TextId(const char *text, int kind) {
    uint32_t generation = MenuText_LineGeneration();
    uint64_t now = SDL_GetTicks();
    int i, spare = -1, id = -1;

    if (text == NULL || text[0] == '\0' || kind < 0 || kind > 4) {
        return -1;
    }
    text = line_text(text);
    pthread_mutex_lock(&sLock);
    for (i = 0; i < TBO_TEXT_SLOTS - 1; i++) { /* (the last place: TBO_PICTURE's) */
        TboLine *l = &sLines[i];
        if (l->version != 0 && l->kind == kind && strncmp(l->text, text, TEXT_MAX - 1) == 0) {
            l->askedMs = now;
            if (l->generation != generation && !line_measure(l, generation)) {
                break;
            }
            id = l->advance > 0 ? TBO_TEXT_BASE + i : -1;
            break;
        }
        if (spare < 0 && (l->version == 0 || now - l->askedMs >= IDLE_MS)) {
            spare = i;
        }
    }
    if (i == TBO_TEXT_SLOTS - 1 && spare >= 0) {
        TboLine *l = &sLines[spare];
        SDL_strlcpy(l->text, text, sizeof(l->text));
        l->kind = kind;
        l->askedMs = now;
        if (line_measure(l, generation)) {
            id = TBO_TEXT_BASE + spare;
        }
    }
    pthread_mutex_unlock(&sLock);
    return id;
}

/* How far the pen goes for a line, in thousandths of its capitals' height, without keeping it (for laying out:
   where to break a line). 0 without a font. */
int PortTbo_TextMeasure(const char *text, int kind) {
    int w, h, base, cap, adv;
    if (text == NULL || text[0] == '\0' || kind < 0 || kind > 3 || kind == 2) {
        return 0;
    }
    text = line_text(text);
    cap = line_cap(kind);
    adv = MenuText_LineMeasure(line_font(kind), text, cap, 0, &w, &h, &base);
    return (int)((int64_t)adv * 1000 / cap);
}

/* A measure of a line, in thousandths of its capitals' height: 0 how far the pen goes, 1 the picture's width,
   2 its height (of one of its two halves; a heading's: all of it), 3 the baseline from its top, 4 the room left of
   the pen's start. */
int PortTbo_TextInfo(int id, int what) {
    int r = 0, v;
    pthread_mutex_lock(&sLock);
    if (id >= TBO_TEXT_BASE && id < TBO_TEXT_BASE + TBO_TEXT_SLOTS) {
        const TboLine *l = &sLines[id - TBO_TEXT_BASE];
        v = what == 0 ? l->advance : what == 1 ? l->w : what == 2 ? l->h : what == 3 ? l->base : what == 4 ? l->pad : 0;
        r = l->cap > 0 ? (int)((int64_t)v * 1000 / l->cap) : 0;
    }
    pthread_mutex_unlock(&sLock);
    return r;
}

/* The game's picture (TBO_PICTURE) changed to this one; 1 kept. */
int PortTbo_SetPicture(const unsigned int *rgba, int w, int h) {
    uint32_t *p = w > 0 && h > 0 && w <= 2048 && h <= 2048 ? malloc((size_t)w * h * 4) : NULL;

    if (p == NULL) {
        return 0;
    }
    memcpy(p, rgba, (size_t)w * h * 4);
    pthread_mutex_lock(&sLock);
    free(sPic);
    sPic = p;
    sPicW = (uint32_t)w;
    sPicH = (uint32_t)h;
    sPicVersion++;
    pthread_mutex_unlock(&sLock);
    return 1;
}

/* The version of a line's place (0: nothing there). */
uint32_t TboText_Version(uint32_t id) {
    uint32_t r = 0;
    pthread_mutex_lock(&sLock);
    if (id == TBO_PICTURE) {
        r = sPicVersion;
        pthread_mutex_unlock(&sLock);
        return r;
    }
    if (id >= TBO_TEXT_BASE && id < TBO_TEXT_BASE + TBO_TEXT_SLOTS) {
        r = sLines[id - TBO_TEXT_BASE].version;
    }
    pthread_mutex_unlock(&sLock);
    return r;
}

/* The picture of a line for the renderer: *w x *h RGBA (the GS's alpha, 0x80 opaque), the filled line in the upper
   half and its outline in the lower (a heading: itself); NULL if there is none. free() it. *version: what it
   shows. */
uint32_t *TboText_Pixels(uint32_t id, uint32_t *version, uint32_t *w, uint32_t *h) {
    TboLine l;
    uint8_t *cov;
    uint32_t *px;
    int lw, lh, lb, x, y, dx, dy, r;

    if (id < TBO_TEXT_BASE || id >= TBO_TEXT_BASE + TBO_TEXT_SLOTS) {
        return NULL;
    }
    if (id == TBO_PICTURE) { /* (the game's picture: a copy) */
        uint32_t *p = NULL;

        pthread_mutex_lock(&sLock);
        *version = sPicVersion;
        if (sPic != NULL && (p = malloc((size_t)sPicW * sPicH * 4)) != NULL) {
            memcpy(p, sPic, (size_t)sPicW * sPicH * 4);
            *w = sPicW;
            *h = sPicH;
        }
        pthread_mutex_unlock(&sLock);
        return p;
    }
    pthread_mutex_lock(&sLock);
    l = sLines[id - TBO_TEXT_BASE];
    pthread_mutex_unlock(&sLock);
    *version = l.version;
    if (l.version == 0 || l.advance <= 0) {
        return NULL;
    }
    if (l.kind == 2 || l.kind == 4) {
        px = (uint32_t *)(void *)MenuText_HeadingRenderKind(l.kind == 4 ? 2 : 0, l.text, &lw, &lh);
        if (px != NULL && (lw != l.w || lh != l.h)) {
            free(px);
            px = NULL;
        }
        *w = (uint32_t)lw;
        *h = (uint32_t)lh;
        return px;
    }
    cov = MenuText_LineRender(line_font(l.kind), l.text, l.cap, l.pad, &lw, &lh, &lb);
    if (cov == NULL) {
        return NULL;
    }
    if (lw != l.w || lh != l.h) { /* (the font changed since it was measured: it is measured again next frame) */
        free(cov);
        return NULL;
    }
    px = malloc((size_t)lw * lh * 2 * 4);
    if (px == NULL) {
        free(cov);
        return NULL;
    }
    r = l.outline;
    {   /* the outline: the most covered pixel within the disc dx*dx + dy*dy <= r*r + r round each one. Done by rows:
           row[k] is each row's most covered pixel within k across (k = 0 .. r), then each pixel takes, for every dy,
           the row dy away at the disc's width there. The same picture as looking at the whole disc for every pixel,
           about six times less work (a long line was tens of milliseconds on a phone). */
        size_t n = (size_t)lw * lh;
        uint8_t *row = r > 0 && r <= 16 ? malloc(n * (size_t)(r + 1)) : NULL;
        int span[33];

        for (dy = -r; dy <= r && r <= 16; dy++) {
            int k = 0;
            while ((k + 1) * (k + 1) + dy * dy <= r * r + r) {
                k++;
            }
            span[dy + r] = k;
        }
        if (row != NULL) {
            memcpy(row, cov, n);
            for (dx = 1; dx <= r; dx++) {
                const uint8_t *prev = row + n * (size_t)(dx - 1);
                uint8_t *cur = row + n * (size_t)dx;
                for (y = 0; y < lh; y++) {
                    const uint8_t *c = cov + (size_t)y * lw, *pv = prev + (size_t)y * lw;
                    uint8_t *o = cur + (size_t)y * lw;
                    for (x = 0; x < lw; x++) {
                        uint8_t v = pv[x];
                        if (x - dx >= 0 && c[x - dx] > v) { v = c[x - dx]; }
                        if (x + dx < lw && c[x + dx] > v) { v = c[x + dx]; }
                        o[x] = v;
                    }
                }
            }
        }
        for (y = 0; y < lh; y++) {
            for (x = 0; x < lw; x++) {
                int fill = cov[(size_t)y * lw + x], line = 0;
                for (dy = -r; dy <= r && line < 255; dy++) {
                    int yy = y + dy;
                    if (yy < 0 || yy >= lh) {
                        continue;
                    }
                    if (row != NULL) {
                        int c = row[n * (size_t)span[dy + r] + (size_t)yy * lw + x];
                        if (c > line) {
                            line = c;
                        }
                        continue;
                    }
                    for (dx = -r; dx <= r; dx++) { /* (no memory for the rows: as it was) */
                        int xx = x + dx, c;
                        if (xx < 0 || xx >= lw || dx * dx + dy * dy > r * r + r) {
                            continue;
                        }
                        c = cov[(size_t)yy * lw + xx];
                        if (c > line) {
                            line = c;
                        }
                    }
                }
                px[(size_t)y * lw + x] = 0xFFFFFFu | (uint32_t)((fill * 128 + 127) / 255) << 24;
                px[(size_t)(y + lh) * lw + x] = 0xFFFFFFu | (uint32_t)((line * 128 + 127) / 255) << 24;
            }
        }
        free(row);
    }
    free(cov);
    *w = (uint32_t)lw;
    *h = (uint32_t)lh * 2;
    return px;
}

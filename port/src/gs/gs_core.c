/*
 * Graphics Synthesizer, reference implementation in software.
 *
 * The game's drawing code runs unchanged and produces what it produced on the PS2: one DMA chain per frame on the
 * VIF1 channel, carrying GIF packets (register writes, primitives, texture uploads) for the GS and data for the
 * VU1 vertex programs. This file interprets the chain and draws the GS part into an ordinary RGBA image:
 *     DMA chain  ->  VIF1 commands  ->  GIF packets  ->  GS registers and vertices  ->  rasteriser.
 * It is the readable, dependency-free reference: screenshots for tests, and the specification by example for the
 * GPU renderer, which will take over from the "GS registers and vertices" stage.
 *
 * Not here yet: the VU1 vertex programs (3D models: their data is skipped), reading the frame buffer back as a
 * texture, mip-mapping, fog, dithering, bilinear filtering.
 * GS memory is emulated with its real layout (4 MB, pages / blocks / columns per pixel format): the game uploads
 * 4-bit and 8-bit textures as 32-bit images whose bytes are already arranged for the indexed formats, and it
 * draws into memory that it later uses as a texture, so uploads, textures, palettes and frame buffers must all
 * address the same memory the same way.
 *
 * Compiled with the host's float unit (this is not simulation code). BT3_GS=1 (or any value) enables the
 * software rasteriser; BT3_GS=gpu sends the primitives to the GPU back end (gs_gpu.c) and opens a window.
 */
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <math.h>
#include <pthread.h>
#include <string.h>
#include <time.h>
#include "gs_internal.h"
#include "../port_addr.h"

#define SURF_W 1024
#define SURF_H 1024

/* ------------------------------------------------------------------------------------------------ GS state */

typedef struct Target {
    uint32_t fbp;
    uint32_t *z;    /* depth, one word per pixel (kept outside GS memory) */
    unsigned drawn; /* pixels written since the last frame end */
} Target;

GsState gGs;
uint32_t gGsPageGen[512];
/* Moved on with every change of gGsPageGen (any page's content): while it stays, nothing in GS memory changed
   (gs_draw.c texture_get keeps a texture's page hashes by it). */
uint32_t gGsPageEpoch;
unsigned gGsFbUploads; /* bit 0 / 1: pixels were uploaded into display buffer 0 / 0x70 since the back end last looked */
unsigned gGsFrame;
#define gs gGs
#define Vertex GsVertex
#define sFrame gGsFrame
static int sGpu; /* 1: the GPU back end draws (BT3_GS=gpu), 0: the software rasteriser below */

static Target sTargets[16];
static int sTargetCount;
static unsigned sMissingTex;
static unsigned sPix[5]; /* per frame: outside scissor, failed alpha test, failed depth test, colour written, depth written */
static int sDrawFrom;       /* BT3_GS_FROM=<frame>: draw only from this frame on (the reference is slow) */
static int sProbeX = -1, sProbeY = -1;
static int sDumpFrame = -1; /* BT3_GS_DUMP=<frame>: list that frame's primitives */
static unsigned sStat[8]; /* per frame: DMA tags, VIF codes, DIRECT quadwords, GIF tags, register writes, vertices, image quadwords, unknown VIF */

/* ---- GS local memory: 4 MB. A buffer pointer counts 256-byte blocks, a buffer width counts 64 pixels. Where a
   pixel lives depends on its format: pages of 32 blocks, blocks in a format-specific order inside the page,
   "columns" inside the block. The tables are the hardware's; the two indexed ones are generated from their first
   column (odd columns exchange the two halves of every group of eight). ---- */
static uint32_t sVram[1 << 20];
static const uint8_t kBlock32[4][8] = {{0, 1, 4, 5, 16, 17, 20, 21}, {2, 3, 6, 7, 18, 19, 22, 23}, {8, 9, 12, 13, 24, 25, 28, 29}, {10, 11, 14, 15, 26, 27, 30, 31}};
static const uint8_t kBlock16[8][4] = {{0, 2, 8, 10}, {1, 3, 9, 11}, {4, 6, 12, 14}, {5, 7, 13, 15}, {16, 18, 24, 26}, {17, 19, 25, 27}, {20, 22, 28, 30}, {21, 23, 29, 31}};
static const uint8_t kBlock16S[8][4] = {{0, 2, 16, 18}, {1, 3, 17, 19}, {8, 10, 24, 26}, {9, 11, 25, 27}, {4, 6, 20, 22}, {5, 7, 21, 23}, {12, 14, 28, 30}, {13, 15, 29, 31}};
static const uint8_t kCol32[8][8] = {{0, 1, 4, 5, 8, 9, 12, 13}, {2, 3, 6, 7, 10, 11, 14, 15}, {16, 17, 20, 21, 24, 25, 28, 29}, {18, 19, 22, 23, 26, 27, 30, 31},
                                     {32, 33, 36, 37, 40, 41, 44, 45}, {34, 35, 38, 39, 42, 43, 46, 47}, {48, 49, 52, 53, 56, 57, 60, 61}, {50, 51, 54, 55, 58, 59, 62, 63}};
static const uint8_t kCol16[8][16] = {
    {0, 2, 8, 10, 16, 18, 24, 26, 1, 3, 9, 11, 17, 19, 25, 27}, {4, 6, 12, 14, 20, 22, 28, 30, 5, 7, 13, 15, 21, 23, 29, 31},
    {32, 34, 40, 42, 48, 50, 56, 58, 33, 35, 41, 43, 49, 51, 57, 59}, {36, 38, 44, 46, 52, 54, 60, 62, 37, 39, 45, 47, 53, 55, 61, 63},
    {64, 66, 72, 74, 80, 82, 88, 90, 65, 67, 73, 75, 81, 83, 89, 91}, {68, 70, 76, 78, 84, 86, 92, 94, 69, 71, 77, 79, 85, 87, 93, 95},
    {96, 98, 104, 106, 112, 114, 120, 122, 97, 99, 105, 107, 113, 115, 121, 123}, {100, 102, 108, 110, 116, 118, 124, 126, 101, 103, 109, 111, 117, 119, 125, 127}};
static const uint8_t kCol8First[4][16] = {{0, 4, 16, 20, 32, 36, 48, 52, 2, 6, 18, 22, 34, 38, 50, 54}, {8, 12, 24, 28, 40, 44, 56, 60, 10, 14, 26, 30, 42, 46, 58, 62},
                                          {33, 37, 49, 53, 1, 5, 17, 21, 35, 39, 51, 55, 3, 7, 19, 23}, {41, 45, 57, 61, 9, 13, 25, 29, 43, 47, 59, 63, 11, 15, 27, 31}};
static const uint8_t kCol4First[4][32] = {
    {0, 8, 32, 40, 64, 72, 96, 104, 2, 10, 34, 42, 66, 74, 98, 106, 4, 12, 36, 44, 68, 76, 100, 108, 6, 14, 38, 46, 70, 78, 102, 110},
    {16, 24, 48, 56, 80, 88, 112, 120, 18, 26, 50, 58, 82, 90, 114, 122, 20, 28, 52, 60, 84, 92, 116, 124, 22, 30, 54, 62, 86, 94, 118, 126},
    {65, 73, 97, 105, 1, 9, 33, 41, 67, 75, 99, 107, 3, 11, 35, 43, 69, 77, 101, 109, 5, 13, 37, 45, 71, 79, 103, 111, 7, 15, 39, 47},
    {81, 89, 113, 121, 17, 25, 49, 57, 83, 91, 115, 123, 19, 27, 51, 59, 85, 93, 117, 125, 21, 29, 53, 61, 87, 95, 119, 127, 23, 31, 55, 63}};
static uint8_t sCol8[16][16];
static uint16_t sCol4[16][32];

/* For the uploads: where the pixel (x, y) lies inside its page, as an index of pixels of its own size. A page is
   64 x 32 pixels of 32 bits, 64 x 64 of 16, 128 x 64 of 8, 128 x 128 of 4; the page's own number comes on top. */
static uint16_t sIn32[32][64], sIn16[2][64][64], sIn8[64][128], sIn4[128][128];

static void tables_init(void) {
    int y, x;
    for (y = 0; y < 128; y++) {
        for (x = 0; x < 128; x++) {
            if (y < 32 && x < 64) {
                sIn32[y][x] = (uint16_t)((kBlock32[(y >> 3) & 3][(x >> 3) & 7] << 6) + kCol32[y & 7][x & 7]);
            }
            if (y < 64 && x < 64) {
                sIn16[0][y][x] = (uint16_t)((kBlock16[(y >> 3) & 7][(x >> 4) & 3] << 7) + kCol16[y & 7][x & 15]);
                sIn16[1][y][x] = (uint16_t)((kBlock16S[(y >> 3) & 7][(x >> 4) & 3] << 7) + kCol16[y & 7][x & 15]);
            }
        }
    }
    for (y = 0; y < 16; y++) {
        int col = y >> 2;
        for (x = 0; x < 16; x++) {
            int sx = (col & 1) ? (x ^ 4) : x;
            sCol8[y][x] = (uint8_t)(kCol8First[y & 3][sx] + col * 64);
        }
        for (x = 0; x < 32; x++) {
            int sx = (col & 1) ? (x ^ 4) : x;
            sCol4[y][x] = (uint16_t)(kCol4First[y & 3][sx] + col * 128);
        }
    }
    for (y = 0; y < 128; y++) { /* (after the two tables above, which these use) */
        for (x = 0; x < 128; x++) {
            if (y < 64) {
                sIn8[y][x] = (uint16_t)((kBlock32[(y >> 4) & 3][(x >> 4) & 7] << 8) + sCol8[y & 15][x & 15]);
            }
            sIn4[y][x] = (uint16_t)((kBlock16[(y >> 4) & 7][(x >> 5) & 3] << 9) + sCol4[y & 15][x & 31]);
        }
    }
}

/* Reads (write = 0) or writes the pixel (x, y) of a buffer at bp, width bw, format psm. Value: the stored bits. */
static uint32_t vram_rw(uint32_t bp, uint32_t bw, uint32_t psm, uint32_t x, uint32_t y, int write, uint32_t v) {
    uint32_t a, *w;

    uint32_t zx = 0; /* the depth formats (0x30..0x3A) are the colour formats with the blocks of a page in another order */

    if (bw == 0) {
        bw = 1;
    }
    if ((psm & 0x30) == 0x30) {
        zx = 0x18;
        psm &= 0x0F;
    }
    switch (psm) {
    case 0x02: case 0x0A: /* 16 bits */
        a = ((bp + ((y >> 1) & ~0x1Fu) * bw + ((x >> 1) & ~0x1Fu) +
              ((psm == 0x0A ? kBlock16S : kBlock16)[(y >> 3) & 7][(x >> 4) & 3] ^ zx)) << 7) + kCol16[y & 7][x & 15];
        w = &sVram[(a >> 1) & 0xFFFFF];
        if (write) { *w = (*w & ~(0xFFFFu << ((a & 1) * 16))) | (v & 0xFFFF) << ((a & 1) * 16); return 0; }
        return (*w >> ((a & 1) * 16)) & 0xFFFF;
    case 0x13: /* 8 bits */
        a = ((bp + ((y >> 1) & ~0x1Fu) * (bw >> 1) + ((x >> 2) & ~0x1Fu) + kBlock32[(y >> 4) & 3][(x >> 4) & 7]) << 8) + sCol8[y & 15][x & 15];
        w = &sVram[(a >> 2) & 0xFFFFF];
        if (write) { *w = (*w & ~(0xFFu << ((a & 3) * 8))) | (v & 0xFF) << ((a & 3) * 8); return 0; }
        return (*w >> ((a & 3) * 8)) & 0xFF;
    case 0x14: /* 4 bits */
        a = ((bp + ((y >> 2) & ~0x1Fu) * (bw >> 1) + ((x >> 2) & ~0x1Fu) + kBlock16[(y >> 4) & 7][(x >> 5) & 3]) << 9) + sCol4[y & 15][x & 31];
        w = &sVram[(a >> 3) & 0xFFFFF];
        if (write) { *w = (*w & ~(0xFu << ((a & 7) * 4))) | (v & 0xF) << ((a & 7) * 4); return 0; }
        return (*w >> ((a & 7) * 4)) & 0xF;
    default: /* 32 bits, and the formats that live inside a 32-bit pixel */
        a = ((bp + (y & ~0x1Fu) * bw + ((x >> 1) & ~0x1Fu) + (kBlock32[(y >> 3) & 3][(x >> 3) & 7] ^ zx)) << 6) + kCol32[y & 7][x & 7];
        w = &sVram[a & 0xFFFFF];
        switch (psm) {
        case 0x01: if (write) { *w = (*w & 0xFF000000u) | (v & 0xFFFFFF); return 0; } return *w & 0xFFFFFF;
        case 0x1B: if (write) { *w = (*w & 0x00FFFFFFu) | v << 24; return 0; } return *w >> 24;
        case 0x24: if (write) { *w = (*w & 0xF0FFFFFFu) | (v & 15) << 24; return 0; } return (*w >> 24) & 15;
        case 0x2C: if (write) { *w = (*w & 0x0FFFFFFFu) | (v & 15) << 28; return 0; } return *w >> 28;
        default: if (write) { *w = v; return 0; } return *w;
        }
    }
}

/* Write one pixel and mark its 8 KB VRAM page dirty only if the stored word actually changed. */
static void vram_write_dirty(uint32_t bp, uint32_t bw, uint32_t psm, uint32_t x, uint32_t y, uint32_t v, uint64_t dirtyPages[8]) {
    uint32_t a, idx, *w, old, nv;
    uint32_t zx = 0;

    if (bw == 0) { bw = 1; }
    if ((psm & 0x30) == 0x30) { zx = 0x18; psm &= 0x0F; }
    switch (psm) {
    case 0x02: case 0x0A:
        a = ((bp + ((y >> 1) & ~0x1Fu) * bw + ((x >> 1) & ~0x1Fu) +
              ((psm == 0x0A ? kBlock16S : kBlock16)[(y >> 3) & 7][(x >> 4) & 3] ^ zx)) << 7) + kCol16[y & 7][x & 15];
        idx = (a >> 1) & 0xFFFFF;
        w = &sVram[idx];
        old = *w;
        nv = (old & ~(0xFFFFu << ((a & 1) * 16))) | (v & 0xFFFF) << ((a & 1) * 16);
        break;
    case 0x13:
        a = ((bp + ((y >> 1) & ~0x1Fu) * (bw >> 1) + ((x >> 2) & ~0x1Fu) + kBlock32[(y >> 4) & 3][(x >> 4) & 7]) << 8) + sCol8[y & 15][x & 15];
        idx = (a >> 2) & 0xFFFFF;
        w = &sVram[idx];
        old = *w;
        nv = (old & ~(0xFFu << ((a & 3) * 8))) | (v & 0xFF) << ((a & 3) * 8);
        break;
    case 0x14:
        a = ((bp + ((y >> 2) & ~0x1Fu) * (bw >> 1) + ((x >> 2) & ~0x1Fu) + kBlock16[(y >> 4) & 7][(x >> 5) & 3]) << 9) + sCol4[y & 15][x & 31];
        idx = (a >> 3) & 0xFFFFF;
        w = &sVram[idx];
        old = *w;
        nv = (old & ~(0xFu << ((a & 7) * 4))) | (v & 0xF) << ((a & 7) * 4);
        break;
    default:
        a = ((bp + (y & ~0x1Fu) * bw + ((x >> 1) & ~0x1Fu) + (kBlock32[(y >> 3) & 3][(x >> 3) & 7] ^ zx)) << 6) + kCol32[y & 7][x & 7];
        idx = a & 0xFFFFF;
        w = &sVram[idx];
        old = *w;
        switch (psm) {
        case 0x01: nv = (old & 0xFF000000u) | (v & 0xFFFFFF); break;
        case 0x1B: nv = (old & 0x00FFFFFFu) | (v << 24); break;
        case 0x24: nv = (old & 0xF0FFFFFFu) | ((v & 15) << 24); break;
        case 0x2C: nv = (old & 0x0FFFFFFFu) | ((v & 15) << 28); break;
        default: nv = v; break;
        }
        break;
    }
    if (nv != old) {
        uint32_t pg = (idx >> 11) & 511u;
        *w = nv;
        dirtyPages[pg >> 6] |= 1ull << (pg & 63u);
    }
}

void Gs_ResetVifGifState(void);

const uint8_t *Gs_BlockPtr(uint32_t bp, uint32_t bw, uint32_t psm, uint32_t x, uint32_t y) {
    uint32_t bn;

    if (bw == 0) {
        bw = 1;
    }
    if (psm == 0x13) {
        bn = bp + ((y >> 1) & ~0x1Fu) * (bw >> 1) + ((x >> 2) & ~0x1Fu) + kBlock32[(y >> 4) & 3][(x >> 4) & 7];
    } else if (psm == 0x14) {
        bn = bp + ((y >> 2) & ~0x1Fu) * (bw >> 1) + ((x >> 2) & ~0x1Fu) + kBlock16[(y >> 4) & 7][(x >> 5) & 3];
    } else {
        bn = bp + (y & ~0x1Fu) * bw + ((x >> 1) & ~0x1Fu) + kBlock32[(y >> 3) & 3][(x >> 3) & 7];
    }
    return (const uint8_t *)sVram + ((bn & 0x3FFF) << 8);
}

/* The emulated GS as the game left it: its memory and registers. A snapshot of the game's state (gs/state.c) does
   not hold these, and a game put back to an earlier moment would find the textures of whatever ran in between in
   GS memory (it only uploads a menu's textures when the menu is loaded). Kept when the game switches to an
   online session, brought back when it returns. */
static struct { uint32_t *vram; GsState gs; uint32_t gen[512]; int valid; } sKept;

static uint32_t sMoved;

void Gs_StateKeep(void) {
    extern void GsVu1_StateKeep(int restore); /* gs_vu1.c: the vertex unit's memory and programs */
    Gs_RenderIdle(); /* (GS memory and registers are the render thread's while it runs a list) */
    if (sKept.vram == NULL) {
        sKept.vram = malloc(sizeof(sVram));
    }
    memcpy(sKept.vram, sVram, sizeof(sVram));
    sKept.gs = gGs;
    memcpy(sKept.gen, gGsPageGen, sizeof(sKept.gen));
    sKept.valid = 1;
    GsVu1_StateKeep(0);
}

void Gs_StateBack(void) {
    extern void GsVu1_StateKeep(int restore);
    int i;
    Gs_RenderIdle();
    if (!sKept.valid) {
        return;
    }
    memcpy(sVram, sKept.vram, sizeof(sVram));
    gGs = sKept.gs;
    /* The pages' upload generations as they were, all moved on by one amount that no page has had: nothing
       decoded from the pages in between is taken for them. A page that was never uploaded to stays at 0, which
       is how the frame buffers are told from texture memory (the rectangle case of the drawing code: with every
       page moved, a full-screen pass went into GS memory instead of the picture, which came back darker). */
    sMoved += 0x01000000u;
    for (i = 0; i < 512; i++) {
        gGsPageGen[i] = sKept.gen[i] != 0 ? sKept.gen[i] + sMoved : 0;
    }
    gGsPageEpoch++;
    Gs_ResetVifGifState();
    GsVu1_StateKeep(1);
    if (sGpu) {
        extern void GsGpu_PagesMoved(uint32_t delta); /* gs_gpu.c */
        GsGpu_PagesMoved(0x01000000u);
    }
}

uint32_t Gs_VramRead(uint32_t bp, uint32_t bw, uint32_t psm, uint32_t x, uint32_t y) {
    return vram_rw(bp, bw, psm, x, y, 0, 0);
}

/* A w x h rectangle of a 32-bit buffer (PSMCT32) from (0, 0), row after row, each pixel ORed with `orBits`: what
   Gs_VramRead(bp, bw, 0, x, y) | orBits gives for every pixel, by the uploads' table (sIn32, as transfer_data writes
   them) instead of a call and the address worked out anew per pixel. A movie picture is 512 x 512 of them a frame. */
void Gs_ReadRect32(uint32_t bp, uint32_t bw, uint32_t w, uint32_t h, uint32_t *out, uint32_t orBits) {
    uint32_t x, y;
    if (bw == 0) {
        bw = 1;
    }
    for (y = 0; y < h; y++) {
        const uint16_t *in = sIn32[y & 31];
        uint32_t base = (bp + (y >> 5) * 32 * bw) << 6;
        uint32_t *row = out + (size_t)y * w;
        for (x = 0; x < w; x++) {
            row[x] = sVram[(base + ((x >> 6) << 11) + in[x & 63]) & 0xFFFFF] | orBits;
        }
    }
}

/* A hash of one 8 KB page of GS memory, recomputed only after an upload touched the page. The GPU back end keys
   its texture cache on these, so a texture the game uploads again unchanged (it streams the stage's textures to
   one address many times per frame) is recognised instead of decoded again. */
uint32_t Gs_PageHash(uint32_t page) {
    static uint32_t hash[512], seen[512];
    static uint8_t valid[512];
    uint32_t h = 2166136261u, i;
    const uint32_t *w;

    page &= 511;
    if (valid[page] && seen[page] == gGsPageGen[page]) {
        return hash[page];
    }
    w = &sVram[page * 2048];
    {   /* four independent 64-bit lanes (the processor runs them side by side), folded at the end */
        uint64_t l[4] = {0x9E3779B97F4A7C15ull, 0xC2B2AE3D27D4EB4Full, 0x165667B19E3779F9ull, 0x27D4EB2F165667C5ull}, q;
#ifdef __SIZEOF_INT128__
        /* 16 bytes per multiplication (the two halves of the 128-bit product folded together): twice the pace
           of the loop below. The game sends several megabytes of textures to the same addresses in every frame
           of a fight, and all of it is hashed; this was 7% of a frame. */
        static const uint64_t kMul[4] = {0xA0761D6478BD642Full, 0xE7037ED1A0B428DBull, 0x8EBC6AF09C88C6E3ull, 0x589965CC75374CC3ull};
        for (i = 0; i < 2048; i += 16) {
            uint32_t j;
            for (j = 0; j < 4; j++) {
                uint64_t b;
                unsigned __int128 m;
                memcpy(&q, &w[i + j * 4], 8);
                memcpy(&b, &w[i + j * 4 + 2], 8);
                m = (unsigned __int128)(l[j] ^ q) * (kMul[j] ^ b);
                l[j] = (uint64_t)m ^ (uint64_t)(m >> 64) ^ q; /* (^ q: a zero factor does not lose the lane) */
            }
        }
#else
        for (i = 0; i < 2048; i += 8) {
            uint32_t j;
            for (j = 0; j < 4; j++) {
                memcpy(&q, &w[i + j * 2], 8);
                l[j] = (l[j] ^ q) * 0x9FB21C651E98DF25ull;
                l[j] ^= l[j] >> 32;
            }
        }
#endif
        q = (l[0] ^ (l[1] << 13 | l[1] >> 51) ^ (l[2] << 29 | l[2] >> 35) ^ (l[3] << 47 | l[3] >> 17)) * 0x9FB21C651E98DF25ull;
        h = (uint32_t)(q ^ q >> 32);
    }
    hash[page] = h;
    seen[page] = gGsPageGen[page];
    valid[page] = 1;
    return h;
}

static Target *target_get(uint32_t fbp) {
    int i;
    for (i = 0; i < sTargetCount; i++) {
        if (sTargets[i].fbp == fbp) {
            return &sTargets[i];
        }
    }
    if (sTargetCount == 16) {
        return &sTargets[0];
    }
    sTargets[sTargetCount].fbp = fbp;
    sTargets[sTargetCount].z = calloc(SURF_W * SURF_H, 4);
    return &sTargets[sTargetCount++];
}

/* ------------------------------------------------------------------------------------------------ textures */

int Gs_PsmBits(uint32_t psm) {
    if ((psm & 0x30) == 0x30) {
        psm &= 0x0F; /* a depth buffer read as a texture: 32, 24 or 16 bits like the colour formats */
    }
    switch (psm) {
    case 0x00: return 32;
    case 0x01: return 24;
    case 0x02: case 0x0A: return 16;
    case 0x13: case 0x1B: return 8;
    case 0x14: case 0x24: case 0x2C: return 4;
    default: return 32;
    }
}

/* A stored colour of format psm as R, G, B, A (TEXA supplies alpha where the format has none or one bit). */
uint32_t Gs_Expand(uint32_t c, uint32_t psm) {
    uint32_t ta0 = gs.texa & 0xFF, ta1 = (gs.texa >> 32) & 0xFF, aem = (gs.texa >> 15) & 1;

    if ((psm & 0x30) == 0x30) {
        psm &= 0x0F;
    }

    if (psm == 0x00) {
        return c;
    }
    if (psm == 0x01) {
        c &= 0xFFFFFF;
        return c | ((aem && c == 0 ? 0 : ta0) << 24);
    }
    {
        uint32_t r = (c & 31) << 3, g = ((c >> 5) & 31) << 3, b = ((c >> 10) & 31) << 3;
        uint32_t a = (c & 0x8000) ? ta1 : (aem && (c & 0x7FFF) == 0 ? 0 : ta0);
        return r | g << 8 | b << 16 | a << 24;
    }
}

static uint32_t texel(int ctx, int u, int v) {
    uint64_t t0 = gs.tex0[ctx], cl = gs.clamp[ctx];
    uint32_t tbp = t0 & 0x3FFF, tbw = (t0 >> 14) & 0x3F, psm = (t0 >> 20) & 0x3F, tw = 1u << ((t0 >> 26) & 15), th = 1u << ((t0 >> 30) & 15);
    uint32_t cbp = (t0 >> 37) & 0x3FFF, cpsm = (t0 >> 51) & 15, csa = (t0 >> 56) & 31;
    uint32_t wms = cl & 3, wmt = (cl >> 2) & 3;
    int minu = (cl >> 4) & 0x3FF, maxu = (cl >> 14) & 0x3FF, minv = (cl >> 24) & 0x3FF, maxv = (cl >> 34) & 0x3FF;
    uint32_t c;

    if (wms == 0) { u &= (int)tw - 1; } else if (wms == 1) { u = u < 0 ? 0 : u >= (int)tw ? (int)tw - 1 : u; }
    else if (wms == 2) { u = u < minu ? minu : u > maxu ? maxu : u; } else { u = (u & minu) | maxu; }
    if (wmt == 0) { v &= (int)th - 1; } else if (wmt == 1) { v = v < 0 ? 0 : v >= (int)th ? (int)th - 1 : v; }
    else if (wmt == 2) { v = v < minv ? minv : v > maxv ? maxv : v; } else { v = (v & minv) | maxv; }
    c = vram_rw(tbp, tbw, psm, (uint32_t)u, (uint32_t)v, 0, 0);
    if (Gs_PsmBits(psm) > 8) {
        return Gs_Expand(c, psm);
    }
    /* Palette (CSM1): a 16-colour palette is an 8 x 2 block at CBP, a 256-colour one 16 x 16 read in the GS's order.
       CSA only moves a 16-colour palette inside the GS's internal buffer, not in memory. */
    (void)csa;
    if (Gs_PsmBits(psm) == 8) {
        c = (c & 0xE7) | ((c & 8) << 1) | ((c & 0x10) >> 1);
        return Gs_Expand(vram_rw(cbp, 1, cpsm, c & 15, c >> 4, 0, 0), cpsm);
    }
    return Gs_Expand(vram_rw(cbp, 1, cpsm, c & 7, c >> 3, 0, 0), cpsm);
}

/* ------------------------------------------------------------------------------------------------ pixels */

static void pixel(Target *sf, int ctx, int x, int y, uint32_t z, uint32_t src) {
    uint64_t test = gs.test[ctx], al = gs.alpha[ctx], zb = gs.zbuf[ctx], pr = gs.prim;
    uint64_t sc = gs.scissor[ctx], fr = gs.frame[ctx];
    uint32_t fbp = (fr & 0x1FF) << 5, fbw = (fr >> 16) & 0x3F, fpsm = (fr >> 24) & 0x3F;
    uint32_t d, sr, sg, sb, sa, out[3], zbp, zpsm, zmax;
    int i, write_rgb = 1, write_z = !((zb >> 32) & 1);

    /* BT3_GS_PROBE=x,y: in the BT3_GS_DUMP frame, report every primitive that reaches this pixel */
    if (sDumpFrame == (int)sFrame && x == sProbeX && y == sProbeY) {
        uint64_t t0 = gs.tex0[ctx];
        fprintf(stderr, "  probe: prim %llx z %08x src %08x | tex %04x psm %02x %ux%u tcc %u tfx %u cbp %04x | alpha %llx test %llx frame %llx zbuf %llx clamp %llx | depth there %08x\n",
                (unsigned long long)gs.prim, z, src, (unsigned)(t0 & 0x3FFF), (unsigned)((t0 >> 20) & 0x3F), 1u << ((t0 >> 26) & 15),
                1u << ((t0 >> 30) & 15), (unsigned)((t0 >> 34) & 1), (unsigned)((t0 >> 35) & 3), (unsigned)((t0 >> 37) & 0x3FFF),
                (unsigned long long)gs.alpha[ctx], (unsigned long long)gs.test[ctx], (unsigned long long)gs.frame[ctx],
                (unsigned long long)gs.zbuf[ctx], (unsigned long long)gs.clamp[ctx],
                vram_rw((uint32_t)(gs.zbuf[ctx] & 0x1FF) << 5, (uint32_t)((gs.frame[ctx] >> 16) & 0x3F), 0x30 | (uint32_t)((gs.zbuf[ctx] >> 24) & 15), (uint32_t)x, (uint32_t)y, 0, 0));
    }

    if (x < (int)(sc & 0x7FF) || x > (int)((sc >> 16) & 0x7FF) || y < (int)((sc >> 32) & 0x7FF) || y > (int)((sc >> 48) & 0x7FF) ||
        x < 0 || y < 0 || x >= SURF_W || y >= SURF_H) {
        sPix[0]++;
        return;
    }
    sa = src >> 24;
    if (test & 1) { /* alpha test */
        uint32_t ref = (test >> 4) & 0xFF;
        int pass;
        switch ((test >> 1) & 7) {
        case 0: pass = 0; break;
        case 1: pass = 1; break;
        case 2: pass = sa < ref; break;
        case 3: pass = sa <= ref; break;
        case 4: pass = sa == ref; break;
        case 5: pass = sa >= ref; break;
        case 6: pass = sa > ref; break;
        default: pass = sa != ref; break;
        }
        if (!pass) {
            switch ((test >> 12) & 3) {
            case 0: sPix[1]++; return;             /* keep */
            case 1: write_z = 0; break;            /* frame buffer only */
            case 2: write_rgb = 0; break;          /* z only */
            default: write_z = 0; break;           /* RGB only */
            }
        }
    }
    /* The depth buffer lives in GS memory like everything else (the game clears it by drawing into it as a frame
       buffer and reads it as a texture): ZBUF.ZBP, the frame's width, format 0x30 + ZBUF.PSM. */
    zbp = (uint32_t)(zb & 0x1FF) << 5;
    zpsm = 0x30 | (uint32_t)((zb >> 24) & 15);
    zmax = Gs_PsmBits(zpsm) == 32 ? 0xFFFFFFFFu : Gs_PsmBits(zpsm) == 24 ? 0xFFFFFFu : 0xFFFFu;
    if (z > zmax) {
        z = zmax;
    }
    if ((test >> 16) & 1) { /* depth test */
        uint32_t zd = vram_rw(zbp, fbw, zpsm, (uint32_t)x, (uint32_t)y, 0, 0);
        switch ((test >> 17) & 3) {
        case 0: sPix[2]++; return;
        case 1: break;
        case 2: if (z < zd) { sPix[2]++; return; } break;
        default: if (z <= zd) { sPix[2]++; return; } break;
        }
    }
    d = vram_rw(fbp, fbw, fpsm, (uint32_t)x, (uint32_t)y, 0, 0);
    if (Gs_PsmBits(fpsm) == 16) {
        d = (d & 31) << 3 | ((d >> 5) & 31) << 11 | ((d >> 10) & 31) << 19 | ((d & 0x8000) ? 0x80000000u : 0);
    } else if (fpsm == 1) {
        d |= 0x80000000u;
    }
    sr = src & 0xFF; sg = (src >> 8) & 0xFF; sb = (src >> 16) & 0xFF;
    out[0] = sr; out[1] = sg; out[2] = sb;
    if ((pr >> 6) & 1) { /* blending: ((A - B) * C >> 7) + D */
        uint32_t s[3] = {sr, sg, sb};
        uint32_t c = ((al >> 4) & 3) == 0 ? sa : ((al >> 4) & 3) == 1 ? d >> 24 : (uint32_t)((al >> 32) & 0xFF);
        for (i = 0; i < 3; i++) {
            int dc = (int)((d >> (8 * i)) & 0xFF);
            int a = (al & 3) == 0 ? (int)s[i] : (al & 3) == 1 ? dc : 0;
            int b = ((al >> 2) & 3) == 0 ? (int)s[i] : ((al >> 2) & 3) == 1 ? dc : 0;
            int dd = ((al >> 6) & 3) == 0 ? (int)s[i] : ((al >> 6) & 3) == 1 ? dc : 0;
            int v = (((a - b) * (int)c) >> 7) + dd;
            out[i] = v < 0 ? 0 : v > 255 ? 255 : (uint32_t)v;
        }
    }
    if (write_rgb) {
        /* FRAME.FBMSK: bits that are set are NOT written. The game depends on it (it moves single channels
           between the depth buffer, the frame's alpha byte and work buffers, sometimes through a 16-bit view
           of 32-bit memory). The mask is given for 32-bit pixels and narrows with the format. */
        uint32_t c = out[0] | out[1] << 8 | out[2] << 16 | sa << 24, m = (uint32_t)(fr >> 32), old;
        if (Gs_PsmBits(fpsm) == 16) {
            c = out[0] >> 3 | (out[1] >> 3) << 5 | (out[2] >> 3) << 10 | (sa & 0x80) << 8;
            m = ((m >> 3) & 0x1F) | ((m >> 6) & 0x3E0) | ((m >> 9) & 0x7C00) | ((m >> 16) & 0x8000);
        }
        if (m != 0) {
            old = vram_rw(fbp, fbw, fpsm, (uint32_t)x, (uint32_t)y, 0, 0);
            c = (old & m) | (c & ~m);
        }
        vram_rw(fbp, fbw, fpsm, (uint32_t)x, (uint32_t)y, 1, c);
        sf->drawn++;
        sPix[3]++;
    }
    if (write_z) {
        vram_rw(zbp, fbw, zpsm, (uint32_t)x, (uint32_t)y, 1, z);
    }
}

/* Vertex colour and texture combined (TEX0.TFX / TCC). */
static uint32_t shade(int ctx, uint32_t vc, float s, float t, float q, int u, int v) {
    uint64_t pr = gs.prim, t0 = gs.tex0[ctx];
    uint32_t tc, c[4], out = 0, tfx = (t0 >> 35) & 3, tcc = (t0 >> 34) & 1;
    int i;

    if (!((pr >> 4) & 1)) {
        return vc;
    }
    if ((pr >> 8) & 1) {
        tc = texel(ctx, u >> 4, v >> 4);
    } else {
        float w = q != 0.0f ? 1.0f / q : 1.0f;
        tc = texel(ctx, (int)(s * w * (float)(1u << ((t0 >> 26) & 15))), (int)(t * w * (float)(1u << ((t0 >> 30) & 15))));
    }
    for (i = 0; i < 3; i++) {
        uint32_t cv = (vc >> (8 * i)) & 0xFF, ct = (tc >> (8 * i)) & 0xFF, av = vc >> 24;
        c[i] = tfx == 0 ? (ct * cv) >> 7 : tfx == 1 ? ct : ((ct * cv) >> 7) + av;
        if (c[i] > 255) { c[i] = 255; }
        out |= c[i] << (8 * i);
    }
    {
        uint32_t av = vc >> 24, at = tc >> 24;
        c[3] = !tcc ? av : tfx == 0 ? (at * av) >> 7 : tfx == 2 ? at + av : at;
        if (c[3] > 255) { c[3] = 255; }
    }
    return out | c[3] << 24;
}

/* ------------------------------------------------------------------------------------------------ primitives */

static uint32_t vcol(const Vertex *v) {
    return v->r | v->g << 8 | v->b << 16 | (uint32_t)v->a << 24;
}

static void draw_sprite(Target *sf, int ctx, const Vertex *a, const Vertex *b) {
    float x0 = a->x, x1 = b->x, y0 = a->y, y1 = b->y;
    int xa, xb, ya, yb, x, y;
    uint32_t col = vcol(b);

    if (x0 > x1) { const Vertex *t = a; a = b; b = t; x0 = a->x; x1 = b->x; }
    xa = (int)(x0 + 0.9375f); xb = (int)(x1 + 0.9375f);
    if (y0 <= y1) { ya = (int)(y0 + 0.9375f); yb = (int)(y1 + 0.9375f); } else { ya = (int)(y1 + 0.9375f); yb = (int)(y0 + 0.9375f); }
    for (y = ya; y < yb; y++) {
        float fy = y1 != y0 ? ((float)y - y0) / (y1 - y0) : 0.0f;
        for (x = xa; x < xb; x++) {
            float fx = x1 != x0 ? ((float)x - x0) / (x1 - x0) : 0.0f;
            pixel(sf, ctx, x, y, b->z, shade(ctx, col, a->s + (b->s - a->s) * fx, a->t + (b->t - a->t) * fy, b->q,
                                             (int)((float)a->u + (float)(b->u - a->u) * fx), (int)((float)a->v + (float)(b->v - a->v) * fy)));
        }
    }
}

static float edge(const Vertex *a, const Vertex *b, float x, float y) {
    return (b->x - a->x) * (y - a->y) - (b->y - a->y) * (x - a->x);
}

static void draw_triangle(Target *sf, int ctx, const Vertex *a, const Vertex *b, const Vertex *c) {
    float area = edge(a, b, c->x, c->y);
    int gouraud = (gs.prim >> 3) & 1;
    float minx = a->x, maxx = a->x, miny = a->y, maxy = a->y;
    int x, y;

    if (area == 0.0f) {
        return;
    }
    if (b->x < minx) { minx = b->x; } if (c->x < minx) { minx = c->x; }
    if (b->x > maxx) { maxx = b->x; } if (c->x > maxx) { maxx = c->x; }
    if (b->y < miny) { miny = b->y; } if (c->y < miny) { miny = c->y; }
    if (b->y > maxy) { maxy = b->y; } if (c->y > maxy) { maxy = c->y; }
    if (minx < 0) { minx = 0; } if (miny < 0) { miny = 0; }
    if (maxx > SURF_W - 1) { maxx = SURF_W - 1; } if (maxy > SURF_H - 1) { maxy = SURF_H - 1; }
    for (y = (int)miny; y <= (int)maxy; y++) {
        for (x = (int)minx; x <= (int)maxx; x++) {
            /* weights in double precision and results rounded, not truncated: with float weights that sum to just
               under 1 a flat triangle's depth came out one unit low on some pixels, and the fighters' black outline
               hull (drawn at almost the same depth as the body) showed through as speckles */
            double w0 = (double)edge(b, c, (float)x, (float)y) / (double)area, w1 = (double)edge(c, a, (float)x, (float)y) / (double)area, w2 = 1.0 - w0 - w1;
            uint32_t col;

            if (w0 < 0.0 || w1 < 0.0 || w2 < -1e-9) {
                continue;
            }
            if (gouraud) {
                col = (uint32_t)(a->r * w0 + b->r * w1 + c->r * w2 + 0.5) | (uint32_t)(a->g * w0 + b->g * w1 + c->g * w2 + 0.5) << 8 |
                      (uint32_t)(a->b * w0 + b->b * w1 + c->b * w2 + 0.5) << 16 | (uint32_t)(a->a * w0 + b->a * w1 + c->a * w2 + 0.5) << 24;
            } else {
                col = vcol(c);
            }
            pixel(sf, ctx, x, y, (uint32_t)((double)a->z * w0 + (double)b->z * w1 + (double)c->z * w2 + 0.5),
                  shade(ctx, col, (float)(a->s * w0 + b->s * w1 + c->s * w2), (float)(a->t * w0 + b->t * w1 + c->t * w2),
                        (float)(a->q * w0 + b->q * w1 + c->q * w2), (int)(a->u * w0 + b->u * w1 + c->u * w2),
                        (int)(a->v * w0 + b->v * w1 + c->v * w2)));
        }
    }
}

static void draw_line(Target *sf, int ctx, const Vertex *a, const Vertex *b) {
    float dx = b->x - a->x, dy = b->y - a->y;
    int n = (int)((dx < 0 ? -dx : dx) > (dy < 0 ? -dy : dy) ? (dx < 0 ? -dx : dx) : (dy < 0 ? -dy : dy)), i;

    for (i = 0; i <= n; i++) {
        float f = n ? (float)i / (float)n : 0.0f;
        pixel(sf, ctx, (int)(a->x + dx * f), (int)(a->y + dy * f), b->z, vcol(b));
    }
}

/* The seam's exact positions. A model's seam (the strip joining two of its parts: the back of Videl's shirt) is
   projected on the CPU and sent as plain GS triangles, rounded to the GS's 1/16 pixel (src/port/vu0_a.c, the seam
   routine); the parts beside it come out of the vertex programs, which the port draws at full precision. Their
   shared edges did not meet: pixels covered by neither showed the black outline behind, a dashed line down the
   seam, at 1x already and more at higher resolutions. The routine leaves here each vertex's position before the
   rounding, under the rounded one; a GS vertex with that rounded position (and depth) is drawn at it. Kept, not
   cleared (the game's thread writes while the render thread reads): an entry from before is off by less than the
   1/16 pixel the rounding was, and a read is checked against its key. BT3_SEAM_ROUND=1: as before. */
#define SEAM_SLOTS 16384
static struct { volatile uint64_t key; volatile float fx, fy; } sSeam[SEAM_SLOTS];
static int sSeamOn = -1;
static int sSeamWiden = 1; /* BT3_SEAM_WIDEN=0: seam triangles at their own size */

static uint64_t seam_key(uint32_t x, uint32_t y, uint32_t z) {
    return ((uint64_t)(z & 0xFFFFFF) << 32 | (uint64_t)(y & 0xFFFF) << 16 | (x & 0xFFFF)) | 1ull << 63; /* (never 0) */
}

void Port_SeamExact(uint32_t x, uint32_t y, uint32_t z, uint32_t fxBits, uint32_t fyBits) {
    uint64_t key = seam_key(x, y, z >> 4); /* (the seam goes to the GS as XYZF2: its depth is the word's bits 4..27) */
    float fx, fy;
    memcpy(&fx, &fxBits, 4);
    memcpy(&fy, &fyBits, 4);
    unsigned slot = (unsigned)((key * 0x9E3779B97F4A7C15ull) >> 50) & (SEAM_SLOTS - 1);
    if (sSeamOn < 0) {
        sSeamOn = getenv("BT3_SEAM_ROUND") == NULL || atoi(getenv("BT3_SEAM_ROUND")) == 0;
        sSeamWiden = getenv("BT3_SEAM_WIDEN") == NULL || atoi(getenv("BT3_SEAM_WIDEN")) != 0;
    }
    __atomic_store_n(&sSeam[slot].key, 0, __ATOMIC_RELEASE); /* (a reader in between finds no key) */
    sSeam[slot].fx = fx;
    sSeam[slot].fy = fy;
    __atomic_store_n(&sSeam[slot].key, key, __ATOMIC_RELEASE);
}

static int seam_exact(uint32_t x, uint32_t y, uint32_t z, float *fx, float *fy) {
    uint64_t key = seam_key(x, y, z);
    unsigned slot = (unsigned)((key * 0x9E3779B97F4A7C15ull) >> 50) & (SEAM_SLOTS - 1);
    if (sSeamOn != 1 || __atomic_load_n(&sSeam[slot].key, __ATOMIC_ACQUIRE) != key) {
        return 0;
    }
    *fx = sSeam[slot].fx;
    *fy = sSeam[slot].fy;
    return __atomic_load_n(&sSeam[slot].key, __ATOMIC_ACQUIRE) == key;
}

/* Which of gs.vtx are a seam's (seam_exact found them): a triangle of three is drawn a little larger (seam_widen). */
static uint8_t sVtxSeam[3];

/* A seam triangle, half a picture pixel larger all round (each corner moved that far from the middle, at the internal
   resolution). Even at their exact positions the seam and the parts beside it left a pixel open here and there,
   where one's edge has a corner the other's has not; overlapping them a little closes those. */
static void seam_widen(Vertex *t) {
    /* (Android: the internal resolution in quarter steps, gsScale4; the PC's whole-step gsScale is not in this
       renderer, and an `extern int gsScale` here was linked to a function of the game's of that name) */
    extern int gsScale4;
    float cx = (t[0].x + t[1].x + t[2].x) / 3.0f, cy = (t[0].y + t[1].y + t[2].y) / 3.0f;
    float d = 0.5f / (gsScale4 > 0 ? (float)gsScale4 * 0.25f : 1.0f);
    int i;
    for (i = 0; i < 3; i++) {
        float dx = t[i].x - cx, dy = t[i].y - cy, len = sqrtf(dx * dx + dy * dy);
        if (len > 1e-4f) {
            t[i].x += dx / len * d;
            t[i].y += dy / len * d;
        }
    }
}

static int sGsMute;
/* A vertex arrives (XYZ2 / XYZF2 with kick = 1, XYZ3 / XYZF3 with kick = 0). */
static void vertex(uint32_t x, uint32_t y, uint32_t z, int kick) {
    int seamHit = 0;
    int ctx = (gs.prim >> 9) & 1, type = gs.prim & 7;
    Target *sf;
    Vertex v;

    if (GS_NO_PICTURE && !(type == 6 && ((gs.frame[ctx] >> 16) & 0x3F) == 1)) {
        /* A frame that is only being re-run draws nothing, so its vertices are not even collected: all but the
           sprites into TEXTURE memory (the rectangle case below, which changes what later frames read). */
        return;
    }
    sStat[5]++;
    v.x = ((float)(int)x - (float)(gs.xyoffset[ctx] & 0xFFFF)) / 16.0f;
    v.y = ((float)(int)y - (float)((gs.xyoffset[ctx] >> 32) & 0xFFFF)) / 16.0f;
    v.z = z;
    {   /* a seam's vertex: where it was before the rounding (Port_SeamExact) */
        float fx, fy;
        if (sGpu && seam_exact(x, y, z, &fx, &fy)) {
            seamHit = 1;
            v.x = fx - (float)(gs.xyoffset[ctx] & 0xFFFF) / 16.0f;
            v.y = fy - (float)((gs.xyoffset[ctx] >> 32) & 0xFFFF) / 16.0f;
        }
    }
    v.r = gs.rgbaq & 0xFF; v.g = (gs.rgbaq >> 8) & 0xFF; v.b = (gs.rgbaq >> 16) & 0xFF; v.a = (gs.rgbaq >> 24) & 0xFF;
    memcpy(&v.s, &gs.st, 4);
    { uint32_t tt = (uint32_t)(gs.st >> 32); memcpy(&v.t, &tt, 4); }
    v.q = gs.q;
    v.u = gs.uv & 0x3FFF; v.v = (gs.uv >> 16) & 0x3FFF;
    if (gs.vcount < 3) {
        sVtxSeam[gs.vcount] = (uint8_t)seamHit;
        gs.vtx[gs.vcount++] = v;
    } else {
        sVtxSeam[0] = sVtxSeam[1];
        sVtxSeam[1] = sVtxSeam[2];
        sVtxSeam[2] = (uint8_t)seamHit;
        gs.vtx[0] = gs.vtx[1]; gs.vtx[1] = gs.vtx[2]; gs.vtx[2] = v;
    }
    gs.strip++;
    sf = target_get(gs.frame[ctx] & 0x1FF);
    {   /* BT3_GS_STOP=<n>: in the frame named by BT3_GS_FROM, draw only the first n primitives (to find what covers what) */
        static int stop = -1;
        static unsigned count, frame = 0xFFFFFFFFu;
        if (stop < 0) { stop = getenv("BT3_GS_STOP") != NULL ? atoi(getenv("BT3_GS_STOP")) : 0; }
        if (frame != sFrame) { frame = sFrame; count = 0; }
        /* counted in complete primitives, the unit of the BT3_GS_DUMP listing */
        if (kick && gs.vcount >= (type == 6 || type == 1 || type == 2 ? 2 : type == 0 ? 1 : 3)) { count++; }
        if (stop > 0 && (int)sFrame == sDrawFrom && count > (unsigned)stop) { kick = 0; }
    }
    if ((int)sFrame < sDrawFrom || sGsMute) {
        kick = 0; /* BT3_GS_FROM (or the markers 0x22, 0x23): uploads and state are processed, nothing is drawn */
    }
    if (sDumpFrame == (int)sFrame && kick && gs.vcount >= (type == 6 || type == 1 || type == 2 ? 2 : type == 0 ? 1 : 3)) {
        const Vertex *p0 = &gs.vtx[0], *p1 = &gs.vtx[gs.vcount - 1];
        fprintf(stderr, "  prim %d ctx %d fbp %03x abe %d tme %d fst %d | (%.1f,%.1f)-(%.1f,%.1f) z %08x uv (%d,%d)-(%d,%d) st (%.3f,%.3f) q %.3f "
                        "rgba %02x%02x%02x%02x | tbp %04x psm %02x tw %d th %d cbp %04x | xyoff %d,%d scis %d..%d,%d..%d alpha %llx test %llx frame %llx zbuf %llx\n",
                type, ctx, (unsigned)(gs.frame[ctx] & 0x1FF), (int)((gs.prim >> 6) & 1), (int)((gs.prim >> 4) & 1), (int)((gs.prim >> 8) & 1),
                p0->x, p0->y, p1->x, p1->y, p1->z, p0->u >> 4, p0->v >> 4, p1->u >> 4, p1->v >> 4, p1->s, p1->t, p1->q, p1->r, p1->g, p1->b, p1->a,
                (unsigned)(gs.tex0[ctx] & 0x3FFF), (unsigned)((gs.tex0[ctx] >> 20) & 0x3F), 1 << ((gs.tex0[ctx] >> 26) & 15),
                1 << ((gs.tex0[ctx] >> 30) & 15), (unsigned)((gs.tex0[ctx] >> 37) & 0x3FFF),
                (int)(gs.xyoffset[ctx] & 0xFFFF) >> 4, (int)((gs.xyoffset[ctx] >> 32) & 0xFFFF) >> 4,
                (int)(gs.scissor[ctx] & 0x7FF), (int)((gs.scissor[ctx] >> 16) & 0x7FF), (int)((gs.scissor[ctx] >> 32) & 0x7FF),
                (int)((gs.scissor[ctx] >> 48) & 0x7FF), (unsigned long long)gs.alpha[ctx], (unsigned long long)gs.test[ctx],
                (unsigned long long)gs.frame[ctx], (unsigned long long)gs.zbuf[ctx]);
        if ((gs.prim >> 4) & 1) {
            uint32_t tx = texel(ctx, 8, 8), cb = (uint32_t)((gs.tex0[ctx] >> 37) & 0x3FFF), cp = (uint32_t)((gs.tex0[ctx] >> 51) & 15);
            fprintf(stderr, "    tex: tbw %u cpsm %x csm %u csa %u tcc %u tfx %u texa %llx | texel(8,8) %08x | clut[0..3] %08x %08x %08x %08x\n",
                    (unsigned)((gs.tex0[ctx] >> 14) & 0x3F), cp, (unsigned)((gs.tex0[ctx] >> 55) & 1), (unsigned)((gs.tex0[ctx] >> 56) & 31),
                    (unsigned)((gs.tex0[ctx] >> 34) & 1), (unsigned)((gs.tex0[ctx] >> 35) & 3), (unsigned long long)gs.texa, tx,
                    vram_rw(cb, 1, cp, 0, 0, 0, 0), vram_rw(cb, 1, cp, 1, 0, 0, 0), vram_rw(cb, 1, cp, 2, 0, 0, 0), vram_rw(cb, 1, cp, 3, 0, 0, 0));
        }
    }
    /* BT3_GS_ZDUMP=<frame>: when that frame first draws through the depth tint's table (CLUT 0x3E64), write the
       depth page (512 x 448 words: depth in the low 24 bits, the byte the effects index on top) to zdump.bin */
    if (kick && type == 6 && gs.vcount == 2 && getenv("BT3_GS_ZDUMP") != NULL && (int)sFrame == atoi(getenv("BT3_GS_ZDUMP")) &&
        ((gs.tex0[ctx] >> 37) & 0x3FFF) == 0x3E64) {
        static int done;
        if (!done) {
            FILE *f = fopen("zdump.bin", "wb");
            uint32_t x, y;
            done = 1;
            for (y = 0; y < 448; y++) {
                for (x = 0; x < 512; x++) {
                    uint32_t w = Gs_VramRead(0xE0 * 32, 8, 0, x, y);
                    fwrite(&w, 4, 1, f);
                }
            }
            fclose(f);
        }
    }
    switch (type) {
    case 0: if (kick) { if (sGpu) { GsGpu_Draw(0, ctx, &v); } else { pixel(sf, ctx, (int)v.x, (int)v.y, v.z, vcol(&v)); } } gs.vcount = 0; break;
    case 1: if (gs.vcount == 2) { if (kick) { if (sGpu) { GsGpu_Draw(1, ctx, gs.vtx); } else { draw_line(sf, ctx, &gs.vtx[0], &gs.vtx[1]); } } gs.vcount = 0; } break;
    case 2: if (gs.vcount == 2) { if (kick) { if (sGpu) { GsGpu_Draw(1, ctx, gs.vtx); } else { draw_line(sf, ctx, &gs.vtx[0], &gs.vtx[1]); } } gs.vtx[0] = gs.vtx[1]; gs.vcount = 1; } break;
    case 3: if (gs.vcount == 3) { if (kick) { if (sGpu && sVtxSeam[0] && sVtxSeam[1] && sVtxSeam[2] && sSeamWiden) { Vertex t[3] = {gs.vtx[0], gs.vtx[1], gs.vtx[2]}; seam_widen(t); GsGpu_Draw(3, ctx, t); } else if (sGpu) { GsGpu_Draw(3, ctx, gs.vtx); } else { draw_triangle(sf, ctx, &gs.vtx[0], &gs.vtx[1], &gs.vtx[2]); } } gs.vcount = 0; } break;
    case 4: if (gs.vcount == 3 && kick) { if (sGpu) { GsGpu_Draw(3, ctx, gs.vtx); } else { draw_triangle(sf, ctx, &gs.vtx[0], &gs.vtx[1], &gs.vtx[2]); } } break;
    case 5:
        if (gs.vcount == 3) {
            if (kick) { if (sGpu) { GsGpu_Draw(3, ctx, gs.vtx); } else { draw_triangle(sf, ctx, &gs.vtx[0], &gs.vtx[1], &gs.vtx[2]); } }
            gs.vtx[1] = gs.vtx[2]; /* fan: keep the first vertex */
            gs.vcount = 2;
        }
        break;
    case 6:
        if (gs.vcount == 2) {
            /* A rectangle drawn into TEXTURE memory (a page the game uploads to, addressed as a 64-pixel-wide
               buffer): the game paints over its fighters' palettes this way, to give them all one alpha before the
               see-through pass. That has to happen in GS memory, where the GPU back end reads palettes from. */
            uint32_t fb = (uint32_t)(gs.frame[ctx] & 0x1FF);
            if (kick && sGpu && !(gs.prim & 0x10) && ((gs.frame[ctx] >> 16) & 0x3F) == 1 && gGsPageGen[fb] != 0) {
                draw_sprite(sf, ctx, &gs.vtx[0], &gs.vtx[1]);
                gGsPageGen[fb]++;
                gGsPageGen[(fb + 1) & 511]++;
                gGsPageEpoch++;
            } else if (kick) {
                if (sGpu) { GsGpu_Draw(6, ctx, gs.vtx); } else { draw_sprite(sf, ctx, &gs.vtx[0], &gs.vtx[1]); }
            }
            gs.vcount = 0;
        }
        break;
    default: break;
    }
}

/* ------------------------------------------------------------------------------------------------ registers */

static void transfer_begin(void) {
    if (sDumpFrame == (int)sFrame && (gs.trxdir & 3) != 0) {
        fprintf(stderr, "  transfer dir %u: sbp %04x sbw %u spsm %02x -> dbp %04x dbw %u dpsm %02x, from %u,%u to %u,%u size %ux%u\n",
                (unsigned)(gs.trxdir & 3), (unsigned)(gs.bitbltbuf & 0x3FFF), (unsigned)((gs.bitbltbuf >> 16) & 0x3F),
                (unsigned)((gs.bitbltbuf >> 24) & 0x3F), (unsigned)((gs.bitbltbuf >> 32) & 0x3FFF), (unsigned)((gs.bitbltbuf >> 48) & 0x3F),
                (unsigned)((gs.bitbltbuf >> 56) & 0x3F), (unsigned)(gs.trxpos & 0x7FF), (unsigned)((gs.trxpos >> 16) & 0x7FF),
                (unsigned)((gs.trxpos >> 32) & 0x7FF), (unsigned)((gs.trxpos >> 48) & 0x7FF), (unsigned)(gs.trxreg & 0xFFF),
                (unsigned)((gs.trxreg >> 32) & 0xFFF));
    }
    gs.transfer = (gs.trxdir & 3) == 0; /* only host -> GS */
    gs.tx = (gs.trxpos >> 32) & 0x7FF;
    gs.ty = (gs.trxpos >> 48) & 0x7FF;
    gs.tw = gs.trxreg & 0xFFF;
    gs.th = (gs.trxreg >> 32) & 0xFFF;
    gs.tpos = 0;
    if (sDumpFrame == (int)sFrame) {
        fprintf(stderr, "  upload dbp %04x dbw %u psm %02x at %u,%u size %ux%u\n", (unsigned)((gs.bitbltbuf >> 32) & 0x3FFF),
                (unsigned)((gs.bitbltbuf >> 48) & 0x3F), (unsigned)((gs.bitbltbuf >> 56) & 0x3F), gs.tx, gs.ty, gs.tw, gs.th);
    }
}

static uint64_t now_ns(void); /* (below) */

static void transfer_data(const uint8_t *p, uint32_t bytes) {
    uint32_t dbp = (gs.bitbltbuf >> 32) & 0x3FFF, dbw = (gs.bitbltbuf >> 48) & 0x3F, dpsm = (gs.bitbltbuf >> 56) & 0x3F;
    uint32_t bits, total, i;
    uint64_t dirtyPages[8] = {0};

    if (!gs.transfer || gs.tw == 0) {
        return;
    }
    /* A picture uploaded straight into a display buffer (the movies: page 0, 512 wide, the second buffer 448 lines
       down): the GPU back end has to copy it from GS memory into that buffer's texture at the end of the frame. */
    if (dbp == 0 && dbw == 8 && Gs_PsmBits(dpsm) == 32) {
        unsigned bit = gs.ty < 448 ? 1u : 2u;
        if (!(gGsFbUploads & bit) && sGpu) {
            GsGpu_FbUpload(bit == 2); /* its place among the frame's draws: after the clear, before a fade */
        }
        gGsFbUploads |= bit;
    }
    bits = (uint32_t)Gs_PsmBits(dpsm);
    total = gs.tw * gs.th;
    /* Real per-page VRAM dirty tracking: the game re-uploads megabytes of identical stage textures every frame.
       Only mark an 8 KB page dirty when at least one byte in sVram actually changed (also fixes horizontal tx>0 spans). */
#define MARK_VRAM_BYTE(off_) do { uint32_t _pg = ((uint32_t)(off_) >> 13) & 511u; dirtyPages[_pg >> 6] |= 1ull << (_pg & 63u); } while (0)
    i = 0;
    if (dpsm == 0x00 || dpsm == 0x02 || dpsm == 0x0A || dpsm == 0x13 || dpsm == 0x14) {
        uint32_t bw = dbw ? dbw : 1, count = bytes * 8 / bits;
        uint8_t *vram8 = (uint8_t *)sVram; /* (little-endian hosts only, as everything here) */
        uint16_t *vram16 = (uint16_t *)sVram;
        while (i < count && gs.tpos < total) {
            uint32_t col = gs.tpos % gs.tw, y = gs.ty + gs.tpos / gs.tw, x = gs.tx + col, run = gs.tw - col, j;
            if (run > count - i) {
                run = count - i;
            }
            if (dpsm == 0x13) {
                const uint16_t *in = sIn8[y & 63];
                uint32_t base = (dbp + (y >> 6) * 32 * (bw >> 1)) << 8;
                for (j = 0; j < run; j++, x++) {
                    uint32_t off = (base + ((x >> 7) << 13) + in[x & 127]) & 0x3FFFFF;
                    uint8_t nv = p[i + j];
                    if (vram8[off] != nv) {
                        vram8[off] = nv;
                        MARK_VRAM_BYTE(off);
                    }
                }
            } else if (dpsm == 0x14) {
                const uint16_t *in = sIn4[y & 127];
                uint32_t base = (dbp + (y >> 7) * 32 * (bw >> 1)) << 9;
                for (j = 0; j < run; j++, x++) {
                    uint32_t a = base + ((x >> 7) << 14) + in[x & 127], k = i + j;
                    uint32_t off = (a >> 1) & 0x3FFFFF;
                    uint8_t old = vram8[off];
                    uint32_t c = (p[k >> 1] >> ((k & 1) * 4)) & 15;
                    uint8_t nv = (a & 1) ? (uint8_t)((old & 0x0F) | (c << 4)) : (uint8_t)((old & 0xF0) | c);
                    if (old != nv) {
                        vram8[off] = nv;
                        MARK_VRAM_BYTE(off);
                    }
                }
            } else if (dpsm == 0x00) {
                const uint16_t *in = sIn32[y & 31];
                uint32_t base = (dbp + (y >> 5) * 32 * bw) << 6;
                for (j = 0; j < run; j++, x++) {
                    uint32_t idx = (base + ((x >> 6) << 11) + in[x & 63]) & 0xFFFFF;
                    uint32_t nv;
                    memcpy(&nv, &p[(i + j) * 4], 4);
                    if (sVram[idx] != nv) {
                        sVram[idx] = nv;
                        MARK_VRAM_BYTE(idx << 2);
                    }
                }
            } else {
                const uint16_t *in = sIn16[dpsm == 0x0A][y & 63];
                uint32_t base = (dbp + (y >> 6) * 32 * bw) << 7;
                for (j = 0; j < run; j++, x++) {
                    uint32_t idx = (base + ((x >> 6) << 12) + in[x & 63]) & 0x1FFFFF;
                    uint16_t nv;
                    memcpy(&nv, &p[(i + j) * 2], 2);
                    if (vram16[idx] != nv) {
                        vram16[idx] = nv;
                        MARK_VRAM_BYTE(idx << 1);
                    }
                }
            }
            i += run;
            gs.tpos += run;
        }
    }
#undef MARK_VRAM_BYTE
    for (; i * bits < bytes * 8 && gs.tpos < total; gs.tpos++, i++) {
        uint32_t x = gs.tx + gs.tpos % gs.tw, y = gs.ty + gs.tpos / gs.tw, c;

        switch (bits) {
        case 32: c = p[i * 4] | p[i * 4 + 1] << 8 | p[i * 4 + 2] << 16 | (uint32_t)p[i * 4 + 3] << 24; break;
        case 24: c = p[i * 3] | p[i * 3 + 1] << 8 | p[i * 3 + 2] << 16; break;
        case 16: c = p[i * 2] | p[i * 2 + 1] << 8; break;
        case 8: c = p[i]; break;
        default: c = (p[i / 2] >> ((i & 1) * 4)) & 15; break;
        }
        vram_write_dirty(dbp, dbw, dpsm, x, y, c, dirtyPages);
    }
    {
        int anyDirty = 0;
        uint32_t w;
        for (w = 0; w < 8; w++) {
            uint64_t mask = dirtyPages[w];
            if (mask != 0) {
                anyDirty = 1;
                while (mask != 0) {
                    unsigned bit = (unsigned)__builtin_ctzll(mask);
                    gGsPageGen[(w << 6) | bit]++;
                    mask &= mask - 1;
                }
            }
        }
        if (anyDirty) {
            gGsPageEpoch++;
        }
    }
}

/* PRMODECONT.AC = 1: the attributes (shading, texturing, fogging, blending, ...) are PRIM's own; AC = 0: they come
   from PRMODE and PRIM only gives the primitive type. The game switches to PRMODE for its shadow passes. */
static void prim_update(void) {
    gs.prim = (gs.prmodecont & 1) ? gs.primRaw : (gs.primRaw & 7) | (gs.prmode & 0x7F8);
}

static void reg_write(uint32_t addr, uint64_t d) {
    sStat[4]++;
    if (sDumpFrame == (int)sFrame && (addr == 0x4C || addr == 0x4D || addr == 0x18 || addr == 0x19 || addr == 0x40 || addr == 0x41 ||
                                       addr == 0x4E || addr == 0x4F || addr == 0x1A || addr == 0x1B)) {
        fprintf(stderr, "  reg %02x = %llx\n", addr, (unsigned long long)d);
    }
    switch (addr) {
    case 0x00: gs.primRaw = d; prim_update(); gs.vcount = 0; gs.strip = 0; break;
    case 0x01: gs.rgbaq = d; { uint32_t q = (uint32_t)(d >> 32); memcpy(&gs.q, &q, 4); } break;
    case 0x02: gs.st = d; break;
    case 0x03: gs.uv = d; break;
    case 0x04: vertex(d & 0xFFFF, (d >> 16) & 0xFFFF, (uint32_t)((d >> 32) & 0xFFFFFF), 1); break;
    case 0x05: vertex(d & 0xFFFF, (d >> 16) & 0xFFFF, (uint32_t)(d >> 32), 1); break;
    case 0x06: case 0x07: gs.tex0[addr - 6] = d; break;
    case 0x08: case 0x09: gs.clamp[addr - 8] = d; break;
    case 0x0C: vertex(d & 0xFFFF, (d >> 16) & 0xFFFF, (uint32_t)((d >> 32) & 0xFFFFFF), 0); break;
    case 0x0D: vertex(d & 0xFFFF, (d >> 16) & 0xFFFF, (uint32_t)(d >> 32), 0); break;
    case 0x14: case 0x15: gs.tex1[addr - 0x14] = d; break;
    case 0x16: case 0x17: gs.tex0[addr - 0x16] = (gs.tex0[addr - 0x16] & ~0x1FFFFFE003F00000ull) | (d & 0x1FFFFFE003F00000ull); break; /* TEX2: PSM and CLUT fields */
    case 0x18: case 0x19: gs.xyoffset[addr - 0x18] = d; break;
    case 0x1A: gs.prmodecont = d; prim_update(); break;
    case 0x1B: gs.prmode = d; prim_update(); break;
    case 0x3B: gs.texa = d; break;
    case 0x40: case 0x41: gs.scissor[addr - 0x40] = d; break;
    case 0x42: case 0x43: gs.alpha[addr - 0x42] = d; break;
    case 0x47: case 0x48: gs.test[addr - 0x47] = d; break;
    case 0x4A: case 0x4B: gs.fba[addr - 0x4A] = d & 1; break;
    case 0x4C: case 0x4D: gs.frame[addr - 0x4C] = d; break;
    case 0x4E: case 0x4F: gs.zbuf[addr - 0x4E] = d; break;
    case 0x50: gs.bitbltbuf = d; break;
    case 0x51: gs.trxpos = d; break;
    case 0x52: gs.trxreg = d; break;
    case 0x53: gs.trxdir = d; transfer_begin(); break;
    case 0x7F: /* not a GS register: the port's marker (gs_marker.c) */
        if (d == 0x22 || d == 0x23) { /* what the game draws from here to 0x23 is not shown (port_charsel.c) */
            sGsMute = d == 0x22;
        } else if (sGpu) {
            GsGpu_Native((int)d);
        }
        break;
    default: break;
    }
}

static int render_register(uint32_t addr, uint64_t data);
void Gs_RegWrite(uint32_t addr, uint64_t d) {
    if (render_register(addr, d)) {
        return;
    }
    reg_write(addr, d);
}

int GsGpu_Enabled(void) {
    return sGpu;
}

/* ------------------------------------------------------------------------------------------------ GIF */

static uint64_t sGifTagLo, sGifTagHi; /* current tag: persists across runs */
static uint32_t sGifLoops, sGifReg;   /* loops left, register index within the loop */
static uint32_t sVifDirect;           /* quadwords of GIF data still to come */
static uint32_t sVifPend, sVifNeed, sVifHave;

void Gs_ResetVifGifState(void) {
    sGifLoops = 0;
    sGifReg = 0;
    sVifDirect = 0;
    sVifPend = 0;
    sVifNeed = 0;
    sVifHave = 0;
}

/* One run of GIF data (whole quadwords). */
void Gs_Gif(const uint8_t *p, uint32_t qwc) {
    const uint64_t *q = (const uint64_t *)p;

    while (qwc != 0) {
        uint32_t flg, nreg;

        if (sGifLoops == 0) {
            sStat[3]++;
            sGifTagLo = q[0];
            sGifTagHi = q[1];
            q += 2;
            qwc--;
            sGifLoops = sGifTagLo & 0x7FFF;
            sGifReg = 0;
            if (sGifLoops != 0 && ((sGifTagLo >> 46) & 1) && ((sGifTagLo >> 58) & 3) == 0) {
                reg_write(0, (sGifTagLo >> 47) & 0x7FF);
            }
            continue;
        }
        flg = (sGifTagLo >> 58) & 3;
        nreg = (sGifTagLo >> 60) & 15;
        if (nreg == 0) {
            nreg = 16;
        }
        if (flg == 0) { /* PACKED: one quadword per register */
            uint32_t r = (sGifTagHi >> (4 * sGifReg)) & 15;
            uint64_t lo = q[0], hi = q[1];

            switch (r) {
            case 0x0: reg_write(0, lo & 0x7FF); break;
            case 0x1: reg_write(1, (lo & 0xFF) | ((lo >> 32) & 0xFF) << 8 | (hi & 0xFF) << 16 | ((hi >> 32) & 0xFF) << 24 |
                                   (uint64_t)*(uint32_t *)&gs.q << 32); break;
            case 0x2: gs.st = lo; { uint32_t qq = (uint32_t)hi; memcpy(&gs.q, &qq, 4); } break;
            case 0x3: reg_write(3, (lo & 0x3FFF) | ((lo >> 32) & 0x3FFF) << 16); break;
            case 0x4: vertex(lo & 0xFFFF, (lo >> 32) & 0xFFFF, (uint32_t)((hi >> 4) & 0xFFFFFF), !((hi >> 47) & 1)); break;
            case 0x5: vertex(lo & 0xFFFF, (lo >> 32) & 0xFFFF, (uint32_t)hi, !((hi >> 47) & 1)); break;
            case 0xC: vertex(lo & 0xFFFF, (lo >> 32) & 0xFFFF, (uint32_t)((hi >> 4) & 0xFFFFFF), 0); break;
            case 0xD: vertex(lo & 0xFFFF, (lo >> 32) & 0xFFFF, (uint32_t)hi, 0); break;
            case 0xE: reg_write((uint32_t)(hi & 0xFF), lo); break;
            case 0xF: break;
            default: reg_write(r, lo); break;
            }
            q += 2;
            qwc--;
            if (++sGifReg == nreg) {
                sGifReg = 0;
                sGifLoops--;
            }
        } else if (flg == 1) { /* REGLIST: 64 bits per register */
            int half;
            for (half = 0; half < 2 && sGifLoops != 0; half++) {
                uint32_t r = (sGifTagHi >> (4 * sGifReg)) & 15;
                if (r != 0xE && r != 0xF) {
                    reg_write(r, q[half]);
                }
                if (++sGifReg == nreg) {
                    sGifReg = 0;
                    sGifLoops--;
                }
            }
            q += 2;
            qwc--;
        } else { /* IMAGE */
            uint32_t n = sGifLoops < qwc ? sGifLoops : qwc;
            extern uint64_t gDrawXferNs; /* (BT3_DRAW_LOG: the time writing pictures into GS memory) */
            int timed = getenv("BT3_DRAW_LOG") != NULL; /* (a clock read costs: only when the log asks for it) */
            uint64_t t0 = timed ? now_ns() : 0;
            sStat[6] += n;
            transfer_data((const uint8_t *)q, n * 16);
            if (timed) {
                gDrawXferNs += now_ns() - t0;
            }
            q += 2 * n;
            qwc -= n;
            sGifLoops -= n;
        }
    }
}

/* ------------------------------------------------------------------------------------------------ VIF1 */

/* One run of VIF data (32-bit words): GIF data (DIRECT) goes to the GS, everything else to VU1 (gs_vu1.c).
   A command's data may continue in the next run (the command word often sits in the DMA tag, its data behind):
   DIRECT data is passed on as it comes, the data of the other commands is collected first. */
static void vif(const uint32_t *w, uint32_t count) {
    static uint32_t buf[2048]; /* a command waiting for `sVifNeed` words of data */
    uint32_t i = 0;

    while (i < count) {
        uint32_t code, cmd, num, imm;

        if (sVifDirect != 0) {
            uint32_t qwc = (count - i) / 4 < sVifDirect ? (count - i) / 4 : sVifDirect;
            if (qwc == 0) {
                break; /* misaligned run: drop it */
            }
            sStat[2] += qwc;
            Gs_Gif((const uint8_t *)&w[i], qwc);
            i += qwc * 4;
            sVifDirect -= qwc;
            continue;
        }
        if (sVifNeed != 0 && sVifHave == 0 && count - i >= sVifNeed && sVifNeed <= 2048) {
            /* The command's data is all here, which is the usual case: used where it lies. (Copying it to `buf`
               first was a fifth of all the copying of a frame; the vertex data is copied again by the unpack.) */
            const uint32_t *b = &w[i];
            uint32_t c = (sVifPend >> 24) & 0x7F, pn = (sVifPend >> 16) & 0xFF;
            if (c == 0x20) { GsVu1_SetMask(b[0]); }
            else if (c == 0x30) { GsVu1_SetRow(b); }
            else if (c == 0x31) { GsVu1_SetCol(b); }
            else if (c == 0x4A) { GsVu1_Program(sVifPend & 0xFFFF, b, sVifNeed); }
            else { GsVu1_Unpack(c, pn, sVifPend & 0xFFFF, b); }
            i += sVifNeed;
            sVifNeed = 0;
            continue;
        }
        if (sVifNeed != 0) {
            uint32_t n = count - i < sVifNeed - sVifHave ? count - i : sVifNeed - sVifHave;
            if (sVifHave + n <= 2048) {
                memcpy(&buf[sVifHave], &w[i], n * 4);
            }
            sVifHave += n;
            i += n;
            if (sVifHave == sVifNeed) {
                uint32_t c = (sVifPend >> 24) & 0x7F, pn = (sVifPend >> 16) & 0xFF;
                if (sVifNeed <= 2048) {
                    if (c == 0x20) { GsVu1_SetMask(buf[0]); }
                    else if (c == 0x30) { GsVu1_SetRow(buf); }
                    else if (c == 0x31) { GsVu1_SetCol(buf); }
                    else if (c == 0x4A) { GsVu1_Program(sVifPend & 0xFFFF, buf, sVifNeed); }
                    else { GsVu1_Unpack(c, pn, sVifPend & 0xFFFF, buf); }
                }
                sVifNeed = sVifHave = 0;
            }
            continue;
        }
        code = w[i++];
        cmd = (code >> 24) & 0x7F;
        num = (code >> 16) & 0xFF;
        imm = code & 0xFFFF;
        sStat[1]++;
        sVifPend = code;
        if (sDumpFrame == (int)sFrame && cmd != 0 && cmd != 0x50) {
            fprintf(stderr, "  vif %02x num %3u imm %04x\n", cmd, num, imm);
        }
        switch (cmd) {
        case 0x01: GsVu1_SetCycle(imm & 0xFF, (imm >> 8) & 0xFF); break;
        case 0x02: GsVu1_SetOffset(imm); break;
        case 0x03: GsVu1_SetBase(imm); break;
        case 0x04: GsVu1_SetItop(imm); break;
        case 0x05: GsVu1_SetMode(imm); break;
        case 0x14: case 0x15: case 0x17: { /* (BT3_DRAW_LOG: the time in vertex programs, their draws in it) */
            extern uint64_t gDrawVuNs;
            int timed = getenv("BT3_DRAW_LOG") != NULL; /* (two clock reads per program were 4% of the render thread) */
            uint64_t t0 = timed ? now_ns() : 0;
            GsVu1_Call(cmd == 0x17 ? -1 : (int)imm);
            if (timed) {
                gDrawVuNs += now_ns() - t0;
            }
            break;
        }
        case 0x20: sVifNeed = 1; break;
        case 0x30: case 0x31: sVifNeed = 4; break;
        case 0x4A: sVifNeed = (num ? num : 256) * 2; break;
        case 0x50: case 0x51: sVifDirect = imm ? imm : 65536; break;
        default:
            if (cmd >= 0x60) {
                sVifNeed = GsVu1_UnpackWords(cmd, num);
            }
            break;
        }
    }
}

/* ------------------------------------------------------------------------------------------------ DMA and frames */

static void screenshot(void) {
    static int every = -1;
    static uint64_t shown; /* FRAME register of the buffer that received the most pixels */
    Target *best = NULL;
    char name[64];
    FILE *fp;
    int i, x, y;

    if (every < 0) {
        every = getenv("BT3_SHOT") != NULL ? atoi(getenv("BT3_SHOT")) : 0;
    }
    {
        extern int gGsMainFbp; /* the frame's own buffer (sceGsSwapDBuff), else the one that received most pixels */
        for (i = 0; i < sTargetCount; i++) {
            if (gGsMainFbp >= 0 ? sTargets[i].fbp == (uint32_t)gGsMainFbp : (best == NULL || sTargets[i].drawn > best->drawn)) {
                best = &sTargets[i];
            }
        }
    }
    {
        /* BT3_XFADE_AT=<frame> (testing): the fight's screen cross-fade is asked for at that frame, as the game does
           between the shots of an intro, so a run without a window can show it in any fight. */
        static int at = -2;
        if (at == -2) {
            at = getenv("BT3_XFADE_AT") != NULL ? atoi(getenv("BT3_XFADE_AT")) : -1;
        }
        if (at >= 0 && (int)sFrame == at) {
            extern void ScrXfade_RequestCapture(void);
            extern void ScrXfade_Start(int request, uint32_t seconds); /* (the game's float, as its 32 bits) */
            ScrXfade_RequestCapture();
            ScrXfade_Start(1, 0x3F800000u);
        }
    }
    if (every > 0 && best != NULL && !sGpu && sFrame % (unsigned)every == 0 &&
        (getenv("BT3_SHOT_FROM") == NULL || (int)sFrame >= atoi(getenv("BT3_SHOT_FROM"))) &&
        (getenv("BT3_SHOT_TO") == NULL || (int)sFrame <= atoi(getenv("BT3_SHOT_TO")))) {
        uint64_t fr = (gs.frame[0] & 0x1FF) == best->fbp ? gs.frame[0] : (gs.frame[1] & 0x1FF) == best->fbp ? gs.frame[1] : shown;
        uint32_t fbw = (fr >> 16) & 0x3F, fpsm = (fr >> 24) & 0x3F;

        shown = fr;
        snprintf(name, sizeof(name), "port/build/shots/frame_%05u.ppm", sFrame);
        fp = fopen(name, "wb");
        if (fp != NULL) {
            fprintf(fp, "P6\n640 448\n255\n");
            for (y = 0; y < 448; y++) {
                for (x = 0; x < 640; x++) {
                    uint32_t c = x < (int)(fbw ? fbw : 10) * 64 ? vram_rw(best->fbp << 5, fbw ? fbw : 10, fpsm, (uint32_t)x, (uint32_t)y, 0, 0) : 0;
                    if (Gs_PsmBits(fpsm) == 16) {
                        c = (c & 31) << 3 | ((c >> 5) & 31) << 11 | ((c >> 10) & 31) << 19;
                    }
                    fwrite(&c, 1, 3, fp);
                }
            }
            fclose(fp);
        }
    }
    for (i = 0; i < sTargetCount; i++) {
        sTargets[i].drawn = 0;
    }
    if (!GS_RESIM) { /* (a frame that is only being re-run is not a frame of the picture; a skipped one is counted) */
        sFrame++;
    }
}

/* ---- The render thread (GPU back end only).
   On the PS2 the frame's list is executed by DMA while the CPU already runs the next frame's game logic; the game
   is built for that (two list buffers, and it waits for the previous list before sending the next one). The PC
   build does the same: the game thread hands a finished list to this thread and goes on; anything else that
   touches the GS (uploads on the GIF channel, the per-frame clear) first waits until the thread is idle, which
   is the game's own sceGsSyncPath point. The window and all drawing belong to this thread. ---- */
static pthread_t sThread;
static pthread_mutex_t sLock = PTHREAD_MUTEX_INITIALIZER;
static pthread_cond_t sWake = PTHREAD_COND_INITIALIZER, sDone = PTHREAD_COND_INITIALIZER;
static int sThreaded;
static int sJob;            /* 0 none, 1 start the GPU back end, 2 run a list, 4 register write, 5 GIF transfer */
static int sJobResim;       /* the list handed over is of a frame that is only being re-run (gPortResim then) */
_Thread_local int gsOnRenderThread; /* gs_internal.h: 1 on the render thread */
int gsListResim;            /* gs_internal.h: the list the render thread runs is a re-run frame's */
static uint32_t sJobTadr, sJobReg, sJobGifQwc;
static uint64_t sJobRegData;
static int sJobTte, sJobGifChain, sInitResult;
static int sStopping; /* the program is ending: the render thread leaves its loop (render_stop) */
static int sListDone; /* the list being run has been drawn and its first picture shown (Smooth motion's others may follow) */
static void run_chain(uint32_t tadr, int tte);
static void run_frozen(void);
void Port_GsGifChannel(uint32_t addr, uint32_t qwc, int chain);
static void walk_chain(uint32_t tadr, int tte, void (*block)(const uint32_t *tag, const uint32_t *data, uint32_t qwc, int tte));
static void freeze_block(const uint32_t *tag, const uint32_t *data, uint32_t qwc, int tte);
static uint32_t *sFrozen[2];
static size_t sFrozenSize[2];
static size_t sFrozenUsed[2];
static int sFrozenWrite = 0, sFrozenRead = 0;

/* BT3_GS_RACE=1 (with the render thread): finds data of a frame's list that the game changes while the list is
   being drawn. The list's blocks are hashed when the game hands the list over and again when the drawing is
   done; a block that differs is reported with its address. */
static struct { uint32_t tag, data, qwc, id; uint64_t hash; } sRace[2][8192];
static uint32_t sRaceCount[2];

static void race_walk(uint32_t tadr, int which) {
    uint32_t stack[2], sp = 0, n = 0;
    int guard;

    for (guard = 0; guard < 8192; guard++) {
        const uint32_t *tag = (const uint32_t *)Port_Ptr(tadr), *data;
        uint32_t qwc = tag[0] & 0xFFFF, id = (tag[0] >> 28) & 7, addr = tag[1], i;
        uint64_t h = 1469598103934665603ull;
        int end = 0;

        switch (id) {
        case 0: data = (const uint32_t *)Port_Ptr(addr); end = 1; break;
        case 1: data = tag + 4; tadr += 16 + qwc * 16; break;
        case 2: data = tag + 4; tadr = addr; break;
        case 3: case 4: data = (const uint32_t *)Port_Ptr(addr); tadr += 16; break;
        case 5: data = tag + 4; if (sp < 2) { stack[sp++] = tadr + 16 + qwc * 16; } tadr = addr; break;
        case 6: data = tag + 4; if (sp > 0) { tadr = stack[--sp]; } else { end = 1; } break;
        default: data = tag + 4; end = 1; break;
        }
        for (i = 0; i < 4; i++) {
            h = (h ^ tag[i]) * 1099511628211ull;
        }
        for (i = 0; i < qwc * 4; i++) {
            h = (h ^ data[i]) * 1099511628211ull;
        }
        sRace[which][n].tag = Port_Addr(tag);
        sRace[which][n].data = Port_Addr(data);
        sRace[which][n].qwc = qwc;
        sRace[which][n].id = id;
        sRace[which][n].hash = h;
        n++;
        if (end) {
            break;
        }
    }
    sRaceCount[which] = n;
}

static void race_compare(void) {
    uint32_t i, shown = 0;
    if (sRaceCount[0] != sRaceCount[1]) {
        fprintf(stderr, "race: frame %u: the list had %u blocks when handed over and %u after drawing\n", sFrame, sRaceCount[0], sRaceCount[1]);
    }
    for (i = 0; i < sRaceCount[0] && i < sRaceCount[1] && shown < 6; i++) {
        if (sRace[0][i].hash != sRace[1][i].hash || sRace[0][i].tag != sRace[1][i].tag) {
            fprintf(stderr, "race: frame %u: block %u of %u changed while drawn: tag at %08x id %u, %u quadwords of data at %08x\n", sFrame, i,
                    sRaceCount[0], sRace[0][i].tag, sRace[0][i].id, sRace[0][i].qwc, sRace[0][i].data);
            shown++;
        }
    }
}

static void *render_thread(void *arg) {
    extern void PortInput_Pump(void); /* gs_input.c */
    extern void GsAdpf_AddThread(void); /* gs_adpf.c: this thread in the system's performance hints too */
    (void)arg;
    GsAdpf_AddThread();
    gsOnRenderThread = 1;
    pthread_mutex_lock(&sLock);
    for (;;) {
        while (sJob == 0 && !sStopping) {
            /* waiting for the game's next list: the window's events every millisecond (the window is this thread's) */
            struct timespec until;
            clock_gettime(CLOCK_REALTIME, &until);
            until.tv_nsec += 1000000;
            if (until.tv_nsec >= 1000000000) {
                until.tv_nsec -= 1000000000;
                until.tv_sec++;
            }
            if (pthread_cond_timedwait(&sWake, &sLock, &until) != 0 && sJob == 0 && !sStopping && sGpu) {
                pthread_mutex_unlock(&sLock);
                PortInput_Pump();
                pthread_mutex_lock(&sLock);
            }
        }
        if (sStopping && sJob == 0) {
            pthread_mutex_unlock(&sLock);
            return NULL;
        }
        if (sJob == 1) {
            sInitResult = GsGpu_Init();
        } else if (sJob == 4) {
            reg_write(sJobReg, sJobRegData);
        } else if (sJob == 5) {
            uint32_t addr = sJobTadr, qwc = sJobGifQwc;
            int chain = sJobGifChain;
            pthread_mutex_unlock(&sLock);
            Port_GsGifChannel(addr, qwc, chain);
            pthread_mutex_lock(&sLock);
        } else {
            uint32_t tadr = sJobTadr;
            int tte = sJobTte;
            gsListResim = sJobResim;
            pthread_mutex_unlock(&sLock);
            {
                extern void GsGpu_InterpHurry(int on);
                GsGpu_InterpHurry(0);
            }
            run_frozen();
            pthread_mutex_lock(&sLock);
            sListDone = 1;
            pthread_cond_broadcast(&sDone);
            pthread_mutex_unlock(&sLock);
            {
                extern void GsGpu_InterpRun(void); /* gs_draw.c: Smooth motion's pictures after the first, each when due */
                if (sGpu) {
                    GsGpu_InterpRun();
                }
            }
            if (getenv("BT3_GS_RACE") != NULL) {
                race_walk(tadr, 1);
                race_compare();
            }
            pthread_mutex_lock(&sLock);
        }
        sJob = 0;
        pthread_cond_broadcast(&sDone);
    }
    return NULL;
}

/* Blocks until the render thread has nothing to do. */
static void render_wait(void) {
    pthread_mutex_lock(&sLock);
    while (sJob != 0) {
        pthread_cond_wait(&sDone, &sLock);
    }
    pthread_mutex_unlock(&sLock);
}

/* At the program's end (atexit), from the game's thread: the list being drawn is finished, then the thread leaves
   its loop and is waited for, so that nothing it uses (the window, the device) is taken down under it. From the
   render thread itself (Esc in the window, the settings window's Quit) there is nothing to wait for. */
static void render_stop(void) {
    if (!sThreaded || pthread_equal(pthread_self(), sThread)) {
        return;
    }
    render_wait();
    pthread_mutex_lock(&sLock);
    sStopping = 1;
    pthread_cond_broadcast(&sWake);
    pthread_mutex_unlock(&sLock);
    pthread_join(sThread, NULL);
}

/* For the pad read (plat_stub.c), when the game has time to spare: returns once the list handed over last has been
   drawn and its first picture shown. Without the thread that drawing comes before the pads are read, at the start of
   the next tick; with it the game read the pads at once and the drawing went on beside it, which made what was read
   older by the drawing's time when its picture came (2.4 ms measured at 2x). A game that is behind does not wait
   here: then the drawing beside the game's work is what the thread is for.
   At most PAD_WAIT_MS, though: a list the thread is far from done with held the game for 10 to 14 ms a frame (a 5 vs 5
   Tag fight, 2026-11-11), the game and the drawing then ran one after the other and the next tick came late (40% of
   the fight's frames over 33.4 ms; 31% without the wait). A list nearly done is still waited for, as before.
   BT3_PAD_WAIT_MS=<n>: n ms (0: not at all, -1: until the list is done, as before). */
#define PAD_WAIT_MS 3
void Gs_RenderListWait(void) {
    extern int Port_LateInput(void);
    const char *env = getenv("BT3_PAD_WAIT_MS");
    int limit;
    struct timespec until;
    if (!sThreaded || pthread_equal(pthread_self(), sThread)) {
        return;
    }
    if (env != NULL) {
        limit = atoi(env);
    } else {
#ifdef __ANDROID__
        limit = Port_LateInput() ? PAD_WAIT_MS : 0;
#else
        limit = PAD_WAIT_MS;
#endif
    }
    if (limit == 0) {
        return;
    }
    if (limit > 0) {
        clock_gettime(CLOCK_REALTIME, &until); /* (the condition's clock) */
        until.tv_nsec += (long)limit * 1000000L;
        while (until.tv_nsec >= 1000000000L) {
            until.tv_nsec -= 1000000000L;
            until.tv_sec++;
        }
    }
    pthread_mutex_lock(&sLock);
    while (sJob == 2 && !sListDone) {
        if (limit < 0) {
            pthread_cond_wait(&sDone, &sLock);
        } else if (pthread_cond_timedwait(&sDone, &sLock, &until) != 0) {
            break; /* (timed out: the game goes on, the drawing beside it) */
        }
    }
    pthread_mutex_unlock(&sLock);
}

int Gs_RenderThreaded(void) {
    return sThreaded;
}

int Gs_OnRenderThread(void) {
    return sThreaded && pthread_equal(pthread_self(), sThread);
}

/* For the game's thread before it touches what the render thread uses while it runs a list (GS memory and registers,
   the back end): returns once the thread has nothing to do. Without the thread, at once. */
void Gs_RenderIdle(void) {
    if (sThreaded && !pthread_equal(pthread_self(), sThread)) { /* (on the render thread itself: it is the one running) */
        render_wait();
    }
}

static int render_register(uint32_t addr, uint64_t data) {
    extern void GsGpu_InterpHurry(int on);
    if (!sThreaded || pthread_equal(pthread_self(), sThread)) {
        return 0;
    }
    GsGpu_InterpHurry(1); /* wake GsGpu_InterpRun immediately instead of stalling the game thread for 16ms */
    pthread_mutex_lock(&sLock);
    while (sJob != 0) {
        pthread_cond_wait(&sDone, &sLock);
    }
    sJobReg = addr;
    sJobRegData = data;
    sJob = 4;
    pthread_cond_signal(&sWake);
    while (sJob != 0) {
        pthread_cond_wait(&sDone, &sLock);
    }
    pthread_mutex_unlock(&sLock);
    return 1;
}

static int render_gif(uint32_t addr, uint32_t qwc, int chain) {
    extern void GsGpu_InterpHurry(int on);
    if (!sThreaded || pthread_equal(pthread_self(), sThread)) {
        return 0;
    }
    GsGpu_InterpHurry(1); /* wake GsGpu_InterpRun immediately instead of stalling the game thread */
    pthread_mutex_lock(&sLock);
    while (sJob != 0) {
        pthread_cond_wait(&sDone, &sLock);
    }
    sJobTadr = addr;
    sJobGifQwc = qwc;
    sJobGifChain = chain;
    sJob = 5;
    pthread_cond_signal(&sWake);
    while (sJob != 0) {
        pthread_cond_wait(&sDone, &sLock);
    }
    pthread_mutex_unlock(&sLock);
    return 1;
}

static void render_post(int job, uint32_t tadr, int tte) {
    pthread_mutex_lock(&sLock);
    sJob = job;
    sListDone = 0;
    sJobTadr = tadr;
    sJobTte = tte;
    sJobResim = gPortResim;
    pthread_cond_signal(&sWake);
    pthread_mutex_unlock(&sLock);
}

static uint64_t now_ns(void) {
    struct timespec ts;
    clock_gettime(CLOCK_MONOTONIC, &ts);
    return (uint64_t)ts.tv_sec * 1000000000ull + (uint64_t)ts.tv_nsec;
}

/* getenv for the renderer's files (gs_internal.h): remembered per name. The names are string literals, so the
   same call site always passes the same pointer and the search is a few pointer comparisons. */
#undef getenv
const char *Port_GetEnv(const char *name) {
    static struct { const char *name, *value; } known[256];
    static volatile int count;
    static pthread_mutex_t lock = PTHREAD_MUTEX_INITIALIZER;
    const char *value;
    int i, n = count;

    for (i = 0; i < n; i++) {
        if (known[i].name == name) {
            return known[i].value;
        }
    }
    value = getenv(name);
    pthread_mutex_lock(&lock);
    if (count < 256) {
        known[count].name = name;
        known[count].value = value;
        count++; /* published last: a reader never sees a half-written entry */
    }
    pthread_mutex_unlock(&lock);
    return value;
}
/* Each place a variable is asked for remembers its answer (the names are literals; the environment does not
   change while the game runs). Asked in the middle of drawing, the search in Port_GetEnv was 3% of a frame. */
#define getenv(name) (__extension__({ static const char *v_; static int k_; if (!k_) { v_ = Port_GetEnv(name); k_ = 1; } v_; }))

/* Which renderer: BT3_GS = "gpu" (the window), "1" (the software reference), "none" (nothing is drawn: tests).
   Without the variable a release program opens its window, so that it can be started by a double click; a
   developer's build draws nothing, as the checks expect. */
static const char *gs_mode(void) {
    extern volatile uint32_t gPortDataStripped; /* plat_mem.c: 1 in a release program */
    const char *m = getenv("BT3_GS");

    if (m == NULL) {
        return gPortDataStripped == 1 ? "gpu" : NULL;
    }
    return strcmp(m, "none") == 0 || strcmp(m, "off") == 0 || strcmp(m, "0") == 0 ? NULL : m;
}

static int render_thread_wanted(void) {
    extern int Port_Setting(const char *name, int def);
    extern int SDL_GetNumLogicalCPUCores(void);
    const char *e = getenv("BT3_GS_THREAD");
    /* (Android's Tag Team app: on unless the player switched it off. Its fights draw two to ten fighters, and the
       frame's drawing, 8 to 17 ms a picture on a mid-range phone, otherwise waits for the game's tick and the tick for it.) */
    int dflt = 0;
#ifdef __ANDROID__
    dflt = SDL_GetNumLogicalCPUCores() >= 4;
#endif
    int want = e != NULL ? atoi(e) != 0 : Port_Setting("render_thread", dflt) != 0 || Port_Setting("dr_lite", 0) != 0;
#ifdef __APPLE__
    want = 0;
#endif
    if (want && e == NULL && (Port_Setting("gpu_api", 0) == 1 || SDL_GetNumLogicalCPUCores() <= 2)) {
        want = 0;
    }
    return want;
}

static int gs_on(void) {
    static int on = -1;

    if (on < 0) {
        on = gs_mode() != NULL;
        tables_init();
        gs.prmodecont = 1; /* the GS starts with the attributes in PRIM */
        sDrawFrom = getenv("BT3_GS_FROM") != NULL ? atoi(getenv("BT3_GS_FROM")) : 0;
        sDumpFrame = getenv("BT3_GS_DUMP") != NULL ? atoi(getenv("BT3_GS_DUMP")) : -1;
        if (getenv("BT3_GS_PROBE") != NULL) {
            sscanf(getenv("BT3_GS_PROBE"), "%d,%d", &sProbeX, &sProbeY);
        }
        if (on && strcmp(gs_mode(), "gpu") == 0) {
            /* The render thread (setting "render_thread", F1 > Video, or Lite mode, "dr_lite"; BT3_GS_THREAD=0/1 over
               them): the back end, the
               window and the list run on a thread of their own while the game computes the next tick. Not with
               OpenGL (its context is one thread's, and the game's thread asks the back end for a few things), not
               on macOS (a window there is the main thread's), not with two logical processors or fewer. */
            sThreaded = render_thread_wanted();
            if (sThreaded) {
                pthread_create(&sThread, NULL, render_thread, NULL);
                render_post(1, 0, 0);
                render_wait();
                sGpu = sInitResult;
                atexit(render_stop);
                if (sGpu && GsGpu_BackendIsGl()) {
                    fprintf(stderr, "bt3: render thread: the Vulkan renderer did not start; OpenGL on the thread (the game's own reads of the picture are left out)\n");
                }
            } else {
                sGpu = GsGpu_Init();
            }
        }
    }
    return on;
}

/* A transfer on the GIF channel itself (the game uses it for texture uploads outside the frame's list):
   `qwc` quadwords of GIF data at `addr`, or with chain = 1 a source chain of them starting at `addr`. */
void Port_GsGifChannel(uint32_t addr, uint32_t qwc, int chain) {
    int guard;

    if (!gs_on()) {
        return;
    }
    if (render_gif(addr, qwc, chain)) {
        return;
    }
    if (!chain) {
        Gs_Gif((const uint8_t *)Port_Ptr(addr), qwc);
        return;
    }
    for (guard = 0; guard < 100000; guard++) {
        const uint32_t *tag = (const uint32_t *)Port_Ptr(addr);
        uint32_t n = tag[0] & 0xFFFF, id = (tag[0] >> 28) & 7, ref = tag[1];

        if (id == 0 || id == 3 || id == 4) {
            Gs_Gif((const uint8_t *)Port_Ptr(ref), n);
            addr += 16;
        } else {
            Gs_Gif((const uint8_t *)(tag + 4), n);
            addr = id == 2 ? ref : addr + 16 + n * 16;
        }
        if (id == 0 || id == 7) {
            break;
        }
    }
}

/* Carries out a source-chain transfer on VIF1 that starts at `tadr` (PS2 address = host address). */
void Port_GsVif1Chain(uint32_t tadr, int tte) {
    static uint64_t next, start, sum, worst, sumGame, sumList, sumTex, sumPipe, sumEnd, perMin = ~0ull, perMax;
    static unsigned n, over;
    uint64_t t, tChain;

    if (!gs_on()) {
        return;
    }
    if (!sGpu) {
        run_chain(tadr, tte);
        return;
    }
    tChain = now_ns();
    if (sThreaded) {
        extern void GsGpu_InterpHurry(int on); /* gs_draw.c: the next list is here: the tick's real picture at once */
        if (getenv("BT3_GS_RACE") != NULL) {
            race_walk(tadr, 0);
        }
        /* Freeze the next display list into the free ping-pong buffer BEFORE waiting on the render thread,
           overlapping CPU DMA-copy work with the render thread finishing the in-flight frame. */
        sFrozenUsed[sFrozenWrite] = 0;
        walk_chain(tadr, tte, freeze_block);
        GsGpu_InterpHurry(1);
        render_wait(); /* synchronize cleanly before handing over the new buffer and touching shared GS state */
    } else {
        run_chain(tadr, tte);
    }
    /* The frame's work ends here. Time it (BT3_GS_VERBOSE), then keep 30 frames per second. */
    t = now_ns();
    if (start != 0) {
        extern unsigned long long gPortSleptNs;
        uint64_t waited = (uint64_t)gPortSleptNs;
        uint64_t work = t - start > waited ? t - start - waited : 0; /* without the waiting for the vertical blank */
        gPortSleptNs = 0;
        {   /* the system's performance hints (gs_adpf.c): this frame's work against the time the frame may take.
               The work leaves out the time spent waiting for the other players' inputs online (gs/net.c,
               tag_net.c: gPortNetWaitNs, read again below for the slow-frame report): told as work, it made the
               system raise the clocks for a thread that was only waiting. The time a frame may take is its blanks
               (two in a fight, one in the menus) at the game's speed (Port_BlankNs: the room's pace online, the
               Cheats tab's game speed): a fixed 33.4 ms asked too little in the menus and above 100%. */
            extern void GsAdpf_Frame(uint64_t workNs, uint64_t targetNs);
            extern uint64_t gPortNetWaitNs;
            extern unsigned gPortVBlanks;
            extern unsigned long long Port_BlankNs(void);
            static unsigned lastBlanks;
            unsigned blanks = gPortVBlanks - lastBlanks;
            /* (BT3_ADPF_NETWAIT=1: the waits counted as work, as before, to compare an online match both ways) */
            static int netAsWork = -1;
            if (netAsWork < 0) {
                netAsWork = getenv("BT3_ADPF_NETWAIT") != NULL && atoi(getenv("BT3_ADPF_NETWAIT")) != 0;
            }
            uint64_t netNow = netAsWork ? 0 : gPortNetWaitNs < work ? gPortNetWaitNs : work;
            lastBlanks = gPortVBlanks;
            if (blanks < 1 || blanks > 4) {
                blanks = 2; /* (the first frame, a load, a rollback's re-run blanks: as before) */
            }
            /* Against less than the frame's whole time. Against all of it the governor lowered the clocks until the
               work filled it: the in-between pictures of smooth motion, due at the blank in the middle, came too late
               and were left out (Poco X6 Pro, Dimensity 8300: 27 to 38 pictures a second of 60, big cores near 1.1
               GHz), and at 30 a second a little more work made the game itself slow down (91%). Two thirds with smooth
               motion, four fifths without: 59 to 60 pictures a second and 100% there; tighter only made it hotter. */
            {
                extern int gsInterp; /* gs_draw.c: smooth motion: only the Vulkan back end draws it (GL reads the setting) */
                extern int GsGpu_ZeroFgActive(void);
                uint64_t whole = (uint64_t)blanks * (uint64_t)Port_BlankNs();
                GsAdpf_Frame(work - netNow, GsGpu_Enabled() && !GsGpu_BackendIsGl() && (gsInterp > 0 || GsGpu_ZeroFgActive()) ? whole * 2 / 3 : whole * 4 / 5);
            }
        }
        {   /* a frame over budget: where the time went and what was created in it (in an online match a frame of
               100 ms or more always, without BT3_GS_VERBOSE: the other player's copy waits for this one meanwhile;
               the time this copy itself waited for the other player is said apart, gs/net.c) */
            extern unsigned gGpuNewTex, gGpuNewTexPixels, gGpuNewPipes;
            extern uint64_t gGpuTexNs, gGpuPipeNs, gGpuEndNs, gPortNetWaitNs;
            extern int Port_NetActive(void);
            uint64_t netWait = gPortNetWaitNs;
            gPortNetWaitNs = 0;
            if (work > 33366700ull && (getenv("BT3_GS_VERBOSE") != NULL || (Port_NetActive() && work - (netWait < work ? netWait : work) >= 100000000ull))) {
                fprintf(stderr, "slow: frame %u: %.1f ms = game %.1f ms (of it waiting for the other player %.1f ms) + display list %.1f ms; "
                                "%u new textures (%u pixels), %u new pipelines\n",
                        sFrame, (double)work / 1e6, (double)(tChain - start) / 1e6, (double)netWait / 1e6, (double)(t - tChain) / 1e6, gGpuNewTex,
                        gGpuNewTexPixels, gGpuNewPipes);
                fprintf(stderr, "slow:   of the display list time: texture decoding %.1f ms, pipeline creation %.1f ms, submitting the frame %.1f ms\n",
                        (double)gGpuTexNs / 1e6, (double)gGpuPipeNs / 1e6, (double)gGpuEndNs / 1e6);
            }
            /* per second: where the work goes (the game's own code, walking the list, and of that the GPU side) */
            sumGame += tChain - start > waited ? tChain - start - waited : 0;
            sumList += t - tChain;
            sumTex += gGpuTexNs;
            sumPipe += gGpuPipeNs;
            sumEnd += gGpuEndNs;
            gGpuNewTex = gGpuNewTexPixels = gGpuNewPipes = 0;
            gGpuTexNs = gGpuPipeNs = gGpuEndNs = 0;
        }
        if (getenv("BT3_BURN_MS") != NULL) { /* testing: a slower machine, by burning time in every frame */
            uint64_t until = now_ns() + (uint64_t)atoi(getenv("BT3_BURN_MS")) * 1000000ull;
            while (now_ns() < until) {
            }
        }
        sum += work;
        if (work > worst) { worst = work; }
        if (work > 33366700ull) { over++; }
        if (++n == 60) {
            if (getenv("BT3_GS_VERBOSE") != NULL) {
                fprintf(stderr, "time: frame %u: work per frame: average %.1f ms, worst %.1f ms, %u of 60 over the 33.4 ms budget\n",
                        sFrame, (double)sum / 60e6, (double)worst / 1e6, over);
                fprintf(stderr, "time:   of the average: game code %.1f ms, display list %.1f ms (of which: texture decoding %.1f, "
                                "pipeline creation %.1f, ending and submitting the frame %.1f)\n",
                        (double)sumGame / 60e6, (double)sumList / 60e6, (double)sumTex / 60e6, (double)sumPipe / 60e6, (double)sumEnd / 60e6);
            }
            if (getenv("BT3_GS_VERBOSE") != NULL) {
                fprintf(stderr, "time:   frames lasted %.1f to %.1f ms (33.4 in a fight, 16.7 in the menus)\n", (double)perMin / 1e6, (double)perMax / 1e6);
            }
            n = 0; sum = 0; worst = 0; over = 0;
            sumGame = sumList = sumTex = sumPipe = sumEnd = 0;
            perMin = ~0ull;
            perMax = 0;
        }
    }
    /* pacing is done at the vertical blank (Port_VBlank in plat_stub.c): 60 per second, the game waits for one
       per menu frame and two per battle frame */
    (void)next;
    t = now_ns();
    if (start != 0) { /* the frame from start to start, waiting included */
        if (t - start < perMin) { perMin = t - start; }
        if (t - start > perMax) { perMax = t - start; }
    }
    start = t;
    if (sThreaded) {
        sFrozenRead = sFrozenWrite;
        sFrozenWrite ^= 1;
        render_post(2, tadr, tte);
    }
}

/* One block of a frame's list into VIF1: its tag's last two words (with TTE) and its data. */
static void chain_block(const uint32_t *tag, const uint32_t *data, uint32_t qwc, int tte) {
    sStat[0]++;
    if (tte) {
        vif(tag + 2, 2);
    }
    vif(data, qwc * 4);
}

static void chain_end(void);

/* Ping-pong double buffer for the render thread (sFrozen[2]). */
static void freeze_block(const uint32_t *tag, const uint32_t *data, uint32_t qwc, int tte) {
    int slot = sFrozenWrite;
    size_t need = 6 + (size_t)qwc * 4;
    uint32_t *o;

    if (sFrozenUsed[slot] + need > sFrozenSize[slot]) {
        size_t size = sFrozenSize[slot] ? sFrozenSize[slot] * 2 : (size_t)1 << 20;
        while (size < sFrozenUsed[slot] + need) {
            size *= 2;
        }
        sFrozen[slot] = realloc(sFrozen[slot], size * sizeof(uint32_t));
        sFrozenSize[slot] = size;
    }
    o = sFrozen[slot] + sFrozenUsed[slot];
    o[0] = qwc;
    o[1] = (uint32_t)tte;
    memcpy(o + 2, tag, 16);
    memcpy(o + 6, data, (size_t)qwc * 16);
    sFrozenUsed[slot] += need;
}

static void run_frozen(void) {
    int slot = sFrozenRead;
    size_t at = 0, used = sFrozenUsed[slot];
    const uint32_t *buf = sFrozen[slot];
    extern void GsGpu_ListStart(void); /* gs_draw.c: BT3_DRAW_LOG times a picture from here */

    GsGpu_ListStart();
    while (at < used) {
        const uint32_t *b = buf + at;
        chain_block(b + 2, b + 6, b[0], (int)b[1]);
        at += 6 + (size_t)b[0] * 4;
    }
    Gs_ResetVifGifState();
    chain_end();
}

/* Walks one frame's list, the DMA chain at `tadr` on VIF1, handing each block to `block`. */
static void walk_chain(uint32_t tadr, int tte, void (*block)(const uint32_t *tag, const uint32_t *data, uint32_t qwc, int tte)) {
    extern int Port_WorldOwns(unsigned addr); /* gs/state.c: character-select 3D viewer arena (not in rollback saves) */
    static int warnedBadDma;
    uint32_t stack[2], sp = 0;
    int guard;

    for (guard = 0; guard < 100000; guard++) {
        const uint32_t *tag;
        uint32_t qwc, id, addr; /* a game address: all 32 bits */
        const uint32_t *data;
        int end = 0;

        /* On a rollback re-run (gPortResim), Dma_Flush sends the restored frame's list, whose viewer tags can point
           into WORLD_ARENA buffers already reused or being overwritten by the async file reader for another fighter.
           The viewer's 3D world never holds game textures or state, so skip any link into it during resimulation. */
        if (gPortResim && Port_WorldOwns(tadr)) {
            if (block == chain_block) { Gs_ResetVifGifState(); }
            break;
        }
        if (tadr < 0x10000u || (tadr & 0xFu) != 0) {
            if (!warnedBadDma) {
                fprintf(stderr, "bt3: gs: invalid VIF1 DMA tag address 0x%08x; stopping chain\n", tadr);
                warnedBadDma = 1;
            }
            if (block == chain_block) { Gs_ResetVifGifState(); }
            break;
        }
        tag = (const uint32_t *)Port_Ptr(tadr);
        qwc = tag[0] & 0xFFFF;
        id = (tag[0] >> 28) & 7;
        addr = tag[1];

        if ((id == 0 || id == 3 || id == 4) && qwc > 0 && (addr < 0x10000u || (addr & 0xFu) != 0)) {
            if (!warnedBadDma) {
                fprintf(stderr, "bt3: gs: invalid VIF1 DMA ref address 0x%08x (tag 0x%08x); stopping chain\n", addr, tadr);
                warnedBadDma = 1;
            }
            if (block == chain_block) { Gs_ResetVifGifState(); }
            break;
        }
        switch (id) {
        case 0: /* REFE */
            if (gPortResim && Port_WorldOwns(addr)) {
                if (block == chain_block) { Gs_ResetVifGifState(); }
                return;
            }
            data = (const uint32_t *)Port_Ptr(addr);
            end = 1;
            break;
        case 1: data = tag + 4; tadr += 16 + qwc * 16; break;                             /* CNT */
        case 2: /* NEXT */
            if (gPortResim && Port_WorldOwns(addr)) {
                /* Dma_AddNext always chains back to tag + 4 (tadr + 16 + qwc * 16): skip the viewer sub-chain. */
                tadr += 16 + qwc * 16;
                continue;
            }
            data = tag + 4;
            tadr = addr;
            break;
        case 3: case 4: /* REF, REFS */
            if (gPortResim && Port_WorldOwns(addr)) {
                tadr += 16;
                continue;
            }
            data = (const uint32_t *)Port_Ptr(addr);
            tadr += 16;
            break;
        case 5: /* CALL */
            if (gPortResim && Port_WorldOwns(addr)) {
                tadr += 16 + qwc * 16;
                continue;
            }
            data = tag + 4;
            if (sp < 2) { stack[sp++] = tadr + 16 + qwc * 16; }
            tadr = addr;
            break;
        case 6: data = tag + 4; if (sp > 0) { tadr = stack[--sp]; } else { end = 1; } break;          /* RET */
        default: data = tag + 4; end = 1; break;                                          /* END */
        }
        if (sDumpFrame == (int)sFrame) {
            fprintf(stderr, "  dma tag at %08x: id %u qwc %u addr %08x | %08x %08x (depth %u)\n", (unsigned)Port_Addr(tag), id, qwc, addr, tag[2], tag[3], sp);
        }
        block(tag, data, qwc, tte);
        if (end) {
            break;
        }
    }
}

/* Executes one frame's list: the DMA chain at `tadr` on VIF1, then the end-of-frame work of the back end. */
static void run_chain(uint32_t tadr, int tte) {
    extern void GsGpu_ListStart(void);

    GsGpu_ListStart();
    walk_chain(tadr, tte, chain_block);
    chain_end();
}

static void chain_end(void) {
    if (getenv("BT3_GS_VERBOSE") != NULL && (sFrame < 4 || sFrame % 60 == 0)) {
        fprintf(stderr, "gs: frame %u: %u DMA tags, %u VIF codes, %u DIRECT qwords, %u GIF tags, %u register writes, %u vertices, "
                        "%u image qwords, %d targets\n", sFrame, sStat[0], sStat[1], sStat[2], sStat[3], sStat[4], sStat[5],
                sStat[6], sTargetCount);
    }
    if (sDumpFrame == (int)sFrame) {
        static const int pt[5][2] = {{360, 330}, {362, 331}, {100, 100}, {400, 250}, {364, 300}};
        int k;
        for (k = 0; k < 5; k++) {
            fprintf(stderr, "  end of frame at (%d,%d): frame %08x, depth memory %08x\n", pt[k][0], pt[k][1],
                    vram_rw(0, 8, 0, (uint32_t)pt[k][0], (uint32_t)pt[k][1], 0, 0), vram_rw(0x1C00, 8, 0x30, (uint32_t)pt[k][0], (uint32_t)pt[k][1], 0, 0));
        }
    }
    if (sDumpFrame == (int)sFrame) {
        fprintf(stderr, "  pixels: %u outside scissor, %u failed alpha test, %u failed depth test, %u written\n", sPix[0], sPix[1], sPix[2], sPix[3]);
    }
    memset(sPix, 0, sizeof(sPix));
    memset(sStat, 0, sizeof(sStat));
    GsVu1_FrameEnd();
    if (sGpu) {
        GsGpu_FrameEnd();
    }
    screenshot();
    if (sMissingTex != 0 && getenv("BT3_GS_VERBOSE") != NULL) {
        fprintf(stderr, "gs: frame %u: %u texel reads from textures that were never uploaded\n", sFrame, sMissingTex);
    }
    sMissingTex = 0;
}

/* The game reads a piece of a frame buffer back (sceGsExecStoreImage; the cross-fade of the fight's scenes takes the
   frame being shown, 512 x 224 at a time). `bp` in units of 64 pixels: 0xE00 a frame buffer (32 a page), 8 a row of
   512. Delivered as 3 bytes a pixel, top row first.
     - software renderer: from its GS memory;
     - GPU back end: the frame buffer's picture is read from the card once and kept for the calls that follow in the
       same frame (two halves), reduced to the GS's 512 x 448;
     - nothing drawn (tests) or the back end on a thread of its own: black, and the game is not told otherwise. */
void Gs_StoreImage(unsigned bp, unsigned w, unsigned h, unsigned char *rgb) {
    extern int GsGpu_ReadFrame(uint32_t fbp, uint8_t *rgba); /* gs_draw.c */
    static uint8_t kept[512 * 448 * 4];
    static unsigned keptFrame = ~0u, keptFbp = ~0u;
    unsigned fbp = bp / 0xE00 * 0x70, y0 = bp % 0xE00 / 8, x, y;

    if (w > 512) { w = 512; }
    memset(rgb, 0, (size_t)w * h * 3);
    if (getenv("BT3_GS_VERBOSE") != NULL || getenv("BT3_STORE_LOG") != NULL) {
        fprintf(stderr, "gs: frame %u: the game reads %ux%u back from buffer %#x, row %u\n", sFrame, w, h, fbp, y0);
    }
    if (sGpu) {
        if (Gs_RenderThreaded() && GsGpu_BackendIsGl()) {
            return; /* (OpenGL on the render thread: its context is that thread's; the game gets black, as before) */
        }
        Gs_RenderIdle(); /* (the back end is the render thread's while it runs a list) */
        {
            /* First choice: the frame stays on the card as it was drawn and the cross-fade draws from that (the
               game is handed black, which it uploads and never shows). BT3_XFADE_READ=1: the game's own way. */
            extern int GsGpu_Snapshot(uint32_t fbp);
            static unsigned snapFrame = ~0u, snapFbp = ~0u;
            if (getenv("BT3_XFADE_READ") == NULL) {
                if (snapFrame == sFrame && snapFbp == fbp) {
                    return;
                }
                if (GsGpu_Snapshot(fbp)) {
                    snapFrame = sFrame;
                    snapFbp = fbp;
                    return;
                }
            }
        }
        if (keptFrame != sFrame || keptFbp != fbp) {
            if (!GsGpu_ReadFrame(fbp, kept)) {
                return;
            }
            keptFrame = sFrame;
            keptFbp = fbp;
        }
        for (y = 0; y < h && y0 + y < 448; y++) {
            for (x = 0; x < w; x++) {
                memcpy(rgb + (y * w + x) * 3, kept + ((y0 + y) * 512 + x) * 4, 3);
            }
        }
    } else if (gs_mode() != NULL) {
        for (y = 0; y < h && y0 + y < 448; y++) {
            for (x = 0; x < w; x++) {
                uint32_t c = vram_rw(fbp << 5, 8, 0, x, y0 + y, 0, 0);
                memcpy(rgb + (y * w + x) * 3, &c, 3);
            }
        }
    }
}

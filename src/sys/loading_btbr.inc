/*
 * DBSBT: Versão Brasileira (Beta 5 — MaxBound Studios)
 * Native C port of all three custom SLBR_220.78 loading minigames:
 *   - LOAD_TYPE_0 (0x000E6000..0x000E7400): Flying character eating/collecting 24 floating items
 *   - LOAD_TYPE_1 (0x000E2800..0x000E4360): Flying dodge minigame against boss firing 6 bullet patterns
 *   - LOAD_TYPE_2 (0x000E8000..0x000E8938): Krillin carrying milk crates (alternating L1 / R1)
 *
 * Linked exclusively into libbtbr.so (-DDRAGONRAGE_BTBR=1).
 */
#include "sys/dma.h"
#include "sys/gfx.h"
#include "sys/pad.h"

#define BTBR_SPRITE_TBP 0x3000
#define BTBR_SPRITE_CBP_LIST 0x3040
#define BTBR_GS_PRIM 0x00
#define BTBR_GS_RGBAQ 0x01
#define BTBR_GS_UV 0x03
#define BTBR_GS_XYZ2 0x05
#define BTBR_GS_TEX0_1 0x06
#define BTBR_GS_TEX1_1 0x14
#define BTBR_GS_ALPHA_1 0x42
#define BTBR_GS_TEST_1 0x47

typedef struct BtbrSpriteTex {
    u8 unk0[0x10];
    s32 cbpOfs;
    u8 unk14[0x1C];
    u64 tex0;
    u8 unk38[8];
} BtbrSpriteTex;

typedef struct BtbrSpriteRes {
    u32 count;
    u8 unk4[0x0C];
    BtbrSpriteTex *tex;
} BtbrSpriteRes;

extern void TexFile_UploadOne(void *res, s32 index, s32 tbp, s32 cbp);

static const s16 kBtbrSin[257] = {
    0, 402, 804, 1205, 1606, 2006, 2404, 2801, 3196, 3590, 3981, 4370, 4756, 5139, 5520, 5897,
    6270, 6639, 7005, 7366, 7723, 8076, 8423, 8765, 9102, 9434, 9760, 10080, 10394, 10702, 11003, 11297,
    11585, 11866, 12140, 12406, 12665, 12916, 13160, 13395, 13623, 13842, 14053, 14256, 14449, 14635, 14811, 14978,
    15137, 15286, 15426, 15557, 15679, 15791, 15893, 15986, 16069, 16143, 16207, 16261, 16305, 16340, 16364, 16379,
    16384, 16379, 16364, 16340, 16305, 16261, 16207, 16143, 16069, 15986, 15893, 15791, 15679, 15557, 15426, 15286,
    15137, 14978, 14811, 14635, 14449, 14256, 14053, 13842, 13623, 13395, 13160, 12916, 12665, 12406, 12140, 11866,
    11585, 11297, 11003, 10702, 10394, 10080, 9760, 9434, 9102, 8765, 8423, 8076, 7723, 7366, 7005, 6639,
    6270, 5897, 5520, 5139, 4756, 4370, 3981, 3590, 3196, 2801, 2404, 2006, 1606, 1205, 804, 402,
    0, -402, -804, -1205, -1606, -2006, -2404, -2801, -3196, -3590, -3981, -4370, -4756, -5139, -5520, -5897,
    -6270, -6639, -7005, -7366, -7723, -8076, -8423, -8765, -9102, -9434, -9760, -10080, -10394, -10702, -11003, -11297,
    -11585, -11866, -12140, -12406, -12665, -12916, -13160, -13395, -13623, -13842, -14053, -14256, -14449, -14635, -14811, -14978,
    -15137, -15286, -15426, -15557, -15679, -15791, -15893, -15986, -16069, -16143, -16207, -16261, -16305, -16340, -16364, -16379,
    -16384, -16379, -16364, -16340, -16305, -16261, -16207, -16143, -16069, -15986, -15893, -15791, -15679, -15557, -15426, -15286,
    -15137, -14978, -14811, -14635, -14449, -14256, -14053, -13842, -13623, -13395, -13160, -12916, -12665, -12406, -12140, -11866,
    -11585, -11297, -11003, -10702, -10394, -10080, -9760, -9434, -9102, -8765, -8423, -8076, -7723, -7366, -7005, -6639,
    -6270, -5897, -5520, -5139, -4756, -4370, -3981, -3590, -3196, -2801, -2404, -2006, -1606, -1205, -804, -402,
    0,
};

static const s16 kBtbrAtan[65] = {
    0, 163, 326, 489, 651, 813, 975, 1136, 1297, 1457, 1617, 1775, 1933, 2090, 2246, 2401,
    2555, 2708, 2860, 3010, 3159, 3307, 3453, 3599, 3742, 3884, 4025, 4164, 4302, 4438, 4572, 4705,
    4836, 4966, 5094, 5220, 5344, 5467, 5589, 5708, 5826, 5943, 6058, 6171, 6282, 6392, 6500, 6607,
    6712, 6815, 6917, 7018, 7117, 7214, 7310, 7405, 7498, 7589, 7679, 7768, 7856, 7942, 8026, 8110,
    8192,
};

static s32 BtbrLoad_Sin(s32 angle) {
    u32 a = (u32)angle & 0xFFFFu;
    u32 idx = a >> 8;
    s32 v0 = kBtbrSin[idx];
    s32 v1 = kBtbrSin[idx + 1];
    return v0 + (((v1 - v0) * (s32)(a & 0xFFu)) >> 8);
}

static s32 BtbrLoad_Cos(s32 angle) {
    return BtbrLoad_Sin(angle + 0x4000);
}

static s32 BtbrLoad_Atan2(s32 dx, s32 dy) {
    s32 ax = dx < 0 ? -dx : dx;
    s32 ay = dy < 0 ? -dy : dy;
    u32 ratio;
    s32 swapped = 0;
    s32 idx, frac, ang;

    if (ax == 0 && ay == 0) {
        return 0;
    }
    if (ax < ay) {
        ratio = ((u32)ax << 12) / (u32)ay;
        swapped = 1;
    } else {
        ratio = ((u32)ay << 12) / (u32)ax;
    }
    idx = (s32)(ratio >> 6);
    if (idx > 63) {
        idx = 63;
    }
    frac = (s32)(ratio & 0x3Fu);
    ang = kBtbrAtan[idx] + (((kBtbrAtan[idx + 1] - kBtbrAtan[idx]) * frac) >> 6);
    if (swapped) {
        ang = 0x4000 - ang;
    }
    if (dx < 0) {
        if (dy < 0) {
            ang = 0x8000 + ang;
        } else {
            ang = 0x8000 - ang;
        }
    } else if (dy < 0) {
        ang = -ang;
    }
    return ang & 0xFFFF;
}

static void BtbrLoad_ReadMove(s32 *outX, s32 *outY) {
    u32 held = gNativePad[0].held | gNativePad[1].held;
    s32 ix = (s32)((held >> 5) & 1u) - (s32)((held >> 7) & 1u);
    s32 iy = (s32)((held >> 6) & 1u) - (s32)((held >> 4) & 1u);
    if (ix != 0 || iy != 0) {
        s32 scale = (ix != 0 && iy != 0) ? 0xB5 : 0x100;
        *outX = ix * scale;
        *outY = iy * scale;
        return;
    }
    {
        s32 p;
        for (p = 0; p < 2; p++) {
            s32 sx = (s32)(gNativePad[p].left[0] * 256.0f);
            s32 sy = (s32)(gNativePad[p].left[1] * 256.0f);
            if (sx > 256) sx = 256;
            if (sx < -256) sx = -256;
            if (sy > 256) sy = 256;
            if (sy < -256) sy = -256;
            if (sx != 0 || sy != 0) {
                *outX = sx;
                *outY = sy;
                return;
            }
        }
    }
    *outX = 0;
    *outY = 0;
}

typedef struct BtbrRotDraw {
    u64 *head;
    u64 *p;
} BtbrRotDraw;

static void BtbrLoad_GifBegin(BtbrRotDraw *d, BtbrSpriteRes *res, s32 texIdx) {
    BtbrSpriteTex *t = &res->tex[texIdx];
    s32 cbp = t->cbpOfs + BTBR_SPRITE_CBP_LIST;

    TexFile_UploadOne(res, texIdx, BTBR_SPRITE_TBP, cbp);
    Dma_AddTexFlush();
    d->head = Dma_BeginDirect();
    d->p = d->head + 2;
    d->p[0] = t->tex0 | ((u64)cbp << 37) | ((u64)4 << 32) | (u64)BTBR_SPRITE_TBP;
    d->p[1] = BTBR_GS_TEX0_1;
    d->p += 2;
    d->p[0] = 0x60;
    d->p[1] = BTBR_GS_TEX1_1;
    d->p += 2;
    d->p[0] = 0x44;
    d->p[1] = BTBR_GS_ALPHA_1;
    d->p += 2;
    d->p[0] = 0x30000;
    d->p[1] = BTBR_GS_TEST_1;
    d->p += 2;
}

static void BtbrLoad_GifEmitQuad(BtbrRotDraw *d, s32 cx, s32 cy, s32 hw, s32 hh,
                                 s32 cosA, s32 sinA, s32 u0, s32 v0, s32 u1, s32 v1, u32 rgba) {
    s32 i;
    d->p[0] = 0x154; /* TRIANGLE_STRIP | TME | ABE | FST */
    d->p[1] = BTBR_GS_PRIM;
    d->p += 2;
    d->p[0] = ((u64)0x3F800000u << 32) | (u64)rgba;
    d->p[1] = BTBR_GS_RGBAQ;
    d->p += 2;
    for (i = 0; i < 4; i++) {
        s32 lx = (i & 1) ? hw : -hw;
        s32 ly = (i & 2) ? hh : -hh;
        s32 rx = (lx * cosA - ly * sinA) >> 14;
        s32 ry = (lx * sinA + ly * cosA) >> 14;
        s32 gx = (((cx + rx) * 0xDB7) >> 16) + 0x7000;
        s32 gy = ((cy + ry) >> 4) + 0x7200;
        s32 uu = (i & 1) ? u1 : u0;
        s32 vv = (i & 2) ? v1 : v0;
        d->p[0] = ((u64)(uu & 0xFFFF)) | ((u64)(vv & 0xFFFF) << 16);
        d->p[1] = BTBR_GS_UV;
        d->p += 2;
        d->p[0] = ((u64)(gx & 0xFFFF)) | ((u64)(gy & 0xFFFF) << 16);
        d->p[1] = BTBR_GS_XYZ2;
        d->p += 2;
    }
}

static void BtbrLoad_GifEnd(BtbrRotDraw *d) {
    s32 nloop = (s32)((d->p - d->head) / 2) - 1;
    d->head[0] = (u64)((u32)(nloop | 0x8000)) | ((u64)0x10000000u << 32);
    d->head[1] = 0x0E;
    Dma_EndDirect(d->p);
}

static int BtbrLoad_ResMatches(s32 type) {
    BtbrSpriteRes *res = (BtbrSpriteRes *)gLoadScreen.res;
    u32 count;
    u32 psm0, psm1;
    if (res == NULL || res->tex == NULL) {
        return 0;
    }
    count = res->count;
    psm0 = (u32)((res->tex[0].tex0 >> 20) & 0x3Fu);
    if (type == LOAD_TYPE_0) {
        return count == 1 && psm0 == 0x13u;
    }
    if (type == LOAD_TYPE_1) {
        if (count != 2 || psm0 != 0x13u) {
            return 0;
        }
        psm1 = (u32)((res->tex[1].tex0 >> 20) & 0x3Fu);
        return psm1 == 0x14u;
    }
    if (type == LOAD_TYPE_2) {
        return count == 2 && psm0 == 0x13u;
    }
    return 0;
}

/* =========================================================================
 * TYPE 0 (0x000E6000): Flying character eating 24 floating items
 * ========================================================================= */
typedef struct BtbrT0Item {
    s16 x, y;
    u8 kind;
    u8 state;
    s8 timer;
    u8 phase;
    s16 baseAngle;
} BtbrT0Item;

typedef struct BtbrT0State {
    s32 x, y;
    s32 vx, vy;
    s32 angle;
    s32 speed;
    s32 eatTimer;
    s32 chewTimer;
    s32 frame;
    s32 respawnTimer;
    s32 mouthOpen;
    s32 mouthX, mouthY;
    s32 prevMouthX, prevMouthY;
    s32 cosA, sinA;
    s32 drawX, drawY;
    s32 scaleX, scaleY;
    BtbrT0Item items[24];
} BtbrT0State;

static BtbrT0State sBtbrT0;

static const s16 kT0SpawnPos[24][2] = {
    {62, 72}, {157, 72}, {251, 72}, {346, 72}, {440, 72}, {535, 72},
    {62, 173}, {157, 173}, {251, 173}, {346, 173}, {440, 173}, {535, 173},
    {62, 275}, {157, 275}, {251, 275}, {346, 275}, {440, 275}, {535, 275},
    {62, 376}, {157, 376}, {251, 376}, {346, 376}, {440, 376}, {535, 376},
};
static const s32 kT0ScaleIn[8] = {40, 110, 190, 260, 290, 275, 262, 256};
static const s32 kT0ScaleOut[3] = {160, 90, 35};
static const s32 kT0ChewTab[12] = {0, 4, 10, 20, 30, 38, 40, 28, 12, 0, 0, 0};
static const s32 kT0ItemDef[3][6] = {
    {16, 1184, 896, 1664, 7040, 3840},
    {928, 1184, 1456, 1728, 4224, 4352},
    {1488, 1184, 1872, 1824, 3072, 5120},
};

static void BtbrT0_LocalToWorld(s32 lx, s32 ly, s32 *outX, s32 *outY) {
    s32 sx = (lx * sBtbrT0.scaleX) >> 8;
    s32 sy = (ly * sBtbrT0.scaleY) >> 8;
    s32 rx = (sx * sBtbrT0.cosA - sy * sBtbrT0.sinA) >> 14;
    s32 ry = (sx * sBtbrT0.sinA + sy * sBtbrT0.cosA) >> 14;
    *outX = sBtbrT0.drawX + rx;
    *outY = sBtbrT0.drawY + ry;
}

static void BtbrT0_UpdatePose(void) {
    s32 bob, chewAdd, mx, my;
    sBtbrT0.sinA = BtbrLoad_Sin(sBtbrT0.angle);
    sBtbrT0.cosA = BtbrLoad_Cos(sBtbrT0.angle);
    bob = (BtbrLoad_Sin(sBtbrT0.frame << 10) * 640) >> 14;
    sBtbrT0.drawX = sBtbrT0.x;
    sBtbrT0.drawY = sBtbrT0.y + bob;
    chewAdd = (sBtbrT0.chewTimer >= 0 && sBtbrT0.chewTimer < 12) ? kT0ChewTab[sBtbrT0.chewTimer] : 0;
    sBtbrT0.scaleY = chewAdd + 256;
    sBtbrT0.scaleX = (chewAdd >> 1) + 256;
    BtbrT0_LocalToWorld(-0x2F53, 0x0423, &mx, &my);
    sBtbrT0.mouthX = mx >> 8;
    sBtbrT0.mouthY = my >> 8;
}

static void BtbrT0_SpawnItems(void) {
    s32 i;
    for (i = 0; i < 24; i++) {
        BtbrT0Item *it = &sBtbrT0.items[i];
        s32 x = kT0SpawnPos[i][0] + Rand_Range(0x21) - 0x10;
        s32 y = kT0SpawnPos[i][1] + Rand_Range(0x25) - 0x12;
        s32 dx = x - (sBtbrT0.x >> 8);
        s32 dy = y - (sBtbrT0.y >> 8);
        it->x = (s16)x;
        it->y = (s16)y;
        if (dx * dx + dy * dy < 0x2F44) {
            it->state = 0;
        } else {
            it->state = 1;
            it->timer = (s8)(-Rand_Range(0x10));
            it->kind = (u8)Rand_Range(3);
            it->phase = (u8)Rand_Range(0x100);
            it->baseAngle = (s16)((Rand_Range(0x21) - 0x10) * 0xB6);
        }
    }
}

static void BtbrT0_Build(void) {
    LoadSprite *spr = gLoadScreen.sprites;
    SPRITE(spr, LOAD_SPR_CLEAR, 0, 0, 512, 448, 0, 0, 0, 0, 0, 191, 234, 227, 128);
    SPRITE_END(spr);
    memset(&sBtbrT0, 0, sizeof(sBtbrT0));
    sBtbrT0.x = 0x1BF00;
    sBtbrT0.y = 0x0E000;
    BtbrT0_UpdatePose();
    BtbrT0_SpawnItems();
}

static void BtbrT0_Update(void) {
    s32 ix, iy, targetSpd = 0, i;
    s32 activeCount = 0, nearMouth = 0;

    sBtbrT0.prevMouthX = sBtbrT0.mouthX;
    sBtbrT0.prevMouthY = sBtbrT0.mouthY;
    sBtbrT0.frame++;
    BtbrLoad_ReadMove(&ix, &iy);

    if (ix != 0 || iy != 0) {
        s32 desired = (BtbrLoad_Atan2(ix, iy) + 0x8000) & 0xFFFF;
        s32 cur = sBtbrT0.angle;
        s32 diff = (s16)(desired - cur);
        if (diff == -0x8000) {
            diff = (sBtbrT0.cosA > 0) ? 0x801 : -0x801;
        }
        if (diff > 0x800) {
            cur += 0x800;
        } else if (diff < -0x800) {
            cur -= 0x800;
        } else {
            cur = desired;
        }
        cur &= 0xFFFF;
        sBtbrT0.angle = cur;
        {
            s32 align = BtbrLoad_Cos((s16)(desired - cur));
            if (align < 0) align = 0;
            targetSpd = ((((align * 0xA6) >> 14) + 0x5A) * 0x880) >> 8;
        }
    }

    sBtbrT0.speed += (targetSpd - sBtbrT0.speed) >> 2;
    if (targetSpd == 0 && sBtbrT0.speed < 0x18) {
        sBtbrT0.speed = 0;
    }

    sBtbrT0.vx = (-BtbrLoad_Cos(sBtbrT0.angle) * sBtbrT0.speed) >> 14;
    sBtbrT0.vy = (-BtbrLoad_Sin(sBtbrT0.angle) * sBtbrT0.speed) >> 14;
    sBtbrT0.x += sBtbrT0.vx;
    if (sBtbrT0.x < 0x4200) sBtbrT0.x = 0x4200;
    if (sBtbrT0.x > 0x21300) sBtbrT0.x = 0x21300;
    sBtbrT0.y += sBtbrT0.vy;
    if (sBtbrT0.y < 0x2A00) sBtbrT0.y = 0x2A00;
    if (sBtbrT0.y > 0x19600) sBtbrT0.y = 0x19600;

    if (sBtbrT0.eatTimer > 0) sBtbrT0.eatTimer--;
    if (sBtbrT0.chewTimer > 0) sBtbrT0.chewTimer--;
    BtbrT0_UpdatePose();

    for (i = 0; i < 24; i++) {
        BtbrT0Item *it = &sBtbrT0.items[i];
        if (it->state == 0) continue;
        activeCount++;
        if (it->state == 1) {
            it->timer++;
            if (it->timer >= 8) {
                it->state = 2;
                it->timer = 0;
            }
        } else if (it->state == 2) {
            s32 dx = it->x - sBtbrT0.mouthX;
            s32 dy = it->y - sBtbrT0.mouthY;
            s32 d2 = dx * dx + dy * dy;
            if (d2 < 0x100) {
                it->state = 4;
                it->timer = 0;
                sBtbrT0.eatTimer = 7;
                sBtbrT0.chewTimer = 11;
            } else if (d2 < 0xA90) {
                it->state = 3;
                nearMouth = 1;
                dx -= (dx * 5) >> 4;
                dy -= (dy * 5) >> 4;
                it->x = (s16)(sBtbrT0.mouthX + dx);
                it->y = (s16)(sBtbrT0.mouthY + dy);
            } else if (d2 < 0x1B90) {
                nearMouth = 1;
            }
        } else if (it->state == 3) {
            s32 dx = it->x - sBtbrT0.prevMouthX;
            s32 dy = it->y - sBtbrT0.prevMouthY;
            nearMouth = 1;
            dx -= (dx * 5) >> 4;
            dy -= (dy * 5) >> 4;
            it->x = (s16)(sBtbrT0.mouthX + dx);
            it->y = (s16)(sBtbrT0.mouthY + dy);
            if (dx * dx + dy * dy < 0x100) {
                it->state = 4;
                it->timer = 0;
                sBtbrT0.eatTimer = 7;
                sBtbrT0.chewTimer = 11;
            }
        } else if (it->state == 4) {
            it->timer++;
            it->x = (s16)(sBtbrT0.mouthX + ((it->x - sBtbrT0.prevMouthX) >> 1));
            it->y = (s16)(sBtbrT0.mouthY + ((it->y - sBtbrT0.prevMouthY) >> 1));
            if (it->timer >= 3) {
                it->state = 0;
            }
        }
    }

    sBtbrT0.mouthOpen = (sBtbrT0.eatTimer >= 5) || (sBtbrT0.eatTimer == 0 && nearMouth);
    if (activeCount == 0) {
        sBtbrT0.respawnTimer++;
        if (sBtbrT0.respawnTimer >= 20) {
            BtbrT0_SpawnItems();
            sBtbrT0.respawnTimer = 0;
        }
    } else {
        sBtbrT0.respawnTimer = 0;
    }
}

static void BtbrT0_DrawItem(BtbrRotDraw *d, const BtbrT0Item *it, s32 scale) {
    const s32 *def = kT0ItemDef[it->kind % 3];
    s32 wobble = (BtbrLoad_Sin(sBtbrT0.frame * 0x444 + ((s32)it->phase << 8)) * 0x4FA) >> 14;
    s32 ang = it->baseAngle + wobble;
    s32 cosA = BtbrLoad_Cos(ang);
    s32 sinA = BtbrLoad_Sin(ang);
    s32 bob = (BtbrLoad_Cos(sBtbrT0.frame * 0x333 + ((s32)it->phase << 8)) * 0x180) >> 14;
    s32 cx = (s32)it->x << 8;
    s32 cy = ((s32)it->y << 8) + bob;
    s32 hw = (def[4] * scale) >> 8;
    s32 hh = (def[5] * scale) >> 8;
    BtbrLoad_GifEmitQuad(d, cx, cy, hw, hh, cosA, sinA, def[0], def[1], def[2], def[3], 0x80808080u);
}

static void BtbrT0_Draw(void) {
    BtbrRotDraw d;
    s32 i;

    Sprite_DrawList(NULL, 0, 0, gLoadScreen.sprites);
    BtbrLoad_GifBegin(&d, (BtbrSpriteRes *)gLoadScreen.res, 0);

    for (i = 0; i < 24; i++) {
        const BtbrT0Item *it = &sBtbrT0.items[i];
        if (it->state == 2) {
            BtbrT0_DrawItem(&d, it, 0x100);
        } else if (it->state == 1 && it->timer >= 0 && it->timer < 8) {
            BtbrT0_DrawItem(&d, it, kT0ScaleIn[it->timer]);
        }
    }

    BtbrLoad_GifEmitQuad(
        &d, sBtbrT0.drawX, sBtbrT0.drawY,
        (0x4370 * sBtbrT0.scaleX) >> 8, (0x2600 * sBtbrT0.scaleY) >> 8,
        sBtbrT0.cosA, sBtbrT0.sinA, 16, 16, 2032, 1152, 0x80808080u
    );

    if (sBtbrT0.mouthOpen) {
        s32 mx, my;
        BtbrT0_LocalToWorld(-0x302B, 0x03BF, &mx, &my);
        BtbrLoad_GifEmitQuad(
            &d, mx, my,
            (0x066C * sBtbrT0.scaleX) >> 8, (0x0448 * sBtbrT0.scaleY) >> 8,
            sBtbrT0.cosA, sBtbrT0.sinA, 16, 1696, 208, 1824, 0x80808080u
        );
    }

    for (i = 0; i < 24; i++) {
        const BtbrT0Item *it = &sBtbrT0.items[i];
        if (it->state == 3) {
            BtbrT0_DrawItem(&d, it, 0x100);
        } else if (it->state == 4 && it->timer >= 0 && it->timer < 3) {
            BtbrT0_DrawItem(&d, it, kT0ScaleOut[it->timer]);
        }
    }

    BtbrLoad_GifEnd(&d);
}

/* =========================================================================
 * TYPE 1 (0x000E2800): Flying dodge minigame against boss firing 6 patterns
 * ========================================================================= */
typedef struct BtbrT1Burst {
    s32 x, y, timer;
} BtbrT1Burst;

typedef struct BtbrT1Shot {
    s32 x, y;
    s16 vx, vy;
    u16 angle;
    u8 active;
    u8 bounces;
    u16 wavePhase;
    s16 waveAmp;
    s16 offX, offY;
} BtbrT1Shot;

typedef struct BtbrT1State {
    s32 px, py, pvx, pvy, tilt, invuln, pFrame, pFrameTimer;
    s32 bossY, bossVy, bossTilt, recoil, muzzleTimer, muzzleSide, handSide;
    s32 frame, pattern, patFrame, patSub, patDelay, patCount, difficulty, gapY, parity;
    s32 muzzleX, muzzleY;
    s32 bossDrawX, bossDrawY, bossCos, bossSin;
    u32 usedPatterns;
    BtbrT1Burst bursts[4];
    BtbrT1Shot shots[48];
} BtbrT1State;

static BtbrT1State sBtbrT1;

static const s32 kT1Durations[6] = {60, 72, 72, 64, 110, 60};
static const s32 kT1HandOff[2][2] = {{-8320, 5622}, {-6403, 7186}};

static void BtbrT1_HandPos(s32 side, s32 *outX, s32 *outY) {
    s32 ox = kT1HandOff[side & 1][0];
    s32 oy = kT1HandOff[side & 1][1];
    *outX = sBtbrT1.bossDrawX + ((ox * sBtbrT1.bossCos - oy * sBtbrT1.bossSin) >> 14);
    *outY = sBtbrT1.bossDrawY + ((ox * sBtbrT1.bossSin + oy * sBtbrT1.bossCos) >> 14);
}

static void BtbrT1_FireEffect(s32 keepSide) {
    BtbrT1_HandPos(sBtbrT1.handSide, &sBtbrT1.muzzleX, &sBtbrT1.muzzleY);
    sBtbrT1.muzzleTimer = 3;
    sBtbrT1.muzzleSide = sBtbrT1.handSide;
    sBtbrT1.recoil = 0x300;
    if (!keepSide) {
        sBtbrT1.handSide ^= 1;
    }
}

static s32 BtbrT1_ScaleSpd(s32 base) {
    return (base * (sBtbrT1.difficulty + 8)) >> 3;
}

static BtbrT1Shot *BtbrT1_SpawnShot(s32 x, s32 y, s32 angle, s32 speed) {
    s32 i;
    u16 ang = (u16)(angle & 0xFFFF);
    for (i = 0; i < 48; i++) {
        BtbrT1Shot *s = &sBtbrT1.shots[i];
        if (s->active == 0) {
            s32 c = BtbrLoad_Cos(ang);
            s32 sn = BtbrLoad_Sin(ang);
            s->offX = (s16)((c * 0xB00) >> 14);
            s->offY = (s16)((sn * 0xB00) >> 14);
            s->x = x + s->offX;
            s->y = y + s->offY;
            s->vx = (s16)((c * speed) >> 14);
            s->vy = (s16)((sn * speed) >> 14);
            s->angle = ang;
            s->active = 1;
            s->bounces = 0;
            s->wavePhase = 0;
            s->waveAmp = 0;
            return s;
        }
    }
    return NULL;
}

static void BtbrT1_Build(void) {
    LoadSprite *spr = gLoadScreen.sprites;
    SPRITE(spr, LOAD_SPR_CLEAR, 0, 0, 512, 448, 0, 0, 0, 0, 0, 225, 216, 241, 128);
    SPRITE_END(spr);
    memset(&sBtbrT1, 0, sizeof(sBtbrT1));
    sBtbrT1.px = 0x6E00;
    sBtbrT1.py = 0xE000;
    sBtbrT1.bossY = 0xE000;
    sBtbrT1.patDelay = 0x18;
    sBtbrT1.pattern = -1;
    sBtbrT1.bossDrawX = 0x21C00;
    sBtbrT1.bossDrawY = 0xE000;
    sBtbrT1.bossCos = 0x4000;
}

static void BtbrT1_Update(void) {
    s32 ix, iy, i;

    sBtbrT1.frame++;
    /* Player movement */
    BtbrLoad_ReadMove(&ix, &iy);
    ix = (ix * 0x500) >> 8;
    iy = (iy * 0x500) >> 8;
    sBtbrT1.pvx += (ix - sBtbrT1.pvx) >> 1;
    if (ix == 0 && (u32)(sBtbrT1.pvx + 0x7F) < 0xFFu) sBtbrT1.pvx = 0;
    sBtbrT1.pvy += (iy - sBtbrT1.pvy) >> 1;
    if (iy == 0 && (u32)(sBtbrT1.pvy + 0x7F) < 0xFFu) sBtbrT1.pvy = 0;
    sBtbrT1.px += sBtbrT1.pvx;
    if (sBtbrT1.px < 0x2400) sBtbrT1.px = 0x2400;
    if (sBtbrT1.px > 0x17C00) sBtbrT1.px = 0x17C00;
    sBtbrT1.py += sBtbrT1.pvy;
    if (sBtbrT1.py < 0x2C00) sBtbrT1.py = 0x2C00;
    if (sBtbrT1.py > 0x19400) sBtbrT1.py = 0x19400;
    sBtbrT1.tilt += (((sBtbrT1.pvy * 9) >> 3) - sBtbrT1.tilt) >> 2;
    sBtbrT1.pFrameTimer++;
    if (sBtbrT1.pFrameTimer >= 6) {
        sBtbrT1.pFrame ^= 1;
        sBtbrT1.pFrameTimer = 0;
    }
    if (sBtbrT1.invuln > 0) sBtbrT1.invuln--;

    /* Boss movement */
    {
        s32 targetY;
        if (sBtbrT1.patDelay == 0 && sBtbrT1.pattern == 0) {
            targetY = sBtbrT1.py;
        } else {
            targetY = 0xE000 + ((BtbrLoad_Sin(sBtbrT1.frame * 0x12C) * 0x7000) >> 14);
        }
        sBtbrT1.bossVy = (targetY - sBtbrT1.bossY) >> 4;
        if (sBtbrT1.bossVy > 0x280) sBtbrT1.bossVy = 0x280;
        if (sBtbrT1.bossVy < -0x280) sBtbrT1.bossVy = -0x280;
        sBtbrT1.bossY += sBtbrT1.bossVy;
        if (sBtbrT1.bossY < 0x3C00) sBtbrT1.bossY = 0x3C00;
        if (sBtbrT1.bossY > 0x18400) sBtbrT1.bossY = 0x18400;
        sBtbrT1.bossTilt += (((-sBtbrT1.bossVy * 3) >> 1) - sBtbrT1.bossTilt) >> 2;
        sBtbrT1.recoil -= sBtbrT1.recoil >> 2;
        if (sBtbrT1.recoil < 0x20) sBtbrT1.recoil = 0;
        if (sBtbrT1.muzzleTimer > 0) sBtbrT1.muzzleTimer--;
        sBtbrT1.bossDrawX = 0x21C00 + sBtbrT1.recoil;
        sBtbrT1.bossDrawY = sBtbrT1.bossY + ((BtbrLoad_Sin(sBtbrT1.frame * 0x44C) * 0x200) >> 14);
        sBtbrT1.bossSin = BtbrLoad_Sin(sBtbrT1.bossTilt);
        sBtbrT1.bossCos = BtbrLoad_Cos(sBtbrT1.bossTilt);
    }

    /* Boss attack patterns */
    if (sBtbrT1.patDelay > 0) {
        sBtbrT1.patDelay--;
        if (sBtbrT1.patDelay == 0) {
            u32 mask;
            s32 bits = 0, pick, idx;
            if (sBtbrT1.usedPatterns == 0x3Fu) sBtbrT1.usedPatterns = 0;
            mask = sBtbrT1.usedPatterns ^ 0x3Fu;
            if (sBtbrT1.pattern >= 0 && sBtbrT1.usedPatterns == 0) {
                mask ^= (1u << sBtbrT1.pattern);
            }
            for (idx = 0; idx < 6; idx++) if (mask & (1u << idx)) bits++;
            pick = Rand_Range(bits > 0 ? bits : 1);
            for (idx = 0; idx < 6; idx++) {
                if (mask & (1u << idx)) {
                    if (pick == 0) break;
                    pick--;
                }
            }
            sBtbrT1.usedPatterns |= (1u << idx);
            sBtbrT1.pattern = idx;
            sBtbrT1.patFrame = 0;
            sBtbrT1.patSub = 0;
            sBtbrT1.difficulty = sBtbrT1.patCount / 6;
            if (sBtbrT1.difficulty > 3) sBtbrT1.difficulty = 3;
            sBtbrT1.patCount++;
            sBtbrT1.parity = sBtbrT1.patCount & 1;
        }
    } else {
        switch (sBtbrT1.pattern) {
        case 0:
            if (sBtbrT1.patFrame % 6 == 0) {
                BtbrT1_FireEffect(0);
                BtbrT1_SpawnShot(sBtbrT1.muzzleX, sBtbrT1.muzzleY, 0x8000, BtbrT1_ScaleSpd(0x600));
            }
            break;
        case 1:
            if (sBtbrT1.patFrame % 24 == 0) {
                s32 spread = (sBtbrT1.difficulty == 0) ? 1 : 2;
                s32 k;
                BtbrT1_FireEffect(1);
                for (k = -spread; k <= spread; k++) {
                    BtbrT1_SpawnShot(sBtbrT1.muzzleX, sBtbrT1.muzzleY, 0x8000 + k * 0xAAB, BtbrT1_ScaleSpd(0x480));
                }
                sBtbrT1.handSide ^= 1;
            }
            break;
        case 2: {
            s32 m = sBtbrT1.patFrame % 24;
            if (m == 0 || m == 4 || m == 8) {
                s32 ang;
                BtbrT1_FireEffect(0);
                ang = BtbrLoad_Atan2((sBtbrT1.px + 0x200) - sBtbrT1.muzzleX, (sBtbrT1.py + 0x300) - sBtbrT1.muzzleY);
                BtbrT1_SpawnShot(sBtbrT1.muzzleX, sBtbrT1.muzzleY, ang, BtbrT1_ScaleSpd(0x580));
            }
            break;
        }
        case 3:
            if ((sBtbrT1.patFrame & 3) == 0) {
                BtbrT1Shot *s;
                BtbrT1_FireEffect(1);
                s = BtbrT1_SpawnShot(sBtbrT1.muzzleX, sBtbrT1.muzzleY, 0x8000, BtbrT1_ScaleSpd(0x400));
                if (s != NULL) {
                    s->active = 3;
                    s->waveAmp = sBtbrT1.parity ? -0x600 : 0x600;
                }
            }
            break;
        case 4:
            if (sBtbrT1.patFrame == 0 || sBtbrT1.patFrame == 0x3A) {
                s32 gy, y, k;
                if (sBtbrT1.patFrame == 0) {
                    gy = sBtbrT1.py + ((Rand_Range(0xF1) - 0x78) << 8);
                } else {
                    s32 step = (Rand_Range(0x47) << 8) + 0x6E00;
                    gy = (sBtbrT1.gapY < 0xE000) ? (sBtbrT1.gapY + step) : (sBtbrT1.gapY - step);
                }
                if (gy < 0x4C00) gy = 0x4C00;
                if (gy > 0x17400) gy = 0x17400;
                sBtbrT1.gapY = gy;
                y = 0x1000;
                for (k = 0; k < 16; k++, y += 0x1C00) {
                    s32 d = y - gy;
                    if (d < 0) d = -d;
                    if (d >= 0x3400) {
                        BtbrT1_SpawnShot(0x1E800, y, 0x8000, BtbrT1_ScaleSpd(0x334));
                    }
                }
            }
            break;
        case 5:
            if (sBtbrT1.patFrame % 5 == 0) {
                s32 ang = (sBtbrT1.patSub & 1) ? 0x98E3 : 0x671D;
                BtbrT1Shot *s;
                sBtbrT1.patSub++;
                BtbrT1_FireEffect(0);
                s = BtbrT1_SpawnShot(sBtbrT1.muzzleX, sBtbrT1.muzzleY, ang, BtbrT1_ScaleSpd(0x500));
                if (s != NULL) {
                    s->active = 2;
                    s->bounces = 2;
                }
            }
            break;
        }
        sBtbrT1.patFrame++;
        if (sBtbrT1.patFrame >= kT1Durations[sBtbrT1.pattern]) {
            s32 wait = 20 - sBtbrT1.difficulty * 3;
            if (wait < 11) wait = 11;
            sBtbrT1.patDelay = wait;
        }
    }

    /* Update shots */
    for (i = 0; i < 48; i++) {
        BtbrT1Shot *s = &sBtbrT1.shots[i];
        if (!s->active) continue;
        if (s->active == 3) {
            s->vy = (s16)((BtbrLoad_Cos(s->wavePhase) * s->waveAmp) >> 14);
            s->wavePhase = (u16)(s->wavePhase + 0x555);
            s->angle = (u16)BtbrLoad_Atan2(s->vx, s->vy);
            s->offX = (s16)((BtbrLoad_Cos(s->angle) * 0xB00) >> 14);
            s->offY = (s16)((BtbrLoad_Sin(s->angle) * 0xB00) >> 14);
        }
        s->x += s->vx;
        s->y += s->vy;
        if (s->active == 2) {
            if ((s->y < 0x600 && s->vy < 0) || (s->y > 0x1BA00 && s->vy > 0)) {
                s->vy = (s16)(-s->vy);
                s->angle = (u16)((-s->angle) & 0xFFFF);
                s->offY = (s16)(-s->offY);
                s->bounces--;
                if (s->bounces == 0) s->active = 1;
            }
        }
        if (s->x < -0x1400 || s->x > 0x26C00 || s->y < -0x1800 || s->y > 0x1D800) {
            s->active = 0;
        }
    }

    /* Collision check */
    if (sBtbrT1.invuln <= 0) {
        s32 hcx = sBtbrT1.px + 0x200;
        s32 hcy = sBtbrT1.py + 0x300;
        for (i = 0; i < 48; i++) {
            BtbrT1Shot *s = &sBtbrT1.shots[i];
            s32 bx, by, k;
            if (!s->active) continue;
            bx = s->x - s->offX;
            by = s->y - s->offY;
            for (k = 0; k < 3; k++, bx += s->offX, by += s->offY) {
                s32 dx = bx - hcx;
                s32 dy = by - hcy;
                if (dx < 0) dx = -dx;
                if (dy < 0) dy = -dy;
                if (dx <= 0x1100 && dy <= 0x1800) {
                    s32 b;
                    s->active = 0;
                    sBtbrT1.invuln = 0x30;
                    for (b = 0; b < 4; b++) {
                        if (sBtbrT1.bursts[b].timer == 0) {
                            sBtbrT1.bursts[b].x = bx;
                            sBtbrT1.bursts[b].y = by;
                            sBtbrT1.bursts[b].timer = 1;
                            break;
                        }
                    }
                    goto done_hit;
                }
            }
        }
    }
done_hit:
    for (i = 0; i < 4; i++) {
        if (sBtbrT1.bursts[i].timer > 0) {
            sBtbrT1.bursts[i].timer++;
            if (sBtbrT1.bursts[i].timer >= 11) sBtbrT1.bursts[i].timer = 0;
        }
    }
}

static void BtbrT1_Draw(void) {
    BtbrRotDraw d;
    BtbrSpriteRes *res = (BtbrSpriteRes *)gLoadScreen.res;
    s32 i, k;

    Sprite_DrawList(NULL, 0, 0, gLoadScreen.sprites);

    /* Texture 1: Boss + Muzzle flash */
    BtbrLoad_GifBegin(&d, res, 1);
    BtbrLoad_GifEmitQuad(
        &d, sBtbrT1.bossDrawX, sBtbrT1.bossDrawY, 0x2080, 0x2600,
        sBtbrT1.bossCos, sBtbrT1.bossSin, 16, 16, 1056, 1232, 0x80808080u
    );
    if (sBtbrT1.muzzleTimer > 0) {
        s32 mx, my;
        BtbrT1_HandPos(sBtbrT1.muzzleSide, &mx, &my);
        BtbrLoad_GifEmitQuad(
            &d, mx - 0x300, my, 0x700, 0x700, 0x4000, 0, 1104, 16, 1328, 240, 0x80808080u
        );
    }
    BtbrLoad_GifEnd(&d);

    /* Texture 0: Shots + Player + Bursts */
    BtbrLoad_GifBegin(&d, res, 0);
    for (i = 0; i < 48; i++) {
        const BtbrT1Shot *s = &sBtbrT1.shots[i];
        if (!s->active) continue;
        BtbrLoad_GifEmitQuad(
            &d, s->x, s->y, 0xF00, 0x500,
            BtbrLoad_Cos(s->angle), BtbrLoad_Sin(s->angle), 32, 1328, 512, 1488, 0x80808080u
        );
    }
    if ((sBtbrT1.invuln & 4) == 0) {
        s32 bob = (BtbrLoad_Sin(sBtbrT1.frame * 0x555) * 0x180) >> 14;
        s32 u0 = sBtbrT1.pFrame ? 1040 : 16;
        s32 u1 = sBtbrT1.pFrame ? 2032 : 1008;
        BtbrLoad_GifEmitQuad(
            &d, sBtbrT1.px, sBtbrT1.py + bob, 0x1F00, 0x2780,
            BtbrLoad_Cos(sBtbrT1.tilt), BtbrLoad_Sin(sBtbrT1.tilt), u0, 16, u1, 1280, 0x80808080u
        );
    }
    for (i = 0; i < 4; i++) {
        s32 t = sBtbrT1.bursts[i].timer;
        if (t <= 0) continue;
        {
            s32 rad = (t << 9) + 0x600;
            u32 alpha = (u32)(0x80 - t * 12);
            u32 rgba = (alpha << 24) | 0x00808080u;
            s32 ang = 0x1555;
            for (k = 0; k < 6; k++, ang += 0x2AAB) {
                s32 c = BtbrLoad_Cos(ang);
                s32 sn = BtbrLoad_Sin(ang);
                BtbrLoad_GifEmitQuad(
                    &d, sBtbrT1.bursts[i].x + ((rad * c) >> 14),
                    sBtbrT1.bursts[i].y + ((rad * sn) >> 14),
                    0x780, 0x280, c, sn, 32, 1328, 512, 1488, rgba
                );
            }
        }
    }
    BtbrLoad_GifEnd(&d);
}

/* =========================================================================
 * TYPE 2 (0x000E8000): Krillin carrying milk crates (alternating L1 / R1)
 * ========================================================================= */
typedef struct BtbrT2State {
    s32 state;      /* 0=running, 1=tripping, 2=fallen, 3=getting up */
    s32 x;          /* fixed 28.4 */
    s32 xStart;
    s32 xTarget;
    s32 stepTimer;
    s32 frameIdx;   /* 0, 1=run, 2=tripped */
    s32 nextBtn;    /* 0=L1(0x400), 1=R1(0x800) */
    s32 idleTimer;
    s32 hasStarted;
    s32 stateTimer;
    s32 animTick;
} BtbrT2State;

static BtbrT2State sBtbrT2;

static const s32 kT2EaseStep[6] = {90, 158, 205, 234, 250, 256};
static const s32 kT2EaseTrip[8] = {64, 118, 162, 196, 222, 240, 251, 256};
static const s32 kT2BobStep[8] = {0, -1, -2, -2, -1, 0, 0, 0};
static const s32 kT2BobGetup[8] = {5, 4, 3, 2, 1, 0, 0, 0};

typedef struct BtbrT2Frame {
    s32 tex, u0, v0, w, h, ox, oy;
} BtbrT2Frame;

static const BtbrT2Frame kT2Frames[3] = {
    {0, 0, 0, 64, 128, -31, -126},
    {0, 64, 0, 64, 128, -31, -126},
    {1, 0, 0, 110, 96, -45, -95},
};

static void BtbrT2_Build(void) {
    LoadSprite *spr = gLoadScreen.sprites;
    /* Run 0: sky + sand road + horizon line */
    SPRITE(spr, LOAD_SPR_CLEAR, 0, 0, 512, 448, 0, 0, 0, 0, 0, 241, 230, 207, 128);
    SPRITE(spr, LOAD_SPR_CLEAR, 0, 330, 512, 448, 0, 0, 0, 0, 0, 201, 168, 119, 128);
    SPRITE(spr, LOAD_SPR_CLEAR, 0, 330, 512, 332, 0, 0, 0, 0, 0, 172, 138, 92, 128);
    SPRITE_END(spr);
    /* Run 1 (index 4): ground shadow */
    SPRITE(spr, LOAD_SPR_DRAW, 0, 0, 46, 10, 81, 100, 127, 110, 1, 128, 128, 128, 128);
    SPRITE_END(spr);
    /* Run 2 (index 6): Krillin */
    SPRITE(spr, LOAD_SPR_DRAW, 0, 0, 64, 128, 0, 0, 64, 128, 0, 128, 128, 128, 128);
    SPRITE_END(spr);
    /* Run 3 (index 8, 9): L1 & R1 button prompts */
    SPRITE(spr, LOAD_SPR_DRAW, 0, 0, 38, 28, 0, 98, 38, 126, 1, 128, 128, 128, 128);
    SPRITE(spr, LOAD_SPR_DRAW, 0, 0, 38, 28, 40, 98, 78, 126, 1, 128, 128, 128, 128);
    SPRITE_END(spr);

    memset(&sBtbrT2, 0, sizeof(sBtbrT2));
    sBtbrT2.x = 0x460;
    sBtbrT2.xStart = 0x460;
    sBtbrT2.xTarget = 0x460;
}

static void BtbrT2_Update(void) {
    u32 btn = (gNativePad[0].pressed | gNativePad[1].pressed) & 0xC00u; /* PAD_L1 | PAD_R1 */

    sBtbrT2.animTick++;
    if (sBtbrT2.state == 0) {
        if (sBtbrT2.stepTimer > 0) {
            s32 idx;
            sBtbrT2.stepTimer--;
            idx = 6 - sBtbrT2.stepTimer - 1;
            if (idx < 0) idx = 0;
            if (idx > 5) idx = 5;
            sBtbrT2.x = sBtbrT2.xStart + (((sBtbrT2.xTarget - sBtbrT2.xStart) * kT2EaseStep[idx]) >> 8);
        }
        if (btn != 0) {
            u32 expected = 0x400u << sBtbrT2.nextBtn;
            if (btn == expected) {
                sBtbrT2.xStart = sBtbrT2.x;
                sBtbrT2.xTarget += 0x130;
                sBtbrT2.stepTimer = 6;
                sBtbrT2.frameIdx ^= 1;
                sBtbrT2.nextBtn ^= 1;
                sBtbrT2.idleTimer = 0;
                sBtbrT2.hasStarted = 1;
            } else {
                goto trip_now;
            }
        } else if (sBtbrT2.hasStarted) {
            sBtbrT2.idleTimer++;
            if (sBtbrT2.idleTimer >= 0x24) {
            trip_now:
                sBtbrT2.state = 1;
                sBtbrT2.stateTimer = 0;
                sBtbrT2.stepTimer = 0;
                sBtbrT2.frameIdx = 2;
                sBtbrT2.xStart = sBtbrT2.x;
                sBtbrT2.xTarget = sBtbrT2.x + 0x100;
            }
        }
    } else if (sBtbrT2.state == 1) {
        s32 idx;
        sBtbrT2.stateTimer++;
        idx = sBtbrT2.stateTimer - 1;
        if (idx < 0) idx = 0;
        if (idx > 7) idx = 7;
        sBtbrT2.x = sBtbrT2.xStart + (((sBtbrT2.xTarget - sBtbrT2.xStart) * kT2EaseTrip[idx]) >> 8);
        if (sBtbrT2.stateTimer >= 8) {
            sBtbrT2.state = 2;
            sBtbrT2.stateTimer = 0;
        }
    } else if (sBtbrT2.state == 2) {
        sBtbrT2.stateTimer++;
        if (sBtbrT2.stateTimer >= 0x28) {
            sBtbrT2.state = 3;
            sBtbrT2.stateTimer = 0;
            sBtbrT2.frameIdx = 0;
        }
    } else {
        sBtbrT2.stateTimer++;
        if (sBtbrT2.stateTimer >= 6) {
            sBtbrT2.state = 0;
            sBtbrT2.nextBtn = 0;
            sBtbrT2.hasStarted = 0;
            sBtbrT2.idleTimer = 0;
            sBtbrT2.stateTimer = 0;
        }
    }

    if ((sBtbrT2.x >> 4) >= 0x225) {
        sBtbrT2.x -= 0x2480;
        sBtbrT2.xStart -= 0x2480;
        sBtbrT2.xTarget -= 0x2480;
    }
}

static void BtbrT2_Draw(void) {
    LoadSprite *spr = gLoadScreen.sprites;
    s32 px = sBtbrT2.x >> 4;
    s32 py = 0x160;
    const BtbrT2Frame *fr;
    LoadSprite *shadow = &spr[4];
    LoadSprite *hero = &spr[6];
    LoadSprite *btnL = &spr[8];
    LoadSprite *btnR = &spr[9];

    if (sBtbrT2.state == 0 && sBtbrT2.stepTimer > 0) {
        s32 idx = 6 - sBtbrT2.stepTimer;
        if (idx >= 0 && idx < 8) py += kT2BobStep[idx];
    } else if (sBtbrT2.state == 3 && sBtbrT2.stateTimer >= 0 && sBtbrT2.stateTimer < 8) {
        py += kT2BobGetup[sBtbrT2.stateTimer];
    }

    fr = &kT2Frames[sBtbrT2.frameIdx % 3];
    hero->tex = fr->tex;
    hero->x0 = px + fr->ox;
    hero->x1 = hero->x0 + fr->w;
    hero->y0 = py + fr->oy;
    hero->y1 = hero->y0 + fr->h;
    hero->u0 = fr->u0;
    hero->u1 = fr->u0 + fr->w;
    hero->v0 = fr->v0;
    hero->v1 = fr->v0 + fr->h;

    shadow->flags = (sBtbrT2.state == 0 || sBtbrT2.state == 3) ? LOAD_SPR_DRAW : 0;
    shadow->x0 = px - 23;
    shadow->x1 = shadow->x0 + 46;
    shadow->y0 = 347;
    shadow->y1 = 357;

    if (sBtbrT2.state != 0) {
        btnL->flags = 0;
        btnR->flags = 0;
    } else {
        LoadSprite *activeBtn;
        s32 bob = sBtbrT2.animTick & 15;
        if (bob >= 9) bob = 16 - bob;
        bob >>= 1;

        btnL->flags = LOAD_SPR_DRAW;
        btnR->flags = LOAD_SPR_DRAW;
        btnL->x0 = px - 41;
        btnL->x1 = btnL->x0 + 38;
        btnR->x0 = px + 3;
        btnR->x1 = btnR->x0 + 38;
        btnL->y0 = btnR->y0 = 0xC0;
        btnL->y1 = btnR->y1 = 0xC0 + 28;
        btnL->r = btnL->g = btnL->b = 0x48;
        btnR->r = btnR->g = btnR->b = 0x48;
        btnL->a = btnR->a = 0x60;

        activeBtn = sBtbrT2.nextBtn ? btnR : btnL;
        activeBtn->y0 = 0xC0 - bob;
        activeBtn->y1 = activeBtn->y0 + 28;
        activeBtn->r = activeBtn->g = activeBtn->b = activeBtn->a = 0x80;
        if (sBtbrT2.hasStarted && sBtbrT2.idleTimer >= 0x18 && (sBtbrT2.animTick & 4) == 0) {
            activeBtn->a = 0x28;
        }
    }

    Sprite_DrawList(NULL, 0, 0, &spr[0]);
    Sprite_DrawList(gLoadScreen.res, 0, 0, shadow);
    Sprite_DrawList(gLoadScreen.res, 0, 0, hero);
    Sprite_DrawList(gLoadScreen.res, 0, 0, btnL);
}

static int BtbrLoad_BuildSprites(void) {
    if (!BtbrLoad_ResMatches(gLoadScreen.type)) {
        return 0;
    }
    if (gLoadScreen.type == LOAD_TYPE_0) {
        BtbrT0_Build();
        return 1;
    }
    if (gLoadScreen.type == LOAD_TYPE_1) {
        BtbrT1_Build();
        return 1;
    }
    if (gLoadScreen.type == LOAD_TYPE_2) {
        BtbrT2_Build();
        return 1;
    }
    return 0;
}

static int BtbrLoad_UpdateScreen(void) {
    if (!BtbrLoad_ResMatches(gLoadScreen.type)) {
        return 0;
    }
    if (gLoadScreen.type == LOAD_TYPE_0) {
        BtbrT0_Update();
        return 1;
    }
    if (gLoadScreen.type == LOAD_TYPE_1) {
        BtbrT1_Update();
        return 1;
    }
    if (gLoadScreen.type == LOAD_TYPE_2) {
        BtbrT2_Update();
        return 1;
    }
    return 0;
}

static int BtbrLoad_DrawScreen(void) {
    if (!BtbrLoad_ResMatches(gLoadScreen.type)) {
        return 0;
    }
    if (gLoadScreen.type == LOAD_TYPE_0) {
        BtbrT0_Draw();
        return 1;
    }
    if (gLoadScreen.type == LOAD_TYPE_1) {
        BtbrT1_Draw();
        return 1;
    }
    if (gLoadScreen.type == LOAD_TYPE_2) {
        BtbrT2_Draw();
        return 1;
    }
    return 0;
}

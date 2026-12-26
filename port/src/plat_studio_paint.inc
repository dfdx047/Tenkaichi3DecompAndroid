/*
 * DragonRage Creation Studio — Native PS2 CLUT + Cel-Shading Ramp Recolor + BTBR Archive Bridge
 * Included by port/src/plat_mods.c (BT3 & BTBR) and bt4/port/src/plat_mods.c (BT4).
 *
 * Uses Z Warriors' own wc_analyse() + warrior_paint() + ramp updater so every hair / outfit /
 * accent color chosen in the 3D Showroom paints BOTH the PS2 CLUT palettes AND the cel-shading
 * ramps bit-accurately, preserving faces, skin tones, and black ink outlines!
 */
#include <math.h>

#define ST_PAINT_ACTIVE 0x01000000u

static uint32_t st_rgb_to_bgr(uint32_t rgb) {
    rgb &= 0x00FFFFFFu;
    return ((rgb & 0xFFu) << 16) | (rgb & 0xFF00u) | ((rgb >> 16) & 0xFFu);
}

static int st_zone_is_skin(const WarriorZone *zn) {
    float h = 0.0f, s = 0.0f, v = 0.0f, hDeg;
    if (zn->n <= 0) return 0;
    warrior_hsv(zn->r / zn->n, zn->g / zn->n, zn->b / zn->n, &h, &s, &v);
    hDeg = h * 360.0f;
    return (hDeg >= 8.0f && hDeg <= 46.0f && s >= 0.14f && s <= 0.64f && v >= 0.40f);
}

/* Recolors CLUTs + cel-shading ramps inside part[11] using native wc_analyse/warrior_paint.
   hairRgb / outfitRgb / accentRgb: 0 = leave original; non-zero (with optional ST_PAINT_ACTIVE bit 24 so
   pure black #000000 = 0x01000000 works!) paints the corresponding zone group. */
static void warrior_studio_paint(uint8_t *tex, uint32_t size, const uint8_t *mdl, uint32_t mdlSize,
                                 uint32_t hairRgb, uint32_t outfitRgb, uint32_t accentRgb) {
    static WcInfo in;
    int z, p, k, r, painted = 0;
    int domZone = -1, domWeight = -1;
    float domHue = 0.0f;

    if ((hairRgb == 0 && outfitRgb == 0 && accentRgb == 0) || tex == NULL || size < 0x40) {
        return;
    }
    wc_analyse(tex, size, mdl, mdlSize, &in);

    /* Pass 1: find the dominant chromatic outfit zone (largest non-skin/non-hair/non-outline zone)
       so outfitRgb paints the main Gi/armor family and accentRgb paints secondary chromatic details
       (sash, boots, undershirt, wristbands) + eligible neutral zones! */
    for (z = 0; z < in.zones; z++) {
        const WarriorZone *zn = &in.zn[z];
        if (zn->n <= 0) continue;
        if (zn->cls == 2 || zn->apart || (zn->flags & WC_HAIR)) continue;
        if (zn->face || zn->cls == 1 || (zn->flags & (WC_SKIN | WC_FACE | WC_EYES))) continue;
        if (zn->grey != 0) continue;
        if (st_zone_is_skin(zn)) continue;
        if (zn->n > domWeight) {
            float hs = 0.0f, sv = 0.0f, vv = 0.0f;
            warrior_hsv(zn->r / zn->n, zn->g / zn->n, zn->b / zn->n, &hs, &sv, &vv);
            domWeight = zn->n;
            domZone = z;
            domHue = hs;
        }
    }

    /* Pass 2: paint hair, dominant outfit family, and secondary/neutral accent zones */
    for (z = 0; z < in.zones; z++) {
        const WarriorZone *zn = &in.zn[z];
        uint32_t targetRgb = 0;
        uint32_t bgr;

        if (zn->n <= 0) continue;
        if (zn->cls == 2 || zn->apart || (zn->flags & WC_HAIR)) {
            targetRgb = hairRgb;
        } else if (zn->face || zn->cls == 1 || (zn->flags & (WC_SKIN | WC_FACE | WC_EYES))) {
            continue; /* keep face, eyes and skin 100% natural */
        } else if (zn->grey == 2) {
            continue; /* preserve black ink outlines */
        } else if (st_zone_is_skin(zn)) {
            continue; /* extra fallback skin guard (with h * 360.0f degrees) */
        } else if (zn->grey == 0) {
            if (domZone >= 0 && z != domZone && accentRgb != 0) {
                float zh = 0.0f, zs = 0.0f, zv = 0.0f;
                warrior_hsv(zn->r / zn->n, zn->g / zn->n, zn->b / zn->n, &zh, &zs, &zv);
                if (warrior_hue_gap(zh, domHue) > 26.0f) {
                    targetRgb = accentRgb;
                } else {
                    targetRgb = outfitRgb;
                }
            } else {
                targetRgb = outfitRgb;
            }
        } else if (zn->grey == 1) {
            targetRgb = accentRgb != 0 ? accentRgb : outfitRgb;
        }
        if (targetRgb == 0) {
            continue;
        }
        bgr = st_rgb_to_bgr(targetRgb);
        for (p = 0; p < in.pals; p++) {
            for (k = 0; k < 16; k++) {
                if (in.label[p][k] == z) {
                    warrior_paint(tex + in.at[p] + k * 4, zn, bgr);
                }
            }
        }
        for (r = 0; r < in.ramps; r++) {
            if (in.rampZone[r] != z) {
                continue;
            }
            for (k = 0; k < 256; k++) {
                uint8_t *e = tex + in.rampAt[r] + k * 4;
                uint8_t base[3], shade[3];
                int j;
                if ((e[0] | e[1] | e[2]) == 0) {
                    continue;
                }
                base[0] = (uint8_t)(zn->r / zn->n);
                base[1] = (uint8_t)(zn->g / zn->n);
                base[2] = (uint8_t)(zn->b / zn->n);
                for (j = 0; j < 3; j++) {
                    int sh = (int)base[j] - (int)e[j];
                    shade[j] = (uint8_t)(sh < 0 ? 0 : sh);
                }
                warrior_paint(base, zn, bgr);
                warrior_paint(shade, zn, bgr);
                for (j = 0; j < 3; j++) {
                    int v = (int)base[j] - (int)shade[j];
                    e[j] = (uint8_t)(v < 0 ? 0 : (v > 255 ? 255 : v));
                }
            }
        }
        painted++;
    }
    wp_shade_regen(tex, size);
    fprintf(stderr, "bt3: studio_paint: painted %d/%d zones (hair=#%06x[%d] outfit=#%06x[%d] accent=#%06x[%d])\n",
            painted, in.zones,
            hairRgb & 0xFFFFFFu, hairRgb != 0,
            outfitRgb & 0xFFFFFFu, outfitRgb != 0,
            accentRgb & 0xFFFFFFu, accentRgb != 0);
    fflush(stderr);
}

#ifdef DRAGONRAGE_BTBR
/* BTBR Beta 5 disc_open bridge: resolves BT3-numbered warrior builder requests (pzs3us1/<idx>.bin)
   directly out of PAK3BR1/3/4.AFS using BETA5.BIN ptinfo so Creation Studio warriors compile natively on BTBR! */
extern int Btbr_DecodePtinfo(int ptid, const uint8_t first4[4], const char *beta5Path, uint32_t **outToc, uint32_t *outCount);
extern int Btbr_ModelFile(int chara, int costume, int damaged);
extern int Btbr_AnimationFile(int chara, int costume);
extern int Btbr_CombatFile(int chara, int costume);
extern int Btbr_PortraitFile(int chara, int costume);
extern int Btbr_MemberFile(int chara, int side);
extern int Btbr_Partition(int id);
extern int Btbr_FileIndex(int id);

static uint32_t *sBtbrDiscToc[5];
static uint32_t sBtbrDiscCount[5];
static char sBtbrDiscRoot[256];

static FILE *btbr_disc_open_pzs3us1(const char *rootDir, int index0) {
    int id = index0 + 1;
    int ptid = 1, flid = index0;
    char afsPath[600], beta5Path[600];
    FILE *in, *mem;
    uint32_t base, sz;
    char part[512];
    long left;
    size_t k;

    /* Pure arithmetic Beta 5 mapping (zero recursive Port_FileSize calls inside fcache lock!) */
    if (id >= MODEL_FILE && id < MODEL_FILE + 253 * 10) {
        int c = (id - MODEL_FILE) / 10;
        int slot = (id - MODEL_FILE) % 10;
        int cbase = (c < 165) ? (c * 40 + (c >= 80 ? 10 : 0)) : ((c - 165) * 45);
        int stride = (c == 79) ? 10 : 8;
        ptid = (c < 165) ? 3 : 4;
        if (slot < 4) flid = cbase + slot;
        else if (slot < 8) flid = cbase + (slot - 4) + stride;
        else if (slot == 8) flid = cbase + stride * 2;
        else flid = cbase + stride * 2 + stride; /* combat / eff */
    } else if (id >= FACE_FILE && id < FACE_FILE + 253) {
        int c = id - FACE_FILE;
        ptid = (c < 165) ? 3 : 4;
        flid = (c < 165) ? (c * 40 + (c >= 80 ? 10 : 0) + ((c == 79) ? 40 : 32)) : ((c - 165) * 45 + 32);
    } else if (id >= DATA_FILE && id < DATA_FILE + 253 * 2) {
        int c = (id - DATA_FILE) / 2;
        int side = (id - DATA_FILE) % 2;
        if (c < 165) { ptid = 1; flid = 8 + c * 2 + side - 1; }
        else { ptid = 4; flid = (c - 165) * 45 + 40 + side; }
    } else {
        ptid = 1;
        flid = index0;
    }

    if (ptid < 0 || ptid > 4 || flid < 0) {
        return NULL;
    }
    if (strcmp(sBtbrDiscRoot, rootDir) != 0) {
        int i;
        for (i = 0; i < 5; i++) {
            free(sBtbrDiscToc[i]);
            sBtbrDiscToc[i] = NULL;
            sBtbrDiscCount[i] = 0;
        }
        snprintf(sBtbrDiscRoot, sizeof(sBtbrDiscRoot), "%s", rootDir);
    }
    snprintf(afsPath, sizeof(afsPath), "%s/disc/DATA/PAK3BR%d.AFS", rootDir, ptid);
    in = fopen(afsPath, "rb");
    if (in == NULL) {
        return NULL;
    }
    if (sBtbrDiscToc[ptid] == NULL) {
        uint8_t first4[4];
        if (fread(first4, 1, 4, in) != 4) {
            fclose(in);
            return NULL;
        }
        snprintf(beta5Path, sizeof(beta5Path), "%s/disc/BOOT/BETA5.BIN", rootDir);
        if (!Btbr_DecodePtinfo(ptid, first4, beta5Path, &sBtbrDiscToc[ptid], &sBtbrDiscCount[ptid])) {
            fclose(in);
            return NULL;
        }
    }
    if ((uint32_t)flid >= sBtbrDiscCount[ptid]) {
        fclose(in);
        return NULL;
    }
    base = sBtbrDiscToc[ptid][(size_t)flid * 2u + 0u];
    sz   = sBtbrDiscToc[ptid][(size_t)flid * 2u + 1u];
    if (sz == 0 || sz > 32u * 1024u * 1024u) {
        fclose(in);
        return NULL;
    }
    mem = fmemopen(NULL, (size_t)sz + 1, "w+");
    if (mem == NULL) {
        fclose(in);
        return NULL;
    }
    fseek(in, (long)base, SEEK_SET);
    for (left = (long)sz; mem != NULL && left > 0; left -= (long)k) {
        k = fread(part, 1, left < (long)sizeof(part) ? (size_t)left : sizeof(part), in);
        if (k == 0 || fwrite(part, 1, k, mem) != k) {
            fclose(mem);
            mem = NULL;
        }
    }
    fclose(in);
    if (mem != NULL) {
        fflush(mem);
        rewind(mem);
    }
    return mem;
}

static int btbr_fallback_file(const char *rootDir, int index0, char *outPath, size_t outSize) {
    char dir[600];
    struct stat st;
    FILE *src, *dst;
    char buf[4096];
    size_t n;

    snprintf(dir, sizeof(dir), "%s/modmgr/cache", rootDir);
    mkdir(dir, 0775);
    snprintf(outPath, outSize, "%s/btbr_fb_%05d.bin", dir, index0);
    if (stat(outPath, &st) == 0 && st.st_size > 0) {
        return 1;
    }
    src = btbr_disc_open_pzs3us1(rootDir, index0);
    if (src == NULL) {
        outPath[0] = '\0';
        return 0;
    }
    dst = fopen(outPath, "wb");
    if (dst == NULL) {
        fclose(src);
        outPath[0] = '\0';
        return 0;
    }
    while ((n = fread(buf, 1, sizeof(buf), src)) > 0) {
        fwrite(buf, 1, n, dst);
    }
    fclose(dst);
    fclose(src);
    return 1;
}
#endif

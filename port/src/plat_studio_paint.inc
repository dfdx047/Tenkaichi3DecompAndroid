/*
 * DragonRage Creation Studio — Native PS2 CLUT Recolor + BTBR Archive Bridge
 * Included by port/src/plat_mods.c (BT3 & BTBR) and bt4/port/src/plat_mods.c (BT4).
 *
 * Applies the exact same HSV hair / outfit / accent recoloring shown in the Creation Studio
 * 3D Preview directly into the compiled PS2 character .pak CLUT palettes (preserving skin
 * tones, face textures, and black ink outlines), then regenerates cel-shading ramps.
 */
#include <math.h>

static void st_rgb_to_hsv(float r, float g, float b, float *oh, float *os, float *ov) {
    float mx = r > g ? (r > b ? r : b) : (g > b ? g : b);
    float mn = r < g ? (r < b ? r : b) : (g < b ? g : b);
    float d = mx - mn;
    *ov = mx;
    *os = (mx > 1e-5f) ? (d / mx) : 0.0f;
    if (d <= 1e-5f) {
        *oh = 0.0f;
    } else if (mx == r) {
        float h = fmodf((g - b) / d, 6.0f);
        *oh = h < 0.0f ? (h + 6.0f) * 60.0f : h * 60.0f;
    } else if (mx == g) {
        *oh = ((b - r) / d + 2.0f) * 60.0f;
    } else {
        *oh = ((r - g) / d + 4.0f) * 60.0f;
    }
}

static void st_hsv_to_rgb(float h, float s, float v, uint8_t *or_, uint8_t *og, uint8_t *ob) {
    float c = v * s;
    float x = c * (1.0f - fabsf(fmodf(h / 60.0f, 2.0f) - 1.0f));
    float m = v - c;
    float r = 0, g = 0, b = 0;
    if (h < 60.0f)       { r = c; g = x; b = 0; }
    else if (h < 120.0f) { r = x; g = c; b = 0; }
    else if (h < 180.0f) { r = 0; g = c; b = x; }
    else if (h < 240.0f) { r = 0; g = x; b = c; }
    else if (h < 300.0f) { r = x; g = 0; b = c; }
    else                 { r = c; g = 0; b = x; }
    int ri = (int)((r + m) * 255.0f + 0.5f);
    int gi = (int)((g + m) * 255.0f + 0.5f);
    int bi = (int)((b + m) * 255.0f + 0.5f);
    *or_ = (uint8_t)(ri < 0 ? 0 : (ri > 255 ? 255 : ri));
    *og  = (uint8_t)(gi < 0 ? 0 : (gi > 255 ? 255 : gi));
    *ob  = (uint8_t)(bi < 0 ? 0 : (bi > 255 ? 255 : bi));
}

static int st_is_skin_tone(float h, float s, float v) {
    return (h >= 10.0f && h <= 44.0f) && (s >= 0.14f && s <= 0.62f) && (v >= 0.42f);
}

static float st_clampf(float v, float lo, float hi) {
    return v < lo ? lo : (v > hi ? hi : v);
}

/* Recolors CLUT palettes directly inside a character TexFile (part[11]) matching Studio 3D Preview.
   hairRgb / outfitRgb / accentRgb are 0x00RRGGBB (0 = leave original). */
static void warrior_studio_paint(uint8_t *tex, uint32_t size, const uint8_t *mdl, uint32_t mdlSize,
                                 uint32_t hairRgb, uint32_t outfitRgb, uint32_t accentRgb) {
    static WpRec recs[WP_MAX_RECS * 2];
    static WpTex ent[WP_MAX_TEX];
    uint32_t hairKey[32];
    int nrec = 0, nent = 0, hairs = 0, texCount, faceTex = -1, t;
    uint32_t paintedAt[WP_MAX_TEX];
    int paintedCount = 0;
    float hh = 0, hs = 0, hv = 0;
    float oh = 0, os = 0, ov = 0;
    float ah = 0, as = 0, av = 0;

    if ((hairRgb == 0 && outfitRgb == 0 && accentRgb == 0) || tex == NULL || size < 0x40) {
        return;
    }
    nent = wp_textures(tex, size, ent, WP_MAX_TEX);
    if (nent <= 0) {
        return;
    }
    if (mdl != NULL && mdlSize >= 0x90) {
        nrec = wp_records(mdl, mdlSize, recs, WP_MAX_RECS * 2);
        hairs = nrec > 0 ? wp_hair_textures(mdl, recs, nrec, hairKey, 32) : 0;
        faceTex = (int)mdl[0x4C];
        texCount = mdl[0x4F] <= (uint8_t)nent ? (int)mdl[0x4F] : nent;
    } else {
        texCount = nent;
    }

    if (hairRgb != 0) {
        st_rgb_to_hsv(((hairRgb >> 16) & 0xFF) / 255.0f, ((hairRgb >> 8) & 0xFF) / 255.0f, (hairRgb & 0xFF) / 255.0f, &hh, &hs, &hv);
    }
    if (outfitRgb != 0) {
        st_rgb_to_hsv(((outfitRgb >> 16) & 0xFF) / 255.0f, ((outfitRgb >> 8) & 0xFF) / 255.0f, (outfitRgb & 0xFF) / 255.0f, &oh, &os, &ov);
    }
    if (accentRgb != 0) {
        st_rgb_to_hsv(((accentRgb >> 16) & 0xFF) / 255.0f, ((accentRgb >> 8) & 0xFF) / 255.0f, (accentRgb & 0xFF) / 255.0f, &ah, &as, &av);
    }

    for (t = 0; t < texCount; t++) {
        uint32_t palOff, psm, ncol, i, k;
        int isFace, isHair, dup = 0;
        uint8_t *pal;

        if (ent[t].clutOfs == 0) {
            continue;
        }
        palOff = ent[t].clutOfs * 4u + 0x60u;
        psm = (uint32_t)((ent[t].tex0 >> 20) & 0x3Fu);
        ncol = (psm == 0x13) ? 256u : 16u;
        if (palOff + ncol * 4u > size) {
            continue;
        }
        /* Avoid painting the same shared CLUT twice */
        for (k = 0; k < (uint32_t)paintedCount; k++) {
            if (paintedAt[k] == palOff) {
                dup = 1;
                break;
            }
        }
        if (dup) {
            continue;
        }
        if (paintedCount < WP_MAX_TEX) {
            paintedAt[paintedCount++] = palOff;
        }

        isFace = (t == faceTex);
        isHair = (!isFace && hairs > 0 && wp_is_hair(hairKey, hairs, ent[t].tbpOfs | (ent[t].cbpOfs << 16)));
        if (isFace) {
            continue;
        }

        pal = tex + palOff;
        for (i = 0; i < ncol; i++) {
            uint8_t r = pal[i * 4 + 0], g = pal[i * 4 + 1], b = pal[i * 4 + 2], a = pal[i * 4 + 3];
            float h, s, v;
            if (a < 8) {
                continue;
            }
            st_rgb_to_hsv(r / 255.0f, g / 255.0f, b / 255.0f, &h, &s, &v);
            if (v < 0.08f) {
                continue; /* preserve ink outlines */
            }
            if (isHair) {
                if (hairRgb != 0) {
                    float nv = st_clampf(0.18f + v * (0.25f + hv * 0.85f), 0.08f, 1.0f);
                    float ns = st_clampf(hs * 0.85f + s * 0.15f, 0.0f, 1.0f);
                    st_hsv_to_rgb(hh, ns, nv, &pal[i * 4 + 0], &pal[i * 4 + 1], &pal[i * 4 + 2]);
                }
            } else {
                if (st_is_skin_tone(h, s, v)) {
                    continue; /* keep exposed skin natural */
                }
                if (s >= 0.22f && outfitRgb != 0) {
                    float nv = st_clampf(v * (0.45f + ov * 0.72f), 0.10f, 1.0f);
                    float ns = st_clampf(os * 0.80f + s * 0.25f, 0.0f, 1.0f);
                    st_hsv_to_rgb(oh, ns, nv, &pal[i * 4 + 0], &pal[i * 4 + 1], &pal[i * 4 + 2]);
                } else if (accentRgb != 0 && v >= 0.14f) {
                    float nv = st_clampf(v * (0.45f + av * 0.70f), 0.10f, 1.0f);
                    float ns = st_clampf(as * 0.75f, 0.0f, 1.0f);
                    st_hsv_to_rgb(ah, ns, nv, &pal[i * 4 + 0], &pal[i * 4 + 1], &pal[i * 4 + 2]);
                } else if (outfitRgb != 0 && v >= 0.20f) {
                    float nv = st_clampf(v * (0.50f + ov * 0.65f), 0.10f, 1.0f);
                    st_hsv_to_rgb(oh, os * 0.45f, nv, &pal[i * 4 + 0], &pal[i * 4 + 1], &pal[i * 4 + 2]);
                }
            }
        }
    }
    wp_shade_regen(tex, size);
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
    int btbrId = -1;
    int ptid, flid;
    char afsPath[600], beta5Path[600];
    FILE *in, *mem;
    uint32_t base, sz;
    char part[512];
    long left;
    size_t k;

    if (id >= MODEL_FILE && id < MODEL_FILE + 253 * 10) {
        int c = (id - MODEL_FILE) / 10;
        int slot = (id - MODEL_FILE) % 10;
        if (slot < 4) btbrId = Btbr_ModelFile(c, slot, 0);
        else if (slot < 8) btbrId = Btbr_ModelFile(c, slot - 4, 1);
        else if (slot == 8) btbrId = Btbr_AnimationFile(c, 0);
        else btbrId = Btbr_CombatFile(c, 0);
    } else if (id >= FACE_FILE && id < FACE_FILE + 253) {
        btbrId = Btbr_PortraitFile(id - FACE_FILE, 0);
    } else if (id >= DATA_FILE && id < DATA_FILE + 253 * 2) {
        int c = (id - DATA_FILE) / 2;
        int side = (id - DATA_FILE) % 2;
        btbrId = Btbr_MemberFile(c, side);
    } else {
        btbrId = id;
    }

    ptid = Btbr_Partition(btbrId);
    flid = Btbr_FileIndex(btbrId);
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
#endif

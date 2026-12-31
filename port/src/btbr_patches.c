// SPDX-License-Identifier: AGPL-3.0-or-later
// Copyright (c) 2026 DFD (dfdx047)
// Additional terms under AGPLv3 Section 7(b) apply to DFD (dfdx047) contributions; see NOTICE.

/*
 * DragonRage — DBSBT: Versão Brasileira (Beta 5 — MaxBound Studios)
 * Isolated native patch module linked exclusively into libbtbr.so (-DDRAGONRAGE_BTBR=1).
 *
 * All formulas below were verified directly against DBSBT_BETA_5.iso:
 *   - SLBR_220.78 @ 0x00104F80..0x00105110 (BOOT/BETA5.BIN LCG ptinfo decoder)
 *   - BOOT/DBSP.BIN @ 0x003BF298 (Bgm_Play)
 *   - BOOT/DBSP.BIN @ 0x003BFFC8..0x003C125C (PAK3BR3 / PAK3BR4 character, costume, anim, combat, portrait, voice, member)
 *   - BOOT/DBSP.BIN @ 0x003C1260..0x003C1380 (134 stage files across PAK3BR1)
 *   - BOOT/DBSP.BIN @ 0x003C03A0..0x003C0B50 (ChrGrid, StgGrid, ChrTbl_WrapCostume, ChrTbl_IsRelated)
 */
#include "btbr_patches.h"

#ifdef DRAGONRAGE_BTBR

#include <stdio.h>
#include <stdlib.h>
#include <string.h>

extern long Port_FileSize(const char *rel); /* plat_fcache.c */
extern size_t Port_FileReadAt(const char *rel, long offset, void *buf, size_t bytes);

static int sBtbrInitialized;
static BtbrTableLimits sBtbrLimits = {
    BTBR_MAX_CHARS,
    BTBR_MAX_STAGES,
    BTBR_MAX_BGM,
    BTBR_MAX_COSTUMES,
    BTBR_PATCH_TABLES | BTBR_PATCH_COSTUMES | BTBR_PATCH_MENUS_DRAGON,
};

static uint16_t sBtbrCostumes[BTBR_TARGET_MAX_CHARS];
static int sBtbrCostumesLoaded;

static uint32_t rd_u32(const uint8_t *p) {
    return (uint32_t)p[0] | ((uint32_t)p[1] << 8) | ((uint32_t)p[2] << 16) | ((uint32_t)p[3] << 24);
}

static uint16_t rd_u16(const uint8_t *p) {
    return (uint16_t)((uint16_t)p[0] | ((uint16_t)p[1] << 8));
}

/* Exact 32-bit LCG halfword XOR cipher from SLBR_220.78 @ 0x001050D8 */
static uint32_t btbr_lcg_xor_u16(uint8_t *buf, size_t byteLen, uint32_t seed) {
    size_t i;
    for (i = 0; i + 1 < byteLen; i += 2) {
        uint16_t v;
        seed = seed * 0x0019660Du + 0x3C6EF35Fu;
        v = (uint16_t)((uint16_t)buf[i] | ((uint16_t)buf[i + 1] << 8));
        v ^= (uint16_t)(seed >> 16);
        buf[i] = (uint8_t)(v & 0xFFu);
        buf[i + 1] = (uint8_t)(v >> 8);
    }
    return seed;
}

static int env_clamped(const char *name, int fallback, int minVal, int maxVal) {
    const char *raw = getenv(name);
    int v;
    if (raw == NULL || raw[0] == '\0') {
        return fallback;
    }
    v = (int)strtol(raw, NULL, 0);
    if (v < minVal) {
        return minVal;
    }
    if (v > maxVal) {
        return maxVal;
    }
    return v;
}

BTBR_API void Btbr_Init(void) {
    if (sBtbrInitialized) {
        return;
    }
    sBtbrInitialized = 1;

    sBtbrLimits.maxChars = env_clamped("BTBR_MAX_CHARS", BTBR_MAX_CHARS, 1, BTBR_TARGET_MAX_CHARS);
    sBtbrLimits.maxStages = env_clamped("BTBR_MAX_STAGES", BTBR_MAX_STAGES, 1, BTBR_TARGET_MAX_STAGES);
    sBtbrLimits.maxBgm = env_clamped("BTBR_MAX_BGM", BTBR_MAX_BGM, 1, BTBR_TARGET_MAX_BGM);
    sBtbrLimits.maxCostumes = env_clamped("BTBR_MAX_COSTUMES", BTBR_MAX_COSTUMES, 1, BTBR_TARGET_MAX_COSTUMES);
    sBtbrLimits.activePatchMask = (uint32_t)env_clamped(
        "BTBR_PATCH_MASK",
        (int)(BTBR_PATCH_TABLES | BTBR_PATCH_COSTUMES | BTBR_PATCH_MENUS_DRAGON),
        0,
        (int)BTBR_PATCH_ALL
    );

    fprintf(
        stderr,
        "btbr: %s | engine %s | limits chars=%d stages=%d bgm=%d costumes=%d mask=0x%x\n",
        BTBR_MOD_IDENTITY,
        BTBR_ENGINE_VERSION,
        sBtbrLimits.maxChars,
        sBtbrLimits.maxStages,
        sBtbrLimits.maxBgm,
        sBtbrLimits.maxCostumes,
        sBtbrLimits.activePatchMask
    );
}

BTBR_API int Btbr_IsActive(void) {
    return 1;
}

BTBR_API const char *Btbr_GetBuildTag(void) {
    return BTBR_MOD_IDENTITY " [" BTBR_ENGINE_VERSION "]";
}

BTBR_API void Btbr_GetTableLimits(BtbrTableLimits *out) {
    extern int Port_NetActive(void);
    extern int Port_NetSession(void);
    if (!sBtbrInitialized) {
        Btbr_Init();
    }
    if (out != NULL) {
        if (Port_NetActive() || Port_NetSession()) {
            /* Enforce canonical Beta 5 online limits (ignore external BTBR_MAX_* overrides during netplay). */
            out->maxChars = BTBR_MAX_CHARS;
            out->maxStages = BTBR_MAX_STAGES;
            out->maxBgm = BTBR_MAX_BGM;
            out->maxCostumes = BTBR_MAX_COSTUMES;
            out->activePatchMask = BTBR_PATCH_TABLES | BTBR_PATCH_COSTUMES | BTBR_PATCH_MENUS_DRAGON;
        } else {
            *out = sBtbrLimits;
        }
    }
}

/*
 * Decodes CRI ADXF ptinfo for PAK3BR<ptid>.AFS from BOOT/BETA5.BIN.
 * Populates *outToc with 2*count uint32_t pairs (byte_offset, byte_size).
 * Returns 1 on success, 0 on failure.
 */
BTBR_API int Btbr_DecodePtinfo(int ptid, const uint8_t first4[4], const char *beta5Path,
                               uint32_t **outToc, uint32_t *outCount) {
    FILE *fp;
    uint8_t header[0x100];
    uint8_t entry[16];
    uint32_t seed, seed2, off, sz, end, nfiles, i;
    uint16_t hdrScts;
    uint8_t *pt;
    uint32_t *toc;
    uint64_t curSct;

    if (ptid < 0 || ptid > 4 || first4 == NULL || beta5Path == NULL || outToc == NULL || outCount == NULL) {
        return 0;
    }
    *outToc = NULL;
    *outCount = 0;

    {
        extern FILE *Port_OpenSpan(const char *path, long *size);
        long b5sz = 0;
        fp = Port_OpenSpan(beta5Path, &b5sz);
    }
    if (fp == NULL) {
        return 0;
    }
    if (fread(header, 1, sizeof(header), fp) != sizeof(header)) {
        fclose(fp);
        return 0;
    }
    memcpy(entry, header + 0xB0 + ptid * 16, 16);
    seed = rd_u32(first4);
    seed2 = btbr_lcg_xor_u16(entry, 16, seed);
    off = rd_u32(entry + 0);
    sz = rd_u32(entry + 4);
    end = rd_u32(entry + 8);
    if (off + sz != end || sz < 0x11A || sz > (4u << 20)) {
        fclose(fp);
        return 0;
    }
    pt = (uint8_t *)malloc(sz);
    if (pt == NULL) {
        fclose(fp);
        return 0;
    }
    if (fseek(fp, (long)off, SEEK_SET) != 0 || fread(pt, 1, sz, fp) != sz) {
        free(pt);
        fclose(fp);
        return 0;
    }
    fclose(fp);

    btbr_lcg_xor_u16(pt, sz, seed2);
    nfiles = rd_u32(pt + 8);
    if (nfiles == 0 || nfiles > 0x100000u || 0x11Au + (size_t)nfiles * 2u > sz) {
        free(pt);
        return 0;
    }
    toc = (uint32_t *)malloc((size_t)nfiles * 8u);
    if (toc == NULL) {
        free(pt);
        return 0;
    }
    hdrScts = rd_u16(pt + 0x118);
    curSct = hdrScts;
    for (i = 0; i < nfiles; i++) {
        uint16_t scts = rd_u16(pt + 0x11A + i * 2u);
        toc[i * 2u + 0u] = (uint32_t)(curSct * 2048u);
        toc[i * 2u + 1u] = (uint32_t)scts * 2048u;
        curSct += scts;
    }
    free(pt);
    *outToc = toc;
    *outCount = nfiles;
    fprintf(stderr, "btbr: decoded BETA5.BIN ptinfo ptid=%d -> %u files (hdr=%u scts)\n",
            ptid, nfiles, (unsigned)hdrScts);
    return 1;
}

/* Helper: returns byte size of a file in PAK3BR<ptid> at 0-based index, or -1 if absent. */
static long btbr_part_file_size(int ptid, int flid) {
    char rel[64];
    if (ptid < 0 || ptid > 4 || flid < 0) {
        return -1;
    }
    snprintf(rel, sizeof(rel), "pak3br%d/%05d.bin", ptid, flid);
    return Port_FileSize(rel);
}

/* Non-dummy check matching BOOT/DBSP.BIN (`beq $2, 0x800` -> 2048-byte placeholder = empty). */
static int btbr_slot_present(int ptid, int flid) {
    return btbr_part_file_size(ptid, flid) > 2048;
}

/* Base slot index in PAK3BR3 (chars 0..160) or PAK3BR4 (chars 165..252). */
static int btbr_char_base(int chara, int *outPtid) {
    if (chara < 0 || chara >= BTBR_TARGET_MAX_CHARS) {
        *outPtid = 3;
        return 0;
    }
    if (chara < 165) {
        *outPtid = 3;
        /* Char 79 (0x4F) holds 10 costumes (50 slots: 3160..3209), shifting chars >= 81 by +10. */
        return chara * 40 + (chara >= 81 ? 10 : 0);
    }
    *outPtid = 4;
    return (chara - 165) * 45;
}

BTBR_API int Btbr_IsCharacter(int chara) {
    return chara >= 0 && chara < BTBR_TARGET_MAX_CHARS && (chara < 161 || chara >= 165);
}

BTBR_API int Btbr_Costumes(int chara) {
    if (chara < 0 || chara >= BTBR_TARGET_MAX_CHARS) {
        return 0;
    }
    if (!sBtbrCostumesLoaded) {
        uint8_t table[32768];
        long whole = Port_FileSize("pak3br1/00003.bin");
        if (whole >= 12) {
            size_t want = (size_t)whole < sizeof(table) ? (size_t)whole : sizeof(table);
            size_t got = Port_FileReadAt("pak3br1/00003.bin", 0, table, want);
            if (got >= 12) {
                uint32_t charaOff = rd_u32(table + 4) & ~3u;
                uint32_t itemOff = rd_u32(table + 8) & ~3u;
                int n = (itemOff > charaOff && itemOff <= got) ? (int)((itemOff - charaOff) / 60u) : 0;
                int i;
                if (n > BTBR_TARGET_MAX_CHARS) {
                    n = BTBR_TARGET_MAX_CHARS;
                }
                for (i = 0; i < n; i++) {
                    uint16_t c = rd_u16(table + charaOff + (size_t)i * 60u + 10u) & 0xFFu;
                    sBtbrCostumes[i] = c > BTBR_TARGET_MAX_COSTUMES ? BTBR_TARGET_MAX_COSTUMES : c;
                }
                sBtbrCostumesLoaded = 1;
            }
        }
    }
    return sBtbrCostumes[chara] ? (int)sBtbrCostumes[chara] : 1;
}

BTBR_API int Btbr_ModelFile(int chara, int costume, int damaged) {
    int ptid, base, stride, slot, fallback;
    if (chara < 0 || chara >= BTBR_TARGET_MAX_CHARS) {
        chara = 0;
    }
    if (costume < 0) {
        costume = 0;
    }
    base = btbr_char_base(chara, &ptid);
    stride = (chara == 79) ? 10 : 8;
    if (costume >= stride) {
        costume = 0;
    }
    slot = base + costume + (damaged ? stride : 0);
    if (damaged && !btbr_slot_present(ptid, slot)) {
        slot = base + costume;
    }
    if (!btbr_slot_present(ptid, slot)) {
        fallback = base;
        if (btbr_slot_present(ptid, fallback)) {
            slot = fallback;
        }
    }
    return (ptid == 4 ? BTBR_PT4_BASE_ID : BTBR_PT3_BASE_ID) + slot;
}

BTBR_API int Btbr_ModelCharacter(int fileId) {
    if (fileId >= BTBR_PT4_BASE_ID && fileId < BTBR_PT4_BASE_ID + 3960) {
        int idx = fileId - BTBR_PT4_BASE_ID;
        int c = 165 + idx / 45;
        return c < BTBR_TARGET_MAX_CHARS ? c : 0;
    }
    if (fileId >= BTBR_PT3_BASE_ID && fileId < BTBR_PT3_BASE_ID + 6450) {
        int idx = fileId - BTBR_PT3_BASE_ID;
        if (idx >= 3160 && idx < 3210) {
            return 79;
        }
        if (idx >= 3250) {
            int c = (idx - 10) / 40;
            return c < 165 ? c : 0;
        }
        return idx / 40;
    }
    if (fileId >= 0x590) {
        int c = (fileId - 0x590) / 10;
        if (c >= 0 && c < BTBR_TARGET_MAX_CHARS) {
            return c;
        }
    }
    return 0;
}

BTBR_API int Btbr_AnimationFile(int chara, int costume) {
    int ptid, base, grpOfs, maxCos, slot;
    if (chara < 0 || chara >= BTBR_TARGET_MAX_CHARS) {
        chara = 0;
    }
    base = btbr_char_base(chara, &ptid);
    grpOfs = (chara == 79) ? 20 : 16;
    maxCos = (chara == 79) ? 10 : 8;
    if (costume < 0 || costume >= maxCos) {
        costume = 0;
    }
    slot = base + grpOfs + costume;
    if (costume > 0 && !btbr_slot_present(ptid, slot)) {
        slot = base + grpOfs;
    }
    return (ptid == 4 ? BTBR_PT4_BASE_ID : BTBR_PT3_BASE_ID) + slot;
}

BTBR_API int Btbr_CombatFile(int chara, int costume) {
    int ptid, base, grpOfs, maxCos, slot;
    if (chara < 0 || chara >= BTBR_TARGET_MAX_CHARS) {
        chara = 0;
    }
    base = btbr_char_base(chara, &ptid);
    grpOfs = (chara == 79) ? 30 : 24;
    maxCos = (chara == 79) ? 10 : 8;
    if (costume < 0 || costume >= maxCos) {
        costume = 0;
    }
    slot = base + grpOfs + costume;
    if (costume > 0 && !btbr_slot_present(ptid, slot)) {
        slot = base + grpOfs;
    }
    return (ptid == 4 ? BTBR_PT4_BASE_ID : BTBR_PT3_BASE_ID) + slot;
}

BTBR_API int Btbr_PortraitFile(int chara, int costume) {
    int ptid, base, grpOfs, maxCos, slot;
    if (!Btbr_IsCharacter(chara)) {
        return 0x399; /* default "?" portrait in PAK3BR1 */
    }
    base = btbr_char_base(chara, &ptid);
    grpOfs = (chara == 79) ? 40 : 32;
    maxCos = (chara == 79) ? 10 : 8;
    if (costume < 0 || costume >= maxCos) {
        costume = 0;
    }
    slot = base + grpOfs + costume;
    if (costume > 0 && !btbr_slot_present(ptid, slot)) {
        slot = base + grpOfs;
    }
    if (!btbr_slot_present(ptid, slot)) {
        return 0x399;
    }
    return (ptid == 4 ? BTBR_PT4_BASE_ID : BTBR_PT3_BASE_ID) + slot;
}

BTBR_API int Btbr_VoiceBankFile(int chara, int jp) {
    (void)jp; /* Beta 5 uses PT-BR dubbed voice banks for both language slots */
    if (chara < 0 || chara >= BTBR_TARGET_MAX_CHARS) {
        return 0x659;
    }
    if (chara < 165) {
        /* Exact formula from BOOT/DBSP.BIN @ 0x003C02BC: 0xC7B - 0x622 = 0x659 (PAK3BR1[1624..1784]) */
        return 0x659 + chara;
    }
    {
        int slot = (chara - 165) * 45 + 42;
        if (btbr_slot_present(4, slot)) {
            return BTBR_PT4_BASE_ID + slot;
        }
        return 0x659; /* safe fallback if an extra slot has no voice bank */
    }
}

BTBR_API int Btbr_MemberFile(int chara, int side) {
    side = side ? 1 : 0;
    if (chara < 0 || chara >= BTBR_TARGET_MAX_CHARS) {
        return 8 + side;
    }
    if (chara < 165) {
        return 8 + chara * 2 + side;
    }
    {
        int slot = (chara - 165) * 45 + 40 + side;
        if (btbr_slot_present(4, slot)) {
            return BTBR_PT4_BASE_ID + slot;
        }
        return 8 + side;
    }
}

/* Exact stage mapping table from BOOT/DBSP.BIN @ 0x003C12E0..0x003C1380 */
BTBR_API int Btbr_StageFile(int kind, int stage) {
    static const int16_t kStageMap[4][4] = {
        { 0x0171, 0x0569, 0x039F, 0x03A5 }, /* 0: 1P stage model */
        { 0x0198, 0x0587, 0x03A1, 0x03A9 }, /* 1: 2P split stage model */
        { 0x014E, 0x05A5, 0x03A3, 0x03AD }, /* 2: stage sound bank */
        { 0x039D, 0x05C3, 0x03A5, 0x03B1 }, /* 3: stage preview/icon */
    };
    int bucket, id;
    if (kind < 0 || kind > 3) {
        kind = 0;
    }
    if (stage < 0) {
        stage = 0;
    }
    if (stage >= 0x4C) {
        /* Creation Studio / added external stage on BTBR Beta 5 (above native 0x00..0x4B) */
        if (kind == BTBR_STAGE_KIND_BANK) return 0x014E;
        if (kind == BTBR_STAGE_KIND_ICON) return 0x039D;
        return 0xD48 + 70000 + (stage - 0x4C);
    }
    bucket = (stage >= 0x26 ? 1 : 0) + (stage >= 0x45 ? 1 : 0) + (stage >= 0x47 ? 1 : 0);
    id = stage + (int)kStageMap[kind][bucket];
    /* Guard sound banks against stage PAKs (>700 KB) or missing files */
    if (kind == BTBR_STAGE_KIND_BANK) {
        long sz = btbr_part_file_size(1, id - 1);
        if (sz <= 2048 || sz > 700000) {
            return 0x014E; /* stage 0 sound bank fallback */
        }
    }
    /* Guard 2P split model fallback to 1P model if missing */
    if (kind == BTBR_STAGE_KIND_2P && btbr_part_file_size(1, id - 1) <= 2048) {
        id = stage + (int)kStageMap[BTBR_STAGE_KIND_1P][bucket];
    }
    /* Guard 1P stage model fallback to stage 0 if invalid/dummy */
    if (kind == BTBR_STAGE_KIND_1P && btbr_part_file_size(1, id - 1) <= 65536) {
        return 0x0171;
    }
    /* Guard stage icon fallback to stage 0 icon if missing */
    if (kind == BTBR_STAGE_KIND_ICON && btbr_part_file_size(1, id - 1) <= 2048) {
        return 0x039D;
    }
    return id;
}

/* Exact BGM mapper from BOOT/DBSP.BIN @ 0x003BF298 */
BTBR_API int Btbr_MusicFile(int rawBgmId) {
    int flid = rawBgmId;
    if (flid >= 0xD48 + 74000 && flid < 0xD48 + 74512) {
        return flid; /* Studio Addon stage custom BGM routed via pak3br2/ PortStages_Alias */
    }
    if (flid >= 0x10B16) {
        flid = rawBgmId - 0x1050E; /* 0x10B16 -> 0x608 (PAK3BR1[1543]) */
        if (flid >= 0x659) {       /* >= 1625 -> remapped to 974..980 (PAK3BR1[973..979]) */
            flid -= 0x28B;
        }
    }
    if (flid <= 0 || btbr_part_file_size(1, flid - 1) <= 2048) {
        return 0x608; /* track 0 safe fallback */
    }
    return flid;
}

/*
 * Remaps legacy BT3 PZS3US1 file IDs (voices, scene/ultimate/dragon objects,
 * and out-of-range legacy character file IDs) into Beta 5 PAK3BR1/3/4 IDs.
 * Verified against BOOT/DBSP.BIN @ 0x003C02BC (-0x622) and PAK3BR1[1785..1843] (0x06FA..0x0734).
 *
 * NOTE: Do NOT intercept 0x2F9..0x398 here! In Beta 5, PAK3BR1[0x2D9..0x32B] holds the 83
 * Story Mode episode images (0x2FA..0x32B are Sagas 4..7 including Dragon Ball Super).
 * All character portrait callers in libbtbr.so call Btbr_PortraitFile() directly.
 */
static int btbr_remap_id(int id) {
    if (id >= BTBR_PT3_BASE_ID) {
        return id;
    }
    if (id >= 0x735 && id < 0xBDA) {
        /* Legacy BT3 character model/anim/combat ID beyond PAK3BR1 end (0x0734) */
        int rel = id - 0x590;
        int chara = rel / 10;
        int sub = rel % 10;
        if (sub < 4) return Btbr_ModelFile(chara, sub, 0);
        if (sub < 8) return Btbr_ModelFile(chara, sub - 4, 1);
        if (sub == 8) return Btbr_AnimationFile(chara, 0);
        return Btbr_CombatFile(chara, 0);
    }
    if (id >= 0xBDA && id < 0xC7B) {
        /* Legacy BT3 JP voice bank -> PT-BR voice bank in PAK3BR1[1624..1784] */
        return Btbr_VoiceBankFile(id - 0xBDA, 0);
    }
    if (id >= 0xC7B && id < 0xD48) {
        /* Legacy BT3 EN voice banks (0xC7B..0xD1B) and all 44 scene/ultimate/dragon/transform
           extra models (0xD1C..0xD47, e.g. Dragon Fist 0xD1C, Shenlong 0xD3C, Dragon Balls 0xD46)
           shifted by -0x622 into PAK3BR1[1624..1828] (0x0659..0x0725). */
        return id - 0x622;
    }
    return id;
}

BTBR_API int Btbr_Partition(int id) {
    if (id >= 0x100000) {
        return 2; /* SKIN_FILE: Studio / Z Warriors Addon character routed via pak3br2/ -> Port_ModRedirect */
    }
    if ((id >= 0xD48 + 70000 && id < 0xD48 + 70512) || (id >= 0xD48 + 74000 && id < 0xD48 + 74512)) {
        return 2; /* PORT_ADDED_STAGE_FILE / custom BGM: Studio Addon stage routed via PortStages_Alias */
    }
    id = btbr_remap_id(id);
    if (id >= BTBR_PT4_BASE_ID) {
        return 4;
    }
    if (id >= BTBR_PT3_BASE_ID) {
        return 3;
    }
    if (id <= 0) {
        return 0;
    }
    if (id < 0xD48) {
        return 1;
    }
    return 2;
}

BTBR_API int Btbr_FileIndex(int id) {
    if (id >= 0x100000) {
        return id - 0xD48; /* SKIN_FILE index (id - US2_FIRST) for Port_ModRedirect */
    }
    if ((id >= 0xD48 + 70000 && id < 0xD48 + 70512) || (id >= 0xD48 + 74000 && id < 0xD48 + 74512)) {
        return id - 0xD48; /* PORT_ADDED_STAGE_FILE / custom BGM index for PortStages_Alias */
    }
    id = btbr_remap_id(id);
    if (id >= BTBR_PT4_BASE_ID) {
        return id - BTBR_PT4_BASE_ID;
    }
    if (id >= BTBR_PT3_BASE_ID) {
        return id - BTBR_PT3_BASE_ID;
    }
    if (id <= 0) {
        return 0;
    }
    if (id < 0xD48) {
        return id - 1;
    }
    return id - 0xD48;
}

BTBR_API int Btbr_StageSelectable(int id) {
    /* Exact BOOT/DBSP.BIN @ 0x003C0698: selectable iff id != 0x24 (locked) && id != 0x25 (empty) */
    return ((uint32_t)(id - 0x24) >= 2u) && (id >= 0 && id < BTBR_TARGET_MAX_STAGES);
}

/* Extension point 1: Character & Costume selection (253 slots, up to 10 costumes). */
BTBR_API int Btbr_HookSelectCharCostume(int charId, int costumeId, int *outCostumeId) {
    int maxCos;
    if (outCostumeId != NULL) {
        *outCostumeId = costumeId;
    }
    if ((sBtbrLimits.activePatchMask & BTBR_PATCH_COSTUMES) == 0u) {
        return 0;
    }
    if (!Btbr_IsCharacter(charId)) {
        return 0;
    }
    maxCos = Btbr_Costumes(charId);
    if (outCostumeId != NULL && (costumeId < 0 || costumeId >= maxCos)) {
        *outCostumeId = 0;
        return 1;
    }
    return 0;
}

/* Extension point 2: Per-frame battle hook (ready for combat mechanics port). */
BTBR_API void Btbr_HookBattleFrame(void *battleWork, uint32_t vblanks) {
    (void)battleWork;
    (void)vblanks;
}

/* Extension point 3: AI / Dodge / Portal events inside combat actions. */
BTBR_API int Btbr_HookAiDodgePortal(void *fighterCtx, int eventKind) {
    (void)fighterCtx;
    (void)eventKind;
    return 0;
}

/* Extension point 4: Beam clash / power struggle adjustments. */
BTBR_API int Btbr_HookBeamClash(void *clashCtx, int phase) {
    (void)clashCtx;
    (void)phase;
    return 0;
}

/* Extension point 5: Combat & cinematic camera adjustments. */
BTBR_API void Btbr_HookCameraUpdate(void *camCtx, int mode) {
    (void)camCtx;
    (void)mode;
}

/* Extension point 6: Menus & Dragon wish system. */
BTBR_API void Btbr_HookMenuDragon(int menuId, void *menuCtx) {
    (void)menuId;
    (void)menuCtx;
}

#else /* !DRAGONRAGE_BTBR: empty translation unit sentinel (zero symbols exported in libbt3.so). */
typedef int btbr_patches_unused_iso_c_sentinel;
#endif /* DRAGONRAGE_BTBR */

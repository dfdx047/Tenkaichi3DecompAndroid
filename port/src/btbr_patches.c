/*
 * DragonRage — DBSBT: Versão Brasileira (Beta 5 — MaxBound Studios)
 * Isolated native patch module linked exclusively into libbtbr.so (-DDRAGONRAGE_BTBR=1).
 */
#include "btbr_patches.h"

#ifdef DRAGONRAGE_BTBR

#include <stdio.h>
#include <stdlib.h>
#include <string.h>

static int sBtbrInitialized;
static BtbrTableLimits sBtbrLimits = {
    BTBR_MAX_CHARS,
    BTBR_MAX_STAGES,
    BTBR_MAX_BGM,
    BTBR_MAX_COSTUMES,
    BTBR_PATCH_NONE,
};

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
    sBtbrLimits.activePatchMask = (uint32_t)env_clamped("BTBR_PATCH_MASK", (int)BTBR_PATCH_NONE, 0, (int)BTBR_PATCH_ALL);

    fprintf(
        stderr,
        "btbr: %s | engine %s | limits chars=%d/%d stages=%d/%d bgm=%d/%d costumes=%d/%d mask=0x%x\n",
        BTBR_MOD_IDENTITY,
        BTBR_ENGINE_VERSION,
        sBtbrLimits.maxChars, BTBR_TARGET_MAX_CHARS,
        sBtbrLimits.maxStages, BTBR_TARGET_MAX_STAGES,
        sBtbrLimits.maxBgm, BTBR_TARGET_MAX_BGM,
        sBtbrLimits.maxCostumes, BTBR_TARGET_MAX_COSTUMES,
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
    if (!sBtbrInitialized) {
        Btbr_Init();
    }
    if (out != NULL) {
        *out = sBtbrLimits;
    }
}

/* Extension point 1: Character & Costume selection (ready for >230 chars and up to 10 costumes). */
BTBR_API int Btbr_HookSelectCharCostume(int charId, int costumeId, int *outCostumeId) {
    if (outCostumeId != NULL) {
        *outCostumeId = costumeId;
    }
    if ((sBtbrLimits.activePatchMask & BTBR_PATCH_COSTUMES) == 0u) {
        return 0;
    }
    if (charId < 0 || charId >= sBtbrLimits.maxChars) {
        return 0;
    }
    if (outCostumeId != NULL && costumeId >= sBtbrLimits.maxCostumes) {
        *outCostumeId = sBtbrLimits.maxCostumes - 1;
        return 1;
    }
    return 0;
}

/* Extension point 2: Per-frame battle hook (AI, dodge/Z-Counter, portals, custom state). */
BTBR_API void Btbr_HookBattleFrame(void *battleWork, uint32_t vblanks) {
    (void)battleWork;
    (void)vblanks;
    if ((sBtbrLimits.activePatchMask & BTBR_PATCH_AI_DODGE) == 0u) {
        return;
    }
    /* Beta 5 combat hooks will be ported here after tools/btbr_elf_diff.py audit. */
}

/* Extension point 3: AI / Dodge / Portal events inside combat actions. */
BTBR_API int Btbr_HookAiDodgePortal(void *fighterCtx, int eventKind) {
    (void)fighterCtx;
    (void)eventKind;
    if ((sBtbrLimits.activePatchMask & BTBR_PATCH_AI_DODGE) == 0u) {
        return 0;
    }
    return 0;
}

/* Extension point 4: Beam clash / power struggle adjustments. */
BTBR_API int Btbr_HookBeamClash(void *clashCtx, int phase) {
    (void)clashCtx;
    (void)phase;
    if ((sBtbrLimits.activePatchMask & BTBR_PATCH_BEAM_CLASH) == 0u) {
        return 0;
    }
    return 0;
}

/* Extension point 5: Combat & cinematic camera adjustments. */
BTBR_API void Btbr_HookCameraUpdate(void *camCtx, int mode) {
    (void)camCtx;
    (void)mode;
    if ((sBtbrLimits.activePatchMask & BTBR_PATCH_CAMERA) == 0u) {
        return;
    }
}

/* Extension point 6: Menus & Dragon wish system (Shenron / Porunga / Super Shenron). */
BTBR_API void Btbr_HookMenuDragon(int menuId, void *menuCtx) {
    (void)menuId;
    (void)menuCtx;
    if ((sBtbrLimits.activePatchMask & BTBR_PATCH_MENUS_DRAGON) == 0u) {
        return;
    }
}

#else /* !DRAGONRAGE_BTBR: empty translation unit sentinel (zero symbols exported in libbt3.so). */
typedef int btbr_patches_unused_iso_c_sentinel;
#endif /* DRAGONRAGE_BTBR */

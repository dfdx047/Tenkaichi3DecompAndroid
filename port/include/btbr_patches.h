/*
 * DragonRage — DBSBT: Versão Brasileira (Beta 5 — MaxBound Studios)
 * Modular C patch & extension layer for the isolated native engine (libbtbr.so).
 *
 * ZERO-REGRESSION GUARANTEE:
 *   When DRAGONRAGE_BTBR is NOT defined (standard libbt3.so and PC builds),
 *   every hook expands to a compile-time no-op so BT3 determinism, rollback
 *   state layout, and Online/CrossPlay remain 100% untouched.
 *
 * Table limit constants default to safe BT3 baselines until the exact Beta 5
 * ISO ELF/AFS audit (tools/btbr_elf_diff.py) confirms the real table sizes.
 */
#ifndef DRAGONRAGE_BTBR_PATCHES_H
#define DRAGONRAGE_BTBR_PATCHES_H

#include <stdint.h>

#ifdef __cplusplus
extern "C" {
#endif

#define BTBR_ENGINE_VERSION      "0.1.0-prep"
#define BTBR_MOD_IDENTITY        "DBSBT: Versao Brasileira (Beta 5 - MaxBound Studios)"

/* Target capacities announced for Beta 5 (>230 chars, >69 stages, >80 BGMs, up to 10 costumes). */
#define BTBR_TARGET_MAX_CHARS    256
#define BTBR_TARGET_MAX_STAGES   96
#define BTBR_TARGET_MAX_BGM      128
#define BTBR_TARGET_MAX_COSTUMES 10

/* Safe compile-time defaults (BT3 baseline until Beta 5 ELF/AFS diff is ported). */
#ifndef BTBR_MAX_CHARS
#define BTBR_MAX_CHARS           161
#endif
#ifndef BTBR_MAX_STAGES
#define BTBR_MAX_STAGES          36
#endif
#ifndef BTBR_MAX_BGM
#define BTBR_MAX_BGM             80
#endif
#ifndef BTBR_MAX_COSTUMES
#define BTBR_MAX_COSTUMES        8
#endif

/* Bitmask of modular patch subsystems (enabled incrementally as Beta 5 hooks are ported). */
typedef enum BtbrPatchMask {
    BTBR_PATCH_NONE         = 0u,
    BTBR_PATCH_TABLES       = 1u << 0, /* Expanded char/stage/BGM/costume tables */
    BTBR_PATCH_COSTUMES     = 1u << 1, /* Up to 10 costumes per character */
    BTBR_PATCH_AI_DODGE     = 1u << 2, /* Combat AI, Z-Counter/dodge & portals */
    BTBR_PATCH_BEAM_CLASH   = 1u << 3, /* Beam struggle / clash mechanics */
    BTBR_PATCH_CAMERA       = 1u << 4, /* Battle/cinematic camera adjustments */
    BTBR_PATCH_MENUS_DRAGON = 1u << 5, /* Menus, dragon wish & UI hooks */
    BTBR_PATCH_ALL          = 0x3Fu
} BtbrPatchMask;

typedef struct BtbrTableLimits {
    int maxChars;
    int maxStages;
    int maxBgm;
    int maxCostumes;
    uint32_t activePatchMask;
} BtbrTableLimits;

#ifdef DRAGONRAGE_BTBR

#if defined(__GNUC__) || defined(__clang__)
#define BTBR_API __attribute__((visibility("default")))
#else
#define BTBR_API
#endif

/* Lifecycle & diagnostics */
BTBR_API void Btbr_Init(void);
BTBR_API int Btbr_IsActive(void);
BTBR_API const char *Btbr_GetBuildTag(void);
BTBR_API void Btbr_GetTableLimits(BtbrTableLimits *out);

/* Extension points ready to host the C port of Beta 5 MIPS hooks */
BTBR_API int Btbr_HookSelectCharCostume(int charId, int costumeId, int *outCostumeId);
BTBR_API void Btbr_HookBattleFrame(void *battleWork, uint32_t vblanks);
BTBR_API int Btbr_HookAiDodgePortal(void *fighterCtx, int eventKind);
BTBR_API int Btbr_HookBeamClash(void *clashCtx, int phase);
BTBR_API void Btbr_HookCameraUpdate(void *camCtx, int mode);
BTBR_API void Btbr_HookMenuDragon(int menuId, void *menuCtx);

#else /* !DRAGONRAGE_BTBR: compiled completely out of libbt3.so */

#define Btbr_Init()                                    do { } while (0)
#define Btbr_IsActive()                                (0)
#define Btbr_GetBuildTag()                             ("disabled")
#define Btbr_GetTableLimits(out)                       do { (void)(out); } while (0)
#define Btbr_HookSelectCharCostume(c, k, out)          (0)
#define Btbr_HookBattleFrame(work, vb)                 do { (void)(work); (void)(vb); } while (0)
#define Btbr_HookAiDodgePortal(ctx, kind)              (0)
#define Btbr_HookBeamClash(ctx, phase)                 (0)
#define Btbr_HookCameraUpdate(ctx, mode)               do { (void)(ctx); (void)(mode); } while (0)
#define Btbr_HookMenuDragon(menuId, ctx)               do { (void)(menuId); (void)(ctx); } while (0)

#endif /* DRAGONRAGE_BTBR */

#ifdef __cplusplus
}
#endif

#endif /* DRAGONRAGE_BTBR_PATCHES_H */

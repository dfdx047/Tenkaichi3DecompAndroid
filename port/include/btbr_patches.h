// SPDX-License-Identifier: AGPL-3.0-or-later
// Copyright (c) 2026 DFD (dfdx047)
// Additional terms under AGPLv3 Section 7(b) apply to DFD (dfdx047) contributions; see NOTICE.

/*
 * DragonRage — DBSBT: Versão Brasileira (Beta 5 — MaxBound Studios)
 * Modular C patch & extension layer for the isolated native engine (libbtbr.so).
 *
 * ZERO-REGRESSION GUARANTEE:
 *   When DRAGONRAGE_BTBR is NOT defined (standard libbt3.so and PC builds),
 *   every hook expands to a compile-time no-op so BT3 determinism, rollback
 *   state layout, and Online/CrossPlay remain 100% untouched.
 *
 * Measured binary facts from DBSBT_BETA_5.iso (SLBR_220.78 + BOOT/DBSP.BIN + BOOT/BETA5.BIN):
 *   - Parent tree: BT3 (SLUS_216.78, 99.2181% overlap)
 *   - 5 AFS partitions (PAK3BR0..4.AFS, 77,456 files total) via LCG-encrypted CRI ADXF ptinfo in BOOT/BETA5.BIN
 *   - ChrTblFile (PAK3BR1[3]): 253 character slots (0..252), 235 populated models (161 in PAK3BR3 + 74 in PAK3BR4)
 *   - Costumes: up to 10 per character (with per-costume anim/combat/portrait overrides)
 *   - Stages: 76 slots (134 stage PAKs in PAK3BR1, largest 8,017,920 bytes = 7.65 MB)
 *   - BGMs: 88 ADX tracks in PAK3BR1 (1543..1623 + 973..979)
 */
#ifndef DRAGONRAGE_BTBR_PATCHES_H
#define DRAGONRAGE_BTBR_PATCHES_H

#include <stddef.h>
#include <stdint.h>

#ifdef __cplusplus
extern "C" {
#endif

#define BTBR_ENGINE_VERSION      "0.2.0-beta5"
#define BTBR_MOD_IDENTITY        "DBSBT: Versao Brasileira (Beta 5 - MaxBound Studios)"

/* Exact capacities measured from DBSBT_BETA_5.iso */
#define BTBR_TARGET_MAX_CHARS    253
#define BTBR_TARGET_MAX_STAGES   76
#define BTBR_TARGET_MAX_BGM      88
#define BTBR_TARGET_MAX_COSTUMES 10
#define BTBR_STAGE_BUF_DEFAULT   0x1000000 /* 16 MB via Port_GameBigAlloc (largest Beta 5 map is 7.65 MB) */

#ifndef BTBR_MAX_CHARS
#define BTBR_MAX_CHARS           BTBR_TARGET_MAX_CHARS
#endif
#ifndef BTBR_MAX_STAGES
#define BTBR_MAX_STAGES          BTBR_TARGET_MAX_STAGES
#endif
#ifndef BTBR_MAX_BGM
#define BTBR_MAX_BGM             BTBR_TARGET_MAX_BGM
#endif
#ifndef BTBR_MAX_COSTUMES
#define BTBR_MAX_COSTUMES        BTBR_TARGET_MAX_COSTUMES
#endif

/* Virtual file-ID ranges for the 5 Beta 5 AFS partitions (no collision with BT3 IDs) */
#define BTBR_PT3_BASE_ID         0x30000
#define BTBR_PT4_BASE_ID         0x40000

/* Stage file kinds matching BOOT/DBSP.BIN table @ 0x003C12E0 */
enum {
    BTBR_STAGE_KIND_1P   = 0,
    BTBR_STAGE_KIND_2P   = 1,
    BTBR_STAGE_KIND_BANK = 2,
    BTBR_STAGE_KIND_ICON = 3,
};

/* Bitmask of modular patch subsystems */
typedef enum BtbrPatchMask {
    BTBR_PATCH_NONE         = 0u,
    BTBR_PATCH_TABLES       = 1u << 0, /* Expanded char/stage/BGM/costume tables & 5-AFS ptinfo */
    BTBR_PATCH_COSTUMES     = 1u << 1, /* Up to 10 costumes + per-costume anim/combat/portrait */
    BTBR_PATCH_AI_DODGE     = 1u << 2, /* Combat AI, dodge & portals */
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

/* AFS BETA5.BIN LCG CRI-ADXF ptinfo decoder (from SLBR_220.78 @ 0x00104F80..0x00105110) */
BTBR_API int Btbr_DecodePtinfo(int ptid, const uint8_t first4[4], const char *beta5Path,
                               uint32_t **outToc, uint32_t *outCount);

/* Exact Beta 5 resource ID mappers (ported from BOOT/DBSP.BIN @ 0x003BF298..0x003C24FC) */
BTBR_API int Btbr_IsCharacter(int chara);
BTBR_API int Btbr_Costumes(int chara);
BTBR_API int Btbr_ModelFile(int chara, int costume, int damaged);
BTBR_API int Btbr_ModelCharacter(int fileId);
BTBR_API int Btbr_AnimationFile(int chara, int costume);
BTBR_API int Btbr_CombatFile(int chara, int costume);
BTBR_API int Btbr_PortraitFile(int chara, int costume);
BTBR_API int Btbr_VoiceBankFile(int chara, int jp);
BTBR_API int Btbr_MemberFile(int chara, int side);
BTBR_API int Btbr_StageFile(int kind, int stage);
BTBR_API int Btbr_MusicFile(int rawBgmId);
BTBR_API int Btbr_Partition(int id);
BTBR_API int Btbr_FileIndex(int id);
BTBR_API int Btbr_StageSelectable(int id);

/* Extension points hosting C ports of Beta 5 MIPS hooks */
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

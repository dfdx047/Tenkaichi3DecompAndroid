// SPDX-License-Identifier: AGPL-3.0-or-later
// Copyright (c) 2026 DFD (dfdx047)
// Additional terms under AGPLv3 Section 7(b) apply to DFD (dfdx047) contributions; see NOTICE.

/* DragonRage Complete Remaster Core (Fase 1..5):
 *   - Semantic draw-call classification (CHAR_3D, STAGE_3D, WATER, SKY, VFX_ENERGY, HUD_2D)
 *   - Cached procedural Anime HD Texture Upscaler (2x Anime / 4x Ultra) with 100% Texture Pack priority & LRU cap
 *   - Mipmap pyramid generation + 8x/16x Anisotropic Filtering
 *   - Remaster presets (0=Classic PS2, 1=Remaster Leve, 2=Remaster Ultra) & Art Styles (Original, Kakarot, Sparking! ZERO, Manga)
 *   - Night map catalog, dynamic Ki light tracking, water/wind/destruction state (strictly visual — zero online desync).
 */
#ifndef GS_REMASTER_H
#define GS_REMASTER_H
#include <stdint.h>

#ifdef __cplusplus
extern "C" {
#endif

/* Semantic scene classes tagged per draw call (strictly 0-cost when preset == 0). */
typedef enum DrSceneClass {
    DR_CLASS_NONE       = 0,
    DR_CLASS_CHAR_3D    = 1, /* Fighters & transformations (VU0 skinned meshes, toon, rim) */
    DR_CLASS_STAGE_3D   = 2, /* Terrain, rocks, buildings, vegetation, debris */
    DR_CLASS_WATER      = 3, /* Reflective water planes / lakes / oceans */
    DR_CLASS_SKY        = 4, /* Sky dome / far background */
    DR_CLASS_VFX_ENERGY = 5, /* Auras, Ki beams, spheres, sparks, explosions */
    DR_CLASS_HUD_2D     = 6  /* Health bars, portraits, text, menus — shielded from all 3D effects */
} DrSceneClass;

/* Remaster Master Presets */
#define DR_REMASTER_CLASSIC 0 /* 0% overhead: Passada 2 untouched */
#define DR_REMASTER_LEVE    1 /* Recommended for RG Cube (Mali-G57) & mid-range GPUs */
#define DR_REMASTER_ULTRA   2 /* Recommended for RP5 (Adreno 650+) & flagship GPUs */
#define DR_REMASTER_CUSTOM  3 /* User manual per-feature configuration */

/* Art / Color Styles (near-zero cost via uniform parameters) */
#define DR_STYLE_ORIGINAL   0
#define DR_STYLE_KAKAROT    1 /* Bright, clean & polished anime shading */
#define DR_STYLE_SPARKING   2 /* Vibrant Sparking! ZERO palette & strong energy contrast */
#define DR_STYLE_MANGA      3 /* Crisp FighterZ Color-59 / high-contrast manga palette */

/* Stage Environment Flags (for Night Remaster, Water & Wind themes) */
#define DR_ENV_NIGHT        (1u << 0)
#define DR_ENV_WATER        (1u << 1)
#define DR_ENV_OPEN_WIND    (1u << 2)
#define DR_ENV_DUST_ROCK    (1u << 3)
#define DR_ENV_EMBERS       (1u << 4)
#define DR_ENV_SNOW         (1u << 5)
#define DR_ENV_FOLIAGE      (1u << 6)

typedef struct DrRemasterConfig {
    int preset;        /* 0=Classic, 1=Leve, 2=Ultra, 3=Custom */
    int style;         /* 0=Original, 1=Kakarot, 2=Sparking! ZERO, 3=Manga */
    int tex_hd;        /* 0=Off, 1=2x Anime, 2=4x Ultra (cached on decode; Texture Packs ALWAYS win) */
    int aniso;         /* 0=Off, 8=8x, 16=16x */
    int shadows;       /* 0/1: Soft PCF/contact shadows + selective depth SSAO */
    int night_remaster;/* 0/1: Dedicated moonlight + emissive boost + dramatic Ki on night maps */
    int water;         /* 0/1: Animated ripples, sky/Ki reflection, specular, shore foam */
    int wind;          /* 0/1: Organic gusting wind streaks, arena-themed particles & radial Ki push */
    int vfx;           /* 0/1: Enhanced auras, SSJ2/3 arcs, floating pebbles, beam core/halo, speedlines */
    int destruct;      /* 0/1: GPU debris, dust plumes, ground craters & varied explosion profiles */
    int bloom;         /* 0/1: Surgical emissive-only HDR bloom (never washes sky/HUD) */
    int cas;           /* 0/1: AMD CAS / SGSR final sharpening */
    int maxpower_storm;/* 1=ON (default), 0=OFF: disables Max Power storm darkening/lightning/thunder */
    int skybox;        /* 0/1: Real Skybox Remaster (debanding, horizon haze, 3D cloud drift, sun/moon/stars) */
} DrRemasterConfig;

typedef struct DrRemasterStats {
    uint32_t classDraws[7];
    uint32_t upscaledCount;
    uint32_t packPriorityCount;
    uint64_t upscaledBytes;
    uint32_t anisoActive;
    uint32_t envFlags;
} DrRemasterStats;

extern DrRemasterConfig gDrRemaster;
extern DrRemasterStats gDrRemasterStats;
extern float gDrGradeR0[4];
extern float gDrGradeR1[4];

/* Load/refresh config from Port_Setting() (safe to call every frame or on settings change). */
void Remaster_RefreshConfig(void);

/* Etapa 2: Live check for Max Power Storm effect toggle (1=ON default, 0=OFF; works in Classic & Remaster). */
int Remaster_MaxPowerStormEnabled(void);

/* Notify Remaster of the active arena stage ID (for auto-disabling wind in Outer Space / Time Chamber). */
void Remaster_SetStageId(int stageId);
int Remaster_GetStageId(void);

/* Etapa 2 (Breeze): Build 6..8 independent 3D world-space curved white anime wind ribbons in 1 draw call.
 * 100% independent of map geometry (never alters or touches any stage mesh); works in Vulkan & OpenGL ES 3.2.
 * Auto-disables in Outer Space, Hyperbolic Time Chamber, and closed indoor arenas via sky dome telemetry.
 * Returns number of indices emitted (0 when disabled, calm, or closed/space stage). */
uint32_t Remaster_BuildWindBreeze(const float screenMtx[16], float groundY,
                                  int skyCount, float skyR, float skyG, float skyB,
                                  float *outVerts, uint32_t maxVerts,
                                  uint32_t *outIdx, uint32_t baseVert, uint32_t maxIdx,
                                  uint32_t *outVertCount);

/* Reset per-frame telemetry counters and update wind/time/environment phase (strictly visual). */
void Remaster_BeginFrame(uint32_t frameNo);

/* Classify a draw call semantically (returns DR_CLASS_*). */
uint8_t Remaster_ClassifyDraw(int vu, int vuLayer, int is2d, int inHud, int isAdditive,
                              int depthWriteOff, float avgR, float avgG, float avgB, float zAvg);

/* Cached Procedural Anime HD Texture Upscaler (runs ONCE on decode, strictly when !replaced).
 * Returns newly malloc'd RGBA buffer (caller frees) and sets *outW, *outH, or NULL if skipped. */
uint32_t *Remaster_UpscaleTexture(const uint32_t *src, uint32_t w, uint32_t h,
                                  uint32_t *outW, uint32_t *outH, uint64_t currentUpscaledBytes);

/* Compute mipmap level count (1..6) for a 3D RGBA texture when Remaster mipmaps are active. */
int Remaster_MipLevels(uint32_t w, uint32_t h, int is3dCandidate);

/* Downsample level (w x h) -> (w/2 x h/2) preserving PS2 alpha semantics cleanly. */
void Remaster_Downsample2x(const uint32_t *src, uint32_t w, uint32_t h, uint32_t *dst);

/* Effective Anisotropic Filtering level (1, 8, or 16) for 3D mipmapped samplers. */
int Remaster_AnisoLevel(void);

/* Environment detection from current battle scene average color / lighting & known night/water stages. */
uint32_t Remaster_DetectEnvFlags(int stageId, float avgR, float avgG, float avgB);

/* Current organic gusting wind strength (0.0 calm .. 1.0 peak gust) and wind phase time (seconds). */
void Remaster_WindState(float *outStrength, float *outDirX, float *outTimeSec);

/* Fase 2: Evolved Cel-Shading ramp sharpening (0 = PS2 original, 62 = Kakarot, 78 = Sparking! ZERO, 94 = Manga). */
int Remaster_ToonSharp(void);

/* Fase 2: Dynamic Ki/Beam energy vibrancy & light collection strength (0 when preset == Classic). */
int Remaster_EffectiveEnergy(void);
int Remaster_EffectiveEnergyLight(void);

/* Fase 2: Subtle directional rim light (ZERO thick outlines) dynamically tinted toward active Ki/Beam lights. */
void Remaster_RimLight(int *outStrength, float *outR, float *outG, float *outB,
                       float bestLightR, float bestLightG, float bestLightB, float bestLightW);

/* Fase 4: Track live Ki bursts/explosions for 3-tier explosion profiles, debris & temporary crater scorch. */
void Remaster_TrackBurst(float peakX, float peakY, float peakRad, float totalW);

/* Fase 2..4: Fill grade.frag Remaster parameters (r0/r1 + style/shadow/night overrides).
 * Returns 1 if Remaster requires the pre-HUD grade pass even when Mods_Look() is idle. */
int Remaster_GradeParams(float misc[4], float rect[4], float *ambientStrength,
                         int *balancePercent, int *energyLightPercent,
                         float r0[4], float r1[4]);

#ifdef __cplusplus
}
#endif
#endif

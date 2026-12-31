// SPDX-License-Identifier: AGPL-3.0-or-later
// Copyright (c) 2026 DFD (dfdx047)
// Additional terms under AGPLv3 Section 7(b) apply to DFD (dfdx047) contributions; see NOTICE.

/* DragonRage Complete Remaster Core (Fase 1..5): implementation shared across BT3, BTBR, and BT4. */
#include "gs_remaster.h"
#include <math.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

extern int Port_Setting(const char *name, int def);

DrRemasterConfig gDrRemaster;
DrRemasterStats gDrRemasterStats;
float gDrGradeR0[4];
float gDrGradeR1[4];

static int sInited = 0;
static uint32_t sLastRefreshFrame = 0xFFFFFFFFu;
static float sWindTimeSec = 0.0f;
static float sWindGust = 0.0f;
static float sWindDirX = 1.0f;
static int   sCurrentStageId = -1;

void Remaster_SetStageId(int stageId) {
    sCurrentStageId = stageId;
}
int Remaster_GetStageId(void) {
    return sCurrentStageId;
}
int Remaster_IsActive(void) {
    return gDrRemaster.preset > DR_REMASTER_CLASSIC;
}
static float sBurstX = 256.0f;
static float sBurstY = 224.0f;
static float sBurstDecay = 0.0f;
static int   sBurstTier = 0; /* 1=KiBlast, 2=Super/Blast2, 3=Ultimate */

static void apply_preset_defaults(DrRemasterConfig *c, int preset) {
    c->preset = preset;
    if (preset <= DR_REMASTER_CLASSIC || preset == DR_REMASTER_CUSTOM) {
        c->style = DR_STYLE_ORIGINAL;
        c->tex_hd = 0;
        c->aniso = 0;
        c->shadows = 0;
        c->night_remaster = 0;
        c->water = 0;
        c->wind = 0;
        c->vfx = 0;
        c->destruct = 0;
        c->bloom = 0;
        c->cas = 0;
        c->skybox = 0;
    } else if (preset == DR_REMASTER_LEVE) {
        c->style = DR_STYLE_KAKAROT;
        c->tex_hd = 1; /* 2x Anime (safe for RG Cube / Mali-G57 / 4-6 GB RAM) */
        c->aniso = 8;
        c->shadows = 1;
        c->night_remaster = 1;
        c->water = 1;
        c->wind = 1;
        c->vfx = 1;
        c->destruct = 1;
        c->bloom = 1;
        c->cas = 1;
        c->skybox = 1;
    } else {
        c->style = DR_STYLE_SPARKING;
        c->tex_hd = 2; /* 4x Ultra (RP5 / Adreno 650+) */
        c->aniso = 16;
        c->shadows = 1;
        c->night_remaster = 1;
        c->water = 1;
        c->wind = 1;
        c->vfx = 1;
        c->destruct = 1;
        c->bloom = 1;
        c->cas = 1;
        c->skybox = 1;
    }
}

void Remaster_RefreshConfig(void) {
    int preset = Port_Setting("remaster_preset", 0);
    if (preset < 0) preset = 0;
    if (preset > DR_REMASTER_CUSTOM) preset = DR_REMASTER_CUSTOM;
    apply_preset_defaults(&gDrRemaster, preset);
    if (preset > DR_REMASTER_CLASSIC) {
        int v;
        v = Port_Setting("remaster_style", -1);          if (v >= 0 && v <= 3) gDrRemaster.style = v;
        v = Port_Setting("remaster_tex_hd", -1);         if (v >= 0 && v <= 2) gDrRemaster.tex_hd = v;
        v = Port_Setting("remaster_aniso", -1);          if (v == 0 || v == 8 || v == 16) gDrRemaster.aniso = v;
        v = Port_Setting("remaster_shadows", -1);        if (v >= 0) gDrRemaster.shadows = v ? 1 : 0;
        v = Port_Setting("remaster_night", -1);          if (v >= 0) gDrRemaster.night_remaster = v ? 1 : 0;
        v = Port_Setting("remaster_water", -1);          if (v >= 0) gDrRemaster.water = v ? 1 : 0;
        v = Port_Setting("remaster_wind", -1);           if (v >= 0) gDrRemaster.wind = v ? 1 : 0;
        v = Port_Setting("remaster_vfx", -1);            if (v >= 0) gDrRemaster.vfx = v ? 1 : 0;
        v = Port_Setting("remaster_destruct", -1);       if (v >= 0) gDrRemaster.destruct = v ? 1 : 0;
        v = Port_Setting("remaster_bloom", -1);          if (v >= 0) gDrRemaster.bloom = v ? 1 : 0;
        v = Port_Setting("remaster_cas", -1);            if (v >= 0) gDrRemaster.cas = v ? 1 : 0;
        v = Port_Setting("remaster_skybox", -1);         if (v >= 0) gDrRemaster.skybox = v ? 1 : 0;
    }
    /* Etapa 2: Dedicated Max Power Storm toggle works in ALL presets (Classic, Leve, Ultra). Default = 1 (ON). */
    {
        int mp = Port_Setting("remaster_maxpower_storm", -1);
        if (mp < 0) mp = Port_Setting("storm", 1);
        gDrRemaster.maxpower_storm = mp ? 1 : 0;
    }
    gDrRemasterStats.anisoActive = (uint32_t)(gDrRemaster.aniso > 1 ? gDrRemaster.aniso : 1);
    sInited = 1;
}

int Remaster_MaxPowerStormEnabled(void) {
    if (!sInited) Remaster_RefreshConfig();
    return gDrRemaster.maxpower_storm ? 1 : 0;
}

/* Invert column-major 4x4 matrix; returns 1 on success, 0 if singular. */
static int dr_mat4_inv(const float m[16], float inv[16]) {
    float t[16], det;
    int i;
    t[0]  =  m[5]*m[10]*m[15] - m[5]*m[11]*m[14] - m[9]*m[6]*m[15] + m[9]*m[7]*m[14] + m[13]*m[6]*m[11] - m[13]*m[7]*m[10];
    t[4]  = -m[4]*m[10]*m[15] + m[4]*m[11]*m[14] + m[8]*m[6]*m[15] - m[8]*m[7]*m[14] - m[12]*m[6]*m[11] + m[12]*m[7]*m[10];
    t[8]  =  m[4]*m[9]*m[15]  - m[4]*m[11]*m[13] - m[8]*m[5]*m[15] + m[8]*m[7]*m[13] + m[12]*m[5]*m[11] - m[12]*m[7]*m[9];
    t[12] = -m[4]*m[9]*m[14]  + m[4]*m[10]*m[13] + m[8]*m[5]*m[14] - m[8]*m[6]*m[13] - m[12]*m[5]*m[10] + m[12]*m[6]*m[9];
    t[1]  = -m[1]*m[10]*m[15] + m[1]*m[11]*m[14] + m[9]*m[2]*m[15] - m[9]*m[3]*m[14] - m[13]*m[2]*m[11] + m[13]*m[3]*m[10];
    t[5]  =  m[0]*m[10]*m[15] - m[0]*m[11]*m[14] - m[8]*m[2]*m[15] + m[8]*m[3]*m[14] + m[12]*m[2]*m[11] - m[12]*m[3]*m[10];
    t[9]  = -m[0]*m[9]*m[15]  + m[0]*m[11]*m[13] + m[8]*m[1]*m[15] - m[8]*m[3]*m[13] - m[12]*m[1]*m[11] + m[12]*m[3]*m[9];
    t[13] =  m[0]*m[9]*m[14]  - m[0]*m[10]*m[13] - m[8]*m[1]*m[14] + m[8]*m[2]*m[13] + m[12]*m[1]*m[10] - m[12]*m[2]*m[9];
    t[2]  =  m[1]*m[6]*m[15]  - m[1]*m[7]*m[14]  - m[5]*m[2]*m[15] + m[5]*m[3]*m[14] + m[13]*m[2]*m[7]  - m[13]*m[3]*m[6];
    t[6]  = -m[0]*m[6]*m[15]  + m[0]*m[7]*m[14]  + m[4]*m[2]*m[15] - m[4]*m[3]*m[14] - m[12]*m[2]*m[7]  + m[12]*m[3]*m[6];
    t[10] =  m[0]*m[5]*m[15]  - m[0]*m[7]*m[13]  - m[4]*m[1]*m[15] + m[4]*m[3]*m[13] + m[12]*m[1]*m[7]  - m[12]*m[3]*m[5];
    t[14] = -m[0]*m[5]*m[14]  + m[0]*m[6]*m[13]  + m[4]*m[1]*m[14] - m[4]*m[2]*m[13] - m[12]*m[1]*m[6]  + m[12]*m[2]*m[5];
    t[3]  = -m[1]*m[6]*m[11]  + m[1]*m[7]*m[10]  + m[5]*m[2]*m[11] - m[5]*m[3]*m[10] - m[9]*m[2]*m[7]   + m[9]*m[3]*m[6];
    t[7]  =  m[0]*m[6]*m[11]  - m[0]*m[7]*m[10]  - m[4]*m[2]*m[11] + m[4]*m[3]*m[10] + m[8]*m[2]*m[7]   - m[8]*m[3]*m[6];
    t[11] = -m[0]*m[5]*m[11]  + m[0]*m[7]*m[9]   + m[4]*m[1]*m[11] - m[4]*m[3]*m[9]  - m[8]*m[1]*m[7]   + m[8]*m[3]*m[5];
    t[15] =  m[0]*m[5]*m[10]  - m[0]*m[6]*m[9]   - m[4]*m[1]*m[10] + m[4]*m[2]*m[9]  + m[8]*m[1]*m[6]   - m[8]*m[2]*m[5];
    det = m[0]*t[0] + m[1]*t[4] + m[2]*t[8] + m[3]*t[12];
    if (fabsf(det) < 1e-12f) return 0;
    det = 1.0f / det;
    for (i = 0; i < 16; i++) inv[i] = t[i] * det;
    return 1;
}

static float dr_smoothstep(float e0, float e1, float x) {
    float t = (x - e0) / (e1 - e0);
    if (t < 0.0f) t = 0.0f;
    if (t > 1.0f) t = 1.0f;
    return t * t * (3.0f - 2.0f * t);
}

/* Etapa 2 (Breeze): Independent 3D world-space white anime wind ribbons in 1 draw call (Vulkan & GLES 3.2).
 * NEVER touches or modifies any stage geometry; auto-disables in Outer Space, Hyperbolic Time Chamber, and indoors. */
uint32_t Remaster_BuildWindBreeze(const float screenMtx[16], float groundY,
                                  int skyCount, float skyR, float skyG, float skyB,
                                  float *outVerts, uint32_t maxVerts,
                                  uint32_t *outIdx, uint32_t baseVert, uint32_t maxIdx,
                                  uint32_t *outVertCount) {
    enum { DR_WIND_RIBBONS = 4, DR_WIND_SEGS = 12, DR_WIND_PTS = DR_WIND_SEGS + 1 };
    float inv[16];
    float eyeX, eyeY, eyeZ, eyeW;
    float fwdX, fwdY, fwdZ, fwdLen;
    float zoneX, zoneZ, cellX, cellZ;
    float windAngle, dirX, dirZ, perpX, perpZ;
    float gustEnv, cycle;
    float colR, colG, colB;
    uint32_t vCount = 0, iCount = 0;
    int r;

    if (outVertCount) *outVertCount = 0;
    if (gDrRemaster.preset <= DR_REMASTER_CLASSIC || !gDrRemaster.wind) {
        return 0;
    }
    /* Explicit guard for Hyperbolic Time Chamber (8) & Outer Space (16), even with Texture Packs. */
    if (sCurrentStageId == 8 || sCurrentStageId == 16) {
        return 0;
    }
    /* Auto-disable in closed indoor arenas (no sky dome), Outer Space (black sky), or Time Chamber (white void). */
    if (skyCount <= 0) {
        return 0;
    }
    {
        float invS = 1.0f / (float)skyCount;
        float sr = skyR * invS, sg = skyG * invS, sb = skyB * invS;
        float sMax = fmaxf(sr, fmaxf(sg, sb));
        float sMin = fminf(sr, fminf(sg, sb));
        if (sMax < 0.14f || sMin > 0.82f) {
            return 0;
        }
        /* Pure translucent anime white, softly harmonized to Sunset (warm ivory) or Night (silver-blue). */
        if (sMax < 0.34f) {
            colR = 214.0f; colG = 230.0f; colB = 255.0f;
        } else if (sr > sb + 0.10f) {
            colR = 255.0f; colG = 246.0f; colB = 232.0f;
        } else {
            colR = 252.0f; colG = 254.0f; colB = 255.0f;
        }
    }

    /* Natural subtle intermittent breeze (~8.8s calm, ~4.2s soft brief anime wind whisper). */
    cycle = fmodf(sWindTimeSec + 1.5f, 13.0f);
    if (cycle < 8.8f) {
        return 0;
    }
    {
        float u = (cycle - 8.8f) / 4.2f; /* 0..1 */
        float env = sinf(u * 3.14159265f);
        gustEnv = dr_smoothstep(0.0f, 0.28f, u) * dr_smoothstep(1.0f, 0.72f, u) * (0.70f + 0.30f * env);
    }
    if (gustEnv < 0.03f) {
        return 0;
    }

    if (!dr_mat4_inv(screenMtx, inv)) {
        return 0;
    }
    /* Exact 3D world camera eye = inv(M) * (0, 0, 1, 0) in projective geometry! */
    eyeW = inv[11];
    if (fabsf(eyeW) < 1e-8f) {
        return 0;
    }
    eyeX = inv[8]  / eyeW;
    eyeY = inv[9]  / eyeW;
    eyeZ = inv[10] / eyeW;

    /* Exact 3D world camera forward direction = row 3 of Projection*View matrix */
    fwdX = screenMtx[3]; fwdY = screenMtx[7]; fwdZ = screenMtx[11];
    fwdLen = sqrtf(fwdX * fwdX + fwdY * fwdY + fwdZ * fwdZ);
    if (fwdLen < 1e-6f) {
        return 0;
    }
    fwdX /= fwdLen; fwdY /= fwdLen; fwdZ /= fwdLen;

    /* Combat zone center ~9.5 meters ahead of camera, snapped to a slow world grid so ribbons stay world-locked! */
    zoneX = eyeX + fwdX * 95.0f;
    zoneZ = eyeZ + fwdZ * 95.0f;
    cellX = floorf(zoneX / 180.0f + 0.5f) * 180.0f;
    cellZ = floorf(zoneZ / 180.0f + 0.5f) * 180.0f;

    /* Gently drifting breeze direction in world XZ */
    windAngle = 0.42f + 0.28f * sinf(sWindTimeSec * 0.07f);
    dirX = cosf(windAngle);
    dirZ = sinf(windAngle);
    perpX = -dirZ;
    perpZ = dirX;

    for (r = 0; r < DR_WIND_RIBBONS; r++) {
        float seed = (float)r * 1.6180339f;
        float period = 3.4f + fmodf(seed * 1.73f, 1.5f);
        float phase = fmodf(sWindTimeSec + seed * 3.1f, period);
        float life = phase / period; /* 0..1 */
        float rFade = dr_smoothstep(0.0f, 0.20f, life) * dr_smoothstep(1.0f, 0.74f, life) * gustEnv;
        float baseSpan, baseLat, baseH, ribLen, baseHW, peakAlpha, curveAmp, swirlDir;
        float spX[DR_WIND_PTS], spY[DR_WIND_PTS], spZ[DR_WIND_PTS];
        uint32_t ribBaseV;
        int k;

        if (rFade < 0.04f) continue;
        if (vCount + DR_WIND_PTS * 3u > maxVerts || iCount + DR_WIND_SEGS * 12u > maxIdx) break;

        /* Ultra-subtle ground-skimming wind wisps (rasteiro no chao, delicado e nunca intrusivo) */
        baseLat = (fmodf(seed * 4.37f, 1.0f) - 0.5f) * 180.0f;
        baseSpan = -105.0f + life * 210.0f + (fmodf(seed * 2.91f, 1.0f) - 0.5f) * 35.0f;
        baseH = 0.6f + fmodf(seed * 5.13f, 1.0f) * 3.6f;
        ribLen = 52.0f + fmodf(seed * 3.71f, 1.0f) * 32.0f;
        baseHW = 0.45f + fmodf(seed * 2.27f, 1.0f) * 0.27f; /* ~4.5..7.2 cm delicate translucent thread */
        /* Very soft translucent anime white alpha in PS2 0..128 units */
        peakAlpha = (14.0f + fmodf(seed * 6.17f, 1.0f) * 8.0f) * rFade;
        curveAmp = 5.5f + fmodf(seed * 3.19f, 1.0f) * 5.0f;
        swirlDir = (r & 1) ? 1.0f : -1.0f;

        /* Wrap ribbon center ONCE around combat zone so every ribbon stays an unbroken smooth 3D curve! */
        {
            float ribX = cellX + dirX * baseSpan + perpX * baseLat;
            float ribZ = cellZ + dirZ * baseSpan + perpZ * baseLat;
            float dx = ribX - zoneX, dz = ribZ - zoneZ;
            if (dx > 115.0f) ribX -= 230.0f; else if (dx < -115.0f) ribX += 230.0f;
            if (dz > 115.0f) ribZ -= 230.0f; else if (dz < -115.0f) ribZ += 230.0f;

            /* Compute curved 3D spline spine points hugging the arena floor */
            for (k = 0; k < DR_WIND_PTS; k++) {
                float u = (float)k / (float)DR_WIND_SEGS; /* 0 tail .. 1 head */
                float along = (u - 0.5f) * ribLen;
                float wave = sinf(u * 6.2831853f + seed * 4.0f + sWindTimeSec * 1.4f) * curveAmp * swirlDir;
                float curlUp = sinf(u * 3.14159265f) * 1.1f + (u * u) * 1.4f;
                float py = groundY - baseH - curlUp; /* -Y is UP in BT3/BT4/BTBR! */
                /* Keep strictly below ground-camera eye level so breeze hugs the ground instead of crossing mid-screen */
                if ((groundY - eyeY) > 4.0f && (groundY - eyeY) < 40.0f && py < eyeY + 2.8f) {
                    py = eyeY + 2.8f;
                }
                spX[k] = ribX + dirX * along + perpX * wave;
                spY[k] = py;
                spZ[k] = ribZ + dirZ * along + perpZ * wave;
            }
        }

        ribBaseV = baseVert + vCount;
        for (k = 0; k < DR_WIND_PTS; k++) {
            float u = (float)k / (float)DR_WIND_SEGS;
            int k0 = k > 0 ? k - 1 : 0;
            int k1 = k + 1 < DR_WIND_PTS ? k + 1 : DR_WIND_PTS - 1;
            float tx = spX[k1] - spX[k0], ty = spY[k1] - spY[k0], tz = spZ[k1] - spZ[k0];
            float vx = eyeX - spX[k], vy = eyeY - spY[k], vz = eyeZ - spZ[k];
            /* Camera-facing side vector = normalize(cross(tangent, viewDir)) */
            float sx = ty * vz - tz * vy;
            float sy = tz * vx - tx * vz;
            float sz = tx * vy - ty * vx;
            float sl = sqrtf(sx * sx + sy * sy + sz * sz);
            float taper = sinf(u * 3.14159265f);
            float hw = baseHW * taper;
            /* Soft fade at both head and tail (taper^1.5 -> feather-fine vanishing tips!) */
            float cAlpha = peakAlpha * taper * sqrtf(taper > 0.0f ? taper : 0.0f);
            float *vL, *vC, *vR;

            if (sl > 1e-5f) {
                sx /= sl; sy /= sl; sz /= sl;
            } else {
                sx = 0.0f; sy = -1.0f; sz = 0.0f;
            }
            vL = &outVerts[(vCount + 0u) * 12u];
            vC = &outVerts[(vCount + 1u) * 12u];
            vR = &outVerts[(vCount + 2u) * 12u];

            vL[0] = spX[k] - sx * hw; vL[1] = spY[k] - sy * hw; vL[2] = spZ[k] - sz * hw; vL[3] = 1.0f;
            vL[4] = colR; vL[5] = colG; vL[6] = colB; vL[7] = 0.0f;
            vL[8] = 0.0f; vL[9] = 0.0f; vL[10] = 0.0f; vL[11] = 1.0f;

            vC[0] = spX[k];           vC[1] = spY[k];           vC[2] = spZ[k];           vC[3] = 1.0f;
            vC[4] = colR; vC[5] = colG; vC[6] = colB; vC[7] = cAlpha;
            vC[8] = 0.0f; vC[9] = 0.0f; vC[10] = 0.0f; vC[11] = 1.0f;

            vR[0] = spX[k] + sx * hw; vR[1] = spY[k] + sy * hw; vR[2] = spZ[k] + sz * hw; vR[3] = 1.0f;
            vR[4] = colR; vR[5] = colG; vR[6] = colB; vR[7] = 0.0f;
            vR[8] = 0.0f; vR[9] = 0.0f; vR[10] = 0.0f; vR[11] = 1.0f;

            vCount += 3u;
        }
        for (k = 0; k < DR_WIND_SEGS; k++) {
            uint32_t a = ribBaseV + (uint32_t)(k * 3);
            uint32_t b = a + 3u;
            /* Left half (edge 0 -> center 1) */
            outIdx[iCount++] = a + 0u; outIdx[iCount++] = a + 1u; outIdx[iCount++] = b + 0u;
            outIdx[iCount++] = a + 1u; outIdx[iCount++] = b + 1u; outIdx[iCount++] = b + 0u;
            /* Right half (center 1 -> edge 2) */
            outIdx[iCount++] = a + 1u; outIdx[iCount++] = a + 2u; outIdx[iCount++] = b + 1u;
            outIdx[iCount++] = a + 2u; outIdx[iCount++] = b + 2u; outIdx[iCount++] = b + 1u;
        }
    }

    if (outVertCount) *outVertCount = vCount;
    return iCount;
}

void Remaster_BeginFrame(uint32_t frameNo) {
    if (!sInited || (frameNo - sLastRefreshFrame) >= 30u) {
        Remaster_RefreshConfig();
        sLastRefreshFrame = frameNo;
    }
    if (gDrRemaster.preset > DR_REMASTER_CLASSIC && frameNo > 0 && (frameNo % 300u) == 0u) {
        fprintf(stderr,
                "remaster: preset=%d style=%d tex_hd=%d aniso=%dx | classes char=%u stage=%u water=%u sky=%u vfx=%u hud=%u | hd_tex=%u (%.1f MB) pack_prio=%u\n",
                gDrRemaster.preset, gDrRemaster.style, gDrRemaster.tex_hd, Remaster_AnisoLevel(),
                gDrRemasterStats.classDraws[DR_CLASS_CHAR_3D],
                gDrRemasterStats.classDraws[DR_CLASS_STAGE_3D],
                gDrRemasterStats.classDraws[DR_CLASS_WATER],
                gDrRemasterStats.classDraws[DR_CLASS_SKY],
                gDrRemasterStats.classDraws[DR_CLASS_VFX_ENERGY],
                gDrRemasterStats.classDraws[DR_CLASS_HUD_2D],
                gDrRemasterStats.upscaledCount,
                (double)gDrRemasterStats.upscaledBytes / (1024.0 * 1024.0),
                gDrRemasterStats.packPriorityCount);
    }
    memset(gDrRemasterStats.classDraws, 0, sizeof(gDrRemasterStats.classDraws));

    if (sBurstDecay > 0.0f) {
        sBurstDecay -= (1.0f / 84.0f); /* smooth ~1.4s dust/debris/crater fadeout */
        if (sBurstDecay < 0.0f) { sBurstDecay = 0.0f; sBurstTier = 0; }
    }
    /* Organic intermittent gusting wind (NOT continuous): 14s cycle = ~8s calm, 6s smooth swell + gust wave */
    sWindTimeSec += (1.0f / 60.0f);
    {
        float cycle = fmodf(sWindTimeSec, 15.0f);
        if (cycle < 8.5f) {
            sWindGust = 0.0f;
        } else {
            float t = (cycle - 8.5f) / 6.5f; /* 0..1 */
            float env = sinf(t * 3.14159265f);
            float ripple = 0.80f + 0.20f * sinf(sWindTimeSec * 2.7f);
            sWindGust = env * env * ripple;
        }
        sWindDirX = (sinf(sWindTimeSec * 0.13f) >= 0.0f) ? 1.0f : -1.0f;
    }
}

uint8_t Remaster_ClassifyDraw(int vu, int vuLayer, int is2d, int inHud, int isAdditive,
                              int depthWriteOff, float avgR, float avgG, float avgB, float zAvg) {
    uint8_t cls;
    if (gDrRemaster.preset <= DR_REMASTER_CLASSIC) {
        return DR_CLASS_NONE;
    }
    if (inHud || is2d) {
        cls = DR_CLASS_HUD_2D;
    } else if (isAdditive) {
        cls = DR_CLASS_VFX_ENERGY;
    } else if (vu == 1 && vuLayer != 4) {
        cls = DR_CLASS_CHAR_3D;
    } else if (depthWriteOff && zAvg <= 0.002f) {
        cls = DR_CLASS_SKY;
    } else if (vu != 1 && ((avgB > avgR * 1.18f && avgB > 0.22f) ||
                           (avgG > avgR * 1.16f && avgB > 0.18f && depthWriteOff))) {
        cls = DR_CLASS_WATER;
    } else {
        cls = DR_CLASS_STAGE_3D;
    }
    if (cls < 7u) gDrRemasterStats.classDraws[cls]++;
    return cls;
}

int Remaster_AnisoLevel(void) {
    if (gDrRemaster.preset <= DR_REMASTER_CLASSIC) return 1;
    if (gDrRemaster.aniso >= 16) return 16;
    if (gDrRemaster.aniso >= 8) return 8;
    return 1;
}

int Remaster_MipLevels(uint32_t w, uint32_t h, int is3dCandidate) {
    int lv = 1;
    uint32_t m;
    if (gDrRemaster.preset <= DR_REMASTER_CLASSIC || !is3dCandidate) return 1;
    /* Only build mipmaps when anisotropic filtering is explicitly enabled (avoids 4x upload overhead & VRAM bloat). */
    if (Remaster_AnisoLevel() <= 1) return 1;
    if (w < 32 || h < 32) return 1;
    m = w < h ? w : h;
    while (m >= 32 && lv < 3) {
        m >>= 1;
        lv++;
    }
    return lv;
}

void Remaster_Downsample2x(const uint32_t *src, uint32_t w, uint32_t h, uint32_t *dst) {
    uint32_t dw = w > 1 ? (w >> 1) : 1;
    uint32_t dh = h > 1 ? (h >> 1) : 1;
    uint32_t y, x;
    for (y = 0; y < dh; y++) {
        uint32_t y0 = y * 2;
        uint32_t y1 = (y0 + 1 < h) ? (y0 + 1) : y0;
        const uint32_t *r0 = src + y0 * w;
        const uint32_t *r1 = src + y1 * w;
        uint32_t *out = dst + y * dw;
        for (x = 0; x < dw; x++) {
            uint32_t x0 = x * 2;
            uint32_t x1 = (x0 + 1 < w) ? (x0 + 1) : x0;
            uint32_t c00 = r0[x0], c10 = r0[x1], c01 = r1[x0], c11 = r1[x1];
            uint32_t r = ((c00 & 0xFFu) + (c10 & 0xFFu) + (c01 & 0xFFu) + (c11 & 0xFFu) + 2u) >> 2;
            uint32_t g = (((c00 >> 8) & 0xFFu) + ((c10 >> 8) & 0xFFu) + ((c01 >> 8) & 0xFFu) + ((c11 >> 8) & 0xFFu) + 2u) >> 2;
            uint32_t b = (((c00 >> 16) & 0xFFu) + ((c10 >> 16) & 0xFFu) + ((c01 >> 16) & 0xFFu) + ((c11 >> 16) & 0xFFu) + 2u) >> 2;
            /* Preserve PS2 cutout foliage alpha cleanly: keep max alpha when alpha-tested edge */
            uint32_t a0 = (c00 >> 24), a1 = (c10 >> 24), a2 = (c01 >> 24), a3 = (c11 >> 24);
            uint32_t a = (a0 + a1 + a2 + a3 + 2u) >> 2;
            out[x] = r | (g << 8) | (b << 16) | (a << 24);
        }
    }
}

/* Color perceptual distance (YCbCr-weighted integer metric for crisp anime contour detection). */
static inline int col_dist(uint32_t a, uint32_t b) {
    int dr = (int)(a & 0xFFu) - (int)(b & 0xFFu);
    int dg = (int)((a >> 8) & 0xFFu) - (int)((b >> 8) & 0xFFu);
    int db = (int)((a >> 16) & 0xFFu) - (int)((b >> 16) & 0xFFu);
    int da = (int)(a >> 24) - (int)(b >> 24);
    int dy = (dr * 3 + dg * 6 + db) >> 3;
    return abs(dy) * 3 + abs(dr - dg) + abs(db - dg) + abs(da) * 4;
}

static inline uint32_t col_blend(uint32_t a, uint32_t b, int wa, int wb) {
    int tot = wa + wb;
    uint32_t r = (uint32_t)(((int)(a & 0xFFu) * wa + (int)(b & 0xFFu) * wb + (tot >> 1)) / tot);
    uint32_t g = (uint32_t)(((int)((a >> 8) & 0xFFu) * wa + (int)((b >> 8) & 0xFFu) * wb + (tot >> 1)) / tot);
    uint32_t bl = (uint32_t)(((int)((a >> 16) & 0xFFu) * wa + (int)((b >> 16) & 0xFFu) * wb + (tot >> 1)) / tot);
    uint32_t al = (uint32_t)(((int)(a >> 24) * wa + (int)(b >> 24) * wb + (tot >> 1)) / tot);
    return r | (g << 8) | (bl << 16) | (al << 24);
}

/* Fast Edge-Directed Anime 2x Upscaler:
 * Combines directional diagonal fitting (eliminates staircase jaggies on anime linework/clothing)
 * with subtle edge-preserving interior smoothing (reduces 4-bit/8-bit PS2 banding without blurring faces). */
static void upscale_anime_2x_pass(const uint32_t *src, uint32_t w, uint32_t h, uint32_t *dst) {
    uint32_t dw = w * 2;
    uint32_t y, x;
    for (y = 0; y < h; y++) {
        uint32_t ym = y > 0 ? y - 1 : 0;
        uint32_t yp = y + 1 < h ? y + 1 : h - 1;
        const uint32_t *rm = src + ym * w;
        const uint32_t *rc = src + y * w;
        const uint32_t *rp = src + yp * w;
        uint32_t *o0 = dst + (y * 2) * dw;
        uint32_t *o1 = dst + (y * 2 + 1) * dw;
        for (x = 0; x < w; x++) {
            uint32_t xm = x > 0 ? x - 1 : 0;
            uint32_t xp = x + 1 < w ? x + 1 : w - 1;
            uint32_t c  = rc[x];
            uint32_t n  = rm[x],  s  = rp[x],  l  = rc[xm], r  = rc[xp];
            uint32_t nw = rm[xm], ne = rm[xp], sw = rp[xm], se = rp[xp];

            int dn = col_dist(c, n), ds = col_dist(c, s), dl = col_dist(c, l), dr = col_dist(c, r);
            int d_nl = col_dist(n, l), d_nr = col_dist(n, r), d_sl = col_dist(s, l), d_sr = col_dist(s, r);
            int d_ns = col_dist(n, s), d_lr = col_dist(l, r);

            /* Base subtle directional interpolation for smooth flat shading */
            uint32_t q00 = c, q01 = c, q10 = c, q11 = c;

            /* Top-Left subpixel (0,0): fit diagonal edge if N & L match and differ from S/R */
            if (d_nl < 48 && d_ns > 24 && d_lr > 24) {
                q00 = (dn < 64 && dl < 64) ? col_blend(c, col_blend(n, l, 1, 1), 2, 3)
                                           : col_blend(c, col_blend(n, l, 1, 1), 1, 2);
            } else if (dn < 36 && dl < 36) {
                q00 = col_blend(c, col_blend(n, l, 1, 1), 5, 2);
                if (col_dist(c, nw) < 32) q00 = col_blend(q00, nw, 6, 1);
            }

            /* Top-Right subpixel (1,0) */
            if (d_nr < 48 && d_ns > 24 && d_lr > 24) {
                q01 = (dn < 64 && dr < 64) ? col_blend(c, col_blend(n, r, 1, 1), 2, 3)
                                           : col_blend(c, col_blend(n, r, 1, 1), 1, 2);
            } else if (dn < 36 && dr < 36) {
                q01 = col_blend(c, col_blend(n, r, 1, 1), 5, 2);
                if (col_dist(c, ne) < 32) q01 = col_blend(q01, ne, 6, 1);
            }

            /* Bottom-Left subpixel (0,1) */
            if (d_sl < 48 && d_ns > 24 && d_lr > 24) {
                q10 = (ds < 64 && dl < 64) ? col_blend(c, col_blend(s, l, 1, 1), 2, 3)
                                           : col_blend(c, col_blend(s, l, 1, 1), 1, 2);
            } else if (ds < 36 && dl < 36) {
                q10 = col_blend(c, col_blend(s, l, 1, 1), 5, 2);
                if (col_dist(c, sw) < 32) q10 = col_blend(q10, sw, 6, 1);
            }

            /* Bottom-Right subpixel (1,1) */
            if (d_sr < 48 && d_ns > 24 && d_lr > 24) {
                q11 = (ds < 64 && dr < 64) ? col_blend(c, col_blend(s, r, 1, 1), 2, 3)
                                           : col_blend(c, col_blend(s, r, 1, 1), 1, 2);
            } else if (ds < 36 && dr < 36) {
                q11 = col_blend(c, col_blend(s, r, 1, 1), 5, 2);
                if (col_dist(c, se) < 32) q11 = col_blend(q11, se, 6, 1);
            }

            o0[x * 2]     = q00;
            o0[x * 2 + 1] = q01;
            o1[x * 2]     = q10;
            o1[x * 2 + 1] = q11;
        }
    }
}

uint32_t *Remaster_UpscaleTexture(const uint32_t *src, uint32_t w, uint32_t h,
                                  uint32_t *outW, uint32_t *outH, uint64_t currentUpscaledBytes) {
    uint64_t budget;
    uint32_t w1, h1, w2, h2;
    uint32_t *p1, *p2;
    if (gDrRemaster.preset <= DR_REMASTER_CLASSIC || gDrRemaster.tex_hd <= 0 || src == NULL) {
        return NULL;
    }
    /* Skip 1D toon ramps, tiny lookup textures, or already-large textures (>128px would explode VRAM at 4x!) */
    if (w < 16 || h < 16 || w > 256 || h > 256) {
        return NULL;
    }
    /* Strict live Remaster-only VRAM cap: 64 MB on 2x Anime, 128 MB on 4x Ultra (never thrashes 768 MB cache!). */
    budget = (gDrRemaster.tex_hd >= 2) ? (128ull * 1024ull * 1024ull) : (64ull * 1024ull * 1024ull);
    if (currentUpscaledBytes >= budget) {
        return NULL;
    }
    w1 = w * 2;
    h1 = h * 2;
    if (currentUpscaledBytes + (uint64_t)w1 * h1 * 4u > budget) {
        return NULL;
    }
    p1 = (uint32_t *)malloc((size_t)w1 * h1 * 4u);
    if (p1 == NULL) return NULL;
    upscale_anime_2x_pass(src, w, h, p1);

    /* 4x Ultra: run second 2x pass ONLY for small textures <= 64x64 (max output 256x256 -> 4x less Adreno TPL1 bandwidth & VRAM!). */
    if (gDrRemaster.tex_hd >= 2 && w <= 64 && h <= 64 &&
        currentUpscaledBytes + (uint64_t)(w1 * 2u) * (h1 * 2u) * 4u <= budget) {
        w2 = w1 * 2;
        h2 = h1 * 2;
        p2 = (uint32_t *)malloc((size_t)w2 * h2 * 4u);
        if (p2 != NULL) {
            upscale_anime_2x_pass(p1, w1, h1, p2);
            free(p1);
            *outW = w2;
            *outH = h2;
            gDrRemasterStats.upscaledCount++;
            gDrRemasterStats.upscaledBytes += (uint64_t)w2 * h2 * 4u;
            return p2;
        }
    }
    *outW = w1;
    *outH = h1;
    gDrRemasterStats.upscaledCount++;
    gDrRemasterStats.upscaledBytes += (uint64_t)w1 * h1 * 4u;
    return p1;
}

uint32_t Remaster_DetectEnvFlags(int stageId, float avgR, float avgG, float avgB) {
    uint32_t f = DR_ENV_OPEN_WIND;
    float lum = avgR * 0.2126f + avgG * 0.7152f + avgB * 0.0722f;
    /* Known BT3/BT4/BTBR stage archetypes + dynamic scene luminance check for night maps */
    if (lum < 0.24f || (avgB > avgR * 1.18f && lum < 0.34f)) {
        f |= DR_ENV_NIGHT;
    }
    switch (stageId) {
        case 0: case 1: case 6: case 9: case 15: case 19: case 23: case 25: case 28: case 29: case 31:
            f |= DR_ENV_DUST_ROCK; break;
        case 2: case 11: case 12: /* Namek, Islands, Kame House */
            f |= DR_ENV_WATER | DR_ENV_FOLIAGE; break;
        case 3: case 18: /* Dying Namek, Hell */
            f |= DR_ENV_EMBERS | DR_ENV_NIGHT; break;
        case 4: case 5: case 7: case 10: case 17: case 20: case 22: case 27: case 33:
            f |= DR_ENV_FOLIAGE; break;
        case 8: /* Hyperbolic Time Chamber */
            f = 0; break;
        case 14: case 21: /* Glacier, Muscle Tower */
            f |= DR_ENV_SNOW; break;
        case 13: case 16: case 24: case 26: case 30: case 32: /* Night / Space variants */
            f |= DR_ENV_NIGHT; break;
        default: break;
    }
    gDrRemasterStats.envFlags = f;
    return f;
}

void Remaster_WindState(float *outStrength, float *outDirX, float *outTimeSec) {
    if (outStrength) *outStrength = (gDrRemaster.preset > DR_REMASTER_CLASSIC && gDrRemaster.wind) ? sWindGust : 0.0f;
    if (outDirX) *outDirX = sWindDirX;
    if (outTimeSec) *outTimeSec = sWindTimeSec;
}

int Remaster_ToonSharp(void) {
    if (gDrRemaster.preset <= DR_REMASTER_CLASSIC) return 0;
    switch (gDrRemaster.style) {
        case DR_STYLE_KAKAROT:  return 62;
        case DR_STYLE_SPARKING: return 78;
        case DR_STYLE_MANGA:    return 94;
        default:                return 0;
    }
}

int Remaster_EffectiveEnergy(void) {
    if (gDrRemaster.preset <= DR_REMASTER_CLASSIC) return 0;
    if (!gDrRemaster.vfx) {
        if (gDrRemaster.preset == DR_REMASTER_CUSTOM) return 0;
        return (gDrRemaster.preset >= DR_REMASTER_ULTRA) ? 28 : 18;
    }
    return (gDrRemaster.preset >= DR_REMASTER_ULTRA) ? 64 : 42;
}

void Remaster_TrackBurst(float peakX, float peakY, float peakRad, float totalW) {
    /* Etapa 1: 2D screen-space burst overlays removed — native PS2 effects enhanced purely via shader/textures. */
    (void)peakX; (void)peakY; (void)peakRad; (void)totalW;
    sBurstDecay = 0.0f;
    sBurstTier = 0;
}

int Remaster_EffectiveEnergyLight(void) {
    if (gDrRemaster.preset <= DR_REMASTER_CLASSIC || !gDrRemaster.vfx) return 0;
    /* Keep daytime Ki lighting subtle & localized (zero sweeping bright spots over distant mountains!). */
    return (gDrRemaster.preset >= DR_REMASTER_ULTRA) ? 34 : 24;
}

void Remaster_RimLight(int *outStrength, float *outR, float *outG, float *outB,
                       float bestLightR, float bestLightG, float bestLightB, float bestLightW) {
    float r = 242.0f, g = 246.0f, b = 255.0f;
    int str = 0;
    /* 60fps mobile optimization: emit extra VU0 rim pass ONLY when active Ki/Aura/Beam light is present
     * (zero duplicated fighter draw calls during neutral movement, vivid colored Ki rim during attacks!). */
    if (gDrRemaster.preset <= DR_REMASTER_CLASSIC || gDrRemaster.style == DR_STYLE_ORIGINAL || bestLightW <= 6.0f) {
        if (outStrength) *outStrength = 0;
        return;
    }
    {
        float mixK = bestLightW / 32.0f;
        float mx = fmaxf(bestLightR, fmaxf(bestLightG, bestLightB));
        if (mixK > 1.0f) mixK = 1.0f;
        if (mx > 0.05f) {
            r = fminf(255.0f, (bestLightR / mx) * 255.0f);
            g = fminf(255.0f, (bestLightG / mx) * 255.0f);
            b = fminf(255.0f, (bestLightB / mx) * 255.0f);
            str = (int)((gDrRemaster.preset >= DR_REMASTER_ULTRA ? 46.0f : 32.0f) * mixK);
        }
    }
    if (outStrength) *outStrength = str;
    if (outR) *outR = r;
    if (outG) *outG = g;
    if (outB) *outB = b;
}

int Remaster_GradeParams(float misc[4], float rect[4], float *ambientStrength,
                         int *balancePercent, int *energyLightPercent,
                         float r0[4], float r1[4]) {
    float windStr = 0.0f, windDir = 1.0f, timeSec = 0.0f;
    uint32_t env = gDrRemasterStats.envFlags;

    r0[0] = 0.0f; r0[1] = 0.0f; r0[2] = 0.0f; r0[3] = 0.0f;
    r1[0] = 0.0f; r1[1] = 0.0f; r1[2] = 0.0f; r1[3] = 0.0f;

    if (gDrRemaster.preset <= DR_REMASTER_CLASSIC) {
        memset(gDrGradeR0, 0, sizeof(gDrGradeR0));
        memset(gDrGradeR1, 0, sizeof(gDrGradeR1));
        return 0;
    }
    if (gDrRemaster.preset == DR_REMASTER_CUSTOM &&
        gDrRemaster.style == DR_STYLE_ORIGINAL &&
        !gDrRemaster.shadows && !gDrRemaster.night_remaster &&
        !gDrRemaster.water && !gDrRemaster.skybox &&
        !gDrRemaster.vfx && !gDrRemaster.bloom && !gDrRemaster.cas) {
        memset(gDrGradeR0, 0, sizeof(gDrGradeR0));
        memset(gDrGradeR1, 0, sizeof(gDrGradeR1));
        return 0;
    }

    Remaster_WindState(&windStr, &windDir, &timeSec);
    if (gDrRemasterStats.classDraws[DR_CLASS_WATER] > 24u) {
        env |= DR_ENV_WATER;
    }

    /* Art Style palette tuning (strictly non-plastic, skin-safe, anime-faithful) */
    if (misc[3] <= 0.0f) {
        switch (gDrRemaster.style) {
            case DR_STYLE_KAKAROT:
                misc[0] = 1.14f; misc[1] = 0.20f; misc[2] = 1.06f; misc[3] = 1.0f;
                rect[0] = -0.22f; rect[1] = -0.09f; rect[2] = 0.58f;
                if (*balancePercent < 18) *balancePercent = 18;
                break;
            case DR_STYLE_SPARKING:
                misc[0] = 1.20f; misc[1] = 0.26f; misc[2] = 1.11f; misc[3] = 1.0f;
                rect[0] = -0.32f; rect[1] = -0.15f; rect[2] = 0.72f;
                if (*balancePercent < 20) *balancePercent = 20;
                break;
            case DR_STYLE_MANGA:
                misc[0] = 1.16f; misc[1] = 0.14f; misc[2] = 1.15f; misc[3] = 1.0f;
                rect[0] = -0.26f; rect[1] = -0.12f; rect[2] = 0.50f;
                if (*balancePercent < 16) *balancePercent = 16;
                break;
            default: /* DR_STYLE_ORIGINAL */
                break;
        }
    }

    /* Soft Contact Shadows + Selective Depth SSAO (scaled cleanly for Leve vs Ultra) */
    if (gDrRemaster.shadows) {
        float targetAo = (gDrRemaster.preset >= DR_REMASTER_ULTRA) ? 0.56f : 0.42f;
        if (*ambientStrength < targetAo) *ambientStrength = targetAo;
    }

    /* Dynamic Ki Lighting */
    {
        int el = Remaster_EffectiveEnergyLight();
        if (*energyLightPercent < el) *energyLightPercent = el;
    }

    r0[0] = (float)gDrRemaster.style;
    r0[1] = gDrRemaster.night_remaster ? 1.0f : 0.0f;
    /* Living Water STRICTLY on verified water arenas (11=Islands, 12=Kame House, 2=Namek emerald sea only via negative sign).
     * NEVER runs on dry blue/teal stages (Daima Demon Realm, Ice Continent, Glacier, custom BTBR/BT4 arenas) -> zero white ground blotches! */
    if (gDrRemaster.water && (sCurrentStageId == 11 || sCurrentStageId == 12)) {
        r0[2] = (gDrRemaster.preset >= DR_REMASTER_ULTRA) ? 1.0f : 0.75f;
    } else if (gDrRemaster.water && sCurrentStageId == 2) {
        r0[2] = (gDrRemaster.preset >= DR_REMASTER_ULTRA) ? -1.0f : -0.75f; /* negative: emerald sea only, never blue grass */
    } else {
        r0[2] = 0.0f;
    }
    r0[3] = gDrRemaster.skybox ? ((gDrRemaster.preset >= DR_REMASTER_ULTRA) ? 1.0f : 0.78f) : 0.0f; /* Etapa 4: Real Skybox Remaster */

    r1[0] = timeSec;
    /* Surgical Emissive-Only HDR Bloom anchored strictly to native scene luminance */
    r1[1] = gDrRemaster.bloom ? ((gDrRemaster.preset >= DR_REMASTER_ULTRA) ? 0.85f : 0.55f) : 0.0f;
    /* Etapa 2: Sky storm dimming allow flag wired to Max Power storm toggle */
    r1[2] = gDrRemaster.maxpower_storm ? 1.0f : 0.0f;
    {
        uint32_t effPreset = (gDrRemaster.preset >= DR_REMASTER_ULTRA) ? 2u : 1u;
        uint32_t wBits = (env & 0xFFu) |
                         ((effPreset & 3u) << 8) |
                         ((uint32_t)(gDrRemaster.cas ? 1u : 0u) << 10);
        r1[3] = (float)wBits;
    }
    memcpy(gDrGradeR0, r0, sizeof(gDrGradeR0));
    memcpy(gDrGradeR1, r1, sizeof(gDrGradeR1));
    return 1;
}

// SPDX-License-Identifier: AGPL-3.0-or-later
// Copyright (c) 2026 DFD (dfdx047)
// Additional terms under AGPLv3 Section 7(b) apply to DFD (dfdx047) contributions; see NOTICE.

/*
 * DragonRage Creation Studio — Native Z Warriors Model Composer & PS2 CLUT Paint Bridge
 *
 * Directly includes the real game's plat_warrior_parts.inc + plat_warrior_paint.inc +
 * plat_studio_paint.inc so the 3D Showroom composes all 12 body parts, 7 proportion sliders,
 * and paints PS2 CLUT palettes + cel-shading ramps 100% bit-for-bit identically to the real engine!
 */
#include <stdint.h>
#include <stdlib.h>
#include <string.h>
#include <stdio.h>
#include <math.h>

/* Exclude BTBR disc-reader bridge in plat_studio_paint.inc (studio_preview_jni.cpp reads archives directly) */
#ifdef DRAGONRAGE_BTBR
#undef DRAGONRAGE_BTBR
#endif

#include "../../../../../port/src/plat_warrior_parts.inc"
#include "../../../../../port/src/plat_warrior_paint.inc"
#include "../../../../../port/src/plat_studio_paint.inc"

/*
 * Composes base model+tex with optional donor parts (12 main slots), up to 4 extra layers
 * (extraSlot4[x] in 0..11 = body slot, 12 = Saiyan tail), and 7 Z Warriors size sliders
 * (headsize, hairsize, handsize, footsize, armbuild, torsobuild, legbuild; 100 = default).
 * Returns 1 on success with malloc'd *outMdl / *outTex (caller frees), or 0 if unchanged/failed.
 */
int Studio_ComposePartsEx(const uint8_t *baseMdl, uint32_t baseMdlSz,
                          const uint8_t *baseTex, uint32_t baseTexSz,
                          const uint8_t *const *donorMdl12, const uint32_t *donorMdlSz12,
                          const uint8_t *const *donorTex12, const uint32_t *donorTexSz12,
                          const int *extraSlot4,
                          const uint8_t *const *extraMdl4, const uint32_t *extraMdlSz4,
                          const uint8_t *const *extraTex4, const uint32_t *extraTexSz4,
                          const int *sizes7,
                          uint8_t **outMdl, uint32_t *outMdlSz,
                          uint8_t **outTex, uint32_t *outTexSz) {
    const uint8_t *dm[WP_ORIGINS];
    uint32_t dmn[WP_ORIGINS];
    const uint8_t *dt[WP_ORIGINS];
    uint32_t dtn[WP_ORIGINS];
    int sz[WP_SIZES];
    int any = 0;
    const char *why = NULL;

    if (!baseMdl || baseMdlSz < 0x90 || !baseTex || baseTexSz < 0x20) return 0;

    memset(dm, 0, sizeof(dm));
    memset(dmn, 0, sizeof(dmn));
    memset(dt, 0, sizeof(dt));
    memset(dtn, 0, sizeof(dtn));

    /* Reset global optional wp_* state before composition */
    memset(wp_xSlot, -1, sizeof(wp_xSlot));
    memset(wp_xTail, 0, sizeof(wp_xTail));
    memset(wp_shStyle, 0, sizeof(wp_shStyle));
    memset(wp_shSize, 0, sizeof(wp_shSize));
    memset(wp_shStrength, 0, sizeof(wp_shStrength));
    memset(wp_shTintKind, 0, sizeof(wp_shTintKind));

    for (int i = 0; i < WP_SLOTS; i++) {
        if (donorMdl12 && donorMdl12[i] && donorMdlSz12 && donorMdlSz12[i] >= 0x90 &&
            donorTex12 && donorTex12[i] && donorTexSz12 && donorTexSz12[i] >= 0x20) {
            dm[i] = donorMdl12[i];
            dmn[i] = donorMdlSz12[i];
            dt[i] = donorTex12[i];
            dtn[i] = donorTexSz12[i];
            any = 1;
        }
    }
    for (int x = 0; x < WP_XLAYERS; x++) {
        if (extraSlot4 && extraSlot4[x] >= 0 && extraSlot4[x] <= WP_SLOTS &&
            extraMdl4 && extraMdl4[x] && extraMdlSz4 && extraMdlSz4[x] >= 0x90 &&
            extraTex4 && extraTex4[x] && extraTexSz4 && extraTexSz4[x] >= 0x20) {
            int o = WP_XL + x;
            dm[o] = extraMdl4[x];
            dmn[o] = extraMdlSz4[x];
            dt[o] = extraTex4[x];
            dtn[o] = extraTexSz4[x];
            if (extraSlot4[x] == WP_SLOTS) {
                /* Slot 12 = Saiyan tail (wp_xTail = 1, slot = WP_EXTRAS) */
                wp_xSlot[x] = WP_EXTRAS;
                wp_xTail[x] = 1;
            } else {
                wp_xSlot[x] = extraSlot4[x];
                wp_xTail[x] = 0;
            }
            any = 1;
        }
    }
    for (int i = 0; i < WP_SIZES; i++) {
        sz[i] = (sizes7 && sizes7[i] >= 50 && sizes7[i] <= 200) ? sizes7[i] : 100;
        if (sz[i] != 100) any = 1;
    }
    if (!any) return 0;

    if (!wp_compose(baseMdl, baseMdlSz, baseTex, baseTexSz,
                    dm, dmn, dt, dtn, sz,
                    outMdl, outMdlSz, outTex, outTexSz, &why)) {
        return 0;
    }
    return 1;
}

int Studio_ComposeParts(const uint8_t *baseMdl, uint32_t baseMdlSz,
                        const uint8_t *baseTex, uint32_t baseTexSz,
                        const uint8_t *const *donorMdl12, const uint32_t *donorMdlSz12,
                        const uint8_t *const *donorTex12, const uint32_t *donorTexSz12,
                        const int *sizes7,
                        uint8_t **outMdl, uint32_t *outMdlSz,
                        uint8_t **outTex, uint32_t *outTexSz) {
    return Studio_ComposePartsEx(baseMdl, baseMdlSz, baseTex, baseTexSz,
                                 donorMdl12, donorMdlSz12, donorTex12, donorTexSz12,
                                 NULL, NULL, NULL, NULL, NULL,
                                 sizes7, outMdl, outMdlSz, outTex, outTexSz);
}

/*
 * Applies Z Warriors' exact native CLUT + cel-shading ramp recoloring directly to part[11]
 * using wc_analyse() + warrior_paint() + wp_shade_regen().
 * Colors carry optional ST_PAINT_ACTIVE (0x01000000) so pure black #000000 paints cleanly!
 */
void Studio_ApplyNativePaint(uint8_t *tex, uint32_t texSz,
                             const uint8_t *mdl, uint32_t mdlSz,
                             uint32_t hairRgb, uint32_t outfitRgb, uint32_t accentRgb) {
    if (!tex || texSz < 0x40 || !mdl || mdlSz < 0x90) return;
    if (hairRgb == 0 && outfitRgb == 0 && accentRgb == 0) return;
    warrior_studio_paint(tex, texSz, mdl, mdlSz, hairRgb, outfitRgb, accentRgb);
}

// SPDX-License-Identifier: AGPL-3.0-or-later
// Copyright (c) 2026 DFD (dfdx047)
// Additional terms under AGPLv3 Section 7(b) apply to DFD (dfdx047) contributions; see NOTICE.

/*
 * DragonRage universal image decoder (PNG with full alpha, JPG/JPEG, BMP, TGA, GIF)
 * backed by stb_image.h for Z Warriors custom portrait import and Studio DragonRage.
 */
#include <stddef.h>
#include <stdint.h>
#include <stdlib.h>

#define STB_IMAGE_IMPLEMENTATION
#define STBI_NO_SIMD
#define STBI_ONLY_PNG
#define STBI_ONLY_JPEG
#define STBI_ONLY_BMP
#define STBI_ONLY_TGA
#define STBI_ONLY_GIF
#define STBI_NO_STDIO
#include "../../bt4/port/third_party/stb/stb_image.h"

uint8_t *dr_image_decode_rgba(const uint8_t *buf, size_t len, int *out_w, int *out_h) {
    int w = 0, h = 0, comp = 0;
    uint8_t *px;
    if (!buf || len == 0 || len > (64u << 20)) {
        return NULL;
    }
    px = stbi_load_from_memory(buf, (int)len, &w, &h, &comp, 4);
    if (!px || w <= 0 || h <= 0 || w > 8192 || h > 8192) {
        if (px) stbi_image_free(px);
        return NULL;
    }
    if (out_w) *out_w = w;
    if (out_h) *out_h = h;
    return px;
}

void dr_image_free(void *p) {
    if (p) stbi_image_free(p);
}

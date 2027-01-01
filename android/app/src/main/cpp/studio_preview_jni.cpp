// SPDX-License-Identifier: AGPL-3.0-or-later
// Copyright (c) 2026 DFD (dfdx047)
// Additional terms under AGPLv3 Section 7(b) apply to DFD (dfdx047) contributions; see NOTICE.

/*
 * DragonRage Creation Studio — Real Engine / Z Warriors 3D Preview (libstudiopreview.so)
 *
 * - Reads real PS2 .pak character models, animations, and stage arenas directly from the installed
 *   game disc (BT3 / BT4 PZS3US1.AFS, BTBR Beta 5 BETA5.BIN + PAK3BR1/3/4.AFS, or loose .pak files).
 * - Uses Z Warriors' real native wp_compose() (all 12 body parts + 7 proportion sliders) and
 *   warrior_studio_paint() (exact PS2 CLUT + cel-shading ramp recoloring) via studio_paint_bridge.c.
 * - Decodes real PS2 BPE-compressed skeletal animations (.pak anim archive) with exact two-bone
 *   VU1 skinning (mix(boneB*(p-pivotB), boneA*(p-pivotA), weight)) — ZERO T-pose!
 * - Decodes real PS2 Tenkaichi Ki Aura flame, spark, and lightning textures from common file 3
 *   and renders genuine billboarded billowing anime Ki flames + sparks + crackling lightning arcs
 *   around the animated skeleton — ZERO fake cone/cylinder!
 * - Renders real ISO/CHD Stage geometry, sky dome, live lighting/sky/fog, animated 3D weather
 *   particles (rain, snow, sandstorm, embers/lightning), and real-time arena boundary ring!
 */
#include <jni.h>
#include <android/log.h>
#include <GLES3/gl3.h>
#include <cmath>
#include <cstdint>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <algorithm>
#include <mutex>
#include <string>
#include <unordered_map>
#include <vector>
#include <dirent.h>
#include "dr_chd.h"

#define LOGI(...) __android_log_print(ANDROID_LOG_INFO,  "Studio3D", __VA_ARGS__)
#define LOGW(...) __android_log_print(ANDROID_LOG_WARN,  "Studio3D", __VA_ARGS__)
#define LOGE(...) __android_log_print(ANDROID_LOG_ERROR, "Studio3D", __VA_ARGS__)

extern "C" {
int Studio_ComposePartsEx(const uint8_t *baseMdl, uint32_t baseMdlSz,
                          const uint8_t *baseTex, uint32_t baseTexSz,
                          const uint8_t *const *donorMdl12, const uint32_t *donorMdlSz12,
                          const uint8_t *const *donorTex12, const uint32_t *donorTexSz12,
                          const int *extraSlot4,
                          const uint8_t *const *extraMdl4, const uint32_t *extraMdlSz4,
                          const uint8_t *const *extraTex4, const uint32_t *extraTexSz4,
                          const int *sizes7,
                          uint8_t **outMdl, uint32_t *outMdlSz,
                          uint8_t **outTex, uint32_t *outTexSz);
void Studio_ApplyNativePaint(uint8_t *tex, uint32_t texSz,
                             const uint8_t *mdl, uint32_t mdlSz,
                             uint32_t hairRgb, uint32_t outfitRgb, uint32_t accentRgb);
}

namespace {

static inline uint32_t rd_u32(const uint8_t *p) { uint32_t v; memcpy(&v, p, 4); return v; }
static inline uint16_t rd_u16(const uint8_t *p) { uint16_t v; memcpy(&v, p, 2); return v; }
static inline uint64_t rd_u64(const uint8_t *p) { uint64_t v; memcpy(&v, p, 8); return v; }
static inline float    rd_f32(const uint8_t *p) { float    v; memcpy(&v, p, 4); return v; }

// ---------------------------------------------------------------------------
// PS2 BPE Decompressor (exact port of src/sys/bpe.c)
// ---------------------------------------------------------------------------
static bool bpe_decode(const uint8_t *src, size_t srcAvail, std::vector<uint8_t> &out) {
    if (!src || srcAvail < 8) return false;
    int32_t rawSize = (int32_t)rd_u32(src);
    int32_t packSize = (int32_t)rd_u32(src + 4);
    if (rawSize < 148 || rawSize > 512 * 1024 || packSize <= 0 || (size_t)packSize + 8 > srcAvail) {
        return false;
    }
    out.assign((size_t)rawSize, 0);
    uint8_t left[256], right[256], stack[256];
    const uint8_t *in = src + 8;
    const uint8_t *inEnd = in + packSize;
    uint8_t *dst = out.data();
    uint8_t *dstEnd = dst + rawSize;
    while (in < inEnd && dst < dstEnd) {
        int count = *in++;
        for (int i = 0; i < 256; i++) left[i] = (uint8_t)i;
        int c = 0;
        for (;;) {
            if (count > 127) {
                c += count - 127;
                count = 0;
            }
            if (c >= 256) break;
            for (int i = 0; i <= count && c < 256; i++, c++) {
                if (in >= inEnd) return true;
                left[c] = *in++;
                if (c != left[c]) {
                    if (in >= inEnd) return true;
                    right[c] = *in++;
                }
            }
            if (c >= 256) break;
            if (in >= inEnd) return true;
            count = *in++;
        }
        if (in + 2 > inEnd) return true;
        int hi = *in++;
        int blockSize = *in++ + (hi << 8);
        int sp = 0;
        for (;;) {
            if (sp != 0) {
                c = stack[--sp];
            } else {
                if (blockSize-- <= 0 || in >= inEnd) break;
                c = *in++;
            }
            if (c == left[c]) {
                if (dst >= dstEnd) return true;
                *dst++ = (uint8_t)c;
            } else if (sp <= 253) {
                stack[sp++] = right[c];
                stack[sp++] = left[c];
            } else {
                return true;
            }
        }
    }
    return true;
}

// ---------------------------------------------------------------------------
// PS2 Math: Quaternion Unpack, Slerp, Matrix (exact match to src/sys/math3d.c)
// ---------------------------------------------------------------------------
struct Quat { float x, y, z, w; };

static void quat_unpack(Quat &out, uint64_t packed) {
    float v[4];
    int largest = (int)(packed >> 60) & 3;
    float sum = 0.0f;
    for (int i = 0; i < 3; i++) {
        uint32_t bits = (uint32_t)(packed >> (i * 20)) & 0xFFFFFu;
        v[i] = (bits * (1.0f / 1048575.0f) - 0.5f) * 1.41421356f;
        sum += v[i] * v[i];
    }
    float w = sqrtf(std::max(0.0f, 1.0f - sum));
    for (int i = 3; i > largest; i--) v[i] = v[i - 1];
    v[largest] = w;
    out = {v[0], v[1], v[2], v[3]};
}

static Quat quat_slerp(const Quat &a, const Quat &b, float t) {
    float dot = a.x * b.x + a.y * b.y + a.z * b.z + a.w * b.w;
    Quat bb = b;
    if (dot < 0.0f) {
        dot = -dot;
        bb = {-b.x, -b.y, -b.z, -b.w};
    }
    if (dot > 0.9995f) {
        Quat r{a.x + (bb.x - a.x) * t, a.y + (bb.y - a.y) * t, a.z + (bb.z - a.z) * t, a.w + (bb.w - a.w) * t};
        float l = sqrtf(r.x * r.x + r.y * r.y + r.z * r.z + r.w * r.w);
        if (l > 1e-6f) { r.x /= l; r.y /= l; r.z /= l; r.w /= l; }
        return r;
    }
    float th = acosf(std::clamp(dot, -1.0f, 1.0f));
    float st = sinf(th);
    float s0 = sinf((1.0f - t) * th) / st;
    float s1 = sinf(t * th) / st;
    return {a.x * s0 + bb.x * s1, a.y * s0 + bb.y * s1, a.z * s0 + bb.z * s1, a.w * s0 + bb.w * s1};
}

static void mat4_ident(float m[16]) {
    memset(m, 0, 64);
    m[0] = m[5] = m[10] = m[15] = 1.0f;
}

static void mat4_mul(float out[16], const float a[16], const float b[16]) {
    float r[16];
    for (int c = 0; c < 4; c++) {
        for (int row = 0; row < 4; row++) {
            r[c * 4 + row] = a[0 * 4 + row] * b[c * 4 + 0]
                           + a[1 * 4 + row] * b[c * 4 + 1]
                           + a[2 * 4 + row] * b[c * 4 + 2]
                           + a[3 * 4 + row] * b[c * 4 + 3];
        }
    }
    memcpy(out, r, 64);
}

static void quat_to_mtx(float out[16], const Quat &q) {
    float x = q.x, y = q.y, z = q.z, w = q.w;
    float xx = x * x, yy = y * y, zz = z * z;
    mat4_ident(out);
    // Exact layout of Quat_ToMtx in src/sys/math3d.c (column-major)
    out[0]  = 1.0f - 2.0f * yy - 2.0f * zz;
    out[1]  = 2.0f * x * y + 2.0f * w * z;
    out[2]  = 2.0f * x * z - 2.0f * w * y;
    out[4]  = 2.0f * x * y - 2.0f * w * z;
    out[5]  = 1.0f - 2.0f * xx - 2.0f * zz;
    out[6]  = 2.0f * y * z + 2.0f * w * x;
    out[8]  = 2.0f * x * z + 2.0f * w * y;
    out[9]  = 2.0f * y * z - 2.0f * w * x;
    out[10] = 1.0f - 2.0f * xx - 2.0f * yy;
}

static void mat4_persp(float m[16], float fovyRad, float aspect, float zn, float zf) {
    memset(m, 0, 64);
    float f = 1.0f / tanf(fovyRad * 0.5f);
    m[0] = f / std::max(0.1f, aspect);
    m[5] = f;
    m[10] = (zf + zn) / (zn - zf);
    m[11] = -1.0f;
    m[14] = (2.0f * zf * zn) / (zn - zf);
}

static void mat4_lookat(float m[16], float ex, float ey, float ez, float cx, float cy, float cz) {
    float fx = cx - ex, fy = cy - ey, fz = cz - ez;
    float fl = sqrtf(fx * fx + fy * fy + fz * fz);
    if (fl > 1e-6f) { fx /= fl; fy /= fl; fz /= fl; }
    float sx = -fz, sy = 0.0f, sz = fx;
    float sl = sqrtf(sx * sx + sz * sz);
    if (sl > 1e-6f) { sx /= sl; sz /= sl; } else { sx = 1; sz = 0; }
    float ux = sy * fz - sz * fy;
    float uy = sz * fx - sx * fz;
    float uz = sx * fy - sy * fx;
    mat4_ident(m);
    m[0] = sx; m[4] = sy; m[8] = sz;
    m[1] = ux; m[5] = uy; m[9] = uz;
    m[2] = -fx; m[6] = -fy; m[10] = -fz;
    m[12] = -(sx * ex + sy * ey + sz * ez);
    m[13] = -(ux * ex + uy * ey + uz * ez);
    m[14] = (fx * ex + fy * ey + fz * ez);
}

// ---------------------------------------------------------------------------
// PS2 GS VRAM bit-exact swizzle / unswizzle (4 MB scratchpad)
// ---------------------------------------------------------------------------
static const uint8_t kBlock32[4][8] = {
    {0, 1, 4, 5, 16, 17, 20, 21}, {2, 3, 6, 7, 18, 19, 22, 23},
    {8, 9, 12, 13, 24, 25, 28, 29}, {10, 11, 14, 15, 26, 27, 30, 31}
};
static const uint8_t kBlock16[8][4] = {
    {0, 2, 8, 10}, {1, 3, 9, 11}, {4, 6, 12, 14}, {5, 7, 13, 15},
    {16, 18, 24, 26}, {17, 19, 25, 27}, {20, 22, 28, 30}, {21, 23, 29, 31}
};
static const uint8_t kCol32[8][8] = {
    {0, 1, 4, 5, 8, 9, 12, 13}, {2, 3, 6, 7, 10, 11, 14, 15},
    {16, 17, 20, 21, 24, 25, 28, 29}, {18, 19, 22, 23, 26, 27, 30, 31},
    {32, 33, 36, 37, 40, 41, 44, 45}, {34, 35, 38, 39, 42, 43, 46, 47},
    {48, 49, 52, 53, 56, 57, 60, 61}, {50, 51, 54, 55, 58, 59, 62, 63}
};
static const uint8_t kCol16[8][16] = {
    {0, 2, 8, 10, 16, 18, 24, 26, 1, 3, 9, 11, 17, 19, 25, 27},
    {4, 6, 12, 14, 20, 22, 28, 30, 5, 7, 13, 15, 21, 23, 29, 31},
    {32, 34, 40, 42, 48, 50, 56, 58, 33, 35, 41, 43, 49, 51, 57, 59},
    {36, 38, 44, 46, 52, 54, 60, 62, 37, 39, 45, 47, 53, 55, 61, 63},
    {64, 66, 72, 74, 80, 82, 88, 90, 65, 67, 73, 75, 81, 83, 89, 91},
    {68, 70, 76, 78, 84, 86, 92, 94, 69, 71, 77, 79, 85, 87, 93, 95},
    {96, 98, 104, 106, 112, 114, 120, 122, 97, 99, 105, 107, 113, 115, 121, 123},
    {100, 102, 108, 110, 116, 118, 124, 126, 101, 103, 109, 111, 117, 119, 125, 127}
};
static const uint8_t kCol8First[4][16] = {
    {0, 4, 16, 20, 32, 36, 48, 52, 2, 6, 18, 22, 34, 38, 50, 54},
    {8, 12, 24, 28, 40, 44, 56, 60, 10, 14, 26, 30, 42, 46, 58, 62},
    {33, 37, 49, 53, 1, 5, 17, 21, 35, 39, 51, 55, 3, 7, 19, 23},
    {41, 45, 57, 61, 9, 13, 25, 29, 43, 47, 59, 63, 11, 15, 27, 31}
};
static const uint8_t kCol4First[4][32] = {
    {0, 8, 32, 40, 64, 72, 96, 104, 2, 10, 34, 42, 66, 74, 98, 106, 4, 12, 36, 44, 68, 76, 100, 108, 6, 14, 38, 46, 70, 78, 102, 110},
    {16, 24, 48, 56, 80, 88, 112, 120, 18, 26, 50, 58, 82, 90, 114, 122, 20, 28, 52, 60, 84, 92, 116, 124, 22, 30, 54, 62, 86, 94, 118, 126},
    {65, 73, 97, 105, 1, 9, 33, 41, 67, 75, 99, 107, 3, 11, 35, 43, 69, 77, 101, 109, 5, 13, 37, 45, 71, 79, 103, 111, 7, 15, 39, 47},
    {81, 89, 113, 121, 17, 25, 49, 57, 83, 91, 115, 123, 19, 27, 51, 59, 85, 93, 117, 125, 21, 29, 53, 61, 87, 95, 119, 127, 23, 31, 55, 63}
};

static uint8_t sCol8[16][16];
static uint16_t sCol4[16][32];
static bool sTablesReady = false;
static std::vector<uint32_t> sVram;

static void init_gs_tables() {
    if (sTablesReady) return;
    sTablesReady = true;
    for (int y = 0; y < 16; y++) {
        int col = y >> 2;
        for (int x = 0; x < 16; x++) {
            int sx = (col & 1) ? (x ^ 4) : x;
            sCol8[y][x] = (uint8_t)(kCol8First[y & 3][sx] + col * 64);
        }
        for (int x = 0; x < 32; x++) {
            int sx = (col & 1) ? (x ^ 4) : x;
            sCol4[y][x] = (uint16_t)(kCol4First[y & 3][sx] + col * 128);
        }
    }
    sVram.assign(1u << 20, 0);
}

static uint32_t vram_rw(uint32_t bp, uint32_t bw, uint32_t psm, uint32_t x, uint32_t y, bool write, uint32_t v) {
    if (bw == 0) bw = 1;
    uint32_t a;
    uint32_t *w;
    switch (psm) {
    case 0x02: case 0x0A:
        a = ((bp + ((y >> 1) & ~0x1Fu) * bw + ((x >> 1) & ~0x1Fu) + kBlock16[(y >> 3) & 7][(x >> 4) & 3]) << 7) + kCol16[y & 7][x & 15];
        w = &sVram[(a >> 1) & 0xFFFFFu];
        if (write) { *w = (*w & ~(0xFFFFu << ((a & 1) * 16))) | ((v & 0xFFFFu) << ((a & 1) * 16)); return 0; }
        return (*w >> ((a & 1) * 16)) & 0xFFFFu;
    case 0x13:
        a = ((bp + ((y >> 1) & ~0x1Fu) * (bw >> 1) + ((x >> 2) & ~0x1Fu) + kBlock32[(y >> 4) & 3][(x >> 4) & 7]) << 8) + sCol8[y & 15][x & 15];
        w = &sVram[(a >> 2) & 0xFFFFFu];
        if (write) { *w = (*w & ~(0xFFu << ((a & 3) * 8))) | ((v & 0xFFu) << ((a & 3) * 8)); return 0; }
        return (*w >> ((a & 3) * 8)) & 0xFFu;
    case 0x14:
        a = ((bp + ((y >> 2) & ~0x1Fu) * (bw >> 1) + ((x >> 2) & ~0x1Fu) + kBlock16[(y >> 4) & 7][(x >> 5) & 3]) << 9) + sCol4[y & 15][x & 31];
        w = &sVram[(a >> 3) & 0xFFFFFu];
        if (write) { *w = (*w & ~(0xFu << ((a & 7) * 4))) | ((v & 0xFu) << ((a & 7) * 4)); return 0; }
        return (*w >> ((a & 7) * 4)) & 0xFu;
    default:
        a = ((bp + (y & ~0x1Fu) * bw + ((x >> 1) & ~0x1Fu) + kBlock32[(y >> 3) & 3][(x >> 3) & 7]) << 6) + kCol32[y & 7][x & 7];
        w = &sVram[a & 0xFFFFFu];
        if (write) { *w = v; return 0; }
        return *w;
    }
}

static uint32_t expand_rgba(uint32_t c, uint32_t psm) {
    if (psm == 0x02 || psm == 0x0A) {
        uint32_t r = ((c >> 0) & 31) << 3;
        uint32_t g = ((c >> 5) & 31) << 3;
        uint32_t b = ((c >> 10) & 31) << 3;
        uint32_t a = (c & 0x8000u) ? 255u : 0u;
        return r | (g << 8) | (b << 16) | (a << 24);
    }
    uint32_t a = (c >> 24) & 0xFFu;
    a = (a >= 0x80u) ? 255u : (a << 1);
    return (c & 0x00FFFFFFu) | (a << 24);
}

static void gs_upload_packet(const uint8_t *pkt, size_t pktSize, uint32_t bp, uint32_t bltBits) {
    if (!pkt || pktSize <= 0x60) return;
    uint32_t dbw = bltBits & 0x3Fu;
    uint32_t dpsm = (bltBits >> 8) & 0x3Fu;
    if (dbw == 0) dbw = 1;
    uint32_t dsax = rd_u16(pkt + 0x24) & 0x7FFu;
    uint32_t dsay = rd_u16(pkt + 0x26) & 0x7FFu;
    uint32_t rrw = rd_u32(pkt + 0x30) & 0xFFFu;
    uint32_t rrh = rd_u32(pkt + 0x34) & 0xFFFu;
    if (rrw == 0 || rrh == 0 || rrw > 2048 || rrh > 2048) return;
    const uint8_t *src = pkt + 0x60;
    size_t imgBytes = pktSize - 0x60;
    if (dpsm == 0x14) {
        size_t idx = 0;
        for (uint32_t y = 0; y < rrh; y++) {
            for (uint32_t x = 0; x < rrw; x++, idx++) {
                if ((idx >> 1) >= imgBytes) return;
                uint32_t px = (idx & 1) ? ((src[idx >> 1] >> 4) & 0xFu) : (src[idx >> 1] & 0xFu);
                vram_rw(bp, dbw, dpsm, dsax + x, dsay + y, true, px);
            }
        }
    } else if (dpsm == 0x13) {
        size_t idx = 0;
        for (uint32_t y = 0; y < rrh; y++) {
            for (uint32_t x = 0; x < rrw; x++, idx++) {
                if (idx >= imgBytes) return;
                vram_rw(bp, dbw, dpsm, dsax + x, dsay + y, true, src[idx]);
            }
        }
    } else if (dpsm == 0x02 || dpsm == 0x0A) {
        size_t idx = 0;
        for (uint32_t y = 0; y < rrh; y++) {
            for (uint32_t x = 0; x < rrw; x++, idx++) {
                if (idx * 2 + 2 > imgBytes) return;
                vram_rw(bp, dbw, dpsm, dsax + x, dsay + y, true, rd_u16(src + idx * 2));
            }
        }
    } else {
        size_t idx = 0;
        for (uint32_t y = 0; y < rrh; y++) {
            for (uint32_t x = 0; x < rrw; x++, idx++) {
                if (idx * 4 + 4 > imgBytes) return;
                vram_rw(bp, dbw, dpsm, dsax + x, dsay + y, true, rd_u32(src + idx * 4));
            }
        }
    }
}

struct DecodedTex {
    int w = 0, h = 0;
    uint32_t tbp = 0, cbp = 0;
    std::vector<uint8_t> rgba;
};

static bool decode_tex_entry_base(const uint8_t *base, size_t baseSize,
                                  const uint8_t *tf, size_t tfSize, int idx, DecodedTex &out) {
    if (tfSize < 0x20) return false;
    uint32_t count = rd_u32(tf);
    uint32_t entOfs = rd_u32(tf + 4) * 4;
    if (entOfs == 0 && tfSize >= 0x20) entOfs = rd_u32(tf + 0x10) * 4;
    if (idx < 0 || (uint32_t)idx >= count || entOfs + (size_t)(idx + 1) * 0x40 > baseSize) return false;
    const uint8_t *e = base + entOfs + (size_t)idx * 0x40;
    uint32_t pixOfs = rd_u32(e + 0x00) * 4;
    uint32_t clutOfs = rd_u32(e + 0x04) * 4;
    uint32_t pixSize = rd_u32(e + 0x08);
    uint32_t clutSize = rd_u32(e + 0x0C);
    uint32_t pixBlt = rd_u32(e + 0x18);
    uint32_t clutBlt = rd_u32(e + 0x1C);
    uint32_t tbpOfs = rd_u32(e + 0x20);
    uint32_t cbpOfs = rd_u32(e + 0x24);
    uint64_t tex0 = rd_u64(e + 0x30);

    uint32_t tbw = (uint32_t)((tex0 >> 14) & 0x3Fu);
    uint32_t psm = (uint32_t)((tex0 >> 20) & 0x3Fu);
    uint32_t tw = 1u << ((tex0 >> 26) & 0xFu);
    uint32_t th = 1u << ((tex0 >> 30) & 0xFu);
    uint32_t cpsm = (uint32_t)((tex0 >> 51) & 0xFu);
    if (tw == 0 || th == 0 || tw > 1024 || th > 1024) return false;

    const uint32_t kTbp = 0x1000;
    const uint32_t kCbp = 0x3000;
    if (pixOfs > 0 && pixOfs < baseSize && pixSize > 0) {
        size_t bytes = (size_t)pixSize * 16;
        size_t avail = std::min<size_t>(bytes, baseSize - pixOfs);
        gs_upload_packet(base + pixOfs, avail, kTbp, pixBlt);
    }
    if (clutOfs > 0 && clutOfs < baseSize && clutSize > 0) {
        size_t bytes = (size_t)clutSize * 16;
        size_t avail = std::min<size_t>(bytes, baseSize - clutOfs);
        gs_upload_packet(base + clutOfs, avail, kCbp, clutBlt);
    }

    out.w = (int)tw;
    out.h = (int)th;
    out.tbp = tbpOfs;
    out.cbp = cbpOfs;
    out.rgba.resize((size_t)tw * th * 4);
    bool anyAlpha = false;
    for (uint32_t y = 0; y < th; y++) {
        for (uint32_t x = 0; x < tw; x++) {
            uint32_t c = vram_rw(kTbp, tbw, psm, x, y, false, 0);
            uint32_t rgba;
            if (psm == 0x14) {
                uint32_t pal = vram_rw(kCbp, 1, cpsm, c & 7u, c >> 3, false, 0);
                rgba = expand_rgba(pal, cpsm);
            } else if (psm == 0x13) {
                uint32_t ci = (c & 0xE7u) | ((c & 8u) << 1) | ((c & 0x10u) >> 1);
                uint32_t pal = vram_rw(kCbp, 1, cpsm, ci & 15u, ci >> 4, false, 0);
                rgba = expand_rgba(pal, cpsm);
            } else {
                rgba = expand_rgba(c, psm);
            }
            size_t o = ((size_t)y * tw + x) * 4;
            out.rgba[o + 0] = (uint8_t)(rgba & 0xFFu);
            out.rgba[o + 1] = (uint8_t)((rgba >> 8) & 0xFFu);
            out.rgba[o + 2] = (uint8_t)((rgba >> 16) & 0xFFu);
            uint8_t a = (uint8_t)((rgba >> 24) & 0xFFu);
            out.rgba[o + 3] = a;
            if (a > 0) anyAlpha = true;
        }
    }
    if (!anyAlpha) {
        for (size_t i = 3; i < out.rgba.size(); i += 4) out.rgba[i] = 255;
    }
    return true;
}

static bool decode_tex_entry(const uint8_t *tf, size_t tfSize, int idx, DecodedTex &out) {
    return decode_tex_entry_base(tf, tfSize, tf, tfSize, idx, out);
}

// ---------------------------------------------------------------------------
// PS2 Disc / AFS Reader (BT3, BT4, BTBR Beta 5)
// ---------------------------------------------------------------------------
static uint32_t btbr_lcg_xor_u16(uint8_t *buf, size_t byteLen, uint32_t seed) {
    for (size_t i = 0; i + 1 < byteLen; i += 2) {
        seed = seed * 0x0019660Du + 0x3C6EF35Fu;
        uint16_t v = (uint16_t)(buf[i] | ((uint16_t)buf[i + 1] << 8));
        v ^= (uint16_t)(seed >> 16);
        buf[i] = (uint8_t)(v & 0xFFu);
        buf[i + 1] = (uint8_t)(v >> 8);
    }
    return seed;
}

static bool read_file_slice(const std::string &path, uint64_t off, uint64_t len, std::vector<uint8_t> &out) {
    FILE *fp = fopen(path.c_str(), "rb");
    if (!fp) return false;
    if (fseeko(fp, (off_t)off, SEEK_SET) != 0) { fclose(fp); return false; }
    out.resize((size_t)len);
    size_t got = fread(out.data(), 1, (size_t)len, fp);
    fclose(fp);
    return got == (size_t)len;
}

static bool read_whole_file(const std::string &path, std::vector<uint8_t> &out) {
    FILE *fp = fopen(path.c_str(), "rb");
    if (!fp) return false;
    fseeko(fp, 0, SEEK_END);
    off_t sz = ftello(fp);
    if (sz <= 0 || sz > 64 * 1024 * 1024) { fclose(fp); return false; }
    fseeko(fp, 0, SEEK_SET);
    out.resize((size_t)sz);
    size_t got = fread(out.data(), 1, (size_t)sz, fp);
    fclose(fp);
    return got == (size_t)sz;
}

static bool read_afs_entry(const std::string &afsPath, int index0, std::vector<uint8_t> &out) {
    if (index0 < 0) return false;
    FILE *fp = fopen(afsPath.c_str(), "rb");
    if (!fp) return false;
    uint8_t hdr[8];
    if (fread(hdr, 1, 8, fp) != 8 || memcmp(hdr, "AFS", 3) != 0) { fclose(fp); return false; }
    uint32_t count = rd_u32(hdr + 4);
    if ((uint32_t)index0 >= count) { fclose(fp); return false; }
    if (fseeko(fp, 8 + (off_t)index0 * 8, SEEK_SET) != 0) { fclose(fp); return false; }
    uint8_t ent[8];
    if (fread(ent, 1, 8, fp) != 8) { fclose(fp); return false; }
    uint32_t off = rd_u32(ent);
    uint32_t sz = rd_u32(ent + 4);
    if (sz == 0 || sz > 32 * 1024 * 1024) { fclose(fp); return false; }
    if (fseeko(fp, (off_t)off, SEEK_SET) != 0) { fclose(fp); return false; }
    out.resize(sz);
    size_t got = fread(out.data(), 1, sz, fp);
    fclose(fp);
    return got == sz;
}

// ---------------------------------------------------------------------------
// Cached CHD & AFS Readers (supports loose .bin, disc/DATA/*.AFS, and *.CHD)
// ---------------------------------------------------------------------------
struct ChdMountCache {
    std::string dir;
    DrChd *chd = nullptr;
    bool tried = false;
};
static ChdMountCache sChdCache;

static DrChd *open_game_chd(const std::string &gameDataDir) {
    if (sChdCache.dir != gameDataDir) {
        if (sChdCache.chd) { dr_chd_close(sChdCache.chd); sChdCache.chd = nullptr; }
        sChdCache.dir = gameDataDir;
        sChdCache.tried = false;
    }
    if (!sChdCache.tried) {
        sChdCache.tried = true;
        std::string cand = gameDataDir + "/disc.chd";
        sChdCache.chd = dr_chd_open_path(cand.c_str());
        if (!sChdCache.chd) {
            // Also scan gameDataDir for any *.chd image
            DIR *dp = opendir(gameDataDir.c_str());
            if (dp) {
                struct dirent *de;
                while ((de = readdir(dp)) != nullptr) {
                    std::string nm(de->d_name);
                    if (nm.size() > 4) {
                        std::string tail = nm.substr(nm.size() - 4);
                        for (auto &ch : tail) ch = (char)tolower((unsigned char)ch);
                        if (tail == ".chd") {
                            sChdCache.chd = dr_chd_open_path((gameDataDir + "/" + nm).c_str());
                            if (sChdCache.chd) break;
                        }
                    }
                }
                closedir(dp);
            }
        }
        if (sChdCache.chd) {
            LOGI("Mounted CHD for Studio 3D preview from %s (%llu MB)",
                 gameDataDir.c_str(), (unsigned long long)(dr_chd_logical_size(sChdCache.chd) >> 20));
        }
    }
    return sChdCache.chd;
}

static bool read_chd_afs_entry(const std::string &gameDataDir, const std::string &isoAfsPath,
                               int index0, std::vector<uint8_t> &out) {
    if (index0 < 0) return false;
    DrChd *chd = open_game_chd(gameDataDir);
    if (!chd) return false;
    uint64_t afsOff = 0, afsSz = 0;
    if (!dr_chd_iso_find(chd, isoAfsPath.c_str(), &afsOff, &afsSz) || afsSz < 16) return false;
    uint8_t hdr[8];
    if (dr_chd_read(chd, afsOff, hdr, 8) != 8 || memcmp(hdr, "AFS", 3) != 0) return false;
    uint32_t count = rd_u32(hdr + 4);
    if ((uint32_t)index0 >= count) return false;
    uint8_t ent[8];
    if (dr_chd_read(chd, afsOff + 8 + (uint64_t)index0 * 8, ent, 8) != 8) return false;
    uint32_t off = rd_u32(ent), sz = rd_u32(ent + 4);
    if (sz == 0 || sz > 32u * 1024u * 1024u) return false;
    out.resize(sz);
    return dr_chd_read(chd, afsOff + (uint64_t)off, out.data(), sz) == (int64_t)sz;
}

static bool read_afs_or_chd(const std::string &gameDataDir, const std::string &afsUpperName,
                            int index0, std::vector<uint8_t> &out) {
    if (index0 < 0) return false;
    std::string afsPath = gameDataDir + "/disc/DATA/" + afsUpperName;
    if (read_afs_entry(afsPath, index0, out)) return true;
    return read_chd_afs_entry(gameDataDir, "DATA/" + afsUpperName, index0, out);
}

struct BtbrPtCache {
    std::string dir;
    std::vector<uint32_t> toc[5];
    bool fromChd[5] = {};
    uint64_t chdAfsOff[5] = {};
};
static BtbrPtCache sBtbrCache;

static bool read_btbr_entry(const std::string &gameDataDir, int ptid, int flid, std::vector<uint8_t> &out) {
    if (ptid < 0 || ptid > 4 || flid < 0) return false;
    std::string afsName = "PAK3BR" + std::to_string(ptid) + ".AFS";
    std::string afsPath = gameDataDir + "/disc/DATA/" + afsName;
    if (sBtbrCache.dir != gameDataDir) {
        sBtbrCache.dir = gameDataDir;
        for (int i = 0; i < 5; i++) {
            sBtbrCache.toc[i].clear();
            sBtbrCache.fromChd[i] = false;
            sBtbrCache.chdAfsOff[i] = 0;
        }
    }
    if (sBtbrCache.toc[ptid].empty()) {
        uint8_t first4[4] = {};
        bool ok4 = false;
        bool useChd = false;
        uint64_t afsOffChd = 0, afsSzChd = 0;
        FILE *af = fopen(afsPath.c_str(), "rb");
        if (af) {
            ok4 = (fread(first4, 1, 4, af) == 4);
            fclose(af);
        } else {
            DrChd *chd = open_game_chd(gameDataDir);
            if (chd && dr_chd_iso_find(chd, ("DATA/" + afsName).c_str(), &afsOffChd, &afsSzChd) && afsSzChd >= 16) {
                ok4 = (dr_chd_read(chd, afsOffChd, first4, 4) == 4);
                useChd = ok4;
            }
        }
        if (!ok4) return false;

        std::vector<uint8_t> beta5;
        std::string beta5Path = gameDataDir + "/disc/BOOT/BETA5.BIN";
        if (!read_whole_file(beta5Path, beta5)) {
            DrChd *chd = open_game_chd(gameDataDir);
            uint64_t bOff = 0, bSz = 0;
            if (chd && dr_chd_iso_find(chd, "BOOT/BETA5.BIN", &bOff, &bSz) && bSz >= 0x100 && bSz <= (16u << 20)) {
                beta5.resize((size_t)bSz);
                if (dr_chd_read(chd, bOff, beta5.data(), (size_t)bSz) != (int64_t)bSz) beta5.clear();
            }
        }
        if (beta5.size() < 0x100) return false;
        uint8_t entry[16];
        memcpy(entry, beta5.data() + 0xB0 + ptid * 16, 16);
        uint32_t seed2 = btbr_lcg_xor_u16(entry, 16, rd_u32(first4));
        uint32_t off = rd_u32(entry + 0), sz = rd_u32(entry + 4), end = rd_u32(entry + 8);
        if (off + sz != end || sz < 0x11A || sz > (4u << 20) || (size_t)end > beta5.size()) return false;
        std::vector<uint8_t> pt(beta5.begin() + off, beta5.begin() + end);
        btbr_lcg_xor_u16(pt.data(), sz, seed2);
        uint32_t nfiles = rd_u32(pt.data() + 8);
        if (nfiles == 0 || nfiles > 0x100000u || 0x11Au + (size_t)nfiles * 2u > sz) return false;
        uint16_t hdrScts = rd_u16(pt.data() + 0x118);
        uint64_t curSct = hdrScts;
        auto &t = sBtbrCache.toc[ptid];
        t.resize((size_t)nfiles * 2);
        for (uint32_t i = 0; i < nfiles; i++) {
            uint16_t scts = rd_u16(pt.data() + 0x11A + i * 2u);
            t[i * 2 + 0] = (uint32_t)(curSct * 2048u);
            t[i * 2 + 1] = (uint32_t)scts * 2048u;
            curSct += scts;
        }
        sBtbrCache.fromChd[ptid] = useChd;
        sBtbrCache.chdAfsOff[ptid] = afsOffChd;
    }
    const auto &t = sBtbrCache.toc[ptid];
    if ((size_t)flid * 2 + 1 >= t.size()) return false;
    uint32_t off = t[(size_t)flid * 2 + 0];
    uint32_t sz = t[(size_t)flid * 2 + 1];
    if (sz <= 2048 || sz > 32 * 1024 * 1024) return false;
    if (sBtbrCache.fromChd[ptid]) {
        DrChd *chd = open_game_chd(gameDataDir);
        if (!chd) return false;
        out.resize(sz);
        return dr_chd_read(chd, sBtbrCache.chdAfsOff[ptid] + (uint64_t)off, out.data(), sz) == (int64_t)sz;
    }
    return read_file_slice(afsPath, off, sz, out);
}

static bool get_pak_part(const std::vector<uint8_t> &pak, size_t idx, const uint8_t *&ptr, size_t &sz) {
    if (pak.size() < 16) return false;
    uint32_t count = rd_u32(pak.data());
    if (count == 0 || count > 600 || idx >= count) return false;
    if ((size_t)(count + 2) * 4 > pak.size()) return false;
    uint32_t o0 = rd_u32(pak.data() + 4 + idx * 4) & ~3u;
    uint32_t o1 = rd_u32(pak.data() + 4 + (idx + 1) * 4) & ~3u;
    if (o0 >= o1 || o1 > pak.size()) return false;
    ptr = pak.data() + o0;
    sz = o1 - o0;
    return true;
}

static bool valid_char_pak(const std::vector<uint8_t> &pak) {
    const uint8_t *m = nullptr, *t = nullptr;
    size_t ms = 0, ts = 0;
    return get_pak_part(pak, 2, m, ms) && ms >= 0x90 && get_pak_part(pak, 11, t, ts) && ts >= 0x20;
}

struct Bt4ModelCache {
    std::string dir;
    std::vector<uint16_t> counts;
    std::vector<int> starts;
};
static Bt4ModelCache sBt4Cache;

static bool read_bt4_part_file(const std::string &gameDataDir, int partNum, int index0, std::vector<uint8_t> &out) {
    if (partNum < 0 || partNum > 3 || index0 < 0) return false;
    char loose[512];
    snprintf(loose, sizeof(loose), "%s/pzs4us%d/%05d.bin", gameDataDir.c_str(), partNum, index0);
    if (read_whole_file(loose, out)) return true;
    std::string afsName = "PZS4US" + std::to_string(partNum) + ".AFS";
    return read_afs_or_chd(gameDataDir, afsName, index0, out);
}

static int bt4_model_file_id(const std::string &gameDataDir, int charaId, int costume0, bool damaged) {
    if (sBt4Cache.dir != gameDataDir) {
        sBt4Cache.dir = gameDataDir;
        sBt4Cache.counts.clear();
        sBt4Cache.starts.clear();
        std::vector<uint8_t> buf3;
        if (read_bt4_part_file(gameDataDir, 1, 3, buf3) && buf3.size() >= 0x48) {
            uint32_t first = rd_u32(buf3.data() + 4) & ~3u;
            uint32_t last  = rd_u32(buf3.data() + 8) & ~3u;
            if (first >= 12 && last > first && last <= buf3.size()) {
                int maxC = std::min<int>(300, (int)((last - first) / 0x3Cu));
                const uint8_t *tbl = buf3.data() + first;
                // Validate costume count offset in 0x3C ChrViewInfo entries (official BT4 uses +0x28; validate +0x0A fallback)
                auto validOffset = [&](size_t ofs) -> bool {
                    if (maxC < 16) return false;
                    int nonZero = 0;
                    for (int i = 0; i < 16; i++) {
                        uint16_t cnt = rd_u16(tbl + (size_t)i * 0x3Cu + ofs);
                        if (cnt > 16) return false;
                        if (cnt >= 1) nonZero++;
                    }
                    return nonZero >= 12;
                };
                size_t cntOfs = validOffset(0x28) ? 0x28 : (validOffset(0x0A) ? 0x0A : 0x28);
                int id = 0x1612;
                sBt4Cache.counts.resize(maxC);
                sBt4Cache.starts.resize(maxC);
                for (int i = 0; i < maxC; i++) {
                    uint16_t cnt = rd_u16(tbl + (size_t)i * 0x3Cu + cntOfs);
                    if (cnt > 16) { sBt4Cache.counts.resize(i); sBt4Cache.starts.resize(i); break; }
                    sBt4Cache.counts[i] = cnt;
                    sBt4Cache.starts[i] = id;
                    id += 2 * (int)cnt;
                }
                LOGI("BT4 roster table loaded: %zu fighters (cntOfs=0x%zX, first=0x%X)",
                     sBt4Cache.counts.size(), cntOfs, first);
            }
        }
    }
    if (charaId < 0 || (size_t)charaId >= sBt4Cache.counts.size() || sBt4Cache.counts[charaId] == 0) return -1;
    int cnt = (int)sBt4Cache.counts[charaId];
    int c = (costume0 >= 0 && costume0 < cnt) ? costume0 : 0;
    return sBt4Cache.starts[charaId] + c + (damaged ? cnt : 0);
}

static bool load_char_pak(const std::string &gameDataDir, const std::string &gameId,
                          int charaId, int costumeIdx, int damageLevel, std::vector<uint8_t> &out) {
    if (charaId < 0) charaId = 1;
    bool damaged = (damageLevel == 1 || damageLevel == 2);
    // costumeIdx: 0 = default (1p), 1..10 = specific costume 1p..10p
    int cos0 = (costumeIdx > 0) ? (costumeIdx - 1) : 0;

    if (gameId == "btbr") {
        int ptid = (charaId < 165) ? 3 : 4;
        int base = (charaId < 165) ? (charaId * 40 + (charaId >= 80 ? 10 : 0)) : ((charaId - 165) * 45);
        int stride = (charaId == 79) ? 10 : 8;
        int c = std::clamp(cos0, 0, stride - 1);
        int tries[4] = {
            base + c + (damaged ? stride : 0),
            base + c,
            base + (damaged ? stride : 0),
            base
        };
        for (int slot : tries) {
            if (read_btbr_entry(gameDataDir, ptid, slot, out) && valid_char_pak(out)) return true;
        }
        return false;
    }

    if (gameId == "bt4") {
        const int kUs2First = 0xD48;
        int tries[4] = {
            bt4_model_file_id(gameDataDir, charaId, cos0, damaged),
            bt4_model_file_id(gameDataDir, charaId, cos0, false),
            bt4_model_file_id(gameDataDir, charaId, 0, damaged),
            bt4_model_file_id(gameDataDir, charaId, 0, false)
        };
        for (int fileId : tries) {
            if (fileId <= 0) continue;
            bool ok = (fileId >= kUs2First)
                ? read_bt4_part_file(gameDataDir, 2, fileId - kUs2First, out)
                : read_bt4_part_file(gameDataDir, 1, fileId - 1, out);
            if (ok && valid_char_pak(out)) return true;
        }
        return false; // NEVER fall through to BT3 PZS3US1.AFS for BT4!
    }

    // BT3 (loose pzs3us1, disc/DATA/PZS3US1.AFS, or disc.chd)
    int c = std::clamp(cos0, 0, 3);
    int tries[4] = {
        0x590 + charaId * 10 + c + (damaged ? 4 : 0),
        0x590 + charaId * 10 + c,
        0x590 + charaId * 10 + (damaged ? 4 : 0),
        0x590 + charaId * 10
    };
    for (int fileId : tries) {
        int idx0 = fileId - 1;
        char loose[512];
        snprintf(loose, sizeof(loose), "%s/pzs3us1/%05d.bin", gameDataDir.c_str(), idx0);
        if (read_whole_file(loose, out) && valid_char_pak(out)) return true;
        if (read_afs_or_chd(gameDataDir, "PZS3US1.AFS", idx0, out) && valid_char_pak(out)) return true;
    }
    return false;
}

static bool load_char_anim_pak(const std::string &gameDataDir, const std::string &gameId,
                               int charaId, std::vector<uint8_t> &out) {
    if (charaId < 0) charaId = 1;
    if (gameId == "btbr") {
        int ptid = (charaId < 165) ? 3 : 4;
        int base = (charaId < 165) ? (charaId * 40 + (charaId >= 80 ? 10 : 0)) : ((charaId - 165) * 45);
        int stride = (charaId == 79) ? 10 : 8;
        int slot = base + stride * 2;
        if (read_btbr_entry(gameDataDir, ptid, slot, out) && out.size() > 1024) return true;
        return read_btbr_entry(gameDataDir, 3, 1 * 40 + 16, out);
    }
    if (gameId == "bt4") {
        const int kUs2First = 0xD48;
        int idA = 0x141E + charaId;
        if (read_bt4_part_file(gameDataDir, 2, idA - kUs2First, out) && out.size() > 1024) return true;
        int idB = 0x141E + 1;
        return read_bt4_part_file(gameDataDir, 2, idB - kUs2First, out) && out.size() > 1024;
    }
    int idx0 = (0x590 + charaId * 10 + 8) - 1;
    char loose[512];
    snprintf(loose, sizeof(loose), "%s/pzs3us1/%05d.bin", gameDataDir.c_str(), idx0);
    if (read_whole_file(loose, out) && out.size() > 1024) return true;
    if (read_afs_or_chd(gameDataDir, "PZS3US1.AFS", idx0, out) && out.size() > 1024) return true;
    return read_afs_or_chd(gameDataDir, "PZS3US1.AFS", (0x590 + 1 * 10 + 8) - 1, out);
}

static bool load_common_fx_pak(const std::string &gameDataDir, const std::string &gameId,
                               std::vector<uint8_t> &out) {
    if (gameId == "btbr") {
        return read_btbr_entry(gameDataDir, 1, 2, out) && out.size() > 4096;
    }
    if (gameId == "bt4") {
        return read_bt4_part_file(gameDataDir, 1, 2, out) && out.size() > 4096;
    }
    char loose[512];
    snprintf(loose, sizeof(loose), "%s/pzs3us1/00002.bin", gameDataDir.c_str());
    if (read_whole_file(loose, out) && out.size() > 4096) return true;
    return read_afs_or_chd(gameDataDir, "PZS3US1.AFS", 2, out) && out.size() > 4096;
}

static bool load_stage_pak(const std::string &gameDataDir, const std::string &gameId,
                           int stageId, const std::string &customPakPath, std::vector<uint8_t> &out) {
    if (!customPakPath.empty() && read_whole_file(customPakPath, out)) return true;
    if (stageId < 0) stageId = 0;
    if (gameId == "btbr") {
        static const int16_t kMap[4] = { 0x0171, 0x0569, 0x039F, 0x03A5 };
        int bucket = (stageId >= 0x26 ? 1 : 0) + (stageId >= 0x45 ? 1 : 0) + (stageId >= 0x47 ? 1 : 0);
        int fid = stageId + (int)kMap[bucket];
        if (read_btbr_entry(gameDataDir, 1, fid - 1, out) && out.size() > 65536) return true;
        return read_btbr_entry(gameDataDir, 1, 0x0171 - 1, out);
    }
    if (gameId == "bt4") {
        if (read_bt4_part_file(gameDataDir, 1, 1522 + stageId, out) && out.size() > 65536) return true;
        return read_bt4_part_file(gameDataDir, 1, 1522, out) && out.size() > 65536;
    }
    int idx0 = (0x171 + stageId) - 1;
    char loose[512];
    snprintf(loose, sizeof(loose), "%s/pzs3us1/%05d.bin", gameDataDir.c_str(), idx0);
    if (read_whole_file(loose, out)) return true;
    if (read_afs_or_chd(gameDataDir, "PZS3US1.AFS", idx0, out)) return true;
    return read_afs_or_chd(gameDataDir, "PZS3US1.AFS", 0x0171 - 1, out);
}

// ---------------------------------------------------------------------------
// 3D Geometry & Real PS2 Skeletal Animation Structures
// ---------------------------------------------------------------------------
struct MeshVertex {
    float x, y, z;
    float nx, ny, nz;
    float u, v;
    float r, g, b, a;
    float partTag;
};

struct SkinVertex {
    float bx, by, bz, weight; // PS2 bind-pose position & two-bone weight
    float bnx, bny, bnz;      // PS2 bind-pose normal
    float u, v;
    int16_t boneRec;          // index into scene.bones[]
    int16_t parentRec;        // parent index into scene.bones[] (or boneRec if root)
    float partTag;
};

struct BoneInfo {
    int nodeId = 0;
    int parentIdx = -1;
    float origin[3] = {0, 0, 0};       // pivotA in PS2 model space
    float parentOrigin[3] = {0, 0, 0}; // pivotB in PS2 model space
    float rest[3] = {0, 0, 0};         // local rest translation from parent
    float worldMtx[16];
    float parentMtx[16];
};

struct DecodedAnimClip {
    std::vector<uint8_t> data;
    float length = 0.0f;
    bool valid() const { return data.size() >= 0x94 && length > 0.0f; }
};

struct DrawGroup {
    int texIdx = -1;
    std::vector<MeshVertex> verts;
    std::vector<SkinVertex> skinVerts;
    GLuint vbo = 0;
    GLuint texId = 0;
    int vertCount = 0;
    bool transparent = false;
    bool isSky = false;
};

struct ParsedScene {
    bool isStage = false;
    std::vector<uint8_t> rawMdl;
    std::vector<uint8_t> rawTex;
    std::vector<DecodedTex> textures;
    std::vector<DrawGroup> groups;
    std::vector<BoneInfo> bones;
    DecodedAnimClip clips[5]; // 0=Combate, 1=Carregar Ki, 2=Ataque, 3=Especial, 4=Vitória
    float animFrame = 0.0f;
    int activePose = -1;
    // Normalization transform (maps PS2 character units to ~1.80 OpenGL Y-up units)
    float normScale = 0.055f;
    float baseMinY = 0.0f;
    float centerX = 0.0f, centerY = 0.90f, centerZ = 0.0f;
    float radius = 1.05f;
    float minY = 0.0f, maxY = 1.80f;
    // Live animated emitter anchor points (in normalized OpenGL Y-up space)
    std::vector<float> auraAnchors; // triples (x, y, z)
};

// Sample PS2 BobjAnim track (exact match to src/battle/bobj_a.c)
static void sample_anim_track(const uint8_t *anim, size_t animSz, uint16_t trackWordOfs,
                              float frame, const float rest[3], float outPos[3], Quat &outRot) {
    outPos[0] = rest[0]; outPos[1] = rest[1]; outPos[2] = rest[2];
    outRot = {0, 0, 0, 1};
    size_t trkOfs = (size_t)trackWordOfs * 4u;
    if (trkOfs == 0 || trkOfs + 4 > animSz) return;

    const uint8_t *trk = anim + trkOfs;
    uint16_t flags = rd_u16(trk + 0);
    uint16_t count = rd_u16(trk + 2);
    if (count == 0 || count > 2048) return;

    bool rotOnly = (flags & 1u) != 0;
    if (rotOnly) {
        size_t keysOfs = trkOfs + 4;
        size_t timesOfs = trkOfs + 4 + (size_t)count * 8u;
        if (timesOfs + (size_t)count * 2u > animSz) return;
        if (count == 1) {
            uint64_t q64 = (uint64_t)rd_u32(anim + keysOfs) | ((uint64_t)rd_u32(anim + keysOfs + 4) << 32);
            quat_unpack(outRot, q64);
            return;
        }
        const uint8_t *times = anim + timesOfs;
        for (int j = 1; j < (int)count; j++) {
            float t0 = (float)rd_u16(times + (j - 1) * 2);
            float t1 = (float)rd_u16(times + j * 2);
            if (frame <= t0) {
                size_t k0 = keysOfs + (size_t)(j - 1) * 8u;
                quat_unpack(outRot, (uint64_t)rd_u32(anim + k0) | ((uint64_t)rd_u32(anim + k0 + 4) << 32));
                return;
            }
            if (frame < t1 && t1 > t0) {
                float u = (frame - t0) / (t1 - t0);
                size_t k0 = keysOfs + (size_t)(j - 1) * 8u;
                size_t k1 = keysOfs + (size_t)j * 8u;
                Quat qa, qb;
                quat_unpack(qa, (uint64_t)rd_u32(anim + k0) | ((uint64_t)rd_u32(anim + k0 + 4) << 32));
                quat_unpack(qb, (uint64_t)rd_u32(anim + k1) | ((uint64_t)rd_u32(anim + k1 + 4) << 32));
                outRot = quat_slerp(qa, qb, u);
                return;
            }
            if (frame == t1 || j == (int)count - 1) {
                size_t k1 = keysOfs + (size_t)j * 8u;
                quat_unpack(outRot, (uint64_t)rd_u32(anim + k1) | ((uint64_t)rd_u32(anim + k1 + 4) << 32));
                if (frame == t1) return;
            }
        }
    } else {
        // Full track: BobjKey (0x18 bytes each: x,y,z, u32 frame, u32 lo, u32 hi)
        size_t keysOfs = trkOfs + 4;
        if (keysOfs + (size_t)count * 0x18u > animSz) return;
        auto readKey = [&](int idx, float p[3], Quat &q, float &kf) {
            const uint8_t *kp = anim + keysOfs + (size_t)idx * 0x18u;
            p[0] = rd_f32(kp + 0); p[1] = rd_f32(kp + 4); p[2] = rd_f32(kp + 8);
            kf = (float)rd_u32(kp + 12);
            uint64_t q64 = (uint64_t)rd_u32(kp + 16) | ((uint64_t)rd_u32(kp + 20) << 32);
            quat_unpack(q, q64);
        };
        if (count == 1) {
            float dummy;
            readKey(0, outPos, outRot, dummy);
            return;
        }
        for (int j = 1; j < (int)count; j++) {
            float p0[3], p1[3], t0, t1;
            Quat q0, q1;
            readKey(j - 1, p0, q0, t0);
            readKey(j,     p1, q1, t1);
            if (frame <= t0) {
                memcpy(outPos, p0, 12); outRot = q0; return;
            }
            if (frame < t1 && t1 > t0) {
                float u = (frame - t0) / (t1 - t0);
                for (int k = 0; k < 3; k++) outPos[k] = p0[k] + (p1[k] - p0[k]) * u;
                outRot = quat_slerp(q0, q1, u);
                return;
            }
            if (frame == t1 || j == (int)count - 1) {
                memcpy(outPos, p1, 12); outRot = q1;
                if (frame == t1) return;
            }
        }
    }
}

static void decode_char_textures(ParsedScene &scene, uint32_t hairRgb, uint32_t outfitRgb, uint32_t accentRgb) {
    scene.textures.clear();
    if (scene.rawTex.size() < 0x20 || scene.rawMdl.size() < 0x90) return;

    // Make a working copy of rawTex and run Z Warriors' EXACT native PS2 CLUT + ramp recolorer!
    std::vector<uint8_t> paintedTex = scene.rawTex;
    if (hairRgb != 0 || outfitRgb != 0 || accentRgb != 0) {
        Studio_ApplyNativePaint(paintedTex.data(), (uint32_t)paintedTex.size(),
                                scene.rawMdl.data(), (uint32_t)scene.rawMdl.size(),
                                hairRgb, outfitRgb, accentRgb);
    }

    uint32_t texCount = rd_u32(paintedTex.data());
    uint8_t baseTexCount = scene.rawMdl[0x4F];
    if (baseTexCount > 0 && baseTexCount < texCount) texCount = std::max<uint32_t>(baseTexCount, 1u);
    for (uint32_t i = 0; i < texCount && i < 128; i++) {
        DecodedTex dt;
        if (decode_tex_entry(paintedTex.data(), paintedTex.size(), (int)i, dt)) {
            scene.textures.push_back(std::move(dt));
        } else {
            scene.textures.emplace_back();
        }
    }
}

static bool load_anim_clip(const std::vector<uint8_t> &animPak, const int *candidates, int numCand, DecodedAnimClip &out) {
    out.data.clear();
    out.length = 0.0f;
    for (int i = 0; i < numCand; i++) {
        int animId = candidates[i];
        const uint8_t *part = nullptr;
        size_t partSz = 0;
        if (!get_pak_part(animPak, (size_t)(animId + 1), part, partSz) || partSz < 16) continue;
        std::vector<uint8_t> dec;
        if (bpe_decode(part, partSz, dec) && dec.size() >= 0x94) {
            uint16_t len = rd_u16(dec.data() + 2);
            if (len >= 1 && len <= 1200) {
                out.data = std::move(dec);
                out.length = (float)len;
                return true;
            }
        }
    }
    return false;
}

static void evaluate_character_pose(ParsedScene &scene, int poseIdx, float dtSec, float animPhase) {
    if (scene.isStage || scene.bones.empty()) return;
    int pIdx = std::clamp(poseIdx, 0, 4);
    const DecodedAnimClip &clip = scene.clips[pIdx].valid() ? scene.clips[pIdx] : scene.clips[0];

    if (scene.activePose != pIdx) {
        scene.activePose = pIdx;
        scene.animFrame = 0.0f;
    }
    if (clip.valid()) {
        // PS2 BT3 animations run at 30 Hz
        scene.animFrame += dtSec * 30.0f;
        if (scene.animFrame >= clip.length) {
            scene.animFrame = fmodf(scene.animFrame, std::max(1.0f, clip.length));
        }
    }

    // Build real hierarchical PS2 bone matrices (exact BtlObjPose_CalcMatrices!)
    const uint8_t *animBytes = clip.valid() ? clip.data.data() : nullptr;
    size_t animSz = clip.valid() ? clip.data.size() : 0;

    for (size_t i = 0; i < scene.bones.size(); i++) {
        BoneInfo &b = scene.bones[i];
        float parentM[16];
        if (b.parentIdx >= 0 && b.parentIdx < (int)i) {
            memcpy(parentM, scene.bones[b.parentIdx].worldMtx, 64);
        } else {
            mat4_ident(parentM);
        }
        memcpy(b.parentMtx, parentM, 64);

        float localPos[3] = {b.rest[0], b.rest[1], b.rest[2]};
        Quat localRot = {0, 0, 0, 1};

        if (animBytes && b.nodeId >= 0 && b.nodeId < 71) {
            uint16_t trkOfs = rd_u16(animBytes + 6 + (size_t)b.nodeId * 2u);
            if (trkOfs != 0) {
                sample_anim_track(animBytes, animSz, trkOfs, scene.animFrame, b.rest, localPos, localRot);
                // Keep character anchored horizontally at X=0, Z=0 so attack/victory animations don't walk off-screen!
                if (b.nodeId == 0) {
                    localPos[0] = 0.0f;
                    localPos[2] = 0.0f;
                }
            }
        } else if (b.nodeId >= 0x47) {
            // Subtle natural anime hair / cape / tail sway on chain bones!
            float sway = sinf(animPhase * 3.8f + (float)(b.nodeId & 7) * 0.9f) * 0.035f;
            float sa = sinf(sway * 0.5f), ca = cosf(sway * 0.5f);
            localRot = {sa, 0.0f, sa * 0.4f, ca};
        }

        float localM[16];
        quat_to_mtx(localM, localRot);
        localM[12] = localPos[0];
        localM[13] = localPos[1];
        localM[14] = localPos[2];
        mat4_mul(b.worldMtx, parentM, localM);
    }

    // Two-bone skinning (exact PS2 VU1 vu0.vert formula) + foot-grounding in normalized OpenGL space
    float minYRaw = 1e9f, maxYRaw = -1e9f;
    float sumX = 0.0f, sumZ = 0.0f;
    int footCount = 0;

    // Sample skeleton feet (nodes 11 & 15) & hips (node 0) for stable grounding without jitter
    for (const auto &b : scene.bones) {
        if (b.nodeId == 11 || b.nodeId == 15) {
            float gy = -b.worldMtx[13];
            minYRaw = std::min(minYRaw, gy);
            sumX += b.worldMtx[12];
            sumZ += -b.worldMtx[14];
            footCount++;
        }
    }

    float sc = scene.normScale;
    float cxRaw = (footCount > 0) ? (sumX / footCount) : 0.0f;
    float czRaw = (footCount > 0) ? (sumZ / footCount) : 0.0f;

    // Transform all skinned vertices into world-normalized OpenGL Y-up coordinates
    float realMinY = 1e9f, realMaxY = -1e9f;
    for (auto &g : scene.groups) {
        g.verts.resize(g.skinVerts.size());
        for (size_t i = 0; i < g.skinVerts.size(); i++) {
            const SkinVertex &sv = g.skinVerts[i];
            const BoneInfo &ba = scene.bones[sv.boneRec];
            const BoneInfo &bb = scene.bones[sv.parentRec];
            float w = std::clamp(sv.weight, 0.0f, 1.0f);

            // Bone A transform: boneA * (pos - pivotA)
            float dax = sv.bx - ba.origin[0], day = sv.by - ba.origin[1], daz = sv.bz - ba.origin[2];
            const float *mA = ba.worldMtx;
            float pax = mA[0] * dax + mA[4] * day + mA[8]  * daz + mA[12];
            float pay = mA[1] * dax + mA[5] * day + mA[9]  * daz + mA[13];
            float paz = mA[2] * dax + mA[6] * day + mA[10] * daz + mA[14];

            // Bone B transform: parentMtx * (pos - pivotB)
            float dbx = sv.bx - ba.parentOrigin[0], dby = sv.by - ba.parentOrigin[1], dbz = sv.bz - ba.parentOrigin[2];
            const float *mB = ba.parentMtx;
            float pbx = mB[0] * dbx + mB[4] * dby + mB[8]  * dbz + mB[12];
            float pby = mB[1] * dbx + mB[5] * dby + mB[9]  * dbz + mB[13];
            float pbz = mB[2] * dbx + mB[6] * dby + mB[10] * dbz + mB[14];
            (void)bb;

            float px = pbx + (pax - pbx) * w;
            float py = pby + (pay - pby) * w;
            float pz = pbz + (paz - pbz) * w;

            // Normal skinning
            float nax = mA[0] * sv.bnx + mA[4] * sv.bny + mA[8]  * sv.bnz;
            float nay = mA[1] * sv.bnx + mA[5] * sv.bny + mA[9]  * sv.bnz;
            float naz = mA[2] * sv.bnx + mA[6] * sv.bny + mA[10] * sv.bnz;
            float nbx = mB[0] * sv.bnx + mB[4] * sv.bny + mB[8]  * sv.bnz;
            float nby = mB[1] * sv.bnx + mB[5] * sv.bny + mB[9]  * sv.bnz;
            float nbz = mB[2] * sv.bnx + mB[6] * sv.bny + mB[10] * sv.bnz;
            float nx = nbx + (nax - nbx) * w;
            float ny = nby + (nay - nby) * w;
            float nz = nbz + (naz - nbz) * w;

            // Convert PS2 (Y-down, -Z forward) -> OpenGL (Y-up, +Z forward)
            MeshVertex &mv = g.verts[i];
            mv.x = (px - cxRaw) * sc;
            mv.y = (-py) * sc;
            mv.z = (-pz - czRaw) * sc;
            mv.nx = nx;
            mv.ny = -ny;
            mv.nz = -nz;
            mv.u = sv.u;
            mv.v = sv.v;
            mv.r = mv.g = mv.b = mv.a = 1.0f;
            mv.partTag = sv.partTag;

            realMinY = std::min(realMinY, mv.y);
            realMaxY = std::max(realMaxY, mv.y);
        }
    }

    // Shift Y so the lowest foot rests cleanly on Y = 0
    if (realMinY < 1e8f) {
        for (auto &g : scene.groups) {
            for (auto &mv : g.verts) mv.y -= realMinY;
        }
        scene.minY = 0.0f;
        scene.maxY = std::max(0.5f, realMaxY - realMinY);
        scene.centerX = 0.0f;
        scene.centerY = scene.maxY * 0.50f;
        scene.centerZ = 0.0f;
    }

    // Update live aura emitter anchors directly from the animated skeleton bones!
    scene.auraAnchors.clear();
    for (const auto &b : scene.bones) {
        if (b.nodeId == 0 || b.nodeId == 16 || b.nodeId == 17 || b.nodeId == 18 || b.nodeId == 32 ||
            b.nodeId == 19 || b.nodeId == 33 || b.nodeId == 20 || b.nodeId == 34 ||
            b.nodeId == 9 || b.nodeId == 13 || b.nodeId == 46 || b.nodeId == 47) {
            float ax = (b.worldMtx[12] - cxRaw) * sc;
            float ay = (-b.worldMtx[13]) * sc - (realMinY < 1e8f ? realMinY : 0.0f);
            float az = (-b.worldMtx[14] - czRaw) * sc;
            scene.auraAnchors.push_back(ax);
            scene.auraAnchors.push_back(std::max(0.05f, ay));
            scene.auraAnchors.push_back(az);
        }
    }
    if (scene.auraAnchors.empty()) {
        scene.auraAnchors = {0.0f, 0.45f, 0.0f, 0.0f, 0.95f, 0.0f, 0.0f, 1.35f, 0.0f};
    }
}

static bool parse_character_scene(const std::string &gameDataDir, const std::string &gameId,
                                  int bodyId, int costumeIdx, int damageLevel,
                                  const int partIds12[12],
                                  const int extraSlots4[4], const int extraFighters4[4], const int extraCostumes4[4],
                                  const int sizes7[7],
                                  const std::string &customBodyPak,
                                  uint32_t hairRgb, uint32_t outfitRgb, uint32_t accentRgb,
                                  ParsedScene &scene) {
    std::vector<uint8_t> bodyPak;
    bool usingCustomBody = false;
    if (!customBodyPak.empty() && read_whole_file(customBodyPak, bodyPak) && valid_char_pak(bodyPak)) {
        usingCustomBody = true;
        LOGI("Loaded custom imported character PAK: %s (%zu bytes)", customBodyPak.c_str(), bodyPak.size());
    } else if (!load_char_pak(gameDataDir, gameId, bodyId, costumeIdx, damageLevel, bodyPak)) {
        LOGW("Failed to load char pak bodyId=%d cos=%d dmg=%d game=%s", bodyId, costumeIdx, damageLevel, gameId.c_str());
        return false;
    }

    const uint8_t *baseMdl = nullptr, *baseTex = nullptr;
    size_t baseMdlSz = 0, baseTexSz = 0;
    if (!get_pak_part(bodyPak, 2, baseMdl, baseMdlSz) || baseMdlSz < 0x90) return false;
    if (!get_pak_part(bodyPak, 11, baseTex, baseTexSz) || baseTexSz < 0x20) return false;

    // Load any requested donor parts (all 12 Z Warriors slots!) respecting costume/damage (fallback to 0)
    // and never skipping partIds12[s] == bodyId when external customBodyPak is active!
    std::vector<std::vector<uint8_t>> donorPaks(12);
    const uint8_t *dMdl[12] = {};
    uint32_t dMdlSz[12] = {};
    const uint8_t *dTex[12] = {};
    uint32_t dTexSz[12] = {};
    bool anyCompose = false;
    for (int s = 0; s < 12; s++) {
        if (partIds12[s] >= 0 && (usingCustomBody || partIds12[s] != bodyId)) {
            bool ok = load_char_pak(gameDataDir, gameId, partIds12[s], costumeIdx, damageLevel, donorPaks[s]);
            if (!ok) ok = load_char_pak(gameDataDir, gameId, partIds12[s], 0, 0, donorPaks[s]);
            if (ok) {
                const uint8_t *dm = nullptr, *dt = nullptr;
                size_t dms = 0, dts = 0;
                if (get_pak_part(donorPaks[s], 2, dm, dms) && get_pak_part(donorPaks[s], 11, dt, dts)) {
                    dMdl[s] = dm; dMdlSz[s] = (uint32_t)dms;
                    dTex[s] = dt; dTexSz[s] = (uint32_t)dts;
                    anyCompose = true;
                }
            }
        }
    }

    // Load up to 4 extra layers (including Saiyan tail slot == 12!)
    std::vector<std::vector<uint8_t>> extraPaks(4);
    int xSlots[4] = {-1, -1, -1, -1};
    const uint8_t *xMdl[4] = {};
    uint32_t xMdlSz[4] = {};
    const uint8_t *xTex[4] = {};
    uint32_t xTexSz[4] = {};
    for (int x = 0; x < 4; x++) {
        if (extraSlots4[x] >= 0 && extraSlots4[x] <= 12 && extraFighters4[x] >= 0) {
            int xCos = extraCostumes4[x] > 0 ? extraCostumes4[x] : costumeIdx;
            bool ok = load_char_pak(gameDataDir, gameId, extraFighters4[x], xCos, damageLevel, extraPaks[x]);
            if (!ok) ok = load_char_pak(gameDataDir, gameId, extraFighters4[x], 0, 0, extraPaks[x]);
            if (ok) {
                const uint8_t *xm = nullptr, *xt = nullptr;
                size_t xms = 0, xts = 0;
                if (get_pak_part(extraPaks[x], 2, xm, xms) && get_pak_part(extraPaks[x], 11, xt, xts)) {
                    xSlots[x] = extraSlots4[x];
                    xMdl[x] = xm; xMdlSz[x] = (uint32_t)xms;
                    xTex[x] = xt; xTexSz[x] = (uint32_t)xts;
                    anyCompose = true;
                }
            }
        }
    }

    for (int i = 0; i < 7; i++) {
        if (sizes7[i] != 100) anyCompose = true;
    }

    if (anyCompose) {
        uint8_t *outM = nullptr, *outT = nullptr;
        uint32_t outMSz = 0, outTSz = 0;
        if (Studio_ComposePartsEx(baseMdl, (uint32_t)baseMdlSz, baseTex, (uint32_t)baseTexSz,
                                  dMdl, dMdlSz, dTex, dTexSz,
                                  xSlots, xMdl, xMdlSz, xTex, xTexSz,
                                  sizes7,
                                  &outM, &outMSz, &outT, &outTSz) && outM && outT) {
            scene.rawMdl.assign(outM, outM + outMSz);
            scene.rawTex.assign(outT, outT + outTSz);
            free(outM);
            free(outT);
            LOGI("Native wp_compose OK: mdl=%u tex=%u", outMSz, outTSz);
        } else {
            scene.rawMdl.assign(baseMdl, baseMdl + baseMdlSz);
            scene.rawTex.assign(baseTex, baseTex + baseTexSz);
        }
    } else {
        scene.rawMdl.assign(baseMdl, baseMdl + baseMdlSz);
        scene.rawTex.assign(baseTex, baseTex + baseTexSz);
    }

    // Decode textures using Z Warriors' EXACT native PS2 CLUT + cel-shading ramp paint!
    decode_char_textures(scene, hairRgb, outfitRgb, accentRgb);

    const uint8_t *mdl = scene.rawMdl.data();
    size_t mdlSz = scene.rawMdl.size();

    std::unordered_map<uint32_t, int> keyToTex;
    for (int i = 0; i < (int)scene.textures.size(); i++) {
        const auto &dt = scene.textures[i];
        if (dt.w <= 0) continue;
        uint32_t key = (dt.tbp & 0x3FFFu) | ((dt.cbp & 0x3FFFu) << 16);
        keyToTex[key] = i;
    }

    uint32_t recCount = rd_u32(mdl + 8);
    uint32_t recOff = rd_u32(mdl + 0x6C);
    if (recOff >= mdlSz || recCount == 0 || recCount > 512) return false;

    // Parse full PS2 skeleton hierarchy (BobjBone records)
    struct RecMeta { uint32_t off, size; };
    std::vector<RecMeta> recMeta;
    std::vector<int> stack;
    uint32_t cur = recOff;
    for (uint32_t r = 0; r < 512 && cur + 0x40 <= mdlSz; r++) {
        uint32_t rsize = rd_u32(mdl + cur + 0);
        uint16_t pop   = rd_u16(mdl + cur + 4);
        uint16_t last  = rd_u16(mdl + cur + 6);
        uint16_t node  = rd_u16(mdl + cur + 0x0A);
        if (rsize < 0x40 || cur + rsize > mdlSz) break;

        BoneInfo bi{};
        bi.nodeId = (int)node;
        bi.parentIdx = stack.empty() ? -1 : stack.back();
        bi.origin[0] = rd_f32(mdl + cur + 0x10);
        bi.origin[1] = rd_f32(mdl + cur + 0x14);
        bi.origin[2] = rd_f32(mdl + cur + 0x18);
        bi.parentOrigin[0] = rd_f32(mdl + cur + 0x20);
        bi.parentOrigin[1] = rd_f32(mdl + cur + 0x24);
        bi.parentOrigin[2] = rd_f32(mdl + cur + 0x28);
        bi.rest[0] = rd_f32(mdl + cur + 0x30);
        bi.rest[1] = rd_f32(mdl + cur + 0x34);
        bi.rest[2] = rd_f32(mdl + cur + 0x38);
        mat4_ident(bi.worldMtx);
        mat4_ident(bi.parentMtx);

        int myIdx = (int)scene.bones.size();
        scene.bones.push_back(bi);
        recMeta.push_back({cur, rsize});
        stack.push_back(myIdx);
        for (uint16_t p = 0; p < pop && !stack.empty(); p++) stack.pop_back();
        cur += rsize;
        if (last) break;
    }

    std::unordered_map<int, int> texToGroup;
    auto get_group = [&](int texIdx) -> int {
        auto it = texToGroup.find(texIdx);
        if (it != texToGroup.end()) return it->second;
        int gIdx = (int)scene.groups.size();
        DrawGroup dg;
        dg.texIdx = texIdx;
        scene.groups.push_back(std::move(dg));
        texToGroup[texIdx] = gIdx;
        return gIdx;
    };

    // Parse all triangle strips storing bind-pose positions + weights + bone indices for real skeletal skinning!
    float minYBind = 1e9f, maxYBind = -1e9f;
    size_t totalV = 0;
    for (size_t r = 0; r < scene.bones.size(); r++) {
        if (recMeta[r].size <= 0x60) continue;
        int parentIdx = scene.bones[r].parentIdx >= 0 ? scene.bones[r].parentIdx : (int)r;
        int node = scene.bones[r].nodeId;
        float partTag = (node >= 0x47) ? 1.0f : (node == 47 || node == 48 || node == 46) ? 3.0f : 0.0f;

        uint32_t t = recMeta[r].off + 0x60, end = recMeta[r].off + recMeta[r].size;
        while (t + 16 <= end) {
            uint32_t tag = rd_u32(mdl + t), qwc = tag & 0xFFFFu, id = tag >> 28;
            if (t + 16 + qwc * 16 > end) break;
            uint32_t words = (qwc * 16 + 8) / 4;
            const uint8_t *wp = mdl + t + 8;
            uint32_t p = 0;
            while (p + 22 <= words && rd_u32(wp + p * 4) == 0x6C058000u) {
                int nv = (int)(rd_u32(wp + (p + 13) * 4) & 0x7FFFu);
                if (p + 22 + 12 * (uint32_t)nv + 1 > words) break;
                uint64_t t0 = (uint64_t)rd_u32(wp + (p + 5) * 4) | ((uint64_t)rd_u32(wp + (p + 6) * 4) << 32);
                uint32_t key = (uint32_t)(t0 & 0x3FFFu) | ((uint32_t)((t0 >> 37) & 0x3FFFu) << 16);
                int texIdx = -1;
                auto it = keyToTex.find(key);
                if (it != keyToTex.end()) texIdx = it->second;
                else {
                    uint32_t tbp = key & 0x3FFFu;
                    for (int k = 0; k < (int)scene.textures.size(); k++) {
                        if (scene.textures[k].w > 0 && scene.textures[k].tbp == tbp) { texIdx = k; break; }
                    }
                }
                int gIdx = get_group(texIdx);
                auto &dst = scene.groups[gIdx].skinVerts;
                const uint8_t *vp = wp + (p + 22) * 4;
                auto readV = [&](int vi) -> SkinVertex {
                    const uint8_t *v = vp + (size_t)vi * 48;
                    SkinVertex sv;
                    sv.bx = rd_f32(v + 0);
                    sv.by = rd_f32(v + 4);
                    sv.bz = rd_f32(v + 8);
                    sv.weight = rd_f32(v + 12);
                    sv.bnx = rd_f32(v + 16);
                    sv.bny = rd_f32(v + 20);
                    sv.bnz = rd_f32(v + 24);
                    sv.u = rd_f32(v + 32);
                    sv.v = rd_f32(v + 36);
                    sv.boneRec = (int16_t)r;
                    sv.parentRec = (int16_t)parentIdx;
                    sv.partTag = partTag;
                    minYBind = std::min(minYBind, -sv.by);
                    maxYBind = std::max(maxYBind, -sv.by);
                    return sv;
                };
                for (int i = 0; i + 2 < nv; i++) {
                    SkinVertex v0 = readV(i);
                    SkinVertex v1 = readV((i & 1) ? (i + 2) : (i + 1));
                    SkinVertex v2 = readV((i & 1) ? (i + 1) : (i + 2));
                    dst.push_back(v0);
                    dst.push_back(v1);
                    dst.push_back(v2);
                    totalV += 3;
                }
                p += 22 + 12 * (uint32_t)nv + 1;
            }
            t += 16 + qwc * 16;
            if (id == 6) break;
        }
    }
    if (totalV == 0) return false;

    float rawH = std::max(0.5f, maxYBind - minYBind);
    scene.normScale = 1.82f / rawH;
    scene.radius = 1.02f;
    scene.isStage = false;

    // Load REAL PS2 BPE-compressed combat animations for this fighter!
    std::vector<uint8_t> animPak;
    if (load_char_anim_pak(gameDataDir, gameId, bodyId, animPak)) {
        static const int kIdle[]    = {0x181, 0x00, 0x01, 0x07};
        static const int kCharge[]  = {0x37, 0x22, 0x21, 0x181};
        static const int kAttack[]  = {0x6B, 0x46, 0x6E, 0x6C, 0x48};
        static const int kSpecial[] = {0x114, 0x93, 0xF7, 0x115, 0xF8};
        static const int kVictory[] = {0x182, 0x180, 0x181, 0x00};
        load_anim_clip(animPak, kIdle,    4, scene.clips[0]);
        load_anim_clip(animPak, kCharge,  4, scene.clips[1]);
        load_anim_clip(animPak, kAttack,  5, scene.clips[2]);
        load_anim_clip(animPak, kSpecial, 5, scene.clips[3]);
        load_anim_clip(animPak, kVictory, 4, scene.clips[4]);
    }

    evaluate_character_pose(scene, 0, 0.0f, 0.0f);
    LOGI("Loaded REAL 3D fighter body=%d cos=%d dmg=%d: %zu tris, %zu bones, %zu tex, animIdle=%.0f",
         bodyId, costumeIdx, damageLevel, totalV / 3, scene.bones.size(), scene.textures.size(), scene.clips[0].length);
    return true;
}

static bool parse_stage_scene(const std::string &gameDataDir, const std::string &gameId,
                              int stageId, const std::string &customPak, ParsedScene &scene) {
    std::vector<uint8_t> pak;
    if (!load_stage_pak(gameDataDir, gameId, stageId, customPak, pak)) {
        LOGW("Failed to load stage pak stageId=%d game=%s", stageId, gameId.c_str());
        return false;
    }
    const uint8_t *p0 = nullptr; size_t p0Sz = 0;
    if (!get_pak_part(pak, 0, p0, p0Sz) || p0Sz < 0x60) return false;

    uint32_t texOff = rd_u32(p0 + 0x54) * 4;
    if (texOff > 0 && texOff + 0x20 <= p0Sz) {
        uint32_t tc = rd_u32(p0 + texOff);
        for (uint32_t i = 0; i < tc && i < 256; i++) {
            DecodedTex dt;
            if (decode_tex_entry_base(p0, p0Sz, p0 + texOff, p0Sz - texOff, (int)i, dt)) {
                scene.textures.push_back(std::move(dt));
            } else {
                scene.textures.emplace_back();
            }
        }
    }

    uint32_t grpCount = rd_u32(p0 + 24);
    uint32_t grpStart = rd_u32(p0 + 28) * 4;
    if (grpCount == 0 || grpCount > 12 || grpStart + grpCount * 8 > p0Sz) return false;

    float minX = 1e9f, maxX = -1e9f, minY = 1e9f, maxY = -1e9f, minZ = 1e9f, maxZ = -1e9f;
    float fbMinX = 1e9f, fbMaxX = -1e9f, fbMinY = 1e9f, fbMaxY = -1e9f, fbMinZ = 1e9f, fbMaxZ = -1e9f;
    size_t totalV = 0;

    for (uint32_t gi = 0; gi < grpCount && gi < 6; gi++) {
        uint32_t gp = grpStart + gi * 8;
        uint16_t matCount = rd_u16(p0 + gp + 2);
        uint32_t matStart = rd_u32(p0 + gp + 4) * 4;
        if (matStart + (size_t)matCount * 16 > p0Sz) continue;

        for (uint16_t mi = 0; mi < matCount; mi++) {
            uint32_t mp = matStart + (size_t)mi * 16;
            uint16_t texIdx = rd_u16(p0 + mp + 0);
            uint16_t meshCount = rd_u16(p0 + mp + 2);
            uint32_t meshStart = rd_u32(p0 + mp + 4) * 4;
            if (meshStart + (size_t)meshCount * 16 > p0Sz) continue;

            DrawGroup dg;
            dg.texIdx = (texIdx < scene.textures.size() && scene.textures[texIdx].w > 0) ? (int)texIdx : -1;
            dg.transparent = (gi >= 3);
            dg.isSky = (gi == 0);

            for (uint16_t k = 0; k < meshCount; k++) {
                uint32_t chain = rd_u32(p0 + meshStart + (size_t)k * 16 + 8) * 4;
                if (chain == 0 || chain + 16 > p0Sz) continue;
                uint32_t tag = rd_u32(p0 + chain);
                uint32_t qwc = tag & 0xFFFFu;
                size_t last = chain + 16 + (size_t)qwc * 16;
                if (last > p0Sz) continue;
                size_t cur = chain + 8;
                while (cur + 4 <= last) {
                    uint32_t op = rd_u32(p0 + cur); cur += 4;
                    uint32_t cmd = (op >> 24) & 0x7Fu;
                    uint32_t cnt = (op >> 16) & 0xFFu;
                    uint32_t imm = op & 0xFFFFu;
                    if (cmd == 0 || cmd == 0x17) continue;
                    if (cmd != 0x6Cu || cnt == 0 || cur + (size_t)cnt * 16 > last) break;
                    if (imm == 0x8003u && cnt >= 9 && cnt % 3 == 0) {
                        int nv = (int)(cnt / 3);
                        auto readV = [&](int vi) -> MeshVertex {
                            const uint8_t *v = p0 + cur + (size_t)vi * 48;
                            MeshVertex mv;
                            mv.x = rd_f32(v + 0);
                            mv.y = -rd_f32(v + 4);
                            mv.z = -rd_f32(v + 8);
                            mv.nx = 0; mv.ny = 1; mv.nz = 0;
                            mv.r = std::clamp(rd_f32(v + 16) / 128.0f, 0.0f, 1.5f);
                            mv.g = std::clamp(rd_f32(v + 20) / 128.0f, 0.0f, 1.5f);
                            mv.b = std::clamp(rd_f32(v + 24) / 128.0f, 0.0f, 1.5f);
                            mv.a = std::clamp(rd_f32(v + 28) / 128.0f, 0.0f, 1.0f);
                            mv.u = rd_f32(v + 32);
                            mv.v = rd_f32(v + 36);
                            mv.partTag = 0;
                            return mv;
                        };
                        bool skip = false;
                        for (int vi = 0; vi < nv; vi++) {
                            float vy = fabsf(rd_f32(p0 + cur + (size_t)vi * 48 + 4));
                            if (!std::isfinite(vy) || vy > 50000.0f) { skip = true; break; }
                        }
                        if (!skip) {
                            auto hasAdc = [&](int vi) -> bool {
                                const uint8_t *v = p0 + cur + (size_t)vi * 48;
                                return (rd_u32(v + 12) & 0x8000u) != 0u;
                            };
                            for (int i = 0; i + 2 < nv; i++) {
                                // Respect PS2 VU1 ADC / no-draw bit (eliminates stretched strip-restart triangles!)
                                if (hasAdc(i + 2)) continue;
                                MeshVertex v0 = readV(i);
                                MeshVertex v1 = readV((i & 1) ? (i + 2) : (i + 1));
                                MeshVertex v2 = readV((i & 1) ? (i + 1) : (i + 2));
                                float e1x = v1.x - v0.x, e1y = v1.y - v0.y, e1z = v1.z - v0.z;
                                float e2x = v2.x - v0.x, e2y = v2.y - v0.y, e2z = v2.z - v0.z;
                                float nx = e1y * e2z - e1z * e2y;
                                float ny = e1z * e2x - e1x * e2z;
                                float nz = e1x * e2y - e1y * e2x;
                                float nl = sqrtf(nx * nx + ny * ny + nz * nz);
                                if (nl > 1e-5f) { nx /= nl; ny /= nl; nz /= nl; } else { nx = 0; ny = 1; nz = 0; }
                                v0.nx = v1.nx = v2.nx = nx;
                                v0.ny = v1.ny = v2.ny = ny;
                                v0.nz = v1.nz = v2.nz = nz;
                                dg.verts.push_back(v0);
                                dg.verts.push_back(v1);
                                dg.verts.push_back(v2);
                                if ((gi == 1 || gi == 2) && fabsf(v0.x) < 2500.0f && fabsf(v0.z) < 2500.0f) {
                                    minX = std::min(minX, v0.x); maxX = std::max(maxX, v0.x);
                                    minY = std::min(minY, v0.y); maxY = std::max(maxY, v0.y);
                                    minZ = std::min(minZ, v0.z); maxZ = std::max(maxZ, v0.z);
                                } else if (gi > 0 && fabsf(v0.x) < 2500.0f && fabsf(v0.z) < 2500.0f) {
                                    fbMinX = std::min(fbMinX, v0.x); fbMaxX = std::max(fbMaxX, v0.x);
                                    fbMinY = std::min(fbMinY, v0.y); fbMaxY = std::max(fbMaxY, v0.y);
                                    fbMinZ = std::min(fbMinZ, v0.z); fbMaxZ = std::max(fbMaxZ, v0.z);
                                }
                                totalV += 3;
                            }
                        }
                    }
                    cur += (size_t)cnt * 16;
                }
            }
            if (!dg.verts.empty()) {
                scene.groups.push_back(std::move(dg));
            }
        }
    }

    if (totalV == 0) return false;
    if (minX > maxX && fbMinX <= fbMaxX) {
        minX = fbMinX; maxX = fbMaxX; minY = fbMinY; maxY = fbMaxY; minZ = fbMinZ; maxZ = fbMaxZ;
    }
    if (minX > maxX) { minX = -80; maxX = 80; minY = 0; maxY = 40; minZ = -80; maxZ = 80; }
    scene.centerX = 0.5f * (minX + maxX);
    scene.centerY = minY + (maxY - minY) * 0.25f;
    scene.centerZ = 0.5f * (minZ + maxZ);
    scene.minY = minY;
    scene.maxY = maxY;
    float span = std::max(maxX - minX, maxZ - minZ);
    scene.radius = std::clamp(span * 0.28f, 25.0f, 320.0f);
    scene.isStage = true;
    LOGI("Loaded REAL 3D stage id=%d: %zu tris, %zu tex, center=(%.1f,%.1f,%.1f) r=%.1f",
         stageId, totalV / 3, scene.textures.size(),
         scene.centerX, scene.centerY, scene.centerZ, scene.radius);
    return true;
}

// ---------------------------------------------------------------------------
// Real PS2 Tenkaichi Ki Aura Particles (Billboards + Sparks + Lightning Arcs)
// ---------------------------------------------------------------------------
struct AuraFlame {
    float x, y, z;
    float vx, vy, vz;
    float age, life;
    float width, height;
    float phase;
    int texSlot;
    bool darkCore;
};

struct AuraSpark {
    float x, y, z;
    float vx, vy, vz;
    float age, life;
    float size;
};

struct BillboardVert {
    float x, y, z;
    float u, v;
    float r, g, b, a;
};

struct WeatherDrop {
    float x, y, z;
    float vx, vy, vz;
    float len, width;
    float phase;
};

// ---------------------------------------------------------------------------
// OpenGL ES 3.0 Renderer State
// ---------------------------------------------------------------------------
struct PreviewState {
    std::mutex mtx;
    int width = 1, height = 1;
    bool glReady = false;
    GLuint progMain = 0, progSky = 0, progFx = 0, progSpr = 0;
    GLuint whiteTex = 0;
    GLuint ringVbo = 0; int ringVerts = 0;
    GLuint floorRingVbo = 0; int floorRingVerts = 0;
    GLuint dynVbo = 0;

    // Real PS2 Aura textures loaded from common file 3 (PZS3US1[2] / PAK3BR1[2])
    std::string fxLoadedDir, fxLoadedGame;
    GLuint auraFlameTex[4] = {0, 0, 0, 0};
    int auraFlameTexCount = 0;
    GLuint auraSparkTex = 0;
    GLuint auraBoltTex = 0;

    // Particle pools
    std::vector<AuraFlame> flames;
    std::vector<AuraSpark> sparks;
    std::vector<WeatherDrop> weather;
    uint32_t rngState = 0x12345678u;

    // Scene request
    bool needReloadModel = false;
    bool needRecolor = false;
    bool isStageMode = false;
    std::string gameDataDir, gameId, customStagePak, customBodyPak;
    int bodyId = 1, costumeIdx = 0, damageLevel = 0, stageId = 0;
    int partIds12[12] = {-1,-1,-1,-1,-1,-1,-1,-1,-1,-1,-1,-1};
    int extraSlots4[4] = {-1,-1,-1,-1};
    int extraFighters4[4] = {-1,-1,-1,-1};
    int extraCostumes4[4] = {0,0,0,0};
    int sizes7[7] = {100,100,100,100,100,100,100};
    uint32_t hairRgb = 0, outfitRgb = 0, accentRgb = 0;
    bool transparentCapture = false;
    uint32_t auraRgb = 0xFACC15;
    int auraStyleIdx = 1; // 0=Clássica, 1=SSJ, 2=SSJ2/Raios, 3=Deus/Chamas, 4=UI, 5=Lendário, 6=Sombria, 7=Off
    float auraIntensity = 1.0f;
    float bodyScale = 1.0f;
    int poseIdx = 0;

    // Stage visual overrides
    int skyMode = 0; // 0=Dia/Original, 1=Entardecer, 2=Noite, 3=Espaço, 4=Tormenta
    uint32_t ambientRgb = 0xFFFFFF;
    int weatherMode = 0; // 0=Limpo, 1=Chuva, 2=Neve, 3=Areia, 4=Raios/Brasas
    float arenaScale = 1.0f;

    // Camera
    float yawDeg = 18.0f;
    float pitchDeg = 10.0f;
    float zoom = 1.0f;
    float viewOffsetX = 0.0f;
    float viewOffsetY = 0.0f;
    float timeSec = 0.0f;

    ParsedScene scene;
    std::vector<GLuint> texIds;

    float randf() {
        rngState = rngState * 1664525u + 1013904223u;
        return (float)((rngState >> 8) & 0xFFFFu) * (1.0f / 65535.0f);
    }
};

static PreviewState gPrev;

static GLuint compile_shader(GLenum type, const char *src) {
    GLuint s = glCreateShader(type);
    glShaderSource(s, 1, &src, nullptr);
    glCompileShader(s);
    GLint ok = 0;
    glGetShaderiv(s, GL_COMPILE_STATUS, &ok);
    if (!ok) {
        char log[512];
        glGetShaderInfoLog(s, sizeof(log), nullptr, log);
        LOGE("Shader compile error: %s", log);
        glDeleteShader(s);
        return 0;
    }
    return s;
}

static GLuint link_program(const char *vs, const char *fs) {
    GLuint v = compile_shader(GL_VERTEX_SHADER, vs);
    GLuint f = compile_shader(GL_FRAGMENT_SHADER, fs);
    if (!v || !f) return 0;
    GLuint p = glCreateProgram();
    glAttachShader(p, v);
    glAttachShader(p, f);
    glLinkProgram(p);
    GLint linked = 0;
    glGetProgramiv(p, GL_LINK_STATUS, &linked);
    if (!linked) {
        char log[512];
        glGetProgramInfoLog(p, sizeof(log), nullptr, log);
        LOGE("Program link error: %s", log);
        glDeleteProgram(p);
        p = 0;
    }
    glDeleteShader(v);
    glDeleteShader(f);
    return p;
}

static const char *kMainVS = R"(#version 300 es
precision highp float;
precision highp int;
layout(location = 0) in vec3 aPos;
layout(location = 1) in vec3 aNorm;
layout(location = 2) in vec2 aUv;
layout(location = 3) in vec4 aCol;
layout(location = 4) in float aPart;
uniform mat4 uMvp;
uniform mat4 uModel;
out vec3 vNorm;
out vec2 vUv;
out vec4 vCol;
out vec3 vWorld;
void main() {
    vec4 wp = uModel * vec4(aPos, 1.0);
    vWorld = wp.xyz;
    vNorm = mat3(uModel) * aNorm;
    vUv = aUv;
    vCol = aCol;
    gl_Position = uMvp * vec4(aPos, 1.0);
}
)";

static const char *kMainFS = R"(#version 300 es
precision highp float;
precision highp int;
in vec3 vNorm;
in vec2 vUv;
in vec4 vCol;
in vec3 vWorld;
uniform sampler2D uTex;
uniform int uHasTex;
uniform int uIsStage;
uniform int uIsSky;
uniform vec3 uCamPos;
uniform vec3 uLightDir;
uniform vec3 uAmbientTint;
uniform vec3 uAuraCol;
uniform float uAuraStr;
uniform vec3 uFogCol;
uniform float uFogDensity;
out vec4 fragColor;
void main() {
    vec4 tex = (uHasTex != 0) ? texture(uTex, vUv) : vec4(0.75, 0.78, 0.84, 1.0);
    if (tex.a < 0.12) discard;
    vec3 base = tex.rgb * vCol.rgb;
    if (uIsStage != 0 && uIsSky != 0) {
        fragColor = vec4(clamp(base * uAmbientTint, 0.0, 1.0), tex.a * vCol.a);
        return;
    }
    vec3 N = normalize(length(vNorm) > 0.001 ? vNorm : vec3(0.0, 1.0, 0.0));
    vec3 L = normalize(uLightDir);
    vec3 V = normalize(length(uCamPos - vWorld) > 0.001 ? (uCamPos - vWorld) : vec3(0.0, 0.0, 1.0));
    float ndl = dot(N, L);
    vec3 lit;
    if (uIsStage == 0) {
        // Authentic Budokai Tenkaichi anime 2-band cel shading + subtle aura rim glow
        float cel = smoothstep(-0.06, 0.16, ndl);
        float shade = mix(0.64, 1.06, cel);
        float rim = pow(max(1.0 - max(dot(N, V), 0.0), 0.0001), 2.8);
        lit = base * shade + uAuraCol * (rim * 0.42 * uAuraStr);
    } else {
        float diff = 0.66 + 0.42 * max(ndl, 0.0);
        lit = base * diff * uAmbientTint;
        if (uFogDensity > 0.0001) {
            float dist = length(uCamPos - vWorld);
            float f = 1.0 - exp(-dist * uFogDensity);
            lit = mix(lit, uFogCol, clamp(f, 0.0, 0.48));
        }
    }
    fragColor = vec4(clamp(lit, 0.0, 1.0), tex.a * vCol.a);
}
)";

static const char *kSkyVS = R"(#version 300 es
precision highp float;
layout(location = 0) in vec2 aPos;
out vec2 vUv;
void main() {
    vUv = aPos * 0.5 + 0.5;
    gl_Position = vec4(aPos, 0.999, 1.0);
}
)";

static const char *kSkyFS = R"(#version 300 es
precision highp float;
precision highp int;
in vec2 vUv;
uniform vec3 uTopCol;
uniform vec3 uMidCol;
uniform vec3 uBotCol;
uniform vec3 uGlowCol;
uniform vec2 uCenterUv;
uniform float uTime;
out vec4 fragColor;
void main() {
    vec3 c = (vUv.y > 0.42)
        ? mix(uMidCol, uTopCol, smoothstep(0.42, 1.0, vUv.y))
        : mix(uBotCol, uMidCol, smoothstep(0.0, 0.42, vUv.y));
    vec2 diff = (vUv - uCenterUv) * vec2(1.35, 1.0);
    float d = length(diff);
    float spot = exp(-d * d * 3.4) * (0.20 + 0.03 * sin(uTime * 2.4));
    c += uGlowCol * spot;
    float floorFade = smoothstep(0.32, 0.0, vUv.y);
    c *= (1.0 - 0.16 * floorFade);
    fragColor = vec4(clamp(c, 0.0, 1.0), 1.0);
}
)";

static const char *kFxVS = R"(#version 300 es
precision highp float;
precision highp int;
layout(location = 0) in vec3 aPos;
layout(location = 1) in vec4 aCol;
uniform mat4 uMvp;
out vec4 vCol;
out vec3 vLocal;
void main() {
    vCol = aCol;
    vLocal = aPos;
    gl_Position = uMvp * vec4(aPos, 1.0);
}
)";

static const char *kFxFS = R"(#version 300 es
precision highp float;
precision highp int;
in vec4 vCol;
in vec3 vLocal;
uniform vec3 uTint;
uniform float uAlpha;
uniform float uTime;
uniform int uMode; // 0=floor Ki wave ring, 2=stage arena bounds ring
out vec4 fragColor;
void main() {
    if (uMode == 2) {
        float scan = 0.55 + 0.45 * sin(vLocal.y * 8.0 - uTime * 5.0);
        float edge = smoothstep(0.0, 0.12, vLocal.y) * (1.0 - smoothstep(0.55, 1.0, vLocal.y));
        fragColor = vec4(uTint, uAlpha * scan * edge);
    } else {
        float r = length(vLocal.xz);
        float wave = 0.55 + 0.45 * sin(r * 16.0 - uTime * 8.0);
        float ringMask = smoothstep(0.18, 0.45, r) * (1.0 - smoothstep(0.70, 1.0, r));
        fragColor = vec4(uTint, uAlpha * ringMask * wave);
    }
}
)";

static const char *kSprVS = R"(#version 300 es
precision highp float;
layout(location = 0) in vec3 aPos;
layout(location = 1) in vec2 aUv;
layout(location = 2) in vec4 aCol;
uniform mat4 uVp;
out vec2 vUv;
out vec4 vCol;
void main() {
    vUv = aUv;
    vCol = aCol;
    gl_Position = uVp * vec4(aPos, 1.0);
}
)";

static const char *kSprFS = R"(#version 300 es
precision highp float;
in vec2 vUv;
in vec4 vCol;
uniform sampler2D uTex;
uniform int uUseTex;
uniform int uKind; // 0=anime Ki flame tongue, 1=spark/mote, 2=lightning arc, 3=weather drop
uniform float uTime;
out vec4 fragColor;
void main() {
    float edgeX = 1.0 - abs(vUv.x * 2.0 - 1.0);
    float edgeY = sin(clamp(vUv.y, 0.0, 1.0) * 3.14159265);
    float softEdge = smoothstep(0.0, 0.32, edgeX) * smoothstep(0.0, 0.28, edgeY);
    if (uKind == 1) {
        // Soft glowing Ki orb / stardust spark (zero hard square edges)
        vec2 d = vUv * 2.0 - 1.0;
        float r = length(d);
        float core = exp(-r * r * 5.2);
        float star = max(0.0, 1.0 - abs(d.x) * 4.5) * max(0.0, 1.0 - abs(d.y) * 1.4) * 0.55;
        float mask = clamp(core + star, 0.0, 1.0) * smoothstep(1.0, 0.2, r);
        if (mask < 0.02) discard;
        vec3 col = mix(vCol.rgb, vec3(1.0), core * 0.65);
        fragColor = vec4(col, mask * vCol.a);
        return;
    }
    if (uKind == 2) {
        // Crisp glowing SSJ2/SSJ3 electric lightning bolt
        float core = pow(clamp(edgeX, 0.0, 1.0), 2.4);
        float halo = pow(clamp(edgeX, 0.0, 1.0), 0.9) * 0.45;
        float a = (core + halo) * vCol.a;
        if (a < 0.02) discard;
        vec3 col = mix(vCol.rgb, vec3(1.0), core * 0.85);
        fragColor = vec4(col, a);
        return;
    }
    if (uKind == 3) {
        // Crisp rain/snow/sand/ember weather particle
        vec2 d = vUv * 2.0 - 1.0;
        float r = length(d);
        float mask = smoothstep(1.0, 0.15, r);
        if (mask < 0.02) discard;
        fragColor = vec4(vCol.rgb, mask * vCol.a);
        return;
    }
    // uKind == 0: Authentic Budokai Tenkaichi rising jagged anime Ki flame tongue!
    float v = clamp(vUv.y, 0.0, 1.0); // 0=top flame tip, 1=bottom base
    float u = vUv.x * 2.0 - 1.0;
    float sway = sin(v * 9.0 + uTime * 11.0 + vCol.r * 6.0) * 0.16 * (1.0 - v);
    float jag = sin(v * 18.0 - uTime * 14.0) * 0.09 * (1.0 - v * 0.5);
    float widthAtY = (0.14 + 0.72 * pow(v, 0.68)) * (1.0 - 0.25 * pow(v, 5.0));
    float dist = abs(u - sway - jag) / max(0.06, widthAtY);
    float tongue = pow(max(0.0, 1.0 - dist * dist), 1.65);
    float vFade = smoothstep(0.0, 0.22, v) * smoothstep(1.0, 0.76, v);
    float texMod = 1.0;
    if (uUseTex != 0) {
        vec4 t = texture(uTex, vec2(vUv.x, fract(vUv.y + uTime * 0.55)));
        float lum = max(t.r, max(t.g, t.b));
        texMod = mix(0.62, 1.25, clamp(lum, 0.0, 1.0));
    }
    float shape = tongue * vFade * softEdge * texMod;
    if (shape < 0.02) discard;
    // Vivid saturated anime outer aura + bright hot inner filament (never blown-out white)
    float hotCore = pow(clamp(shape, 0.0, 1.0), 2.8) * 0.42;
    vec3 col = mix(vCol.rgb, vec3(1.0), hotCore);
    fragColor = vec4(col, clamp(shape, 0.0, 1.0) * vCol.a);
}
)";

static GLuint upload_rgba_tex(int w, int h, const uint8_t *rgba, bool clampEdge = false) {
    GLuint id = 0;
    glGenTextures(1, &id);
    glBindTexture(GL_TEXTURE_2D, id);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, GL_LINEAR);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MAG_FILTER, GL_LINEAR);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_S, clampEdge ? GL_CLAMP_TO_EDGE : GL_REPEAT);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_T, clampEdge ? GL_CLAMP_TO_EDGE : GL_REPEAT);
    glTexImage2D(GL_TEXTURE_2D, 0, GL_RGBA, w, h, 0, GL_RGBA, GL_UNSIGNED_BYTE, rgba);
    return id;
}

// High-craft anime flame / spark / lightning procedural fallbacks ONLY if common file 3 is unreadable
static GLuint make_fallback_flame_tex() {
    const int W = 64, H = 96;
    std::vector<uint8_t> px(W * H * 4, 0);
    for (int y = 0; y < H; y++) {
        float v = (float)y / (float)(H - 1); // 0=top tip, 1=bottom base
        for (int x = 0; x < W; x++) {
            float u = ((float)x / (float)(W - 1)) * 2.0f - 1.0f;
            float taper = 0.20f + 0.65f * powf(v, 0.72f) * (1.0f - 0.35f * powf(v, 4.0f));
            float wisp = sinf(v * 11.0f) * 0.12f * (1.0f - v);
            float dx = fabsf(u - wisp) / std::max(0.08f, taper);
            float core = std::max(0.0f, 1.0f - dx * dx);
            float vertFade = sinf(v * 3.14159265f);
            float intensity = powf(core, 1.55f) * powf(std::max(0.0f, vertFade), 0.75f);
            uint8_t c = (uint8_t)std::clamp((int)(intensity * 255.0f), 0, 255);
            size_t o = ((size_t)y * W + x) * 4;
            px[o + 0] = c; px[o + 1] = c; px[o + 2] = c; px[o + 3] = c;
        }
    }
    return upload_rgba_tex(W, H, px.data(), true);
}

static GLuint make_fallback_spark_tex() {
    const int S = 32;
    std::vector<uint8_t> px(S * S * 4, 0);
    for (int y = 0; y < S; y++) {
        float dy = ((float)y / (S - 1)) * 2.0f - 1.0f;
        for (int x = 0; x < S; x++) {
            float dx = ((float)x / (S - 1)) * 2.0f - 1.0f;
            float r = sqrtf(dx * dx + dy * dy);
            float v = powf(std::max(0.0f, 1.0f - r), 2.2f);
            uint8_t c = (uint8_t)std::clamp((int)(v * 255.0f), 0, 255);
            size_t o = ((size_t)y * S + x) * 4;
            px[o + 0] = 255; px[o + 1] = 255; px[o + 2] = 255; px[o + 3] = c;
        }
    }
    return upload_rgba_tex(S, S, px.data(), true);
}

static void load_real_ps2_aura_textures(PreviewState &st) {
    if (st.fxLoadedDir == st.gameDataDir && st.fxLoadedGame == st.gameId && st.auraFlameTexCount > 0) return;
    st.fxLoadedDir = st.gameDataDir;
    st.fxLoadedGame = st.gameId;

    for (int i = 0; i < 4; i++) {
        if (st.auraFlameTex[i]) { glDeleteTextures(1, &st.auraFlameTex[i]); st.auraFlameTex[i] = 0; }
    }
    if (st.auraSparkTex) { glDeleteTextures(1, &st.auraSparkTex); st.auraSparkTex = 0; }
    if (st.auraBoltTex)  { glDeleteTextures(1, &st.auraBoltTex);  st.auraBoltTex = 0; }
    st.auraFlameTexCount = 0;

    std::vector<uint8_t> commonPak;
    if (load_common_fx_pak(st.gameDataDir, st.gameId, commonPak)) {
        // Common entry 3 = REAL PS2 Tenkaichi Aura Flame sheets (part index 2 in 0-based get_pak_part)
        const uint8_t *flPtr = nullptr; size_t flSz = 0;
        if (get_pak_part(commonPak, 2, flPtr, flSz) && flSz > 0x40) {
            uint32_t cnt = std::min<uint32_t>(rd_u32(flPtr), 8u);
            for (uint32_t i = 0; i < cnt && st.auraFlameTexCount < 4; i++) {
                DecodedTex dt;
                if (decode_tex_entry(flPtr, flSz, (int)i, dt) && dt.w >= 16 && dt.h >= 16) {
                    // Convert PS2 grayscale/colored flame sheet to clean alpha-masked white flame for vibrant tinting
                    for (size_t p = 0; p < dt.rgba.size(); p += 4) {
                        uint8_t lum = std::max(dt.rgba[p], std::max(dt.rgba[p + 1], dt.rgba[p + 2]));
                        uint8_t a = std::max(lum, dt.rgba[p + 3]);
                        dt.rgba[p] = dt.rgba[p + 1] = dt.rgba[p + 2] = a;
                        dt.rgba[p + 3] = a;
                    }
                    st.auraFlameTex[st.auraFlameTexCount++] = upload_rgba_tex(dt.w, dt.h, dt.rgba.data(), true);
                }
            }
            LOGI("Decoded %d REAL PS2 Tenkaichi Aura Flame textures from common file 3!", st.auraFlameTexCount);
        }
        // Common entry 2 = REAL PS2 Aura Spark sheet (part index 1)
        const uint8_t *spPtr = nullptr; size_t spSz = 0;
        if (get_pak_part(commonPak, 1, spPtr, spSz) && spSz > 0x40) {
            DecodedTex dt;
            if (decode_tex_entry(spPtr, spSz, 0, dt) && dt.w >= 8 && dt.h >= 8) {
                for (size_t p = 0; p < dt.rgba.size(); p += 4) {
                    uint8_t lum = std::max(dt.rgba[p], std::max(dt.rgba[p + 1], dt.rgba[p + 2]));
                    dt.rgba[p] = dt.rgba[p + 1] = dt.rgba[p + 2] = 255;
                    dt.rgba[p + 3] = std::max(lum, dt.rgba[p + 3]);
                }
                st.auraSparkTex = upload_rgba_tex(dt.w, dt.h, dt.rgba.data(), true);
            }
        }
        // Common entry 5 = REAL PS2 SSJ2/SSJ3 Lightning Bolt sheet (part index 4)
        const uint8_t *btPtr = nullptr; size_t btSz = 0;
        if (get_pak_part(commonPak, 4, btPtr, btSz) && btSz > 0x40) {
            DecodedTex dt;
            if (decode_tex_entry(btPtr, btSz, 0, dt) && dt.w >= 8 && dt.h >= 8) {
                for (size_t p = 0; p < dt.rgba.size(); p += 4) {
                    uint8_t lum = std::max(dt.rgba[p], std::max(dt.rgba[p + 1], dt.rgba[p + 2]));
                    dt.rgba[p] = dt.rgba[p + 1] = dt.rgba[p + 2] = 255;
                    dt.rgba[p + 3] = std::max(lum, dt.rgba[p + 3]);
                }
                st.auraBoltTex = upload_rgba_tex(dt.w, dt.h, dt.rgba.data(), true);
            }
        }
    }
    if (st.auraFlameTexCount == 0) {
        st.auraFlameTex[0] = make_fallback_flame_tex();
        st.auraFlameTexCount = 1;
    }
    if (!st.auraSparkTex) st.auraSparkTex = make_fallback_spark_tex();
    if (!st.auraBoltTex)  st.auraBoltTex  = st.auraSparkTex;
}

static void free_scene_gl(PreviewState &st) {
    for (auto &g : st.scene.groups) {
        if (g.vbo) { glDeleteBuffers(1, &g.vbo); g.vbo = 0; }
    }
    if (!st.texIds.empty()) {
        glDeleteTextures((GLsizei)st.texIds.size(), st.texIds.data());
        st.texIds.clear();
    }
}

static void upload_scene_textures(PreviewState &st) {
    if (st.texIds.size() != st.scene.textures.size()) {
        if (!st.texIds.empty()) glDeleteTextures((GLsizei)st.texIds.size(), st.texIds.data());
        st.texIds.assign(st.scene.textures.size(), 0);
        if (!st.texIds.empty()) glGenTextures((GLsizei)st.texIds.size(), st.texIds.data());
    }
    for (size_t i = 0; i < st.scene.textures.size(); i++) {
        const auto &dt = st.scene.textures[i];
        if (dt.w <= 0 || dt.h <= 0 || dt.rgba.empty()) continue;
        glBindTexture(GL_TEXTURE_2D, st.texIds[i]);
        glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, GL_LINEAR);
        glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MAG_FILTER, GL_LINEAR);
        glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_S, GL_REPEAT);
        glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_T, GL_REPEAT);
        glTexImage2D(GL_TEXTURE_2D, 0, GL_RGBA, dt.w, dt.h, 0, GL_RGBA, GL_UNSIGNED_BYTE, dt.rgba.data());
    }
    for (auto &g : st.scene.groups) {
        g.texId = (g.texIdx >= 0 && (size_t)g.texIdx < st.texIds.size() && st.scene.textures[g.texIdx].w > 0)
            ? st.texIds[g.texIdx] : st.whiteTex;
    }
}

static void upload_scene_gl(PreviewState &st) {
    for (auto &g : st.scene.groups) {
        if (g.verts.empty()) continue;
        glGenBuffers(1, &g.vbo);
        glBindBuffer(GL_ARRAY_BUFFER, g.vbo);
        glBufferData(GL_ARRAY_BUFFER, (GLsizeiptr)(g.verts.size() * sizeof(MeshVertex)),
                     g.verts.data(), st.scene.isStage ? GL_STATIC_DRAW : GL_DYNAMIC_DRAW);
        g.vertCount = (int)g.verts.size();
    }
    upload_scene_textures(st);
}

static void update_skinned_vbos(PreviewState &st) {
    for (auto &g : st.scene.groups) {
        if (!g.vbo || g.verts.empty()) continue;
        glBindBuffer(GL_ARRAY_BUFFER, g.vbo);
        glBufferSubData(GL_ARRAY_BUFFER, 0, (GLsizeiptr)(g.verts.size() * sizeof(MeshVertex)), g.verts.data());
    }
}

static void build_static_fx_buffers(PreviewState &st) {
    // Subtle flat ground Ki energy wave ring (NOT a vertical cone/cylinder!)
    std::vector<float> floorRing;
    const int fSegs = 40;
    for (int i = 0; i < fSegs; i++) {
        float a0 = (float)i / fSegs * 6.2831853f;
        float a1 = (float)(i + 1) / fSegs * 6.2831853f;
        float r0 = 0.16f, r1 = 0.92f;
        float p00[7] = {cosf(a0) * r0, 0.0f, sinf(a0) * r0, 1, 1, 1, 1};
        float p10[7] = {cosf(a1) * r0, 0.0f, sinf(a1) * r0, 1, 1, 1, 1};
        float p01[7] = {cosf(a0) * r1, 0.0f, sinf(a0) * r1, 1, 1, 1, 1};
        float p11[7] = {cosf(a1) * r1, 0.0f, sinf(a1) * r1, 1, 1, 1, 1};
        floorRing.insert(floorRing.end(), p00, p00 + 7);
        floorRing.insert(floorRing.end(), p10, p10 + 7);
        floorRing.insert(floorRing.end(), p11, p11 + 7);
        floorRing.insert(floorRing.end(), p00, p00 + 7);
        floorRing.insert(floorRing.end(), p11, p11 + 7);
        floorRing.insert(floorRing.end(), p01, p01 + 7);
    }
    glGenBuffers(1, &st.floorRingVbo);
    glBindBuffer(GL_ARRAY_BUFFER, st.floorRingVbo);
    glBufferData(GL_ARRAY_BUFFER, (GLsizeiptr)(floorRing.size() * sizeof(float)), floorRing.data(), GL_STATIC_DRAW);
    st.floorRingVerts = (int)(floorRing.size() / 7);

    // Stage arena bounds visual ring (radius 1.0, height 0..1)
    std::vector<float> ring;
    const int rSegs = 48;
    for (int i = 0; i < rSegs; i++) {
        float a0 = (float)i / rSegs * 6.2831853f;
        float a1 = (float)(i + 1) / rSegs * 6.2831853f;
        float p00[7] = {cosf(a0), 0.0f, sinf(a0), 1, 1, 1, 1};
        float p10[7] = {cosf(a1), 0.0f, sinf(a1), 1, 1, 1, 1};
        float p01[7] = {cosf(a0), 1.0f, sinf(a0), 1, 1, 1, 1};
        float p11[7] = {cosf(a1), 1.0f, sinf(a1), 1, 1, 1, 1};
        ring.insert(ring.end(), p00, p00 + 7); ring.insert(ring.end(), p10, p10 + 7); ring.insert(ring.end(), p11, p11 + 7);
        ring.insert(ring.end(), p00, p00 + 7); ring.insert(ring.end(), p11, p11 + 7); ring.insert(ring.end(), p01, p01 + 7);
    }
    glGenBuffers(1, &st.ringVbo);
    glBindBuffer(GL_ARRAY_BUFFER, st.ringVbo);
    glBufferData(GL_ARRAY_BUFFER, (GLsizeiptr)(ring.size() * sizeof(float)), ring.data(), GL_STATIC_DRAW);
    st.ringVerts = (int)(ring.size() / 7);

    glGenBuffers(1, &st.dynVbo);
}

static void init_gl(PreviewState &st) {
    init_gs_tables();
    st.progMain = link_program(kMainVS, kMainFS);
    st.progSky  = link_program(kSkyVS, kSkyFS);
    st.progFx   = link_program(kFxVS, kFxFS);
    st.progSpr  = link_program(kSprVS, kSprFS);

    uint8_t white[4] = {255, 255, 255, 255};
    st.whiteTex = upload_rgba_tex(1, 1, white, false);
    build_static_fx_buffers(st);

    // Initialize particle pools
    st.flames.resize(48);
    for (auto &f : st.flames) { f.age = 10.0f; f.life = 0.5f; }
    st.sparks.resize(26);
    for (auto &s : st.sparks) { s.age = 10.0f; s.life = 0.6f; }
    st.weather.resize(110);
    for (auto &w : st.weather) { w.y = -1e9f; }

    st.glReady = true;
}

static void push_billboard_quad(std::vector<BillboardVert> &out,
                                float cx, float cy, float cz,
                                float rx, float ry, float rz,
                                float ux, float uy, float uz,
                                float halfW, float halfH,
                                float r, float g, float b, float a) {
    float p0[3] = {cx - rx * halfW - ux * halfH, cy - ry * halfW - uy * halfH, cz - rz * halfW - uz * halfH};
    float p1[3] = {cx + rx * halfW - ux * halfH, cy + ry * halfW - uy * halfH, cz + rz * halfW - uz * halfH};
    float p2[3] = {cx + rx * halfW + ux * halfH, cy + ry * halfW + uy * halfH, cz + rz * halfW + uz * halfH};
    float p3[3] = {cx - rx * halfW + ux * halfH, cy - ry * halfW + uy * halfH, cz - rz * halfW + uz * halfH};
    out.push_back({p0[0], p0[1], p0[2], 0, 1, r, g, b, a});
    out.push_back({p1[0], p1[1], p1[2], 1, 1, r, g, b, a});
    out.push_back({p2[0], p2[1], p2[2], 1, 0, r, g, b, a});
    out.push_back({p0[0], p0[1], p0[2], 0, 1, r, g, b, a});
    out.push_back({p2[0], p2[1], p2[2], 1, 0, r, g, b, a});
    out.push_back({p3[0], p3[1], p3[2], 0, 0, r, g, b, a});
}

static void draw_sprite_batch(PreviewState &st, const float vp[16], GLuint tex,
                              const std::vector<BillboardVert> &verts, bool additive, int kind = 0) {
    if (verts.empty()) return;
    glUseProgram(st.progSpr);
    glUniformMatrix4fv(glGetUniformLocation(st.progSpr, "uVp"), 1, GL_FALSE, vp);
    glUniform1i(glGetUniformLocation(st.progSpr, "uTex"), 0);
    glUniform1i(glGetUniformLocation(st.progSpr, "uUseTex"), tex ? 1 : 0);
    glUniform1i(glGetUniformLocation(st.progSpr, "uKind"), kind);
    glUniform1f(glGetUniformLocation(st.progSpr, "uTime"), st.timeSec);
    glActiveTexture(GL_TEXTURE0);
    glBindTexture(GL_TEXTURE_2D, tex ? tex : st.whiteTex);
    glEnable(GL_BLEND);
    glBlendFunc(GL_SRC_ALPHA, additive ? GL_ONE : GL_ONE_MINUS_SRC_ALPHA);
    glDepthMask(GL_FALSE);
    glBindBuffer(GL_ARRAY_BUFFER, st.dynVbo);
    glBufferData(GL_ARRAY_BUFFER, (GLsizeiptr)(verts.size() * sizeof(BillboardVert)), verts.data(), GL_STREAM_DRAW);
    glEnableVertexAttribArray(0);
    glEnableVertexAttribArray(1);
    glEnableVertexAttribArray(2);
    glVertexAttribPointer(0, 3, GL_FLOAT, GL_FALSE, sizeof(BillboardVert), (void*)offsetof(BillboardVert, x));
    glVertexAttribPointer(1, 2, GL_FLOAT, GL_FALSE, sizeof(BillboardVert), (void*)offsetof(BillboardVert, u));
    glVertexAttribPointer(2, 4, GL_FLOAT, GL_FALSE, sizeof(BillboardVert), (void*)offsetof(BillboardVert, r));
    glDrawArrays(GL_TRIANGLES, 0, (GLsizei)verts.size());
    glDisableVertexAttribArray(0);
    glDisableVertexAttribArray(1);
    glDisableVertexAttribArray(2);
}

static void update_and_draw_real_aura(PreviewState &st, const float vp[16],
                                      float camRightX, float camRightY, float camRightZ,
                                      float camFwdX, float camFwdZ,
                                      float auraCol[3], float bodySc) {
    // Style 7 = Off, or intensity <= 0.05
    if (st.auraStyleIdx == 7 || st.auraIntensity <= 0.05f) return;

    const float dt = 0.016f;
    float inten = std::clamp(st.auraIntensity, 0.15f, 2.0f);
    int nAnchors = (int)(st.scene.auraAnchors.size() / 3);
    if (nAnchors <= 0) return;

    // Style-driven Tenkaichi aura characteristics
    float flameSpeed = 1.65f;
    float flameSizeMul = 1.0f;
    float spreadMul = 1.0f;
    bool hasDarkCore = (st.auraStyleIdx == 6); // Sombria / Rosé
    bool hasLightning = (st.auraStyleIdx == 2 || st.auraStyleIdx == 5 || st.auraStyleIdx == 6 ||
                         (st.auraStyleIdx == 4 && inten >= 0.9f) || inten >= 1.38f);
    if (st.auraStyleIdx == 0) { flameSpeed = 1.25f; flameSizeMul = 0.85f; } // Clássica
    else if (st.auraStyleIdx == 1) { flameSpeed = 1.85f; flameSizeMul = 1.05f; } // Super Saiyajin
    else if (st.auraStyleIdx == 2) { flameSpeed = 2.15f; flameSizeMul = 1.12f; } // SSJ2 / Raios
    else if (st.auraStyleIdx == 3) { flameSpeed = 2.25f; flameSizeMul = 1.18f; spreadMul = 1.12f; } // Deus / Chamas
    else if (st.auraStyleIdx == 4) { flameSpeed = 1.45f; flameSizeMul = 1.05f; spreadMul = 1.15f; } // Instinto Superior
    else if (st.auraStyleIdx == 5) { flameSpeed = 2.50f; flameSizeMul = 1.32f; spreadMul = 1.25f; } // Lendário / Bio

    // 1. Subtle flat ground Ki energy ring under feet
    if (st.floorRingVbo) {
        float fm[16], fmvp[16];
        mat4_ident(fm);
        float rSc = bodySc * (0.85f + 0.30f * inten);
        fm[0] = rSc; fm[5] = 1.0f; fm[10] = rSc;
        fm[12] = 0.0f; fm[13] = 0.01f; fm[14] = 0.0f;
        mat4_mul(fmvp, vp, fm);
        glUseProgram(st.progFx);
        glUniformMatrix4fv(glGetUniformLocation(st.progFx, "uMvp"), 1, GL_FALSE, fmvp);
        glUniform3fv(glGetUniformLocation(st.progFx, "uTint"), 1, auraCol);
        glUniform1f(glGetUniformLocation(st.progFx, "uAlpha"), std::clamp(0.28f * inten, 0.08f, 0.45f));
        glUniform1f(glGetUniformLocation(st.progFx, "uTime"), st.timeSec);
        glUniform1i(glGetUniformLocation(st.progFx, "uMode"), 0);
        glEnable(GL_BLEND);
        glBlendFunc(GL_SRC_ALPHA, GL_ONE);
        glDepthMask(GL_FALSE);
        glBindBuffer(GL_ARRAY_BUFFER, st.floorRingVbo);
        glEnableVertexAttribArray(0); glEnableVertexAttribArray(1);
        glVertexAttribPointer(0, 3, GL_FLOAT, GL_FALSE, 28, (void*)0);
        glVertexAttribPointer(1, 4, GL_FLOAT, GL_FALSE, 28, (void*)12);
        glDrawArrays(GL_TRIANGLES, 0, st.floorRingVerts);
        glDisableVertexAttribArray(0); glDisableVertexAttribArray(1);
    }

    // 2. Update & draw 36 REAL PS2 Tenkaichi billboard flame tongues framing the fighter's silhouette
    int activeFlames = std::clamp((int)(16 + 18 * inten), 10, (int)st.flames.size());
    std::vector<BillboardVert> darkVerts;
    std::vector<BillboardVert> flameBatches[4];
    for (int i = 0; i < activeFlames; i++) {
        AuraFlame &f = st.flames[i];
        f.age += dt;
        if (f.age >= f.life) {
            int ai = (int)(st.randf() * nAnchors) % nAnchors;
            float ax = st.scene.auraAnchors[ai * 3 + 0] * bodySc;
            float ay = st.scene.auraAnchors[ai * 3 + 1] * bodySc;
            float az = st.scene.auraAnchors[ai * 3 + 2] * bodySc;
            float ang = st.randf() * 6.2831853f;
            // Frame around the fighter's silhouette & bias slightly behind so face/chest stay razor-clear!
            float rad = (0.28f + st.randf() * 0.24f) * bodySc * spreadMul;
            f.x = ax + cosf(ang) * rad + camFwdX * (0.26f * bodySc);
            f.y = std::max(0.04f, ay * 0.82f + (st.randf() - 0.55f) * 0.22f * bodySc);
            f.z = az + sinf(ang) * rad + camFwdZ * (0.26f * bodySc);
            f.vx = cosf(ang) * (0.10f + st.randf() * 0.16f) * spreadMul;
            f.vy = (0.85f + st.randf() * 0.95f) * flameSpeed * bodySc;
            f.vz = sinf(ang) * (0.10f + st.randf() * 0.16f) * spreadMul;
            f.life = 0.26f + st.randf() * 0.30f;
            f.age = st.randf() * 0.08f;
            f.width = (0.22f + st.randf() * 0.20f) * bodySc * flameSizeMul;
            f.height = (0.46f + st.randf() * 0.44f) * bodySc * flameSizeMul * (0.80f + 0.22f * inten);
            f.phase = st.randf() * 6.2831853f;
            f.texSlot = i % std::max(1, st.auraFlameTexCount);
            f.darkCore = hasDarkCore && ((i % 3) == 0);
        } else {
            float sway = sinf(st.timeSec * 12.0f + f.phase) * 0.18f * dt;
            f.x += f.vx * dt + sway;
            f.y += f.vy * dt;
            f.z += f.vz * dt;
            f.vy *= 0.992f;
        }
        float t = std::clamp(f.age / std::max(0.05f, f.life), 0.0f, 1.0f);
        float alphaEnv = sinf(t * 3.14159265f);
        float w = f.width * (0.90f + 0.28f * t) * (1.0f - 0.40f * t * t);
        float h = f.height * (0.68f + 0.72f * t);
        if (f.darkCore) {
            push_billboard_quad(darkVerts, f.x, f.y + h * 0.32f, f.z,
                                camRightX, camRightY, camRightZ, 0.0f, 1.0f, 0.0f,
                                w * 0.95f, h * 0.85f,
                                auraCol[0] * 0.14f, auraCol[1] * 0.04f, auraCol[2] * 0.22f,
                                alphaEnv * 0.38f);
        } else {
            float a = alphaEnv * std::clamp(0.11f + 0.11f * inten, 0.08f, 0.28f);
            push_billboard_quad(flameBatches[f.texSlot], f.x, f.y + h * 0.32f, f.z,
                                camRightX, camRightY, camRightZ, 0.0f, 1.0f, 0.0f,
                                w, h, auraCol[0], auraCol[1], auraCol[2], a);
        }
    }
    if (!darkVerts.empty()) {
        draw_sprite_batch(st, vp, st.auraFlameTex[0], darkVerts, false, 0);
    }
    for (int t = 0; t < st.auraFlameTexCount && t < 4; t++) {
        draw_sprite_batch(st, vp, st.auraFlameTex[t], flameBatches[t], true, 0);
    }

    // 3. Rising glowing Ki sparks / Ultra Instinct stardust motes
    int activeSparks = std::clamp((int)(10 + 14 * inten), 6, (int)st.sparks.size());
    std::vector<BillboardVert> sparkVerts;
    for (int i = 0; i < activeSparks; i++) {
        AuraSpark &s = st.sparks[i];
        s.age += dt;
        if (s.age >= s.life) {
            float ang = st.randf() * 6.2831853f;
            float rad = (0.34f + st.randf() * 0.38f) * bodySc;
            s.x = cosf(ang) * rad;
            s.y = (0.05f + st.randf() * 0.85f) * bodySc;
            s.z = sinf(ang) * rad;
            s.vx = cosf(ang) * 0.16f;
            s.vy = (0.85f + st.randf() * 1.15f) * bodySc;
            s.vz = sinf(ang) * 0.16f;
            s.life = 0.45f + st.randf() * 0.55f;
            s.age = 0.0f;
            s.size = (0.026f + st.randf() * 0.032f) * bodySc * (st.auraStyleIdx == 4 ? 1.35f : 1.0f);
        } else {
            s.x += s.vx * dt;
            s.y += s.vy * dt;
            s.z += s.vz * dt;
        }
        float t = s.age / std::max(0.05f, s.life);
        float a = sinf(t * 3.14159265f) * std::clamp(0.45f + 0.30f * inten, 0.30f, 0.82f);
        push_billboard_quad(sparkVerts, s.x, s.y, s.z,
                            camRightX, camRightY, camRightZ, 0.0f, 1.0f, 0.0f,
                            s.size, s.size * 1.65f,
                            std::min(1.0f, auraCol[0] * 0.65f + 0.35f),
                            std::min(1.0f, auraCol[1] * 0.65f + 0.35f),
                            std::min(1.0f, auraCol[2] * 0.65f + 0.35f), a);
    }
    draw_sprite_batch(st, vp, st.auraSparkTex, sparkVerts, true, 1);

    // 4. Crackling 3D Jagged Super Saiyan Lightning Arcs (EftBolt style!)
    if (hasLightning) {
        std::vector<BillboardVert> boltVerts;
        int boltCount = (st.auraStyleIdx == 2 || st.auraStyleIdx == 5) ? 4 : 2;
        uint32_t tick = (uint32_t)(st.timeSec * 14.0f);
        for (int b = 0; b < boltCount; b++) {
            uint32_t h = (tick * 2654435761u) ^ ((uint32_t)b * 0x9E3779B9u);
            if ((h & 3u) == 0u) continue;
            auto hr = [&]() -> float { h = h * 1664525u + 1013904223u; return ((h >> 8) & 0xFFFFu) / 65535.0f; };
            float ang0 = hr() * 6.2831853f;
            float r0 = (0.34f + hr() * 0.24f) * bodySc;
            float y0 = (0.22f + hr() * 1.15f) * bodySc;
            float x0 = cosf(ang0) * r0, z0 = sinf(ang0) * r0;
            float ang1 = ang0 + (hr() - 0.5f) * 1.8f;
            float r1 = (0.36f + hr() * 0.26f) * bodySc;
            float y1 = std::clamp(y0 + (hr() - 0.35f) * 0.72f * bodySc, 0.12f, 1.80f * bodySc);
            float x1 = cosf(ang1) * r1, z1 = sinf(ang1) * r1;

            const int segs = 5;
            float px = x0, py = y0, pz = z0;
            for (int s = 1; s <= segs; s++) {
                float u = (float)s / segs;
                float nx = x0 + (x1 - x0) * u;
                float ny = y0 + (y1 - y0) * u;
                float nz = z0 + (z1 - z0) * u;
                if (s < segs) {
                    nx += (hr() - 0.5f) * 0.16f * bodySc;
                    ny += (hr() - 0.5f) * 0.14f * bodySc;
                    nz += (hr() - 0.5f) * 0.16f * bodySc;
                }
                float dx = nx - px, dy = ny - py, dz = nz - pz;
                float sl = sqrtf(dx * dx + dy * dy + dz * dz);
                if (sl > 1e-4f) {
                    float sx = camRightX * 0.016f * bodySc;
                    float sy = camRightY * 0.016f * bodySc;
                    float sz = camRightZ * 0.016f * bodySc;
                    float cr = std::min(1.0f, 0.55f + auraCol[0] * 0.45f);
                    float cg = std::min(1.0f, 0.75f + auraCol[1] * 0.35f);
                    float cb = 1.0f;
                    float a = 0.88f;
                    boltVerts.push_back({px - sx, py - sy, pz - sz, 0, 0, cr, cg, cb, a});
                    boltVerts.push_back({px + sx, py + sy, pz + sz, 1, 0, cr, cg, cb, a});
                    boltVerts.push_back({nx + sx, ny + sy, nz + sz, 1, 1, cr, cg, cb, a});
                    boltVerts.push_back({px - sx, py - sy, pz - sz, 0, 0, cr, cg, cb, a});
                    boltVerts.push_back({nx + sx, ny + sy, nz + sz, 1, 1, cr, cg, cb, a});
                    boltVerts.push_back({nx - sx, ny - sy, nz - sz, 0, 1, cr, cg, cb, a});
                }
                px = nx; py = ny; pz = nz;
            }
        }
        draw_sprite_batch(st, vp, st.auraBoltTex, boltVerts, true, 2);
    }
}

static void update_and_draw_stage_weather(PreviewState &st, const float vp[16],
                                          float camRightX, float camRightY, float camRightZ) {
    if (!st.scene.isStage || st.weatherMode == 0) return;
    const float dt = 0.016f;
    float R = st.scene.radius * 1.15f;
    float cx = st.scene.centerX, cy = st.scene.centerY, cz = st.scene.centerZ;
    std::vector<BillboardVert> verts;
    float cr = 0.85f, cg = 0.92f, cb = 1.0f, ca = 0.65f;
    if (st.weatherMode == 1) { cr = 0.68f; cg = 0.84f; cb = 1.0f; ca = 0.58f; } // Chuva
    else if (st.weatherMode == 2) { cr = 0.96f; cg = 0.98f; cb = 1.0f; ca = 0.78f; } // Neve
    else if (st.weatherMode == 3) { cr = 0.88f; cg = 0.72f; cb = 0.45f; ca = 0.52f; } // Areia/Poeira
    else if (st.weatherMode == 4) { cr = 1.0f; cg = 0.58f; cb = 0.22f; ca = 0.82f; } // Raios/Brasas

    for (auto &w : st.weather) {
        if (w.y < st.scene.minY - R * 0.2f || w.y > st.scene.minY + R * 1.4f) {
            w.x = cx + (st.randf() - 0.5f) * 2.0f * R;
            w.z = cz + (st.randf() - 0.5f) * 2.0f * R;
            w.y = (st.weatherMode == 4) ? (st.scene.minY + st.randf() * R * 0.35f)
                                        : (st.scene.minY + R * (0.25f + st.randf() * 0.95f));
            w.phase = st.randf() * 6.2831853f;
            if (st.weatherMode == 1) { // Rain
                w.vx = R * 0.08f; w.vy = -R * 1.35f; w.vz = 0.0f;
                w.width = R * 0.0055f; w.len = R * 0.065f;
            } else if (st.weatherMode == 2) { // Snow
                w.vx = (st.randf() - 0.5f) * R * 0.12f; w.vy = -R * 0.22f; w.vz = (st.randf() - 0.5f) * R * 0.12f;
                w.width = R * 0.014f; w.len = R * 0.014f;
            } else if (st.weatherMode == 3) { // Sandstorm
                w.vx = R * 0.95f; w.vy = -R * 0.06f; w.vz = R * 0.18f;
                w.width = R * 0.032f; w.len = R * 0.014f;
            } else { // Embers / Lightning
                w.vx = (st.randf() - 0.5f) * R * 0.18f; w.vy = R * (0.28f + st.randf() * 0.35f); w.vz = (st.randf() - 0.5f) * R * 0.18f;
                w.width = R * 0.015f; w.len = R * 0.024f;
            }
        } else {
            w.x += (w.vx + sinf(st.timeSec * 2.5f + w.phase) * R * 0.04f) * dt;
            w.y += w.vy * dt;
            w.z += w.vz * dt;
            if (w.x > cx + R) w.x -= 2.0f * R;
            if (w.x < cx - R) w.x += 2.0f * R;
        }
        push_billboard_quad(verts, w.x, w.y, w.z,
                            camRightX, camRightY, camRightZ, 0.0f, 1.0f, 0.0f,
                            w.width, w.len, cr, cg, cb, ca);
    }
    draw_sprite_batch(st, vp, st.auraSparkTex, verts, st.weatherMode == 4 || st.weatherMode == 1, 3);
}

static void draw_sky(PreviewState &st) {
    glDisable(GL_DEPTH_TEST);
    glDepthMask(GL_FALSE);
    glUseProgram(st.progSky);
    float top[3], mid[3], bot[3], glow[3];
    if (!st.isStageMode) {
        top[0] = 0.04f; top[1] = 0.07f; top[2] = 0.14f;
        mid[0] = 0.09f; mid[1] = 0.14f; mid[2] = 0.25f;
        bot[0] = 0.03f; bot[1] = 0.05f; bot[2] = 0.10f;
        glow[0] = ((st.auraRgb >> 16) & 0xFF) / 255.0f;
        glow[1] = ((st.auraRgb >> 8) & 0xFF) / 255.0f;
        glow[2] = (st.auraRgb & 0xFF) / 255.0f;
        if (st.auraStyleIdx == 7 || st.auraIntensity <= 0.05f) {
            glow[0] = 0.25f; glow[1] = 0.45f; glow[2] = 0.80f;
        }
    } else {
        switch (st.skyMode) {
        case 1: // Entardecer
            top[0] = 0.22f; top[1] = 0.11f; top[2] = 0.26f;
            mid[0] = 0.90f; mid[1] = 0.44f; mid[2] = 0.20f;
            bot[0] = 0.36f; bot[1] = 0.18f; bot[2] = 0.14f;
            glow[0] = 1.0f; glow[1] = 0.68f; glow[2] = 0.28f;
            break;
        case 2: // Noite
            top[0] = 0.02f; top[1] = 0.04f; top[2] = 0.12f;
            mid[0] = 0.07f; mid[1] = 0.13f; mid[2] = 0.30f;
            bot[0] = 0.02f; bot[1] = 0.03f; bot[2] = 0.08f;
            glow[0] = 0.38f; glow[1] = 0.58f; glow[2] = 1.0f;
            break;
        case 3: // Espaço / Cósmico
            top[0] = 0.02f; top[1] = 0.01f; top[2] = 0.07f;
            mid[0] = 0.14f; mid[1] = 0.06f; mid[2] = 0.28f;
            bot[0] = 0.01f; bot[1] = 0.01f; bot[2] = 0.04f;
            glow[0] = 0.74f; glow[1] = 0.35f; glow[2] = 1.0f;
            break;
        case 4: // Tormenta
            top[0] = 0.09f; top[1] = 0.12f; top[2] = 0.16f;
            mid[0] = 0.24f; mid[1] = 0.29f; mid[2] = 0.36f;
            bot[0] = 0.09f; bot[1] = 0.11f; bot[2] = 0.14f;
            glow[0] = 0.58f; glow[1] = 0.80f; glow[2] = 1.0f;
            break;
        case 5: // Namek Esmeralda
            top[0] = 0.06f; top[1] = 0.42f; top[2] = 0.26f;
            mid[0] = 0.18f; mid[1] = 0.72f; mid[2] = 0.44f;
            bot[0] = 0.09f; bot[1] = 0.34f; bot[2] = 0.22f;
            glow[0] = 0.45f; glow[1] = 1.0f; glow[2] = 0.65f;
            break;
        default: // Dia Claro
            top[0] = 0.14f; top[1] = 0.44f; top[2] = 0.86f;
            mid[0] = 0.55f; mid[1] = 0.78f; mid[2] = 0.96f;
            bot[0] = 0.26f; bot[1] = 0.42f; bot[2] = 0.58f;
            glow[0] = 1.0f; glow[1] = 0.94f; glow[2] = 0.75f;
            break;
        }
    }
    glUniform3fv(glGetUniformLocation(st.progSky, "uTopCol"), 1, top);
    glUniform3fv(glGetUniformLocation(st.progSky, "uMidCol"), 1, mid);
    glUniform3fv(glGetUniformLocation(st.progSky, "uBotCol"), 1, bot);
    glUniform3fv(glGetUniformLocation(st.progSky, "uGlowCol"), 1, glow);
    glUniform2f(glGetUniformLocation(st.progSky, "uCenterUv"), 0.5f + st.viewOffsetX * 0.5f, 0.48f + st.viewOffsetY * 0.5f);
    glUniform1f(glGetUniformLocation(st.progSky, "uTime"), st.timeSec);
    static const float quad[12] = {-1,-1, 1,-1, 1,1, -1,-1, 1,1, -1,1};
    glBindBuffer(GL_ARRAY_BUFFER, 0);
    glEnableVertexAttribArray(0);
    glVertexAttribPointer(0, 2, GL_FLOAT, GL_FALSE, 0, quad);
    glDrawArrays(GL_TRIANGLES, 0, 6);
    glDisableVertexAttribArray(0);
    glDepthMask(GL_TRUE);
    glEnable(GL_DEPTH_TEST);
}

static void render_frame(PreviewState &st) {
    if (!st.glReady) return;
    if (!st.gameDataDir.empty()) {
        load_real_ps2_aura_textures(st);
    }

    if (st.needReloadModel) {
        st.needReloadModel = false;
        st.needRecolor = false;
        free_scene_gl(st);
        st.scene = ParsedScene{};
        if (st.isStageMode) {
            parse_stage_scene(st.gameDataDir, st.gameId, st.stageId, st.customStagePak, st.scene);
        } else {
            parse_character_scene(st.gameDataDir, st.gameId, st.bodyId, st.costumeIdx, st.damageLevel,
                                  st.partIds12, st.extraSlots4, st.extraFighters4, st.extraCostumes4,
                                  st.sizes7, st.customBodyPak,
                                  st.hairRgb, st.outfitRgb, st.accentRgb, st.scene);
        }
        upload_scene_gl(st);
    } else if (st.needRecolor) {
        st.needRecolor = false;
        if (!st.scene.isStage) {
            decode_char_textures(st.scene, st.hairRgb, st.outfitRgb, st.accentRgb);
            upload_scene_textures(st);
        }
    }

    const float dt = 0.016f;
    if (!st.transparentCapture) st.timeSec += dt;

    // Step REAL PS2 skeletal animation every frame!
    if (!st.scene.isStage && !st.scene.bones.empty()) {
        evaluate_character_pose(st.scene, st.poseIdx, st.transparentCapture ? 0.0f : dt, st.timeSec);
        update_skinned_vbos(st);
    }

    const bool alphaPortraitFrame = st.transparentCapture && !st.scene.isStage;
    glViewport(0, 0, st.width, st.height);
    if (alphaPortraitFrame) {
        glClearColor(0.0f, 0.0f, 0.0f, 0.0f);
    } else {
        glClearColor(0.05f, 0.08f, 0.14f, 1.0f);
    }
    glClear(GL_COLOR_BUFFER_BIT | GL_DEPTH_BUFFER_BIT);

    if (!alphaPortraitFrame) {
        draw_sky(st);
    }

    float aspect = (float)st.width / (float)std::max(1, st.height);
    float proj[16], view[16], model[16], vp[16], mvp[16];
    float bodySc = st.scene.isStage ? 1.0f : std::clamp(st.bodyScale, 0.55f, 1.85f);
    float charHeight = std::max(1.4f, st.scene.maxY * bodySc);
    float aspectPad = (aspect < 1.15f) ? 1.28f : 1.0f;
    float distBase = st.scene.isStage ? (st.scene.radius * 1.45f) : (charHeight * 2.15f * aspectPad);
    float dist = distBase / std::clamp(st.zoom, 0.45f, 2.8f);
    float yaw = st.yawDeg * 0.01745329f;
    float pitch = std::clamp(st.pitchDeg, -30.0f, 65.0f) * 0.01745329f;
    float cx = st.scene.centerX;
    float cy = st.scene.isStage ? st.scene.centerY : (charHeight * 0.50f);
    float cz = st.scene.centerZ;
    float ex = cx + dist * cosf(pitch) * sinf(yaw);
    float ey = cy + dist * sinf(pitch);
    float ez = cz + dist * cosf(pitch) * cosf(yaw);
    float camFwdX = -sinf(yaw), camFwdZ = -cosf(yaw);

    float zn = st.scene.isStage ? 1.0f : 0.05f;
    float zf = st.scene.isStage ? 8000.0f : 50.0f;
    mat4_persp(proj, 38.0f * 0.01745329f, aspect, zn, zf);
    proj[8] -= st.viewOffsetX;
    proj[9] -= st.viewOffsetY;
    mat4_lookat(view, ex, ey, ez, cx, cy, cz);
    mat4_mul(vp, proj, view);
    mat4_ident(model);
    if (!st.scene.isStage) {
        model[0] = bodySc; model[5] = bodySc; model[10] = bodySc;
    }
    mat4_mul(mvp, vp, model);

    // Camera right vector (row 0 of view matrix) for crisp camera-facing billboards
    float camRightX = view[0], camRightY = view[4], camRightZ = view[8];

    float auraCol[3] = {
        ((st.auraRgb >> 16) & 0xFF) / 255.0f,
        ((st.auraRgb >> 8) & 0xFF) / 255.0f,
        (st.auraRgb & 0xFF) / 255.0f,
    };
    float effectiveAuraStr = (st.auraStyleIdx == 7) ? 0.0f : std::clamp(st.auraIntensity, 0.0f, 2.0f);

    float ambTint[3] = {
        ((st.ambientRgb >> 16) & 0xFF) / 255.0f,
        ((st.ambientRgb >> 8) & 0xFF) / 255.0f,
        (st.ambientRgb & 0xFF) / 255.0f,
    };
    if (st.skyMode == 2)      { ambTint[0] *= 0.62f; ambTint[1] *= 0.72f; ambTint[2] *= 0.96f; }
    else if (st.skyMode == 1) { ambTint[0] *= 1.12f; ambTint[1] *= 0.80f; ambTint[2] *= 0.62f; }
    else if (st.skyMode == 3) { ambTint[0] *= 0.80f; ambTint[1] *= 0.74f; ambTint[2] *= 1.06f; }
    else if (st.skyMode == 4) { ambTint[0] *= 0.72f; ambTint[1] *= 0.78f; ambTint[2] *= 0.86f; }
    else if (st.skyMode == 5) { ambTint[0] *= 0.76f; ambTint[1] *= 1.12f; ambTint[2] *= 0.82f; }

    float fogCol[3] = {0.55f, 0.72f, 0.92f};
    float fogDens = 0.0f;
    if (st.scene.isStage) {
        if (st.weatherMode == 1)      { fogCol[0]=0.35f; fogCol[1]=0.46f; fogCol[2]=0.62f; fogDens = 0.00075f; }
        else if (st.weatherMode == 2) { fogCol[0]=0.86f; fogCol[1]=0.91f; fogCol[2]=0.97f; fogDens = 0.00085f; }
        else if (st.weatherMode == 3) { fogCol[0]=0.80f; fogCol[1]=0.64f; fogCol[2]=0.38f; fogDens = 0.00095f; }
        else if (st.weatherMode == 4) { fogCol[0]=0.30f; fogCol[1]=0.24f; fogCol[2]=0.48f; fogDens = 0.00065f; }
    }

    // 1. Main 3D PS2 Model (Character with REAL skeletal animation OR Real Stage ISO Geometry + Sky Dome!)
    glUseProgram(st.progMain);
    glUniformMatrix4fv(glGetUniformLocation(st.progMain, "uMvp"), 1, GL_FALSE, mvp);
    glUniformMatrix4fv(glGetUniformLocation(st.progMain, "uModel"), 1, GL_FALSE, model);
    glUniform1i(glGetUniformLocation(st.progMain, "uIsStage"), st.scene.isStage ? 1 : 0);
    glUniform3f(glGetUniformLocation(st.progMain, "uCamPos"), ex, ey, ez);
    glUniform3f(glGetUniformLocation(st.progMain, "uLightDir"), 0.55f, 0.85f, 0.65f);
    glUniform3fv(glGetUniformLocation(st.progMain, "uAmbientTint"), 1, ambTint);
    glUniform3fv(glGetUniformLocation(st.progMain, "uAuraCol"), 1, auraCol);
    glUniform1f(glGetUniformLocation(st.progMain, "uAuraStr"), effectiveAuraStr);
    glUniform3fv(glGetUniformLocation(st.progMain, "uFogCol"), 1, fogCol);
    glUniform1f(glGetUniformLocation(st.progMain, "uFogDensity"), fogDens);
    glUniform1i(glGetUniformLocation(st.progMain, "uTex"), 0);
    glActiveTexture(GL_TEXTURE0);
    glDisable(GL_CULL_FACE);

    auto drawGroups = [&](bool transPass) {
        if (transPass) {
            glEnable(GL_BLEND);
            glBlendFuncSeparate(GL_SRC_ALPHA, GL_ONE_MINUS_SRC_ALPHA, GL_ONE, GL_ONE_MINUS_SRC_ALPHA);
            glDepthMask(GL_FALSE);
        } else {
            glDisable(GL_BLEND);
            glDepthMask(GL_TRUE);
        }
        for (const auto &g : st.scene.groups) {
            if (!g.vbo || g.vertCount <= 0) continue;
            // Render REAL disc sky dome when skyMode == 0 (Original/Dia); swap to custom sky dome for Night/Sunset/Space/Storm
            if (st.scene.isStage && g.isSky && st.skyMode != 0) continue;
            if (g.transparent != transPass) continue;
            glBindTexture(GL_TEXTURE_2D, g.texId ? g.texId : st.whiteTex);
            glUniform1i(glGetUniformLocation(st.progMain, "uHasTex"), (g.texId && g.texId != st.whiteTex) ? 1 : 0);
            glUniform1i(glGetUniformLocation(st.progMain, "uIsSky"), g.isSky ? 1 : 0);
            glBindBuffer(GL_ARRAY_BUFFER, g.vbo);
            glEnableVertexAttribArray(0);
            glEnableVertexAttribArray(1);
            glEnableVertexAttribArray(2);
            glEnableVertexAttribArray(3);
            glEnableVertexAttribArray(4);
            glVertexAttribPointer(0, 3, GL_FLOAT, GL_FALSE, sizeof(MeshVertex), (void*)offsetof(MeshVertex, x));
            glVertexAttribPointer(1, 3, GL_FLOAT, GL_FALSE, sizeof(MeshVertex), (void*)offsetof(MeshVertex, nx));
            glVertexAttribPointer(2, 2, GL_FLOAT, GL_FALSE, sizeof(MeshVertex), (void*)offsetof(MeshVertex, u));
            glVertexAttribPointer(3, 4, GL_FLOAT, GL_FALSE, sizeof(MeshVertex), (void*)offsetof(MeshVertex, r));
            glVertexAttribPointer(4, 1, GL_FLOAT, GL_FALSE, sizeof(MeshVertex), (void*)offsetof(MeshVertex, partTag));
            glDrawArrays(GL_TRIANGLES, 0, g.vertCount);
        }
        glDisableVertexAttribArray(0);
        glDisableVertexAttribArray(1);
        glDisableVertexAttribArray(2);
        glDisableVertexAttribArray(3);
        glDisableVertexAttribArray(4);
        glDepthMask(GL_TRUE);
    };
    drawGroups(false);
    drawGroups(true);

    // 2. REAL Tenkaichi Billboard Flame + Spark + Lightning Aura (ZERO cylinder!) OR Stage Bounds + Weather!
    if (!st.scene.isStage) {
        if (!alphaPortraitFrame) {
            update_and_draw_real_aura(st, vp, camRightX, camRightY, camRightZ, camFwdX, camFwdZ, auraCol, bodySc);
        }
    } else {
        if (st.ringVbo) {
            float rModel[16], rMvp[16];
            mat4_ident(rModel);
            float ringR = st.scene.radius * 0.72f * std::clamp(st.arenaScale, 0.65f, 1.85f);
            float ringH = st.scene.radius * 0.24f;
            rModel[0] = ringR; rModel[5] = ringH; rModel[10] = ringR;
            rModel[12] = cx; rModel[13] = st.scene.minY; rModel[14] = cz;
            mat4_mul(rMvp, vp, rModel);
            glUseProgram(st.progFx);
            glUniformMatrix4fv(glGetUniformLocation(st.progFx, "uMvp"), 1, GL_FALSE, rMvp);
            glUniform3f(glGetUniformLocation(st.progFx, "uTint"), 0.22f, 0.85f, 1.0f);
            glUniform1f(glGetUniformLocation(st.progFx, "uAlpha"), 0.50f);
            glUniform1f(glGetUniformLocation(st.progFx, "uTime"), st.timeSec);
            glUniform1i(glGetUniformLocation(st.progFx, "uMode"), 2);
            glEnable(GL_BLEND);
            glBlendFunc(GL_SRC_ALPHA, GL_ONE);
            glDepthMask(GL_FALSE);
            glBindBuffer(GL_ARRAY_BUFFER, st.ringVbo);
            glEnableVertexAttribArray(0); glEnableVertexAttribArray(1);
            glVertexAttribPointer(0, 3, GL_FLOAT, GL_FALSE, 28, (void*)0);
            glVertexAttribPointer(1, 4, GL_FLOAT, GL_FALSE, 28, (void*)12);
            glDrawArrays(GL_TRIANGLES, 0, st.ringVerts);
            glDisableVertexAttribArray(0); glDisableVertexAttribArray(1);
        }
        update_and_draw_stage_weather(st, vp, camRightX, camRightY, camRightZ);
    }
    glDepthMask(GL_TRUE);
    glDisable(GL_BLEND);
}

} // namespace

// ---------------------------------------------------------------------------
// JNI Entry Points (com.dfdx047.dragonrage.ui.components.StudioPreviewNative)
// ---------------------------------------------------------------------------
extern "C" {

JNIEXPORT void JNICALL
Java_com_dfdx047_dragonrage_ui_components_StudioPreviewNative_nativeOnSurfaceCreated(JNIEnv *, jclass) {
    std::lock_guard<std::mutex> lk(gPrev.mtx);
    gPrev.glReady = false;
    gPrev.texIds.clear();
    gPrev.auraFlameTexCount = 0;
    for (int i = 0; i < 4; i++) gPrev.auraFlameTex[i] = 0;
    gPrev.auraSparkTex = 0;
    gPrev.auraBoltTex = 0;
    gPrev.fxLoadedDir.clear();
    for (auto &g : gPrev.scene.groups) { g.vbo = 0; g.texId = 0; }
    init_gl(gPrev);
    gPrev.needReloadModel = true;
}

JNIEXPORT void JNICALL
Java_com_dfdx047_dragonrage_ui_components_StudioPreviewNative_nativeOnSurfaceChanged(JNIEnv *, jclass, jint w, jint h) {
    std::lock_guard<std::mutex> lk(gPrev.mtx);
    gPrev.width = std::max(1, (int)w);
    gPrev.height = std::max(1, (int)h);
}

JNIEXPORT void JNICALL
Java_com_dfdx047_dragonrage_ui_components_StudioPreviewNative_nativeOnDrawFrame(JNIEnv *, jclass) {
    std::lock_guard<std::mutex> lk(gPrev.mtx);
    render_frame(gPrev);
}

JNIEXPORT void JNICALL
Java_com_dfdx047_dragonrage_ui_components_StudioPreviewNative_nativeRelease(JNIEnv *, jclass) {
    std::lock_guard<std::mutex> lk(gPrev.mtx);
    if (!gPrev.glReady) return;
    free_scene_gl(gPrev);
    for (int i = 0; i < 4; i++) {
        if (gPrev.auraFlameTex[i]) { glDeleteTextures(1, &gPrev.auraFlameTex[i]); gPrev.auraFlameTex[i] = 0; }
    }
    gPrev.auraFlameTexCount = 0;
    if (gPrev.auraSparkTex) { glDeleteTextures(1, &gPrev.auraSparkTex); gPrev.auraSparkTex = 0; }
    if (gPrev.auraBoltTex && gPrev.auraBoltTex != gPrev.auraSparkTex) {
        glDeleteTextures(1, &gPrev.auraBoltTex);
    }
    gPrev.auraBoltTex = 0;
    if (gPrev.whiteTex) { glDeleteTextures(1, &gPrev.whiteTex); gPrev.whiteTex = 0; }
    if (gPrev.ringVbo) { glDeleteBuffers(1, &gPrev.ringVbo); gPrev.ringVbo = 0; }
    if (gPrev.floorRingVbo) { glDeleteBuffers(1, &gPrev.floorRingVbo); gPrev.floorRingVbo = 0; }
    if (gPrev.dynVbo) { glDeleteBuffers(1, &gPrev.dynVbo); gPrev.dynVbo = 0; }
    if (gPrev.progMain) { glDeleteProgram(gPrev.progMain); gPrev.progMain = 0; }
    if (gPrev.progSky)  { glDeleteProgram(gPrev.progSky);  gPrev.progSky = 0; }
    if (gPrev.progFx)   { glDeleteProgram(gPrev.progFx);   gPrev.progFx = 0; }
    if (gPrev.progSpr)  { glDeleteProgram(gPrev.progSpr);  gPrev.progSpr = 0; }
    gPrev.fxLoadedDir.clear();
    gPrev.glReady = false;
    gPrev.needReloadModel = true;
}

JNIEXPORT void JNICALL
Java_com_dfdx047_dragonrage_ui_components_StudioPreviewNative_nativeSetTransparentCapture(JNIEnv *, jclass, jboolean enabled) {
    std::lock_guard<std::mutex> lk(gPrev.mtx);
    gPrev.transparentCapture = (enabled == JNI_TRUE);
}

JNIEXPORT void JNICALL
Java_com_dfdx047_dragonrage_ui_components_StudioPreviewNative_nativeSetExtraLayers(
    JNIEnv *env, jclass, jintArray jSlots4, jintArray jFighters4, jintArray jCostumes4
) {
    int slots[4] = {-1,-1,-1,-1};
    int fighters[4] = {-1,-1,-1,-1};
    int costumes[4] = {0,0,0,0};
    if (jSlots4 && env->GetArrayLength(jSlots4) >= 4) {
        jint *a = env->GetIntArrayElements(jSlots4, nullptr);
        if (a) { for (int i = 0; i < 4; i++) slots[i] = (int)a[i]; env->ReleaseIntArrayElements(jSlots4, a, JNI_ABORT); }
    }
    if (jFighters4 && env->GetArrayLength(jFighters4) >= 4) {
        jint *a = env->GetIntArrayElements(jFighters4, nullptr);
        if (a) { for (int i = 0; i < 4; i++) fighters[i] = (int)a[i]; env->ReleaseIntArrayElements(jFighters4, a, JNI_ABORT); }
    }
    if (jCostumes4 && env->GetArrayLength(jCostumes4) >= 4) {
        jint *a = env->GetIntArrayElements(jCostumes4, nullptr);
        if (a) { for (int i = 0; i < 4; i++) costumes[i] = (int)a[i]; env->ReleaseIntArrayElements(jCostumes4, a, JNI_ABORT); }
    }
    std::lock_guard<std::mutex> lk(gPrev.mtx);
    if (memcmp(gPrev.extraSlots4, slots, sizeof(slots)) != 0 ||
        memcmp(gPrev.extraFighters4, fighters, sizeof(fighters)) != 0 ||
        memcmp(gPrev.extraCostumes4, costumes, sizeof(costumes)) != 0) {
        memcpy(gPrev.extraSlots4, slots, sizeof(slots));
        memcpy(gPrev.extraFighters4, fighters, sizeof(fighters));
        memcpy(gPrev.extraCostumes4, costumes, sizeof(costumes));
        gPrev.needReloadModel = true;
    }
}

JNIEXPORT void JNICALL
Java_com_dfdx047_dragonrage_ui_components_StudioPreviewNative_nativeSetCharacterEx(
    JNIEnv *env, jclass, jstring jGameData, jstring jGameId,
    jint bodyId, jint costumeIdx, jint damageLevel,
    jintArray jPartIds12, jintArray jSizes7, jstring jCustomBodyPak,
    jint hairRgb, jint outfitRgb, jint accentRgb,
    jint auraRgb, jint auraStyleIdx, jfloat auraIntensity, jfloat bodyScale, jint poseIdx
) {
    const char *gd = jGameData ? env->GetStringUTFChars(jGameData, nullptr) : "";
    const char *gi = jGameId ? env->GetStringUTFChars(jGameId, nullptr) : "bt3";
    const char *cb = jCustomBodyPak ? env->GetStringUTFChars(jCustomBodyPak, nullptr) : "";
    std::string sGd(gd), sGi(gi), sCb(cb);
    if (jGameData) env->ReleaseStringUTFChars(jGameData, gd);
    if (jGameId) env->ReleaseStringUTFChars(jGameId, gi);
    if (jCustomBodyPak) env->ReleaseStringUTFChars(jCustomBodyPak, cb);

    int parts[12] = {-1,-1,-1,-1,-1,-1,-1,-1,-1,-1,-1,-1};
    int sizes[7] = {100,100,100,100,100,100,100};
    if (jPartIds12 && env->GetArrayLength(jPartIds12) >= 12) {
        jint *arr = env->GetIntArrayElements(jPartIds12, nullptr);
        if (arr) {
            for (int i = 0; i < 12; i++) parts[i] = (int)arr[i];
            env->ReleaseIntArrayElements(jPartIds12, arr, JNI_ABORT);
        }
    }
    if (jSizes7 && env->GetArrayLength(jSizes7) >= 7) {
        jint *arr = env->GetIntArrayElements(jSizes7, nullptr);
        if (arr) {
            for (int i = 0; i < 7; i++) sizes[i] = (int)arr[i];
            env->ReleaseIntArrayElements(jSizes7, arr, JNI_ABORT);
        }
    }

    std::lock_guard<std::mutex> lk(gPrev.mtx);
    bool geomChanged = gPrev.isStageMode || gPrev.gameDataDir != sGd || gPrev.gameId != sGi ||
                       gPrev.bodyId != (int)bodyId || gPrev.costumeIdx != (int)costumeIdx ||
                       gPrev.damageLevel != (int)damageLevel || gPrev.customBodyPak != sCb ||
                       memcmp(gPrev.partIds12, parts, sizeof(parts)) != 0 ||
                       memcmp(gPrev.sizes7, sizes, sizeof(sizes)) != 0;
    uint32_t hRgb = (uint32_t)hairRgb & 0x01FFFFFFu;
    uint32_t oRgb = (uint32_t)outfitRgb & 0x01FFFFFFu;
    uint32_t aRgb = (uint32_t)accentRgb & 0x01FFFFFFu;
    bool colChanged = gPrev.hairRgb != hRgb ||
                      gPrev.outfitRgb != oRgb ||
                      gPrev.accentRgb != aRgb;
    gPrev.isStageMode = false;
    gPrev.gameDataDir = sGd;
    gPrev.gameId = sGi;
    gPrev.customBodyPak = sCb;
    gPrev.bodyId = (int)bodyId;
    gPrev.costumeIdx = (int)costumeIdx;
    gPrev.damageLevel = (int)damageLevel;
    memcpy(gPrev.partIds12, parts, sizeof(parts));
    memcpy(gPrev.sizes7, sizes, sizeof(sizes));
    gPrev.hairRgb = hRgb;
    gPrev.outfitRgb = oRgb;
    gPrev.accentRgb = aRgb;
    gPrev.auraRgb = (uint32_t)auraRgb & 0x00FFFFFFu;
    gPrev.auraStyleIdx = (int)auraStyleIdx;
    gPrev.auraIntensity = (float)auraIntensity;
    gPrev.bodyScale = (float)bodyScale;
    gPrev.poseIdx = (int)poseIdx;
    if (geomChanged) gPrev.needReloadModel = true;
    else if (colChanged) gPrev.needRecolor = true;
}

// Legacy signature compatibility wrapper
JNIEXPORT void JNICALL
Java_com_dfdx047_dragonrage_ui_components_StudioPreviewNative_nativeSetCharacter(
    JNIEnv *env, jclass cls, jstring jGameData, jstring jGameId,
    jint bodyId, jint hairId, jboolean damaged, jstring jCustomBodyPak,
    jint hairRgb, jint outfitRgb, jint accentRgb,
    jint auraRgb, jfloat auraIntensity, jfloat bodyScale, jint poseIdx
) {
    jintArray parts = env->NewIntArray(12);
    jint p[12] = {hairId, -1,-1,-1,-1,-1,-1,-1,-1,-1,-1,-1};
    env->SetIntArrayRegion(parts, 0, 12, p);
    jintArray sizes = env->NewIntArray(7);
    jint s[7] = {100,100,100,100,100,100,100};
    env->SetIntArrayRegion(sizes, 0, 7, s);
    Java_com_dfdx047_dragonrage_ui_components_StudioPreviewNative_nativeSetCharacterEx(
        env, cls, jGameData, jGameId, bodyId, 0, damaged ? 2 : 0, parts, sizes,
        jCustomBodyPak, hairRgb, outfitRgb, accentRgb, auraRgb, 1, auraIntensity, bodyScale, poseIdx);
    env->DeleteLocalRef(parts);
    env->DeleteLocalRef(sizes);
}

JNIEXPORT void JNICALL
Java_com_dfdx047_dragonrage_ui_components_StudioPreviewNative_nativeSetStage(
    JNIEnv *env, jclass, jstring jGameData, jstring jGameId,
    jint stageId, jstring jCustomPak,
    jint skyMode, jint ambientRgb, jint weatherMode, jfloat arenaScale
) {
    const char *gd = jGameData ? env->GetStringUTFChars(jGameData, nullptr) : "";
    const char *gi = jGameId ? env->GetStringUTFChars(jGameId, nullptr) : "bt3";
    const char *cp = jCustomPak ? env->GetStringUTFChars(jCustomPak, nullptr) : "";
    std::string sGd(gd), sGi(gi), sCp(cp);
    if (jGameData) env->ReleaseStringUTFChars(jGameData, gd);
    if (jGameId) env->ReleaseStringUTFChars(jGameId, gi);
    if (jCustomPak) env->ReleaseStringUTFChars(jCustomPak, cp);

    std::lock_guard<std::mutex> lk(gPrev.mtx);
    bool geomChanged = !gPrev.isStageMode || gPrev.gameDataDir != sGd || gPrev.gameId != sGi ||
                       gPrev.stageId != (int)stageId || gPrev.customStagePak != sCp;
    gPrev.isStageMode = true;
    gPrev.gameDataDir = sGd;
    gPrev.gameId = sGi;
    gPrev.stageId = (int)stageId;
    gPrev.customStagePak = sCp;
    gPrev.skyMode = (int)skyMode;
    gPrev.ambientRgb = (uint32_t)ambientRgb & 0x00FFFFFFu;
    gPrev.weatherMode = (int)weatherMode;
    gPrev.arenaScale = (float)arenaScale;
    if (geomChanged) {
        gPrev.needReloadModel = true;
        gPrev.pitchDeg = 22.0f;
        gPrev.yawDeg = 35.0f;
    }
}

JNIEXPORT void JNICALL
Java_com_dfdx047_dragonrage_ui_components_StudioPreviewNative_nativeOrbit(JNIEnv *, jclass, jfloat dYaw, jfloat dPitch) {
    std::lock_guard<std::mutex> lk(gPrev.mtx);
    gPrev.yawDeg += (float)dYaw;
    if (gPrev.yawDeg > 360.0f) gPrev.yawDeg -= 360.0f;
    if (gPrev.yawDeg < -360.0f) gPrev.yawDeg += 360.0f;
    gPrev.pitchDeg = std::clamp(gPrev.pitchDeg + (float)dPitch, -25.0f, 65.0f);
}

JNIEXPORT void JNICALL
Java_com_dfdx047_dragonrage_ui_components_StudioPreviewNative_nativeSetCamera(JNIEnv *, jclass, jfloat yawDeg, jfloat pitchDeg, jfloat zoom) {
    std::lock_guard<std::mutex> lk(gPrev.mtx);
    gPrev.yawDeg = (float)yawDeg;
    gPrev.pitchDeg = std::clamp((float)pitchDeg, -25.0f, 65.0f);
    gPrev.zoom = std::clamp((float)zoom, 0.45f, 2.8f);
}

JNIEXPORT void JNICALL
Java_com_dfdx047_dragonrage_ui_components_StudioPreviewNative_nativeSetViewportOffset(JNIEnv *, jclass, jfloat offsetX, jfloat offsetY) {
    std::lock_guard<std::mutex> lk(gPrev.mtx);
    gPrev.viewOffsetX = std::clamp((float)offsetX, -0.55f, 0.55f);
    gPrev.viewOffsetY = std::clamp((float)offsetY, -0.45f, 0.45f);
}

JNIEXPORT void JNICALL
Java_com_dfdx047_dragonrage_ui_components_StudioPreviewNative_nativeZoomDelta(JNIEnv *, jclass, jfloat delta) {
    std::lock_guard<std::mutex> lk(gPrev.mtx);
    gPrev.zoom = std::clamp(gPrev.zoom + (float)delta, 0.45f, 2.8f);
}

JNIEXPORT void JNICALL
Java_com_dfdx047_dragonrage_ui_components_StudioPreviewNative_nativeAddZoom(JNIEnv *, jclass, jfloat delta) {
    std::lock_guard<std::mutex> lk(gPrev.mtx);
    gPrev.zoom = std::clamp(gPrev.zoom + (float)delta, 0.45f, 2.8f);
}

} // extern "C"

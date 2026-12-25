/*
 * DragonRage Creation Studio — Real Native OpenGL ES 3.0 3D Preview Engine (libstudiopreview.so)
 *
 * Reads real PS2 .pak character models and stage arenas directly from the installed game disc
 * (BT3 / BT4 PZS3US1.AFS, BTBR Beta 5 BETA5.BIN + PAK3BR1/3/4.AFS, or loose .pak files),
 * decodes PS2 GS VRAM textures bit-accurately (PSMT4 / PSMT8 / PSMCT32 / CSM1 CLUTs),
 * applies real-time HSV texture recoloring (hair, outfit, secondary/accent, skin), hair/outfit part swap,
 * battle-damaged mesh loading, animated 3D Ki Aura flames, animated combat poses,
 * and interactive 360° orbit + zoom camera for BOTH Characters and Stages!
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

#define LOGI(...) __android_log_print(ANDROID_LOG_INFO,  "Studio3D", __VA_ARGS__)
#define LOGW(...) __android_log_print(ANDROID_LOG_WARN,  "Studio3D", __VA_ARGS__)
#define LOGE(...) __android_log_print(ANDROID_LOG_ERROR, "Studio3D", __VA_ARGS__)

namespace {

static inline uint32_t rd_u32(const uint8_t *p) {
    uint32_t v; memcpy(&v, p, 4); return v;
}
static inline uint16_t rd_u16(const uint8_t *p) {
    uint16_t v; memcpy(&v, p, 2); return v;
}
static inline uint64_t rd_u64(const uint8_t *p) {
    uint64_t v; memcpy(&v, p, 8); return v;
}
static inline float rd_f32(const uint8_t *p) {
    float v; memcpy(&v, p, 4); return v;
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

// Uploads one TexEntry GIF transfer packet into sVram at (bp, dbw, dpsm).
// Format in BT3/BT4/BTBR TexFile: 0x10 VIF/DMA prefix, 0x10 GIF A+D tag, 0x20 TRXPOS, 0x30 TRXREG (upw, uph),
// 0x40 TRXDIR, 0x50 GIF IMAGE tag, 0x60 raw pixel/CLUT data.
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
    if (dpsm == 0x14) { // PSMT4
        size_t idx = 0;
        for (uint32_t y = 0; y < rrh; y++) {
            for (uint32_t x = 0; x < rrw; x++, idx++) {
                if ((idx >> 1) >= imgBytes) return;
                uint32_t px = (idx & 1) ? ((src[idx >> 1] >> 4) & 0xFu) : (src[idx >> 1] & 0xFu);
                vram_rw(bp, dbw, dpsm, dsax + x, dsay + y, true, px);
            }
        }
    } else if (dpsm == 0x13) { // PSMT8
        size_t idx = 0;
        for (uint32_t y = 0; y < rrh; y++) {
            for (uint32_t x = 0; x < rrw; x++, idx++) {
                if (idx >= imgBytes) return;
                vram_rw(bp, dbw, dpsm, dsax + x, dsay + y, true, src[idx]);
            }
        }
    } else if (dpsm == 0x02 || dpsm == 0x0A) { // 16-bit
        size_t idx = 0;
        for (uint32_t y = 0; y < rrh; y++) {
            for (uint32_t x = 0; x < rrw; x++, idx++) {
                if (idx * 2 + 2 > imgBytes) return;
                vram_rw(bp, dbw, dpsm, dsax + x, dsay + y, true, rd_u16(src + idx * 2));
            }
        }
    } else { // 32-bit (PSMCT32)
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
    std::vector<uint8_t> rgba; // original decoded pixels
    bool isHairTex = false;
    bool isFaceTex = false;
};

static bool decode_tex_entry_base(const uint8_t *base, size_t baseSize,
                                  const uint8_t *tf, size_t tfSize, int idx, DecodedTex &out) {
    if (tfSize < 0x20) return false;
    uint32_t count = rd_u32(tf);
    uint32_t entOfs = rd_u32(tf + 4) * 4;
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
            if (psm == 0x14) { // PSMT4
                uint32_t pal = vram_rw(kCbp, 1, cpsm, c & 7u, c >> 3, false, 0);
                rgba = expand_rgba(pal, cpsm);
            } else if (psm == 0x13) { // PSMT8 (CSM1 swap)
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
// HSV Recolor Helper (matches plat_warrior_paint.inc philosophy)
// ---------------------------------------------------------------------------
static void rgb_to_hsv(float r, float g, float b, float &h, float &s, float &v) {
    float mx = std::max(r, std::max(g, b));
    float mn = std::min(r, std::min(g, b));
    float d = mx - mn;
    v = mx;
    s = (mx > 1e-5f) ? (d / mx) : 0.0f;
    if (d <= 1e-5f) {
        h = 0.0f;
    } else if (mx == r) {
        h = (g - b) / d / 6.0f;
    } else if (mx == g) {
        h = ((b - r) / d + 2.0f) / 6.0f;
    } else {
        h = ((r - g) / d + 4.0f) / 6.0f;
    }
    if (h < 0.0f) h += 1.0f;
}

static void hsv_to_rgb(float h, float s, float v, uint8_t &or_, uint8_t &og, uint8_t &ob) {
    h = h - floorf(h);
    s = std::clamp(s, 0.0f, 1.0f);
    v = std::clamp(v, 0.0f, 1.0f);
    float hf = h * 6.0f;
    int i = (int)hf;
    float f = hf - (float)i;
    float p = v * (1.0f - s);
    float q = v * (1.0f - s * f);
    float t = v * (1.0f - s * (1.0f - f));
    float r, g, b;
    switch (i % 6) {
    case 0: r = v; g = t; b = p; break;
    case 1: r = q; g = v; b = p; break;
    case 2: r = p; g = v; b = t; break;
    case 3: r = p; g = q; b = v; break;
    case 4: r = t; g = p; b = v; break;
    default: r = v; g = p; b = q; break;
    }
    or_ = (uint8_t)std::clamp((int)(r * 255.0f + 0.5f), 0, 255);
    og  = (uint8_t)std::clamp((int)(g * 255.0f + 0.5f), 0, 255);
    ob  = (uint8_t)std::clamp((int)(b * 255.0f + 0.5f), 0, 255);
}

static bool is_skin_tone(float h, float s, float v) {
    float deg = h * 360.0f;
    return (deg >= 12.0f && deg <= 42.0f && s >= 0.14f && s <= 0.62f && v >= 0.35f);
}

static void recolor_rgba(const std::vector<uint8_t> &src, std::vector<uint8_t> &dst,
                         uint32_t hairRgb, uint32_t outfitRgb, uint32_t accentRgb,
                         bool isHairTex, bool isFaceTex) {
    dst = src;
    if (hairRgb == 0 && outfitRgb == 0 && accentRgb == 0) return;

    float th = 0, ts = 0, tv = 0;
    float ah = 0, as = 0, av = 0;
    if (isHairTex && hairRgb != 0) {
        rgb_to_hsv(((hairRgb >> 16) & 0xFF) / 255.0f, ((hairRgb >> 8) & 0xFF) / 255.0f, (hairRgb & 0xFF) / 255.0f, th, ts, tv);
    } else if (!isHairTex && !isFaceTex && outfitRgb != 0) {
        rgb_to_hsv(((outfitRgb >> 16) & 0xFF) / 255.0f, ((outfitRgb >> 8) & 0xFF) / 255.0f, (outfitRgb & 0xFF) / 255.0f, th, ts, tv);
    }
    if (!isHairTex && !isFaceTex && accentRgb != 0) {
        rgb_to_hsv(((accentRgb >> 16) & 0xFF) / 255.0f, ((accentRgb >> 8) & 0xFF) / 255.0f, (accentRgb & 0xFF) / 255.0f, ah, as, av);
    }

    size_t npx = src.size() / 4;
    for (size_t i = 0; i < npx; i++) {
        uint8_t r = src[i * 4 + 0], g = src[i * 4 + 1], b = src[i * 4 + 2], a = src[i * 4 + 3];
        if (a < 8) continue;
        float h, s, v;
        rgb_to_hsv(r / 255.0f, g / 255.0f, b / 255.0f, h, s, v);
        if (v < 0.08f) continue; // preserve black ink outlines!

        if (isHairTex && hairRgb != 0) {
            // Paint hair (even dark/black hair gets tinted smoothly to target hair color!)
            float nv = std::clamp(0.18f + v * (0.25f + tv * 0.85f), 0.08f, 1.0f);
            float ns = std::clamp(ts * 0.85f + s * 0.15f, 0.0f, 1.0f);
            hsv_to_rgb(th, ns, nv, dst[i * 4 + 0], dst[i * 4 + 1], dst[i * 4 + 2]);
        } else if (!isHairTex && !isFaceTex) {
            if (is_skin_tone(h, s, v)) continue; // keep exposed skin natural!
            if (s >= 0.22f && outfitRgb != 0) {
                // Primary colored fabric/gi/armor
                float nv = std::clamp(v * (0.45f + tv * 0.72f), 0.10f, 1.0f);
                float ns = std::clamp(ts * 0.80f + s * 0.25f, 0.0f, 1.0f);
                hsv_to_rgb(th, ns, nv, dst[i * 4 + 0], dst[i * 4 + 1], dst[i * 4 + 2]);
            } else if (accentRgb != 0 && v >= 0.14f) {
                // Neutral/undershirt/boots/armor accents
                float nv = std::clamp(v * (0.45f + av * 0.70f), 0.10f, 1.0f);
                float ns = std::clamp(as * 0.75f, 0.0f, 1.0f);
                hsv_to_rgb(ah, ns, nv, dst[i * 4 + 0], dst[i * 4 + 1], dst[i * 4 + 2]);
            } else if (outfitRgb != 0 && v >= 0.20f) {
                // Fallback neutral fabric when only primary outfit color chosen
                float nv = std::clamp(v * (0.50f + tv * 0.65f), 0.10f, 1.0f);
                hsv_to_rgb(th, ts * 0.45f, nv, dst[i * 4 + 0], dst[i * 4 + 1], dst[i * 4 + 2]);
            }
        }
    }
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

// Standard CRI AFS file extraction (BT3 / BT4 PZS3US1.AFS)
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

// BTBR Beta 5 BETA5.BIN ptinfo cached TOC
struct BtbrPtCache {
    std::string dir;
    std::vector<uint32_t> toc[5]; // pairs (offset, size)
};
static BtbrPtCache sBtbrCache;

static bool read_btbr_entry(const std::string &gameDataDir, int ptid, int flid, std::vector<uint8_t> &out) {
    if (ptid < 0 || ptid > 4 || flid < 0) return false;
    std::string afsPath = gameDataDir + "/disc/DATA/PAK3BR" + std::to_string(ptid) + ".AFS";
    if (sBtbrCache.dir != gameDataDir) {
        sBtbrCache.dir = gameDataDir;
        for (int i = 0; i < 5; i++) sBtbrCache.toc[i].clear();
    }
    if (sBtbrCache.toc[ptid].empty()) {
        std::string beta5Path = gameDataDir + "/disc/BOOT/BETA5.BIN";
        FILE *af = fopen(afsPath.c_str(), "rb");
        if (!af) return false;
        uint8_t first4[4];
        bool ok4 = (fread(first4, 1, 4, af) == 4);
        fclose(af);
        if (!ok4) return false;

        FILE *bf = fopen(beta5Path.c_str(), "rb");
        if (!bf) return false;
        uint8_t header[0x100];
        if (fread(header, 1, sizeof(header), bf) != sizeof(header)) { fclose(bf); return false; }
        uint8_t entry[16];
        memcpy(entry, header + 0xB0 + ptid * 16, 16);
        uint32_t seed2 = btbr_lcg_xor_u16(entry, 16, rd_u32(first4));
        uint32_t off = rd_u32(entry + 0), sz = rd_u32(entry + 4), end = rd_u32(entry + 8);
        if (off + sz != end || sz < 0x11A || sz > (4u << 20)) { fclose(bf); return false; }
        std::vector<uint8_t> pt(sz);
        if (fseeko(bf, (off_t)off, SEEK_SET) != 0 || fread(pt.data(), 1, sz, bf) != sz) { fclose(bf); return false; }
        fclose(bf);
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
    }
    const auto &t = sBtbrCache.toc[ptid];
    if ((size_t)flid * 2 + 1 >= t.size()) return false;
    uint32_t off = t[(size_t)flid * 2 + 0];
    uint32_t sz = t[(size_t)flid * 2 + 1];
    if (sz <= 2048 || sz > 32 * 1024 * 1024) return false;
    return read_file_slice(afsPath, off, sz, out);
}

static bool load_char_pak(const std::string &gameDataDir, const std::string &gameId,
                          int charaId, bool damaged, std::vector<uint8_t> &out) {
    if (charaId < 0) charaId = 1;
    if (gameId == "btbr") {
        int ptid = (charaId < 165) ? 3 : 4;
        int base = (charaId < 165) ? (charaId * 40 + (charaId >= 81 ? 10 : 0)) : ((charaId - 165) * 45);
        int stride = (charaId == 79) ? 10 : 8;
        int slot = base + (damaged ? stride : 0);
        if (read_btbr_entry(gameDataDir, ptid, slot, out)) return true;
        if (damaged && read_btbr_entry(gameDataDir, ptid, base, out)) return true;
        return false;
    }
    // BT3 / BT4
    int fileId = 0x590 + charaId * 10 + (damaged ? 4 : 0);
    int idx0 = fileId - 1;
    char loose[512];
    snprintf(loose, sizeof(loose), "%s/pzs3us1/%05d.bin", gameDataDir.c_str(), idx0);
    if (read_whole_file(loose, out)) return true;
    std::string afs = gameDataDir + "/disc/DATA/PZS3US1.AFS";
    if (read_afs_entry(afs, idx0, out)) return true;
    if (damaged) {
        int normIdx = (0x590 + charaId * 10) - 1;
        if (read_afs_entry(afs, normIdx, out)) return true;
    }
    return false;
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
    int idx0 = (0x171 + stageId) - 1;
    char loose[512];
    snprintf(loose, sizeof(loose), "%s/pzs3us1/%05d.bin", gameDataDir.c_str(), idx0);
    if (read_whole_file(loose, out)) return true;
    std::string afs = gameDataDir + "/disc/DATA/PZS3US1.AFS";
    if (read_afs_entry(afs, idx0, out)) return true;
    return read_afs_entry(afs, 0x0171 - 1, out);
}

// ---------------------------------------------------------------------------
// 3D Geometry Structures & Parsers
// ---------------------------------------------------------------------------
struct MeshVertex {
    float x, y, z;
    float nx, ny, nz;
    float u, v;
    float r, g, b, a;
    float partTag; // 0=body, 1=hair, 2=arms, 3=head
};

struct DrawGroup {
    int texIdx = -1;
    std::vector<MeshVertex> verts;
    GLuint vbo = 0;
    GLuint texId = 0;
    int vertCount = 0;
    bool transparent = false;
    bool isSky = false;
};

static bool get_pak_part(const std::vector<uint8_t> &pak, size_t idx, const uint8_t *&ptr, size_t &sz) {
    if (pak.size() < 16) return false;
    uint32_t count = rd_u32(pak.data());
    if (count == 0 || count > 256 || idx >= count) return false;
    if ((size_t)(count + 2) * 4 > pak.size()) return false;
    uint32_t o0 = rd_u32(pak.data() + 4 + idx * 4) & ~3u;
    uint32_t o1 = rd_u32(pak.data() + 4 + (idx + 1) * 4) & ~3u;
    if (o0 >= o1 || o1 > pak.size()) return false;
    ptr = pak.data() + o0;
    sz = o1 - o0;
    return true;
}

struct ParsedScene {
    bool isStage = false;
    std::vector<DecodedTex> textures;
    std::vector<DrawGroup> groups;
    float centerX = 0, centerY = 0.85f, centerZ = 0;
    float radius = 1.1f;
    float minY = 0.0f, maxY = 1.7f;
};

static void append_char_pak_meshes(const std::vector<uint8_t> &pak, bool onlyHair, bool skipHair,
                                   float offsetX, float offsetY, float offsetZ,
                                   float *outSkullPivot, ParsedScene &scene) {
    const uint8_t *mdl = nullptr, *texBuf = nullptr;
    size_t mdlSz = 0, texSz = 0;
    if (!get_pak_part(pak, 2, mdl, mdlSz) || mdlSz < 0x90) return;
    if (!get_pak_part(pak, 11, texBuf, texSz) || texSz < 0x20) return;

    int texBase = (int)scene.textures.size();
    uint32_t texCount = rd_u32(texBuf);
    uint8_t faceTexIdx = mdl[0x4C];
    std::unordered_map<uint32_t, int> keyToTex;
    for (uint32_t i = 0; i < texCount && i < 128; i++) {
        DecodedTex dt;
        if (decode_tex_entry(texBuf, texSz, (int)i, dt)) {
            dt.isFaceTex = (i == faceTexIdx);
            int globalIdx = (int)scene.textures.size();
            uint32_t key = (dt.tbp & 0x3FFFu) | ((dt.cbp & 0x3FFFu) << 16);
            keyToTex[key] = globalIdx;
            scene.textures.push_back(std::move(dt));
        }
    }

    uint32_t recCount = rd_u32(mdl + 8);
    uint32_t recOff = rd_u32(mdl + 0x6C);
    if (recOff >= mdlSz || recCount == 0 || recCount > 512) return;

    // First pass: walk records to identify skull pivot (node 47) and hair textures (chains >= 0x47)
    struct RecInfo { uint32_t off, size; int node, parent; float piv[3]; };
    std::vector<RecInfo> recs;
    std::vector<int> stack;
    uint32_t cur = recOff;
    for (uint32_t r = 0; r < 512 && cur + 0x40 <= mdlSz; r++) {
        uint32_t rsize = rd_u32(mdl + cur + 0);
        uint16_t pop = rd_u16(mdl + cur + 4);
        uint16_t last = rd_u16(mdl + cur + 6);
        uint16_t node = rd_u16(mdl + cur + 0x0A);
        if (rsize < 0x40 || cur + rsize > mdlSz) break;
        RecInfo ri{};
        ri.off = cur;
        ri.size = rsize;
        ri.node = (int)node;
        ri.parent = stack.empty() ? -1 : stack.back();
        ri.piv[0] = rd_f32(mdl + cur + 0x10);
        ri.piv[1] = rd_f32(mdl + cur + 0x14);
        ri.piv[2] = rd_f32(mdl + cur + 0x18);
        if (node == 47 && outSkullPivot) {
            outSkullPivot[0] = ri.piv[0];
            outSkullPivot[1] = ri.piv[1];
            outSkullPivot[2] = ri.piv[2];
        }
        int myIdx = (int)recs.size();
        recs.push_back(ri);
        stack.push_back(myIdx);
        for (uint16_t p = 0; p < pop && !stack.empty(); p++) stack.pop_back();
        cur += rsize;
        if (last) break;
    }

    // Detect hair textures from chain nodes attached under head (node >= 0x47 whose ancestor is 46/47/48)
    auto is_hair_chain = [&](int idx) -> bool {
        if (recs[idx].node < 0x47) return false;
        int p = recs[idx].parent;
        while (p >= 0 && recs[p].node >= 0x47) p = recs[p].parent;
        return p >= 0 && (recs[p].node == 46 || recs[p].node == 47 || recs[p].node == 48);
    };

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

    // Mark hair textures first
    for (size_t r = 0; r < recs.size(); r++) {
        if (!is_hair_chain((int)r)) continue;
        uint32_t t = recs[r].off + 0x60, end = recs[r].off + recs[r].size;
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
                auto it = keyToTex.find(key);
                if (it != keyToTex.end() && it->second >= texBase && !scene.textures[it->second].isFaceTex) {
                    scene.textures[it->second].isHairTex = true;
                }
                p += 22 + 12 * (uint32_t)nv + 1;
            }
            t += 16 + qwc * 16;
            if (id == 6) break;
        }
    }

    // Parse all triangle strips
    for (size_t r = 0; r < recs.size(); r++) {
        if (recs[r].size <= 0x60) continue;
        bool chainHair = is_hair_chain((int)r);
        int node = recs[r].node;
        float partTag = chainHair ? 1.0f : (node == 47 || node == 48 || node == 46) ? 3.0f
            : (node == 19 || node == 20 || node == 21 || node == 33 || node == 34 || node == 35) ? 2.0f : 0.0f;

        uint32_t t = recs[r].off + 0x60, end = recs[r].off + recs[r].size;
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
                    // Fallback match by TBP only
                    uint32_t tbp = key & 0x3FFFu;
                    for (int k = texBase; k < (int)scene.textures.size(); k++) {
                        if (scene.textures[k].tbp == tbp) { texIdx = k; break; }
                    }
                }
                bool stripIsHair = chainHair || ((node == 47 || node == 48 || node == 46) && texIdx >= 0 && scene.textures[texIdx].isHairTex);
                if (onlyHair && !stripIsHair) { p += 22 + 12 * (uint32_t)nv + 1; continue; }
                if (skipHair && stripIsHair)  { p += 22 + 12 * (uint32_t)nv + 1; continue; }

                int gIdx = get_group(texIdx);
                auto &dst = scene.groups[gIdx].verts;
                const uint8_t *vp = wp + (p + 22) * 4;
                auto readV = [&](int vi) -> MeshVertex {
                    const uint8_t *v = vp + (size_t)vi * 48;
                    MeshVertex mv;
                    // PS2 character space has Y downward (feet ~0, head ~-32)
                    mv.x = rd_f32(v + 0) + offsetX;
                    mv.y = -(rd_f32(v + 4) + offsetY);
                    mv.z = -(rd_f32(v + 8) + offsetZ);
                    mv.nx = rd_f32(v + 16);
                    mv.ny = -rd_f32(v + 20);
                    mv.nz = -rd_f32(v + 24);
                    mv.u = rd_f32(v + 32);
                    mv.v = rd_f32(v + 36);
                    mv.r = mv.g = mv.b = mv.a = 1.0f;
                    mv.partTag = stripIsHair ? 1.0f : partTag;
                    return mv;
                };
                for (int i = 0; i + 2 < nv; i++) {
                    MeshVertex v0 = readV(i);
                    MeshVertex v1 = readV((i & 1) ? (i + 2) : (i + 1));
                    MeshVertex v2 = readV((i & 1) ? (i + 1) : (i + 2));
                    dst.push_back(v0);
                    dst.push_back(v1);
                    dst.push_back(v2);
                }
                p += 22 + 12 * (uint32_t)nv + 1;
            }
            t += 16 + qwc * 16;
            if (id == 6) break;
        }
    }
}

static bool parse_character_scene(const std::string &gameDataDir, const std::string &gameId,
                                  int bodyId, int hairId, bool damaged,
                                  const std::string &customBodyPak, ParsedScene &scene) {
    std::vector<uint8_t> bodyPak;
    if (!customBodyPak.empty() && read_whole_file(customBodyPak, bodyPak)) {
        LOGI("Loaded custom imported character PAK: %s (%zu bytes)", customBodyPak.c_str(), bodyPak.size());
    } else if (!load_char_pak(gameDataDir, gameId, bodyId, damaged, bodyPak)) {
        LOGW("Failed to load char pak bodyId=%d game=%s dir=%s", bodyId, gameId.c_str(), gameDataDir.c_str());
        return false;
    }
    bool swapHair = (hairId >= 0 && hairId != bodyId);
    std::vector<uint8_t> hairPak;
    if (swapHair && !load_char_pak(gameDataDir, gameId, hairId, false, hairPak)) {
        swapHair = false;
    }
    float baseSkull[3] = {0, 1.45f, 0};
    append_char_pak_meshes(bodyPak, false, swapHair, 0, 0, 0, baseSkull, scene);
    if (swapHair) {
        float donorSkull[3] = {0, 1.45f, 0};
        // Peek donor skull pivot first
        const uint8_t *mdl = nullptr; size_t mdlSz = 0;
        if (get_pak_part(hairPak, 2, mdl, mdlSz) && mdlSz >= 0x90) {
            uint32_t rc = rd_u32(mdl + 8), ro = rd_u32(mdl + 0x6C);
            for (uint32_t r = 0; r < rc && ro + 0x40 <= mdlSz; r++) {
                uint32_t rs = rd_u32(mdl + ro);
                if (rs < 0x40 || ro + rs > mdlSz) break;
                if (rd_u16(mdl + ro + 0x0A) == 47) {
                    donorSkull[0] = rd_f32(mdl + ro + 0x10);
                    donorSkull[1] = rd_f32(mdl + ro + 0x14);
                    donorSkull[2] = rd_f32(mdl + ro + 0x18);
                    break;
                }
                ro += rs;
            }
        }
        append_char_pak_meshes(hairPak, true, false,
                               baseSkull[0] - donorSkull[0],
                               baseSkull[1] - donorSkull[1],
                               baseSkull[2] - donorSkull[2],
                               nullptr, scene);
    }

    // Compute bounds & normalize character height to ~1.80 units with feet at Y=0
    float minX = 1e9f, maxX = -1e9f, minY = 1e9f, maxY = -1e9f, minZ = 1e9f, maxZ = -1e9f;
    size_t totalV = 0;
    for (auto &g : scene.groups) {
        for (auto &v : g.verts) {
            minX = std::min(minX, v.x); maxX = std::max(maxX, v.x);
            minY = std::min(minY, v.y); maxY = std::max(maxY, v.y);
            minZ = std::min(minZ, v.z); maxZ = std::max(maxZ, v.z);
            totalV++;
        }
    }
    if (totalV == 0) return false;
    float rawCx = 0.5f * (minX + maxX);
    float rawCz = 0.5f * (minZ + maxZ);
    float rawMinY = minY;
    float rawH = std::max(0.01f, maxY - minY);
    float normScale = 1.80f / rawH;
    minX = 1e9f; maxX = -1e9f; minY = 1e9f; maxY = -1e9f; minZ = 1e9f; maxZ = -1e9f;
    for (auto &g : scene.groups) {
        for (auto &v : g.verts) {
            v.x = (v.x - rawCx) * normScale;
            v.y = (v.y - rawMinY) * normScale;
            v.z = (v.z - rawCz) * normScale;
            minX = std::min(minX, v.x); maxX = std::max(maxX, v.x);
            minY = std::min(minY, v.y); maxY = std::max(maxY, v.y);
            minZ = std::min(minZ, v.z); maxZ = std::max(maxZ, v.z);
        }
    }
    scene.centerX = 0.5f * (minX + maxX);
    scene.centerY = 0.5f * (minY + maxY);
    scene.centerZ = 0.5f * (minZ + maxZ);
    scene.minY = minY;
    scene.maxY = maxY;
    float dx = maxX - minX, dy = maxY - minY, dz = maxZ - minZ;
    scene.radius = std::max(0.55f, 0.5f * sqrtf(dx * dx + dy * dy + dz * dz));
    scene.isStage = false;
    LOGI("Loaded 3D fighter body=%d hair=%d dmg=%d: %zu tris, %zu tex, center=(%.2f,%.2f,%.2f) r=%.2f",
         bodyId, hairId, (int)damaged, totalV / 3, scene.textures.size(),
         scene.centerX, scene.centerY, scene.centerZ, scene.radius);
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
    size_t totalV = 0;

    // Parse stage groups 1..5 (skip group 0 sky dome when we draw custom sky, or include scaled)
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
                            // PS2 stage Y and Z are negated by BtlStage_Relocate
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
                        // Skip hidden far-away props (Y > 1e5)
                        bool skip = false;
                        for (int vi = 0; vi < nv; vi++) {
                            float vy = fabsf(rd_f32(p0 + cur + (size_t)vi * 48 + 4));
                            if (!std::isfinite(vy) || vy > 50000.0f) { skip = true; break; }
                        }
                        if (!skip) {
                            for (int i = 0; i + 2 < nv; i++) {
                                MeshVertex v0 = readV(i);
                                MeshVertex v1 = readV((i & 1) ? (i + 2) : (i + 1));
                                MeshVertex v2 = readV((i & 1) ? (i + 1) : (i + 2));
                                // Compute face normal for crisp lighting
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
                                if (gi == 2 && fabsf(v0.x) < 2500.0f && fabsf(v0.z) < 2500.0f) {
                                    minX = std::min(minX, v0.x); maxX = std::max(maxX, v0.x);
                                    minY = std::min(minY, v0.y); maxY = std::max(maxY, v0.y);
                                    minZ = std::min(minZ, v0.z); maxZ = std::max(maxZ, v0.z);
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
    if (minX > maxX) { minX = -80; maxX = 80; minY = 0; maxY = 40; minZ = -80; maxZ = 80; }
    scene.centerX = 0.5f * (minX + maxX);
    scene.centerY = minY + (maxY - minY) * 0.25f;
    scene.centerZ = 0.5f * (minZ + maxZ);
    scene.minY = minY;
    scene.maxY = maxY;
    float span = std::max(maxX - minX, maxZ - minZ);
    scene.radius = std::clamp(span * 0.28f, 25.0f, 320.0f);
    scene.isStage = true;
    LOGI("Loaded 3D stage id=%d: %zu tris, %zu tex, center=(%.1f,%.1f,%.1f) r=%.1f",
         stageId, totalV / 3, scene.textures.size(),
         scene.centerX, scene.centerY, scene.centerZ, scene.radius);
    return true;
}

// ---------------------------------------------------------------------------
// OpenGL ES 3.0 Renderer State
// ---------------------------------------------------------------------------
struct PreviewState {
    std::mutex mtx;
    int width = 1, height = 1;
    bool glReady = false;
    GLuint progMain = 0, progSky = 0, progFx = 0;
    GLuint whiteTex = 0;
    GLuint pedVbo = 0; int pedVerts = 0;
    GLuint ringVbo = 0; int ringVerts = 0;
    GLuint auraVbo = 0; int auraVerts = 0;

    // Scene request
    bool needReloadModel = false;
    bool needRecolor = false;
    bool isStageMode = false;
    std::string gameDataDir, gameId, customStagePak, customBodyPak;
    int bodyId = 1, hairId = -1, stageId = 0;
    bool damaged = false;
    uint32_t hairRgb = 0, outfitRgb = 0, accentRgb = 0;
    uint32_t auraRgb = 0xFACC15;
    float auraIntensity = 1.0f;
    float bodyScale = 1.0f;
    int poseIdx = 0;

    // Stage visual overrides
    int skyMode = 0; // 0=Dia, 1=Entardecer, 2=Noite, 3=Espaço, 4=Tormenta
    uint32_t ambientRgb = 0xFFFFFF;
    int weatherMode = 0; // 0=Limpo, 1=Chuva, 2=Neve, 3=Areia, 4=Raios
    float arenaScale = 1.0f;

    // Camera
    float yawDeg = 18.0f;
    float pitchDeg = 10.0f;
    float zoom = 1.0f;
    float viewOffsetX = 0.0f; // NDC horizontal shift (-0.30 centers model left of right floating drawer)
    float viewOffsetY = 0.0f; // NDC vertical shift (+0.18 centers model above bottom compact drawer)
    float timeSec = 0.0f;

    ParsedScene scene;
    std::vector<GLuint> texIds;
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
uniform float uTime;
uniform int uPose;
uniform int uIsStage;
out vec3 vNorm;
out vec2 vUv;
out vec4 vCol;
out vec3 vWorld;
void main() {
    vec3 p = aPos;
    if (uIsStage == 0) {
        // Subtle alive anime breathing & pose offsets
        float breath = sin(uTime * 3.2) * 0.012;
        if (aPos.y > 0.85) p.y += breath;
        if (uPose == 1) { // Charge Ki: crouch & lean slightly back
            p.y -= 0.04;
            if (aPart == 2.0) { p.x *= 1.08; p.z += 0.05; }
            p.x += sin(uTime * 28.0) * 0.004;
        } else if (uPose == 2) { // Attack stance: torso twist forward
            float ca = cos(0.32), sa = sin(0.32);
            if (aPos.y > 0.75) {
                float nx = p.x * ca - p.z * sa;
                float nz = p.x * sa + p.z * ca;
                p.x = nx; p.z = nz + 0.06;
            }
        } else if (uPose == 3) { // Special / Kamehameha stance
            if (aPart == 2.0) { p.z += 0.14; p.y += 0.04; }
            p.y -= 0.05;
        } else if (uPose == 4) { // Victory: chest proud + float bob
            p.y += 0.05 + sin(uTime * 2.4) * 0.025;
        }
    }
    vec4 wp = uModel * vec4(p, 1.0);
    vWorld = wp.xyz;
    vNorm = mat3(uModel) * aNorm;
    vUv = aUv;
    vCol = aCol;
    gl_Position = uMvp * vec4(p, 1.0);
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
    vec3 N = normalize(length(vNorm) > 0.001 ? vNorm : vec3(0.0, 1.0, 0.0));
    vec3 L = normalize(uLightDir);
    vec3 V = normalize(uCamPos - vWorld);
    float ndl = dot(N, L);
    vec3 lit;
    if (uIsStage == 0) {
        // Budokai Tenkaichi cel shading + Ki aura rim light
        float cel = smoothstep(-0.08, 0.18, ndl);
        float shade = mix(0.62, 1.08, cel);
        float rim = pow(1.0 - max(dot(N, V), 0.0), 2.4);
        lit = base * shade + uAuraCol * (rim * (0.28 + 0.45 * uAuraStr));
    } else {
        float diff = 0.65 + 0.42 * max(ndl, 0.0);
        lit = base * diff * uAmbientTint;
        if (uFogDensity > 0.0001) {
            float dist = length(uCamPos - vWorld);
            float f = 1.0 - exp(-dist * uFogDensity);
            lit = mix(lit, uFogCol, clamp(f, 0.0, 0.45));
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
    // Seamless studio cyclorama gradient (infinite curved wall -> soft studio floor)
    vec3 c = (vUv.y > 0.42)
        ? mix(uMidCol, uTopCol, smoothstep(0.42, 1.0, vUv.y))
        : mix(uBotCol, uMidCol, smoothstep(0.0, 0.42, vUv.y));
    // Soft radial spotlight centered behind the 3D subject
    vec2 diff = (vUv - uCenterUv) * vec2(1.35, 1.0);
    float d = length(diff);
    float spot = exp(-d * d * 3.2) * (0.24 + 0.04 * sin(uTime * 2.4));
    c += uGlowCol * spot;
    // Gentle studio floor contact vignette near bottom
    float floorFade = smoothstep(0.32, 0.0, vUv.y);
    c *= (1.0 - 0.18 * floorFade);
    fragColor = vec4(clamp(c, 0.0, 1.0), 1.0);
}
)";

static const char *kFxVS = R"(#version 300 es
precision highp float;
precision highp int;
layout(location = 0) in vec3 aPos;
layout(location = 1) in vec4 aCol;
uniform mat4 uMvp;
uniform float uTime;
uniform int uMode; // 0=pedestal, 1=aura, 2=bounds ring
out vec4 vCol;
out vec3 vLocal;
void main() {
    vec3 p = aPos;
    if (uMode == 1) {
        float wave = sin(aPos.y * 8.0 - uTime * 9.0 + atan(aPos.z, aPos.x) * 4.0);
        p.x *= 1.0 + 0.09 * wave;
        p.z *= 1.0 + 0.09 * wave;
        p.y += fract(uTime * 0.65) * 0.04;
    }
    vCol = aCol;
    vLocal = aPos;
    gl_Position = uMvp * vec4(p, 1.0);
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
uniform int uMode;
out vec4 fragColor;
void main() {
    if (uMode == 1) {
        float pulse = 0.65 + 0.35 * sin(vLocal.y * 10.0 - uTime * 11.0);
        float fade = smoothstep(0.0, 0.25, vLocal.y) * (1.0 - smoothstep(0.75, 1.0, vLocal.y));
        fragColor = vec4(uTint * (0.9 + 0.4 * pulse), uAlpha * fade * pulse);
    } else if (uMode == 2) {
        float scan = 0.55 + 0.45 * sin(vLocal.y * 6.0 - uTime * 5.0);
        fragColor = vec4(uTint, uAlpha * scan * (1.0 - vLocal.y));
    } else {
        fragColor = vec4(vCol.rgb * uTint, vCol.a * uAlpha);
    }
}
)";

// Matrix helpers (column-major)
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
    float sx = -fz, sy = 0.0f, sz = fx; // cross(f, (0,1,0)) = (-fz, 0, fx)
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

static void free_scene_gl(PreviewState &st) {
    for (auto &g : st.scene.groups) {
        if (g.vbo) { glDeleteBuffers(1, &g.vbo); g.vbo = 0; }
    }
    if (!st.texIds.empty()) {
        glDeleteTextures((GLsizei)st.texIds.size(), st.texIds.data());
        st.texIds.clear();
    }
}

static void upload_recolored_textures(PreviewState &st) {
    if (st.texIds.size() != st.scene.textures.size()) {
        if (!st.texIds.empty()) glDeleteTextures((GLsizei)st.texIds.size(), st.texIds.data());
        st.texIds.assign(st.scene.textures.size(), 0);
        if (!st.texIds.empty()) glGenTextures((GLsizei)st.texIds.size(), st.texIds.data());
    }
    std::vector<uint8_t> tmp;
    for (size_t i = 0; i < st.scene.textures.size(); i++) {
        const auto &dt = st.scene.textures[i];
        if (dt.w <= 0 || dt.h <= 0 || dt.rgba.empty()) continue;
        const uint8_t *px = dt.rgba.data();
        if (!st.scene.isStage) {
            recolor_rgba(dt.rgba, tmp, st.hairRgb, st.outfitRgb, st.accentRgb, dt.isHairTex, dt.isFaceTex);
            px = tmp.data();
        }
        glBindTexture(GL_TEXTURE_2D, st.texIds[i]);
        glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, GL_LINEAR);
        glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MAG_FILTER, GL_LINEAR);
        glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_S, GL_REPEAT);
        glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_T, GL_REPEAT);
        glTexImage2D(GL_TEXTURE_2D, 0, GL_RGBA, dt.w, dt.h, 0, GL_RGBA, GL_UNSIGNED_BYTE, px);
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
        glBufferData(GL_ARRAY_BUFFER, (GLsizeiptr)(g.verts.size() * sizeof(MeshVertex)), g.verts.data(), GL_STATIC_DRAW);
        g.vertCount = (int)g.verts.size();
    }
    upload_recolored_textures(st);
}

static void build_static_fx_buffers(PreviewState &st) {
    // Pedestal disc (Z Warriors style circular platform)
    std::vector<float> ped;
    const int segs = 40;
    const float rad = 0.72f;
    for (int i = 0; i < segs; i++) {
        float a0 = (float)i / segs * 6.2831853f;
        float a1 = (float)(i + 1) / segs * 6.2831853f;
        // top disc triangle
        float v[3][7] = {
            {0, 0, 0, 0.28f, 0.34f, 0.48f, 0.85f},
            {cosf(a0) * rad, 0, sinf(a0) * rad, 0.14f, 0.19f, 0.30f, 0.90f},
            {cosf(a1) * rad, 0, sinf(a1) * rad, 0.14f, 0.19f, 0.30f, 0.90f},
        };
        for (int k = 0; k < 3; k++) ped.insert(ped.end(), v[k], v[k] + 7);
    }
    glGenBuffers(1, &st.pedVbo);
    glBindBuffer(GL_ARRAY_BUFFER, st.pedVbo);
    glBufferData(GL_ARRAY_BUFFER, (GLsizeiptr)(ped.size() * sizeof(float)), ped.data(), GL_STATIC_DRAW);
    st.pedVerts = (int)(ped.size() / 7);

    // Aura shell cylinder (open flame cone around fighter)
    std::vector<float> aura;
    const int aSegs = 28;
    for (int i = 0; i < aSegs; i++) {
        float a0 = (float)i / aSegs * 6.2831853f;
        float a1 = (float)(i + 1) / aSegs * 6.2831853f;
        float rBot = 0.56f, rTop = 0.34f;
        float p00[7] = {cosf(a0) * rBot, 0.0f, sinf(a0) * rBot, 1, 1, 1, 1};
        float p10[7] = {cosf(a1) * rBot, 0.0f, sinf(a1) * rBot, 1, 1, 1, 1};
        float p01[7] = {cosf(a0) * rTop, 1.0f, sinf(a0) * rTop, 1, 1, 1, 1};
        float p11[7] = {cosf(a1) * rTop, 1.0f, sinf(a1) * rTop, 1, 1, 1, 1};
        aura.insert(aura.end(), p00, p00 + 7); aura.insert(aura.end(), p10, p10 + 7); aura.insert(aura.end(), p11, p11 + 7);
        aura.insert(aura.end(), p00, p00 + 7); aura.insert(aura.end(), p11, p11 + 7); aura.insert(aura.end(), p01, p01 + 7);
    }
    glGenBuffers(1, &st.auraVbo);
    glBindBuffer(GL_ARRAY_BUFFER, st.auraVbo);
    glBufferData(GL_ARRAY_BUFFER, (GLsizeiptr)(aura.size() * sizeof(float)), aura.data(), GL_STATIC_DRAW);
    st.auraVerts = (int)(aura.size() / 7);

    // Arena bounds ring (radius 1.0, height 0..1)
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
}

static void init_gl(PreviewState &st) {
    init_gs_tables();
    st.progMain = link_program(kMainVS, kMainFS);
    st.progSky  = link_program(kSkyVS, kSkyFS);
    st.progFx   = link_program(kFxVS, kFxFS);

    uint8_t white[4] = {255, 255, 255, 255};
    glGenTextures(1, &st.whiteTex);
    glBindTexture(GL_TEXTURE_2D, st.whiteTex);
    glTexImage2D(GL_TEXTURE_2D, 0, GL_RGBA, 1, 1, 0, GL_RGBA, GL_UNSIGNED_BYTE, white);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, GL_NEAREST);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MAG_FILTER, GL_NEAREST);

    build_static_fx_buffers(st);
    st.glReady = true;
}

static void draw_sky(PreviewState &st) {
    glDisable(GL_DEPTH_TEST);
    glDepthMask(GL_FALSE);
    glUseProgram(st.progSky);
    float top[3], mid[3], bot[3], glow[3];
    if (!st.isStageMode) {
        top[0] = 0.05f; top[1] = 0.08f; top[2] = 0.16f;
        mid[0] = 0.10f; mid[1] = 0.15f; mid[2] = 0.27f;
        bot[0] = 0.04f; bot[1] = 0.06f; bot[2] = 0.11f;
        glow[0] = ((st.auraRgb >> 16) & 0xFF) / 255.0f;
        glow[1] = ((st.auraRgb >> 8) & 0xFF) / 255.0f;
        glow[2] = (st.auraRgb & 0xFF) / 255.0f;
    } else {
        switch (st.skyMode) {
        case 1: // Entardecer
            top[0] = 0.22f; top[1] = 0.11f; top[2] = 0.26f;
            mid[0] = 0.88f; mid[1] = 0.42f; mid[2] = 0.20f;
            bot[0] = 0.35f; bot[1] = 0.18f; bot[2] = 0.14f;
            glow[0] = 1.0f; glow[1] = 0.65f; glow[2] = 0.25f;
            break;
        case 2: // Noite
            top[0] = 0.02f; top[1] = 0.04f; top[2] = 0.12f;
            mid[0] = 0.07f; mid[1] = 0.12f; mid[2] = 0.28f;
            bot[0] = 0.02f; bot[1] = 0.03f; bot[2] = 0.08f;
            glow[0] = 0.35f; glow[1] = 0.55f; glow[2] = 1.0f;
            break;
        case 3: // Espaço
            top[0] = 0.02f; top[1] = 0.01f; top[2] = 0.06f;
            mid[0] = 0.12f; mid[1] = 0.06f; mid[2] = 0.24f;
            bot[0] = 0.01f; bot[1] = 0.01f; bot[2] = 0.04f;
            glow[0] = 0.72f; glow[1] = 0.35f; glow[2] = 1.0f;
            break;
        case 4: // Tormenta
            top[0] = 0.10f; top[1] = 0.13f; top[2] = 0.16f;
            mid[0] = 0.24f; mid[1] = 0.29f; mid[2] = 0.34f;
            bot[0] = 0.09f; bot[1] = 0.11f; bot[2] = 0.14f;
            glow[0] = 0.55f; glow[1] = 0.78f; glow[2] = 1.0f;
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
    if (st.needReloadModel) {
        st.needReloadModel = false;
        st.needRecolor = false;
        free_scene_gl(st);
        st.scene = ParsedScene{};
        if (st.isStageMode) {
            parse_stage_scene(st.gameDataDir, st.gameId, st.stageId, st.customStagePak, st.scene);
        } else {
            parse_character_scene(st.gameDataDir, st.gameId, st.bodyId, st.hairId, st.damaged, st.customBodyPak, st.scene);
        }
        upload_scene_gl(st);
    } else if (st.needRecolor) {
        st.needRecolor = false;
        if (!st.scene.isStage) {
            upload_recolored_textures(st);
        }
    }

    st.timeSec += 0.016f;
    glViewport(0, 0, st.width, st.height);
    glClearColor(0.05f, 0.08f, 0.14f, 1.0f);
    glClear(GL_COLOR_BUFFER_BIT | GL_DEPTH_BUFFER_BIT);

    draw_sky(st);

    float aspect = (float)st.width / (float)std::max(1, st.height);
    float proj[16], view[16], model[16], vp[16], mvp[16];
    float distBase = st.scene.isStage ? (st.scene.radius * 1.45f) : (st.scene.radius * 2.80f);
    float dist = distBase / std::clamp(st.zoom, 0.45f, 2.8f);
    float yaw = st.yawDeg * 0.01745329f;
    float pitch = std::clamp(st.pitchDeg, -30.0f, 65.0f) * 0.01745329f;
    float cx = st.scene.centerX, cy = st.scene.centerY + (st.scene.isStage ? 0.0f : 0.08f), cz = st.scene.centerZ;
    float ex = cx + dist * cosf(pitch) * sinf(yaw);
    float ey = cy + dist * sinf(pitch);
    float ez = cz + dist * cosf(pitch) * cosf(yaw);

    float zn = st.scene.isStage ? 1.0f : 0.05f;
    float zf = st.scene.isStage ? 8000.0f : 50.0f;
    mat4_persp(proj, 38.0f * 0.01745329f, aspect, zn, zf);
    // Frustum shift so the 3D subject sits centered in the unobstructed area of the full-screen showroom
    proj[8] -= st.viewOffsetX;
    proj[9] -= st.viewOffsetY;
    mat4_lookat(view, ex, ey, ez, cx, cy, cz);
    mat4_mul(vp, proj, view);
    mat4_ident(model);
    if (!st.scene.isStage) {
        float sc = std::clamp(st.bodyScale, 0.55f, 1.85f);
        model[0] = sc; model[5] = sc; model[10] = sc;
        // Keep feet anchored at minY
        model[13] = st.scene.minY * (1.0f - sc);
    }
    mat4_mul(mvp, vp, model);

    float auraCol[3] = {
        ((st.auraRgb >> 16) & 0xFF) / 255.0f,
        ((st.auraRgb >> 8) & 0xFF) / 255.0f,
        (st.auraRgb & 0xFF) / 255.0f,
    };
    float ambTint[3] = {
        ((st.ambientRgb >> 16) & 0xFF) / 255.0f,
        ((st.ambientRgb >> 8) & 0xFF) / 255.0f,
        (st.ambientRgb & 0xFF) / 255.0f,
    };
    if (st.skyMode == 2) { ambTint[0] *= 0.62f; ambTint[1] *= 0.72f; ambTint[2] *= 0.95f; }
    else if (st.skyMode == 1) { ambTint[0] *= 1.10f; ambTint[1] *= 0.80f; ambTint[2] *= 0.62f; }
    else if (st.skyMode == 3) { ambTint[0] *= 0.80f; ambTint[1] *= 0.75f; ambTint[2] *= 1.05f; }
    else if (st.skyMode == 4) { ambTint[0] *= 0.72f; ambTint[1] *= 0.78f; ambTint[2] *= 0.85f; }

    float fogCol[3] = {0.55f, 0.72f, 0.92f};
    float fogDens = 0.0f;
    if (st.scene.isStage) {
        if (st.weatherMode == 1) { fogCol[0]=0.35f; fogCol[1]=0.45f; fogCol[2]=0.60f; fogDens = 0.0007f; }
        else if (st.weatherMode == 2) { fogCol[0]=0.85f; fogCol[1]=0.90f; fogCol[2]=0.96f; fogDens = 0.0008f; }
        else if (st.weatherMode == 3) { fogCol[0]=0.78f; fogCol[1]=0.62f; fogCol[2]=0.38f; fogDens = 0.0009f; }
        else if (st.weatherMode == 4) { fogCol[0]=0.32f; fogCol[1]=0.26f; fogCol[2]=0.52f; fogDens = 0.0006f; }
    }

    // 1. Character pedestal
    if (!st.scene.isStage && st.pedVbo) {
        float pedModel[16], pedMvp[16];
        mat4_ident(pedModel);
        pedModel[12] = cx; pedModel[13] = st.scene.minY - 0.01f; pedModel[14] = cz;
        mat4_mul(pedMvp, vp, pedModel);
        glUseProgram(st.progFx);
        glUniformMatrix4fv(glGetUniformLocation(st.progFx, "uMvp"), 1, GL_FALSE, pedMvp);
        glUniform3f(glGetUniformLocation(st.progFx, "uTint"), 0.85f + auraCol[0]*0.3f, 0.85f + auraCol[1]*0.3f, 0.85f + auraCol[2]*0.3f);
        glUniform1f(glGetUniformLocation(st.progFx, "uAlpha"), 0.92f);
        glUniform1f(glGetUniformLocation(st.progFx, "uTime"), st.timeSec);
        glUniform1i(glGetUniformLocation(st.progFx, "uMode"), 0);
        glBindBuffer(GL_ARRAY_BUFFER, st.pedVbo);
        glEnableVertexAttribArray(0); glEnableVertexAttribArray(1);
        glVertexAttribPointer(0, 3, GL_FLOAT, GL_FALSE, 28, (void*)0);
        glVertexAttribPointer(1, 4, GL_FLOAT, GL_FALSE, 28, (void*)12);
        glEnable(GL_BLEND);
        glBlendFunc(GL_SRC_ALPHA, GL_ONE_MINUS_SRC_ALPHA);
        glDrawArrays(GL_TRIANGLES, 0, st.pedVerts);
        glDisableVertexAttribArray(0); glDisableVertexAttribArray(1);
    }

    // 2. Main 3D PS2 Model (Character or Stage)
    glUseProgram(st.progMain);
    glUniformMatrix4fv(glGetUniformLocation(st.progMain, "uMvp"), 1, GL_FALSE, mvp);
    glUniformMatrix4fv(glGetUniformLocation(st.progMain, "uModel"), 1, GL_FALSE, model);
    glUniform1f(glGetUniformLocation(st.progMain, "uTime"), st.timeSec);
    glUniform1i(glGetUniformLocation(st.progMain, "uPose"), st.poseIdx);
    glUniform1i(glGetUniformLocation(st.progMain, "uIsStage"), st.scene.isStage ? 1 : 0);
    glUniform3f(glGetUniformLocation(st.progMain, "uCamPos"), ex, ey, ez);
    glUniform3f(glGetUniformLocation(st.progMain, "uLightDir"), 0.55f, 0.85f, 0.65f);
    glUniform3fv(glGetUniformLocation(st.progMain, "uAmbientTint"), 1, ambTint);
    glUniform3fv(glGetUniformLocation(st.progMain, "uAuraCol"), 1, auraCol);
    glUniform1f(glGetUniformLocation(st.progMain, "uAuraStr"), st.auraIntensity);
    glUniform3fv(glGetUniformLocation(st.progMain, "uFogCol"), 1, fogCol);
    glUniform1f(glGetUniformLocation(st.progMain, "uFogDensity"), fogDens);
    glUniform1i(glGetUniformLocation(st.progMain, "uTex"), 0);
    glActiveTexture(GL_TEXTURE0);
    glDisable(GL_CULL_FACE);

    auto drawGroups = [&](bool transPass) {
        if (transPass) {
            glEnable(GL_BLEND);
            glBlendFunc(GL_SRC_ALPHA, GL_ONE_MINUS_SRC_ALPHA);
            glDepthMask(GL_FALSE);
        } else {
            glDisable(GL_BLEND);
            glDepthMask(GL_TRUE);
        }
        for (const auto &g : st.scene.groups) {
            if (!g.vbo || g.vertCount <= 0) continue;
            if (st.scene.isStage && g.isSky) continue; // Custom sky dome replaces static sky
            if (g.transparent != transPass) continue;
            glBindTexture(GL_TEXTURE_2D, g.texId ? g.texId : st.whiteTex);
            glUniform1i(glGetUniformLocation(st.progMain, "uHasTex"), (g.texId && g.texId != st.whiteTex) ? 1 : 0);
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

    // 3. Additive 3D Ki Aura around Character OR 3D Arena Bounds Ring on Stage
    glUseProgram(st.progFx);
    glEnable(GL_BLEND);
    glBlendFunc(GL_SRC_ALPHA, GL_ONE);
    glDepthMask(GL_FALSE);
    if (!st.scene.isStage && st.auraVbo && st.auraIntensity > 0.1f) {
        float aModel[16], aMvp[16];
        mat4_ident(aModel);
        float h = (st.scene.maxY - st.scene.minY) * std::clamp(st.bodyScale, 0.55f, 1.85f) * 1.16f;
        float rScale = (0.75f + 0.35f * st.auraIntensity) * std::clamp(st.bodyScale, 0.55f, 1.85f);
        aModel[0] = rScale; aModel[5] = h; aModel[10] = rScale;
        aModel[12] = cx; aModel[13] = st.scene.minY - 0.02f; aModel[14] = cz;
        mat4_mul(aMvp, vp, aModel);
        glUniformMatrix4fv(glGetUniformLocation(st.progFx, "uMvp"), 1, GL_FALSE, aMvp);
        glUniform3fv(glGetUniformLocation(st.progFx, "uTint"), 1, auraCol);
        glUniform1f(glGetUniformLocation(st.progFx, "uAlpha"), std::clamp(0.24f * st.auraIntensity, 0.08f, 0.50f));
        glUniform1f(glGetUniformLocation(st.progFx, "uTime"), st.timeSec);
        glUniform1i(glGetUniformLocation(st.progFx, "uMode"), 1);
        glBindBuffer(GL_ARRAY_BUFFER, st.auraVbo);
        glEnableVertexAttribArray(0); glEnableVertexAttribArray(1);
        glVertexAttribPointer(0, 3, GL_FLOAT, GL_FALSE, 28, (void*)0);
        glVertexAttribPointer(1, 4, GL_FLOAT, GL_FALSE, 28, (void*)12);
        glDrawArrays(GL_TRIANGLES, 0, st.auraVerts);
        glDisableVertexAttribArray(0); glDisableVertexAttribArray(1);
    } else if (st.scene.isStage && st.ringVbo) {
        float rModel[16], rMvp[16];
        mat4_ident(rModel);
        float ringR = st.scene.radius * 0.72f * std::clamp(st.arenaScale, 0.65f, 1.75f);
        float ringH = st.scene.radius * 0.25f;
        rModel[0] = ringR; rModel[5] = ringH; rModel[10] = ringR;
        rModel[12] = cx; rModel[13] = st.scene.minY; rModel[14] = cz;
        mat4_mul(rMvp, vp, rModel);
        glUniformMatrix4fv(glGetUniformLocation(st.progFx, "uMvp"), 1, GL_FALSE, rMvp);
        glUniform3f(glGetUniformLocation(st.progFx, "uTint"), 0.22f, 0.80f, 1.0f);
        glUniform1f(glGetUniformLocation(st.progFx, "uAlpha"), 0.45f);
        glUniform1f(glGetUniformLocation(st.progFx, "uTime"), st.timeSec);
        glUniform1i(glGetUniformLocation(st.progFx, "uMode"), 2);
        glBindBuffer(GL_ARRAY_BUFFER, st.ringVbo);
        glEnableVertexAttribArray(0); glEnableVertexAttribArray(1);
        glVertexAttribPointer(0, 3, GL_FLOAT, GL_FALSE, 28, (void*)0);
        glVertexAttribPointer(1, 4, GL_FLOAT, GL_FALSE, 28, (void*)12);
        glDrawArrays(GL_TRIANGLES, 0, st.ringVerts);
        glDisableVertexAttribArray(0); glDisableVertexAttribArray(1);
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
Java_com_dfdx047_dragonrage_ui_components_StudioPreviewNative_nativeSetCharacter(
    JNIEnv *env, jclass, jstring jGameData, jstring jGameId,
    jint bodyId, jint hairId, jboolean damaged, jstring jCustomBodyPak,
    jint hairRgb, jint outfitRgb, jint accentRgb,
    jint auraRgb, jfloat auraIntensity, jfloat bodyScale, jint poseIdx
) {
    const char *gd = jGameData ? env->GetStringUTFChars(jGameData, nullptr) : "";
    const char *gi = jGameId ? env->GetStringUTFChars(jGameId, nullptr) : "bt3";
    const char *cb = jCustomBodyPak ? env->GetStringUTFChars(jCustomBodyPak, nullptr) : "";
    std::string sGd(gd), sGi(gi), sCb(cb);
    if (jGameData) env->ReleaseStringUTFChars(jGameData, gd);
    if (jGameId) env->ReleaseStringUTFChars(jGameId, gi);
    if (jCustomBodyPak) env->ReleaseStringUTFChars(jCustomBodyPak, cb);

    std::lock_guard<std::mutex> lk(gPrev.mtx);
    bool geomChanged = gPrev.isStageMode || gPrev.gameDataDir != sGd || gPrev.gameId != sGi ||
                       gPrev.bodyId != (int)bodyId || gPrev.hairId != (int)hairId ||
                       gPrev.damaged != (damaged == JNI_TRUE) || gPrev.customBodyPak != sCb;
    bool colChanged = gPrev.hairRgb != (uint32_t)hairRgb ||
                      gPrev.outfitRgb != (uint32_t)outfitRgb ||
                      gPrev.accentRgb != (uint32_t)accentRgb;
    gPrev.isStageMode = false;
    gPrev.gameDataDir = sGd;
    gPrev.gameId = sGi;
    gPrev.customBodyPak = sCb;
    gPrev.bodyId = (int)bodyId;
    gPrev.hairId = (int)hairId;
    gPrev.damaged = (damaged == JNI_TRUE);
    gPrev.hairRgb = (uint32_t)hairRgb & 0x00FFFFFFu;
    gPrev.outfitRgb = (uint32_t)outfitRgb & 0x00FFFFFFu;
    gPrev.accentRgb = (uint32_t)accentRgb & 0x00FFFFFFu;
    gPrev.auraRgb = (uint32_t)auraRgb & 0x00FFFFFFu;
    gPrev.auraIntensity = (float)auraIntensity;
    gPrev.bodyScale = (float)bodyScale;
    gPrev.poseIdx = (int)poseIdx;
    if (geomChanged) gPrev.needReloadModel = true;
    else if (colChanged) gPrev.needRecolor = true;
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

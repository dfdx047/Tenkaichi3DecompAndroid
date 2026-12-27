#include <algorithm>
// The fight panels: with "Side bars: Fighter panels", the side bars of a 4:3 fight in a wide window become each
// side's own panel, as in the JoJo fighting games of the time: the fighter's large portrait (the one of the
// character select), faded softly into the panel at its edges, over the fighter's colours, with its name down the
// inner edge and its form under it, in two of the game's fonts (fonts.tsv, chosen in the settings). Nothing else
// (asked for: no gauges). Outside a fight the bars are the border.
//
// What a fight is comes from port/src/fight_panels.c (read on the game's thread, once per blank); this file only
// draws, on the render thread, into ImGui's background list (ui.cpp: bars_draw). The portraits are read from their
// files here (portrait_rgba) and kept as textures: colour, grey and a white silhouette stacked in one.
#include <math.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <string>
#include <SDL3/SDL.h>
#include "imgui.h"
#include "imgui_internal.h"
#include "fight_panels.h"
#include "bt4_eye_anchors.h"
extern "C" uint8_t *Port_BankLoad(const char *path, long *size);

extern "C" int Port_HudSwap(void);                         // gs/net.c: the HUD's sides are swapped on this copy
extern "C" FILE *Port_OpenSpan(const char *path, long *size); // plat_file.c: supports packed AFS "<archive>#<off>+<len>"
SDL_GPUTexture *Ui_Texture(uint8_t *pix, uint32_t w, uint32_t h); // ui.cpp (takes pix)
void Ui_TextureFree(SDL_GPUTexture *tex);

#define ART_W 256
#define ART_H 512
static const float kPi = 3.14159265f;

// ---------------------------------------------------------------------------------------------------- portrait files
// A large portrait file: byte-pair packed (the game's sys/bpe.c), a texture file with one 256 x 512 picture of 256
// colours, its pixels in the GS's 8-bit layout as the game uploads them (a 128 x 256 32-bit rectangle) and its CLUT
// in the GS's storage order.
// One byte of the packed data, or false at its end (a damaged or cut file, a mod's: never read past it).
static bool take(const uint8_t *&p, const uint8_t *end, int &v) {
    if (p >= end) {
        return false;
    }
    v = *p++;
    return true;
}

static uint8_t *bpe_decode(const uint8_t *d, long len, uint32_t *size) {
    uint32_t total, pack, n = 0;
    if (len < 8) {
        return NULL;
    }
    memcpy(&total, d, 4);
    memcpy(&pack, d + 4, 4);
    if (total == 0 || total > (8u << 20) || (uint64_t)pack + 8 > (uint64_t)len) {
        return NULL;
    }
    uint8_t *out = (uint8_t *)malloc(total + 16);
    if (out == NULL) {
        return NULL;
    }
    const uint8_t *p = d + 8, *end = p + pack;
    bool ok = true;
    uint64_t steps = 0, budget = (uint64_t)total * 512 + (1u << 20); // (far more than a real file needs)
    while (ok && p < end && n < total) {
        uint8_t left[256], right[256], stack[512];
        int c = 0, count, sp = 0, i, size16, v, hi, lo;
        for (i = 0; i < 256; i++) {
            left[i] = (uint8_t)i;
            right[i] = 0;
        }
        ok = take(p, end, count);
        while (ok) {
            if (count > 127) {
                c += count - 127;
                count = 0;
            }
            if (c >= 256) {
                break;
            }
            for (i = 0; ok && i <= count && c < 256; i++, c++) {
                ok = take(p, end, v);
                left[c] = (uint8_t)v;
                if (ok && c != left[c]) {
                    ok = take(p, end, v);
                    right[c] = (uint8_t)v;
                }
            }
            if (!ok || c >= 256) {
                break;
            }
            ok = take(p, end, count);
        }
        if (!ok || !take(p, end, hi) || !take(p, end, lo)) {
            ok = false;
            break;
        }
        size16 = hi * 256 + lo;
        for (;;) {
            int ch;
            if (++steps > budget) { // (a damaged table whose pairs lead back to themselves never ends otherwise)
                ok = false;
                break;
            }
            if (sp > 0) {
                ch = stack[--sp];
            } else {
                if (size16-- == 0) {
                    break;
                }
                if (!take(p, end, ch)) {
                    ok = false;
                    break;
                }
            }
            if (ch == left[ch]) {
                if (n < total) {
                    out[n++] = (uint8_t)ch;
                }
            } else if (sp < 510) {
                stack[sp++] = right[ch];
                stack[sp++] = left[ch];
            }
        }
    }
    if (!ok) {
        free(out);
        return NULL;
    }
    *size = total;
    return out;
}

static const uint8_t kBlock32[4][8] = {{0, 1, 4, 5, 16, 17, 20, 21}, {2, 3, 6, 7, 18, 19, 22, 23}, {8, 9, 12, 13, 24, 25, 28, 29}, {10, 11, 14, 15, 26, 27, 30, 31}};
static const uint8_t kCol32[8][8] = {{0, 1, 4, 5, 8, 9, 12, 13}, {2, 3, 6, 7, 10, 11, 14, 15}, {16, 17, 20, 21, 24, 25, 28, 29}, {18, 19, 22, 23, 26, 27, 30, 31},
                                     {32, 33, 36, 37, 40, 41, 44, 45}, {34, 35, 38, 39, 42, 43, 46, 47}, {48, 49, 52, 53, 56, 57, 60, 61}, {50, 51, 54, 55, 58, 59, 62, 63}};
static const uint8_t kCol8First[4][16] = {{0, 4, 16, 20, 32, 36, 48, 52, 2, 6, 18, 22, 34, 38, 50, 54}, {8, 12, 24, 28, 40, 44, 56, 60, 10, 14, 26, 30, 42, 46, 58, 62},
                                          {33, 37, 49, 53, 1, 5, 17, 21, 35, 39, 51, 55, 3, 7, 19, 23}, {41, 45, 57, 61, 9, 13, 25, 29, 43, 47, 59, 63, 11, 15, 27, 31}};

static uint32_t addr32(uint32_t bw, uint32_t x, uint32_t y) {
    return (((y & ~0x1Fu) * bw + ((x >> 1) & ~0x1Fu) + kBlock32[(y >> 3) & 3][(x >> 3) & 7]) << 6) + kCol32[y & 7][x & 7];
}

static uint32_t addr8(uint32_t bw, uint32_t x, uint32_t y) {
    uint32_t col = (y & 15) >> 2, sx = (col & 1) ? ((x & 15) ^ 4) : (x & 15);
    return ((((y >> 1) & ~0x1Fu) * (bw >> 1) + ((x >> 2) & ~0x1Fu) + kBlock32[(y >> 4) & 3][(x >> 4) & 7]) << 8) + kCol8First[y & 3][sx] + col * 64;
}

// The CLUT's storage order: entries 8..15 and 16..23 of every 32 change places.
static int csm1(int i) {
    return (i & 0x18) == 8 ? i + 8 : (i & 0x18) == 16 ? i - 8 : i;
}

static int portrait_decode_png_or_raw(const char *path, uint8_t *rgba, uint32_t *signature) {
    size_t n = strlen(path);
    if (n > 4 && SDL_strcasecmp(path + n - 4, ".png") == 0) {
        /* Read via stdio so relative filesystem paths work on Android (SDL_LoadPNG treats relative paths as assets). */
        FILE *fp = fopen(path, "rb");
        if (fp == NULL) return 0;
        fseek(fp, 0, SEEK_END);
        long len = ftell(fp);
        fseek(fp, 0, SEEK_SET);
        if (len <= 0 || len > 16 * 1024 * 1024) { fclose(fp); return 0; }
        uint8_t *buf = (uint8_t *)malloc((size_t)len);
        if (buf == NULL || fread(buf, 1, (size_t)len, fp) != (size_t)len) {
            free(buf); fclose(fp); return 0;
        }
        fclose(fp);
        SDL_IOStream *io = SDL_IOFromConstMem(buf, (size_t)len);
        SDL_Surface *s = io != NULL ? SDL_LoadPNG_IO(io, true) : NULL;
        free(buf);
        if (s == NULL) return 0;
        SDL_Surface *conv = SDL_ConvertSurface(s, SDL_PIXELFORMAT_RGBA32);
        SDL_DestroySurface(s);
        if (conv == NULL) return 0;
        memset(rgba, 0, ART_W * ART_H * 4);
        int sw = conv->w, sh = conv->h;
        if (sw > 0 && sh > 0) {
            const uint8_t *src = (const uint8_t *)conv->pixels;
            int pitch = conv->pitch;
            int dstH = (int)((long long)ART_W * sh / sw);
            if (dstH > ART_H) dstH = ART_H;
            int yOff = (ART_H - dstH) / 4;
            for (int y = 0; y < dstH; y++) {
                int sy = (int)((long long)y * sh / dstH);
                if (sy >= sh) sy = sh - 1;
                for (int x = 0; x < ART_W; x++) {
                    int sx = (int)((long long)x * sw / ART_W);
                    if (sx >= sw) sx = sw - 1;
                    memcpy(rgba + ((y + yOff) * ART_W + x) * 4, src + sy * pitch + sx * 4, 4);
                }
            }
        }
        if (signature) *signature = SDL_crc32(0, rgba, ART_W * ART_H * 4);
        SDL_DestroySurface(conv);
        return 1;
    }
    if (n > 4 && SDL_strcasecmp(path + n - 4, ".raw") == 0) {
        FILE *fp = fopen(path, "rb");
        if (fp == NULL) return 0;
        fseek(fp, 0, SEEK_END);
        long len = ftell(fp);
        fseek(fp, 0, SEEK_SET);
        int sw = 0, sh = 0;
        if (len == 512 * 320 * 4) { sw = 512; sh = 320; }
        else if (len == 256 * 128 * 4) { sw = 256; sh = 128; }
        else if (len == 64 * 40 * 4) { sw = 64; sh = 40; }
        else if (len == 64 * 32 * 4) { sw = 64; sh = 32; }
        if (sw == 0) { fclose(fp); return 0; }
        uint8_t *buf = (uint8_t *)malloc((size_t)len);
        if (buf == NULL || fread(buf, 1, (size_t)len, fp) != (size_t)len) {
            free(buf); fclose(fp); return 0;
        }
        fclose(fp);
        memset(rgba, 0, ART_W * ART_H * 4);
        int dstH = (int)((long long)ART_W * sh / sw);
        if (dstH > ART_H - 32) dstH = ART_H - 32;
        int yOff = 48;
        for (int y = 0; y < dstH; y++) {
            int sy = (int)((long long)y * sh / dstH);
            if (sy >= sh) sy = sh - 1;
            for (int x = 0; x < ART_W; x++) {
                int sx = (int)((long long)x * sw / ART_W);
                if (sx >= sw) sx = sw - 1;
                memcpy(rgba + ((y + yOff) * ART_W + x) * 4, buf + (sy * sw + sx) * 4, 4);
            }
        }
        if (signature) *signature = SDL_crc32(0, rgba, ART_W * ART_H * 4);
        free(buf);
        return 1;
    }
    return 0;
}

// The portrait file at path as RGBA (256 x 512 x 4 bytes, the PS2's alpha doubled). 1 = read.
static int portrait_rgba(const char *path, uint8_t *rgba, uint32_t *signature = NULL) {
    if (portrait_decode_png_or_raw(path, rgba, signature)) {
        return 1;
    }
    long len = 0;
    uint8_t *pk = NULL;
    FILE *fp = Port_OpenSpan(path, &len);
    if (fp != NULL) {
        pk = len > 0 ? (uint8_t *)malloc((size_t)len) : NULL;
        if (pk != NULL && fread(pk, 1, (size_t)len, fp) != (size_t)len) {
            free(pk);
            pk = NULL;
        }
        fclose(fp);
    } else {
        pk = Port_BankLoad(path, &len);
    }
    if (pk == NULL || len <= 0) {
        free(pk);
        return 0;
    }
    if(signature)*signature=SDL_crc32(0,pk,(size_t)len);
    uint32_t size = 0, f[2];
    uint8_t *raw = bpe_decode(pk, len, &size);
    free(pk);
    if (raw == NULL) {
        return 0;
    }
    int ok = 0;
    uint8_t *mem = (uint8_t *)calloc(1, 1 << 20);
    if (mem != NULL && size >= 0x60) {
        memcpy(f, raw + 0x20, sizeof(f));
        if ((uint64_t)f[0] * 4 + 0x60 + 131072 <= size && (uint64_t)f[1] * 4 + 0x60 + 1024 <= size) {
            const uint8_t *data = raw + f[0] * 4 + 0x60, *clut = raw + f[1] * 4 + 0x60;
            uint8_t pal[1024];
            for (int i = 0; i < 256; i++) {
                memcpy(&pal[i * 4], clut + csm1(i) * 4, 4);
                pal[i * 4 + 3] = pal[i * 4 + 3] >= 0x80 ? 255 : (uint8_t)(pal[i * 4 + 3] * 2);
            }
            for (uint32_t y = 0; y < 256; y++) { // the upload, 128 x 256 at 32 bits, into GS memory
                for (uint32_t x = 0; x < 128; x++) {
                    memcpy(&mem[(addr32(2, x, y) * 4) & 0xFFFFC], &data[(y * 128 + x) * 4], 4);
                }
            }
            for (uint32_t y = 0; y < ART_H; y++) { // read back as the 8-bit picture
                for (uint32_t x = 0; x < ART_W; x++) {
                    memcpy(rgba + (y * ART_W + x) * 4, &pal[mem[addr8(4, x, y) & 0xFFFFF] * 4], 4);
                }
            }
            ok = 1;
        }
    }
    free(mem);
    free(raw);
    return ok;
}

extern "C" int Port_ProfilePortraitPath(int chara,char *out,int capacity);
extern "C" int Port_ProfileRosterPortrait(int chara,unsigned char *rgba) {
    char path[FP_PATH];
    return Port_ProfilePortraitPath(chara,path,sizeof(path))&&portrait_rgba(path,rgba);
}
extern "C" int Port_CachedFighterName(int,char *,int);
extern "C" int Port_GameProfileLanguage(void);
extern "C" int Port_TrLine(const char *,char *,int);
extern "C" int Port_ProfileRosterName(int chara,char *name,int capacity) {
    char path[FP_PATH];
    if(!Port_ProfilePortraitPath(chara,path,sizeof(path)))return 0;
    if(!Port_CachedFighterName(chara,name,capacity)||!name[0])return 0;
    if(Port_GameProfileLanguage()!=2)return 1;
    char translated[80];
    if(Port_TrLine(name,translated,sizeof(translated))){
        SDL_strlcpy(name,translated,capacity);
        return 1;
    }
    static const char *const terms[][2]={
        {"(Early)","(Início)"},{"(Mid)","(Meio)"},{"(End)","(Fim)"},{"(Teen)","(Jovem)"},{"(Kid)","(Criança)"},
        {"(Youth)","(Jovem)"},{"(Future)","(Futuro)"},{"(Sword)","(Espada)"},{"(Melee)","(Corpo a corpo)"},
        {"Super Saiyan","Super Saiyajin"},{"Great Ape","Oozaru"},{"Golden Frieza","Freeza Dourado"},
        {"Ultimate Gohan","Gohan Supremo"},{"Perfect Cell","Cell Perfeito"},{"Great Saiyaman","Grande Saiyaman"},
        {"Frieza","Freeza"},{"(1st Form)","(1ª Forma)"},{"(2nd Form)","(2ª Forma)"},{"(3rd Form)","(3ª Forma)"},
        {"First Form","Primeira Forma"},{"Second Form","Segunda Forma"},{"Third Form","Terceira Forma"},
        {"Final Form","Forma Final"},{"Full Power","Poder Máximo"},{"Ultra Instinct","Instinto Superior"},
        {"Legendary","Lendário"},{"Corrupted","Corrompido"},{"Evil","Maligno"},{"Android","Androide"},
        {"Fused Zamasu","Zamasu Fundido"},{"Super Hero","Super-Herói"},{"Hero","Herói"},{"Namekian","Namekuseijin"}
    };
    std::string display=name;
    for(const auto &term:terms){
        const auto position=display.find(term[0]);
        if(position!=std::string::npos)display.replace(position,strlen(term[0]),term[1]);
    }
    SDL_strlcpy(name,display.c_str(),capacity);
    return 1;
}

// ---------------------------------------------------------------------------------------------------- portraits
struct Art {
    char path[FP_PATH];
    uint32_t signature;
    SDL_GPUTexture *tex;
    bool ok;
    float hx, hy, hs;   // the head's square in the portrait (pixels)
    float fx, fy;       // the face (the middle of the skin under the hair), what the panel places
    ImVec4 theme;       // the fighter's main colour, 0..1
    double used;
};
static Art sArt[24];

static float frac1(float v) { return v - floorf(v); }
static float clamp01(float v) { return v < 0.0f ? 0.0f : v > 1.0f ? 1.0f : v; }
static float ease_out(float t) { t = clamp01(t); return 1.0f - (1.0f - t) * (1.0f - t) * (1.0f - t); }
static float hash1(float n) { return frac1(sinf(n * 12.9898f) * 43758.5453f); }

// The fighter's colour: the hue most of its strongly coloured pixels have (clothes, hair, aura), skin weighs little.
static ImVec4 theme_of(const uint8_t *px) {
    float w[24] = {0}, r[24] = {0}, g[24] = {0}, b[24] = {0};
    for (int i = 0; i < ART_W * ART_H; i += 3) {
        const uint8_t *p = px + i * 4;
        if (p[3] < 200) {
            continue;
        }
        float R = p[0] / 255.0f, G = p[1] / 255.0f, B = p[2] / 255.0f;
        float mx = fmaxf(R, fmaxf(G, B)), mn = fminf(R, fminf(G, B)), d = mx - mn;
        if (mx < 0.2f || d < 0.25f) {
            continue;
        }
        float s = d / mx, h;
        if (mx == R) {
            h = fmodf((G - B) / d + 6.0f, 6.0f);
        } else if (mx == G) {
            h = (B - R) / d + 2.0f;
        } else {
            h = (R - G) / d + 4.0f;
        }
        int k = (int)(h * 4.0f) % 24;
        float wt = s * s * s * mx;
        w[k] += wt;
        r[k] += R * wt;
        g[k] += G * wt;
        b[k] += B * wt;
    }
    int best = -1;
    float bw = 0.0f;
    for (int k = 0; k < 24; k++) {
        float v = w[k] + 0.5f * (w[(k + 23) % 24] + w[(k + 1) % 24]);
        if (v > bw) {
            bw = v;
            best = k;
        }
    }
    if (best < 0 || w[best] <= 0.0f) {
        return ImVec4(0.85f, 0.55f, 0.15f, 1.0f);
    }
    return ImVec4(r[best] / w[best], g[best] / w[best], b[best] / w[best], 1.0f);
}

// Where the head is: from the first lines that have anything in them, as wide as the head there (plat_mods.c,
// default_square, does the same for the chips of the select screens).
static void head_of(const uint8_t *px, float *x0, float *y0, float *s) {
    int top = -1, lo = ART_W, hi = -1;
    for (int y = 0; y < 400 && top < 0; y++) {
        int n = 0;
        for (int x = 0; x < ART_W; x++) {
            n += px[(y * ART_W + x) * 4 + 3] >= 0x80;
        }
        if (n >= 6) {
            top = y;
        }
    }
    if (top < 0) {
        *x0 = 58;
        *y0 = 18;
        *s = 140;
        return;
    }
    for (int y = top + 30; y < top + 130 && y < ART_H; y++) {
        for (int x = 0; x < ART_W; x++) {
            if (px[(y * ART_W + x) * 4 + 3] >= 0x80) {
                lo = x < lo ? x : lo;
                hi = x > hi ? x : hi;
            }
        }
    }
    if (hi < lo) {
        lo = 48;
        hi = 208;
    }
    int size = hi - lo + 1;
    size = size > 168 ? 168 : size < 110 ? 110 : size;
    int x = (lo + hi + 1) / 2 - size / 2;
    x = x < 0 ? 0 : x + size > ART_W ? ART_W - size : x;
    *x0 = (float)x;
    *y0 = (float)(top + 4);
    *s = (float)size;
}

// The crop of each disc portrait (asked for: a template instead of a guess): the point of the face the panel centres,
// in the portrait's pixels, by character id. Set by hand from the portraits (port/tools has nothing for it: they were
// looked at). bars/faces.txt next to the game overrides: lines "<character id> <x> <y>".
static const short kFace[][2] = {
    {115,170}, {130,142}, {138,162}, {123,152}, {139,155}, {126,156}, {135,142}, {124,160}, {134,154}, {145,145},
    {121,145}, {127,158}, {125,170}, {130,165}, {123,148}, {125,150}, {138,141}, {125,136}, {145,160}, {134,150},
    {131,162}, {110,165}, {128,160}, {128,160}, {128,160}, {127,93}, {115,155}, {125,106}, {100,150}, {122,136},
    {115,160}, {124,138}, {126,101}, {115,160}, {121,139}, {106,139}, {120,170}, {129,130}, {113,136}, {122,138},
    {133,128}, {116,136}, {114,143}, {119,113}, {127,146}, {128,147}, {127,158}, {130,147}, {126,145}, {110,165},
    {132,147}, {124,144}, {131,150}, {95,155}, {124,152}, {125,151}, {130,152}, {115,140}, {130,165}, {130,155},
    {100,160}, {100,140}, {90,160}, {105,150}, {133,138}, {135,115}, {128,102}, {138,121}, {115,140}, {100,150},
    {135,118}, {122,130}, {115,165}, {125,176}, {140,175}, {113,151}, {125,180}, {119,122}, {125,185}, {128,160},
    {129,104}, {135,160}, {115,170}, {120,175}, {130,170}, {130,165}, {100,165}, {115,160}, {120,160}, {120,165},
    {130,165}, {110,160}, {90,170}, {110,165}, {115,160}, {130,155}, {75,165}, {110,165}, {140,160}, {120,170},
    {122,132}, {129,147}, {130,89}, {150,160}, {110,155}, {120,165}, {115,160}, {110,160}, {115,175}, {100,170},
    {110,160}, {125,160}, {120,170}, {110,160}, {120,190}, {115,165}, {120,195}, {115,190}, {115,165}, {110,160},
    {90,170}, {100,154}, {128,190}, {140,165}, {155,170}, {90,145}, {120,165}, {110,160}, {130,165}, {130,165},
    {110,170}, {144,157}, {125,175}, {128,139}, {140,165}, {115,180}, {125,175}, {110,170}, {130,175}, {130,165},
    {140,135}, {126,139}, {107,148}, {110,175}, {130,134}, {115,170}, {110,170}, {115,170}, {118,142}, {110,170},
    {115,165}, {130,175}, {130,160}, {110,170}, {110,160}, {130,165}, {120,160}, {110,170}, {133,118}, {128,140},
    {128,151},
};
static short sFaceOwn[256][2];
static bool sFaceRead;

extern "C" int Port_Setting(const char*,int);
static bool useModernFaces;
static void faces_read(void) {
    sFaceRead = true;
    FILE *fp = !getenv("BT4_SAFE_MODE") && Port_Setting("modern_renders",0) ? fopen("modern_renders/faces.txt", "r") : NULL;
    useModernFaces=fp!=NULL;
    if(!fp)fp=fopen("bars/faces.txt", "r");
    if (fp == NULL) {
        return;
    }
    char line[128];
    int c, x, y, n = 0;
    while (fgets(line, sizeof(line), fp) != NULL) {
        if (sscanf(line, "%d %d %d", &c, &x, &y) == 3 && c >= 0 && c < 256 && x>=0 && x<ART_W && y>=0 && y<ART_H) {
            sFaceOwn[c][0] = (short)x;
            sFaceOwn[c][1] = (short)y;
            n++;
        }
    }
    fclose(fp);
    fprintf(stderr, "bt3: fight panels: %d faces from active portrait table\n", n);
}

// Where a fighter's face is in its portrait: the table for a disc portrait, else (one of a mod's) found from the skin.
static void face_point(const Art *art, int chara, int costume, float *x, float *y) {
    if (!sFaceRead) {
        faces_read();
    }
    if(chara>=0&&chara<256&&(sFaceOwn[chara][0]||sFaceOwn[chara][1])){
        *x=sFaceOwn[chara][0];*y=sFaceOwn[chara][1];return;
    }
    if(chara>=0&&chara<250&&art->signature==kBt4Eyes[chara].crc&&art->signature){
        *x=kBt4Eyes[chara].x;*y=kBt4Eyes[chara].y;return;
    }
    if (costume < 8 && chara >= 0 && chara < (int)(sizeof(kFace) / sizeof(kFace[0]))) {
        if (sFaceOwn[chara][0] != 0 || sFaceOwn[chara][1] != 0) {
            *x = sFaceOwn[chara][0];
            *y = sFaceOwn[chara][1];
        } else if([&](){
            const char *name=art->path;
            for(const char *p=name;*p;++p)if(*p=='/'||*p=='\\')name=p+1;
            char *end=NULL;long id=strtol(name,&end,10);
            return end!=name && !strcmp(end,".bin") && id==0x2F8+chara;
        }()) {
            *x = kFace[chara][0];
            *y = kFace[chara][1];
        } else {
            *x=art->fx;*y=art->fy;
        }
        return;
    }
    *x = art->fx;
    *y = art->fy;
}

static bool skin(const uint8_t *p) {
    return p[3] >= 200 && p[2] > 90 && p[0] > 150 && p[0] - p[1] >= 15 && p[0] - p[1] <= 75 && p[1] - p[2] >= 20 && p[1] - p[2] <= 85;
}

// The face: the first band of skin under the top of the head, in the head's columns. A spiky head of hair makes the
// head's square a poor guide to where the face is. Without skin (Frieza, Cell, Buu...) the head's square is used.
static void face_of(const uint8_t *px, Art *a) {
    int xa = (int)a->hx - 20, xb = (int)(a->hx + a->hs) + 20, top = (int)a->hy - 4, first = -1;
    xa = xa < 0 ? 0 : xa;
    xb = xb > ART_W ? ART_W : xb;
    a->fx = a->hx + a->hs * 0.5f;
    a->fy = a->hy + a->hs * 0.45f;
    /* A raised fist may be the first skin in a BT4 portrait. Consider complete
       connected regions in the upper body and prefer the central head region,
       rather than anchoring the HUD to the first exposed hand. */
    {
        int limit=(top<0?0:top)+240;limit=limit>ART_H?ART_H:limit;
        uint8_t *seen=(uint8_t *)calloc((size_t)ART_W*limit,1);
        int *queue=(int *)malloc((size_t)ART_W*limit*sizeof(int));
        float best=0.0f,bx=a->fx,by=a->fy;
        if(seen&&queue)for(int y=0;y<limit;++y)for(int x=0;x<ART_W;++x){
            int at=y*ART_W+x;if(seen[at]||!skin(px+at*4))continue;
            int begin=0,end=1,minY=y;queue[0]=at;seen[at]=1;
            while(begin<end){int q=queue[begin++],qx=q%ART_W,qy=q/ART_W;
                const int next[4]={qx? q-1:-1,qx+1<ART_W?q+1:-1,qy?q-ART_W:-1,qy+1<limit?q+ART_W:-1};
                for(int k=0;k<4;++k)if(next[k]>=0&&!seen[next[k]]&&skin(px+next[k]*4)){
                    seen[next[k]]=1;queue[end++]=next[k];if(next[k]/ART_W<minY)minY=next[k]/ART_W;
                }
            }
            if(end<100)continue;
            float sx=0.0f;int n=0;
            for(int k=0;k<end;++k)if(queue[k]/ART_W<minY+55){sx+=queue[k]%ART_W;++n;}
            if(n<80)continue;
            float cx=sx/n,central=fabsf(cx-ART_W*0.5f)/64.0f;
            float score=(float)n/((1.0f+central)*(1.0f+central));
            if(minY>(top<0?0:top)+170)score*=0.25f;
            if(score>best){best=score;bx=cx;by=(float)minY+28.0f;}
        }
        free(seen);free(queue);
        if(best>0.0f){a->fx=bx;a->fy=by;return;}
    }
    for (int y = top < 0 ? 0 : top; y < top + 260 && y < ART_H && first < 0; y++) {
        int n = 0;
        for (int x = xa; x < xb; x++) {
            n += skin(px + (y * ART_W + x) * 4);
        }
        if (n >= 8) {
            first = y;
        }
    }
    if (first < 0) {
        return;
    }
    float sx = 0.0f;
    int n = 0;
    for (int y = first; y < first + 55 && y < ART_H; y++) {
        for (int x = xa; x < xb; x++) {
            if (skin(px + (y * ART_W + x) * 4)) {
                sx += x;
                n++;
            }
        }
    }
    if (n >= 150) {
        a->fx = sx / n;
        a->fy = (float)first + 28.0f; // (the band starts at the forehead)
    }
}

static Art *art_get(const char *path, double now) {
    if (path == NULL || path[0] == '\0') {
        return NULL;
    }
    Art *slot = NULL;
    for (Art &a : sArt) {
        if (a.path[0] != '\0' && strcmp(a.path, path) == 0) {
            a.used = now;
            return a.ok ? &a : NULL;
        }
    }
    for (Art &a : sArt) { // a free place, else the one unused the longest (not one drawn just now)
        if (a.path[0] == '\0') {
            slot = &a;
            break;
        }
        if (now - a.used > 2.0 && (slot == NULL || a.used < slot->used)) {
            slot = &a;
        }
    }
    if (slot == NULL) {
        return NULL;
    }
    if (slot->tex != NULL) {
        Ui_TextureFree(slot->tex);
    }
    memset(slot, 0, sizeof(*slot));
    snprintf(slot->path, sizeof(slot->path), "%s", path);
    slot->used = now;
    uint8_t *pix = (uint8_t *)malloc((size_t)ART_W * ART_H * 4 * 3);
    if (pix == NULL || !portrait_rgba(path, pix, &slot->signature)) {
        free(pix);
        fprintf(stderr, "bt3: fight panels: no portrait in %s\n", path);
        return NULL;
    }
    head_of(pix, &slot->hx, &slot->hy, &slot->hs);
    face_of(pix, slot);
    if(getenv("BT4_RENDER_TEST")&&getenv("BT4_PORTRAIT_DUMP")){
        char output[2048];SDL_snprintf(output,sizeof(output),"%s/portrait-%02d.png",getenv("BT4_PORTRAIT_DUMP"),(int)(slot-sArt));
        SDL_Surface *surface=SDL_CreateSurfaceFrom(ART_W,ART_H,SDL_PIXELFORMAT_RGBA32,pix,ART_W*4);
        if(surface){SDL_SavePNG(surface,output);SDL_DestroySurface(surface);}
        fprintf(stderr,"portrait crop: %s face=%.1f,%.1f head=%.1f,%.1f,%.1f dump=%s\n",path,slot->fx,slot->fy,slot->hx,slot->hy,slot->hs,output);
    }
    slot->theme = theme_of(pix);
    uint8_t *grey = pix + ART_W * ART_H * 4, *sil = grey + ART_W * ART_H * 4;
    for (int i = 0; i < ART_W * ART_H; i++) {
        const uint8_t *p = pix + i * 4;
        uint8_t l = (uint8_t)((p[0] * 77 + p[1] * 150 + p[2] * 29) >> 8);
        grey[i * 4 + 0] = grey[i * 4 + 1] = grey[i * 4 + 2] = l;
        grey[i * 4 + 3] = p[3];
        sil[i * 4 + 0] = sil[i * 4 + 1] = sil[i * 4 + 2] = 255;
        sil[i * 4 + 3] = p[3];
    }
    slot->tex = Ui_Texture(pix, ART_W, ART_H * 3); // (takes pix)
    slot->ok = slot->tex != NULL;
    return slot->ok ? slot : NULL;
}

enum { BAND_COLOUR, BAND_GREY, BAND_SILHOUETTE };

// ---------------------------------------------------------------------------------------------------- drawing
static float sAlpha = 1.0f; // the whole panel's (it fades in and out with the fight)

static ImU32 C(int r, int g, int b, int a = 255) {
    int A = (int)(a * sAlpha);
    return IM_COL32(r < 0 ? 0 : r > 255 ? 255 : r, g < 0 ? 0 : g > 255 ? 255 : g, b < 0 ? 0 : b > 255 ? 255 : b, A < 0 ? 0 : A > 255 ? 255 : A);
}
static ImU32 Cv(ImVec4 c, float k, int a = 255) { // a colour times k
    return C((int)(c.x * k * 255), (int)(c.y * k * 255), (int)(c.z * k * 255), a);
}
static ImU32 Cmix(ImVec4 c, ImVec4 d, float t, int a = 255) {
    return C((int)((c.x + (d.x - c.x) * t) * 255), (int)((c.y + (d.y - c.y) * t) * 255), (int)((c.z + (d.z - c.z) * t) * 255), a);
}

// ---------------------------------------------------------------------------------------------------- one panel
struct Anim {
    int key;        // who is shown: member << 16 | character + 1
    double enterAt; // the fight's start (the panel comes in)
    double swapAt;  // the fighter changed (a switch, a transformation)
};
static Anim sAnim[2];
static FpState sLast; // the last fight read (drawn while it fades out)
static bool sWasBattle;
static double sEndAt = -10.0;

struct Panel {
    float x0, x1, y0, y1; // the panel's rectangle, without the trim
    bool right;           // the right-hand panel: the inner edge is its left
    float W, H;
    float X(float u) const { return right ? x0 + u : x1 - u; } // u: from the inner edge outward
};

static float smooth01(float t) {
    t = clamp01(t);
    return t * t * (3.0f - 2.0f * t);
}

// The portrait into a..b (screen pixels) as a grid whose points carry their own alpha: it thins out toward the
// panel's sides and its bottom, and toward the bottom of the picture itself, so no edge of it is ever seen cut.
static void art_faded(ImDrawList *dl, const Panel &p, const Art *art, int band, ImVec2 a, ImVec2 b, ImU32 tint) {
    const int nx = 12, ny = 24;
    float fadeL = p.W * (p.right ? 0.16f : 0.20f), fadeR = p.W * (p.right ? 0.20f : 0.16f); // (the screen's edge fades longer)
    float v0 = (band * ART_H + 0.5f) / (ART_H * 3.0f), v1 = ((band + 1) * ART_H - 0.5f) / (ART_H * 3.0f);
    ImVec4 tc = ImGui::ColorConvertU32ToFloat4(tint);
    dl->PushTexture(ImTextureRef((ImTextureID)(intptr_t)art->tex));
    dl->PrimReserve(nx * ny * 6, (nx + 1) * (ny + 1));
    ImDrawIdx base = (ImDrawIdx)dl->_VtxCurrentIdx;
    for (int j = 0; j < ny; j++) {
        for (int i = 0; i < nx; i++) {
            ImDrawIdx q = (ImDrawIdx)(base + j * (nx + 1) + i);
            dl->PrimWriteIdx(q);
            dl->PrimWriteIdx((ImDrawIdx)(q + 1));
            dl->PrimWriteIdx((ImDrawIdx)(q + nx + 2));
            dl->PrimWriteIdx(q);
            dl->PrimWriteIdx((ImDrawIdx)(q + nx + 2));
            dl->PrimWriteIdx((ImDrawIdx)(q + nx + 1));
        }
    }
    for (int j = 0; j <= ny; j++) {
        float ty = (float)j / ny, y = a.y + (b.y - a.y) * ty;
        for (int i = 0; i <= nx; i++) {
            float tx = (float)i / nx, x = a.x + (b.x - a.x) * tx;
            float k = smooth01((x - p.x0) / fadeL) * smooth01((p.x1 - x) / fadeR);
            k *= smooth01(ty / 0.16f) * (1.0f - smooth01((ty - 0.62f) / 0.36f));              // the picture's own top and bottom
            k *= smooth01((p.y1 - y) / (p.H * 0.12f)) * smooth01((y - p.y0) / (p.H * 0.10f)); // the panel's
            ImVec2 uv(tx, v0 + (v1 - v0) * ty); // (as drawn on both sides: asked for, not mirrored)
            dl->PrimWriteVtx(ImVec2(x, y), uv, ImGui::ColorConvertFloat4ToU32(ImVec4(tc.x, tc.y, tc.z, tc.w * k)));
        }
    }
    dl->PopTexture();
}

static void background(ImDrawList *dl, const Panel &p, ImVec4 th, ImVec2 focus, double now) {
    // the fighter's colour, deep at the top, to near black below
    dl->AddRectFilledMultiColor(ImVec2(p.x0, p.y0), ImVec2(p.x1, p.y1), Cv(th, 0.58f), Cv(th, 0.58f), Cv(th, 0.08f), Cv(th, 0.08f));
    // soft focus lines out of the head, turning slowly
    dl->PushClipRect(ImVec2(p.x0, p.y0), ImVec2(p.x1, p.y1), true);
    const int n = 26;
    float R = p.H * 1.6f, r0 = p.H * 0.05f, spin = (float)fmod(now * 0.04, 2.0 * kPi);
    for (int i = 0; i < n; i++) {
        float a = spin + i * 2.0f * kPi / n + hash1((float)i) * 0.12f;
        float w = 0.025f + 0.03f * hash1(i + 7.0f);
        float lit = 0.35f + 0.65f * hash1(i + 3.0f);
        ImVec2 q0(focus.x + cosf(a) * r0, focus.y + sinf(a) * r0);
        ImVec2 q1(focus.x + cosf(a - w) * R, focus.y + sinf(a - w) * R);
        ImVec2 q2(focus.x + cosf(a + w) * R, focus.y + sinf(a + w) * R);
        dl->AddTriangleFilled(q0, q1, q2, Cmix(th, ImVec4(1, 1, 1, 1), 0.55f, (int)(26 * lit)));
    }
    // darker toward the screen's edge
    float edge = p.W * 0.45f;
    if (p.right) {
        dl->AddRectFilledMultiColor(ImVec2(p.x1 - edge, p.y0), ImVec2(p.x1, p.y1), C(0, 0, 0, 0), C(0, 0, 0, 130), C(0, 0, 0, 130), C(0, 0, 0, 0));
    } else {
        dl->AddRectFilledMultiColor(ImVec2(p.x0, p.y0), ImVec2(p.x0 + edge, p.y1), C(0, 0, 0, 130), C(0, 0, 0, 0), C(0, 0, 0, 0), C(0, 0, 0, 130));
    }
    dl->PopClipRect();
}

// Text as the game draws its stylized names (gs/menu_text.c, the stage names' style from the disc): pale yellow at
// the top of the capitals to orange red at the baseline, a dark outline a seventh of the capitals' height, and a
// soft drop shadow down and to the right. c: where the ink's middle goes.
static void draw_panel(ImDrawList *dl, const Panel &p, const FpState &st, int side, Anim &an, double now) {
    const FpSide &s = st.side[side];
    const FpMember &m = s.m[s.active];
    Art *art = art_get(m.path, now);
    ImVec4 th = art != NULL ? art->theme : ImVec4(0.85f, 0.55f, 0.15f, 1.0f);

    int key = (s.active << 16) | (m.chara + 1);
    if (key != an.key) {
        an.swapAt = an.key == 0 ? an.enterAt : now;
        an.key = key;
    }
    bool ko = m.hpMax > 0 && m.hp <= 0;

    // Keep the portrait's focal point centered in the artwork panel.
    float enter = ease_out((float)(now - an.enterAt - 0.05) / 0.55f);
    float swap = ease_out((float)(now - an.swapAt) / 0.35f);
    float sc = p.H * 0.78f / ART_H; // (large: the panel's height, the sides fading out)
    float out = (1.0f - enter) * (p.W + ART_W * sc * 0.5f) + (1.0f - swap) * p.W * 0.7f; // (comes in from the screen's edge)
    ImVec2 head(p.X(p.W * 0.50f + out), p.y0 + p.H * 0.26f);

    background(dl, p, th, head, now);
    dl->PushClipRect(ImVec2(p.x0, p.y0), ImVec2(p.x1, p.y1), true);
    if (art != NULL) {
        float hx, hy;
        face_point(art, m.chara, m.costume, &hx, &hy);
        float left = head.x - hx * sc;
        ImVec2 a(left, head.y - hy * sc), b(left + ART_W * sc, head.y + (ART_H - hy) * sc);
        int A = (int)(255 * clamp01(enter * 1.5f));
        float sh = p.H * 0.006f, sx = p.right ? sh : -sh; // a dark offset copy behind, as a printed shadow
        art_faded(dl, p, art, BAND_SILHOUETTE, ImVec2(a.x + sx, a.y + sh), ImVec2(b.x + sx, b.y + sh), C(0, 0, 0, A * 100 / 255));
        art_faded(dl, p, art, ko ? BAND_GREY : BAND_COLOUR, a, b, ko ? C(150, 150, 160, A) : C(255, 255, 255, A));
    }
    if (swap < 1.0f) { // a new fighter: a white flash
        dl->AddRectFilled(ImVec2(p.x0, p.y0), ImVec2(p.x1, p.y1), C(255, 255, 255, (int)(170 * (1.0f - swap))));
    }
    dl->PopClipRect();
    // a gold line along the screen's edge
    float ex = p.right ? p.x1 - 1.5f : p.x0 + 1.5f;
    dl->AddLine(ImVec2(ex, p.y0), ImVec2(ex, p.y1), C(214, 164, 62), 3.0f);
}

// Called by ui.cpp (bars_draw) with the picture's two edges and its height, each bar `bar` wide of which `trim` is the
// border along the picture. Returns false when there is no fight to show (the bars are drawn as usual then).
bool FightPanels_Draw(ImDrawList *dl, float lx, float rx, float y0, float y1, float bar, float trim) {
    FpState st;
    double now = ImGui::GetTime();
    bool battle = PortPanels_Read(&st) && st.battle;
    if (battle && !sWasBattle) {
        memset(sAnim, 0, sizeof(sAnim));
        sAnim[0].enterAt = sAnim[1].enterAt = now;
    }
    if (!battle && sWasBattle) {
        sEndAt = now;
    }
    sWasBattle = battle;
    if (battle) {
        sLast = st;
        sAlpha = clamp01((float)(now - sAnim[0].enterAt) / 0.35f);
    } else if (now - sEndAt < 0.45) {
        st = sLast; // (fading out with the last fight read)
        sAlpha = 1.0f - (float)(now - sEndAt) / 0.45f;
    } else {
        return false;
    }
    if (bar - trim < 8.0f) {
        sAlpha = 1.0f;
        return false;
    }
    int swap = Port_HudSwap() ? 1 : 0;
    for (int place = 0; place < 2; place++) {
        Panel p;
        p.right = place == 1;
        p.x0 = p.right ? rx + trim : lx - bar;
        p.x1 = p.right ? rx + bar : lx - trim;
        p.y0 = y0;
        p.y1 = y1;
        p.W = p.x1 - p.x0;
        p.H = y1 - y0;
        int side = place ^ swap;
        if (st.side[side].found && st.side[side].active >= 0 && st.side[side].active < FP_MEMBERS) {
            draw_panel(dl, p, st, side, sAnim[side], now);
        }
    }
    sAlpha = 1.0f;
    return true;
}

// For the script mods (gs/mods_ui.cpp, hud.portrait): the portrait at `path` as a texture, its three bands stacked
// (colour, grey, a white silhouette; ART_W x ART_H each), the head's square in it and the face's point, the one these
// panels place (pixels of a band). Shares these panels' cache. false = there is none.
bool FightPanels_Art(const char *path, int chara, int costume, SDL_GPUTexture **tex, float *hx, float *hy, float *hs, float *fx,
                     float *fy) {
    Art *a = art_get(path, ImGui::GetTime());
    if (a == NULL) {
        return false;
    }
    *tex = a->tex;
    *hx = a->hx;
    *hy = a->hy;
    *hs = a->hs;
    face_point(a, chara, costume, fx, fy);
    // Reserve crop in 256 x 512 portrait space. Never sample another band.
    static const short crops[256][3]={{141,183,88},{155,174,73},{106,212,74},{120,204,80},{125,183,65},{135,212,65},{173,241,64},{125,231,84},{121,222,79},{129,208,71},{120,164,68},{140,193,75},{77,174,75},{125,222,91},{130,174,98},{125,183,79},{111,193,81},{173,154,97},{128,193,75},{115,193,88},{115,164,73},{67,174,64},{207,222,74},{144,154,74},{130,183,64},{130,164,88},{125,193,72},{152,145,64},{130,183,98},{154,177,74},{96,174,72},{67,193,90},{120,212,90},{130,183,69},{135,183,64},{115,193,64},{130,202,74},{127,174,85},{188,202,91},{132,180,74},{149,202,64},{144,183,74},{125,164,81},{140,174,64},{144,164,80},{140,183,88},{77,202,80},{120,222,75},{96,183,81},{138,202,79},{149,241,71},{142,183,74},{125,193,72},{115,193,85},{128,180,70},{137,154,64},{125,188,79},{134,164,84},{135,202,93},{94,222,93},{135,241,84},{115,193,66},{140,154,64},{87,202,80},{101,174,64},{130,183,95},{120,193,91},{0,0,0},{101,183,84},{144,183,90},{164,125,78},{159,222,85},{140,222,66},{125,183,83},{110,154,90},{154,183,81},{188,171,66},{120,193,90},{72,154,73},{123,193,93},{91,208,91},{101,202,78},{154,164,73},{105,241,72},{140,174,88},{120,174,88},{120,183,104},{115,231,100},{149,174,74},{140,164,64},{120,183,91},{144,169,79},{147,186,64},{91,241,68},{135,174,75},{149,145,75},{125,183,79},{144,154,64},{101,174,80},{120,183,64},{149,145,114},{131,174,142},{117,154,138},{101,212,79},{135,174,73},{140,193,90},{125,193,73},{115,154,83},{135,164,74},{154,183,93},{130,231,71},{140,193,64},{144,145,72},{144,202,64},{91,164,64},{87,166,90},{96,154,74},{129,222,93},{115,164,74},{128,154,95},{106,202,100},{120,193,69},{130,193,73},{140,164,73},{101,212,104},{125,202,90},{140,174,73},{67,154,88},{111,174,65},{95,163,142},{120,174,142},{149,174,78},{135,193,85},{115,154,74},{130,193,84},{0,0,0},{135,174,79},{159,145,72},{123,154,65},{159,193,83},{202,212,91},{106,164,80},{154,154,84},{115,174,114},{88,180,104},{48,135,66},{130,183,83},{115,154,80},{120,183,75},{120,193,73},{63,212,95},{125,135,64},{111,241,88},{125,125,74},{135,164,66},{130,135,68},{154,202,114},{101,183,69},{158,222,79},{144,174,74},{88,135,64},{0,0,0},{0,0,0},{0,0,0},{0,0,0},{125,154,70},{130,164,72},{106,154,68},{142,171,142},{111,212,88},{82,202,88},{101,202,100},{101,193,98},{101,193,97},{135,193,64},{106,164,85},{101,222,100},{125,174,142},{115,202,91},{96,222,72},{140,202,93},{111,164,64},{135,183,128},{188,174,80},{91,202,142},{145,193,90},{82,202,78},{130,183,64},{127,154,72},{135,183,80},{111,193,66},{140,183,98},{77,231,81},{120,154,109},{110,183,85},{135,183,66},{101,193,64},{144,154,72},{87,202,70},{111,174,69},{125,193,66},{125,212,109},{101,164,88},{154,164,65},{125,202,104},{173,183,64},{127,154,64},{135,164,90},{144,186,64},{178,154,80},{140,183,93},{115,241,98},{130,154,122},{142,145,104},{132,174,84},{135,202,95},{77,183,90},{164,171,84},{115,202,90},{115,164,85},{108,169,79},{144,222,78},{168,193,91},{101,214,79},{130,212,78},{115,174,71},{159,193,69},{122,193,72},{135,193,66},{140,222,85},{123,154,72},{0,0,0},{0,0,0},{0,0,0},{0,0,0},{0,0,0},{0,0,0},{0,0,0},{0,0,0},{0,0,0},{0,0,0},{0,0,0},{0,0,0},{0,0,0},{0,0,0},{0,0,0},{0,0,0},{0,0,0},{0,0,0},{0,0,0},{0,0,0},{0,0,0},{0,0,0},{0,0,0},{0,0,0},{0,0,0}};
    if(useModernFaces && (unsigned)chara<256 && crops[chara][2] && strstr(path,"pzs4us1")){
        *hs=crops[chara][2];
        *hx=std::clamp(crops[chara][0]-*hs*.5f,0.f,256.f-*hs);
        *hy=std::clamp(crops[chara][1]-*hs*.5f,0.f,512.f-*hs);
    }
    return true;
}

// For the Profile's avatar (gs/gs_draw.c, the picture TBO_FAV_PORTRAIT: the most used character): the large portrait
// of the character select for `chara` (its first costume; a mod's file wins, as for the game's own reads), as
// ART_W x ART_H RGBA pixels (malloc'd, the caller's: the PS2's alpha doubled, 0..255), and in face[] the point of the
// face these panels place and the head's size (pixels). 0 = no portrait for it.
extern "C" int Port_FilePath(int ptid, int flid, const char *fname, char *out, int size); // plat_file.c
extern "C" int FightPanels_PortraitPixels(int chara, uint32_t **out, float face[3]) {
    char path[FP_PATH];
    if (chara < 0 || chara >= 0x100 || !Port_FilePath(1, 0x71C + chara - 1, NULL, path, (int)sizeof(path))) {
        return 0; // (0x71C: FACE_FILE of fight_panels.c, the character select's portraits, one file per character)
    }
    uint8_t *pix = (uint8_t *)malloc((size_t)ART_W * ART_H * 4);
    Art a;
    memset(&a, 0, sizeof(a));
    snprintf(a.path, sizeof(a.path), "%s", path);
    if (pix == NULL || !portrait_rgba(path, pix, &a.signature)) {
        free(pix);
        fprintf(stderr, "bt3: profile: no portrait for character %d in %s\n", chara, path);
        return 0;
    }
    head_of(pix, &a.hx, &a.hy, &a.hs);
    face_of(pix, &a);
    face_point(&a, chara, 0, &face[0], &face[1]);
    face[2] = a.hs;
    *out = (uint32_t *)pix;
    return 1;
}

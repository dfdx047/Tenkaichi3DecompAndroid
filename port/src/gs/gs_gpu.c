/*
 * Graphics Synthesizer, Vulkan back end (SDL3 GPU API: Vulkan on Linux and Android, Direct3D 12 / Metal elsewhere).
 *
 * gs_draw.c still records the frame (every primitive as a GsDraw, the vertices, the decoded textures); this
 * file owns the GPU objects and at the end of the frame uploads what is new, replays the recorded list on
 * the GPU, presents it, draws the settings window over it and writes the screenshots.
 *   render targets   one per GS frame-buffer address in use, sTW x sTH GS pixels at SCALE times the PS2's
 *                    resolution, each with its own depth buffer; the colour / aux / depth attachments of
 *                    gsTargets[i] live in sTgCol / sTgAux / sTgDep[i]
 *   textures         made from what gs_draw.c decoded, uploaded in the copy pass of the frame that needed them
 *   blending         the key gs_draw.c built out of the GS alpha register (bits 0..8) back into SDL blend
 *                    factors; the rest of the key (depth, topology, write mask, vertices) is in the same
 *                    pipeline creation call
 *   alpha            1.0 = 0x80, so that "source alpha" blending needs no extra scaling
 * Not handled yet: a target sampled while it is being drawn to, region clamp / repeat, destination-alpha tests,
 * frame-buffer masks, 16-bit targets' precision.
 */
#ifdef __ANDROID__
#include <fcntl.h>
#include <unistd.h> /* _exit, write, close */
#endif
#include <pthread.h>
#include <SDL3/SDL.h>
#include <math.h>
#include <stdio.h>
#include <stdlib.h>
#include <math.h>
#include <string.h>
#include "gs_internal.h"
#include "gs_draw.h"
#include "gs_remaster.h"
#include "shaders.h" /* generated: kGsVertSpv, kGsFragSpv */
#include "ui.h"
static bool sGpuLite; /* the device was made without depth clamping and the other optional features */

extern int Port_Setting(const char *name, int def); /* plat_settings.c: the saved settings */
extern void Port_SettingSave(const char *name, int value); /* plat_settings.c */
extern int Port_AspectMilli(void);
extern int Port_PageAspectMilli(void); /* plat_stub.c: 4:3 while the menus run, if asked for */

static SDL_Window *sWindow; /* the shared window (GsDraw_WindowCreate) */
static SDL_GPUDevice *sDev;
/* The render targets' size in GS pixels (times SCALE). The draws are placed as on a 1024 x 1024 page (gs.vert
   and the vertex programs map 0..1024 onto the clip space, with a viewport of that size), but the game never draws
   past 512 x 512 in a buffer of its own: targets of 512 x 512 hold all of it at a quarter of the memory, and a tiled
   GPU (Mali, Adreno) loads and stores a quarter of the pixels at each change of target. BT3_GPU_BIG_TARGETS=1: the
   full 1024 x 1024, as before. */
static int sTW = 512, sTH = 512;
static unsigned sPassN, sCopyN; /* render passes and copies of the frames since the last report (BT3_GS_VERBOSE) */
/* (BT3_GS_VERBOSE) why the frame's ordinary passes began: 0 the frame's first, 1 another target, 2 a shadow batch,
   3 after a DATE copy, 4 after the ids' copy, 5 after a table pass, 6 after a native effect, 7 after a movie picture */
static unsigned sPassWhy[8];
/* (BT3_GS_VERBOSE) passes whose draws, up to the next native step, never use the depth buffer / never write alpha */
static unsigned sPassNoDepth, sPassNoAlpha, sPassNoBoth;
static SDL_GPUShader *sVs, *sFs, *sFsNd, *sFsNz, *sFsNzNd, *sFsWb, *sFsFast; /* Nd: no discard (bit 27); Nz: no frag-depth (bit 23); Wb: work-buffer block filter (bit 25); Fast: FP16 fast-path (bit 30) */
static SDL_GPUTextureFormat sDepthFormat = SDL_GPU_TEXTUREFORMAT_D32_FLOAT;
static int sShadowStencil;
static SDL_GPUBuffer *sVbuf;
static SDL_GPUTransferBuffer *sVxfer;
static SDL_GPUSampler *sSamplers[16]; /* bit 0 filtered, bit 1 / 2 clamped in u / v, bit 3 with the smaller copies (mip levels) */
static int sSamplerAniso = 1;

static void gpu_rebuild_samplers(int aniso) {
    int i;
    if (sDev == NULL) return;
    if (aniso < 1) aniso = 1;
    if (aniso > 16) aniso = 16;
    for (i = 0; i < 16; i++) {
        SDL_GPUSamplerCreateInfo si;
        if (sSamplers[i] != NULL) {
            SDL_ReleaseGPUSampler(sDev, sSamplers[i]);
            sSamplers[i] = NULL;
        }
        SDL_zero(si);
        si.min_filter = si.mag_filter = (i & 1) ? SDL_GPU_FILTER_LINEAR : SDL_GPU_FILTER_NEAREST;
        si.mipmap_mode = SDL_GPU_SAMPLERMIPMAPMODE_LINEAR;
        si.max_lod = (i & 8) ? 16.0f : 0.0f;
        si.address_mode_u = (i & 2) ? SDL_GPU_SAMPLERADDRESSMODE_CLAMP_TO_EDGE : SDL_GPU_SAMPLERADDRESSMODE_REPEAT;
        si.address_mode_v = (i & 4) ? SDL_GPU_SAMPLERADDRESSMODE_CLAMP_TO_EDGE : SDL_GPU_SAMPLERADDRESSMODE_REPEAT;
        si.address_mode_w = SDL_GPU_SAMPLERADDRESSMODE_CLAMP_TO_EDGE;
        /* Only enable anisotropy on linear + mipmapped 3D samplers ((i & 9) == 9) when the GPU device supports it (!sGpuLite). */
        if ((i & 9) == 9 && aniso > 1 && !sGpuLite) {
            si.enable_anisotropy = true;
#ifdef __ANDROID__
            si.max_anisotropy = (aniso >= 16) ? 8.0f : 4.0f;
#else
            si.max_anisotropy = (float)aniso;
#endif
        }
        sSamplers[i] = SDL_CreateGPUSampler(sDev, &si);
        if (sSamplers[i] == NULL && (i & 8) && aniso > 1) {
            /* Graceful fallback if GPU driver rejects requested anisotropy */
            si.enable_anisotropy = false;
            si.max_anisotropy = 1.0f;
            sSamplers[i] = SDL_CreateGPUSampler(sDev, &si);
        }
    }
    sSamplerAniso = aniso;
}
static SDL_GPUTexture *sWhite;
static SDL_GPUGraphicsPipeline *sOutlinePipe, *sKeyPipe;
/* A script mod's look pass (native effect 6, shaders/grade.frag; gs_draw.c grade_add): its pipeline and the copy of
   the picture it reads, and the scene's average colour followed slowly (avg.frag) for its colour balance. */
static SDL_GPUGraphicsPipeline *sGradePipe, *sAvgPipe;
static SDL_GPUTexture *sGradeCopy, *sBalance, *sSmallAvg; /* sGradeCopy: num_levels=1; sSmallAvg: 64x64 fast downsample; sBalance: 1x1 */
static SDL_GPUSampler *sGradeSampler;         /* linear, between mipmaps too */
static Uint32 sGradeW, sGradeH, sGradeLevels;
static int sBalanceFresh = 1;
static SDL_GPUTexture *sUpTex;      /* FSR: the upscaled picture between its two passes */
static Uint32 sUpW, sUpH;
static SDL_GPUTexture *sZfgTex[2];
static SDL_GPUTexture *sZfgOut;
static Uint32 sZfgW, sZfgH;
static int sZfgReady;               /* 0..2 valid history frames */
static SDL_GPUTexture *sFbTex[2]; /* pictures uploaded into the two display buffers (movies) */
static SDL_GPUShader *sFxVs, *sDclutFs;
static SDL_GPUTexture *sDateCopy; /* the alpha bytes as they were before a run of draws that test them (TEST.DATE) */
static SDL_GPUTexture *sAuxCopy;  /* the alpha bytes, copied so that a pass can read them while it writes them */
/* The attachments of gsTargets[i]: what the shared table holds is GS state only, this is the GPU side of it. */
static SDL_GPUTexture *sTgCol[MAX_TARGETS], *sTgAux[MAX_TARGETS], *sTgDep[MAX_TARGETS];
static SDL_GPUBuffer *sVuVbuf;
static SDL_GPUTransferBuffer *sVuXfer;
static SDL_GPUBuffer *sVuIbuf;          /* gsVuIdx */
static SDL_GPUTransferBuffer *sVuIXfer;
static SDL_GPUShader *sVu0Vs, *sVu4Vs, *sVu6Vs;

/* The vertex and index buffers and their upload buffers. They were made at their largest when the device was made
   (MAX_VERTS and the others: 117 MB of the phone's memory in all, as GPU buffers and mapped upload buffers, which SDL
   doubles while the last frame's is still read), for frames that use a few MB (a 5 x 5 Tag fight's heaviest picture:
   67,161 vertices, about 3 MB). Now they start small and grow, doubling, with the frame that needs more, up to those
   sizes: once in a run at most a few times, and never smaller again. The new buffer is made before the old one is let
   go (SDL keeps a buffer a frame in flight still reads); if it cannot be made, the old one stays, and the draws that
   would read past its end are left out of that frame instead of reading what is not there. Bytes, all of them. */
#define VBUF_FIRST (2u << 20)
#define VUBUF_FIRST (2u << 20)
#define VUIBUF_FIRST (1u << 20)
static uint32_t sVbufCap, sVuVbufCap, sVuIbufCap;
static int gpu_buf_grow(SDL_GPUBuffer **buf, SDL_GPUTransferBuffer **xfer, uint32_t *cap, uint32_t need,
                        SDL_GPUBufferUsageFlags usage, uint32_t most) {
    SDL_GPUBufferCreateInfo bi;
    SDL_GPUTransferBufferCreateInfo ti;
    SDL_GPUBuffer *b;
    SDL_GPUTransferBuffer *x;
    uint32_t size;
    if (need <= *cap) {
        return 1;
    }
    if (need > most) {
        return 0;
    }
    size = *cap != 0 ? *cap : need;
    while (size < need) {
        size = size > most / 2 ? most : size * 2;
    }
    SDL_zero(bi);
    bi.usage = usage;
    bi.size = size;
    SDL_zero(ti);
    ti.usage = SDL_GPU_TRANSFERBUFFERUSAGE_UPLOAD;
    ti.size = size;
    b = SDL_CreateGPUBuffer(sDev, &bi);
    x = b != NULL ? SDL_CreateGPUTransferBuffer(sDev, &ti) : NULL;
    if (b == NULL || x == NULL) {
        if (b != NULL) {
            SDL_ReleaseGPUBuffer(sDev, b);
        }
        fprintf(stderr, "bt3: a vertex buffer of %u KB could not be made: %s\n", size >> 10, SDL_GetError());
        return 0;
    }
    if (*buf != NULL) {
        SDL_ReleaseGPUBuffer(sDev, *buf);
    }
    if (*xfer != NULL) {
        SDL_ReleaseGPUTransferBuffer(sDev, *xfer);
    }
    if (*cap != 0) {
        fprintf(stderr, "bt3: vertex buffer grown to %u KB\n", size >> 10);
    }
    *buf = b;
    *xfer = x;
    *cap = size;
    return 1;
}

typedef struct Pipe {
    uint32_t key;
    SDL_GPUGraphicsPipeline *p;
    int noAux; /* 1 + the index of the same pipeline without the alpha byte (key bit 26), 0 = not looked up yet */
} Pipe;
#define MAX_PIPES 2048
static Pipe sPipes[MAX_PIPES];
static int sPipeCount;
static int sEnvVerbose = -1, sEnvCut = -1, sEnvDump = -1, sEnvTail = -1, sEnvMagenta = -1, sEnvFxDebug = -1, sEnvLagLog = -1;
static void cache_env_flags(void) {
    if (sEnvVerbose >= 0) { return; }
    sEnvVerbose = getenv("BT3_GS_VERBOSE") != NULL;
    sEnvCut = getenv("BT3_GPU_CUT") != NULL;
    sEnvDump = getenv("BT3_GPU_DUMP") != NULL;
    sEnvTail = getenv("BT3_GPU_TAIL") != NULL;
    sEnvMagenta = getenv("BT3_GPU_MAGENTA") != NULL;
    sEnvFxDebug = getenv("BT3_FX_DEBUG") != NULL;
    sEnvLagLog = getenv("BT3_LAG_LOG") != NULL;
}

/* textures created this frame, to upload in the copy pass */
#define MAX_PENDING 4096
static struct { SDL_GPUTexture *tex; uint32_t w, h; uint32_t *px; uint32_t bytes, level; /* bytes 0: w * h * 4 */ } sPending[MAX_PENDING];
static int sPendingCount;

static uint64_t gpu_now(void) { return SDL_GetTicksNS(); }

#ifdef __APPLE__ /* Metal: the shaders as MSL (undefined.py translates the SPIR-V with spirv-cross, entry point main0) */
#define SHADER_FORMAT SDL_GPU_SHADERFORMAT_MSL
#define SHADER_ENTRY "main0"
#define SHADER_CODE(name) name##Msl, sizeof(name##Msl) - 1
#else
#define SHADER_FORMAT SDL_GPU_SHADERFORMAT_SPIRV
#define SHADER_ENTRY "main"
#define SHADER_CODE(name) name##Spv, sizeof(name##Spv)
#endif
static SDL_GPUShader *shader(const unsigned char *code, size_t size, SDL_GPUShaderStage stage, int samplers, int ubos) {
    SDL_GPUShaderCreateInfo ci;
    SDL_zero(ci);
    ci.code = code;
    ci.code_size = size;
    ci.entrypoint = SHADER_ENTRY;
    ci.format = SHADER_FORMAT;
    ci.stage = stage;
    ci.num_samplers = (Uint32)samplers;
    ci.num_uniform_buffers = (Uint32)ubos;
    return SDL_CreateGPUShader(sDev, &ci);
}

static void pipelines_preload(void);

/* The two helper textures of the alpha bytes, as large as a render target. */
static void copies_create(void) {
    SDL_GPUTextureCreateInfo ci;
    SDL_zero(ci);
    ci.type = SDL_GPU_TEXTURETYPE_2D;
    ci.format = SDL_GPU_TEXTUREFORMAT_R8_UNORM;
    ci.usage = SDL_GPU_TEXTUREUSAGE_SAMPLER | SDL_GPU_TEXTUREUSAGE_COLOR_TARGET;
    ci.width = sTW * SCALE;
    ci.height = sTH * SCALE;
    ci.layer_count_or_depth = 1;
    ci.num_levels = 1;
    sAuxCopy = SDL_CreateGPUTexture(sDev, &ci);
    sDateCopy = SDL_CreateGPUTexture(sDev, &ci);
}

/* --- the attachments of the shared targets ------------------------------------------------------------ */

/* Spare render targets, made in quiet frames before they are needed: a target is the PS2 screen's size times the
   internal resolution in three images (colour, the helper, depth: about 130 MB at 8x), and making one took 6.5 ms;
   the first big effect of a fight asked for four new ones in one frame (26 ms). As many as a session has needed
   at most (the setting gpu_targets_peak, kept from one run to the next) and are not there yet, 4 at most; one a
   frame, after a frame drawn in under 6 ms (targets_refill). No more memory than the game takes at its peak, only
   sooner. BT3_TARGET_SPARES=0: none. */
#define TARGET_SPARES 4
static SDL_GPUTexture *sSpareCol[TARGET_SPARES], *sSpareAux[TARGET_SPARES], *sSpareDep[TARGET_SPARES];
static int sSpareCount, sTargetPeak = -1, sSpareOn = -1;

static void target_make(SDL_GPUTexture **col, SDL_GPUTexture **aux, SDL_GPUTexture **dep) {
    SDL_GPUTextureCreateInfo ci;
    SDL_zero(ci);
    ci.type = SDL_GPU_TEXTURETYPE_2D;
    ci.format = SDL_GPU_TEXTUREFORMAT_R8G8B8A8_UNORM;
    ci.usage = SDL_GPU_TEXTUREUSAGE_COLOR_TARGET | SDL_GPU_TEXTUREUSAGE_SAMPLER;
    ci.width = sTW * SCALE;
    ci.height = sTH * SCALE;
    ci.layer_count_or_depth = 1;
    ci.num_levels = 1;
    *col = SDL_CreateGPUTexture(sDev, &ci);
    ci.format = SDL_GPU_TEXTUREFORMAT_R8_UNORM;
    *aux = SDL_CreateGPUTexture(sDev, &ci);
    ci.format = sDepthFormat;
    ci.usage = SDL_GPU_TEXTUREUSAGE_DEPTH_STENCIL_TARGET | SDL_GPU_TEXTUREUSAGE_SAMPLER; /* the depth effects read it */
    *dep = SDL_CreateGPUTexture(sDev, &ci);
    if (*col == NULL || *aux == NULL || *dep == NULL) {
        if (*col != NULL) { SDL_ReleaseGPUTexture(sDev, *col); *col = NULL; }
        if (*aux != NULL) { SDL_ReleaseGPUTexture(sDev, *aux); *aux = NULL; }
        if (*dep != NULL) { SDL_ReleaseGPUTexture(sDev, *dep); *dep = NULL; }
    }
}

static void target_ensure(int i) {
    extern int Port_Setting(const char *name, int def);
    extern void Port_SettingSave(const char *name, int value);
    if (sSpareCount > 0) {
        sSpareCount--;
        sTgCol[i] = sSpareCol[sSpareCount];
        sTgAux[i] = sSpareAux[sSpareCount];
        sTgDep[i] = sSpareDep[sSpareCount];
    } else {
        target_make(&sTgCol[i], &sTgAux[i], &sTgDep[i]);
    }
    if (sTargetPeak < 0) {
        sTargetPeak = Port_Setting("gpu_targets_peak", 0);
    }
    if (i + 1 > sTargetPeak) { /* (a new most, kept for the next run: written now, as nothing writes the settings at the end) */
        extern void Port_SettingsWrite(void);
        sTargetPeak = i + 1;
        Port_SettingSave("gpu_targets_peak", sTargetPeak);
        Port_SettingsWrite();
    }
}

static void targets_refill(uint64_t drawn) {
    extern int Port_Setting(const char *name, int def);
    if (sSpareOn < 0) {
        sSpareOn = getenv("BT3_TARGET_SPARES") == NULL || atoi(getenv("BT3_TARGET_SPARES")) != 0;
    }
    if (sTargetPeak < 0) {
        sTargetPeak = Port_Setting("gpu_targets_peak", 0);
    }
    if (!sSpareOn || drawn > 6000000ull || sSpareCount == TARGET_SPARES || gsTargetCount + sSpareCount >= sTargetPeak) {
        return;
    }
    target_make(&sSpareCol[sSpareCount], &sSpareAux[sSpareCount], &sSpareDep[sSpareCount]);
    sSpareCount++;
}

static void target_drop(int i) {
    SDL_ReleaseGPUTexture(sDev, sTgCol[i]);
    SDL_ReleaseGPUTexture(sDev, sTgAux[i]);
    SDL_ReleaseGPUTexture(sDev, sTgDep[i]);
    sTgCol[i] = NULL;
    sTgAux[i] = NULL;
    sTgDep[i] = NULL;
}

static GsTex target_color(int i) { return (GsTex)(uintptr_t)sTgCol[i]; }
static GsTex target_aux(int i) { return (GsTex)(uintptr_t)sTgAux[i]; }
static GsTex target_depth(int i) { return (GsTex)(uintptr_t)sTgDep[i]; }

/* --- textures ------------------------------------------------------------------- */

/* The format a texture pack's replacement can be in (gs_draw.h's GS_TEXFMT_*), as SDL GPU wants it. */
static const SDL_GPUTextureFormat kTexFormat[5] = {SDL_GPU_TEXTUREFORMAT_R8G8B8A8_UNORM, SDL_GPU_TEXTUREFORMAT_BC1_RGBA_UNORM,
                                                   SDL_GPU_TEXTUREFORMAT_BC2_RGBA_UNORM, SDL_GPU_TEXTUREFORMAT_BC3_RGBA_UNORM,
                                                   SDL_GPU_TEXTUREFORMAT_ASTC_4x4_UNORM};

/* Makes a texture object; the levels' pixels come with tex_upload (the copy pass uploads them). 0 = unsupported. */
/* Spare images, made ahead in frames with time to spare: a fight's first big effects asked for 100 and more new
   textures in one frame, and making their images took 28 ms of it (about 0.23 ms each on an NVIDIA card under
   Linux). Only the textures' own kind (RGBA8, one level, a power of two up to 1024 a side), by size: of each up to
   256 x 256, 32 once it has been asked for; of a larger one, as many as the most one frame has asked for so far and
   4 more (at most 32); 96 MB at most in all. Made at the end of a
   frame drawn in under 10 ms, for 1 ms at most (pool_refill). An image let go is not taken back (the graphics chip
   may still read it). BT3_TEX_POOL=0: none. */
#define POOL_SIZES 24
#define POOL_MAX 32
static struct { uint32_t w, h; SDL_GPUTexture *spare[POOL_MAX]; int count, want, burst; unsigned frame; } sPool[POOL_SIZES];
static int sPoolCount, sPoolOn = -1;
static uint64_t sPoolBytes;

static SDL_GPUTexture *image_make(uint32_t w, uint32_t h, int format, int levels) {
    SDL_GPUTextureCreateInfo ci;
    SDL_zero(ci);
    ci.type = SDL_GPU_TEXTURETYPE_2D;
    ci.format = kTexFormat[format < 0 || format > 4 ? 0 : format];
    ci.usage = SDL_GPU_TEXTUREUSAGE_SAMPLER;
    ci.width = w;
    ci.height = h;
    ci.layer_count_or_depth = 1;
    ci.num_levels = (Uint32)(levels < 1 ? 1 : levels);
    return SDL_CreateGPUTexture(sDev, &ci);
}

/* The pool of w x h (asked for now: counted in its burst), or -1 for a texture of another kind. */
static int pool_find(uint32_t w, uint32_t h, int format, int levels) {
    extern unsigned gGsFrame;
    int i;
    if (sPoolOn < 0) {
        sPoolOn = getenv("BT3_TEX_POOL") == NULL || atoi(getenv("BT3_TEX_POOL")) != 0;
    }
    if (!sPoolOn || format != GS_TEXFMT_RGBA8 || levels > 1 || w > 1024 || h > 1024 || (w & (w - 1)) || (h & (h - 1))) {
        return -1;
    }
    for (i = 0; i < sPoolCount && (sPool[i].w != w || sPool[i].h != h); i++) {
    }
    if (i == sPoolCount) {
        if (sPoolCount == POOL_SIZES) {
            return -1;
        }
        sPool[sPoolCount].w = w;
        sPool[sPoolCount].h = h;
        sPoolCount++;
    }
    if (sPool[i].frame != gGsFrame) {
        sPool[i].frame = gGsFrame;
        sPool[i].burst = 0;
    }
    if (w * h <= 65536) { /* (up to 256 x 256: 32 of them are 8 MB at most) */
        sPool[i].want = POOL_MAX;
    } else if (++sPool[i].burst + 4 > sPool[i].want) {
        sPool[i].want = sPool[i].burst + 4 < POOL_MAX ? sPool[i].burst + 4 : POOL_MAX;
    }
    return i;
}

static void pool_refill(uint64_t drawn) {
    uint64_t until;
    int i;
    if (sPoolOn != 1 || drawn > 10000000ull) {
        return;
    }
    until = gpu_now() + 1000000ull;
    for (i = 0; i < sPoolCount; i++) {
        uint64_t bytes = (uint64_t)sPool[i].w * sPool[i].h * 4;
        while (sPool[i].count < sPool[i].want && sPoolBytes + bytes <= 96ull << 20) {
            SDL_GPUTexture *t;
            if (gpu_now() >= until) {
                return;
            }
            t = image_make(sPool[i].w, sPool[i].h, GS_TEXFMT_RGBA8, 1);
            if (t == NULL) {
                return;
            }
            sPool[i].spare[sPool[i].count++] = t;
            sPoolBytes += bytes;
        }
    }
}

static GsTex tex_create(uint32_t w, uint32_t h, int format, int levels) {
    SDL_GPUTextureCreateInfo ci;
    SDL_GPUTexture *tex;
    int pool = pool_find(w, h, format, levels);

    if (pool >= 0 && sPool[pool].count > 0) {
        extern unsigned gDrawImgPooled; /* BT3_DRAW_LOG */
        gDrawImgPooled++;
        sPoolBytes -= (uint64_t)w * h * 4;
        return (GsTex)(uintptr_t)sPool[pool].spare[--sPool[pool].count];
    }

    if (format < 0 || format > 4) {
        format = 0;
    }
    if (!SDL_GPUTextureSupportsFormat(sDev, kTexFormat[format], SDL_GPU_TEXTURETYPE_2D, SDL_GPU_TEXTUREUSAGE_SAMPLER)) {
        return 0;
    }
    SDL_zero(ci);
    ci.type = SDL_GPU_TEXTURETYPE_2D;
    ci.format = kTexFormat[format];
    ci.usage = SDL_GPU_TEXTUREUSAGE_SAMPLER;
    ci.width = w;
    ci.height = h;
    ci.layer_count_or_depth = 1;
    ci.num_levels = (Uint32)(levels < 1 ? 1 : levels);
    {
        extern unsigned gDrawImgMade; /* BT3_DRAW_LOG */
        extern uint64_t gDrawImgNs;
        uint64_t t0 = gpu_now();
        tex = SDL_CreateGPUTexture(sDev, &ci);
        gDrawImgNs += gpu_now() - t0;
        gDrawImgMade++;
    }
    return (GsTex)(uintptr_t)tex;
}

/* Queues a level's pixels for the copy pass (which frees them). Takes ownership of `px`; 0 = dropped. */
static int tex_upload(GsTex handle, int level, uint32_t w, uint32_t h, int format, const void *px, uint32_t bytes) {
    (void)format; /* a Vulkan texture is made with its format; the pixels arrive as they are */
    if (sPendingCount == MAX_PENDING) {
        free((void *)px);
        return 0;
    }
    sPending[sPendingCount].tex = (SDL_GPUTexture *)(uintptr_t)handle;
    sPending[sPendingCount].w = w;
    sPending[sPendingCount].h = h;
    sPending[sPendingCount].px = (uint32_t *)px;
    sPending[sPendingCount].bytes = bytes;
    sPending[sPendingCount].level = (uint32_t)level;
    {
        extern uint64_t gDrawUpBytes; /* BT3_DRAW_LOG */
        gDrawUpBytes += bytes;
    }
    sPendingCount++;
    return 1;
}

/* A texture given back by the cache is released two pictures later, not at once: a draw of the list being built (or of
   the one before) that still names it would otherwise bind freed memory. A 2026-11-09 crash (Poco, texture pack being
   reloaded 85 times a second in an online fight) had VULKAN_BindFragmentSamplers read a texture whose container was
   already freed (its active texture 0x2), binding the first texture of an ordinary draw in vk_frame_end. */
#define DEAD_TEX 2048
static struct { SDL_GPUTexture *tex; unsigned frame; } sDeadTex[DEAD_TEX];
static unsigned sDeadHead, sDeadTail;
static void ovl_aux_drop(void);
static void ovl_ret_clear(void);
static void dead_tex_release(int all) {
    int released = 0;
    while (sDeadTail != sDeadHead && (all || sDeadTex[sDeadTail % DEAD_TEX].frame + 2 <= gGsFrame)) {
        SDL_ReleaseGPUTexture(sDev, sDeadTex[sDeadTail % DEAD_TEX].tex);
        sDeadTail++;
        released = 1;
    }
    if (all) {
        ovl_aux_drop();
    } else if (released) {
        ovl_ret_clear();
    }
}
static void tex_destroy(GsTex tex) {
    extern unsigned gDrawImgFreed; /* BT3_DRAW_LOG */
    gDrawImgFreed++;
    if (sDeadHead - sDeadTail == DEAD_TEX) { /* (full: the oldest goes now; it is two pictures old or more in practice) */
        SDL_ReleaseGPUTexture(sDev, sDeadTex[sDeadTail % DEAD_TEX].tex);
        sDeadTail++;
    }
    sDeadTex[sDeadHead % DEAD_TEX].tex = (SDL_GPUTexture *)(uintptr_t)tex;
    sDeadTex[sDeadHead % DEAD_TEX].frame = gGsFrame;
    sDeadHead++;
}

static int tex_slots_left(void) { return MAX_PENDING - sPendingCount; }

static GsTex white_tex(void) { return (GsTex)(uintptr_t)sWhite; }

/* gsScale4 just changed: the shared table is emptied after this returns; every attachment and helper sized
   to the old resolution is dropped here and the helpers are made again at the new size. */
static void scale_changed(void) {
    int i;
    SDL_WaitForGPUIdle(sDev);
    for (i = 0; i < gsTargetCount; i++) {
        target_drop(i);
    }
    while (sSpareCount > 0) { /* (the spares are the old size) */
        sSpareCount--;
        SDL_ReleaseGPUTexture(sDev, sSpareCol[sSpareCount]);
        SDL_ReleaseGPUTexture(sDev, sSpareAux[sSpareCount]);
        SDL_ReleaseGPUTexture(sDev, sSpareDep[sSpareCount]);
    }
    SDL_ReleaseGPUTexture(sDev, sAuxCopy);
    SDL_ReleaseGPUTexture(sDev, sDateCopy);
    if (sGradeCopy != NULL) { SDL_ReleaseGPUTexture(sDev, sGradeCopy); sGradeCopy = NULL; sGradeW = sGradeH = 0; }
    if (sUpTex != NULL) { SDL_ReleaseGPUTexture(sDev, sUpTex); sUpTex = NULL; sUpW = sUpH = 0; }
    for (i = 0; i < 2; i++) {
        if (sZfgTex[i] != NULL) { SDL_ReleaseGPUTexture(sDev, sZfgTex[i]); sZfgTex[i] = NULL; }
    }
    if (sZfgOut != NULL) { SDL_ReleaseGPUTexture(sDev, sZfgOut); sZfgOut = NULL; }
    sZfgW = sZfgH = 0;
    sZfgReady = 0;
    ovl_aux_drop();
    copies_create();
}

/* The settings window (F1, ui.cpp) and the shared window it lives in are gs_draw.c's: what the user changes
   there reaches this back end through gsScale4, gsFxOff and gsGlowPercent. */

/* --- measuring which kind of pass costs what (branch native-fx) -------------------------------------
   Every draw is one of: 1 into another buffer than the picture (the glow chain, the blur by depth, the haze, the
   shadow page), 2 onto the picture reading a buffer drawn before (an effect put back), 4 onto the picture through a
   vertex program (the fighters, the stage, 3D effects), 8 onto the picture from GS vertices (sprites: auras,
   flashes, rays, smoke, particles, the HUD). BT3_FX_SKIP=<bits>: those are left out
   (the picture is wrong: only for the time it takes). BT3_FX_STAT=<n>: every n frames, per kind and per buffer, the
   draws and the pixels of their scissors. */
static struct { double px[4]; unsigned draws[4]; unsigned fbp[64]; double fpx[64]; unsigned fdraws[64]; int nf; unsigned frames; } sFx;
static int fx_kind(const GsDraw *d) {
    uint32_t fbp = gsTargets[d->target].fbp;
    if (fbp != 0x000 && fbp != 0x070) {
        return 0;
    }
    if (d->tex_is_target) {
        return 1;
    }
    return d->vu ? 2 : 3;
}
static int fx_measure(const GsDraw *d) {
    static int skip = -1, stat = -1;
    int k;
    if (skip < 0) {
        skip = getenv("BT3_FX_SKIP") != NULL ? atoi(getenv("BT3_FX_SKIP")) : 0;
        stat = getenv("BT3_FX_STAT") != NULL ? atoi(getenv("BT3_FX_STAT")) : 0;
    }
    if (skip == 0 && stat == 0) {
        return 0;
    }
    k = fx_kind(d);
    if (stat) {
        double px = (double)d->scissor[2] * d->scissor[3];
        int i;
        sFx.px[k] += px;
        sFx.draws[k]++;
        if (k == 0) {
            for (i = 0; i < sFx.nf && sFx.fbp[i] != gsTargets[d->target].fbp; i++) {
            }
            if (i == sFx.nf && sFx.nf < 64) {
                sFx.fbp[sFx.nf++] = gsTargets[d->target].fbp;
            }
            if (i < 64) {
                sFx.fpx[i] += px;
                sFx.fdraws[i]++;
            }
        }
    }
    return (skip >> k) & 1;
}
static void fx_frame(void) {
    static const char *const names[4] = {"other buffers", "effects put back", "3D (vertex programs)", "sprites (GS vertices)"};
    int k;
    if (getenv("BT3_FX_STAT") == NULL || ++sFx.frames < (unsigned)atoi(getenv("BT3_FX_STAT"))) {
        return;
    }
    fprintf(stderr, "fx: frame %u, per frame over %u (scissor pixels in millions at this scale)\n", gGsFrame, sFx.frames);
    for (k = 0; k < 4; k++) {
        fprintf(stderr, "fx:   %-24s %7.1f draws %8.2f Mpx\n", names[k], sFx.draws[k] / (double)sFx.frames, sFx.px[k] / 1e6 / sFx.frames);
    }
    for (k = 0; k < sFx.nf; k++) {
        fprintf(stderr, "fx:     buffer %03x %7.1f draws %8.2f Mpx\n", sFx.fbp[k], sFx.fdraws[k] / (double)sFx.frames, sFx.fpx[k] / 1e6 / sFx.frames);
    }
    memset(&sFx, 0, sizeof(sFx));
}

/* BT3_LAG_LOG: when the graphics chip has finished a frame handed over ("lag G", after the frame's "lag S"): a thread
   of its own waits for each frame's fence in turn. Only with the log. */
static SDL_GPUFence *sLagFences[16];
static unsigned sLagHead, sLagTail;
static pthread_mutex_t sLagLock = PTHREAD_MUTEX_INITIALIZER;
static pthread_cond_t sLagWake = PTHREAD_COND_INITIALIZER;
static void *lag_waiter(void *unused) {
    extern void Port_LagMark(int what);
    (void)unused;
    for (;;) {
        SDL_GPUFence *f;
        pthread_mutex_lock(&sLagLock);
        while (sLagHead == sLagTail) {
            pthread_cond_wait(&sLagWake, &sLagLock);
        }
        f = sLagFences[sLagTail++ % 16];
        pthread_mutex_unlock(&sLagLock);
        if (f != NULL) {
            SDL_WaitForGPUFences(sDev, true, &f, 1);
            Port_LagMark('G');
            SDL_ReleaseGPUFence(sDev, f);
        }
    }
    return NULL;
}
static void lag_fence(SDL_GPUFence *f) {
    static int started;
    pthread_mutex_lock(&sLagLock);
    if (!started) {
        pthread_t t;
        started = 1;
        pthread_create(&t, NULL, lag_waiter, NULL);
    }
    if (sLagHead - sLagTail < 16) {
        sLagFences[sLagHead++ % 16] = f;
        pthread_cond_signal(&sLagWake);
    } else {
        SDL_ReleaseGPUFence(sDev, f); /* (the waiter is behind: this one is not timed) */
    }
    pthread_mutex_unlock(&sLagLock);
}

/* --- pipelines ---------------------------------------------------------------------------------- */

/* Where the keys of the pipelines the game has used are remembered between runs. Creating a pipeline takes the
   driver 2 to 10 ms (measured: 46 ms for the ten of the first stage frame), so the known ones are made at start.
   (bt3_pipelines2.txt since Dragon Rage 0.9.0: its keys' bits 25 to 28 mean what they mean now; the older file's
   25 and 26 meant other things.) */
static const char *pipeline_file(void) {
    return getenv("BT3_PIPELINES") != NULL ? getenv("BT3_PIPELINES") : "bt3_pipelines2.txt";
}

/* The blend state of a key made by gs_draw.c's blend_key (bits 0..8: enabled, k source, k destination, C). */
static void blend_from_key(uint32_t bkey, SDL_GPUColorTargetBlendState *b) {
    int k[2] = {(int)((bkey >> 1) & 7), (int)((bkey >> 4) & 7)}, C = (int)((bkey >> 7) & 3), i;
    SDL_GPUBlendFactor fc = C == 0 ? SDL_GPU_BLENDFACTOR_SRC_ALPHA : C == 1 ? SDL_GPU_BLENDFACTOR_DST_ALPHA : SDL_GPU_BLENDFACTOR_CONSTANT_COLOR;
    SDL_GPUBlendFactor fi = C == 0 ? SDL_GPU_BLENDFACTOR_ONE_MINUS_SRC_ALPHA : C == 1 ? SDL_GPU_BLENDFACTOR_ONE_MINUS_DST_ALPHA : SDL_GPU_BLENDFACTOR_ONE_MINUS_CONSTANT_COLOR;
    SDL_GPUBlendFactor f[2];

    SDL_zerop(b);
    if (!(bkey & 1)) {
        return;
    }
    for (i = 0; i < 2; i++) {
        f[i] = k[i] == 0 ? SDL_GPU_BLENDFACTOR_ZERO : k[i] == 1 || k[i] == 5 ? SDL_GPU_BLENDFACTOR_ONE : k[i] == 4 ? fi : fc;
    }
    if (bkey & (1u << 9)) {
        f[0] = SDL_GPU_BLENDFACTOR_ONE; /* (the shader scaled the source by its alpha: gs_draw.c, blend_key) */
    }
    b->enable_blend = true;
    b->src_color_blendfactor = f[0];
    b->dst_color_blendfactor = f[1];
    b->color_blend_op = k[0] == 3 ? SDL_GPU_BLENDOP_REVERSE_SUBTRACT : k[1] == 3 ? SDL_GPU_BLENDOP_SUBTRACT : SDL_GPU_BLENDOP_ADD;
    b->src_alpha_blendfactor = SDL_GPU_BLENDFACTOR_ONE; /* the frame buffer keeps the source alpha */
    b->dst_alpha_blendfactor = SDL_GPU_BLENDFACTOR_ZERO;
    b->alpha_blend_op = SDL_GPU_BLENDOP_ADD;
}

/* Creates the pipeline of a key (everything a pipeline depends on is in the key):
   bits 0..9 blend, 10..11 depth test, 12 depth write, 13..14 topology, 16..19 colour write mask,
   20..21 vertices: 0 GS vertices, 1 program 0, 2 program 4, 3 program 6, 23 gs.frag without its depth output,
   24 the flat-shadow stencil test, 25 gswb.frag, 26 the alpha byte left alone (aux_plan), 27 gs.frag without its
   discards, 28 for a render pass without the depth buffer (vk_frame_end: pipe_depthless). */
static int pipeline_create(uint32_t key, int remember) {
    int ztst = (int)((key >> 10) & 3), zwrite = (int)((key >> 12) & 1), topo = (int)((key >> 13) & 3), vu = (int)((key >> 20) & 3);
    int fx = (int)((key >> 22) & 1); /* a full-screen table pass (dclut.frag): no vertices, no depth attachment */
    uint32_t wmask = (key >> 16) & 15;
    SDL_GPUColorTargetDescription cds[2];
    SDL_GPUGraphicsPipelineCreateInfo ci;
    SDL_GPUVertexBufferDescription vb;
    SDL_GPUVertexAttribute at[3];
    uint64_t t0;

    if (sPipeCount == MAX_PIPES) {
        return 0;
    }
    SDL_zero(ci);
    SDL_zero(vb);
    SDL_zero(at);
    SDL_zero(cds);
    cds[0].format = SDL_GPU_TEXTUREFORMAT_R8G8B8A8_UNORM;
    blend_from_key(key & 0x3FF, &cds[0].blend_state);
    cds[0].blend_state.color_write_mask = (SDL_GPUColorComponentFlags)wmask;
    cds[0].blend_state.enable_color_write_mask = true;
    vb.slot = 0;
    vb.pitch = sizeof(Vtx);
    vb.input_rate = SDL_GPU_VERTEXINPUTRATE_VERTEX;
    at[0].location = 0; at[0].format = SDL_GPU_VERTEXELEMENTFORMAT_FLOAT3; at[0].offset = 0;
    at[1].location = 1; at[1].format = SDL_GPU_VERTEXELEMENTFORMAT_UBYTE4_NORM; at[1].offset = 12;
    at[2].location = 2; at[2].format = SDL_GPU_VERTEXELEMENTFORMAT_FLOAT3; at[2].offset = 16;
    if (vu) { /* the vertex program's own vertices: three float quadwords */
        vb.pitch = 48;
        at[0].format = SDL_GPU_VERTEXELEMENTFORMAT_FLOAT4; at[0].offset = 0;
        at[1].format = SDL_GPU_VERTEXELEMENTFORMAT_FLOAT4; at[1].offset = 16;
        at[2].format = SDL_GPU_VERTEXELEMENTFORMAT_FLOAT4; at[2].offset = 32;
    }
    ci.vertex_shader = vu == 3 ? sVu6Vs : vu == 2 ? sVu4Vs : vu ? sVu0Vs : sVs;
    {   /* bit 23: without the depth output (gsnz.frag); bit 25: the glow chain's sampling (gswb.frag, no depth output
           either); bit 27: without the discards; bit 30: Passada 2 specialized FP16 fast-path (gsfast.frag) */
        int nz = (int)((key >> 23) & 1), nd = (int)((key >> 27) & 1);
        SDL_GPUShader *fs = nz ? sFsNz : sFs, *fsNd = nz ? sFsNzNd : sFsNd;
        ci.fragment_shader = ((key >> 30) & 1) && sFsFast != NULL ? sFsFast : (key >> 25) & 1 ? sFsWb : nd && fsNd != NULL ? fsNd : fs;
    }
    ci.vertex_input_state.vertex_buffer_descriptions = &vb;
    ci.vertex_input_state.num_vertex_buffers = 1;
    ci.vertex_input_state.vertex_attributes = at;
    ci.vertex_input_state.num_vertex_attributes = 3;
    ci.primitive_type = topo == 0 ? SDL_GPU_PRIMITIVETYPE_TRIANGLELIST : topo == 1 ? SDL_GPU_PRIMITIVETYPE_LINELIST : SDL_GPU_PRIMITIVETYPE_POINTLIST;
    ci.rasterizer_state.fill_mode = SDL_GPU_FILLMODE_FILL;
    ci.rasterizer_state.cull_mode = SDL_GPU_CULLMODE_NONE;
    ci.rasterizer_state.enable_depth_clip = sGpuLite; /* (no depth clamping on such a device) */
    ci.depth_stencil_state.enable_depth_test = true;
    ci.depth_stencil_state.enable_depth_write = zwrite;
    ci.depth_stencil_state.compare_op = ztst == 0 ? SDL_GPU_COMPAREOP_NEVER : ztst == 1 ? SDL_GPU_COMPAREOP_ALWAYS :
                                        ztst == 2 ? SDL_GPU_COMPAREOP_GREATER_OR_EQUAL : SDL_GPU_COMPAREOP_GREATER;
    if (key & (1u << 24)) {
        SDL_GPUStencilOpState op;
        SDL_zero(op);
        op.fail_op = SDL_GPU_STENCILOP_KEEP;
        op.depth_fail_op = SDL_GPU_STENCILOP_KEEP;
        /* each run of flat shadows has a reference of its own (vk_frame_end): a pixel takes it the first time and
           blocks the run's later triangles, and the run after it needs no cleared stencil (no new render pass) */
        op.pass_op = SDL_GPU_STENCILOP_REPLACE;
        op.compare_op = SDL_GPU_COMPAREOP_NOT_EQUAL;
        ci.depth_stencil_state.front_stencil_state = op;
        ci.depth_stencil_state.back_stencil_state = op;
        ci.depth_stencil_state.compare_mask = 0xff;
        ci.depth_stencil_state.write_mask = 0xff;
        ci.depth_stencil_state.enable_stencil_test = true;
    }
    /* the exact alpha byte: never blended, written whenever the frame's alpha is writable (omitted when key bit 29 is set) */
    cds[1].format = SDL_GPU_TEXTUREFORMAT_R8_UNORM;
    cds[1].blend_state.color_write_mask = (wmask & SDL_GPU_COLORCOMPONENT_A) && !(key & (1u << 26)) ? SDL_GPU_COLORCOMPONENT_R : 0;
    cds[1].blend_state.enable_color_write_mask = true;
    ci.target_info.color_target_descriptions = cds;
    ci.target_info.num_color_targets = (key & (1u << 29)) ? 1 : 2;
    ci.target_info.depth_stencil_format = sDepthFormat;
    ci.target_info.has_depth_stencil_target = true;
    if (key & (1u << 28)) {
        ci.depth_stencil_state.enable_depth_test = false;
        ci.depth_stencil_state.enable_depth_write = false;
        ci.depth_stencil_state.enable_stencil_test = false;
        ci.target_info.has_depth_stencil_target = false;
    }
    if (key & (1u << 31)) { /* native swapchain UI/HUD overlay (bit 31: swapchain format; bit 29: 1 vs 2 targets) */
        cds[0].format = SDL_GetGPUSwapchainTextureFormat(sDev, sWindow);
        cds[0].blend_state.color_write_mask = (SDL_GPUColorComponentFlags)(wmask & ~(uint32_t)SDL_GPU_COLORCOMPONENT_A);
    }
    if (fx) {
        ci.vertex_shader = sFxVs;
        ci.fragment_shader = sDclutFs;
        ci.vertex_input_state.num_vertex_buffers = 0;
        ci.vertex_input_state.num_vertex_attributes = 0;
        ci.primitive_type = SDL_GPU_PRIMITIVETYPE_TRIANGLELIST;
        ci.depth_stencil_state.enable_depth_test = false;
        ci.depth_stencil_state.enable_depth_write = false;
        ci.target_info.has_depth_stencil_target = false;
    }
    sPipes[sPipeCount].key = key;
    t0 = gpu_now();
    sPipes[sPipeCount].p = SDL_CreateGPUGraphicsPipeline(sDev, &ci);
    gGpuPipeNs += gpu_now() - t0;
    {
        extern uint64_t gDrawPipeNs;
        gDrawPipeNs += gpu_now() - t0;
    }
    if (sPipes[sPipeCount].p == NULL) {
        fprintf(stderr, "bt3: pipeline %08x: %s\n", key, SDL_GetError());
        /* Kept with no pipeline, and its draws left out (vk_frame_end): index 0 in its place was another pipeline,
           of another vertex layout, or none at all when nothing had been made yet (PowerVR BXM-8-256, 1.1.0: the
           driver refused three pipelines and BT4 crashed binding NULL on every start), and a key not kept was asked
           of the driver again for every draw that wanted it (BT3 on the same GPU: the fight at 25%). */
        return sPipeCount++;
    }
    if (remember) { /* first seen in this run: known from the next start on */
        FILE *f = fopen(pipeline_file(), "a");
        if (f != NULL) {
            fprintf(f, "%08x\n", key);
            fclose(f);
        }
        gGpuNewPipes++;
    }
    return sPipeCount++;
}

/* Creates every pipeline an earlier run used, plus a safe warm-up set of common Passada 2 keys. */
static void pipelines_preload(void) {
    /* Curated common 2D UI, 3D gsnz, and Passada 2 gsfast (bit 30) keys so first-run fights avoid mid-frame hitches. */
    static const uint32_t kWarmupKeys[] = {
        0x48901400u, /* 3D VU0 opaque, depth write + GEQUAL, gsfast (bit 30) */
        0x48901401u, /* 3D VU0 alpha-blended, depth write + GEQUAL, gsfast */
        0x48A01400u, /* 3D VU4 opaque, gsfast */
        0x48B01400u, /* 3D VU6 opaque, gsfast */
        0x08901400u, /* 3D VU0 gsnz opaque */
        0x08800400u, /* 2D GS opaque gsnz */
        0x18800400u, /* 2D GS opaque depthless */
        0x38800400u, /* 2D GS opaque depthless + noAux */
    };
    FILE *f = fopen(pipeline_file(), "r");
    unsigned key;
    int i, n = 0, nw = 0;
    uint64_t t0 = gpu_now();

    if (f != NULL) {
        while (fscanf(f, "%x", &key) == 1) {
            if (!sShadowStencil) { key &= ~(1u << 24); }
            for (i = 0; i < sPipeCount && sPipes[i].key != key; i++) {
            }
            if (i == sPipeCount && (key & ~0x7FFF7FFFu) == 0) {
                pipeline_create(key, 0);
                n++;
            }
        }
        fclose(f);
    }
    for (size_t w = 0; w < sizeof(kWarmupKeys) / sizeof(kWarmupKeys[0]); w++) {
        key = kWarmupKeys[w];
        if (!sShadowStencil) { key &= ~(1u << 24); }
        for (i = 0; i < sPipeCount && sPipes[i].key != key; i++) {
        }
        if (i == sPipeCount && (key & ~0x7FFF7FFFu) == 0) {
            pipeline_create(key, 0);
            nw++;
        }
    }
    fprintf(stderr, "bt3: %d pipelines of earlier runs (+%d warmup) created in %.0f ms (%s)\n",
            n, nw, (double)(gpu_now() - t0) / 1e6, pipeline_file());
}

/* The pipeline of a key gs_draw.c derived from GS state: cached here, created on first sight. */
static int pipe_get(uint32_t key) {
    int i;
    if (!sShadowStencil) { key &= ~(1u << 24); }
    for (i = 0; i < sPipeCount; i++) {
        if (sPipes[i].key == key) {
            return i;
        }
    }
    return pipeline_create(key, 1);
}

/* The same pipeline for a render pass without the depth buffer (bit 28): the passes whose draws neither test nor
   write depth (most of a fight's passes: the effects' work buffers and the 2D) then neither load nor store it. */
static int sDepthlessOf[MAX_PIPES]; /* pipeline index + 1 of the variant, 0 not made yet */
static int pipe_depthless(int i) {
    if (sDepthlessOf[i] == 0) {
        uint32_t want = sPipes[i].key | (1u << 28);
        int v = pipe_get(want);
        /* (none made, the table full: index 0 comes back, another pipeline; the depth's own one is still wrong for
           the pass, so this is only a guard against binding an unrelated one) */
        sDepthlessOf[i] = v >= 0 && sPipes[v].key == want && sPipes[v].p != NULL ? v + 1 : i + 1;
    }
    return sDepthlessOf[i] - 1;
}

/* The same pipeline for a render pass without the R8 aux color attachment (bit 29): passes whose draws never write
   aux (or whose aux bytes are never read again per aux_plan) skip loading and storing sTgAux on tile-based GPUs. */
static int sNoAuxTargetOf[MAX_PIPES];
static int pipe_no_aux_target(int i) {
    if (sNoAuxTargetOf[i] == 0) {
        uint32_t want = (sPipes[i].key & ~(1u << 26)) | (1u << 29);
        int v = pipe_get(want);
        sNoAuxTargetOf[i] = v >= 0 && sPipes[v].key == want && sPipes[v].p != NULL ? v + 1 : i + 1;
    }
    return sNoAuxTargetOf[i] - 1;
}

/* Native-resolution swapchain UI/HUD overlay pipelines (bit 31 = swapchain target 0 format, bit 28 = no depth,
   bit 29 = 1 target when no DATE aux is needed, or 2 targets {swap, sOvlAux} when battle HUD uses TEST.DATE). */
static int sOverlayOf[MAX_PIPES];
static int sOverlayAuxOf[MAX_PIPES];
static SDL_GPUTexture *sOvlAux, *sOvlDateCopy;
static Uint32 sOvlW, sOvlH;
#define MAX_RET_OVL 4096
static GsDraw sRetOvlDraws[MAX_RET_OVL];
static uint32_t sRetOvlCount, sRetOvlFitV;
static int sRetOvlTarget = -1, sRetOvlScale4 = 4, sRetOvlHasDate = 0;

static uint32_t vk_pipe_key(int p) {
    return p >= 0 && p < sPipeCount ? sPipes[p].key : 0u;
}

static void ovl_ret_clear(void) {
    sRetOvlCount = 0;
    sRetOvlTarget = -1;
}

static void ovl_aux_drop(void) {
    if (sDev != NULL) {
        if (sOvlAux != NULL) { SDL_ReleaseGPUTexture(sDev, sOvlAux); sOvlAux = NULL; }
        if (sOvlDateCopy != NULL) { SDL_ReleaseGPUTexture(sDev, sOvlDateCopy); sOvlDateCopy = NULL; }
    }
    sOvlW = sOvlH = 0;
    sRetOvlCount = 0;
    sRetOvlTarget = -1;
}

static int ovl_aux_ensure(Uint32 sw, Uint32 sh) {
    SDL_GPUTextureCreateInfo ci;
    if (sDev == NULL || sw == 0 || sh == 0) {
        return 0;
    }
    if (sOvlAux != NULL && sOvlDateCopy != NULL && sOvlW == sw && sOvlH == sh) {
        return 1;
    }
    if (sOvlAux != NULL) { SDL_ReleaseGPUTexture(sDev, sOvlAux); sOvlAux = NULL; }
    if (sOvlDateCopy != NULL) { SDL_ReleaseGPUTexture(sDev, sOvlDateCopy); sOvlDateCopy = NULL; }
    SDL_zero(ci);
    ci.type = SDL_GPU_TEXTURETYPE_2D;
    ci.format = SDL_GPU_TEXTUREFORMAT_R8_UNORM;
    ci.usage = SDL_GPU_TEXTUREUSAGE_COLOR_TARGET | SDL_GPU_TEXTUREUSAGE_SAMPLER;
    ci.width = sw;
    ci.height = sh;
    ci.layer_count_or_depth = 1;
    ci.num_levels = 1;
    sOvlAux = SDL_CreateGPUTexture(sDev, &ci);
    sOvlDateCopy = SDL_CreateGPUTexture(sDev, &ci);
    if (sOvlAux == NULL || sOvlDateCopy == NULL) {
        if (sOvlAux != NULL) { SDL_ReleaseGPUTexture(sDev, sOvlAux); sOvlAux = NULL; }
        if (sOvlDateCopy != NULL) { SDL_ReleaseGPUTexture(sDev, sOvlDateCopy); sOvlDateCopy = NULL; }
        sOvlW = sOvlH = 0;
        return 0;
    }
    sOvlW = sw;
    sOvlH = sh;
    return 1;
}

static int pipe_overlay(int i, int withAux) {
    int *cache = withAux ? sOverlayAuxOf : sOverlayOf;
    if (i < 0 || i >= MAX_PIPES || i >= sPipeCount) {
        return -1;
    }
    if (cache[i] == 0) {
        uint32_t want = (sPipes[i].key & ~((1u << 24) | (1u << 26) | (1u << 29))) | (1u << 28) | (1u << 31);
        int v;
        if (!withAux) {
            want |= (1u << 29);
        }
        for (v = 0; v < sPipeCount && sPipes[v].key != want; v++) {
        }
        if (v == sPipeCount) {
            v = pipeline_create(want, 0);
        }
        cache[i] = v >= 0 && v < sPipeCount && sPipes[v].key == want && sPipes[v].p != NULL ? v + 1 : -1;
    }
    return cache[i];
}

static int overlay_draw(uint32_t n, int target, int withAux) {
    const GsDraw *d = &gsDraws[n];
    if (target < 0 || d->vu || d->target != target || !GsDraw_InOverlay(n)) {
        return 0;
    }
    if (d->native == 5) {
        return 1;
    }
    if (d->native != 0) {
        return 0;
    }
    return pipe_overlay(d->pipeline, withAux) > 0;
}

static void overlay_replay_ret(SDL_GPUCommandBuffer *cmd, SDL_GPUTexture *swap, Uint32 sw, Uint32 sh, int best) {
    SDL_GPURenderPass *pass = NULL;
    SDL_GPUTexture *lastTex = NULL;
    int lastPipe = -1, lastSampler = -1;
    float lastBlend = -1.0f;
    float recScale, kx, ky;
    int useAux, auxCleared = 0;
    uint32_t n;

    if (best < 0 || sRetOvlCount == 0 || sRetOvlTarget != best || sVbuf == NULL || gUiPresentW <= 0 || gUiPresentH <= 0) {
        return;
    }
    recScale = (float)sRetOvlScale4 * 0.25f;
    if (recScale < 0.25f) { recScale = 1.0f; }
    kx = (float)gUiPresentW / 512.0f;
    ky = (float)gUiPresentH / 448.0f;
    useAux = sRetOvlHasDate && ovl_aux_ensure(sw, sh);

    for (n = 0; n < sRetOvlCount; n++) {
        const GsDraw *d = &sRetOvlDraws[n];
        struct { int32_t mode[4]; float misc[4]; float rect[4]; float orig[4]; float extra[4]; } fu;
        SDL_FColor bc;
        SDL_Rect r;
        float x0, y0, x1, y1;
        int pi;

        if (d->native == 5) {
            SDL_GPUCopyPass *cp;
            SDL_GPUTextureLocation from, to;
            Uint32 cx = (Uint32)(gUiPresentX < 0 ? 0 : gUiPresentX);
            Uint32 cy = (Uint32)(gUiPresentY < 0 ? 0 : gUiPresentY);
            Uint32 cw = (Uint32)gUiPresentW, ch = (Uint32)gUiPresentH;
            if (!useAux || !auxCleared) {
                continue;
            }
            if (cx >= sw || cy >= sh) { continue; }
            if (cx + cw > sw) { cw = sw - cx; }
            if (cy + ch > sh) { ch = sh - cy; }
            if (cw == 0 || ch == 0) { continue; }
            if (pass != NULL) {
                SDL_EndGPURenderPass(pass);
                pass = NULL;
                lastPipe = lastSampler = -1;
                lastTex = NULL;
                lastBlend = -1.0f;
            }
            cp = SDL_BeginGPUCopyPass(cmd);
            SDL_zero(from);
            SDL_zero(to);
            from.texture = sOvlAux;
            to.texture = sOvlDateCopy;
            from.x = to.x = cx;
            from.y = to.y = cy;
            SDL_CopyGPUTextureToTexture(cp, &from, &to, cw, ch, 1, false);
            SDL_EndGPUCopyPass(cp);
            continue;
        }
        if (d->first + d->count > sRetOvlFitV) {
            continue;
        }
        pi = pipe_overlay(d->pipeline, useAux) - 1;
        if (pi < 0 || pi >= sPipeCount || sPipes[pi].p == NULL) {
            continue;
        }
        if (pass == NULL) {
            SDL_GPUColorTargetInfo cts[2];
            SDL_GPUViewport vp;
            SDL_GPUBufferBinding vb;
            SDL_zero(cts);
            cts[0].texture = swap;
            cts[0].load_op = SDL_GPU_LOADOP_LOAD;
            cts[0].store_op = SDL_GPU_STOREOP_STORE;
            if (useAux) {
                cts[1].texture = sOvlAux;
                cts[1].load_op = auxCleared ? SDL_GPU_LOADOP_LOAD : SDL_GPU_LOADOP_CLEAR;
                cts[1].store_op = SDL_GPU_STOREOP_STORE;
                auxCleared = 1;
            }
            pass = SDL_BeginGPURenderPass(cmd, cts, useAux ? 2 : 1, NULL);
            sPassN++;
            vp.x = (float)gUiPresentX;
            vp.y = (float)gUiPresentY;
            vp.w = 1024.0f * kx;
            vp.h = 1024.0f * ky;
            vp.min_depth = 0.0f;
            vp.max_depth = 1.0f;
            SDL_SetGPUViewport(pass, &vp);
            vb.buffer = sVbuf;
            vb.offset = 0;
            SDL_BindGPUVertexBuffers(pass, 0, &vb, 1);
            lastPipe = lastSampler = -1;
            lastTex = NULL;
            lastBlend = -1.0f;
        }
        if (pi != lastPipe) {
            SDL_BindGPUGraphicsPipeline(pass, sPipes[pi].p);
            lastPipe = pi;
        }
        if ((SDL_GPUTexture *)(uintptr_t)d->tex != lastTex || (int)d->sampler != lastSampler) {
            SDL_GPUTextureSamplerBinding two[2];
            lastTex = (SDL_GPUTexture *)(uintptr_t)d->tex;
            lastSampler = (int)d->sampler;
            two[0].texture = lastTex;
            two[0].sampler = sSamplers[d->sampler];
            two[1].texture = useAux ? sOvlDateCopy : sDateCopy;
            two[1].sampler = sSamplers[6];
            SDL_BindGPUFragmentSamplers(pass, 0, two, 2);
        }
        memset(&fu, 0, sizeof(fu));
        memcpy(fu.mode, d->mode, sizeof(fu.mode));
        memcpy(fu.misc, d->misc, sizeof(fu.misc));
        memcpy(fu.rect, d->rect, sizeof(fu.rect));
        memcpy(fu.orig, d->orig, sizeof(fu.orig));
        if (fu.misc[3] != 0.0f) {
            fu.misc[3] = (fu.misc[3] > 0.0f ? 1.0f : -1.0f) * kx;
        }
        fu.extra[0] = gsZMax;
        fu.extra[1] = (sPipes[d->pipeline].key & (1u << 9)) ? 1.0f : 0.0f;
        SDL_PushGPUFragmentUniformData(cmd, 0, &fu, sizeof(fu));
        if (d->blendc != lastBlend) {
            bc.r = bc.g = bc.b = bc.a = d->blendc;
            SDL_SetGPUBlendConstants(pass, bc);
            lastBlend = d->blendc;
        }
        x0 = (float)gUiPresentX + (float)d->scissor[0] / recScale * kx;
        y0 = (float)gUiPresentY + (float)d->scissor[1] / recScale * ky;
        x1 = (float)gUiPresentX + (float)(d->scissor[0] + d->scissor[2]) / recScale * kx;
        y1 = (float)gUiPresentY + (float)(d->scissor[1] + d->scissor[3]) / recScale * ky;
        if (x0 < (float)gUiPresentX) x0 = (float)gUiPresentX;
        if (y0 < (float)gUiPresentY) y0 = (float)gUiPresentY;
        if (x1 > (float)(gUiPresentX + gUiPresentW)) x1 = (float)(gUiPresentX + gUiPresentW);
        if (y1 > (float)(gUiPresentY + gUiPresentH)) y1 = (float)(gUiPresentY + gUiPresentH);
        if (x1 > (float)sw) x1 = (float)sw;
        if (y1 > (float)sh) y1 = (float)sh;
        if (x1 <= x0 || y1 <= y0) {
            continue;
        }
        r.x = (int)x0;
        r.y = (int)y0;
        r.w = (int)(x1 + 0.999f) - r.x;
        r.h = (int)(y1 + 0.999f) - r.y;
        SDL_SetGPUScissor(pass, &r);
        SDL_DrawGPUPrimitives(pass, d->count, 1, d->first, 0);
    }
    if (pass != NULL) {
        SDL_EndGPURenderPass(pass);
    }
}

/* How a finished picture reaches the display. on = 0: without waiting for it (MAILBOX: no tearing, no wait; else
   IMMEDIATE); on = 1: at its refresh (VSYNC, the settings window's "V-sync"). */
static int sVsyncPending = -1; /* asked for from the settings window: -1 nothing, else 0 / 1 */

static void vsync_apply(int on);

/* From the settings window, which is drawn inside a frame: the swapchain's picture of that frame is already taken,
   and changing how it presents then made the driver crash in the window's own drawing (found by the user: ticking
   "V-sync" closed the game). Kept until the next frame starts (frame_end, before anything of it is acquired). */
void GsGpu_Vsync(int on) {
    sVsyncPending = on != 0;
}

static void vsync_apply(int on) {
    SDL_GPUPresentMode mode = SDL_GPU_PRESENTMODE_VSYNC;
    if (sDev == NULL || sWindow == NULL) {
        return;
    }
    SDL_WaitForGPUIdle(sDev); /* (nothing of an earlier frame still on its way to the old swapchain) */
    if (!on && SDL_WindowSupportsGPUPresentMode(sDev, sWindow, SDL_GPU_PRESENTMODE_MAILBOX)) {
        mode = SDL_GPU_PRESENTMODE_MAILBOX;
    } else if (!on && SDL_WindowSupportsGPUPresentMode(sDev, sWindow, SDL_GPU_PRESENTMODE_IMMEDIATE)) {
        mode = SDL_GPU_PRESENTMODE_IMMEDIATE;
    }
    SDL_SetGPUSwapchainParameters(sDev, sWindow, SDL_GPU_SWAPCHAINCOMPOSITION_SDR, mode);
    fprintf(stderr, "bt3: present mode %s\n", mode == SDL_GPU_PRESENTMODE_MAILBOX ? "mailbox" : mode == SDL_GPU_PRESENTMODE_IMMEDIATE ? "immediate" : "vsync");
}

/* --- init --------------------------------------------------------------------------------------- */

/* The present mode: 0 automatic (mailbox where the device has it, else immediate, else vsync), 1 vsync / FIFO,
   2 mailbox, 3 immediate; a chosen one the device does not offer falls back to the automatic choice. BT3_PRESENT
   (testing: vsync, mailbox or immediate) wins over the setting. */
static int sPresentNow = -1, sPresentWant = -1;
static SDL_GPUPresentMode present_pick(int want) {
    SDL_GPUPresentMode mode = SDL_GPU_PRESENTMODE_VSYNC;
    if (SDL_WindowSupportsGPUPresentMode(sDev, sWindow, SDL_GPU_PRESENTMODE_MAILBOX)) {
        mode = SDL_GPU_PRESENTMODE_MAILBOX;
    } else if (SDL_WindowSupportsGPUPresentMode(sDev, sWindow, SDL_GPU_PRESENTMODE_IMMEDIATE)) {
        mode = SDL_GPU_PRESENTMODE_IMMEDIATE;
    }
    if (want >= 1 && want <= 3) {
        SDL_GPUPresentMode w = want == 1 ? SDL_GPU_PRESENTMODE_VSYNC : want == 2 ? SDL_GPU_PRESENTMODE_MAILBOX : SDL_GPU_PRESENTMODE_IMMEDIATE;
        if (SDL_WindowSupportsGPUPresentMode(sDev, sWindow, w)) {
            mode = w;
        } else {
            fprintf(stderr, "bt3: present mode %d is not offered by this device; the automatic choice is used\n", want);
        }
    }
    if (getenv("BT3_PRESENT") != NULL) {
        const char *m = getenv("BT3_PRESENT");
        SDL_GPUPresentMode e = m[0] == 'm' ? SDL_GPU_PRESENTMODE_MAILBOX : m[0] == 'i' ? SDL_GPU_PRESENTMODE_IMMEDIATE : SDL_GPU_PRESENTMODE_VSYNC;
        if (SDL_WindowSupportsGPUPresentMode(sDev, sWindow, e)) {
            mode = e;
        }
    }
    return mode;
}
/* The settings window's choice: kept for the next start, and applied between two frames (present_apply). */
int GsGpu_PresentGet(void) { return sPresentWant >= 0 ? sPresentWant : Port_Setting("present", 0); }
void GsGpu_PresentSet(int want) {
    sPresentWant = want < 0 || want > 3 ? 0 : want;
    Port_SettingSave("present", sPresentWant);
}
static void present_apply(void) {
    if (sDev != NULL && sWindow != NULL && sPresentWant >= 0 && sPresentWant != sPresentNow) {
        SDL_GPUPresentMode mode = present_pick(sPresentWant);
        sPresentNow = sPresentWant;
        SDL_SetGPUSwapchainParameters(sDev, sWindow, SDL_GPU_SWAPCHAINCOMPOSITION_SDR, mode);
        fprintf(stderr, "bt3: present mode %s (changed in the settings)\n", mode == SDL_GPU_PRESENTMODE_MAILBOX ? "mailbox" : mode == SDL_GPU_PRESENTMODE_IMMEDIATE ? "immediate" : "vsync");
    }
}

#ifdef __ANDROID__
/* Android takes the window's surface away when the app goes to the background and gives a new one when it comes back.
   The Vulkan surface and swapchain made for the old one then show nothing (a black screen on return; the log has
   "queueBuffer failed" as the old surface goes). So the window is handed back to SDL when the app leaves and claimed
   again, with a surface made for the new one, when it returns (SDL sends the foreground event only once the new
   surface is there). Nothing is drawn in between. */
static int sWindowGone, sWindowBack;
static void window_away(void) {
    if (!sWindowGone && sDev != NULL && sWindow != NULL) {
        SDL_WaitForGPUIdle(sDev);
        SDL_ReleaseWindowFromGPUDevice(sDev, sWindow);
        sWindowGone = 1;
        sWindowBack = 0;
        fprintf(stderr, "bt3: the app went to the background: the window's surface is let go\n");
    }
}
/* 1 = the window can be drawn to (claimed again first, after a return from the background) */
static int window_ready(void) {
    static int failed;
    if (!sWindowGone) {
        return 1;
    }
    if (!sWindowBack) {
        return 0;
    }
    if (SDL_ClaimWindowForGPUDevice(sDev, sWindow)) {
        int want = GsGpu_PresentGet();
        sWindowGone = sWindowBack = 0;
        failed = 0;
        SDL_SetGPUSwapchainParameters(sDev, sWindow, SDL_GPU_SWAPCHAINCOMPOSITION_SDR, present_pick(want));
        sPresentNow = want;
        fprintf(stderr, "bt3: back from the background: the window has a new surface\n");
        return 1;
    }
    if (failed++ % 60 == 0) {
        fprintf(stderr, "bt3: back from the background, but the window cannot be claimed yet: %s\n", SDL_GetError());
    }
    return 0;
}
#else
#define window_ready() 1
#endif

/* Failure before UI setup must leave no device/window or queued upload behind,
   so fallback to OpenGL ES starts cleanly (Android allows only one active window). */
static void init_failed(void) {
    int i;
    sVbufCap = sVuVbufCap = sVuIbufCap = 0;
    for (i = 0; i < sPendingCount; i++) { free(sPending[i].px); }
    sPendingCount = 0;
    if (sDev) {
#define DROP(fn, value) do { if (value) { fn(sDev, value); value = NULL; } } while (0)
        for (i = 0; i < sPipeCount; i++) { DROP(SDL_ReleaseGPUGraphicsPipeline, sPipes[i].p); sPipes[i].key = 0; }
        sPipeCount = 0;
        memset(sDepthlessOf, 0, sizeof(sDepthlessOf));
        memset(sNoAuxTargetOf, 0, sizeof(sNoAuxTargetOf));
        memset(sOverlayOf, 0, sizeof(sOverlayOf));
        memset(sOverlayAuxOf, 0, sizeof(sOverlayAuxOf));
        ovl_aux_drop();
        DROP(SDL_ReleaseGPUGraphicsPipeline, sOutlinePipe);
        DROP(SDL_ReleaseGPUGraphicsPipeline, sKeyPipe);
        DROP(SDL_ReleaseGPUGraphicsPipeline, sGradePipe);
        DROP(SDL_ReleaseGPUGraphicsPipeline, sAvgPipe);
        DROP(SDL_ReleaseGPUSampler, sGradeSampler);
        DROP(SDL_ReleaseGPUTexture, sBalance);
        DROP(SDL_ReleaseGPUTexture, sSmallAvg);
        DROP(SDL_ReleaseGPUShader, sVs); DROP(SDL_ReleaseGPUShader, sFs);
        DROP(SDL_ReleaseGPUShader, sFsNz); DROP(SDL_ReleaseGPUShader, sFsWb);
        DROP(SDL_ReleaseGPUShader, sFsNd); DROP(SDL_ReleaseGPUShader, sFsNzNd); DROP(SDL_ReleaseGPUShader, sFsFast);
        DROP(SDL_ReleaseGPUShader, sVu0Vs); DROP(SDL_ReleaseGPUShader, sVu4Vs); DROP(SDL_ReleaseGPUShader, sVu6Vs);
        DROP(SDL_ReleaseGPUShader, sFxVs); DROP(SDL_ReleaseGPUShader, sDclutFs);
        DROP(SDL_ReleaseGPUBuffer, sVbuf); DROP(SDL_ReleaseGPUBuffer, sVuVbuf); DROP(SDL_ReleaseGPUBuffer, sVuIbuf);
        DROP(SDL_ReleaseGPUTransferBuffer, sVxfer); DROP(SDL_ReleaseGPUTransferBuffer, sVuXfer); DROP(SDL_ReleaseGPUTransferBuffer, sVuIXfer);
        DROP(SDL_ReleaseGPUTexture, sWhite); DROP(SDL_ReleaseGPUTexture, sAuxCopy); DROP(SDL_ReleaseGPUTexture, sDateCopy);
        for (i = 0; i < 16; i++) { DROP(SDL_ReleaseGPUSampler, sSamplers[i]); }
#undef DROP
        if (sWindow) { SDL_ReleaseWindowFromGPUDevice(sDev, sWindow); }
        SDL_DestroyGPUDevice(sDev); sDev = NULL;
    }
    if (sWindow) { SDL_DestroyWindow(sWindow); sWindow = NULL; }
}

static int vk_init(void) {
    SDL_GPUBufferCreateInfo bi;
    SDL_GPUTransferBufferCreateInfo ti;
    static uint32_t white = 0xFFFFFFFFu;
    const char *gpuName = NULL;
    int i;

    if (getenv("BT3_GPU_BIG_TARGETS") != NULL) {
        sTW = sTH = 1024;
    }
    gsTargetW = sTW;
    gsTargetH = sTH;

    if (!SDL_Init(SDL_INIT_VIDEO)) {
        fprintf(stderr, "bt3: SDL_Init: %s\n", SDL_GetError());
        return 0;
    }
    {   /* SDL's Vulkan device asks for features some GPUs lack (Mali: depthClamp, drawIndirectFirstInstance, ...);
           without them, the same device with those features off (depth clipping instead of clamping) */
        SDL_PropertiesID props = SDL_CreateProperties();
        SDL_SetBooleanProperty(props, SDL_PROP_GPU_DEVICE_CREATE_SHADERS_SPIRV_BOOLEAN, true);
        SDL_SetBooleanProperty(props, SDL_PROP_GPU_DEVICE_CREATE_DEBUGMODE_BOOLEAN, getenv("BT3_GPU_DEBUG") != NULL);
        sDev = getenv("BT3_GPU_LITE") != NULL ? NULL : SDL_CreateGPUDeviceWithProperties(props);
        if (sDev == NULL) {
            fprintf(stderr, "bt3: Vulkan device with all features: %s; trying without the optional ones\n", SDL_GetError());
            SDL_SetBooleanProperty(props, SDL_PROP_GPU_DEVICE_CREATE_FEATURE_CLIP_DISTANCE_BOOLEAN, false);
            SDL_SetBooleanProperty(props, SDL_PROP_GPU_DEVICE_CREATE_FEATURE_DEPTH_CLAMPING_BOOLEAN, false);
            SDL_SetBooleanProperty(props, SDL_PROP_GPU_DEVICE_CREATE_FEATURE_INDIRECT_DRAW_FIRST_INSTANCE_BOOLEAN, false);
            SDL_SetBooleanProperty(props, SDL_PROP_GPU_DEVICE_CREATE_FEATURE_ANISOTROPY_BOOLEAN, false);
            sDev = SDL_CreateGPUDeviceWithProperties(props);
            sGpuLite = sDev != NULL;
            if (sDev == NULL) {
                fprintf(stderr, "bt3: Vulkan device without them: %s\n", SDL_GetError());
            }
        }
        SDL_DestroyProperties(props);
    }
    {   /* The flat shadows' stencil (depth D32S8 instead of D32, since 0.6.0). Setting "shadow_stencil": 0 automatic,
           1 on, 2 off (depth alone, as before 0.6.0: overlapping parts of a flat shadow may show darker);
           BT3_GPU_NO_STENCIL=1 off. Automatic is off on Adreno: measured on an Adreno 650 at 4x in a fight, 70.8 %
           speed with it and 76.0 % without (the Mali-G57 MC4: no difference, 73 % either way). */
        int want = Port_Setting("shadow_stencil", 0), adreno = 0;
#if SDL_VERSION_ATLEAST(3, 4, 0)
        if (sDev != NULL) {
            const char *nm = SDL_GetStringProperty(SDL_GetGPUDeviceProperties(sDev), SDL_PROP_GPU_DEVICE_NAME_STRING, "");
            adreno = nm != NULL && strstr(nm, "Adreno") != NULL;
        }
#endif
        sShadowStencil = sDev != NULL && getenv("BT3_GPU_NO_STENCIL") == NULL && (want == 1 || (want == 0 && !adreno)) &&
            SDL_GPUTextureSupportsFormat(sDev, SDL_GPU_TEXTUREFORMAT_D32_FLOAT_S8_UINT, SDL_GPU_TEXTURETYPE_2D,
                                         SDL_GPU_TEXTUREUSAGE_DEPTH_STENCIL_TARGET | SDL_GPU_TEXTUREUSAGE_SAMPLER);
        if (sDev != NULL && !sShadowStencil && (want == 2 || (want == 0 && adreno))) {
            fprintf(stderr, "bt3: shadow stencil off (%s): depth alone\n", want == 2 ? "setting shadow_stencil" : "automatic on Adreno");
        } else if (sDev != NULL && !sShadowStencil) {
            fprintf(stderr, "bt3: shadow stencil unavailable; flat shadows may show overlapping model parts\n");
        }
    }
    sDepthFormat = sShadowStencil ? SDL_GPU_TEXTUREFORMAT_D32_FLOAT_S8_UINT : SDL_GPU_TEXTUREFORMAT_D32_FLOAT;
    if (sDev == NULL) {
        /* (no window made: gs_draw.c tries OpenGL next, and Android has room for one window only. A custom driver
           SDL_GPU refuses, such as MaliSX2 0.2.3 on the Mali-G57, left this one behind and the game ran unseen) */
        return 0;
    }
    sWindow = GsDraw_WindowCreate(0); /* the shared window: shape, display and full screen decided there */    if (sWindow == NULL || !SDL_ClaimWindowForGPUDevice(sDev, sWindow)) {
        fprintf(stderr, "bt3: no GPU window: %s\n", SDL_GetError());
        if (sWindow != NULL) {
            SDL_DestroyWindow(sWindow);
            sWindow = NULL;
        }
        SDL_DestroyGPUDevice(sDev);
        sDev = NULL;
        return 0;
    }
    /* The game paces itself at 30 frames per second; waiting for the display's own refresh on top of that
       (VSYNC) costs up to a refresh period per frame. Prefer MAILBOX (no tearing, no wait), then IMMEDIATE. */
    {
        SDL_GPUPresentMode mode = present_pick(Port_Setting("present", 0));
        SDL_SetGPUSwapchainParameters(sDev, sWindow, SDL_GPU_SWAPCHAINCOMPOSITION_SDR, mode);
        sPresentNow = Port_Setting("present", 0);
        fprintf(stderr, "bt3: present mode %s\n", mode == SDL_GPU_PRESENTMODE_MAILBOX ? "mailbox" : mode == SDL_GPU_PRESENTMODE_IMMEDIATE ? "immediate" : "vsync");
    }
    sVs = shader(SHADER_CODE(kGsVert), SDL_GPU_SHADERSTAGE_VERTEX, 0, 0);
    sFs = shader(SHADER_CODE(kGsFrag), SDL_GPU_SHADERSTAGE_FRAGMENT, 2, 1);
    sFsNz = shader(SHADER_CODE(kGsnzFrag), SDL_GPU_SHADERSTAGE_FRAGMENT, 2, 1);
    sFsWb = shader(SHADER_CODE(kGswbFrag), SDL_GPU_SHADERSTAGE_FRAGMENT, 2, 1);
#ifndef __APPLE__
    sFsNd = shader(SHADER_CODE(kGsNdFrag), SDL_GPU_SHADERSTAGE_FRAGMENT, 2, 1);
    sFsNzNd = shader(SHADER_CODE(kGsnzNdFrag), SDL_GPU_SHADERSTAGE_FRAGMENT, 2, 1);
    sFsFast = shader(SHADER_CODE(kGsfastFrag), SDL_GPU_SHADERSTAGE_FRAGMENT, 2, 1);
#endif
    if (sVs == NULL || sFs == NULL || sFsNz == NULL || sFsWb == NULL) {
        fprintf(stderr, "bt3: shaders: %s\n", SDL_GetError());
        goto fail;
    }
    SDL_zero(bi);
    SDL_zero(ti);
    /* (the vertex and index buffers: made small here, grown by the frame that needs more, gpu_buf_grow) */
    gpu_buf_grow(&sVbuf, &sVxfer, &sVbufCap, VBUF_FIRST, SDL_GPU_BUFFERUSAGE_VERTEX, MAX_VERTS * sizeof(Vtx));
    gpu_buf_grow(&sVuVbuf, &sVuXfer, &sVuVbufCap, VUBUF_FIRST, SDL_GPU_BUFFERUSAGE_VERTEX, MAX_VU_VERTS * 48);
    gpu_buf_grow(&sVuIbuf, &sVuIXfer, &sVuIbufCap, VUIBUF_FIRST, SDL_GPU_BUFFERUSAGE_INDEX, MAX_VU_IDX * sizeof(uint32_t));
    if (sVbuf == NULL || sVuVbuf == NULL || sVuIbuf == NULL) {
        fprintf(stderr, "bt3: vertex buffers: %s\n", SDL_GetError());
        goto fail;
    }
    Remaster_RefreshConfig();
    gpu_rebuild_samplers(Remaster_AnisoLevel());
    sVu0Vs = shader(SHADER_CODE(kVu0Vert), SDL_GPU_SHADERSTAGE_VERTEX, 0, 1);
    sVu4Vs = shader(SHADER_CODE(kVu4Vert), SDL_GPU_SHADERSTAGE_VERTEX, 0, 1);
    sVu6Vs = shader(SHADER_CODE(kVu6Vert), SDL_GPU_SHADERSTAGE_VERTEX, 0, 1);
    (void)bi;
    (void)ti;
    {
        SDL_GPUTextureCreateInfo ci;
        SDL_zero(ci);
        ci.type = SDL_GPU_TEXTURETYPE_2D;
        ci.format = SDL_GPU_TEXTUREFORMAT_R8G8B8A8_UNORM;
        ci.usage = SDL_GPU_TEXTUREUSAGE_SAMPLER;
        ci.width = ci.height = 1;
        ci.layer_count_or_depth = 1;
        ci.num_levels = 1;
        sWhite = SDL_CreateGPUTexture(sDev, &ci);
        sPending[sPendingCount].tex = sWhite;
        sPending[sPendingCount].bytes = sPending[sPendingCount].level = 0;
        sPending[sPendingCount].w = sPending[sPendingCount].h = 1;
        sPending[sPendingCount].px = malloc(4);
        memcpy(sPending[sPendingCount].px, &white, 4);
        sPendingCount++;
    }
    {   /* native outline: destination minus source on the colour channels */
        SDL_GPUShader *vs = sFxVs = shader(SHADER_CODE(kFxVert), SDL_GPU_SHADERSTAGE_VERTEX, 0, 0);
        SDL_GPUShader *fs = shader(SHADER_CODE(kOutlineFrag), SDL_GPU_SHADERSTAGE_FRAGMENT, 1, 1);
        SDL_GPUColorTargetDescription cd;
        SDL_GPUGraphicsPipelineCreateInfo ci;
        SDL_zero(cd);
        SDL_zero(ci);
        cd.format = SDL_GPU_TEXTUREFORMAT_R8G8B8A8_UNORM;
        cd.blend_state.enable_blend = true;
        cd.blend_state.src_color_blendfactor = SDL_GPU_BLENDFACTOR_ONE;
        cd.blend_state.dst_color_blendfactor = SDL_GPU_BLENDFACTOR_ONE;
        cd.blend_state.color_blend_op = SDL_GPU_BLENDOP_REVERSE_SUBTRACT;
        cd.blend_state.src_alpha_blendfactor = SDL_GPU_BLENDFACTOR_ZERO;
        cd.blend_state.dst_alpha_blendfactor = SDL_GPU_BLENDFACTOR_ONE;
        cd.blend_state.alpha_blend_op = SDL_GPU_BLENDOP_ADD;
        cd.blend_state.color_write_mask = SDL_GPU_COLORCOMPONENT_R | SDL_GPU_COLORCOMPONENT_G | SDL_GPU_COLORCOMPONENT_B;
        cd.blend_state.enable_color_write_mask = true;
        ci.vertex_shader = vs;
        ci.fragment_shader = fs;
        ci.primitive_type = SDL_GPU_PRIMITIVETYPE_TRIANGLELIST;
        ci.rasterizer_state.fill_mode = SDL_GPU_FILLMODE_FILL;
        ci.rasterizer_state.cull_mode = SDL_GPU_CULLMODE_NONE;
        ci.rasterizer_state.enable_depth_clip = sGpuLite;
        ci.target_info.color_target_descriptions = &cd;
        ci.target_info.num_color_targets = 1;
        sOutlinePipe = vs && fs ? SDL_CreateGPUGraphicsPipeline(sDev, &ci) : NULL;
        if (fs) { SDL_ReleaseGPUShader(sDev, fs); }
        if (sOutlinePipe == NULL) {
            fprintf(stderr, "bt3: outline pipeline: %s\n", SDL_GetError());
            goto fail;
        }
        /* native alpha key: the tint blended by its own alpha, colour channels only */
        fs = shader(SHADER_CODE(kAlphakeyFrag), SDL_GPU_SHADERSTAGE_FRAGMENT, 1, 0);
        cd.blend_state.src_color_blendfactor = SDL_GPU_BLENDFACTOR_SRC_ALPHA;
        cd.blend_state.dst_color_blendfactor = SDL_GPU_BLENDFACTOR_ONE_MINUS_SRC_ALPHA;
        cd.blend_state.color_blend_op = SDL_GPU_BLENDOP_ADD;
        ci.fragment_shader = fs;
        sKeyPipe = fs ? SDL_CreateGPUGraphicsPipeline(sDev, &ci) : NULL;
        if (fs) { SDL_ReleaseGPUShader(sDev, fs); }
        if (sKeyPipe == NULL) {
            fprintf(stderr, "bt3: alpha key pipeline: %s\n", SDL_GetError());
            goto fail;
        }
        /* the look pass: the picture's colours replaced, alpha (the objects' numbers) kept. Without it the picture
           stays as the game draws it. */
        fs = shader(SHADER_CODE(kGradeFrag), SDL_GPU_SHADERSTAGE_FRAGMENT, 3, 1);
        cd.blend_state.enable_blend = false;
        ci.fragment_shader = fs;
        sGradePipe = fs ? SDL_CreateGPUGraphicsPipeline(sDev, &ci) : NULL;
        if (fs) { SDL_ReleaseGPUShader(sDev, fs); }
        if (sGradePipe == NULL) {
            fprintf(stderr, "bt3: look pipeline: %s (the colours stay as they are)\n", SDL_GetError());
        }
        {   /* the scene's average, followed slowly: new * k + old * (1 - k), k the blend constant */
            SDL_GPUColorTargetDescription ad = cd;
            SDL_GPUGraphicsPipelineCreateInfo ai = ci;
            SDL_GPUSamplerCreateInfo si;
            SDL_GPUTextureCreateInfo tci;
            ad.format = SDL_GPU_TEXTUREFORMAT_R16G16B16A16_FLOAT;
            ad.blend_state.enable_blend = true;
            ad.blend_state.src_color_blendfactor = SDL_GPU_BLENDFACTOR_CONSTANT_COLOR;
            ad.blend_state.dst_color_blendfactor = SDL_GPU_BLENDFACTOR_ONE_MINUS_CONSTANT_COLOR;
            ad.blend_state.color_blend_op = SDL_GPU_BLENDOP_ADD;
            ad.blend_state.src_alpha_blendfactor = SDL_GPU_BLENDFACTOR_ONE;
            ad.blend_state.dst_alpha_blendfactor = SDL_GPU_BLENDFACTOR_ZERO;
            ad.blend_state.alpha_blend_op = SDL_GPU_BLENDOP_ADD;
            ad.blend_state.enable_color_write_mask = false;
            ai.target_info.color_target_descriptions = &ad;
            fs = shader(SHADER_CODE(kAvgFrag), SDL_GPU_SHADERSTAGE_FRAGMENT, 1, 1);
            ai.fragment_shader = fs;
            sAvgPipe = fs ? SDL_CreateGPUGraphicsPipeline(sDev, &ai) : NULL;
            if (fs) { SDL_ReleaseGPUShader(sDev, fs); }
            SDL_zero(si);
            si.min_filter = SDL_GPU_FILTER_LINEAR;
            si.mag_filter = SDL_GPU_FILTER_LINEAR;
            si.mipmap_mode = SDL_GPU_SAMPLERMIPMAPMODE_LINEAR;
            si.address_mode_u = si.address_mode_v = si.address_mode_w = SDL_GPU_SAMPLERADDRESSMODE_CLAMP_TO_EDGE;
            si.max_lod = 1000.0f;
            sGradeSampler = SDL_CreateGPUSampler(sDev, &si);
            SDL_zero(tci);
            tci.type = SDL_GPU_TEXTURETYPE_2D;
            tci.format = SDL_GPU_TEXTUREFORMAT_R16G16B16A16_FLOAT;
            tci.usage = SDL_GPU_TEXTUREUSAGE_SAMPLER | SDL_GPU_TEXTUREUSAGE_COLOR_TARGET;
            tci.width = tci.height = 1;
            tci.layer_count_or_depth = 1;
            tci.num_levels = 1;
            sBalance = SDL_CreateGPUTexture(sDev, &tci);
            if (sAvgPipe == NULL || sGradeSampler == NULL || sBalance == NULL) {
                fprintf(stderr, "bt3: look balance: %s (the colours stay as they are)\n", SDL_GetError());
                if (sGradePipe) { SDL_ReleaseGPUGraphicsPipeline(sDev, sGradePipe); sGradePipe = NULL; }
            }
        }
        cd.blend_state.enable_blend = true;
    }
    sDclutFs = shader(SHADER_CODE(kDclutFrag), SDL_GPU_SHADERSTAGE_FRAGMENT, 3, 1);
    copies_create();
    if (!sVu0Vs || !sVu4Vs || !sVu6Vs || !sWhite || !sDclutFs || !sAuxCopy || !sDateCopy) { goto fail; }
    for (i = 0; i < 16; i++) { if (!sSamplers[i]) { goto fail; } }
    {   /* Probe a core 2-target + depth GS pipeline before declaring Vulkan ready. Drivers such as
           PowerVR B-Series BXM-8-256 pass single-target post-fx pipelines but reject the main GS
           pipeline on frame 0; probing here allows clean fallback to D32_FLOAT or OpenGL ES. */
        uint32_t probeKey = sFsNzNd != NULL ? 0x088f1400u : 0x008f1400u;
        pipeline_create(probeKey, 0);
        if (sPipeCount == 0 && sShadowStencil) {
            fprintf(stderr, "bt3: core GS pipeline failed with D32_FLOAT_S8_UINT; retrying with D32_FLOAT\n");
            sShadowStencil = 0;
            sDepthFormat = SDL_GPU_TEXTUREFORMAT_D32_FLOAT;
            pipeline_create(probeKey, 0);
        }
        if (sPipeCount == 0) {
            fprintf(stderr, "bt3: Vulkan driver cannot create core GS pipeline; falling back\n");
            goto fail;
        }
    }
#if SDL_VERSION_ATLEAST(3, 4, 0)
    {   /* the graphics card's name, for F1 > Video */
        SDL_PropertiesID props = SDL_GetGPUDeviceProperties(sDev);
        if (props != 0) {
            gpuName = SDL_GetStringProperty(props, SDL_PROP_GPU_DEVICE_NAME_STRING, NULL);
        }
    }
#endif
    if (!Ui_Init(sWindow, sDev, NULL, gpuName)) {
        fprintf(stderr, "bt3: the settings window could not be set up\n");
    }
    {   /* which graphics chip draws the game, and its driver (as F1 > Video shows): on a laptop with two the slower
           one can be the one used */
        const char *name = gpuName != NULL ? gpuName : "", *driver = "";
#if SDL_VERSION_ATLEAST(3, 4, 0)
        driver = SDL_GetStringProperty(SDL_GetGPUDeviceProperties(sDev), SDL_PROP_GPU_DEVICE_DRIVER_INFO_STRING, "");
#endif
        fprintf(stderr, "bt3: GPU renderer: %s%s%s%s%s\n", SDL_GetGPUDeviceDriver(sDev), name[0] ? ", " : "", name,
                driver[0] ? ", driver " : "", driver);
    }
    {   /* which GPU and driver (for reports from other devices) */
        SDL_PropertiesID p = SDL_GetGPUDeviceProperties(sDev);
        fprintf(stderr, "bt3: GPU: %s, driver %s %s (%s)\n", SDL_GetStringProperty(p, SDL_PROP_GPU_DEVICE_NAME_STRING, "?"),
                SDL_GetStringProperty(p, SDL_PROP_GPU_DEVICE_DRIVER_NAME_STRING, "?"),
                SDL_GetStringProperty(p, SDL_PROP_GPU_DEVICE_DRIVER_VERSION_STRING, "?"),
                SDL_GetStringProperty(p, SDL_PROP_GPU_DEVICE_DRIVER_INFO_STRING, ""));
    }
    fprintf(stderr, "bt3: %d logical processors, %d MB of memory\n", SDL_GetNumLogicalCPUCores(), SDL_GetSystemRAM());
    {   /* DXT (BC1-BC3) textures, which a texture pack's .dds files are: phones' GPUs mostly have none, and then the
           replacements are unpacked to RGBA on the CPU (gs_draw.c) instead of being drawn white */
        extern int gGsNoBcTextures; /* gs_gl.c */
        int i;
        gGsNoBcTextures = 0;
        for (i = 1; i < 4; i++) {
            if (!SDL_GPUTextureSupportsFormat(sDev, kTexFormat[i], SDL_GPU_TEXTURETYPE_2D, SDL_GPU_TEXTUREUSAGE_SAMPLER)) {
                gGsNoBcTextures = 1;
            }
        }
        if (gGsNoBcTextures) {
            fprintf(stderr, "bt3: the GPU has no DXT textures: a texture pack's .dds files are unpacked on the CPU\n");
        }
    }
    {   /* ASTC 4x4: a texture pack's replacements are kept as ASTC copies where the GPU reads it (gs_astc.cpp) */
        extern int gGsAstcTextures, gGsAstcOn; /* gs_draw.c */
        gGsAstcTextures = SDL_GPUTextureSupportsFormat(sDev, kTexFormat[4], SDL_GPU_TEXTURETYPE_2D, SDL_GPU_TEXTUREUSAGE_SAMPLER);
        fprintf(stderr, "bt3: ASTC textures: %s%s\n", gGsAstcTextures ? "yes" : "no", gGsAstcTextures && !gGsAstcOn ? " (switched off)" : "");
    }
    pipelines_preload();
    return 1;
fail:
    fprintf(stderr, "bt3: vulkan initialization failed: %s\n", SDL_GetError());
    init_failed();
    return 0;
}

/* The PC keyboard as text, for a screen of the game that asks for it (the Mod Manager's names and searches): while
   the mode is on, key presses are kept as characters (8 backspace, 13 enter, 27 escape) instead of being pad buttons
   (gs_input.c lets only the arrow keys through) and Esc does not close the game. */
int gPortTextMode;
static int gPortEscOff, sEscHit; /* Esc is "back" for a screen of the game instead of closing the program */
static char sText[64];
static int sTextHead, sTextTail;

/* Whether Esc closes the program (the default) or is handed to the screen that is up as "back": that screen asks
   with Port_EscTake every frame. */
void Port_EscQuit(int on) {
    gPortEscOff = !on;
    sEscHit = 0;
}

int Port_EscTake(void) {
    int hit = sEscHit;

    sEscHit = 0;
    return hit;
}

/* The device's own keyboard (a phone's, on the screen) asked for by a screen taking text (Z Warriors' name: a touch on
   the name). Opened and closed on the window's thread (Port_ImeApply); while it is up the letters come as text. */
static volatile int sImeWant;
static int sImeOn;

void Port_TextMode(int on) {
    gPortTextMode = on;
    sTextHead = sTextTail = 0;
    if (!on) {
        sImeWant = 0;
    }
}

void Port_TextKeyboard(int on) {
    sImeWant = on && gPortTextMode;
}

static void Port_ImeApply(void) {
    int want = sImeWant && gPortTextMode;

    if (want != sImeOn && sWindow != NULL) {
        if (want) {
            SDL_StartTextInput(sWindow);
        } else {
            SDL_StopTextInput(sWindow);
        }
        sImeOn = want;
    }
}

int Port_TextRead(void) {
    int c;

    if (sTextHead == sTextTail) {
        return 0;
    }
    c = (unsigned char)sText[sTextTail];
    sTextTail = (sTextTail + 1) & 63;
    return c;
}

/* An event of the window, for the screens of the game that take the keyboard or dropped files themselves (the Mod
   Manager). 1 = used: the back end's loop goes on to the next event. `early` = the call before the settings window
   has its turn (dropped files), 0 = the one after it (text and Esc). */
/* ---- the mouse for the game's own screens (Port_MouseState; Z Warriors' texture painting): where it is on the picture
   shown (0..10000 across and down, outside it below 0 or above 10000), its buttons (1 left, 2 right, 4 middle), the
   wheel's turns since asked. ---- */
static float sMouseWinX, sMouseWinY;
static int sMouseButtons, sMouseWheel, sMouseSeen;
static float sPresentRect[4] = {0.0f, 0.0f, 1.0f, 1.0f}; /* (where the picture is in the window's pixels) */
static int sAxisKey; /* (X, Y or Z pressed: Z Warriors' pose maker keeps its turns to that axis, 1..3; again: none) */

int Port_AxisKey(void) {
    return sAxisKey;
}

void Port_AxisKeySet(int k) {
    sAxisKey = k;
}

void Port_MouseState(int *out) {
    float px = sMouseWinX, py = sMouseWinY;
    int ww = 0, wh = 0, pw = 0, ph = 0;

    if (sWindow != NULL) { /* (the window's points to its pixels: a screen scaled by the system) */
        SDL_GetWindowSize(sWindow, &ww, &wh);
        SDL_GetWindowSizeInPixels(sWindow, &pw, &ph);
        if (ww > 0 && wh > 0) {
            px *= (float)pw / (float)ww;
            py *= (float)ph / (float)wh;
        }
    }
    out[0] = (int)((px - sPresentRect[0]) / (sPresentRect[2] > 1.0f ? sPresentRect[2] : 1.0f) * 10000.0f);
    out[1] = (int)((py - sPresentRect[1]) / (sPresentRect[3] > 1.0f ? sPresentRect[3] : 1.0f) * 10000.0f);
    out[2] = sMouseButtons;
    out[3] = sMouseWheel;
    out[4] = sMouseSeen;
    sMouseWheel = 0;
}

/* F12 a screenshot, F10 a recording with the game's sound (gs_capture.cpp). */
extern int GsCapture_Key(const SDL_Event *ev);
extern int GsCapture_Encode(SDL_GPUDevice *dev, SDL_GPUCommandBuffer *cmd, const SDL_GPUBlitInfo *bl, Uint32 sw, Uint32 sh, SDL_GPUTextureFormat fmt);
extern void GsCapture_Submitted(SDL_GPUFence *fence);
extern void GsCapture_Poll(SDL_GPUDevice *dev);
extern void GsCapture_Overlay(SDL_GPUDevice *dev, SDL_GPUCommandBuffer *cmd, SDL_GPUTexture *swap, Uint32 sw, Uint32 sh, SDL_GPUTextureFormat fmt);
static int sCaptureFrame;
/* Z Warriors' photos of the model (gs_photo.cpp): taken from the present path, below. */
extern int GsPhoto_Encode(SDL_GPUDevice *dev, SDL_GPUCommandBuffer *cmd, const SDL_GPUBlitInfo *bl, Uint32 sw, Uint32 sh, SDL_GPUTextureFormat fmt);
extern void GsPhoto_Submitted(SDL_GPUFence *fence);
extern void GsPhoto_Poll(SDL_GPUDevice *dev);
static int sPhotoFrame;

int Port_GameEvent(const SDL_Event *evp, int early) {
    SDL_Event ev = *evp;

    if (early) {
        if (ev.type == SDL_EVENT_MOUSE_MOTION) {
            sMouseWinX = ev.motion.x;
            sMouseWinY = ev.motion.y;
            sMouseSeen = 1;
        } else if (ev.type == SDL_EVENT_MOUSE_BUTTON_DOWN || ev.type == SDL_EVENT_MOUSE_BUTTON_UP) {
            int bit = ev.button.button == SDL_BUTTON_LEFT ? 1 : ev.button.button == SDL_BUTTON_RIGHT ? 2 : ev.button.button == SDL_BUTTON_MIDDLE ? 4 : 0;

            sMouseWinX = ev.button.x;
            sMouseWinY = ev.button.y;
            sMouseButtons = ev.type == SDL_EVENT_MOUSE_BUTTON_DOWN ? (sMouseButtons | bit) : (sMouseButtons & ~bit);
            sMouseSeen = 1;
        } else if (ev.type == SDL_EVENT_MOUSE_WHEEL) {
            sMouseWheel += ev.wheel.y > 0.0f ? 1 : ev.wheel.y < 0.0f ? -1 : 0;
        } else if (ev.type == SDL_EVENT_KEY_DOWN && !ev.key.repeat &&
                   (ev.key.scancode == SDL_SCANCODE_X || ev.key.scancode == SDL_SCANCODE_Y || ev.key.scancode == SDL_SCANCODE_Z)) {
            int k = ev.key.scancode == SDL_SCANCODE_X ? 1 : ev.key.scancode == SDL_SCANCODE_Y ? 2 : 3;

            sAxisKey = sAxisKey == k ? 0 : k;
        }
        if (ev.type == SDL_EVENT_DROP_FILE && ev.drop.data != NULL) { /* a folder of mods, for the Mod Manager */
            extern void Port_DropPut(const char *path);

            Port_DropPut(ev.drop.data);
            return 1;
        }
        return 0;
    }
    if (gPortTextMode && sImeOn && ev.type == SDL_EVENT_TEXT_INPUT && ev.text.text != NULL) { /* the device's keyboard */
        const unsigned char *t = (const unsigned char *)ev.text.text;

        for (; *t != 0; t++) {
            int c = *t;

            if (c >= 0xC0 && t[1] >= 0x80) { /* (an accented letter of Latin-1: the plain letter, the font's names are ASCII) */
                static const char plain[64] = "AAAAAAACEEEEIIIIDNOOOOOxOUUUUYPsaaaaaaaceeeeiiiidnooooo/ouuuuypy";
                int u = ((c & 0x1F) << 6) | (t[1] & 0x3F);

                t++;
                c = u >= 0xC0 && u <= 0xFF ? plain[u - 0xC0] : 0;
            }
            if (c >= 32 && c < 127 && ((sTextHead + 1) & 63) != sTextTail) {
                sText[sTextHead] = (char)c;
                sTextHead = (sTextHead + 1) & 63;
            }
        }
        return 1;
    }
    if (gPortTextMode && ev.type == SDL_EVENT_KEY_DOWN) { /* a screen of the game is taking text (the Mod Manager) */
        int c = 0;
        SDL_Keycode k = ev.key.key;

        if (k == SDLK_BACKSPACE) {
            c = 8;
        } else if (k == SDLK_RETURN || k == SDLK_KP_ENTER) {
            c = ev.key.repeat ? 0 : 13;
        } else if (k == SDLK_ESCAPE) {
            c = ev.key.repeat ? 0 : 27;
        } else if (k >= 32 && k < 127 && !sImeOn && !(ev.key.mod & (SDL_KMOD_CTRL | SDL_KMOD_ALT))) {
            int shift = (ev.key.mod & SDL_KMOD_SHIFT) != 0;
            c = (int)k;
            if (c >= 'a' && c <= 'z') {
                if (shift != ((ev.key.mod & SDL_KMOD_CAPS) != 0)) {
                    c -= 32;
                }
            } else if (shift) {
                static const char from[] = "1234567890-=[];',./`\\";
                static const char to[] = "!@#$%^&*()_+{}:\"<>?~|";
                const char *at = strchr(from, c);
                if (at != NULL) {
                    c = to[at - from];
                }
            }
        }
        if (c != 0 && ((sTextHead + 1) & 63) != sTextTail) {
            sText[sTextHead] = (char)c;
            sTextHead = (sTextHead + 1) & 63;
        }
        if (k == SDLK_ESCAPE || c != 0) {
            return 1;
        }
    }
    if (ev.type == SDL_EVENT_KEY_DOWN && ev.key.key == SDLK_ESCAPE && gPortEscOff) { /* a screen of the game takes Esc as "back" */
        if (!ev.key.repeat) {
            sEscHit = 1;
        }
        return 1;
    }
    return 0;
}

/* --- the frame ---------------------------------------------------------------------------------- */

/* The window's events: the settings window's key, the settings window, quitting, full screen. (Also the OpenGL ES
   renderer's on Android, through GsGpu_PollEvents: the back key, START + SELECT, leaving.) */
static void poll_events(void);
void GsGpu_PollEvents(void) { poll_events(); }
#ifdef __ANDROID__
extern void GsDraw_AspectFollow(void); /* gs_draw.c */
#endif
static void poll_events(void) {
#ifdef __ANDROID__
    GsDraw_AspectFollow();
#endif
    SDL_Event ev;
    GsGpu_TitlePoll();
    if (sVsyncPending >= 0) {
        vsync_apply(sVsyncPending);
        sVsyncPending = -1;
    }
    {   /* "Low input lag" (plat_stub.c): no more than one picture may be on its way to the screen at a time (the
           library allows two by default, which is a picture more of delay whenever the graphics chip or V-sync
           is what paces the game). BT3_FRAMES_IN_FLIGHT=<1..3> overrides. */
        extern int Port_LateInput(void);
        static int have = -1;
        int want = getenv("BT3_FRAMES_IN_FLIGHT") != NULL ? atoi(getenv("BT3_FRAMES_IN_FLIGHT")) : Port_LateInput() ? 1 : 2;
        want = want < 1 ? 1 : want > 3 ? 3 : want;
        if (want != have) {
            have = want;
            SDL_SetGPUAllowedFramesInFlight(sDev, (Uint32)want);
        }
    }
    { extern void Port_LagMark(int what); Port_LagMark('E'); }
    if (PortInput_ComboPoll()) {
        Ui_Toggle(); /* START + SELECT, held together (also the on-screen controller's two buttons) */
    }
    Port_ImeApply(); /* (the device's keyboard, as the screen taking text asks) */
    while (SDL_PollEvent(&ev)) {
#ifdef __ANDROID__
        if (ev.type == SDL_EVENT_WILL_ENTER_BACKGROUND || ev.type == SDL_EVENT_DID_ENTER_BACKGROUND) {
            extern volatile int gPortInBackground;
            gPortInBackground = 1;
            GsGpu_DrsFlush();
            window_away();
            continue;
        }
        if (ev.type == SDL_EVENT_DID_ENTER_FOREGROUND) {
            extern volatile int gPortInBackground;
            gPortInBackground = 0;
            sWindowBack = 1;
            continue;
        }
#endif
        if (Port_GameEvent(&ev, 1)) { /* (mouse for the mod's screens; a folder dropped on the window) */
            continue;
        }
        if (ev.type == SDL_EVENT_QUIT) {
#ifdef __ANDROID__
            /* (not exit(): its destructors run while Android's own UI threads still use them, which aborts in
               libhwui. Nothing is left to write: the log is flushed, saves are closed when written.) */
            fflush(NULL);
            _exit(0);
#else
            exit(0);
#endif
        }
        if (ev.type != SDL_EVENT_MOUSE_BUTTON_DOWN && GsDraw_FullscreenEvent(&ev)) continue;
        { extern void PortA11y_Event(const SDL_Event *ev); PortA11y_Event(&ev); } /* a11y.c: the repeat key and button */
        if (PortInput_Hotkey(&ev) || (ev.type == SDL_EVENT_KEY_DOWN && !ev.key.repeat && ev.key.key == SDLK_AC_BACK)) {
            Ui_Toggle(); /* F1, START + SELECT, or the list's key; Android: the back button (loader.c hands it over) */
            continue;
        }
        if (Ui_Event(&ev)) { /* the settings window is open and used it (Esc closes it) */
            continue;
        }
        if (ev.type == SDL_EVENT_MOUSE_BUTTON_DOWN && GsDraw_FullscreenEvent(&ev)) continue;
        if (Port_GameEvent(&ev, 0)) { /* a screen of the game takes text, or Esc as "back" (the Mod Manager) */
            continue;
        }
        if (GsCapture_Key(&ev)) { /* F12 a screenshot, F10 a recording (gs_capture.cpp) */
            continue;
        }
#ifndef __ANDROID__
        if (ev.type == SDL_EVENT_KEY_DOWN && ev.key.key == SDLK_ESCAPE) {
            if (!ev.key.repeat && !Ui_QuitAsk()) { exit(0); } /* (asks first) */
        }
#endif
        if (ev.type == SDL_EVENT_KEY_DOWN && !ev.key.repeat && ev.key.key == SDLK_F9) { /* in-between pictures on / off */
            extern int gsInterp;
            extern void Port_SettingSave(const char *name, int value);
            extern void Port_SettingsWrite(void);
            static int was = 1; /* (the same setting as F1, Video, Smooth motion: off, or back to what it was) */
            if (gsInterp > 0) { was = gsInterp; gsInterp = 0; } else { gsInterp = was; }
            Port_SettingSave("interp", gsInterp);
            Port_SettingsWrite();
            fprintf(stderr, "bt3: smooth motion %s\n", gsInterp == 0 ? "off" : gsInterp == 1 ? "60" : gsInterp == 2 ? "120" : "240");
        }
    }
}

static int sLastShown = -1; /* the target shown last (the paused picture) */

/* The game's picture into the window: its shape kept (4:3 or 16:9), centred, the rest black. */
/* A scissor inside the target (the game's may reach past its 512 x 512: nothing is drawn there anyway). */
/* BT3_VK_AREA=1 (Android; the loader sets it in Lite mode on a Mali): the render area of a pass that goes on drawing into a target (load, not
   clear) is the rectangle its draws stay in: their scissors, and a GS draw's vertices a pixel wider. The loader
   (android/app/src/main/cpp/loader.c, Dr_VkNextRenderArea) hands it to vkCmdBeginRenderPass, so a tile-based GPU
   loads and stores only those tiles. The run is taken up to the next step that ends the pass for certain (a
   native step other than a DATE marker, a DATE copy, another target): a pass that ends sooner only gets a wider
   area than it needs. */
#ifdef __ANDROID__
#include <dlfcn.h>
static void (*sNextArea)(int x, int y, int w, int h);
static int16_t sDrawBox[MAX_DRAWS][4];
static unsigned sDrawBoxFrame = ~0u;

static void pass_area(uint32_t n, int target) {
    static int on = -1;
    int x0 = 1 << 30, y0 = 1 << 30, x1 = -(1 << 30), y1 = -(1 << 30), W = sTW * SCALE, H = sTH * SCALE;
    uint32_t j;
    if (on < 0) {
        void *h = dlopen("libmain.so", RTLD_NOW | RTLD_NOLOAD);
        sNextArea = h != NULL ? (void (*)(int, int, int, int))dlsym(h, "Dr_VkNextRenderArea") : NULL;
        on = sNextArea != NULL && getenv("BT3_VK_AREA") != NULL && atoi(getenv("BT3_VK_AREA")) != 0;
        fprintf(stderr, "bt3: vulkan: render areas %s\n", on ? "on" : "off");
    }
    if (!on) {
        return;
    }
    for (j = n; j < gsDrawCount; j++) {
        const GsDraw *d = &gsDraws[j];
        int a0, b0, a1, b1;
        if (d->target != target) {
            break;
        }
        if (d->native) {
            int rx, ry, rw, rh;
            if (d->native == 5 && !(gsTargets[d->target].cleared && GsDraw_DateRegion(j, &rx, &ry, &rw, &rh))) {
                continue; /* (a DATE marker with nothing to copy: the pass may go on) */
            }
            break;
        }
        a0 = d->scissor[0], b0 = d->scissor[1], a1 = d->scissor[0] + d->scissor[2], b1 = d->scissor[1] + d->scissor[3];
        if (!d->vu && !d->wall) { /* the vertices' box, a GS pixel wider on every side */
            if (sDrawBoxFrame == gGsFrame) {
                a0 = sDrawBox[j][0], b0 = sDrawBox[j][1], a1 = sDrawBox[j][2], b1 = sDrawBox[j][3];
            } else {
                float bx0 = 1e9f, by0 = 1e9f, bx1 = -1e9f, by1 = -1e9f;
                uint32_t k;
                for (k = 0; k < d->count; k++) {
                    const Vtx *v = &gsVerts[d->first + k];
                    if (!(v->x == v->x) || !(v->y == v->y)) { /* (not a number: the scissor) */
                        bx0 = -1e9f, by0 = -1e9f, bx1 = 1e9f, by1 = 1e9f;
                        break;
                    }
                    if (v->x < bx0) { bx0 = v->x; }
                    if (v->x > bx1) { bx1 = v->x; }
                    if (v->y < by0) { by0 = v->y; }
                    if (v->y > by1) { by1 = v->y; }
                }
                if (d->count > 0 && bx0 > -1e6f && bx1 < 1e6f && by0 > -1e6f && by1 < 1e6f) {
                    int c0 = (int)floorf(bx0 * (float)SCALE) - SCALE, e0 = (int)floorf(by0 * (float)SCALE) - SCALE;
                    int c1 = (int)ceilf(bx1 * (float)SCALE) + SCALE, e1 = (int)ceilf(by1 * (float)SCALE) + SCALE;
                    if (c0 > a0) { a0 = c0; }
                    if (e0 > b0) { b0 = e0; }
                    if (c1 < a1) { a1 = c1; }
                    if (e1 < b1) { b1 = e1; }
                }
            }
        }
        if (a1 <= a0 || b1 <= b0) {
            continue; /* (draws nothing) */
        }
        if (a0 < x0) { x0 = a0; }
        if (b0 < y0) { y0 = b0; }
        if (a1 > x1) { x1 = a1; }
        if (b1 > y1) { y1 = b1; }
    }
    /* whole tiles (16 x 16), inside the target */
    x0 = x0 < 0 ? 0 : x0 & ~15, y0 = y0 < 0 ? 0 : y0 & ~15;
    x1 = x1 > W ? W : (x1 + 15) & ~15, y1 = y1 > H ? H : (y1 + 15) & ~15;
    if (x1 > W) { x1 = W; }
    if (y1 > H) { y1 = H; }
    if (x1 <= x0 || y1 <= y0) {
        x0 = 0, y0 = 0, x1 = 16, y1 = 16; /* (nothing drawn: one tile) */
    }
    if (x0 > 0 || y0 > 0 || x1 < W || y1 < H) {
        sNextArea(x0, y0, x1 - x0, y1 - y0);
    }
}
#else
static int16_t sDrawBox[MAX_DRAWS][4];
static unsigned sDrawBoxFrame = ~0u;

static void pass_area(uint32_t n, int target) { (void)n, (void)target; }
#endif

static void clamp_scissor(SDL_Rect *r) {
    int w = (int)(sTW * SCALE), h = (int)(sTH * SCALE);
    if (r->x < 0) { r->w += r->x; r->x = 0; }
    if (r->y < 0) { r->h += r->y; r->y = 0; }
    if (r->x > w) { r->x = w; }
    if (r->y > h) { r->y = h; }
    if (r->x + r->w > w) { r->w = w - r->x; }
    if (r->y + r->h > h) { r->h = h - r->y; }
    if (r->w < 0) { r->w = 0; }
    if (r->h < 0) { r->h = 0; }
}

/* --- the picture onto the screen, through the chosen filter (gsFilter) ------------------------------------- */

static SDL_GPUGraphicsPipeline *sPresentPipe, *sSgsrPipe, *sEasuPipe, *sRcasPipe;
static int sFilterReady;            /* 1 made, -1 could not be made (the plain blit is used) */

static SDL_GPUGraphicsPipeline *present_pipe(const unsigned char *code, size_t size, SDL_GPUTextureFormat fmt) {
    SDL_GPUShader *fs = shader(code, size, SDL_GPU_SHADERSTAGE_FRAGMENT, 1, 1);
    SDL_GPUColorTargetDescription cd;
    SDL_GPUGraphicsPipelineCreateInfo ci;
    SDL_GPUGraphicsPipeline *pipe;
    if (fs == NULL) {
        return NULL;
    }
    SDL_zero(cd);
    SDL_zero(ci);
    cd.format = fmt;
    ci.vertex_shader = sFxVs;
    ci.fragment_shader = fs;
    ci.primitive_type = SDL_GPU_PRIMITIVETYPE_TRIANGLELIST;
    ci.rasterizer_state.fill_mode = SDL_GPU_FILLMODE_FILL;
    ci.rasterizer_state.cull_mode = SDL_GPU_CULLMODE_NONE;
    ci.rasterizer_state.enable_depth_clip = sGpuLite;
    ci.target_info.color_target_descriptions = &cd;
    ci.target_info.num_color_targets = 1;
    pipe = SDL_CreateGPUGraphicsPipeline(sDev, &ci);
    SDL_ReleaseGPUShader(sDev, fs);
    if (pipe == NULL) {
        fprintf(stderr, "bt3: screen filter pipeline: %s\n", SDL_GetError());
    }
    return pipe;
}

static int filters_make(void) {
    SDL_GPUTextureFormat fmt;
    if (sFilterReady != 0) {
        return sFilterReady > 0;
    }
    fmt = SDL_GetGPUSwapchainTextureFormat(sDev, sWindow);
    sPresentPipe = present_pipe(kPresentFragSpv, sizeof(kPresentFragSpv), fmt);
    sSgsrPipe = present_pipe(kSgsrFragSpv, sizeof(kSgsrFragSpv), fmt);
    sEasuPipe = present_pipe(kFsr_easuFragSpv, sizeof(kFsr_easuFragSpv), SDL_GPU_TEXTUREFORMAT_R8G8B8A8_UNORM);
    sRcasPipe = present_pipe(kFsr_rcasFragSpv, sizeof(kFsr_rcasFragSpv), fmt);
    sFilterReady = sPresentPipe != NULL ? 1 : -1;
    fprintf(stderr, "bt3: screen filters: present %s, SGSR %s, FSR %s\n", sPresentPipe ? "yes" : "no", sSgsrPipe ? "yes" : "no",
            sEasuPipe && sRcasPipe ? "yes" : "no");
    return sFilterReady > 0;
}

static uint32_t fbits(float f) {
    uint32_t u;
    memcpy(&u, &f, 4);
    return u;
}

/* One full-screen triangle of a filter into `dst`, inside the rectangle (x, y, w, h). */
static void filter_pass(SDL_GPUCommandBuffer *cmd, SDL_GPUTexture *dst, SDL_GPUGraphicsPipeline *pipe, SDL_GPUTexture *src,
                        SDL_GPUSampler *smp, const void *uni, Uint32 size, float x, float y, float w, float h, int clear) {
    SDL_GPUColorTargetInfo ct;
    SDL_GPUTextureSamplerBinding tb;
    SDL_GPUViewport vp = {x, y, w, h, 0.0f, 1.0f};
    SDL_Rect sc = {(int)x, (int)y, (int)w, (int)h};
    SDL_GPURenderPass *pass;
    SDL_zero(ct);
    ct.texture = dst;
    ct.clear_color.a = 1.0f;
    ct.load_op = clear ? SDL_GPU_LOADOP_CLEAR : SDL_GPU_LOADOP_DONT_CARE;
    ct.store_op = SDL_GPU_STOREOP_STORE;
    pass = SDL_BeginGPURenderPass(cmd, &ct, 1, NULL);
    SDL_BindGPUGraphicsPipeline(pass, pipe);
    SDL_SetGPUViewport(pass, &vp);
    SDL_SetGPUScissor(pass, &sc);
    tb.texture = src;
    tb.sampler = smp;
    SDL_BindGPUFragmentSamplers(pass, 0, &tb, 1);
    SDL_PushGPUFragmentUniformData(cmd, 0, uni, size);
    SDL_DrawGPUPrimitives(pass, 3, 1, 0, 0);
    SDL_EndGPURenderPass(pass);
}

/* The shown picture (from any source texture) through the active screen filter; 0 if plain blit is needed. */
static int show_filtered_tex(SDL_GPUCommandBuffer *cmd, SDL_GPUTexture *srcTex, float texW, float texH, float inW, float inH,
                             SDL_GPUTexture *swap, Uint32 dx, Uint32 dy, Uint32 w, Uint32 h) {
    SDL_GPUSampler *lin = sSamplers[7], *near = sSamplers[6];
    if (gsFilter == 0 || w == 0 || h == 0 || !filters_make()) {
        return 0;
    }
    if (gsFilter == 3 && sEasuPipe != NULL && sRcasPipe != NULL) { /* AMD FSR 1: EASU to the shown size, then RCAS */
        struct { uint32_t con0[4], con1[4], con2[4], con3[4]; float origin[4]; } e;
        struct { uint32_t con[4]; float origin[4]; } r;
        if (sUpTex == NULL || sUpW != w || sUpH != h) {
            SDL_GPUTextureCreateInfo ci;
            if (sUpTex != NULL) {
                SDL_ReleaseGPUTexture(sDev, sUpTex);
            }
            SDL_zero(ci);
            ci.type = SDL_GPU_TEXTURETYPE_2D;
            ci.format = SDL_GPU_TEXTUREFORMAT_R8G8B8A8_UNORM;
            ci.usage = SDL_GPU_TEXTUREUSAGE_COLOR_TARGET | SDL_GPU_TEXTUREUSAGE_SAMPLER;
            ci.width = w;
            ci.height = h;
            ci.layer_count_or_depth = 1;
            ci.num_levels = 1;
            sUpTex = SDL_CreateGPUTexture(sDev, &ci);
            sUpW = w;
            sUpH = h;
            if (sUpTex == NULL) {
                return 0;
            }
        }
        e.con0[0] = fbits(inW / (float)w);
        e.con0[1] = fbits(inH / (float)h);
        e.con0[2] = fbits(0.5f * inW / (float)w - 0.5f);
        e.con0[3] = fbits(0.5f * inH / (float)h - 0.5f);
        e.con1[0] = fbits(1.0f / texW);
        e.con1[1] = fbits(1.0f / texH);
        e.con1[2] = fbits(1.0f / texW);
        e.con1[3] = fbits(-1.0f / texH);
        e.con2[0] = fbits(-1.0f / texW);
        e.con2[1] = fbits(2.0f / texH);
        e.con2[2] = fbits(1.0f / texW);
        e.con2[3] = fbits(2.0f / texH);
        e.con3[0] = fbits(0.0f);
        e.con3[1] = fbits(4.0f / texH);
        e.con3[2] = e.con3[3] = 0;
        memset(e.origin, 0, sizeof(e.origin));
        filter_pass(cmd, sUpTex, sEasuPipe, srcTex, lin, &e, sizeof(e), 0.0f, 0.0f, (float)w, (float)h, 0);
        memset(&r, 0, sizeof(r));
        r.con[0] = fbits(exp2f(-0.25f));
        r.origin[0] = (float)dx;
        r.origin[1] = (float)dy;
        filter_pass(cmd, swap, sRcasPipe, sUpTex, near, &r, sizeof(r), (float)dx, (float)dy, (float)w, (float)h, 1);
        return 1;
    }
    if (gsFilter == 4 && sSgsrPipe != NULL) { /* Snapdragon GSR: one pass */
        struct { float info[4], region[4]; } g = {{1.0f / texW, 1.0f / texH, texW, texH}, {inW / texW, inH / texH, 0.0f, 0.0f}};
        filter_pass(cmd, swap, sSgsrPipe, srcTex, lin, &g, sizeof(g), (float)dx, (float)dy, (float)w, (float)h, 1);
        return 1;
    }
    {   /* bilinear, sharp bilinear, FXAA (and FSR or GSR if their pipelines could not be made) */
        struct { float tex[4], region[4]; int32_t mode[4]; } u = {
            {1.0f / texW, 1.0f / texH, texW, texH}, {inW / texW, inH / texH, (float)w / inW, (float)h / inH},
            {gsFilter == 1 || gsFilter == 2 ? gsFilter : 0, 0, 0, 0}};
        filter_pass(cmd, swap, sPresentPipe, srcTex, lin, &u, sizeof(u), (float)dx, (float)dy, (float)w, (float)h, 1);
        return 1;
    }
}

/* The shown picture through the filter; 0 if the plain blit has to do it. */
static int show_filtered(SDL_GPUCommandBuffer *cmd, int best, SDL_GPUTexture *swap, Uint32 dx, Uint32 dy, Uint32 w, Uint32 h) {
    return show_filtered_tex(cmd, sTgCol[best], (float)sTW * SCALE, (float)sTH * SCALE, 512.0f * SCALE, 448.0f * SCALE, swap, dx, dy, w, h);
}

static void show_target(SDL_GPUCommandBuffer *cmd, int best, SDL_GPUTexture *swap, Uint32 sw, Uint32 sh) {
    SDL_GPUBlitInfo bl;
    float want = (float)Port_PageAspectMilli() / 1000.0f;
    Uint32 w = sw, h = sh;

    SDL_zero(bl);
    bl.source.texture = sTgCol[best];
    bl.source.w = 512 * SCALE;
    bl.source.h = 448 * SCALE;
    bl.destination.texture = swap;
    /* (The 512 x 448 buffer is not square-pixelled: it always fills a 4:3 or 16:9 screen.) */
    if ((float)sw > (float)sh * want) {
        w = (Uint32)((float)sh * want + 0.5f);
    } else {
        h = (Uint32)((float)sw / want + 0.5f);
    }
    bl.destination.x = (sw - w) / 2;
    bl.destination.y = (sh - h) / 2;
#ifdef __ANDROID__
    if (sh > sw + sw / 5) { /* portrait: the picture at the top, the controller's room under it */
        bl.destination.y = sh / 16;
    }
#endif
    bl.destination.w = w;
    bl.destination.h = h;
    bl.clear_color.a = 1.0f;
    bl.load_op = SDL_GPU_LOADOP_CLEAR;
    bl.filter = SDL_GPU_FILTER_LINEAR;
    if (!show_filtered(cmd, best, swap, bl.destination.x, bl.destination.y, w, h)) {
        SDL_BlitGPUTexture(cmd, &bl);
    }
    gUiPresentX = (int)bl.destination.x; /* the stage-name overlay maps game pixels through this rectangle */
    gUiPresentY = (int)bl.destination.y;
    gUiPresentW = (int)bl.destination.w;
    gUiPresentH = (int)bl.destination.h;
    sLastShown = best;
}

/* --- ZeroFG v1.3 GPU optical-flow frame generation (Vulkan / SDL3 GPU) ------------------------------------ */
static SDL_GPUGraphicsPipeline *sZfgPipe;
static int sZfgPipeState;     /* 0 uninitialized, 1 ready, -1 unavailable */
static int sZfgIdx;           /* next slot to write (0 or 1) */
static int sZfgPrevIdx, sZfgCurrIdx;
static float sZfgFirstPhase;  /* >0: vk_frame_end presents this ZeroFG phase instead of raw target */

static int zfg_make(void) {
    SDL_GPUShader *fs;
    SDL_GPUColorTargetDescription cd;
    SDL_GPUGraphicsPipelineCreateInfo ci;
    if (sZfgPipeState != 0) {
        return sZfgPipeState > 0;
    }
    if (sDev == NULL || sWindow == NULL || sFxVs == NULL) {
        return 0;
    }
    fs = shader(kZerofgFragSpv, sizeof(kZerofgFragSpv), SDL_GPU_SHADERSTAGE_FRAGMENT, 2, 1);
    if (fs == NULL) {
        sZfgPipeState = -1;
        return 0;
    }
    SDL_zero(cd);
    SDL_zero(ci);
    cd.format = SDL_GPU_TEXTUREFORMAT_R8G8B8A8_UNORM;
    ci.vertex_shader = sFxVs;
    ci.fragment_shader = fs;
    ci.primitive_type = SDL_GPU_PRIMITIVETYPE_TRIANGLELIST;
    ci.rasterizer_state.fill_mode = SDL_GPU_FILLMODE_FILL;
    ci.rasterizer_state.cull_mode = SDL_GPU_CULLMODE_NONE;
    ci.rasterizer_state.enable_depth_clip = sGpuLite;
    ci.target_info.color_target_descriptions = &cd;
    ci.target_info.num_color_targets = 1;
    sZfgPipe = SDL_CreateGPUGraphicsPipeline(sDev, &ci);
    SDL_ReleaseGPUShader(sDev, fs);
    sZfgPipeState = sZfgPipe != NULL ? 1 : -1;
    fprintf(stderr, "bt3: ZeroFG v1.3 GPU pipeline: %s\n", sZfgPipe != NULL ? "ready" : SDL_GetError());
    return sZfgPipeState > 0;
}

static int zfg_ensure(Uint32 w, Uint32 h) {
    extern int gsZeroFgProfile;
    /* L2-cache-friendly history cap by profile (real frames still present full 2x-4x native via show_target). */
    Uint32 capW = gsZeroFgProfile <= 0 ? 512u : gsZeroFgProfile == 1 ? 640u : 768u;
    Uint32 capH = gsZeroFgProfile <= 0 ? 448u : gsZeroFgProfile == 1 ? 560u : 672u;
    if (w > capW) { w = capW; }
    if (h > capH) { h = capH; }
    if (w < 64) { w = 64; }
    if (h < 64) { h = 64; }
    if (sZfgTex[0] != NULL && sZfgTex[1] != NULL && sZfgOut != NULL && sZfgW == w && sZfgH == h) {
        return 1;
    }
    for (int i = 0; i < 2; i++) {
        if (sZfgTex[i] != NULL) {
            SDL_ReleaseGPUTexture(sDev, sZfgTex[i]);
            sZfgTex[i] = NULL;
        }
    }
    if (sZfgOut != NULL) {
        SDL_ReleaseGPUTexture(sDev, sZfgOut);
        sZfgOut = NULL;
    }
    SDL_GPUTextureCreateInfo ci;
    SDL_zero(ci);
    ci.type = SDL_GPU_TEXTURETYPE_2D;
    ci.format = SDL_GPU_TEXTUREFORMAT_R8G8B8A8_UNORM;
    ci.usage = SDL_GPU_TEXTUREUSAGE_COLOR_TARGET | SDL_GPU_TEXTUREUSAGE_SAMPLER;
    ci.width = w;
    ci.height = h;
    ci.layer_count_or_depth = 1;
    ci.num_levels = 1;
    sZfgTex[0] = SDL_CreateGPUTexture(sDev, &ci);
    sZfgTex[1] = SDL_CreateGPUTexture(sDev, &ci);
    sZfgOut = SDL_CreateGPUTexture(sDev, &ci);
    sZfgW = w;
    sZfgH = h;
    sZfgReady = 0;
    sZfgIdx = 0;
    return sZfgTex[0] != NULL && sZfgTex[1] != NULL && sZfgOut != NULL;
}

static void zfg_capture(SDL_GPUCommandBuffer *cmd, int best) {
    Uint32 inW = (Uint32)(512 * SCALE), inH = (Uint32)(448 * SCALE);
    SDL_GPUBlitInfo bl;
    if (!zfg_ensure(inW, inH)) {
        return;
    }
    SDL_zero(bl);
    bl.source.texture = sTgCol[best];
    bl.source.w = inW;
    bl.source.h = inH;
    bl.destination.texture = sZfgTex[sZfgIdx];
    bl.destination.w = sZfgW;
    bl.destination.h = sZfgH;
    bl.load_op = SDL_GPU_LOADOP_DONT_CARE;
    bl.filter = SDL_GPU_FILTER_LINEAR;
    SDL_BlitGPUTexture(cmd, &bl);
    sZfgPrevIdx = sZfgIdx ^ 1;
    sZfgCurrIdx = sZfgIdx;
    sZfgIdx ^= 1;
    if (sZfgReady < 2) {
        sZfgReady++;
    }
}

static void zfg_present_pass(SDL_GPUCommandBuffer *cmd, SDL_GPUTexture *swap, Uint32 sw, Uint32 sh, float phase, int cut) {
    extern int gsZeroFgProfile;
    float want = (float)Port_PageAspectMilli() / 1000.0f;
    Uint32 w = sw, h = sh, dx, dy;
    SDL_GPUColorTargetInfo ct;
    SDL_GPUTextureSamplerBinding tb[2];
    SDL_GPUViewport vp;
    SDL_GPURenderPass *pass;
    struct { float p[4]; float invSize[4]; } uni;

    if ((float)sw > (float)sh * want) {
        w = (Uint32)((float)sh * want + 0.5f);
    } else {
        h = (Uint32)((float)sw / want + 0.5f);
    }
    dx = (sw - w) / 2;
    dy = (sh - h) / 2;
#ifdef __ANDROID__
    if (sh > sw + sw / 5) {
        dy = sh / 16;
    }
#endif
    /* Synthesize intermediate frame at exact history resolution (sZfgW x sZfgH) — 6x-9x fewer fragment
       invocations than full 1080p/1220p swapchain — then hardware-blit linearly to the swapchain. */
    SDL_zero(ct);
    ct.texture = sZfgOut;
    ct.load_op = SDL_GPU_LOADOP_DONT_CARE;
    ct.store_op = SDL_GPU_STOREOP_STORE;
    pass = SDL_BeginGPURenderPass(cmd, &ct, 1, NULL);
    SDL_BindGPUGraphicsPipeline(pass, sZfgPipe);
    vp.x = 0.0f; vp.y = 0.0f; vp.w = (float)sZfgW; vp.h = (float)sZfgH; vp.min_depth = 0.0f; vp.max_depth = 1.0f;
    SDL_SetGPUViewport(pass, &vp);
    tb[0].texture = sZfgTex[sZfgPrevIdx];
    tb[0].sampler = sSamplers[7]; /* linear clamp */
    tb[1].texture = sZfgTex[sZfgCurrIdx];
    tb[1].sampler = sSamplers[7];
    SDL_BindGPUFragmentSamplers(pass, 0, tb, 2);
    uni.p[0] = phase;
    uni.p[1] = (float)gsZeroFgProfile;
    uni.p[2] = cut ? 1.0f : 0.0f;
    uni.p[3] = 0.0f;
    uni.invSize[0] = 1.0f / (float)sZfgW;
    uni.invSize[1] = 1.0f / (float)sZfgH;
    uni.invSize[2] = 0.0f;
    uni.invSize[3] = 0.0f;
    SDL_PushGPUFragmentUniformData(cmd, 0, &uni, sizeof(uni));
    SDL_DrawGPUPrimitives(pass, 3, 1, 0, 0);
    SDL_EndGPURenderPass(pass);
    if (!show_filtered_tex(cmd, sZfgOut, (float)sZfgW, (float)sZfgH, (float)sZfgW, (float)sZfgH, swap, dx, dy, w, h)) {
        SDL_GPUBlitInfo bl;
        SDL_zero(bl);
        bl.source.texture = sZfgOut;
        bl.source.w = sZfgW;
        bl.source.h = sZfgH;
        bl.destination.texture = swap;
        bl.destination.x = dx;
        bl.destination.y = dy;
        bl.destination.w = w;
        bl.destination.h = h;
        bl.load_op = SDL_GPU_LOADOP_CLEAR;
        bl.clear_color.a = 1.0f;
        bl.filter = SDL_GPU_FILTER_LINEAR;
        SDL_BlitGPUTexture(cmd, &bl);
    }
    gUiPresentX = (int)dx;
    gUiPresentY = (int)dy;
    gUiPresentW = (int)w;
    gUiPresentH = (int)h;
}

int GsGpu_ZeroFgActive(void) {
    extern int gsZeroFg;
    extern int Port_NetActive(void);
    return sDev != NULL && sWindow != NULL && gsZeroFg >= 2 && !Port_NetActive() && zfg_make();
}

void GsGpu_ZeroFgSetFirstPhase(float phase) {
    sZfgFirstPhase = phase;
}

void GsGpu_ZeroFgReset(void) {
    sZfgReady = 0;
    sZfgFirstPhase = 0.0f;
}

static uint64_t sHb[6], sHbPass, sHbCopy;
static unsigned sHbN;
static void gpu_lost_check(void);

int GsGpu_ZeroFgShow(float phase, int cut) {
    SDL_GPUCommandBuffer *cmd;
    SDL_GPUTexture *swap = NULL;
    Uint32 sw = 0, sh = 0;

    if (sDev == NULL || sWindow == NULL || sLastShown < 0 || !window_ready()) {
        return 0;
    }
    cmd = SDL_AcquireGPUCommandBuffer(sDev);
    if (cmd == NULL) {
        return 0;
    }
    present_apply();
    if (!SDL_WaitAndAcquireGPUSwapchainTexture(cmd, sWindow, &swap, &sw, &sh)) {
        gpu_lost_check();
        SDL_SubmitGPUCommandBuffer(cmd);
        return 0;
    }
    if (swap != NULL) {
        if (phase >= 0.995f || sZfgReady < 2 || sZfgPipe == NULL) {
            show_target(cmd, sLastShown, swap, sw, sh);
        } else {
            zfg_present_pass(cmd, swap, sw, sh, phase, cut);
        }
        overlay_replay_ret(cmd, swap, sw, sh, sLastShown);
        Ui_Draw(cmd, swap);
    }
    if (!SDL_SubmitGPUCommandBuffer(cmd)) {
        gpu_lost_check();
        return 0;
    }
    sHbN++;
    return 1;
}

static void gpu_lost_check(void); /* (below, with the frame's end) */

/* While the game is paused (the settings window open, plat_stub.c): the last picture again, with the window on it,
   and the window's events. The game itself does not run. */
int GsGpu_PauseFrame(void) {
    SDL_GPUCommandBuffer *cmd;
    SDL_GPUTexture *swap = NULL;
    Uint32 sw = 0, sh = 0;

#ifdef __ANDROID__
    if (sDev == NULL) {
        extern int GsGl_PauseFrame(void); /* gs_gl.c: the OpenGL ES renderer's */
        return GsGl_PauseFrame();
    }
#endif
    if (sDev == NULL || sWindow == NULL || sLastShown < 0) {
        return 0; /* (not this back end, or nothing shown yet: the game goes on) */
    }
    poll_events();
    cmd = SDL_AcquireGPUCommandBuffer(sDev);
    if (cmd == NULL) {
        return 0;
    }
    if (window_ready()) {
        present_apply();
    }
    if (window_ready()) {
        if (!SDL_WaitAndAcquireGPUSwapchainTexture(cmd, sWindow, &swap, &sw, &sh)) {
            gpu_lost_check(); /* (a lost chip here too: the paused picture would otherwise freeze the game) */
        } else if (swap != NULL) {
            show_target(cmd, sLastShown, swap, sw, sh);
            overlay_replay_ret(cmd, swap, sw, sh, sLastShown);
            Ui_Draw(cmd, swap);
        }
    }
    if (!SDL_SubmitGPUCommandBuffer(cmd)) {
        gpu_lost_check();
    }
    return 1;
}

/* The frame's clear, as the game draws it: an untextured, unblended black rectangle over the whole of its scissor,
   written whatever the depth test, at one depth (the first draw of a fight's picture: two triangles at the depth
   just above the farthest). Drawn, it is a pass of colour, alpha byte and depth over the whole picture through the
   shader that writes its own depth (8% of a fight frame on an integrated chip at 2x); the same values cleared by the
   render pass cost next to nothing. `depth`: what gs.frag would have written (its rounding to the depth buffer's
   whole numbers, worked out the same way). The whole texture is cleared, not only the scissor: nothing of a
   picture lies outside it (every draw on it is held inside), and outside it only the depth differs, which nothing
   reads. BT3_FAST_CLEAR=0: drawn as before. */
static int clear_draw(const GsDraw *d, float *depth) {
    static int on = -1;
    uint32_t key, j;
    const Vtx *v;
    float x0, y0, x1, y1, z;

    if (on < 0) { on = getenv("BT3_FAST_CLEAR") != NULL ? atoi(getenv("BT3_FAST_CLEAR")) : 1; }
    if (!on || d->native || d->vu || d->wall || d->mode[0] != 0 || d->mode[3] != 0 || d->misc[1] != 0.0f || d->misc[2] != 0.0f ||
        d->count != 6 || d->scissor[0] != 0 || d->scissor[1] != 0) {
        return 0;
    }
    key = sPipes[d->pipeline].key;
    /* no blending, depth test "always" (1), depth written, all four channels, GS vertices, no stencil */
    if ((key & 0x3FFu) != 0 || ((key >> 10) & 3) != 1 || !((key >> 12) & 1) || ((key >> 16) & 0xF) != 0xF || ((key >> 20) & 3) != 0 ||
        (key & (1u << 24)) != 0) {
        return 0;
    }
    v = &gsVerts[d->first];
    z = v[0].z;
    x0 = y0 = 1e9f;
    x1 = y1 = -1e9f;
    for (j = 0; j < 6; j++) {
        if (v[j].r != 0 || v[j].g != 0 || v[j].b != 0 || v[j].a != 0 || v[j].z != z) {
            return 0;
        }
        if (v[j].x < x0) { x0 = v[j].x; }
        if (v[j].x > x1) { x1 = v[j].x; }
        if (v[j].y < y0) { y0 = v[j].y; }
        if (v[j].y > y1) { y1 = v[j].y; }
    }
    /* the two triangles of the rectangle (0,0)..(x1,y1), and that rectangle is the scissor and the whole screen at
       least (a view of the split screen clears its half: a clear of the texture would take the other half too) */
    if (x0 != 0.0f || y0 != 0.0f || x1 < 512.0f || y1 < 448.0f ||
        x1 * (float)SCALE != (float)d->scissor[2] || y1 * (float)SCALE != (float)d->scissor[3] ||
        !(v[0].x != v[1].x || v[0].y != v[1].y) || (v[0].x == v[1].x && v[1].x == v[2].x) || (v[3].x == v[4].x && v[4].x == v[5].x)) {
        return 0;
    }
    {   /* the area of the two triangles together is the rectangle's: they do not overlap and leave nothing out */
        float a = 0.0f;
        int t;
        for (t = 0; t < 2; t++) {
            const Vtx *p = &v[t * 3];
            a += fabsf((p[1].x - p[0].x) * (p[2].y - p[0].y) - (p[2].x - p[0].x) * (p[1].y - p[0].y)) * 0.5f;
        }
        if (a != x1 * y1) {
            return 0;
        }
    }
    if (gsZMax > 0.0f && gsZMax < 2.0e7f) { /* (gs.frag, its end) */
        float zn = floorf(z * gsZMax), zq = zn / gsZMax;
        *depth = zq > z ? (zn - 1.0f) / gsZMax : zq;
    } else {
        *depth = z;
    }
    return 1;
}

/* The part of the alpha bytes that copy `k` (a native 4) has to hold: what the passes reading the copy (the table
   passes, the outline and the see-through tint) read before the next copy is taken. Each of them draws inside its
   scissor and reads its own place, the outline also up to 8 texels across and one PS2 pixel up and down: the
   scissors together, with that much more on every side. The whole buffer was copied, 2048 x 2048 at 2x, for a
   picture of 1024 x 896. 0 = no pass reads it: then the whole buffer, as before (BT3_AUX_COPY_WHOLE=1: always). */
static int aux_region(uint32_t k, int *rx, int *ry, int *rw, int *rh) {
    static int whole = -1;
    int W = sTW * SCALE, H = sTH * SCALE, m = 8 + 2 * SCALE, x0 = W, y0 = H, x1 = 0, y1 = 0, any = 0;
    uint32_t i;

    if (whole < 0) { whole = getenv("BT3_AUX_COPY_WHOLE") != NULL; }
    for (i = k + 1; !whole && i < gsDrawCount && gsDraws[i].native != 4; i++) {
        const GsDraw *d = &gsDraws[i];
        if (d->native == 3 || d->native == 1 || d->native == 2) {
            if (d->scissor[0] < x0) { x0 = d->scissor[0]; }
            if (d->scissor[1] < y0) { y0 = d->scissor[1]; }
            if (d->scissor[0] + d->scissor[2] > x1) { x1 = d->scissor[0] + d->scissor[2]; }
            if (d->scissor[1] + d->scissor[3] > y1) { y1 = d->scissor[1] + d->scissor[3]; }
            any = 1;
        }
    }
    if (whole || !any) {
        return 0;
    }
    x0 = x0 - m < 0 ? 0 : x0 - m;
    y0 = y0 - m < 0 ? 0 : y0 - m;
    x1 = x1 + m > W ? W : x1 + m;
    y1 = y1 + m > H ? H : y1 + m;
    if (x1 <= x0 || y1 <= y0) {
        return 0;
    }
    *rx = x0, *ry = y0, *rw = x1 - x0, *rh = y1 - y0;
    return 1;
}

/* Where each draw's alpha bytes are read again (aux_plan). A draw writes them as the GS does, into their own
   buffer next to the colour (sTgAux); they are read only by the copies a native 4 (for the outline and the
   see-through tint) and a native 5 (the destination alpha test) take, each of a known part of the buffer
   (aux_region, GsDraw_DateRegion). Past the last copy that covers a place, what a draw writes there is never
   read: the next frame of that buffer begins with its clear. An ultimate's flash, its rays and the aura's
   glow are drawn there, after the last copy of the whole screen (only the HUD's bars are tested later): some
   fifty additive layers over the whole picture in the heaviest frames, each pixel of them read and written
   again, the byte with it. So those draws, or the parts of them outside the places still read, are drawn with
   a pipeline that leaves the byte alone (key bit 26). The picture is the same. sAuxNeed: the rectangle (at
   SCALE) of each draw where its byte is read later, empty when nowhere. BT3_AUX_ALL=1: every draw writes it. */
static int16_t sAuxNeed[MAX_DRAWS][4];
static uint8_t sAuxBegan[MAX_TARGETS]; /* the previous frame of the buffer began with the clear */
static uint8_t sAuxEverRead[MAX_TARGETS]; /* 1 once any frame reads sTgAux[t] via native 4/5 */
static int aux_plan_on(void) { static int on = -1; if (on < 0) { on = getenv("BT3_AUX_ALL") == NULL; } return on; }
static void aux_plan(void) {
    int W = sTW * SCALE, H = sTH * SCALE, u[MAX_TARGETS][4], first[MAX_TARGETS], t;
    float z;
    uint32_t i;

    for (t = 0; t < MAX_TARGETS; t++) { first[t] = -1, u[t][0] = 0, u[t][1] = 0, u[t][2] = W, u[t][3] = H; }
    for (i = 0; i < gsDrawCount; i++) {
        const GsDraw *d = &gsDraws[i];
        if (d->target < 0 || d->target >= MAX_TARGETS) { continue; }
        if (d->native == 0 && first[d->target] < 0) { first[d->target] = (int)i; }
        if (d->native == 4 || d->native == 5) { sAuxEverRead[d->target] = 1; }
    }
    /* A buffer that does not begin with the clear, or did not the frame before: its bytes may be read in a frame
       to come before anything covers them, so everything is kept. Work buffers that never read aux (native 4/5)
       can safely skip sTgAux load+store on tile-based GPUs. */
    for (t = 0; t < MAX_TARGETS; t++) {
        int began;
        if (first[t] < 0) { continue; }
        began = clear_draw(&gsDraws[first[t]], &z);
        if ((began && sAuxBegan[t]) || !sAuxEverRead[t]) { u[t][0] = W, u[t][1] = H, u[t][2] = 0, u[t][3] = 0; }
        sAuxBegan[t] = (uint8_t)began;
    }
    for (i = gsDrawCount; i-- > 0;) {
        const GsDraw *d = &gsDraws[i];
        int *r = u[d->target], x0, y0, x1, y1;
        if (d->native == 4 || d->native == 5) {
            int rx, ry, rw, rh;
            if (d->native == 4 ? aux_region(i, &rx, &ry, &rw, &rh) : GsDraw_DateRegion(i, &rx, &ry, &rw, &rh)) {
                if (rx < r[0]) { r[0] = rx; }
                if (ry < r[1]) { r[1] = ry; }
                if (rx + rw > r[2]) { r[2] = rx + rw; }
                if (ry + rh > r[3]) { r[3] = ry + rh; }
            } else if (d->native == 4 && getenv("BT3_AUX_COPY_WHOLE") != NULL) { /* (the whole buffer copied: aux_region) */
                r[0] = 0, r[1] = 0, r[2] = W, r[3] = H;
            }
            continue;
        }
        if (d->native) {
            continue;
        }
        x0 = d->scissor[0], y0 = d->scissor[1], x1 = d->scissor[0] + d->scissor[2], y1 = d->scissor[1] + d->scissor[3];
        if (!d->vu) { /* its vertices' box (GS pixels), a pixel wider on every side */
            float bx0 = 1e9f, by0 = 1e9f, bx1 = -1e9f, by1 = -1e9f;
            uint32_t j;
            for (j = 0; j < d->count; j++) {
                const Vtx *v = &gsVerts[d->first + j];
                if (!(v->x == v->x) || !(v->y == v->y)) {
                    bx0 = -1e9f, by0 = -1e9f, bx1 = 1e9f, by1 = 1e9f;
                    break;
                }
                if (v->x < bx0) { bx0 = v->x; }
                if (v->x > bx1) { bx1 = v->x; }
                if (v->y < by0) { by0 = v->y; }
                if (v->y > by1) { by1 = v->y; }
            }
            if (d->count > 0 && bx0 > -1e6f && bx1 < 1e6f && by0 > -1e6f && by1 < 1e6f) {
                int b0 = (int)floorf(bx0 * (float)SCALE) - SCALE, c0 = (int)floorf(by0 * (float)SCALE) - SCALE;
                int b1 = (int)ceilf(bx1 * (float)SCALE) + SCALE, c1 = (int)ceilf(by1 * (float)SCALE) + SCALE;
                if (b0 > x0) { x0 = b0; }
                if (c0 > y0) { y0 = c0; }
                if (b1 < x1) { x1 = b1; }
                if (c1 < y1) { y1 = c1; }
            }
        }
#ifdef __ANDROID__
        sDrawBox[i][0] = (int16_t)x0, sDrawBox[i][1] = (int16_t)y0, sDrawBox[i][2] = (int16_t)x1, sDrawBox[i][3] = (int16_t)y1;
#endif
        if (r[0] > x0) { x0 = r[0]; }
        if (r[1] > y0) { y0 = r[1]; }
        if (r[2] < x1) { x1 = r[2]; }
        if (r[3] < y1) { y1 = r[3]; }
        if (x1 <= x0 || y1 <= y0) { x0 = y0 = x1 = y1 = 0; }
        sAuxNeed[i][0] = (int16_t)x0, sAuxNeed[i][1] = (int16_t)y0, sAuxNeed[i][2] = (int16_t)x1, sAuxNeed[i][3] = (int16_t)y1;
        if (clear_draw(d, &z)) { /* before the clear nothing of this buffer is read again */
            r[0] = W, r[1] = H, r[2] = 0, r[3] = 0;
        }
    }
#ifdef __ANDROID__
    sDrawBoxFrame = gGsFrame;
#endif
}
static int pipe_no_aux(int p) {
    if (sPipes[p].noAux == 0) {
        int q = pipe_get(sPipes[p].key | 1u << 26);
        sPipes[p].noAux = q >= 0 && sPipes[q].key == (sPipes[p].key | 1u << 26) && sPipes[q].p != NULL ? q + 1 : p + 1;
    }
    return sPipes[p].noAux - 1;
}

/* ---- Lightweight signal-safe circular Flight Recorder for VK_ERROR_DEVICE_LOST diagnostics ---- */
typedef struct {
    uint32_t frame;
    uint32_t draws;
    uint32_t pipeKey;
    uint16_t stage; /* 1=acquire, 2=upload, 3=replay, 4=submit, 5=present */
    uint8_t scale4;
    uint8_t thermal;
} FlightEntry;
#define FLIGHT_CAP 64u
static FlightEntry sFlight[FLIGHT_CAP];
static volatile uint32_t sFlightHead;

static void flight_mark(uint16_t stage, uint32_t draws, uint32_t pipeKey) {
    uint32_t idx = sFlightHead++ & (FLIGHT_CAP - 1u);
    sFlight[idx].frame = gGsFrame;
    sFlight[idx].draws = draws;
    sFlight[idx].pipeKey = pipeKey;
    sFlight[idx].stage = stage;
    sFlight[idx].scale4 = (uint8_t)gsScale4;
    sFlight[idx].thermal = (uint8_t)GsAdpf_ThermalLevel();
}

#ifdef __ANDROID__
static void flight_write_u32(int fd, uint32_t v, int hex) {
    char buf[16];
    int n = 0;
    if (hex) {
        static const char hx[] = "0123456789abcdef";
        for (int s = 28; s >= 0; s -= 4) buf[n++] = hx[(v >> s) & 15u];
    } else {
        char tmp[16];
        int k = 0;
        if (v == 0) tmp[k++] = '0';
        while (v > 0) { tmp[k++] = (char)('0' + (v % 10u)); v /= 10u; }
        while (k > 0) buf[n++] = tmp[--k];
    }
    (void)write(fd, buf, (size_t)n);
}

static void flight_write_str(int fd, const char *s) {
    size_t n = 0;
    if (!s) return;
    while (s[n]) n++;
    if (n) (void)write(fd, s, n);
}

static void flight_dump(const char *what, const char *why) {
    int fd = open("vk_device_lost.log", O_WRONLY | O_CREAT | O_TRUNC, 0644);
    int fds[2] = { 2, fd };
    for (int f = 0; f < 2; f++) {
        int out = fds[f];
        if (out < 0) continue;
        flight_write_str(out, "=== VK_ERROR_DEVICE_LOST FLIGHT RECORDER ===\nreason: ");
        flight_write_str(out, what ? what : "");
        flight_write_str(out, " (");
        flight_write_str(out, why ? why : "");
        flight_write_str(out, ")\n");
        uint32_t head = sFlightHead;
        uint32_t start = head > FLIGHT_CAP ? head - FLIGHT_CAP : 0;
        for (uint32_t k = start; k < head; k++) {
            const FlightEntry *e = &sFlight[k & (FLIGHT_CAP - 1u)];
            flight_write_str(out, "  f="); flight_write_u32(out, e->frame, 0);
            flight_write_str(out, " st="); flight_write_u32(out, e->stage, 0);
            flight_write_str(out, " d="); flight_write_u32(out, e->draws, 0);
            flight_write_str(out, " s4="); flight_write_u32(out, e->scale4, 0);
            flight_write_str(out, " th="); flight_write_u32(out, e->thermal, 0);
            flight_write_str(out, " pk=0x"); flight_write_u32(out, e->pipeKey, 1);
            flight_write_str(out, "\n");
        }
    }
    if (fd >= 0) close(fd);
}
#endif

static SDL_GPUTransferBuffer *sUpBuf;
static uint32_t sUpBufSize, sUpSmallFrames;
static SDL_GPUTransferBuffer *sMovieTb;
static uint32_t sMovieIdleFrames;

static void staging_trim(int aggressive) {
    if (sDev == NULL) return;
    if (sUpBuf != NULL && (aggressive || (sUpBufSize > (4u << 20) && sUpSmallFrames >= 60))) {
        SDL_ReleaseGPUTransferBuffer(sDev, sUpBuf);
        sUpBuf = NULL;
        sUpBufSize = 0;
        sUpSmallFrames = 0;
    }
    if (sMovieTb != NULL && (aggressive || sMovieIdleFrames >= 60)) {
        SDL_ReleaseGPUTransferBuffer(sDev, sMovieTb);
        sMovieTb = NULL;
        sMovieIdleFrames = 0;
    }
}

/* The graphics chip lost (VK_ERROR_DEVICE_LOST: the driver gave the device up after a hang or a fault; a TECNO KI5k,
   Mali-G57, in BT4 at the end of a long fight at 53% speed, 1.1.0): nothing works on it again, and the game stood
   frozen on its last picture for good. It ends instead, as the port ends on its other fatal errors, with a line the
   launcher knows at its next start (LastRun.kt: a lighter graphics profile or a lower resolution suggested). The wait
   gives the loader's log thread (a pipe read on a thread of its own) time to write the line into bt3_log.txt. */
static void gpu_gone(const char *what, const char *why) {
#ifdef __ANDROID__
    flight_dump(what, why);
#endif
    fprintf(stderr, "bt3: the graphics chip %s (%s): the game ends\n", what, why != NULL ? why : "");
    fflush(stderr);
    SDL_Delay(300);
    _Exit(2);
}

/* After a call that failed: was it the device itself? (SDL says which Vulkan error, e.g. "vkWaitForFences
   VK_ERROR_DEVICE_LOST"; a window going away, a swapchain to make again, are not that.) */
static void gpu_lost_check(void) {
    const char *e = SDL_GetError();
    if (e != NULL && strstr(e, "VK_ERROR_DEVICE_LOST") != NULL) {
        gpu_gone("stopped working", e);
    }
}

/* the heartbeat's sums (declared above near ZeroFG so generated frames are counted too) */

static void vk_frame_end(void) {
    dead_tex_release(0); /* (the textures given back two pictures ago and more) */
    SDL_GPUCommandBuffer *cmd;
    SDL_GPUCopyPass *copy;
    SDL_GPURenderPass *pass = NULL;
    SDL_GPUTexture *swap = NULL;
    SDL_Event ev;
    Uint32 sw = 0, sh = 0;
    int cur = -1, best = -1, bound = -1, i;
    bool acquired;
    uint64_t sEndT[6];
    int lastPipe = -1, lastUni = -1, lastSampler = -1, haveFu = 0, haveScissor = 0, pipe, split; /* what the pass has set (the replay loop) */
    int broke = 0; /* what ended the last pass (sPassWhy) */
    int shadowRef = 1; /* the stencil reference of the flat-shadow run being drawn */
    int passStencil = 0; /* the pass began with its stencil cleared */
    int passNoDepth = 0; /* the pass has no depth buffer (its draws take pipe_depthless) */
    int passNoAlpha = 0; /* the pass has no R8 aux color target (its draws take pipe_no_aux_target) */
    static int depthless = -1; /* BT3_GPU_DEPTHLESS=0/1, setting "depthless_passes" (0 automatic: on, 1 on, 2 off) */
    static int auxless = -1;   /* BT3_GPU_AUXLESS=0/1: single-color-target passes when aux is unused (default on) */
    static int shadowBreak = -1; /* BT3_GPU_SHADOW_BREAK=1: a new render pass for every run of shadows (as before) */
    SDL_GPUTexture *lastTex = NULL;
    struct { int32_t mode[4]; float misc[4]; float rect[4]; float orig[4]; float extra[4]; } lastFu;
    int lastScissor[4];
    float lastBlend = -1.0f;
    uint32_t n;
    uint32_t fitV = 0, fitI = 0; /* the GS vertices and the vertex programs' indices the GPU's buffers took this frame */
    int fitVuOk = 0;

    (void)ev;
    cache_env_flags();
    fx_frame();
    if (shadowBreak < 0) {
        shadowBreak = getenv("BT3_GPU_SHADOW_BREAK") != NULL;
    }
    if (depthless < 0) {
        const char *e = getenv("BT3_GPU_DEPTHLESS");
        depthless = e != NULL ? atoi(e) != 0 : Port_Setting("depthless_passes", 0) != 2;
        fprintf(stderr, "bt3: render passes without the depth buffer where it is not used: %s\n", depthless ? "on" : "off");
    }
    if (auxless < 0) {
        const char *e = getenv("BT3_GPU_AUXLESS");
        auxless = e != NULL ? atoi(e) != 0 : 1;
        fprintf(stderr, "bt3: render passes without the aux target where it is not used: %s\n", auxless ? "on" : "off");
    }
    poll_events();
#ifdef __ANDROID__
    static unsigned hbFrame = ~0u; /* (smooth motion shows a frame twice: one heartbeat for it) */
    static uint64_t hbStopNs, hbPrevNs; /* the heartbeat's time without pictures (below) */
    static unsigned hbStopBlanks, hbPrevBlank;
    {   /* no picture for over a second (the game paused under its menu, a loading, the app in the background): left
           out of the speed below, its time and whatever blanks went by in it */
        extern unsigned gPortLiveBlanks; /* plat_stub.c: the blanks the game went through in real time */
        uint64_t t = SDL_GetTicksNS();
        if (hbPrevNs != 0 && t - hbPrevNs > 1000000000ull) {
            hbStopNs += t - hbPrevNs;
            hbStopBlanks += gPortLiveBlanks - hbPrevBlank;
        }
        hbPrevNs = t;
        hbPrevBlank = gPortLiveBlanks;
    }
    if (gGsFrame % 300 == 0 && gGsFrame != hbFrame && Port_Setting("perf_log", 1) != 0) {
        hbFrame = gGsFrame; /* a heartbeat in the log (adb logcat -s bt3): is the game running, and drawing? (the launcher's Debug page: perf_log) */
        extern unsigned gPortVBlanks, gPortLiveBlanks;
        extern int gPortInMenus; /* headless.c */
        static uint64_t lastNs;
        static unsigned lastBlank;
        uint64_t nowNs = SDL_GetTicksNS();
        fprintf(stderr, "bt3: alive: frame %u, game blank %u, %u draws (%u merged), %u vertices, %d targets, %d textures, scale4 %d\n", gGsFrame, gPortVBlanks,
                gsDrawCount, gGsMergedDraws, gsVertCount + gsVuVertCount, gsTargetCount, gsTexCount, gsScale4);
        /* how fast the game runs (60 game blanks a second is full speed) and where a frame's end spends its time, over
           the last 300 frames: the numbers a report about slowness needs, without BT3_GS_VERBOSE. Counted in the blanks
           the game went through in real time (gPortLiveBlanks, as the meter): gPortVBlanks is part of the game's state,
           which an online session's end brings back from before it, and counts its untimed start-up and re-runs; a
           span over those read "speed 669%" (1.1.0) */
        uint64_t ranNs = nowNs > lastNs + hbStopNs ? nowNs - lastNs - hbStopNs : 0;
        unsigned ranBlanks = gPortLiveBlanks - lastBlank > hbStopBlanks ? gPortLiveBlanks - lastBlank - hbStopBlanks : 0;
        if (lastNs != 0 && ranNs >= 100000000ull && sHbN > 0) {
            double secs = (double)ranNs / 1e9, bps = (double)ranBlanks / secs;
            fprintf(stderr, "bt3: speed %.0f%% (%.1f game blanks/s, %.1f pictures/s over %.1f s%s); per frame, ms: uploads %.2f, "
                            "draws %.2f, to the driver %.2f, waiting for the screen %.2f, showing %.2f, presenting %.2f; "
                            "%.1f render passes, %.1f copies\n",
                    bps * 100.0 / 60.0, bps, (double)sHbN / secs, secs, Ui_Pauses() ? ", the menu was open" : gPortInMenus ? ", menus" : ", fight",
                    (double)sHb[0] / sHbN / 1e6, (double)sHb[1] / sHbN / 1e6, (double)sHb[5] / sHbN / 1e6, (double)sHb[2] / sHbN / 1e6,
                    (double)sHb[3] / sHbN / 1e6, (double)sHb[4] / sHbN / 1e6, (double)sHbPass / sHbN, (double)sHbCopy / sHbN);
        }
        memset(sHb, 0, sizeof(sHb));
        sHbN = 0;
        sHbPass = sHbCopy = 0;
        lastNs = nowNs;
        lastBlank = gPortLiveBlanks;
        hbStopNs = 0;
        hbStopBlanks = 0;
    }
#endif
    if (sEnvVerbose && gGsFrame % 30 == 0) {
        fprintf(stderr, "gpu: frame %u: %u draws, %u vertices, %d targets, %d textures, %d pipelines, %u primitives of PS2-only passes dropped, %u native effects\n",
                gGsFrame, gsDrawCount, gsVertCount + gsVuVertCount, gsTargetCount, gsTexCount, sPipeCount, gsSkipped, gsNative);
    }
    if (sEnvCut && (int)gGsFrame == atoi(getenv("BT3_GPU_CUT")) && strchr(getenv("BT3_GPU_CUT"), ':') != NULL) {
        /* BT3_GPU_CUT=<frame>:<n>: only the first n draws of that frame (finding the draw that spoils a picture) */
        uint32_t n = (uint32_t)atoi(strchr(getenv("BT3_GPU_CUT"), ':') + 1);
        fprintf(stderr, "cut: frame %u has %u draws, keeping %u\n", gGsFrame, gsDrawCount, n < gsDrawCount ? n : gsDrawCount);
        if (n < gsDrawCount) {
            const GsDraw *d = &gsDraws[n];
            fprintf(stderr, "cut: first dropped draw: native %d target %d (fbp %03x) vu %d count %u tex_is_target %d mode %d %d %d %d\n", d->native,
                    d->target, d->target >= 0 ? gsTargets[d->target].fbp : 0, d->vu, d->count, d->tex_is_target, d->mode[0], d->mode[1], d->mode[2], d->mode[3]);
            gsDrawCount = n;
        }
    }
    if (sEnvDump && (int)gGsFrame == atoi(getenv("BT3_GPU_DUMP")) && strchr(getenv("BT3_GPU_DUMP"), ':') != NULL) {
        /* BT3_GPU_DUMP=<frame>:<n>: every vertex of that frame's draw n (one the game transformed itself) */
        uint32_t k = (uint32_t)atoi(strchr(getenv("BT3_GPU_DUMP"), ':') + 1), j;
        if (k < gsDrawCount && !gsDraws[k].native && !gsDraws[k].vu) {
            const GsDraw *d = &gsDraws[k];
            fprintf(stderr, "dump: draw %u: %u vertices, pipeline key %08x, mode %d %d %d %d\n", k, d->count, sPipes[d->pipeline].key, d->mode[0], d->mode[1], d->mode[2], d->mode[3]);
            for (j = 0; j < d->count; j++) {
                const Vtx *v = &gsVerts[d->first + j];
                fprintf(stderr, "dump: %3u (%.2f, %.2f) z %.9f st %.4f %.4f q %.5f rgba %u %u %u %u\n", j, v->x, v->y, v->z, v->s, v->t, v->q, v->r, v->g, v->b, v->a);
            }
        }
    }
    if (sEnvTail && (int)gGsFrame == atoi(getenv("BT3_GPU_TAIL"))) { /* the frame's last draws */
        uint32_t k;
        for (k = gsDrawCount > 14 ? gsDrawCount - 14 : 0; k < gsDrawCount; k++) {
            const GsDraw *d = &gsDraws[k];
            fprintf(stderr, "tail: draw %u native %d target %d vu %d first %u count %u pipeline key %08x mode %d %d %d %d misc %.0f %.0f %.0f %.0f x %.1f..\n",
                    k, d->native, d->target, d->vu, d->first, d->count, d->native ? 0 : sPipes[d->pipeline].key, d->mode[0], d->mode[1], d->mode[2],
                    d->mode[3], d->misc[0], d->misc[1], d->misc[2], d->misc[3], d->native || d->vu ? 0.0f : gsVerts[d->first].x);
            if (!d->native && !d->vu && d->count <= 12 && k + 3 >= gsDrawCount) {
                uint32_t j;
                for (j = 0; j < d->count; j++) {
                    const Vtx *v = &gsVerts[d->first + j];
                    fprintf(stderr, "tail:    (%.1f, %.1f) z %.6f st %.4f %.4f q %.3f rgba %u %u %u %u\n", v->x, v->y, v->z, v->s, v->t, v->q, v->r, v->g, v->b, v->a);
                }
            }
        }
    }
    sEndT[0] = gpu_now();
    {
        int wantAniso = Remaster_AnisoLevel();
        if (wantAniso != sSamplerAniso && sDev != NULL) {
            SDL_WaitForGPUIdle(sDev);
            gpu_rebuild_samplers(wantAniso);
        }
    }
    {
        extern int gPortInMenus;
        static int sPrevInMenus = 1;
        if (!sPrevInMenus && gPortInMenus) {
            staging_trim(1);
            dead_tex_release(1);
        }
        sPrevInMenus = gPortInMenus;
    }
    flight_mark(1, gsDrawCount, 0);
    cmd = SDL_AcquireGPUCommandBuffer(sDev);
    /* uploads: this frame's vertices and the textures decoded for it */
    /* (the buffers grown first where this frame needs more: gpu_buf_grow; what still does not fit is not drawn) */
    fitV = gpu_buf_grow(&sVbuf, &sVxfer, &sVbufCap, gsVertCount * (uint32_t)sizeof(Vtx), SDL_GPU_BUFFERUSAGE_VERTEX,
                        MAX_VERTS * sizeof(Vtx)) ? gsVertCount : sVbufCap / (uint32_t)sizeof(Vtx);
    fitVuOk = gpu_buf_grow(&sVuVbuf, &sVuXfer, &sVuVbufCap, gsVuVertCount * 48u, SDL_GPU_BUFFERUSAGE_VERTEX, MAX_VU_VERTS * 48);
    fitI = gpu_buf_grow(&sVuIbuf, &sVuIXfer, &sVuIbufCap, gsVuIdxCount * (uint32_t)sizeof(uint32_t), SDL_GPU_BUFFERUSAGE_INDEX,
                        MAX_VU_IDX * sizeof(uint32_t)) ? gsVuIdxCount : sVuIbufCap / (uint32_t)sizeof(uint32_t);
    copy = SDL_BeginGPUCopyPass(cmd);
    if (fitV != 0) {
        SDL_GPUTransferBufferLocation src;
        SDL_GPUBufferRegion dst;
        void *p = SDL_MapGPUTransferBuffer(sDev, sVxfer, true);
        if (p != NULL) {
            memcpy(p, gsVerts, fitV * sizeof(Vtx));
            SDL_UnmapGPUTransferBuffer(sDev, sVxfer);
            src.transfer_buffer = sVxfer;
            src.offset = 0;
            dst.buffer = sVbuf;
            dst.offset = 0;
            dst.size = fitV * sizeof(Vtx);
            SDL_UploadToGPUBuffer(copy, &src, &dst, true);
        } else {
            fitV = 0;
        }
    }
    if (gsVuVertCount != 0 && fitVuOk) {
        SDL_GPUTransferBufferLocation src;
        SDL_GPUBufferRegion dst;
        void *p = SDL_MapGPUTransferBuffer(sDev, sVuXfer, true);
        if (p != NULL) {
            memcpy(p, gsVuVerts, gsVuVertCount * 48);
            SDL_UnmapGPUTransferBuffer(sDev, sVuXfer);
            src.transfer_buffer = sVuXfer;
            src.offset = 0;
            dst.buffer = sVuVbuf;
            dst.offset = 0;
            dst.size = gsVuVertCount * 48;
            SDL_UploadToGPUBuffer(copy, &src, &dst, true);
        } else {
            fitVuOk = 0;
        }
    }
    if (fitI != 0) {
        SDL_GPUTransferBufferLocation src;
        SDL_GPUBufferRegion dst;
        void *p = SDL_MapGPUTransferBuffer(sDev, sVuIXfer, true);
        if (p != NULL) {
            memcpy(p, gsVuIdx, fitI * sizeof(uint32_t));
            SDL_UnmapGPUTransferBuffer(sDev, sVuIXfer);
            src.transfer_buffer = sVuIXfer;
            src.offset = 0;
            dst.buffer = sVuIbuf;
            dst.offset = 0;
            dst.size = fitI * sizeof(uint32_t);
            SDL_UploadToGPUBuffer(copy, &src, &dst, true);
        } else {
            fitI = 0;
        }
    }
    /* The frame's textures through one upload buffer, each level at its own offset (16-byte aligned), mapped
       once: a buffer made, mapped and let go for every level (a pack's picture has up to 11) cost the frame and
       the driver's hand-over after it most of a large pack's time. The buffer stays and grows; SDL hands a
       fresh one (cycle) while the last frame's is still being read. Grown past 4 MB by a load, it is let go once
       120 frames in a row needed no more than that: kept, the load's peak (and SDL's cycled copies of it) stayed in
       the phone's memory for the rest of the run. */
    uint32_t upTotal = 0;
    for (i = 0; i < sPendingCount; i++) {
        upTotal += ((sPending[i].bytes ? sPending[i].bytes : sPending[i].w * sPending[i].h * 4) + 15) & ~15u;
    }
    sUpSmallFrames = upTotal <= (4u << 20) ? sUpSmallFrames + 1 : 0;
    staging_trim(0);
    if (sPendingCount != 0) {
        flight_mark(2, (uint32_t)sPendingCount, upTotal);
        uint32_t total = upTotal, at = 0;
        uint8_t *p;
        if (sUpBuf == NULL || total > sUpBufSize) {
            SDL_GPUTransferBufferCreateInfo ti;
            if (sUpBuf != NULL) {
                SDL_ReleaseGPUTransferBuffer(sDev, sUpBuf);
            }
            SDL_zero(ti);
            ti.usage = SDL_GPU_TRANSFERBUFFERUSAGE_UPLOAD;
            ti.size = sUpBufSize = total > (4u << 20) ? (total + 0xFFFFF) & ~0xFFFFFu : 4u << 20;
            sUpBuf = SDL_CreateGPUTransferBuffer(sDev, &ti);
        }
        p = sUpBuf != NULL ? SDL_MapGPUTransferBuffer(sDev, sUpBuf, true) : NULL;
        for (i = 0; i < sPendingCount; i++) {
            uint32_t bytes = sPending[i].bytes ? sPending[i].bytes : sPending[i].w * sPending[i].h * 4;
            if (p != NULL) {
                SDL_GPUTextureTransferInfo src;
                SDL_GPUTextureRegion dst;
                memcpy(p + at, sPending[i].px, bytes);
                SDL_zero(src);
                src.transfer_buffer = sUpBuf;
                src.offset = at;
                SDL_zero(dst);
                dst.texture = sPending[i].tex;
                dst.mip_level = sPending[i].level;
                dst.w = sPending[i].w;
                dst.h = sPending[i].h;
                dst.d = 1;
                SDL_UploadToGPUTexture(copy, &src, &dst, false);
                at += (bytes + 15) & ~15u;
            }
            free(sPending[i].px);
        }
        if (p != NULL) {
            SDL_UnmapGPUTransferBuffer(sDev, sUpBuf);
        }
    }
    sPendingCount = 0;
    /* A picture the game uploaded straight into a display buffer (a movie frame): from GS memory into a 512 x 448
       texture here, then scaled into that buffer's texture before the frame's draws (a fade goes on top). */
    if (gGsFbUploads == 0) {
        sMovieIdleFrames++;
    } else {
        sMovieIdleFrames = 0;
    }
    for (i = 0; i < 2; i++) {
        SDL_GPUTextureTransferInfo src;
        SDL_GPUTextureRegion dst;
        uint32_t *px, x, y, fbp = i ? 0x70 : 0;
        if (!(gGsFbUploads & (1u << i))) {
            continue;
        }
        if (sFbTex[i] == NULL) {
            SDL_GPUTextureCreateInfo ci;
            SDL_zero(ci);
            ci.type = SDL_GPU_TEXTURETYPE_2D;
            ci.format = SDL_GPU_TEXTUREFORMAT_R8G8B8A8_UNORM;
            ci.usage = SDL_GPU_TEXTUREUSAGE_SAMPLER;
            ci.width = sTW;
            ci.height = sTH;
            ci.layer_count_or_depth = 1;
            ci.num_levels = 1;
            sFbTex[i] = SDL_CreateGPUTexture(sDev, &ci);
        }
        if (sMovieTb == NULL) {
            SDL_GPUTransferBufferCreateInfo ti;
            SDL_zero(ti);
            ti.usage = SDL_GPU_TRANSFERBUFFERUSAGE_UPLOAD;
            ti.size = sTW * sTH * 4; /* (sTW, sTH are set once, at the start) */
            sMovieTb = SDL_CreateGPUTransferBuffer(sDev, &ti);
        }
        px = sMovieTb != NULL ? SDL_MapGPUTransferBuffer(sDev, sMovieTb, true) : NULL;
        if (px == NULL) {
            continue;
        }
        {   /* (the same pixels as Gs_VramRead(fbp * 32, 8, 0, x, y) | 0xFF000000 for each, a row at a time) */
            extern void Gs_ReadRect32(uint32_t bp, uint32_t bw, uint32_t w, uint32_t h, uint32_t *out, uint32_t orBits);
            (void)x;
            (void)y;
            Gs_ReadRect32(fbp * 32, 8, sTW, sTH, px, 0xFF000000u);
        }
        SDL_UnmapGPUTransferBuffer(sDev, sMovieTb);
        SDL_zero(src);
        src.transfer_buffer = sMovieTb;
        SDL_zero(dst);
        dst.texture = sFbTex[i];
        dst.w = sTW;
        dst.h = sTH;
        dst.d = 1;
        SDL_UploadToGPUTexture(copy, &src, &dst, false);
    }
    SDL_EndGPUCopyPass(copy);
    gGsFbUploads = 0;
    sEndT[1] = gpu_now();
    flight_mark(3, gsDrawCount, 0);
    /* replay the frame */
    lastPipe = lastUni = lastSampler = -1;
    if (aux_plan_on()) {
        aux_plan();
    }
    /* Passada 2: compute last depth/aux consumer per target so final passes can use STORE_OP_DONT_CARE,
       avoiding full-screen depth+aux DRAM writeback on Adreno GMEM and Mali tile memory. */
    int lastDepthUse[MAX_TARGETS], lastAuxUse[MAX_TARGETS];
    {
        int ti;
        for (ti = 0; ti < MAX_TARGETS; ti++) { lastDepthUse[ti] = -1; lastAuxUse[ti] = -1; }
        for (n = 0; n < gsDrawCount; n++) {
            const GsDraw *dd = &gsDraws[n];
            if (dd->target < 0 || dd->target >= MAX_TARGETS) { continue; }
            if (dd->native == 3 || dd->native == 6) {
                lastDepthUse[dd->target] = (int)n;
            } else if (dd->native == 4 || dd->native == 5) {
                lastAuxUse[dd->target] = (int)n;
            } else if (!dd->native && dd->pipeline >= 0 && dd->pipeline < sPipeCount) {
                uint32_t dk = sPipes[dd->pipeline].key;
                if (((dk >> 10) & 3) != 1 || ((dk >> 12) & 1) != 0 || (dk & (1u << 24)) != 0) {
                    lastDepthUse[dd->target] = (int)n;
                }
            }
        }
        /* Targets that do NOT begin with a clear may preserve depth/aux across frames: force STORE for safety. */
        for (ti = 0; ti < MAX_TARGETS; ti++) {
            if (!sAuxBegan[ti]) {
                lastDepthUse[ti] = (int)gsDrawCount;
                lastAuxUse[ti] = (int)gsDrawCount;
            }
        }
    }
    int ovlTarget = -1, ovlHasDate = 0;
    if (gsDrawCount > 0) {
        ovlTarget = gGsMainFbp >= 0 ? GsDraw_TargetGet((uint32_t)gGsMainFbp, 0) : -1;
        GsDraw_PrepareNativeUi(ovlTarget, vk_pipe_key);
        if (ovlTarget >= 0 && (gsOverlayCount > 0 || gsOverlayOn) && gsVertCount > 0) {
            uint32_t cnt = 0;
            int ok = 1;
            for (n = 0; n < gsDrawCount; n++) {
                if (GsDraw_InOverlay(n) && gsDraws[n].target == ovlTarget && !gsDraws[n].vu) {
                    if (gsDraws[n].native == 5 || (!gsDraws[n].native && gsDraws[n].misc[1] != 0.0f)) {
                        ovlHasDate = 1;
                    }
                }
            }
            for (n = 0; n < gsDrawCount; n++) {
                if (overlay_draw(n, ovlTarget, ovlHasDate)) {
                    if (cnt >= MAX_RET_OVL) {
                        ok = 0;
                        break;
                    }
                    sRetOvlDraws[cnt++] = gsDraws[n];
                }
            }
            if (ok && cnt > 0) {
                sRetOvlCount = cnt;
                sRetOvlTarget = ovlTarget;
                sRetOvlScale4 = gsScale4;
                sRetOvlHasDate = ovlHasDate;
                sRetOvlFitV = fitV;
            } else {
                ovlTarget = -1;
                sRetOvlCount = 0;
                sRetOvlTarget = -1;
            }
        } else {
            ovlTarget = -1;
            sRetOvlCount = 0;
            sRetOvlTarget = -1;
        }
    }
    for (n = 0; n < gsDrawCount; n++) {
        const GsDraw *d = &gsDraws[n];
        SDL_GPUBufferBinding vb;
        SDL_GPUTextureSamplerBinding ts;
        SDL_FColor bc;
        struct { int32_t mode[4]; float misc[4]; float rect[4]; float orig[4]; float extra[4]; } fu;
        int shadowStart;

        if (ovlTarget >= 0 && overlay_draw(n, ovlTarget, ovlHasDate)) {
            continue;
        }
        if (d->target < 0 || d->target >= gsTargetCount || sTgCol[d->target] == NULL || sTgAux[d->target] == NULL || sTgDep[d->target] == NULL) {
            continue;
        }

        if (d->native >= 100) { /* a picture uploaded into this display buffer (GsGpu_FbUpload): scaled into its texture */
            SDL_GPUBlitInfo bl;
            if (pass != NULL) {
                SDL_EndGPURenderPass(pass);
                pass = NULL;
            }
            cur = -1;
            broke = 7;
            SDL_zero(bl);
            bl.source.texture = sFbTex[d->native - 100];
            bl.source.w = sTW;
            bl.source.h = sTH;
            bl.destination.texture = sTgCol[d->target];
            bl.destination.w = sTW * SCALE;
            bl.destination.h = sTH * SCALE;
            bl.load_op = SDL_GPU_LOADOP_DONT_CARE;
            bl.filter = SDL_GPU_FILTER_LINEAR;
            if (sFbTex[d->native - 100] != NULL) {
                SDL_BlitGPUTexture(cmd, &bl);
                sCopyN++;
                gsTargets[d->target].cleared = 1;
            }
            continue;
        }
        if (d->native == 5) { /* the alpha bytes as they are now, for the draws that test them (TEST.DATE) */
            SDL_GPUCopyPass *cp;
            SDL_GPUTextureLocation from, to;
            int rx, ry, rw, rh, copy;
            static int always = -1; /* BT3_GPU_DATE_BREAK=1: the pass ends here even with nothing to copy (as before) */
            if (always < 0) {
                always = getenv("BT3_GPU_DATE_BREAK") != NULL;
            }
            /* Only what the draws that follow read (gs_draw.c). With nothing to copy the pass goes on: ending it
               cost a store and a load of every attachment for nothing (a tiled GPU's whole cost of a pass). */
            copy = gsTargets[d->target].cleared && GsDraw_DateRegion(n, &rx, &ry, &rw, &rh);
            {   /* BT3_GPU_NO_DATE_COPY=1: no copy at all (a wrong picture where DATE is tested: only for measuring what
                   the copies cost) */
                static int none = -1;
                if (none < 0) {
                    none = getenv("BT3_GPU_NO_DATE_COPY") != NULL;
                }
                if (none) {
                    continue;
                }
            }
            if (copy) {
                if (rx + rw > (int)(sTW * SCALE)) { rw = (int)(sTW * SCALE) - rx; } /* (the targets may be 512 x 512: sTW) */
                if (ry + rh > (int)(sTH * SCALE)) { rh = (int)(sTH * SCALE) - ry; }
                copy = rw > 0 && rh > 0;
            }
            if (!copy && !always && !passNoDepth && !passNoAlpha) { /* (a pass without depth or aux ends: what follows may need it) */
                continue;
            }
            if (pass != NULL) {
                SDL_EndGPURenderPass(pass);
                pass = NULL;
            }
            cur = -1;
            broke = 3;
            if (!copy) {
                continue;
            }
            sCopyN++;
            cp = SDL_BeginGPUCopyPass(cmd);
            SDL_zero(from);
            SDL_zero(to);
            from.texture = sTgAux[d->target];
            from.x = to.x = (Uint32)rx;
            from.y = to.y = (Uint32)ry;
            to.texture = sDateCopy;
            SDL_CopyGPUTextureToTexture(cp, &from, &to, (Uint32)rw, (Uint32)rh, 1, false);
            SDL_EndGPUCopyPass(cp);
            continue;
        }
        if (d->native == 4) { /* the ids as they are now (GfxPost_CopyAlphaToDepth): kept for the passes that index them */
            SDL_GPUCopyPass *cp;
            SDL_GPUTextureLocation from, to;
            if (!gsTargets[d->target].cleared) {
                continue;
            }
            if (pass != NULL) {
                SDL_EndGPURenderPass(pass);
                pass = NULL;
            }
            cur = -1;
            broke = 4;
            sCopyN++;
            cp = SDL_BeginGPUCopyPass(cmd);
            SDL_zero(from);
            SDL_zero(to);
            from.texture = sTgAux[d->target];
            to.texture = sAuxCopy;
            {
                int rx, ry, rw, rh;
                if (aux_region(n, &rx, &ry, &rw, &rh)) { /* only what the passes reading it read */
                    from.x = to.x = (Uint32)rx;
                    from.y = to.y = (Uint32)ry;
                    SDL_CopyGPUTextureToTexture(cp, &from, &to, (Uint32)rw, (Uint32)rh, 1, false);
                } else {
                    SDL_CopyGPUTextureToTexture(cp, &from, &to, sTW * SCALE, sTH * SCALE, 1, false);
                }
            }
            SDL_EndGPUCopyPass(cp);
            continue;
        }
        if (d->native == 3) { /* a table pass: both attachments, no depth; reads the depth texture or the alpha copy */
            SDL_GPUColorTargetInfo cts[2];
            SDL_GPUTextureSamplerBinding fs[3];
            SDL_FColor bc;
            SDL_Rect sc = { d->scissor[0], d->scissor[1], d->scissor[2], d->scissor[3] };
            float params[4] = {(float)d->src, d->misc[0], 0.0f, 0.0f};
            if (!gsTargets[d->target].cleared || d->pipeline < 0 || d->pipeline >= sPipeCount || sPipes[d->pipeline].p == NULL) { /* (no pipeline: pipeline_create) */
                continue;
            }
            if (pass != NULL) {
                SDL_EndGPURenderPass(pass);
                pass = NULL;
            }
            cur = -1;
            broke = 5;
            SDL_zero(cts);
            cts[0].texture = sTgCol[d->target];
            cts[0].load_op = SDL_GPU_LOADOP_LOAD;
            cts[0].store_op = SDL_GPU_STOREOP_STORE;
            cts[1] = cts[0];
            cts[1].texture = sTgAux[d->target];
            sPassN++;
            pass = SDL_BeginGPURenderPass(cmd, cts, 2, NULL);
            {
                SDL_GPUViewport vp = {0.0f, 0.0f, (float)(sTW * SCALE), (float)(sTH * SCALE), 0.0f, 1.0f};
                SDL_SetGPUViewport(pass, &vp);
            }
            SDL_BindGPUGraphicsPipeline(pass, sPipes[d->pipeline].p);
            bc.r = bc.g = bc.b = bc.a = d->blendc;
            SDL_SetGPUBlendConstants(pass, bc);
            fs[0].texture = sTgDep[d->target];
            fs[0].sampler = sSamplers[6];
            fs[1].texture = sAuxCopy;
            fs[1].sampler = sSamplers[6];
            fs[2].texture = (SDL_GPUTexture *)(uintptr_t)d->tex;
            fs[2].sampler = sSamplers[6];
            SDL_BindGPUFragmentSamplers(pass, 0, fs, 3);
            SDL_PushGPUFragmentUniformData(cmd, 0, params, sizeof(params));
            clamp_scissor(&sc);
            SDL_SetGPUScissor(pass, &sc);
            SDL_DrawGPUPrimitives(pass, 3, 1, 0, 0);
            SDL_EndGPURenderPass(pass);
            pass = NULL;
            continue;
        }
        if (d->native == 6) { /* a script mod's look: the picture copied, then drawn back over itself, changed */
            if (sGradePipe == NULL || !gsTargets[d->target].cleared) {
                continue;
            }
            if (pass != NULL) {
                SDL_EndGPURenderPass(pass);
                pass = NULL;
            }
            cur = -1;
            {
                Uint32 w = (Uint32)(sTW * SCALE), h = (Uint32)(sTH * SCALE);
                if (sGradeCopy == NULL || sGradeW != w || sGradeH != h) {
                    SDL_GPUTextureCreateInfo tci;
                    Uint32 m = w > h ? w : h;
                    if (sGradeCopy != NULL) { SDL_ReleaseGPUTexture(sDev, sGradeCopy); }
                    for (sGradeLevels = 1; (m >> sGradeLevels) > 0; sGradeLevels++) {
                    }
                    SDL_zero(tci);
                    tci.type = SDL_GPU_TEXTURETYPE_2D;
                    tci.format = SDL_GPU_TEXTUREFORMAT_R8G8B8A8_UNORM;
                    tci.usage = SDL_GPU_TEXTUREUSAGE_SAMPLER | SDL_GPU_TEXTUREUSAGE_COLOR_TARGET;
                    tci.width = w;
                    tci.height = h;
                    tci.layer_count_or_depth = 1;
                    tci.num_levels = 1; /* 60fps mobile opt: zero full-res mipmap generation! */
                    sGradeCopy = SDL_CreateGPUTexture(sDev, &tci);
                    sGradeW = w;
                    sGradeH = h;
                }
                if (sSmallAvg == NULL) {
                    SDL_GPUTextureCreateInfo sci;
                    SDL_zero(sci);
                    sci.type = SDL_GPU_TEXTURETYPE_2D;
                    sci.format = SDL_GPU_TEXTUREFORMAT_R8G8B8A8_UNORM;
                    sci.usage = SDL_GPU_TEXTUREUSAGE_SAMPLER | SDL_GPU_TEXTUREUSAGE_COLOR_TARGET;
                    sci.width = 64;
                    sci.height = 64;
                    sci.layer_count_or_depth = 1;
                    sci.num_levels = 1;
                    sSmallAvg = SDL_CreateGPUTexture(sDev, &sci);
                }
                if (sGradeCopy != NULL) {
                    SDL_GPUCopyPass *cp = SDL_BeginGPUCopyPass(cmd);
                    SDL_GPUTextureLocation from, to;
                    SDL_GPUColorTargetInfo ft;
                    SDL_GPUTextureSamplerBinding fs[3];
                    float params[28 + GS_LIGHTS * 8];
                    SDL_zero(from);
                    SDL_zero(to);
                    from.texture = sTgCol[d->target];
                    to.texture = sGradeCopy;
                    {
                        Uint32 cw = (Uint32)(512 * SCALE);
                        Uint32 ch = (Uint32)(448 * SCALE);
                        if (cw > w) cw = w;
                        if (ch > h) ch = h;
                        SDL_CopyGPUTextureToTexture(cp, &from, &to, cw, ch, 1, false);
                    }
                    SDL_EndGPUCopyPass(cp);
                    if (sSmallAvg != NULL && (d->mode[0] > 0 || gDrGradeR0[1] > 0.01f) && (sBalanceFresh || (gGsFrame & 7u) == 0u)) {
                        Uint32 cw = (Uint32)(512 * SCALE);
                        Uint32 ch = (Uint32)(448 * SCALE);
                        SDL_GPUBlitInfo bi;
                        SDL_GPUColorTargetInfo bt;
                        SDL_GPUTextureSamplerBinding bs;
                        SDL_FColor k;
                        float lod[4] = {0.0f, 1.0f, 1.0f, 0.0f};
                        if (cw > w) cw = w;
                        if (ch > h) ch = h;
                        SDL_zero(bi);
                        bi.source.texture = sTgCol[d->target];
                        bi.source.w = cw;
                        bi.source.h = ch;
                        bi.destination.texture = sSmallAvg;
                        bi.destination.w = 64;
                        bi.destination.h = 64;
                        bi.load_op = SDL_GPU_LOADOP_DONT_CARE;
                        bi.filter = SDL_GPU_FILTER_LINEAR;
                        SDL_BlitGPUTexture(cmd, &bi);
                        SDL_zero(bt);
                        bt.texture = sBalance;
                        bt.load_op = sBalanceFresh ? SDL_GPU_LOADOP_CLEAR : SDL_GPU_LOADOP_LOAD;
                        bt.store_op = SDL_GPU_STOREOP_STORE;
                        pass = SDL_BeginGPURenderPass(cmd, &bt, 1, NULL);
                        SDL_BindGPUGraphicsPipeline(pass, sAvgPipe);
                        k.r = k.g = k.b = k.a = sBalanceFresh ? 1.0f : 0.30f;
                        SDL_SetGPUBlendConstants(pass, k);
                        bs.texture = sSmallAvg;
                        bs.sampler = sGradeSampler;
                        SDL_BindGPUFragmentSamplers(pass, 0, &bs, 1);
                        SDL_PushGPUFragmentUniformData(cmd, 0, lod, sizeof(lod));
                        SDL_DrawGPUPrimitives(pass, 3, 1, 0, 0);
                        SDL_EndGPURenderPass(pass);
                        pass = NULL;
                        sBalanceFresh = 0;
                    }
                    SDL_zero(ft);
                    ft.texture = sTgCol[d->target];
                    ft.load_op = SDL_GPU_LOADOP_DONT_CARE;
                    ft.store_op = SDL_GPU_STOREOP_STORE;
                    pass = SDL_BeginGPURenderPass(cmd, &ft, 1, NULL);
                    {
                        SDL_GPUViewport vp = {0.0f, 0.0f, (float)(sTW * SCALE), (float)(sTH * SCALE), 0.0f, 1.0f};
                        SDL_Rect gradeRect = {0, 0, (int)(512 * SCALE), (int)(448 * SCALE)};
                        if ((Uint32)gradeRect.w > w) gradeRect.w = (int)w;
                        if ((Uint32)gradeRect.h > h) gradeRect.h = (int)h;
                        SDL_SetGPUViewport(pass, &vp);
                        SDL_SetGPUScissor(pass, &gradeRect);
                    }
                    SDL_BindGPUGraphicsPipeline(pass, sGradePipe);
                    fs[0].texture = sGradeCopy;
                    fs[0].sampler = sGradeSampler; /* (level 0 at its own size; the blurs from the mipmaps) */
                    fs[1].texture = sTgDep[d->target]; /* (the ambient shadows read the depth) */
                    fs[1].sampler = sSamplers[6];
                    fs[2].texture = sBalance;
                    fs[2].sampler = sSamplers[6];
                    SDL_BindGPUFragmentSamplers(pass, 0, fs, 3);
                    memcpy(params, d->misc, sizeof(float) * 4);
                    memcpy(params + 4, d->rect, sizeof(float) * 4);
                    memcpy(params + 8, d->orig, sizeof(float) * 4);
                    params[12] = d->blendc;                  /* (the depth buffer's maximum / 65536) */
                    params[13] = (float)d->mode[0] / 100.0f; /* balance */
                    params[14] = (float)d->mode[1] / 100.0f; /* energy light */
                    {   /* the frame's energy lights (gs_draw.c light_add) */
                        int set = d->src >= 0 && d->src < GS_LIGHT_SETS ? d->src : 0, n = gsGradeLightCount[set];
                        params[15] = (float)n;
                        for (int li = 0; li < GS_LIGHTS; li++) {
                            const GsLight *l = &gsGradeLights[set][li];
                            float *o = params + 16 + li * 8;
                            if (li >= n) { memset(o, 0, sizeof(float) * 8); continue; }
                            o[0] = l->x; o[1] = l->y; o[2] = l->rad; o[3] = l->z;
                            o[4] = l->r; o[5] = l->g; o[6] = l->b; o[7] = l->w;
                        }
                        memcpy(params + 16 + GS_LIGHTS * 8, gDrGradeR0, sizeof(float) * 4);
                        memcpy(params + 20 + GS_LIGHTS * 8, gDrGradeR1, sizeof(float) * 4);
                        params[24 + GS_LIGHTS * 8] = 512.0f / (float)sTW;
                        params[25 + GS_LIGHTS * 8] = 448.0f / (float)sTH;
                        params[26 + GS_LIGHTS * 8] = (float)sTW;
                        params[27 + GS_LIGHTS * 8] = (float)sTH;
                    }
                    SDL_PushGPUFragmentUniformData(cmd, 0, params, sizeof(params));
                    SDL_DrawGPUPrimitives(pass, 3, 1, 0, 0);
                    SDL_EndGPURenderPass(pass);
                    pass = NULL;
                }
            }
            continue;
        }
        if (d->native) { /* a native full-screen effect: its own pass on the colour texture alone, reading the alpha copy */
            SDL_GPUColorTargetInfo ft;
            SDL_GPUTextureSamplerBinding fs;
            SDL_Rect sc;
            float params[4];
            if (!gsTargets[d->target].cleared) {
                continue;
            }
            if (pass != NULL) {
                SDL_EndGPURenderPass(pass);
                pass = NULL;
            }
            cur = -1;
            broke = 6;
            SDL_zero(ft);
            ft.texture = sTgCol[d->target];
            ft.load_op = SDL_GPU_LOADOP_LOAD;
            ft.store_op = SDL_GPU_STOREOP_STORE;
            sPassN++;
            pass = SDL_BeginGPURenderPass(cmd, &ft, 1, NULL);
            {
                SDL_GPUViewport vp = {0.0f, 0.0f, (float)(sTW * SCALE), (float)(sTH * SCALE), 0.0f, 1.0f};
                SDL_SetGPUViewport(pass, &vp);
            }
            SDL_BindGPUGraphicsPipeline(pass, d->native == 2 ? sKeyPipe : sOutlinePipe);
            fs.texture = sAuxCopy; /* the ids as copied by the game, not the live alpha (later passes overwrite it) */
            fs.sampler = sSamplers[6]; /* nearest, clamped */
            SDL_BindGPUFragmentSamplers(pass, 0, &fs, 1);
            params[0] = 1333.333f / (float)Port_PageAspectMilli() / (float)sTW; /* one PS2 pixel across, as wide as at 4:3 (outline.frag) */
            params[1] = 1.0f / (float)sTH;
            params[2] = 100.0f / 255.0f; /* the dark rectangle's 0x64 */
            params[3] = sEnvFxDebug ? 1.0f : 0.0f;
            SDL_PushGPUFragmentUniformData(cmd, 0, params, sizeof(params));
            sc = (SDL_Rect){ d->scissor[0], d->scissor[1], d->scissor[2], d->scissor[3] };
            clamp_scissor(&sc);
            SDL_SetGPUScissor(pass, &sc);
            SDL_DrawGPUPrimitives(pass, 3, 1, 0, 0);
            SDL_EndGPURenderPass(pass);
            pass = NULL;
            continue;
        }
        {
            float clearDepth;
            if (clear_draw(d, &clearDepth)) { /* the frame's clear: the render pass clears instead (clear_draw) */
                SDL_GPUColorTargetInfo cts[2];
                SDL_GPUDepthStencilTargetInfo dt;
                if (pass != NULL) {
                    SDL_EndGPURenderPass(pass);
                }
                SDL_zero(cts);
                SDL_zero(dt);
                cts[0].texture = sTgCol[d->target];
                cts[0].load_op = SDL_GPU_LOADOP_CLEAR;
                cts[0].store_op = SDL_GPU_STOREOP_STORE;
                cts[1] = cts[0];
                cts[1].texture = sTgAux[d->target];
                dt.texture = sTgDep[d->target];
                dt.load_op = SDL_GPU_LOADOP_CLEAR;
                dt.store_op = SDL_GPU_STOREOP_STORE;
                dt.clear_depth = clearDepth;
                /* the stencil cleared only where this pass draws flat shadows, as an ordinary pass's below */
                passStencil = 0;
                if (sShadowStencil && !shadowBreak) {
                    uint32_t j;
                    for (j = n + 1; j < gsDrawCount && !gsDraws[j].native && gsDraws[j].target == d->target; j++) {
                        if (gsDraws[j].pipeline >= 0 && (sPipes[gsDraws[j].pipeline].key & (1u << 24)) != 0) {
                            passStencil = 1;
                            break;
                        }
                    }
                }
                /* Passada 2: drop depth/aux DRAM writeback when no later draw in this frame reads them. */
                {
                    uint32_t pe = n + 1;
                    while (pe < gsDrawCount && !gsDraws[pe].native && gsDraws[pe].target == d->target) { pe++; }
                    if ((int)(pe - 1) >= lastDepthUse[d->target]) { dt.store_op = SDL_GPU_STOREOP_DONT_CARE; }
                    if ((int)(pe - 1) >= lastAuxUse[d->target]) { cts[1].store_op = SDL_GPU_STOREOP_DONT_CARE; }
                }
                dt.stencil_load_op = passStencil ? SDL_GPU_LOADOP_CLEAR : SDL_GPU_LOADOP_DONT_CARE;
                dt.stencil_store_op = SDL_GPU_STOREOP_DONT_CARE;
                gsTargets[d->target].cleared = 1;
                sPassN++;
                sPassWhy[broke ? broke : cur >= 0 ? 1 : 0]++;
                broke = 0;
                passNoDepth = 0;
                passNoAlpha = 0;
                pass = SDL_BeginGPURenderPass(cmd, cts, 2, &dt);
                {   /* the draws' 1024 x 1024 page (see sTW) */
                    SDL_GPUViewport vp = {0.0f, 0.0f, 1024.0f * SCALE, 1024.0f * SCALE, 0.0f, 1.0f};
                    SDL_SetGPUViewport(pass, &vp);
                }
                shadowRef = 1; /* (the stencil starts cleared to 0) */
                if (sShadowStencil) { SDL_SetGPUStencilReference(pass, (Uint8)shadowRef); }
                cur = d->target;
                bound = -1;
                lastPipe = lastUni = lastSampler = -1;
                lastTex = NULL;
                haveFu = haveScissor = 0;
                lastBlend = -1.0f;
                continue;
            }
        }
        shadowStart = (sPipes[d->pipeline].key & (1u << 24)) != 0 &&
            (n == 0 || gsDraws[n - 1].native || gsDraws[n - 1].target != d->target ||
             (sPipes[gsDraws[n - 1].pipeline].key & (1u << 24)) == 0);
        if (shadowStart && pass != NULL && d->target == cur && passStencil && !shadowBreak && shadowRef < 255) {
            SDL_SetGPUStencilReference(pass, (Uint8)++shadowRef); /* (the pass goes on: see pipeline_create) */
            shadowStart = 0;
        }
        if (shadowStart && pass != NULL) {
            SDL_EndGPURenderPass(pass);
            pass = NULL;
            cur = -1;
        }
        if (d->target != cur) {
            SDL_GPUColorTargetInfo ct, cts[2];
            SDL_GPUDepthStencilTargetInfo dt;
            if (pass != NULL) {
                SDL_EndGPURenderPass(pass);
            }
            SDL_zero(ct);
            SDL_zero(dt);
            ct.texture = sTgCol[d->target];
            ct.load_op = gsTargets[d->target].cleared ? SDL_GPU_LOADOP_LOAD : SDL_GPU_LOADOP_CLEAR;
            ct.store_op = SDL_GPU_STOREOP_STORE;
            cts[1] = ct;
            cts[1].texture = sTgAux[d->target];
            if (sEnvMagenta) { ct.clear_color.r = 1.0f; ct.clear_color.b = 1.0f; ct.clear_color.a = 1.0f; }
            dt.texture = sTgDep[d->target];
            dt.load_op = gsTargets[d->target].cleared ? SDL_GPU_LOADOP_LOAD : SDL_GPU_LOADOP_CLEAR;
            dt.store_op = SDL_GPU_STOREOP_STORE;
            /* Shadow batches stay in this pass. The mask has no use after it, so avoid
               loading or storing stencil on all the other render passes. */
            /* cleared only where this pass draws flat shadows (the draws up to the next native step on this target):
               a stencil clear on every pass cost the Adreno 650 a third of its speed at 4x */
            passStencil = shadowStart;
            if (sShadowStencil && !shadowBreak && !passStencil) {
                uint32_t j;
                for (j = n; j < gsDrawCount && !gsDraws[j].native && gsDraws[j].target == d->target; j++) {
                    if (gsDraws[j].pipeline >= 0 && (sPipes[gsDraws[j].pipeline].key & (1u << 24)) != 0) {
                        passStencil = 1;
                        break;
                    }
                }
            }
            dt.stencil_load_op = passStencil ? SDL_GPU_LOADOP_CLEAR : SDL_GPU_LOADOP_DONT_CARE;
            {   /* what the pass's draws use, up to the next native step on this target */
                uint32_t j, passEnd = n;
                int useDepth = 0, useAlpha = 0, ap = aux_plan_on();
                for (j = n; j < gsDrawCount && !gsDraws[j].native && gsDraws[j].target == d->target; j++) {
                    passEnd = j + 1;
                    uint32_t k = sPipes[gsDraws[j].pipeline].key;
                    useDepth |= ((k >> 10) & 3) != 1 || ((k >> 12) & 1) != 0 || (k & (1u << 24)) != 0;
                    if (((k >> 16) & SDL_GPU_COLORCOMPONENT_A) != 0) {
                        if (!ap || sAuxNeed[j][2] > sAuxNeed[j][0]) {
                            useAlpha = 1;
                        }
                    }
                }
                if ((int)(passEnd - 1) >= lastDepthUse[d->target]) { dt.store_op = SDL_GPU_STOREOP_DONT_CARE; }
                if ((int)(passEnd - 1) >= lastAuxUse[d->target]) { cts[1].store_op = SDL_GPU_STOREOP_DONT_CARE; }
                /* (a target's first pass clears its depth and aux: that one keeps both) */
                passNoDepth = depthless && !useDepth && !passStencil && gsTargets[d->target].cleared;
                passNoAlpha = auxless && !useAlpha && gsTargets[d->target].cleared;
                for (j = n; (passNoDepth || passNoAlpha) && j < gsDrawCount && !gsDraws[j].native && gsDraws[j].target == d->target; j++) {
                    int pj = gsDraws[j].pipeline, qj;
                    if (passNoAlpha) {
                        int na = pipe_no_aux_target(pj);
                        if (na == pj || sPipes[na].p == NULL) {
                            passNoAlpha = 0;
                        } else if (passNoDepth) {
                            int nad = pipe_depthless(na);
                            if (nad == na || sPipes[nad].p == NULL) {
                                passNoDepth = 0;
                            }
                        }
                    }
                    if (!passNoAlpha && passNoDepth) {
                        passNoDepth = pipe_depthless(pj) != pj; /* (made before the pass) */
                        /* (and of the variant without the alpha byte, which aux_plan may take: see the draws below) */
                        if (passNoDepth && ap && (sPipes[pj].key >> 16 & SDL_GPU_COLORCOMPONENT_A) && (qj = pipe_no_aux(pj)) != pj) {
                            passNoDepth = pipe_depthless(qj) != qj;
                        }
                    }
                }
                sPassNoDepth += !useDepth;
                sPassNoAlpha += !useAlpha;
                sPassNoBoth += !useDepth && !useAlpha;
            }
            dt.stencil_store_op = SDL_GPU_STOREOP_DONT_CARE;
            gsTargets[d->target].cleared = 1;
            cts[0] = ct;
            sPassN++;
            sPassWhy[shadowStart ? 2 : broke ? broke : cur >= 0 ? 1 : 0]++;
            broke = 0;
            if (ct.load_op == SDL_GPU_LOADOP_LOAD && !passStencil) { /* (a pass that clears, all of it is cleared) */
                pass_area(n, d->target);
            }
            pass = SDL_BeginGPURenderPass(cmd, cts, passNoAlpha ? 1 : 2, passNoDepth ? NULL : &dt);
            {   /* the draws' 1024 x 1024 page (see sTW): larger than the target, which holds its top-left part */
                SDL_GPUViewport vp = {0.0f, 0.0f, 1024.0f * SCALE, 1024.0f * SCALE, 0.0f, 1.0f};
                SDL_SetGPUViewport(pass, &vp);
            }
            shadowRef = 1; /* (the stencil starts cleared to 0) */
            if (sShadowStencil && !passNoDepth) { SDL_SetGPUStencilReference(pass, (Uint8)shadowRef); }
            cur = d->target;
            bound = -1;
            lastPipe = lastUni = lastSampler = -1; /* a new pass: everything is set again */
            lastTex = NULL;
            haveFu = haveScissor = 0;
            lastBlend = -1.0f;
        }
        if (bound != (d->vu != 0)) {
            vb.buffer = d->vu ? sVuVbuf : sVbuf;
            vb.offset = 0;
            SDL_BindGPUVertexBuffers(pass, 0, &vb, 1);
            if (d->vu) {
                SDL_GPUBufferBinding ib;
                ib.buffer = sVuIbuf;
                ib.offset = 0;
                SDL_BindGPUIndexBuffer(pass, &ib, SDL_GPU_INDEXELEMENTSIZE_32BIT);
            }
            bound = d->vu != 0;
        }
        /* Only what changed since the previous draw is set again: most of a frame's 2,000 draws differ from their
           neighbour in one thing (the matrix, or the texture), and each call below costs time in the graphics
           driver (a texture binding makes the library write a new descriptor set). */
        if (d->vu && (int)d->uniform != lastUni) {
            SDL_PushGPUVertexUniformData(cmd, 0, &gsVuUni[d->uniform], sizeof(Vu0Uniform));
            lastUni = (int)d->uniform;
        }
        /* the alpha bytes: kept where they are read later, left alone elsewhere (aux_plan) */
        pipe = (int)d->pipeline;
        split = 0;
        if (!passNoAlpha && aux_plan_on() && (sPipes[pipe].key >> 16 & SDL_GPU_COLORCOMPONENT_A)) {
            const int16_t *r = sAuxNeed[n];
            if (r[2] <= r[0]) {
                pipe = pipe_no_aux(pipe);
            } else if (!d->vu && (r[0] > d->scissor[0] || r[1] > d->scissor[1] || r[2] < d->scissor[0] + d->scissor[2] ||
                                  r[3] < d->scissor[1] + d->scissor[3]) && pipe_no_aux(pipe) != pipe) {
                split = 1; /* (a vertex program's draw is not split: its vertices would be worked out again) */
            }
        }
        {
            int bindPipe;
            if (pipe < 0 || pipe >= sPipeCount || sPipes[pipe].p == NULL) {
                continue; /* a pipeline the driver would not make (pipeline_create): the draw is left out */
            }
            bindPipe = passNoAlpha ? pipe_no_aux_target(pipe) : pipe;
            if (passNoDepth) {
                bindPipe = pipe_depthless(bindPipe);
            }
            if (bindPipe < 0 || bindPipe >= sPipeCount || sPipes[bindPipe].p == NULL) {
                continue;
            }
            if (bindPipe != lastPipe) { /* (in a pass without depth / aux, its variant) */
                lastPipe = bindPipe;
                SDL_BindGPUGraphicsPipeline(pass, sPipes[lastPipe].p);
            }
        }
        if ((SDL_GPUTexture *)(uintptr_t)d->tex != lastTex || (int)d->sampler != lastSampler) {
            SDL_GPUTextureSamplerBinding two[2];
            lastTex = (SDL_GPUTexture *)(uintptr_t)d->tex;
            lastSampler = (int)d->sampler;
            two[0].texture = lastTex;
            two[0].sampler = sSamplers[d->sampler];
            two[1].texture = sDateCopy;
            two[1].sampler = sSamplers[6];
            SDL_BindGPUFragmentSamplers(pass, 0, two, 2);
        }
        memset(&fu, 0, sizeof(fu));
        memcpy(fu.mode, d->mode, sizeof(fu.mode));
        memcpy(fu.misc, d->misc, sizeof(fu.misc));
        memcpy(fu.rect, d->rect, sizeof(fu.rect));
        memcpy(fu.orig, d->orig, sizeof(fu.orig));
        fu.extra[0] = d->vu ? (gsVuUni[d->uniform].misc[2] > 0.0f ? gsVuUni[d->uniform].misc[2] : 0.0f) : gsZMax;
        fu.extra[1] = (sPipes[d->pipeline].key & (1u << 9)) ? 1.0f : 0.0f; /* the source scaled by its alpha */
        if (!haveFu || memcmp(&fu, &lastFu, sizeof(fu)) != 0) {
            SDL_PushGPUFragmentUniformData(cmd, 0, &fu, sizeof(fu));
            memcpy(&lastFu, &fu, sizeof(fu));
            haveFu = 1;
        }
        if (d->blendc != lastBlend) {
            bc.r = bc.g = bc.b = bc.a = d->blendc;
            SDL_SetGPUBlendConstants(pass, bc);
            lastBlend = d->blendc;
        }
        if (!haveScissor || memcmp(d->scissor, lastScissor, sizeof(d->scissor)) != 0) {
            SDL_Rect r = { d->scissor[0], d->scissor[1], d->scissor[2], d->scissor[3] };
            clamp_scissor(&r);
            SDL_SetGPUScissor(pass, &r);
            memcpy(lastScissor, d->scissor, sizeof(lastScissor));
            haveScissor = 1;
        }
        if (fx_measure(d)) {
            continue;
        }
        /* (only what reached the GPU's buffers this frame: gpu_buf_grow) */
        if (d->vu ? (!fitVuOk || d->first + d->count > fitI) : d->first + d->count > fitV) {
            continue;
        }
        if (d->vu) {
            /* Passada 2: replay-time draw-call coalescing for contiguous compatible VU indexed draws. */
            uint32_t totalCount = d->count;
            while (n + 1 < gsDrawCount) {
                const GsDraw *nx = &gsDraws[n + 1];
                if (nx->native || nx->target != d->target || nx->vu != d->vu || nx->pipeline != d->pipeline ||
                    nx->uniform != d->uniform || nx->tex != d->tex || nx->sampler != d->sampler ||
                    nx->blendc != d->blendc || nx->first != d->first + totalCount ||
                    nx->first + nx->count > fitI ||
                    memcmp(nx->mode, d->mode, sizeof(d->mode)) != 0 ||
                    memcmp(nx->misc, d->misc, sizeof(d->misc)) != 0 ||
                    memcmp(nx->rect, d->rect, sizeof(d->rect)) != 0 ||
                    memcmp(nx->orig, d->orig, sizeof(d->orig)) != 0 ||
                    memcmp(nx->scissor, d->scissor, sizeof(d->scissor)) != 0) {
                    break;
                }
                if ((sPipes[nx->pipeline].key & (1u << 24)) != 0) { break; }
                totalCount += nx->count;
                gGsMergedDraws++;
                n++;
            }
            SDL_DrawGPUIndexedPrimitives(pass, totalCount, 1, d->first, 0, 0);
        } else if (split) {
            /* inside the part read later with the byte, the rest of its scissor without: four bands around it */
            const int16_t *r = sAuxNeed[n];
            int sx0 = d->scissor[0], sy0 = d->scissor[1], sx1 = sx0 + d->scissor[2], sy1 = sy0 + d->scissor[3], b;
            SDL_Rect in = { r[0], r[1], r[2] - r[0], r[3] - r[1] }, out[4];
            out[0] = (SDL_Rect){ sx0, sy0, sx1 - sx0, r[1] - sy0 };
            out[1] = (SDL_Rect){ sx0, r[3], sx1 - sx0, sy1 - r[3] };
            out[2] = (SDL_Rect){ sx0, r[1], r[0] - sx0, r[3] - r[1] };
            out[3] = (SDL_Rect){ r[2], r[1], sx1 - r[2], r[3] - r[1] };
            clamp_scissor(&in);
            SDL_SetGPUScissor(pass, &in);
            SDL_DrawGPUPrimitives(pass, d->count, 1, d->first, 0);
            lastPipe = passNoDepth ? pipe_depthless(pipe_no_aux(pipe)) : pipe_no_aux(pipe);
            if (lastPipe >= 0 && lastPipe < sPipeCount && sPipes[lastPipe].p != NULL) {
                SDL_BindGPUGraphicsPipeline(pass, sPipes[lastPipe].p);
                for (b = 0; b < 4; b++) {
                    clamp_scissor(&out[b]);
                    if (out[b].w > 0 && out[b].h > 0) {
                        SDL_SetGPUScissor(pass, &out[b]);
                        SDL_DrawGPUPrimitives(pass, d->count, 1, d->first, 0);
                    }
                }
            } else {
                lastPipe = -1;
            }
            haveScissor = 0;
        } else {
            /* Passada 2: replay-time draw-call coalescing for contiguous compatible GS vertex draws. */
            uint32_t totalCount = d->count;
            while (n + 1 < gsDrawCount) {
                const GsDraw *nx = &gsDraws[n + 1];
                if (nx->native || nx->target != d->target || nx->vu != 0 || nx->pipeline != d->pipeline ||
                    nx->tex != d->tex || nx->sampler != d->sampler ||
                    nx->blendc != d->blendc || nx->first != d->first + totalCount ||
                    nx->first + nx->count > fitV ||
                    memcmp(nx->mode, d->mode, sizeof(d->mode)) != 0 ||
                    memcmp(nx->misc, d->misc, sizeof(d->misc)) != 0 ||
                    memcmp(nx->rect, d->rect, sizeof(d->rect)) != 0 ||
                    memcmp(nx->orig, d->orig, sizeof(d->orig)) != 0 ||
                    memcmp(nx->scissor, d->scissor, sizeof(d->scissor)) != 0) {
                    break;
                }
                if ((sPipes[nx->pipeline].key & (1u << 24)) != 0) { break; }
                if (!passNoAlpha && aux_plan_on() && (sPipes[nx->pipeline].key >> 16 & SDL_GPU_COLORCOMPONENT_A)) {
                    const int16_t *r0 = sAuxNeed[n], *r1 = sAuxNeed[n + 1];
                    if ((r0[2] <= r0[0]) != (r1[2] <= r1[0])) { break; }
                    if (r1[2] > r1[0] && (r1[0] > nx->scissor[0] || r1[1] > nx->scissor[1] ||
                        r1[2] < nx->scissor[0] + nx->scissor[2] || r1[3] < nx->scissor[1] + nx->scissor[3])) { break; }
                }
                totalCount += nx->count;
                gGsMergedDraws++;
                n++;
            }
            SDL_DrawGPUPrimitives(pass, totalCount, 1, d->first, 0);
        }
    }
    if (pass != NULL) {
        SDL_EndGPURenderPass(pass);
    }
    /* Show the frame's own buffer: the one sceGsSwapDBuff set up for this frame. (Guessing "the buffer with the most
       draws" showed the shadow buffer, a grey fighter on black, on frames where it happened to receive more.) */
    best = gGsMainFbp >= 0 ? GsDraw_TargetGet((uint32_t)gGsMainFbp, 0) : -1;
    for (i = 0; best < 0 && i < gsTargetCount; i++) {
        best = i;
    }
    sEndT[2] = gpu_now();
    /* The frame's draws go to the GPU now, on their own: the GPU starts on them while the screen's buffer is
       waited for, and the time each half takes in the driver is seen apart (a driver that blocks until the GPU
       is done shows it in the second half: the present). BT3_GPU_ONE_SUBMIT=1: one submission, as before. */
    {
        static int one = -1;
        if (one < 0) {
            one = getenv("BT3_GPU_ONE_SUBMIT") != NULL && atoi(getenv("BT3_GPU_ONE_SUBMIT")) != 0;
        }
        if (!one) {
            if (!SDL_SubmitGPUCommandBuffer(cmd)) {
                gpu_lost_check();
            }
            cmd = SDL_AcquireGPUCommandBuffer(sDev);
        }
    }
    sEndT[5] = gpu_now();
    acquired = false;
    if (window_ready()) {
        present_apply();
        acquired = SDL_WaitAndAcquireGPUSwapchainTexture(cmd, sWindow, &swap, &sw, &sh);
        if (!acquired) {
            gpu_lost_check(); /* (BT4 on a TECNO KI5k: "vkWaitForFences VK_ERROR_DEVICE_LOST", then nothing) */
        }
    }
    sEndT[3] = gpu_now();
#ifdef __ANDROID__
    if (gGsFrame % 300 == 0) { /* (with the heartbeat: why a frame would not reach the screen; a swapchain smaller
                                    than the window is a picture the system stretches) */
        int ww = 0, wh = 0;
        SDL_GetWindowSizeInPixels(sWindow, &ww, &wh);
        fprintf(stderr, "bt3: present: acquired %d, swapchain %s %ux%u (window %dx%d), main fbp %d, target %d, cleared %d, targets %d\n", (int)acquired,
                swap != NULL ? "yes" : "NO", (unsigned)sw, (unsigned)sh, ww, wh, (int)gGsMainFbp, best,
                best >= 0 ? (int)gsTargets[best].cleared : -1, gsTargetCount);
        if (!acquired) {
            fprintf(stderr, "bt3: present: %s\n", SDL_GetError());
        }
    }
#endif
    if (!acquired || swap == NULL) {
        SDL_WaitForGPUIdle(sDev);
    }
#ifdef __ANDROID__
    /* (testing on Android: show the frame's buffer even when it was never cleared, so the settings window and
       whatever the game drew reach the screen; the log above says which condition fails) */
    if (acquired && swap != NULL && best >= 0) {
#else
    if (acquired && swap != NULL && best >= 0 && gsTargets[best].cleared) {
#endif
        SDL_GPUBlitInfo bl;
        {
            extern int gsZeroFg;
            extern int Port_NetActive(void);
            float zPhase = sZfgFirstPhase;
            sZfgFirstPhase = 0.0f;
            if (gsZeroFg >= 2 && !Port_NetActive() && zfg_make()) {
                zfg_capture(cmd, best);
                sLastShown = best;
                if (zPhase > 0.005f && zPhase < 0.995f && sZfgReady >= 2) {
                    zfg_present_pass(cmd, swap, sw, sh, zPhase, 0);
                } else {
                    show_target(cmd, best, swap, sw, sh);
                }
            } else {
                sZfgReady = 0;
                show_target(cmd, best, swap, sw, sh);
            }
        }
        SDL_zero(bl); /* where the picture went, for the screenshot, the photo and the mouse */
        bl.source.texture = sTgCol[best];
        bl.source.w = 512 * SCALE;
        bl.source.h = 448 * SCALE;
        bl.destination.texture = swap;
        bl.destination.x = gUiPresentX;
        bl.destination.y = gUiPresentY;
        bl.destination.w = gUiPresentW;
        bl.destination.h = gUiPresentH;
        sPresentRect[0] = (float)gUiPresentX;
        sPresentRect[1] = (float)gUiPresentY;
        sPresentRect[2] = (float)gUiPresentW;
        sPresentRect[3] = (float)gUiPresentH;
        overlay_replay_ret(cmd, swap, sw, sh, best);
        Ui_Draw(cmd, swap);
        sCaptureFrame = GsCapture_Encode(sDev, cmd, &bl, sw, sh, SDL_GetGPUSwapchainTextureFormat(sDev, sWindow)); /* (the screenshot / the recording) */
        GsCapture_Overlay(sDev, cmd, swap, sw, sh, SDL_GetGPUSwapchainTextureFormat(sDev, sWindow));
        sPhotoFrame = sCaptureFrame ? 0 : GsPhoto_Encode(sDev, cmd, &bl, sw, sh, SDL_GetGPUSwapchainTextureFormat(sDev, sWindow)); /* (Z Warriors'
                                                                     photo, if asked: a frame the recording does not take) */
        {   /* BT3_UI_SHOT=<frame>:<file.ppm>: the window's picture with the settings window on it, for checking
                the settings window without a person or a screen capture (drawn a second time into a texture) */
            static int frame = -1;
            static int byTime;
            static const char *file;
            if (frame < 0) {
                frame = 0;
                const char *shot=getenv("BT3_UI_SHOT_MS");byTime=shot!=NULL;
                if(!shot)shot=getenv("BT3_UI_SHOT");
                if (shot != NULL && (file = strchr(shot, ':')) != NULL) {
                    frame = atoi(shot);
                    file++;
                }
            }
            if (frame > 0 && (byTime ? SDL_GetTicks() : gGsFrame) >= (unsigned)frame) {
                SDL_GPUTextureCreateInfo ci;
                SDL_GPUTransferBufferCreateInfo ti;
                SDL_GPUTransferBuffer *tb;
                SDL_GPUTextureRegion src;
                SDL_GPUTextureTransferInfo dst;
                SDL_GPUCommandBuffer *c2;
                SDL_GPUCopyPass *cp;
                SDL_GPUFence *fence;
                SDL_GPUTexture *tex;
                SDL_GPUTextureFormat fmt = SDL_GetGPUSwapchainTextureFormat(sDev, sWindow);
                int bgr = fmt == SDL_GPU_TEXTUREFORMAT_B8G8R8A8_UNORM || fmt == SDL_GPU_TEXTUREFORMAT_B8G8R8A8_UNORM_SRGB;
                uint8_t *px;
                FILE *fp;
                Uint32 x, y;

                frame = 0;
                SDL_zero(ci);
                ci.type = SDL_GPU_TEXTURETYPE_2D;
                ci.format = fmt;
                ci.usage = SDL_GPU_TEXTUREUSAGE_COLOR_TARGET | SDL_GPU_TEXTUREUSAGE_SAMPLER;
                ci.width = sw;
                ci.height = sh;
                ci.layer_count_or_depth = 1;
                ci.num_levels = 1;
                tex = SDL_CreateGPUTexture(sDev, &ci);
                c2 = SDL_AcquireGPUCommandBuffer(sDev);
                show_target(c2, best, tex, sw, sh);
                overlay_replay_ret(c2, tex, sw, sh, best);
                Ui_DrawAgain(c2, tex);
                SDL_zero(ti);
                ti.usage = SDL_GPU_TRANSFERBUFFERUSAGE_DOWNLOAD;
                ti.size = sw * sh * 4;
                tb = SDL_CreateGPUTransferBuffer(sDev, &ti);
                SDL_zero(src);
                src.texture = tex;
                src.w = sw;
                src.h = sh;
                src.d = 1;
                SDL_zero(dst);
                dst.transfer_buffer = tb;
                cp = SDL_BeginGPUCopyPass(c2);
                SDL_DownloadFromGPUTexture(cp, &src, &dst);
                SDL_EndGPUCopyPass(cp);
                fence = SDL_SubmitGPUCommandBufferAndAcquireFence(c2);
                SDL_WaitForGPUFences(sDev, true, &fence, 1);
                SDL_ReleaseGPUFence(sDev, fence);
                px = SDL_MapGPUTransferBuffer(sDev, tb, false);
                fp = fopen(file, "wb");
                if (fp != NULL && px != NULL) {
                    fprintf(fp, "P6\n%u %u\n255\n", sw, sh);
                    for (y = 0; y < sh; y++) {
                        for (x = 0; x < sw; x++) {
                            const uint8_t *q = &px[(y * sw + x) * 4];
                            uint8_t rgb[3] = {q[bgr ? 2 : 0], q[1], q[bgr ? 0 : 2]};
                            fwrite(rgb, 1, 3, fp);
                        }
                    }
                    fclose(fp);
                }
                SDL_UnmapGPUTransferBuffer(sDev, tb);
                SDL_ReleaseGPUTransferBuffer(sDev, tb);
                SDL_ReleaseGPUTexture(sDev, tex);
            }
        }
    } else if (acquired && swap != NULL && best < 0) {
        /* (Tag Team: a native online room exists before the game's first picture; its window is shown and used) */
        SDL_GPUColorTargetInfo color;
        SDL_zero(color);
        color.texture = swap;
        color.load_op = SDL_GPU_LOADOP_CLEAR;
        color.store_op = SDL_GPU_STOREOP_STORE;
        color.clear_color.r = 0.025f;
        color.clear_color.g = 0.04f;
        color.clear_color.b = 0.065f;
        color.clear_color.a = 1.0f;
        SDL_EndGPURenderPass(SDL_BeginGPURenderPass(cmd, &color, 1, NULL));
        Ui_Draw(cmd, swap);
    }
    sEndT[4] = gpu_now();
    if (sCaptureFrame) {
        GsCapture_Submitted(SDL_SubmitGPUCommandBufferAndAcquireFence(cmd));
        sCaptureFrame = 0;
        { extern void Port_LagMark(int what); Port_LagMark('S'); }
    } else if (sPhotoFrame) {
        GsPhoto_Submitted(SDL_SubmitGPUCommandBufferAndAcquireFence(cmd));
        sPhotoFrame = 0;
        { extern void Port_LagMark(int what); Port_LagMark('S'); }
    } else if (sEnvLagLog) { /* (and when the graphics chip has finished it: lag_fence) */
        SDL_GPUFence *f = SDL_SubmitGPUCommandBufferAndAcquireFence(cmd);
        extern void Port_LagMark(int what);
        Port_LagMark('S');
        lag_fence(f);
    } else {
        if (!SDL_SubmitGPUCommandBuffer(cmd)) {
            gpu_lost_check();
        }
        { extern void Port_LagMark(int what); Port_LagMark('S'); }
    }
    GsPhoto_Poll(sDev);
    GsCapture_Poll(sDev);
    {   /* BT3_DRAW_LOG=<ms>: each picture whose drawing took longer, from the start of its list to the driver, in parts:
           to find what makes a drawing slow now and then (a laptop: 1 in 10 took 10 to 20 ms instead of 2) */
        static int limit = -1;
        extern uint64_t gDrawStartNs, gDrawTexNs, gDrawPipeNs, gDrawUpBytes, gDrawImgNs, gDrawLookNs, gDrawVuNs, gDrawXferNs;
        extern unsigned gDrawNewTex, gDrawImgMade, gDrawImgFreed, gDrawImgPooled, gGsFrame;
        extern int gDrawLogged;
        if (limit < 0) {
            limit = getenv("BT3_DRAW_LOG") != NULL ? atoi(getenv("BT3_DRAW_LOG")) : 0;
        }
        if (limit > 0 && !gDrawLogged && gDrawStartNs != 0) {
            uint64_t now = gpu_now(), total = now - gDrawStartNs;
            gDrawLogged = 1;
            if (total >= (uint64_t)limit * 1000000ull) {
                uint64_t walk = sEndT[0] > gDrawStartNs ? sEndT[0] - gDrawStartNs : 0;
                fprintf(stderr, "draw: frame %u: %.1f ms: the list %.1f (of it vertex programs %.1f, pictures into GS memory %.1f, texture lookups %.1f, %u new textures decoded %.1f, pipelines made %.1f), "
                                "uploads %.1f, issuing the draws %.1f, waiting for the screen's buffer %.1f, showing %.1f, handing over %.1f; "
                                "images made %u (%.1f ms) and %u spares taken, released %u, uploaded %u KB\n",
                        gGsFrame, (double)total / 1e6, (double)walk / 1e6, (double)gDrawVuNs / 1e6, (double)gDrawXferNs / 1e6, (double)gDrawLookNs / 1e6, gDrawNewTex, (double)gDrawTexNs / 1e6, (double)gDrawPipeNs / 1e6,
                        (double)(sEndT[1] - sEndT[0]) / 1e6, (double)(sEndT[2] - sEndT[1]) / 1e6, (double)(sEndT[3] - sEndT[2]) / 1e6,
                        (double)(sEndT[4] - sEndT[3]) / 1e6, (double)(now - sEndT[4]) / 1e6, gDrawImgMade, (double)gDrawImgNs / 1e6, gDrawImgPooled, gDrawImgFreed,
                        (unsigned)(gDrawUpBytes / 1024));
            }
        }
    }
    {   /* spare images for coming bursts, when this picture left time (the drawing from its list's start) */
        extern uint64_t gDrawStartNs;
        pool_refill(gDrawStartNs != 0 ? gpu_now() - gDrawStartNs : ~0ull);
        targets_refill(gDrawStartNs != 0 ? gpu_now() - gDrawStartNs : ~0ull); /* (and spare render targets) */
    }
    {   /* BT3_GS_VERBOSE: once a second, where the end of the frame spends its time */
        static uint64_t sum[6];
        static int count;
        extern uint64_t gDrawStartNs;
        uint64_t now = gpu_now();
        if (gDrawStartNs != 0 && sEndT[5] >= gDrawStartNs) {
            uint64_t workNs = (sEndT[5] - gDrawStartNs) + (sEndT[4] >= sEndT[3] ? (sEndT[4] - sEndT[3]) : 0);
            GsGpu_DrsTick((double)workNs / 1e6);
        }
        gGsMergedDraws = 0;
        sum[0] += sEndT[1] - sEndT[0];
        sum[1] += sEndT[2] - sEndT[1];
        sum[5] += sEndT[5] - sEndT[2];
        sum[2] += sEndT[3] - sEndT[5];
        sum[3] += sEndT[4] - sEndT[3];
        sum[4] += now - sEndT[4];
        sHb[0] += sEndT[1] - sEndT[0];
        sHb[1] += sEndT[2] - sEndT[1];
        sHb[5] += sEndT[5] - sEndT[2];
        sHb[2] += sEndT[3] - sEndT[5];
        sHb[3] += sEndT[4] - sEndT[3];
        sHb[4] += now - sEndT[4];
        sHbN++;
        if (++count == 60) {
            sHbPass += sPassN;
            sHbCopy += sCopyN;
            if (sEnvVerbose) {
                fprintf(stderr, "time:   of ending the frame: uploads %.2f ms, issuing the draws %.2f, handing them to the driver %.2f, "
                                "waiting for the screen's buffer %.2f, showing %.2f, presenting %.2f\n",
                        (double)sum[0] / 60e6, (double)sum[1] / 60e6, (double)sum[5] / 60e6, (double)sum[2] / 60e6, (double)sum[3] / 60e6,
                        (double)sum[4] / 60e6);
                fprintf(stderr, "time:   per frame: %.1f render passes, %.1f copies\n", (double)sPassN / 60.0, (double)sCopyN / 60.0);
                fprintf(stderr, "time:   passes per frame by cause: first %.1f, another target %.1f, shadow %.1f, after a DATE copy %.1f, "
                                "after the ids' copy %.1f, after a table pass %.1f, after a native effect %.1f, after a movie picture %.1f\n",
                        sPassWhy[0] / 60.0, sPassWhy[1] / 60.0, sPassWhy[2] / 60.0, sPassWhy[3] / 60.0, sPassWhy[4] / 60.0, sPassWhy[5] / 60.0,
                        sPassWhy[6] / 60.0, sPassWhy[7] / 60.0);
                fprintf(stderr, "time:   passes per frame whose draws never use depth %.1f, never write alpha %.1f, neither %.1f\n",
                        sPassNoDepth / 60.0, sPassNoAlpha / 60.0, sPassNoBoth / 60.0);
            }
            sPassN = sCopyN = 0;
            memset(sPassWhy, 0, sizeof(sPassWhy));
            sPassNoDepth = sPassNoAlpha = sPassNoBoth = 0;
            count = 0;
            memset(sum, 0, sizeof(sum));
        }
    }
    /* BT3_SHOT=<n>: every n frames, read the shown buffer back and write port/build/shots/gpu_NNNNN.ppm */
    {
        static int every = -1;
        if (every < 0) {
            every = getenv("BT3_SHOT") != NULL ? atoi(getenv("BT3_SHOT")) : 0;
        }
        {   /* BT3_SHOT_VBLANK=<n>: one screenshot at the first frame shown at or after that vertical blank (the
                clock of the headless traces, so a console save state's tick can be matched) */
            extern unsigned gPortVBlanks;
            static int done;
            if (!done && getenv("BT3_SHOT_VBLANK") != NULL && gPortVBlanks >= (unsigned)atoi(getenv("BT3_SHOT_VBLANK"))) {
                done = 1;
                every = 1;
                fprintf(stderr, "bt3: screenshot at vertical blank %u = frame %u\n", gPortVBlanks, gGsFrame);
            } else if (getenv("BT3_SHOT_VBLANK") != NULL) {
                every = 0;
            }
        }
        /* BT3_SHOT_FROM / BT3_SHOT_TO limit the frames */
        if (every > 0 && gGsFrame % (unsigned)every == 0 && best >= 0 && gsTargets[best].cleared &&
            (getenv("BT3_SHOT_FROM") == NULL || (int)gGsFrame >= atoi(getenv("BT3_SHOT_FROM"))) &&
            (getenv("BT3_SHOT_TO") == NULL || (int)gGsFrame <= atoi(getenv("BT3_SHOT_TO")))) {
            SDL_GPUTransferBufferCreateInfo ti;
            SDL_GPUTransferBuffer *tb;
            SDL_GPUTextureRegion src;
            SDL_GPUTextureTransferInfo dst;
            SDL_GPUCommandBuffer *c2 = SDL_AcquireGPUCommandBuffer(sDev);
            SDL_GPUCopyPass *cp = SDL_BeginGPUCopyPass(c2);
            SDL_GPUFence *fence;
            Uint32 w = 512 * SCALE, h = 448 * SCALE, x, y;
            uint8_t *px;
            char name[1024];
            FILE *fp;

            SDL_zero(ti);
            ti.usage = SDL_GPU_TRANSFERBUFFERUSAGE_DOWNLOAD;
            ti.size = w * h * 4;
            tb = SDL_CreateGPUTransferBuffer(sDev, &ti);
            SDL_zero(src);
            src.texture = getenv("BT3_SHOT_AUX") != NULL ? sTgAux[best] : sTgCol[best];
            src.w = w;
            src.h = h;
            src.d = 1;
            SDL_zero(dst);
            dst.transfer_buffer = tb;
            SDL_DownloadFromGPUTexture(cp, &src, &dst);
            SDL_EndGPUCopyPass(cp);
            fence = SDL_SubmitGPUCommandBufferAndAcquireFence(c2);
            SDL_WaitForGPUFences(sDev, true, &fence, 1);
            SDL_ReleaseGPUFence(sDev, fence);
            px = SDL_MapGPUTransferBuffer(sDev, tb, false);
            if (getenv("BT3_SHOT_DIR") != NULL) {
                /* BT3_SHOT_DIR=<folder>: there instead, the vertical blank in the name too (several copies at once;
                   two copies' pictures of the same blank compared) */
                extern unsigned gPortVBlanks;
                snprintf(name, sizeof(name), "%s/gpu_%05u_v%06u.ppm", getenv("BT3_SHOT_DIR"), gGsFrame, gPortVBlanks);
            } else {
                snprintf(name, sizeof(name), "port/build/shots/gpu_%05u.ppm", gGsFrame);
            }
            fp = fopen(name, "wb");
            if (fp != NULL && px != NULL) {
                fprintf(fp, "P6\n%u %u\n255\n", w, h);
                uint8_t *row = malloc(w * 3);
                for (y = 0; row && y < h; y++) {
                    for (x = 0; x < w; x++) {
                        if (getenv("BT3_SHOT_AUX") != NULL) { /* one byte per pixel: show it as grey, times 16 to see small ids */
                            uint8_t g = (uint8_t)(px[y * w + x] * 16);
                            row[x*3]=g;row[x*3+1]=g;row[x*3+2]=px[y*w+x];
                        } else {
                            memcpy(row+x*3, &px[(y * w + x) * 4], 3);
                        }
                    }
                    fwrite(row, 1, w * 3, fp);
                }
                free(row);
                fclose(fp);
            }
            SDL_UnmapGPUTransferBuffer(sDev, tb);
            SDL_ReleaseGPUTransferBuffer(sDev, tb);
        }
    }
    for (i = 0; i < gsTargetCount; i++) {
        gsTargets[i].draws = 0;
    }
    gsVertCount = 0;
    gsVuVertCount = 0;
    gsVuIdxCount = 0;
    gsVuUniCount = 0;
    gsDrawCount = 0;
    GsDraw_OverlayReset();
    gsAnchor = 0;
    {
        extern int gsWhole2D, gsChipUp;
        gsWhole2D = 0;
        gsChipUp = 0;
    }
    gsSkipped = 0;
    gsNative = 0;
}

/* Target i's picture, reduced to the GS's 512 x 448 (the nearest pixel of each: the cross-fade it is for is a
   half-second blend). A copy from the card, waited for: a few times in a fight's intro. */
static int vk_target_read(int i, uint8_t *rgba) {
    SDL_GPUTransferBufferCreateInfo ti;
    SDL_GPUTransferBuffer *tb;
    SDL_GPUTextureRegion src;
    SDL_GPUTextureTransferInfo dst;
    SDL_GPUCommandBuffer *cmd;
    SDL_GPUCopyPass *cp;
    SDL_GPUFence *fence;
    Uint32 w = (Uint32)(512 * SCALE), h = (Uint32)(448 * SCALE), x, y; /* (the picture's part of the target) */
    const uint8_t *px;

    if (sDev == NULL || sTgCol[i] == NULL) {
        return 0;
    }
    SDL_zero(ti);
    ti.usage = SDL_GPU_TRANSFERBUFFERUSAGE_DOWNLOAD;
    ti.size = w * h * 4;
    tb = SDL_CreateGPUTransferBuffer(sDev, &ti);
    if (tb == NULL) {
        return 0;
    }
    cmd = SDL_AcquireGPUCommandBuffer(sDev);
    cp = SDL_BeginGPUCopyPass(cmd);
    SDL_zero(src);
    src.texture = sTgCol[i];
    src.w = w;
    src.h = h;
    src.d = 1;
    SDL_zero(dst);
    dst.transfer_buffer = tb;
    SDL_DownloadFromGPUTexture(cp, &src, &dst);
    SDL_EndGPUCopyPass(cp);
    fence = SDL_SubmitGPUCommandBufferAndAcquireFence(cmd); { extern void Port_LagMark(int what); Port_LagMark('S'); }
    SDL_WaitForGPUFences(sDev, true, &fence, 1);
    SDL_ReleaseGPUFence(sDev, fence);
    px = SDL_MapGPUTransferBuffer(sDev, tb, false);
    if (px != NULL) {
        for (y = 0; y < 448; y++) {
            size_t sy = (size_t)(y * SCALE + SCALE / 2);
            for (x = 0; x < 512; x++) {
                size_t sx = (size_t)(x * SCALE + SCALE / 2);
                if (sy >= h) { sy = h - 1; }
                if (sx >= w) { sx = w - 1; }
                memcpy(rgba + (y * 512 + x) * 4, px + (sy * w + sx) * 4, 4);
            }
        }
        SDL_UnmapGPUTransferBuffer(sDev, tb);
    }
    SDL_ReleaseGPUTransferBuffer(sDev, tb);
    return px != NULL;
}

static void vk_target_copy(int src, int dst) {
    SDL_GPUCommandBuffer *cmd;
    SDL_GPUBlitInfo bl;
    if (sDev == NULL || sTgCol[src] == NULL || sTgCol[dst] == NULL) {
        return;
    }
    cmd = SDL_AcquireGPUCommandBuffer(sDev);
    SDL_zero(bl);
    bl.source.texture = sTgCol[src];
    bl.source.w = (Uint32)(sTW * SCALE); /* (the targets' own size: 512 x 512 GS pixels on Android, see sTW) */
    bl.source.h = (Uint32)(sTH * SCALE);
    bl.destination.texture = sTgCol[dst];
    bl.destination.w = (Uint32)(sTW * SCALE);
    bl.destination.h = (Uint32)(sTH * SCALE);
    bl.load_op = SDL_GPU_LOADOP_DONT_CARE;
    bl.filter = SDL_GPU_FILTER_NEAREST;
    SDL_BlitGPUTexture(cmd, &bl);
    SDL_SubmitGPUCommandBuffer(cmd); { extern void Port_LagMark(int what); Port_LagMark('S'); }
}

GsBackend sVulkanBackend = {
    "vulkan",
    vk_init,
    vk_frame_end,
    scale_changed,
    white_tex,
    tex_create,
    tex_upload,
    tex_destroy,
    tex_slots_left,
    target_ensure,
    target_drop,
    target_color,
    target_aux,
    target_depth,
    pipe_get,
    vk_target_read,
    vk_target_copy,
};

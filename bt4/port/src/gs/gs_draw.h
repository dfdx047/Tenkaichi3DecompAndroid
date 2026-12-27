/* The capture side of the GPU back ends: what a frame records (draws, vertices, textures, targets), the
 * GsBackend interface each back end implements, and the state both sides share. gs_draw.c owns the
 * recording; gs_gpu.c (SDL3 GPU / Vulkan) and gs_gl.c (OpenGL) own the GPU objects, the replay of the list
 * at the end of the frame, the present, the settings window and the screenshots. gs_core.c only ever sees
 * the GsGpu_* entry points and the gGpu* counters, exactly as before the split. */
#ifndef GS_DRAW_H
#define GS_DRAW_H
#include <stdint.h>

/* The internal resolution multiplier: BT3_SCALE=1..8, in quarter steps (1.25, 1.5 ...; default 2). Every render target is GS_W x GS_H GS
   pixels at SCALE times the PS2's resolution, about 9 MB of video memory each at 1x, 36 MB at 2x, 144 MB at
   4x; a fight uses 7 to 16 of them. Shared: the capture scales coordinates with it, the back ends size
   their attachments with it. */
extern int gsScale4;              /* the multiplier in quarters: 4 = 1x, 6 = 1.5x, 8 = 2x (4..32) */
#define SCALE ((float)gsScale4 * 0.25f)
#define GS_W 1024
#define GS_H 1024
extern int gsTargetW, gsTargetH; /* a render target's size in GS pixels, as the back end made it (at most GS_W x GS_H) */

#define MAX_VERTS (1 << 20)
#define MAX_DRAWS (1 << 16)
#define MAX_TARGETS 24
#define MAX_VU_VERTS (1 << 19)
#define MAX_VU_IDX (1 << 20)
/* Four views can submit all four fighters plus scenery in each view. The old
 * 8192 limit silently truncated the bottom views midway through their models.
 * Keep indices within the interpolation path's signed 16-bit range. */
#define MAX_VU_UNIFORMS 32768
#define MAX_TEX 8192
#define TEX_BUCKETS 32768 /* a power of two, four times MAX_TEX */
#define MAX_CLUTS 64
/* Strength of glare and glow in percent of what the game's passes give (BT3_GLOW=<percent>; F6 / F7 change
   it by 10). Default 60: the user's choice on 2026-10-06 (100 looked too strong at the glare's peaks). */
#define GLOW_DEFAULT 60

/* A vertex of a draw list, interleaved the way every back end receives it. */
typedef struct Vtx {
    float x, y, z;
    uint8_t r, g, b, a;
    float s, t, q;
} Vtx;

/* A texture or a frame-buffer attachment inside a back end. What a draw samples from is stored as this:
   the Vulkan back end keeps its SDL_GPUTexture * in it, the OpenGL back end its GLuint. 0 = none (the
   callers fall back to the white texture). */
typedef uintptr_t GsTex;

/* std140 layout of the uniform block the vertex programs take (shaders/vu0.vert and friends). */
typedef struct Vu0Uniform {
    float boneA[16], boneB[16], pivotA[4], pivotB[4], screen[16], light[4], color0[4], color1[4], misc[4];
    float light2[4]; /* program 1: the y components of 10..13 (the second texture coordinate of its layer 1) */
    float target[4]; /* x: GS pixels per texel of the target (SCALE for a work buffer at the PS2's resolution, target_lowres; 0 = 1) */
} Vu0Uniform;

/* The shared side of a render target: everything that is GS state (which frame-buffer address it is,
   whether it holds a picture, when it was last used). The colour / aux / depth attachments are the back
   end's, in arrays parallel to gsTargets[]. */
typedef struct GsTarget {
    uint32_t fbp;
    int cleared;
    unsigned draws; /* this frame */
    uint32_t gen;   /* upload generation of its first page when it was last drawn to */
    int stale;      /* a pass that should have filled it was dropped: its contents are not what the game expects */
    unsigned last;  /* frame it was last asked for */
    int lowres;     /* drawn at the PS2's own resolution, one texel per GS pixel in the corner of its texture (the glow's
                       work buffers: gs_draw.c target_lowres) */
} GsTarget;

/* One recorded primitive. Everything inside is GS state or a handle a back end made (`tex`, `pipeline`); a
   back end replays the list by rebuilding its passes around the current target and calling the pipeline. */
extern float gsZMax; /* gs_draw.c */

/* An energy light of the frame (gs_draw.c light_add, a script mod's bt3.look energy_light): where on the screen (GS
   pixels), how far it reaches, its depth (the game's / 65536) and colour, how strong. The grade pass (native effect
   6, shaders/grade.frag) lights what is round it. A frame's lights are a set of their own, so a back end drawing an
   earlier frame reads that frame's. */
#define GS_LIGHTS 16
#define GS_LIGHT_SETS 8
typedef struct GsLight { float x, y, rad, z, r, g, b, w; } GsLight;
extern GsLight gsGradeLights[GS_LIGHT_SETS][GS_LIGHTS];
extern int gsGradeLightCount[GS_LIGHT_SETS];

typedef struct GsDraw {
    uint32_t object; /* display-list actor/model identity; presentation only */
    uint32_t hud; /* 0 outside the HUD, otherwise 1 + its 2D anchor */
    int vu;      /* 1, 2, 3: vertex programs' vertices (gsVuVerts, uniform block at `uniform`); 0: gsVerts */
    int uniform;
    int native; /* 0: primitives; otherwise a native full-screen effect (PORT_FX_*) at this point of the frame;
                   3: a table pass (dclut.frag) with `tex` = its table and `src` = which byte indexes it */
    int src;
    uint32_t first, count;
    int target;
    GsTex tex;
    int tex_is_target;
    int sampler;
    int pipeline; /* the back end's pipeline index (GsBackend.pipeGet) */
    int32_t mode[4];
    float misc[4];
    float rect[4];  /* a frame buffer as texture: the part of it the GS would address (u0, v0, u1, v1 in its uv);
                       a texture pack's replacement drawn as 2D art: the piece's own rectangle of the sheet */
    float orig[4];  /* a texture pack's replacement: xy = the original texture's size in texels, z = its largest alpha */
    float portrait[2]; /* outer screen edge and signed fade width; zero width outside portraits */
    float blendc;
    int scissor[4]; /* x, y, width, height, at SCALE */
    int wall;       /* triangles of the wall at the edge of the map (gs_draw.c, Port_WallMesh): in-between pictures draw it anew */
    uint8_t scene_class; /* Remaster Fase 1: semantic class (DrSceneClass) */
} GsDraw;

/* The formats a texture pack's replacement can be in (matches gs_texpack.h's TexPackImage.format). */
#define GS_TEXFMT_RGBA8 0
#define GS_TEXFMT_BC1 1
#define GS_TEXFMT_BC2 2
#define GS_TEXFMT_BC3 3
#define GS_TEXFMT_ASTC4 4 /* ASTC 4x4 (Android: gs_astc.cpp's copies of a pack's replacements) */

/* The frame being recorded. A back end's frameEnd reads these, uploads the vertices, replays the list and
   clears the counters for the next frame. */
extern GsDraw *gsDraws;
extern uint32_t gsDrawCount;
/* The 2D of BT4's character select drawn at the screen's own resolution (markers 0x66 on, 0x67 off: src/menu/
   port_charsel.c), not into the game's picture at its internal one: the ranges of the frame's draws between the two.
   The Vulkan back end leaves them out of the picture and draws them over it once it is on the screen, scaled to it
   (gs_gpu.c overlay_replay); the others draw them as ever. A draw is never merged across a marker (gsMergeFloor). */
#define GS_OVERLAY_MAX 16
extern uint32_t gsOverlayFrom[GS_OVERLAY_MAX], gsOverlayTo[GS_OVERLAY_MAX];
extern int gsOverlayCount, gsOverlayOn;
extern uint32_t gsMergeFloor;
extern int gsBattleHudStart;
extern int gGsUiNativeRes;
void GsDraw_OverlayReset(void); /* (with the frame's draws: wherever gsDrawCount goes back to 0) */
int GsDraw_InOverlay(uint32_t n); /* draw n is in one of the ranges */
void GsDraw_PrepareNativeUi(int ovlTarget, uint32_t (*pipeKeyFn)(int));
extern Vtx *gsVerts;            /* MAX_VERTS of them, malloc'd in GsGpu_Init */
extern uint32_t gsVertCount;
extern float *gsVuVerts;        /* 12 floats per vertex, as the vertex programs get them */
extern uint32_t gsVuVertCount;
/* The triangles of the vertex programs' draws: three indices into gsVuVerts each. A draw's `first` and `count`
   are a range of these. (A strip's vertices are stored once; as a list of whole triangles they were stored three
   times, 11 MB a frame in a two-player fight, built here and copied to the graphics card.) */
extern uint32_t *gsVuIdx;
extern uint32_t gsVuIdxCount;
extern Vu0Uniform *gsVuUni;
extern uint32_t gsVuUniCount;
extern GsTarget gsTargets[MAX_TARGETS];
extern int gsTargetCount;
extern int gsTexCount;          /* textures in the shared decode cache */
extern GsTex gsWhite;           /* the back end's 1x1 white texture */
extern int gsPendingScale4;     /* the user asked for a new SCALE (in quarters): applied between two frames */
extern unsigned gsFxOff;        /* effects the user can switch off (BT3_FX_OFF, or F1..F5 while running) */
extern int gsGlowPercent, gsGlarePercent, gsSharpBlur;
extern int gsFilter;           /* the picture onto the screen (ui.h, PortVideo.filter); the Vulkan back end */
extern int gsAnchor;            /* widescreen: which part of the screen the 2D pieces being drawn belong to */
extern int gsDepthByteIsFog;    /* the top byte of the depth page as the game last left it */
extern unsigned gsNative;       /* native effect markers seen this frame */
extern unsigned gsSkipped;      /* primitives of PS2-only passes dropped this frame */
extern int gGsMainFbp;          /* the frame buffer the game shows (gs_sony.c), -1 before the first swap */
extern int gGsOtherFbp;         /* BT4: the other frame buffer, where the picture is being drawn (bt4_shim.c); BT3: -1 */
extern int gGsFastPostFx;       /* Passada 2: 0.5x half-res glow/blur work buffers & fast bilinear (setting "fast_postfx") */
extern int gGsDrs;              /* Passada 2: optional Dynamic Resolution Scaling 0.75x..1.0x (setting "drs") */
extern uint32_t gGsMergedDraws; /* Passada 2: draws coalesced per frame */
void GsGpu_DrsTick(double frameMs);
void GsGpu_DrsFlush(void);
void GsGpu_DrsSet(int on);
int GsAdpf_ThermalLevel(void);
/* created / spent since the front end last cleared them (gs_core.c's slow-frame report) */
extern unsigned gGpuNewTex, gGpuNewTexPixels, gGpuNewPipes;
extern unsigned gGpuTexReplaced; /* textures taken from a texture pack so far */
extern uint64_t gGpuTexNs, gGpuPipeNs, gGpuEndNs;

/* The colour write mask FRAME.FBMSK turns into, in the bit values every back end's masks use (R=1, G=2,
   B=4, A=8: the SDL_GPU_COLORCOMPONENT_* values, and the same bits behind GL's glColorMask). */
#define GS_CC_R 1u
#define GS_CC_G 2u
#define GS_CC_B 4u
#define GS_CC_A 8u

/* The interface a back end implements (gs_gpu.c today, gs_gl.c in time). All GPU state stays the back
   end's: the shared layer only hands it handles and asks for the few numbers it must know (whether it can
   still take a texture this frame, a target's attachments). */
typedef struct GsBackend {
    const char *name;                     /* "vulkan", "opengl" */
    int (*init)(void);                    /* window + device + fixed pipelines + white texture; 0 = failed */
    void (*frameEnd)(void);               /* events, uploads, replay the list, present, UI, screenshots */
    void (*scaleChanged)(void);           /* gsScale4 just changed: wait idle, drop and rebuild what is sized */
    GsTex (*whiteTex)(void);              /* the 1x1 white texture made in init */
    GsTex (*texCreate)(uint32_t w, uint32_t h, int format, int levels); /* 0 = at capacity / unsupported */
    int (*texUpload)(GsTex tex, int level, uint32_t w, uint32_t h, int format, const void *px, uint32_t bytes); /* takes ownership of px; 0 = dropped */
    void (*texDestroy)(GsTex tex);
    int (*texSlotsLeft)(void);            /* how many more textures it can take this frame */
    void (*targetEnsure)(int i);          /* create the attachments of shared target i */
    void (*targetDrop)(int i);            /* release them */
    GsTex (*targetColor)(int i);
    GsTex (*targetAux)(int i);
    GsTex (*targetDepth)(int i);
    int (*pipeGet)(uint32_t key);         /* the back end's pipeline for a key, creating it if new */
    int (*targetRead)(int i, uint8_t *rgba); /* target i's picture as 512 x 448 RGBA, top row first; 0 = not read */
    void (*targetCopy)(int src, int dst);    /* the colour of target src into target dst, as it is now */
} GsBackend;

extern GsBackend sVulkanBackend; /* gs_gpu.c */
extern GsBackend sGlBackend;     /* gs_gl.c */
#ifdef _WIN32
extern GsBackend sDirect3D9Backend;
extern GsBackend sDirect3D11Backend;
extern GsBackend sDirect3D12Backend; /* same SDL GPU command path, offline DXIL shaders */
#endif
void GsDraw_WindowDestroy(void); /* failed initialization only */

/* gs_draw.c: the shared target table's entry for a frame-buffer address (create: one is made if absent,
   with the back end's attachments through GsBackend.targetEnsure). */
int GsDraw_TargetGet(uint32_t fbp, int create);
int GsDraw_DateRegion(uint32_t k, int *x, int *y, int *w, int *h); /* what the snapshot at draw k has to cover (0: nothing) */

void GsGpu_TitlePoll(void); /* gs_draw.c */

#endif

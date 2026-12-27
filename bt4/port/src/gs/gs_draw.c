/*
 * Graphics Synthesizer, the capture side of the GPU back ends (gs_gpu.c: Vulkan, gs_gl.c: OpenGL).
 *
 * gs_core.c still decodes what the game sends and keeps GS memory; this file takes over at "a primitive with
 * the current GS registers": it records every primitive of the frame as a GsDraw (what to draw, where, with
 * which texture and which pipeline), decodes GS memory into ordinary RGBA textures and keeps them cached.
 * The back end replays the list at the end of the frame.
 *   render targets   one per GS frame-buffer address in use, GS_W x GS_H GS pixels at SCALE times the PS2's
 *                    resolution; the shared table holds the GS state, each back end its attachments
 *   textures         GS memory decoded to ordinary RGBA textures, cached by TEX0 / TEXA and the upload
 *                    generation of the pages they occupy; a frame buffer used as a texture is sampled directly
 *   blending         the GS equation ((A - B) * C >> 7) + D mapped onto blend factors, as a key of pure GS
 *                    state bits the back end turns into its own blend state
 *   alpha            1.0 = 0x80, so that "source alpha" blending needs no extra scaling
 * Not handled yet: a target sampled while it is being drawn to, region clamp / repeat, destination-alpha tests,
 * frame-buffer masks, 16-bit targets' precision.
 */
#include <pthread.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <time.h>
#ifdef _WIN32
#define WIN32_LEAN_AND_MEAN
#define NOMINMAX
#include <windows.h>
#undef near
#undef far
#endif
#include <SDL3/SDL.h>   /* the one window both back ends share */
#include "gs_internal.h"
#include "gs_draw.h"
#include "../../include/port_render_markers.h"
#include "menu_wide_layout.h"
#include "menu_panel_layout.h"
static uint32_t sPresentationObject;
#include "ui.h"         /* PortVideo and the window helpers */
#include "gs_texpack.h" /* texture packs (replacement textures) */
#include "gs_remaster.h" /* Remaster Fase 1..5: semantic classifier + cached anime HD upscaler */
#include "menu_text.h"  /* editable labels in the original menu texture slots */
#include "menu_labels.h"      /* European menu art and native language selector pictures */
#include "mods.h"             /* the look script mods ask for (bt3.look) */
#include <math.h>

/* Stage-name overlay: defined here (C) so both the renderer (gs_gpu.c) and the game's menu (menu_c_e.c) can
   reach them without C++ name mangling. Where they mean is in ui.h. */
volatile int gUiPresentX, gUiPresentY, gUiPresentW, gUiPresentH;
volatile int gUiNameX, gUiNameY, gUiNameW, gUiNameH;
volatile int gUiNameIdx = -1;
volatile int gUiNameReady;
volatile int gUiSongX, gUiSongY, gUiSongW, gUiSongH;
volatile int gUiSongIdx = -1;
volatile int gUiSongReady;
volatile int gUiSongLit; /* the added song's name is the one of the open music list (the game's second name style) */

extern int Port_Setting(const char *name, int def); /* plat_settings.c: the saved settings */
extern void Port_SettingSave(const char *name, int value);
extern int Port_IsWide(void);   /* plat_stub.c */
extern unsigned long long Port_BlankNs(void); /* plat_stub.c: 16.68 ms, less in an online session at 120% */
extern int Port_AspectMilli(void);
extern void Port_SetAspectMilli(int milli), Port_AudioRefresh(void), Port_SettingsWrite(void);
extern int gPortMenuMode;       /* headless.c: the menus are running */
extern int Port_MenusWide(void); /* plat_stub.c: the menu layout "Widescreen" */
int gsChipUp;                   /* markers 0x64, 0x65 (port_charsel.c) */
int gsWhole2D;                  /* markers 0x62, 0x63 (port_charsel.c): the 2D being drawn is not narrowed in a wide picture */
extern int Port_PageAspectMilli(void); /* plat_stub.c: the shape of the page shown now (4:3 in the menus if asked for) */
extern int gPortMusicPercent, gPortSePercent, gPortVoicePercent, gPortStagePercent;

static GsBackend *sBackend;
#include "gs_portrait_fade.h"
static unsigned sPortraitFrame=~0u;
extern int Port_TagBattleRenderActive(void);

/* Test-only readback: a network wait must present the completed image without
   changing it. Read the real render target rather than comparing game state. */
static uint32_t tag_present_hash(int target) {
    static uint8_t pixels[512 * 448 * 4];
    uint32_t hash = 2166136261u;
    if (target < 0 || !sBackend->targetRead(target, pixels)) return 0;
    for (unsigned i = 0; i < sizeof(pixels); ++i) hash = (hash ^ pixels[i]) * 16777619u;
    return hash;
}

/* The last picture again, with the overlay on it (Port_UiBanner, ui.cpp), and the window's events taken: for the
   game's thread while it waits inside a blank (the start of an online match, gs/net.c), so that the window shows
   something and does not look hung. The frame being recorded is set aside and left as it was for the blank's own
   end. At most every 1/30 s. Nothing of the game's state is touched (the renderer's memory is not part of it). */
void Gs_HoldFrame(void) {
    static uint64_t last;
    uint64_t now = SDL_GetTicksNS();
    uint32_t draws = gsDrawCount, verts = gsVertCount, vuVerts = gsVuVertCount, vuIdx = gsVuIdxCount, vuUni = gsVuUniCount;
    unsigned targetDraws[MAX_TARGETS], skipped = gsSkipped, native = gsNative;
    int anchor = gsAnchor;
    static unsigned audited;
    int audit = Port_TagBattleRenderActive() && getenv("BT4_RENDER_TEST") && getenv("BT4_TAG_PRESENT_AUDIT") && audited < 32;
    int target = -1;
    uint32_t before = 0;

    if (sBackend == NULL || now - last < 33000000ull) {
        return;
    }
    /* Never call sBackend->frameEnd() from the game thread when the render thread owns sDev / ImGui / GL context. */
    if (Gs_RenderThreaded() && !Gs_OnRenderThread()) {
        return;
    }
    last = now;
    for (int i = 0; i < gsTargetCount; ++i) targetDraws[i] = gsTargets[i].draws;
    if (audit) {
        target = gGsMainFbp >= 0 ? GsDraw_TargetGet((uint32_t)gGsMainFbp, 0) : -1;
        before = tag_present_hash(target);
    }
    {
        extern uint64_t gDrawStartNs;
        uint64_t savedStart = gDrawStartNs;
        int savedOvlCnt = gsOverlayCount, savedOvlOn = gsOverlayOn, savedHudStart = gsBattleHudStart;
        uint32_t savedFloor = gsMergeFloor;
        uint32_t savedFrom[GS_OVERLAY_MAX], savedTo[GS_OVERLAY_MAX];
        memcpy(savedFrom, gsOverlayFrom, sizeof(savedFrom));
        memcpy(savedTo, gsOverlayTo, sizeof(savedTo));
        gDrawStartNs = 0;
        gsDrawCount = gsVertCount = gsVuVertCount = gsVuIdxCount = gsVuUniCount = 0;
        gsOverlayCount = 0; gsOverlayOn = 0; gsMergeFloor = 0; gsBattleHudStart = -1;
        sBackend->frameEnd();
        gDrawStartNs = savedStart;
        gsOverlayCount = savedOvlCnt; gsOverlayOn = savedOvlOn; gsMergeFloor = savedFloor; gsBattleHudStart = savedHudStart;
        memcpy(gsOverlayFrom, savedFrom, sizeof(savedFrom));
        memcpy(gsOverlayTo, savedTo, sizeof(savedTo));
    }
    gsDrawCount = draws;
    gsVertCount = verts;
    gsVuVertCount = vuVerts;
    gsVuIdxCount = vuIdx;
    gsVuUniCount = vuUni;
    gsAnchor = anchor; gsSkipped = skipped; gsNative = native;
    for (int i = 0; i < gsTargetCount; ++i) gsTargets[i].draws = targetDraws[i];
    if (audit) {
        uint32_t after = tag_present_hash(target);
        fprintf(stderr, "tag hold pixels: frame=%u target=%d pending-draws=%u before=%08X after=%08X stable=%d\n",
                gGsFrame, target, draws, before, after, before == after);
        ++audited;
    }
}
extern int Bt4MenuHD_Request(const uint32_t *, int, int, int, uint64_t, uint32_t **);
/* BT4 R3: native artworks and glyph sprites come only from disc or the external pack. */
static const int sMenuHD = 0;
static int sOnlineQualityScale = -1;
extern int Port_GameProfileMenuActive(void);
static int sSmooth2d = 1; /* the setting "2D filtering" (smooth_2d; BT3_2D_SMOOTH=0/1 wins): 1 smooth */
static int sWholeFrame; /* the draw being set up shows a frame the game read back (the cross-fade) */

#ifdef __ANDROID__
/* "Screen": the picture takes the shape of the device's own screen (the launcher's "Tela"; saved as aspect_milli 0). */
static int sAspectAuto;
#else
#define sAspectAuto 0
#endif

/* The one window both back ends share: shape (aspect), full screen and display are the renderer's, not a
   back end's, so the settings window and F11 work the same whichever back end is running. */
static SDL_Window *sWindow;
/* Called once a frame by the back ends: when the check of the game data (plat_verify.c) has found it modified, the
   window's title says so from then on, so that a screenshot of the window carries it. */
void GsGpu_TitlePoll(void) {
    extern int Port_DataState(void);
    static int done;
    if (!done && sWindow != NULL && Port_DataState() == 2) {
        SDL_SetWindowTitle(sWindow, "BT4decomp [modified game data]");
        done = 1;
    }
}
static int sFullscreen;
static float sWantAspect;
static int sDisplaySetting;

int gsScale4 = 8;
int gsTargetW = GS_W, gsTargetH = GS_H; /* the back end's render targets in GS pixels (the Vulkan one: 512) */
int gsPendingScale4;
/* The online screens (menu/port_tbo.c) are drawn at most at this resolution (in quarters; 0: no cap): pictures and
   letters of a 2D page are no sharper on a phone's screen above it, and 5x or 6x there cost the frames that made
   the menus slow. The player's own choice (sUserScale4) is what the settings show and keep, and comes back after. */
static int sScreenCap4;
static int sUserScale4;
/* ... and the redesigned online screens at least at this one (in quarters; 0: none): their pictures and letters are
   made for the phone's own pixels, and a lower picture stretched to the screen blurred them. Kept as the cap is. */
static int sScreenFloor4;
/* An online session (its character select and fights) runs under the online screens, which stay open meanwhile
   (menu/port_tbo.c): the floor is set aside for it, the player's own resolution then, and comes back after. */
static int sScreenAside;
GsTex gsWhite;
GsDraw *gsDraws;
uint32_t gsDrawCount;
Vtx *gsVerts;
uint32_t gsVertCount;
float *gsVuVerts;
uint32_t gsVuVertCount;
uint32_t *gsVuIdx;
uint32_t gsVuIdxCount;
Vu0Uniform *gsVuUni;
uint32_t gsVuUniCount;
GsTarget gsTargets[MAX_TARGETS];
int gsTargetCount;
int gsTexCount;
extern int gGsNoBcTextures; /* gs_gl.c: the OpenGL ES renderer without DXT textures */
int gGsAstcTextures; /* the back end takes ASTC 4x4 textures (gs_gpu.c, gs_gl.c) */
int gGsAstcOn;       /* the setting "astc" (off by default since 0.7.2: the conversion runs on the CPU while the game plays):
                        texture pack replacements kept as ASTC copies (gs_astc.cpp) */
#ifdef __ANDROID__
extern int GsAstc_Load(const char *src, TexPackImage *img);
extern void GsAstc_Queue(const char *src);
#endif
/* How many decoded textures are kept. When full, all not used for two seconds go in one sweep. The game keeps
   rewriting its texture memory, so in a fight the count climbs by hundreds every few seconds: on Android a smaller
   cache keeps the GPU memory lower (phones share it with everything else) and each sweep shorter (a sweep of
   thousands of textures in one frame is a stutter). With a texture pack on, the whole cache, as before.
   Lite mode (setting "dr_lite": what the launcher turns on for the weakest GPUs, Mali-G52 and Mali-G57 with few
   cores) keeps half as many, and 384 MB at most: a TECNO KI5k (Mali-G57) ran out of memory with ~3000 kept in a long
   fight, its driver could make no more textures and the game crashed (1.1.0). And once the driver could not make one,
   on any machine, at most 3/4 of what was kept then (tex_cap_cut): the next new texture sweeps down to it. */
static int sTexCapCut; /* (0: no such cap) */
#ifdef __ANDROID__
static int tex_lite(void) {
    static int lite = -1;
    if (lite < 0) {
        lite = Port_Setting("dr_lite", 0) != 0;
    }
    return lite;
}
static int tex_cap(int packOn) {
    int cap = packOn ? MAX_TEX : tex_lite() ? 1536 : 3072; /* (a pack's textures come from storage: kept longer) */
    return sTexCapCut != 0 && sTexCapCut < cap ? sTexCapCut : cap;
}
#define TEX_CAP tex_cap(sTexPackOn && TexPack_Count() != 0)
#else
#define TEX_CAP (sTexCapCut != 0 ? sTexCapCut : MAX_TEX)
#endif
/* and how much GPU memory they may take: a texture pack's replacements can be megabytes each */
#ifdef __ANDROID__
/* scaled by the phone's memory (as ARMSX2 sizes its texture pools by the GPU: the GPU's memory is the phone's): 384 MB
   up to 4 GB of RAM, 512 MB up to 6 GB, 768 MB above (what every phone had before). BT3_TEX_MB=<n> for a test. */
#include <unistd.h>
static unsigned long long tex_bytes_cap(void) {
    static unsigned long long cap;
    if (cap == 0) {
        long pages = sysconf(_SC_PHYS_PAGES), size = sysconf(_SC_PAGESIZE);
        unsigned long long ram = pages > 0 && size > 0 ? (unsigned long long)pages * (unsigned long long)size : 0;
        cap = ram == 0 ? (768ull << 20) : ram <= (4500ull << 20) ? (384ull << 20) : ram <= (6500ull << 20) ? (512ull << 20) : (768ull << 20);
        if (tex_lite() && cap > (384ull << 20)) {
            cap = 384ull << 20; /* (Lite mode: as a phone of 4 GB, see TEX_CAP) */
        }
        if (getenv("BT3_TEX_MB") != NULL && atoi(getenv("BT3_TEX_MB")) > 0) {
            cap = (unsigned long long)atoi(getenv("BT3_TEX_MB")) << 20;
        }
        fprintf(stderr, "bt3: texture cache: up to %llu MB and %d textures (%llu MB of memory%s)\n", cap >> 20, tex_cap(0), ram >> 20,
                tex_lite() ? ", Lite mode" : "");
    }
    return cap;
}
#define TEX_BYTES_CAP tex_bytes_cap()
#else
#define TEX_BYTES_CAP (6ull << 30)
#endif
unsigned gsFxOff;
static int sPerformanceMode;
int GsDraw_PerformanceMode(void) { return sPerformanceMode; }
/* The Tag Team's light graphics (setting "tag_lite": launcher, and the in-game menu while a fight runs): only in a Tag
   Team fight, the other modes of the game never see it. Everything it leaves out is left out where it is DRAWN, never
   where the game computes it: a phone with it on and another with it off play the same fight in the same online match.
   Here: the effects of the settings window off, and the picture at 1x at most (sScreenCap4). The rest is in the game's
   drawing code (Port_TagLite): half the aura's flames, of the speed lines, of the particles and of a stage's smoke, no
   fighters' shadows, no heat haze; and, outside online, no hair and cloth physics. */
static int gPortTagLiteOn, sTagLite = -1;
int Port_TagLite(void) {
    return gPortTagLiteOn;
}
/* The Tag Team's own look, lighter than the game's, in its fights only: 1 no toon layer (the second drawing of every
   strip of a fighter) on far fighters; 4 half of the ki and blast effects; 8 a softer toon layer and lighter yellows
   (gfxm_d_c.c). With the launcher's cheat "tag_flat", 2: no toon layer on any fighter. All of it only in what is drawn.
   Measured on a 5x5 fight at 114%: draws 5694 -> 2816 a picture, 8.1 -> 5.6 ms; with the cheat 612, 1.75 ms. */
static int gPortTagFight, sTagDown = -1;
int gsNoToon; /* (the render walk's: between the markers 0xC0 and 0xC1) */
int Port_TagDown(int bit) {
    if (sTagDown < 0) {
        sTagDown = 1 | 4 | 8 | (Port_Setting("tag_flat", 0) != 0 ? 2 : 0);
    }
    return gPortTagFight && (sTagDown & bit) != 0;
}
int Port_TagKiLess(void) {
    return gPortTagLiteOn || Port_TagDown(4);
}
#define FX_OFF() (gsFxOff | (gPortTagLiteOn ? 63u : 0u))
int gsGlowPercent = GLOW_DEFAULT;
int gsFilter;
int gsGlarePercent = GLOW_DEFAULT;
/* Lite mode (setting "dr_lite", the launcher's Settings > Performance): a glow chain whose strength is 0 is left out
   whole (gfxm_a.c GfxPost_DrawGlow: its passes on the work pages and the pass that adds it back, which then adds
   nothing). [glow] is the chain's tint: the sky's glare passes its level as a grey with alpha 0 (see sGlowIsGlare). */
int Port_GlowSkip(unsigned glow) {
    static int lite = -1;
    if (lite < 0) {
        lite = Port_Setting("dr_lite", 0) != 0;
    }
    return lite && ((glow >> 24) == 0 ? gsGlarePercent : gsGlowPercent) == 0;
}
int gsSharpBlur = 1; /* the setting "Sharp stage blur" (sharp_blur): see draw_state */
static int sGlowIsGlare; /* the glow chain under way is the sky's glare (gfxm_a.c GfxPost_DrawGlow: see below) */
static int sBlockSample; /* the draw being set up reads a work buffer at the GS's 1x (orig.x): pipeline_get, key bit 25 */
static int sTexPackOn = 1; /* the setting: use the texture pack (if one was found) */
int gsAnchor;
static int sEdgeTop; /* widescreen menus, part 18: 1, only pieces starting in the page's top 200 lines go to an edge (gs_marker.c,
                         PORT_MENU_PAGE_EDGE_TOP: Character Reference's pages of a character, their window below in the middle);
                         2, the pieces right of x 100 above line 400 against the right edge (PORT_MENU_PAGE_LIST: its list) */
static float sNudgeY; /* and this far down (PORT_MENU_LEFT_UP: up) */
static float sNudge; /* widescreen menus: moved this far across after the narrowing (PORT_MENU_CENTER_NUDGE) */
static int sFillWide; /* widescreen menus: in parts 13..15 too, pieces as wide as the 4:3 screen reaching its bottom fill (the
                          versus menu's scenery; its windows, as wide, end above it) */
static int sMenuFree; /* widescreen menus: the clip being drawn moves (markers 0x2D / 0x2E, gs_marker.c): not cut */
static int tagHudViewport;
/* A fight's HUD in a picture wider than 4:3 (setting hud_layout, BT3_HUD=<n> for a test):
     0  the side panels at the screen's edges (as since widescreen)
     1  the same, with the health bars drawn longer, up to the timer (hud_b.c, pull request #28)
     2  everything about the middle of the screen: the 4:3 layout as it is, with the scene wider around it */
static int sHudLayout;
static unsigned sHudFrame;
static int sHudSeen;
/* 1 = the HUD's side panels were drawn within the last few frames (a few: frames left out by frame skipping). */
int GsDraw_HudShown(void) {
    return sHudSeen && gGsFrame - sHudFrame <= 6;
}
int Port_HudLayout(void) {
    return sHudLayout;
}
int gsDepthByteIsFog;
unsigned gsNative;
unsigned gsSkipped;
unsigned gGpuNewTex, gGpuNewTexPixels, gGpuNewPipes; /* created since the front end last cleared them (slow-frame report) */
unsigned gGpuTexReplaced; /* textures taken from a texture pack so far */
uint64_t gGpuTexNs, gGpuPipeNs, gGpuEndNs; /* time spent decoding textures, creating pipelines, in GsGpu_FrameEnd */
/* The same for the picture being drawn only, where it is drawn (the render thread's, or the game's): BT3_DRAW_LOG
   (gs_gpu.c, draw_log). From the start of its list (GsGpu_ListStart). */
uint64_t gDrawStartNs, gDrawTexNs, gDrawPipeNs, gDrawUpBytes, gDrawImgNs, gDrawLookNs, gDrawVuNs, gDrawXferNs;
unsigned gDrawNewTex, gDrawImgMade, gDrawImgFreed, gDrawImgPooled; /* (the last three counted in gs_gpu.c: graphics-chip images, uploads) */
int gDrawLogged; /* the picture's line is written (Smooth motion's other pictures of the list are not) */

/* Widescreen menus: whether a 2D piece is moving (sliding in or out), so that it is not cut at the 4:3 screen's
   edges: it then comes in from the edge of the wide picture. A piece is known from frame to frame by its first
   corner's texture coordinates and its size (the one of its kind in the frame: several alike, cells or letters, are taken as still); one whose left edge
   moved within the last 10 frames is moving. A still one is cut there as before: the game parks pieces just off the
   4:3 screen, which narrowed would come into sight. */
#define MOVE_SLOTS 1024
typedef struct { uint64_t key; float x0, x1; unsigned seen, moved; int count; } MovePiece;
static MovePiece sMove[MOVE_SLOTS];
static int menu_piece_moving(const Vtx *v, const Vtx *last, float x0, float x1, float h) {
    static int off = -1;
    uint64_t key = 1469598103934665603ull;
    float st[4];
    const unsigned char *b = (const unsigned char *)st;
    unsigned i, slot;
    MovePiece *m;
    if (off < 0) {
        off = getenv("BT3_MENU_MOVECLIP") != NULL; /* (testing: cut moving pieces too, as before) */
    }
    if (off) {
        return 0;
    }
    st[0] = v->s;
    st[1] = v->t;
    st[2] = last->s;
    st[3] = last->t;
    for (i = 0; i < sizeof(st); i++) {
        key = (key ^ b[i]) * 1099511628211ull;
    }

    slot = (unsigned)(key ^ (key >> 32)) & (MOVE_SLOTS - 1);
    for (i = 0; i < 8; i++, slot = (slot + 1) & (MOVE_SLOTS - 1)) {
        m = &sMove[slot];
        if (m->key == key || m->key == 0 || gGsFrame - m->seen > 30) {
            break;
        }
    }
    if (i == 8) {
        return 0;
    }
    if (m->key != key || gGsFrame - m->seen > 30) {
        m->key = key; m->x0 = x0; m->x1 = x1; m->seen = gGsFrame; m->moved = 0; m->count = 1;
        return 0;
    }
    if (m->seen == gGsFrame) { /* a second one alike in this frame: alike pieces are taken as still */
        m->count++;
        return 0;
    }
    if (m->count > 1) {
        m->count = 1;
        m->x0 = x0;
        m->x1 = x1;
        m->seen = gGsFrame;
        return 0;
    }
    if ((x0 - m->x0 > 0.25f || m->x0 - x0 > 0.25f || x1 - m->x1 > 0.25f || m->x1 - x1 > 0.25f) &&
        x0 - m->x0 < 128.0f && m->x0 - x0 < 128.0f) {
        m->moved = gGsFrame; /* (a jump of more than 128 in a frame is a piece put in its place, not sliding: the versus
                                menu's window of values, put off the 4:3 screen as the settings open) */
    }
    m->x0 = x0;
    m->x1 = x1;
    m->seen = gGsFrame;
    return m->moved != 0 && gGsFrame - m->moved <= 1; /* (as soon as it stops it is cut: parked off the screen) */
}

static void menu_hd_trim(uint64_t incoming);
static void texture_cache_trim(void);
static int sInBattleHud = 0;
static int sLastRemTexKey = -1;
static uint64_t sRemUpLiveBytes = 0;
static int sRemUpThisFrame = 0;
static void remaster_flush_upscaled(void);

void GsGpu_ListStart(void) {
    texture_cache_trim();
    menu_hd_trim(0);
    sMenuFree = 0;
    sInBattleHud = 0;
    Remaster_BeginFrame(gGsFrame);
    remaster_flush_upscaled();
    sRemUpThisFrame = 0;
    gsNoToon = 0; /* (a list begins with the toon layer on, whatever a skipped picture left: GsGpu_Native returns early there) */
    gDrawStartNs = SDL_GetTicksNS(); /* (gs_gpu.c's clock, where it is compared) */
    gDrawTexNs = gDrawPipeNs = gDrawUpBytes = gDrawImgNs = gDrawLookNs = gDrawVuNs = gDrawXferNs = 0;
    gDrawNewTex = gDrawImgMade = gDrawImgFreed = gDrawImgPooled = 0;
    gDrawLogged = 0;
}

static uint64_t gpu_now(void) {
    struct timespec ts;
    clock_gettime(CLOCK_MONOTONIC, &ts);
    return (uint64_t)ts.tv_sec * 1000000000u + (uint64_t)ts.tv_nsec;
}

/* GS memory -> an RGBA texture, cached by TEX0 / TEXA and the content of the pages it occupies. */
typedef struct Tex {
    uint64_t tex0, texa;
    uint64_t hdKey; /* decoded RGBA identity; GS uploads can move identical artwork between pages */
    int hdPending; /* enlargement factor while the original is being shown */
    uint32_t gen;
    GsTex tex;
    unsigned last; /* frame last used */
    int replaced;  /* 1: texture pack, 2: vector menu labels, 3: packed shared glyphs, 4: enlarged menu artwork */
    int battleText; /* the source texture has Battle font artwork, even with Original selected */
    uint32_t ow, oh, rw, rh; /* then: the original's size and the replacement's */
    uint64_t bytes; /* Uploaded storage, including compressed mip levels. */
    uint32_t amax;           /* and the largest alpha byte of the original */
    int pack;                /* a texture pack's replacement still being read (gs_texpack.c), or -1 */
    uint32_t packAlpha;      /* and the amax it will have */
    int hasMips;             /* Remaster Fase 1: mipmap pyramid for 3D anisotropic sampling */
    uint8_t remasterUp;      /* 1: upscaled or mipmapped by Remaster (flushed cleanly when switching to Classic PS2) */
    float avg[3];            /* its average colour, weighted by alpha, 0..1 (an energy light's colour is in its texture) */
} Tex;
static Tex sTex[MAX_TEX];
static uint16_t sTexBucket[TEX_BUCKETS]; /* index + 1 of a cache entry, 0 = empty (open addressing) */

/* LRU eviction when cache stays full after dropping 2s-old entries: evicts oldest until 7/8 of each cap, never current frame. */
static const Tex *sLruTex;
static int tex_lru_cmp(const void *a, const void *b) {
    unsigned x = sLruTex[*(const int *)a].last, y = sLruTex[*(const int *)b].last;
    return x < y ? -1 : x > y ? 1 : *(const int *)a - *(const int *)b;
}
static void tex_lru_pick(const Tex *t, int count, unsigned now, uint64_t bytes, uint64_t capBytes, int capCount, uint8_t *drop) {
    static int order[MAX_TEX];
    int n = 0, i, left = count;
    uint64_t wantBytes = capBytes - capBytes / 8;
    int wantCount = capCount - capCount / 8;
    for (i = 0; i < count; i++) {
        drop[i] = 0;
        if (t[i].last != now) {
            order[n++] = i;
        }
    }
    sLruTex = t;
    qsort(order, (size_t)n, sizeof(order[0]), tex_lru_cmp);
    for (i = 0; i < n && (left > wantCount || bytes > wantBytes); i++) {
        drop[order[i]] = 1;
        bytes -= t[order[i]].bytes;
        left--;
    }
}
static Tex *sLast; /* the entry the previous lookup returned */
static uint64_t sTextureBytes;
#define sTexBytes sTextureBytes /* (Dragon Rage's name for the same sum: one counter) */

static void remaster_flush_upscaled(void) {
    int remKey = (gDrRemaster.preset > DR_REMASTER_CLASSIC) ? (gDrRemaster.tex_hd | (Remaster_AnisoLevel() << 4)) : 0;
    int i, n;
    if (sLastRemTexKey >= 0 && remKey != sLastRemTexKey && gsTexCount > 0 && sBackend != NULL) {
        int dropped = 0;
        for (n = 0, i = 0; i < gsTexCount; i++) {
            if (sTex[i].remasterUp) {
                sBackend->texDestroy(sTex[i].tex);
                sTextureBytes = (sTextureBytes >= sTex[i].bytes) ? (sTextureBytes - sTex[i].bytes) : 0;
                dropped++;
            } else {
                sTex[n++] = sTex[i];
            }
        }
        if (dropped > 0) {
            gsTexCount = n;
            sLast = NULL;
            memset(sTexBucket, 0, sizeof(sTexBucket));
            for (i = 0; i < gsTexCount; i++) {
                uint32_t h = ((uint32_t)(sTex[i].tex0 ^ (sTex[i].tex0 >> 17) ^ (sTex[i].tex0 >> 35)) ^
                              (uint32_t)(sTex[i].texa * 2654435761u) ^ (sTex[i].gen * 40503u)) & (TEX_BUCKETS - 1);
                while (sTexBucket[h] != 0) { h = (h + 1) & (TEX_BUCKETS - 1); }
                sTexBucket[h] = (uint16_t)(i + 1);
            }
            fprintf(stderr, "remaster: flushed %d cached HD/mip textures on mode change (remKey=%d)\n", dropped, remKey);
        }
    }
    sLastRemTexKey = remKey;
    sRemUpLiveBytes = 0;
    if (gDrRemaster.preset > DR_REMASTER_CLASSIC) {
        for (i = 0; i < gsTexCount; i++) {
            if (sTex[i].remasterUp) sRemUpLiveBytes += sTex[i].bytes;
        }
    }
}
#define HD_ALIAS_COUNT 2048
/* Identical menu artwork is repeatedly uploaded at different GS addresses.
   Remember those addresses without decoding and rerasterizing the same image.
   Handle + content checks invalidate an alias when its cache slot is recycled. */
static struct { uint64_t tex0,texa,hdKey; GsTex handle; uint32_t gen,index; } sHdAlias[HD_ALIAS_COUNT];

/* ---- The look script mods ask for (gs/mods.c bt3.look, mods.h ModsLook). Only the picture changes, never the fight.

   Shading: the fighters' second layer (vertex program 0, layer 1; shaders/vu0.vert) looks up a small ramp texture
   by how much a point faces the light, from the fighter's shadow colour to its lit colour. The ramp is redrawn
   (toon_sharpen): wider (256 texels, so its filtering does not blur the edge), its shadow side one cool tone (toward
   blue-violet, not too dark), its lit side the ramp's lightest colour a little livelier, a soft edge of a few pixels
   between them: the look of later anime games. Its colours stay the fighter's, so it suits any model.
   Rim: the same triangles again after that layer, adding light along the silhouette (vu0.vert layer 6).
   Energy: what adds its light to a fight's picture (ki blasts, beams, sparks: Cs * alpha + Cd) drawn livelier.
   Vivid, ambient, energy light: the grade pass over the picture as the HUD begins (native effect 6, marker 0x70 of
   src/battle/hud_0.c; shaders/grade.frag, drawn by gs_gpu.c). */
static int sToonWanted; /* the texture asked for now is a fighter's shading ramp (GsGpu_DrawVu0, layer 1) */
static float sTexAvg[3] = {1.0f, 1.0f, 1.0f}; /* (texture_get: the average colour of the texture being made) */
/* The energy lights of the frame: every additive draw of a fight is a light where it is on the screen, at its depth,
   in its colour (vertex colour times its texture's average); nearby ones merged, the GS_LIGHTS strongest kept. */
static GsLight sLights[GS_LIGHTS];
static int sLightCount, sLightSet;
static unsigned sLightFrame = ~0u, sGradeFrame = ~0u;
/* Etapa 2 (Breeze): Passive camera & sky telemetry captured read-only from VU4 (never alters map geometry!). */
static unsigned sWindCamFrame = ~0u;
static int sWindHaveSolid = 0;
static Vu0Uniform sWindUni;
static int sWindTarget = -1;
static int sWindScissor[4];
static float sWindGroundY = 0.0f;
static int sWindGroundSamples = 0;
static float sWindSkyR = 0.0f, sWindSkyG = 0.0f, sWindSkyB = 0.0f;
static int sWindSkyCount = 0;
GsLight gsGradeLights[GS_LIGHT_SETS][GS_LIGHTS];
int gsGradeLightCount[GS_LIGHT_SETS];

static void light_add(float x0, float y0, float x1, float y1, float z, float r, float g, float b) {
    float cx = (x0 + x1) * 0.5f, cy = (y0 + y1) * 0.5f, rad = fmaxf(x1 - x0, y1 - y0) * 0.5f;
    float w = (r + g + b) / 3.0f * fminf(rad, 160.0f);
    int i, weakest = 0;
    if (sLightFrame != gGsFrame) {
        sLightFrame = gGsFrame;
        sLightCount = 0;
    }
    if (rad < 2.0f || w <= 0.02f) {
        return;
    }
    for (i = 0; i < sLightCount; i++) { /* one that overlaps on the screen and in depth: the two as one */
        GsLight *l = &sLights[i];
        float dx = l->x - cx, dy = l->y - cy;
        if (dx * dx + dy * dy < (l->rad + rad) * (l->rad + rad) * 0.36f && fabsf(l->z - z) < 0.02f) {
            float k = w / (l->w + w);
            float nx0 = fminf(l->x - l->rad, cx - rad), nx1 = fmaxf(l->x + l->rad, cx + rad);
            float ny0 = fminf(l->y - l->rad, cy - rad), ny1 = fmaxf(l->y + l->rad, cy + rad);
            l->x = (nx0 + nx1) * 0.5f;
            l->y = (ny0 + ny1) * 0.5f;
            l->rad = fmaxf(nx1 - nx0, ny1 - ny0) * 0.5f;
            l->z += (z - l->z) * k;
            l->r += (r - l->r) * k; l->g += (g - l->g) * k; l->b += (b - l->b) * k;
            l->w += w;
            return;
        }
        if (l->w < sLights[weakest].w) {
            weakest = i;
        }
    }
    if (sLightCount < GS_LIGHTS) {
        i = sLightCount++;
    } else if (sLights[weakest].w < w) {
        i = weakest;
    } else {
        return;
    }
    sLights[i].x = cx; sLights[i].y = cy; sLights[i].rad = rad; sLights[i].z = z;
    sLights[i].r = r; sLights[i].g = g; sLights[i].b = b; sLights[i].w = w;
}

/* The ramp `px` (w x h, GS RGBA) redrawn at `sharp` (1..100) into a new picture 256 wide: *ow, *oh. NULL: left as
   it is. */
static uint32_t *toon_sharpen(const uint32_t *px, uint32_t w, uint32_t h, int sharp, uint32_t *ow, uint32_t *oh) {
    static const float kCool[3] = {0.84f, 0.84f, 1.10f};
    const uint32_t W = w < 256 ? 256 : w;
    uint32_t *out = (uint32_t *)malloc((size_t)W * h * 4), x, y;
    const float k = sharp / 100.0f;
    if (out == NULL) {
        return NULL;
    }
    for (y = 0; y < h; y++) {
        const uint8_t *row = (const uint8_t *)(px + (size_t)y * w);
        float lmin = 1e9f, lmax = -1e9f, lit[3], shade[3], ll, sl;
        uint32_t imin = 0, imax = 0;
        int ch;
        for (x = 0; x < w; x++) {
            const uint8_t *c = row + x * 4;
            float l = c[0] * 0.3f + c[1] * 0.59f + c[2] * 0.11f;
            if (l < lmin) { lmin = l; imin = x; }
            if (l > lmax) { lmax = l; imax = x; }
        }
        for (ch = 0; ch < 3; ch++) { /* the shadow tone a little over a third of the way to the lit one: its darkest
                                        alone made dark suits nearly black */
            lit[ch] = row[imax * 4 + ch];
            shade[ch] = row[imin * 4 + ch] + (lit[ch] - row[imin * 4 + ch]) * 0.38f;
        }
        ll = (lit[0] + lit[1] + lit[2]) / 3.0f;
        sl = (shade[0] + shade[1] + shade[2]) / 3.0f;
        for (x = 0; x < W; x++) {
            /* the original at this point of the wider ramp, linearly */
            float sx = ((float)x + 0.5f) * w / W - 0.5f, f, l, t, e;
            int x0 = (int)floorf(sx), x1 = x0 + 1;
            uint8_t o[4], *dst = (uint8_t *)(out + (size_t)y * W + x);
            f = sx - (float)x0;
            x0 = x0 < 0 ? 0 : x0 > (int)w - 1 ? (int)w - 1 : x0;
            x1 = x1 < 0 ? 0 : x1 > (int)w - 1 ? (int)w - 1 : x1;
            for (ch = 0; ch < 4; ch++) {
                o[ch] = (uint8_t)(row[x0 * 4 + ch] + (row[x1 * 4 + ch] - row[x0 * 4 + ch]) * f + 0.5f);
            }
            l = o[0] * 0.3f + o[1] * 0.59f + o[2] * 0.11f;
            t = lmax - lmin > 4.0f ? (l - lmin) / (lmax - lmin) : 0.5f;
            e = t < 0.36f ? 0.0f : t > 0.6f ? 1.0f : (t - 0.36f) / 0.24f; /* (the soft edge) */
            e = e * e * (3.0f - 2.0f * e);
            for (ch = 0; ch < 3; ch++) {
                float b = ll + (lit[ch] - ll) * 1.12f;                 /* (lit: a little more saturated) */
                float a = (sl + (shade[ch] - sl) * 1.15f) * kCool[ch]; /* (shadow: saturated, cooler) */
                float want = a + (b - a) * e;
                want = want < 0.0f ? 0.0f : want > 255.0f ? 255.0f : want;
                dst[ch] = (uint8_t)(o[ch] + (want - o[ch]) * k + 0.5f);
            }
            dst[3] = o[3];
        }
    }
    *ow = W;
    *oh = h;
    return out;
}

/* The 256-colour tables as textures, by their entries (64 slots): found by a hash, taken only if every entry is the
   same. (By the hash alone two different tables were one: the object glow's table and the glare's ramp, which differ
   only in alpha, came out the same with teen Gohan's third costume on Namek, and the glow of the fighters was drawn
   through the glare's ramp, every pixel of the stage as if it glowed: a white picture, seen by a player.) */
static struct { uint32_t hash, last; GsTex tex; } sCluts[MAX_CLUTS];
static uint32_t sClutPx[MAX_CLUTS][256]; /* (apart: the slots the lookup goes through stay together) */

static uint32_t tex_bucket(uint64_t t0, uint64_t texa, uint32_t gen) {
    uint64_t h = (t0 ^ (texa * 0x9E3779B97F4A7C15ull) ^ ((uint64_t)gen << 17)) * 0xD6E8FEB86659FD93ull;
    return (uint32_t)(h >> 40) & (TEX_BUCKETS - 1);
}

/* A hash of the palette entries a texture uses (16 or 256 at `cbp`), remembered until one of the palette's pages is
   written again. The page hashes are too coarse here: a page holds up to 32 palettes, and the game rewrites some
   of them every frame (lit palettes, the fighters' palettes painted for the see-through pass), which made every
   texture with a palette in the same page count as new and be decoded again, hundreds per frame on some stages. */
static uint32_t clut_hash(uint32_t cbp, uint32_t cpsm, uint32_t count) {
    static struct { uint32_t key, gen0, gen1, hash; } memo[1024];
    uint32_t key = cbp << 5 | cpsm << 1 | (count == 256), slot = (key * 2654435761u) >> 22, h = 2166136261u, i;
    uint32_t g0 = gGsPageGen[(cbp / 32) & 511], g1 = gGsPageGen[(cbp / 32 + 1) & 511];

    if (memo[slot].key == key + 1 && memo[slot].gen0 == g0 && memo[slot].gen1 == g1) {
        return memo[slot].hash;
    }
    /* Match the decoder's CLUT coordinates. PSMT4 uses two rows of eight,
       not the first row of a sixteen-column PSMT8 palette. */
    for (i = 0; i < count; i++) {
        uint32_t x = count == 16 ? i & 7 : i & 15;
        uint32_t y = count == 16 ? i >> 3 : i >> 4;
        h = (h ^ Gs_VramRead(cbp, 1, cpsm, x, y)) * 16777619u;
    }
    memo[slot].key = key + 1;
    memo[slot].gen0 = g0;
    memo[slot].gen1 = g1;
    memo[slot].hash = h;
    return h;
}

/* Tenkaichi Budokai Online: its pictures (include/menu/tbo_art.h). The game draws one as a sprite whose TEX0 has the
   reserved format TBO_PSM and the picture's number in CBP (src/menu/port_tbo.c); it is read from tbo/ui/<name>.png
   next to the program the first time and kept, at the PNG's own size, so it is drawn at full resolution and in the
   game's own order. */
#include "../../../include/menu/tbo_art.h"
#ifdef _WIN32
#include <direct.h>
#define getcwd _getcwd
#else
#include <unistd.h> /* getcwd */
#endif
#define TBO_NAME(id, name) [id] = name, /* (by id: Z Warriors' and ours start at 80, after a gap) */
static const char *const kTboNames[TBO_ART_COUNT] = {TBO_ART_LIST(TBO_NAME)};
#undef TBO_NAME
static GsTex sTboTex[TBO_ART_COUNT];
static unsigned char sTboMissing[TBO_ART_COUNT]; /* not found or not readable: not looked for again */
static GsTex sLangTex[3];
static unsigned char sLangMissing[3];

/* Makes a texture of RGBA pixels (the GS's alpha) with its smaller copies, each half the one before, averaged by
   2 x 2: these pictures are mostly shown smaller than they are (letters, the crest), and one sample of the full
   picture per pixel shimmers. Takes `px`; 0 if no texture could be had. */
/* The smaller copies of a picture (its mipmap levels), each a quarter of the one before, colour weighted by alpha.
   lv[0] = px; returns how many levels there are. (Any thread: it only reads px and allocates.) */
static int tbo_levels(uint32_t *px, uint32_t w, uint32_t h, uint32_t *lv[12], uint32_t lw[12], uint32_t lh[12]) {
    uint32_t x, y;
    int levels = 1, k;

    lv[0] = px;
    lw[0] = w;
    lh[0] = h;
    while (px != NULL && levels < 12 && (lw[levels - 1] > 1 || lh[levels - 1] > 1)) {
        uint32_t pw = lw[levels - 1], ph = lh[levels - 1], nw = pw > 1 ? pw / 2 : 1, nh = ph > 1 ? ph / 2 : 1;
        uint32_t *src = lv[levels - 1], *dst = malloc((size_t)nw * nh * 4);
        if (dst == NULL) {
            break;
        }
        for (y = 0; y < nh; y++) {
            for (x = 0; x < nw; x++) {
                uint32_t x0 = x * 2 < pw ? x * 2 : pw - 1, x1 = x * 2 + 1 < pw ? x * 2 + 1 : pw - 1;
                uint32_t y0 = y * 2 < ph ? y * 2 : ph - 1, y1 = y * 2 + 1 < ph ? y * 2 + 1 : ph - 1;
                uint32_t c[4] = {src[y0 * pw + x0], src[y0 * pw + x1], src[y1 * pw + x0], src[y1 * pw + x1]}, out = 0, ch;
                uint32_t aw = 0;
                for (k = 0; k < 4; k++) {
                    aw += c[k] >> 24;
                }
                for (ch = 0; ch < 24; ch += 8) { /* colour weighted by alpha: no dark rims round what is cut out */
                    uint32_t sum = 0;
                    for (k = 0; k < 4; k++) {
                        sum += ((c[k] >> ch) & 0xFF) * ((c[k] >> 24) + (aw == 0 ? 1 : 0));
                    }
                    out |= (aw != 0 ? sum / aw : sum / 4) << ch;
                }
                dst[y * nw + x] = out | ((aw + 2) / 4) << 24;
            }
        }
        lv[levels] = dst;
        lw[levels] = nw;
        lh[levels] = nh;
        levels++;
    }
    return levels;
}

/* Uploads a picture and its levels (made by tbo_levels, or made here); takes them. 0 when it could not. */
static GsTex tbo_upload_levels(uint32_t *lv[12], uint32_t lw[12], uint32_t lh[12], int levels) {
    uint32_t *px = lv[0], w = lw[0], h = lh[0];
    GsTex tex;
    int k;

    if (px != NULL && sBackend->texSlotsLeft() < levels) {
        for (k = 1; k < levels; k++) {
            free(lv[k]);
        }
        levels = 1;
    }
    tex = px != NULL ? sBackend->texCreate(w, h, GS_TEXFMT_RGBA8, levels) : 0;
    if (tex == 0) {
        for (k = 0; k < levels; k++) {
            free(lv[k]);
        }
        return 0;
    }
    for (k = 0; k < levels; k++) {
        sBackend->texUpload(tex, k, lw[k], lh[k], GS_TEXFMT_RGBA8, lv[k], lw[k] * lh[k] * 4);
    }
    return tex;
}

static GsTex tbo_upload(uint32_t *px, uint32_t w, uint32_t h) {
    uint32_t *lv[12], lw[12], lh[12];
    int levels = tbo_levels(px, w, h, lv, lw, lh);

    return tbo_upload_levels(lv, lw, lh, levels);
}

/* The lines of letters (gs/tbo_text.c): each place's texture and what it shows, and what the place gave in which
   frame (`shown` in `frame`: one answer a frame, so a line's outline and fill are always the same picture, and a
   picture given in this frame is not destroyed before its end). */
extern uint32_t TboText_Version(uint32_t id);
extern uint32_t *TboText_Pixels(uint32_t id, uint32_t *version, uint32_t *w, uint32_t *h);
static struct {
    GsTex tex, shown;
    uint32_t version, frame;
} sTboText[TBO_TEXT_SLOTS];

/* A new line's picture (its letters, their outline: tens of milliseconds of the processor on a phone for a long
   line, and the cursor of the online screens changes two or three at each step) is made on a thread of its own with
   its smaller copies; the renderer only uploads it when it is ready. Meanwhile the place shows what it showed, or
   nothing (a line that is new: clear, not a white box). */
#define TEXT_JOBS 8
/* A job whose place has not been drawn for this many frames is given up (its picture freed): the page changed, or
   the line did (a status that updates), before it was collected. Collected only when its own place was drawn again,
   such jobs stayed for good; once all eight were stuck no new line got a picture and every new line stayed clear
   (all the words of a Tag Team page gone, seen on a tablet when creating a room). */
#define TEXT_JOB_STALE 30
typedef struct {
    int state; /* 0 free, 1 asked, 2 being made, 3 made */
    uint32_t slot, version, *lv[12], lw[12], lh[12];
    int levels;
} TboTextJob;
static TboTextJob sTextJob[TEXT_JOBS];
static SDL_Mutex *sTextLock;
static SDL_Condition *sTextWake;
static SDL_Thread *sTextThread;
static GsTex sClearTex;

static int tbo_text_thread(void *arg) {
    (void)arg;
    SDL_LockMutex(sTextLock);
    for (;;) {
        TboTextJob *j = NULL;
        uint32_t version = 0, w = 0, h = 0, *px;
        int i;

        for (i = 0; i < TEXT_JOBS && j == NULL; i++) {
            if (sTextJob[i].state == 1) {
                j = &sTextJob[i];
            }
        }
        if (j == NULL) {
            SDL_WaitCondition(sTextWake, sTextLock);
            continue;
        }
        j->state = 2;
        SDL_UnlockMutex(sTextLock);
        px = TboText_Pixels(TBO_TEXT_BASE + j->slot, &version, &w, &h);
        j->levels = px != NULL ? tbo_levels(px, w, h, j->lv, j->lw, j->lh) : 0;
        SDL_LockMutex(sTextLock);
        j->version = version;
        j->state = 3;
    }
    return 0;
}

/* What a place shows while its new picture is not ready: nothing (clear). Not the picture it had: that is another
   line's, and the game already lays the place out at the new line's measures, so the old letters were stretched
   into them for a few frames (the letters looked bent while moving through the menus). */
static GsTex tbo_text_keep(uint32_t slot) {
    sTboText[slot].shown = sClearTex != 0 ? sClearTex : gsWhite;
    sTboText[slot].frame = gGsFrame;
    return sTboText[slot].shown;
}

static GsTex tbo_text_texture(uint32_t id) {
    uint32_t slot = id - TBO_TEXT_BASE, version = TboText_Version(id);
    GsTex old = sTboText[slot].tex, tex = 0;
    int i, asked = 0;

    if (sTboText[slot].frame == gGsFrame && sTboText[slot].shown != 0) {
        return sTboText[slot].shown; /* (a line is two draws, its outline and its fill: both get the same) */
    }
    if (old != 0 && sTboText[slot].version == version) {
        sTboText[slot].shown = old;
        sTboText[slot].frame = gGsFrame;
        return old;
    }
    if (sTextLock == NULL) { /* (once) */
        sTextLock = SDL_CreateMutex();
        sTextWake = SDL_CreateCondition();
        sTextThread = sTextLock != NULL && sTextWake != NULL ? SDL_CreateThread(tbo_text_thread, "tbo letters", NULL) : NULL;
        if (sTextThread == NULL) {
            fprintf(stderr, "bt3: no thread for the online screens' letters: made on the renderer's\n");
        }
    }
    if (sClearTex == 0 && sBackend->texSlotsLeft() > 0) {
        uint32_t *clear = calloc(1, 4);
        if (clear != NULL && (sClearTex = sBackend->texCreate(1, 1, GS_TEXFMT_RGBA8, 1)) != 0) {
            sBackend->texUpload(sClearTex, 0, 1, 1, GS_TEXFMT_RGBA8, clear, 4);
        } else {
            free(clear);
        }
    }
    if (sTextThread != NULL) { /* jobs of places no longer drawn: given up (TEXT_JOB_STALE) */
        SDL_LockMutex(sTextLock);
        for (i = 0; i < TEXT_JOBS; i++) {
            TboTextJob *j = &sTextJob[i];
            int k;
            if ((j->state != 1 && j->state != 3) || j->slot == slot || gGsFrame - sTboText[j->slot].frame <= TEXT_JOB_STALE) {
                continue; /* (2: the thread is making it; it is given up once made) */
            }
            for (k = 0; k < j->levels; k++) {
                free(j->lv[k]);
            }
            j->levels = 0;
            j->state = 0;
        }
        SDL_UnlockMutex(sTextLock);
    }
    if (sTextThread == NULL) { /* (as it was: here and now) */
        uint32_t w, h, *px;
        if (sBackend->texSlotsLeft() <= 0) {
            return tbo_text_keep(slot);
        }
        px = TboText_Pixels(id, &version, &w, &h);
        tex = px != NULL ? tbo_upload(px, w, h) : 0;
    } else {
        SDL_LockMutex(sTextLock);
        for (i = 0; i < TEXT_JOBS; i++) {
            TboTextJob *j = &sTextJob[i];
            if (j->state == 0 || j->slot != slot) {
                continue;
            }
            asked = 1;
            if (j->state == 3) {
                if (j->version == version && j->levels > 0 && sBackend->texSlotsLeft() >= j->levels) {
                    tex = tbo_upload_levels(j->lv, j->lw, j->lh, j->levels);
                } else { /* (made for an older line, or no room: dropped; asked again below) */
                    int k;
                    for (k = 0; k < j->levels; k++) {
                        free(j->lv[k]);
                    }
                    asked = 0;
                }
                j->state = 0;
                j->levels = 0;
            }
        }
        if (!asked && tex == 0) {
            for (i = 0; i < TEXT_JOBS && sTextJob[i].state != 0; i++) {
            }
            if (i < TEXT_JOBS) {
                sTextJob[i].state = 1;
                sTextJob[i].slot = slot;
                sTextJob[i].levels = 0;
                SDL_SignalCondition(sTextWake);
            }
        }
        SDL_UnlockMutex(sTextLock);
    }
    if (tex == 0) {
        return tbo_text_keep(slot);
    }
    if (old != 0) {
        sBackend->texDestroy(old); /* (not given in this frame: that would have been answered above) */
    }
    sTboText[slot].tex = tex;
    sTboText[slot].shown = tex;
    sTboText[slot].version = version;
    sTboText[slot].frame = gGsFrame;
    return tex;
}

/* Films in place of pictures: tbo/ui/bg.mpg for the backdrop (bg.png), tbo/ui/raditz.mpg for Raditz from the waist
   up (raditz_bust.png). MPEG-1 (pl_mpeg), played round and round, their last picture leading into their first.
   Decoded here, one picture when its time has come, only while the screens draw it; a pause between two draws (the
   screens left and opened again) goes on from where it was. A film with `alpha` is two pictures one above the other:
   the colours on top, below them how solid each pixel is (white solid, black clear). No film, or one that cannot be
   read: the picture, as before. */
#define PL_MPEG_IMPLEMENTATION
#include "../../third_party/pl_mpeg/pl_mpeg.h"
typedef struct {
    const char *name;
    int alpha;
    int tried;
    plm_t *plm;
    GsTex tex;
    uint32_t frame, w, h;
    uint64_t lastMs;
    double due; /* seconds of film owed */
    /* the decoding, on a thread of its own (a picture of the film costs milliseconds of the processor: on the
       renderer's thread a phone dropped frames): it keeps the next picture ready, the renderer takes it */
    SDL_Thread *thread;
    SDL_Mutex *lock;
    SDL_Condition *wake;
    uint32_t *ready; /* the next picture (RGBA, the GS's alpha), NULL while it is being made */
    int want;        /* the thread makes the next one */
    int fails;       /* pictures in a row that could not be made (the thread's, or the renderer's without it) */
    int failed;      /* the thread gave up and has left (under lock): the renderer takes the film down */
    int stop;        /* requested clean shutdown when leaving the screen (under lock) */
} TboFilm;
/* A film whose pictures cannot be made (a damaged file, no memory) is given up after this many tries in a row,
   about a second, and the picture (tbo/ui/<name>.png) is shown instead. Before, the thread tried again every
   10 ms for as long as the program ran. */
#define TBO_FILM_TRIES 100
static TboFilm sTboFilm = {"bg", 0};
static TboFilm sRaditzFilm = {"raditz", 1};
static TboFilm sTrunksFilm = {"trunks", 1}; /* the Online main screen's new look: Bardock */
static TboFilm sHubBgFilm = {"hub_bg", 0};  /* the Online screens' animated Planet Vegeta backdrop */

static uint8_t *tbo_film_read(const char *name, size_t *len) {
    const char *base = SDL_GetBasePath();
    char path[1024], cwd[768], local[128];
    const char *tries[3];
    uint8_t *bytes = NULL;
    int i;

    snprintf(path, sizeof(path), "%stbo/ui/%s.mpg", base != NULL ? base : "", name);
    snprintf(local, sizeof(local), "port/tbo/ui/%s.mpg", name);
    tries[0] = path;
    if (getcwd(cwd, sizeof(cwd) - 64) != NULL) {
        size_t n = strlen(cwd);
        snprintf(cwd + n, sizeof(cwd) - n, "/tbo/ui/%s.mpg", name);
        tries[1] = cwd;
    } else {
        tries[1] = local + 5; /* "tbo/ui/<name>.mpg" */
    }
    tries[2] = local;
    for (i = 0; i < 3 && bytes == NULL; i++) {
        FILE *fp = fopen(tries[i], "rb");
        long n;
        if (fp == NULL) {
            continue;
        }
        if (fseek(fp, 0, SEEK_END) == 0 && (n = ftell(fp)) > 0 && fseek(fp, 0, SEEK_SET) == 0 && (bytes = malloc((size_t)n)) != NULL) {
            if (fread(bytes, 1, (size_t)n, fp) == (size_t)n) {
                *len = (size_t)n;
                fprintf(stderr, "bt3: artwork: %s (film, %ld bytes)\n", tries[i], n);
            } else {
                free(bytes);
                bytes = NULL;
            }
        }
        fclose(fp);
    }
    return bytes;
}

/* One picture of the film, as the renderer uploads it: RGBA, the GS's alpha (0x80 opaque; a film with alpha: from
   the lower picture's red). NULL at the film's end without a loop, or without memory. */
static uint32_t *tbo_film_picture(TboFilm *film) {
    plm_frame_t *pic = plm_decode_video(film->plm);
    uint32_t *px, i, h = film->alpha ? film->h / 2 : film->h;

    if (pic == NULL) { /* (at its end pl_mpeg says so once, then the loop starts it again: the first picture of the next round) */
        pic = plm_decode_video(film->plm);
    }
    if (pic == NULL || (px = malloc((size_t)film->w * film->h * 4)) == NULL) {
        return NULL;
    }
    plm_frame_to_rgba(pic, (uint8_t *)px, (int)film->w * 4);
    for (i = 0; i < film->w * h; i++) {
        uint32_t a = film->alpha ? ((px[i + film->w * h] & 0xFFu) * 128u + 127u) / 255u : 0x80u;
        px[i] = (px[i] & 0x00FFFFFFu) | (a << 24);
    }
    return px;
}

static int tbo_film_thread(void *arg) {
    TboFilm *film = (TboFilm *)arg;

    SDL_LockMutex(film->lock);
    for (;;) {
        uint32_t *px;

        while (!film->want && !film->stop) {
            SDL_WaitCondition(film->wake, film->lock);
        }
        if (film->stop) {
            SDL_UnlockMutex(film->lock);
            return 0;
        }
        film->want = 0;
        SDL_UnlockMutex(film->lock);
        px = tbo_film_picture(film); /* (the film is this thread's alone once it started) */
        SDL_LockMutex(film->lock);
        free(film->ready);
        film->ready = px;
        if (px == NULL) {
            if (++film->fails >= TBO_FILM_TRIES) {
                /* (the film is the renderer's to take down, on its thread: it reads film->plm without the lock) */
                film->failed = 1;
                SDL_UnlockMutex(film->lock);
                return 0;
            }
            film->want = 1; /* (no picture: another try, or the renderer, which asks only when it takes one, would wait forever) */
            SDL_UnlockMutex(film->lock);
            SDL_Delay(10);
            SDL_LockMutex(film->lock);
        } else {
            film->fails = 0;
        }
    }
    return 0;
}

/* A film given up (TBO_FILM_TRIES): its thread (already gone or leaving), decoder, pictures and texture are let go,
   on the renderer's thread; film->plm NULL from then on, so the picture is drawn instead. Its texture was not given
   in this frame (tbo_film_texture comes here before it gives it), as for the other textures let go in a frame. */
static void tbo_film_drop(TboFilm *film) {
    if (film->thread != NULL) {
        SDL_WaitThread(film->thread, NULL);
        film->thread = NULL;
    }
    if (film->wake != NULL) {
        SDL_DestroyCondition(film->wake);
        film->wake = NULL;
    }
    if (film->lock != NULL) {
        SDL_DestroyMutex(film->lock);
        film->lock = NULL;
    }
    free(film->ready);
    film->ready = NULL;
    if (film->plm != NULL) {
        plm_destroy(film->plm); /* (the file's bytes with it: made with free_when_done) */
        film->plm = NULL;
    }
    if (film->tex != 0) {
        sBackend->texDestroy(film->tex);
        film->tex = 0;
    }
    if (!film->stop) {
        fprintf(stderr, "bt3: artwork: tbo/ui/%s.mpg: %d pictures in a row could not be decoded: the picture instead\n", film->name, film->fails);
    }
}

/* Cleanly stops a film thread and releases its decoder, RAM buffer and GPU texture so it can be re-opened later. */
static void tbo_film_release(TboFilm *film) {
    if (!film->tried && film->plm == NULL && film->tex == 0 && film->thread == NULL) {
        return;
    }
    if (film->lock != NULL) {
        SDL_LockMutex(film->lock);
        film->stop = 1;
        if (film->wake != NULL) {
            SDL_SignalCondition(film->wake);
        }
        SDL_UnlockMutex(film->lock);
    }
    tbo_film_drop(film);
    film->tried = 0;
    film->failed = 0;
    film->fails = 0;
    film->want = 0;
    film->stop = 0;
    film->frame = 0;
    film->lastMs = 0;
    film->due = 0.0;
}

static SDL_AtomicInt sPendingOnlineFilmFree;

void Port_TboFilmFreeOnline(void) {
    SDL_SetAtomicInt(&sPendingOnlineFilmFree, 1);
}

static void tbo_pending_free(void) {
    if (SDL_CompareAndSwapAtomicInt(&sPendingOnlineFilmFree, 1, 0)) {
        tbo_film_release(&sTrunksFilm);
        tbo_film_release(&sHubBgFilm);
        tbo_film_release(&sTboFilm);
        tbo_film_release(&sRaditzFilm);
    }
}

static GsTex tbo_film_texture(TboFilm *film) {
    uint64_t now = SDL_GetTicks();
    uint32_t *px = NULL;
    double step;
    uint32_t h;

    if (!film->tried) {
        size_t len = 0;
        uint8_t *bytes = tbo_film_read(film->name, &len);
        film->tried = 1;
        film->plm = bytes != NULL ? plm_create_with_memory(bytes, len, 1) : NULL;
        if (film->plm != NULL && (!plm_has_headers(film->plm) || plm_get_num_video_streams(film->plm) < 1)) {
            plm_destroy(film->plm);
            film->plm = NULL;
        }
        if (film->plm == NULL) {
            if (bytes != NULL) {
                fprintf(stderr, "bt3: artwork: tbo/ui/%s.mpg is not an MPEG-1 film: the picture instead\n", film->name);
            }
            return 0;
        }
        plm_set_audio_enabled(film->plm, 0);
        plm_set_loop(film->plm, 1);
        film->w = (uint32_t)plm_get_width(film->plm);
        film->h = (uint32_t)plm_get_height(film->plm);
        film->lock = SDL_CreateMutex();
        film->wake = SDL_CreateCondition();
        film->ready = tbo_film_picture(film); /* (the first one here: the screen has it at once) */
        film->want = 1;
        if (film->lock == NULL || film->wake == NULL || (film->thread = SDL_CreateThread(tbo_film_thread, "tbo film", film)) == NULL) {
            fprintf(stderr, "bt3: artwork: no thread for tbo/ui/%s.mpg: decoded on the renderer's\n", film->name);
        }
    }
    if (film->plm == NULL) {
        return 0;
    }
    if (film->tex != 0 && film->frame == gGsFrame) {
        return film->tex;
    }
    if (film->thread != NULL) {
        int failed;
        SDL_LockMutex(film->lock);
        failed = film->failed;
        SDL_UnlockMutex(film->lock);
        if (failed) {
            tbo_film_drop(film);
            return 0;
        }
    }
    film->frame = gGsFrame;
    step = 1.0 / (plm_get_framerate(film->plm) > 1.0 ? plm_get_framerate(film->plm) : 24.0);
    if (film->lastMs != 0 && now - film->lastMs < 500) {
        film->due += (double)(now - film->lastMs) / 1000.0;
    }
    film->lastMs = now;
    if (film->due > step * 3.0) {
        film->due = step * 3.0; /* a slow frame: the film waits rather than racing to catch up */
    }
    if (film->tex != 0 && film->due < step) {
        return film->tex;
    }
    if (film->thread != NULL) { /* the picture the thread has ready, if it has: else the last one stays a frame more */
        SDL_LockMutex(film->lock);
        px = film->ready;
        film->ready = NULL;
        if (px != NULL) {
            film->want = 1;
            SDL_SignalCondition(film->wake);
        }
        SDL_UnlockMutex(film->lock);
    } else {
        px = film->ready != NULL ? film->ready : tbo_film_picture(film);
        film->ready = NULL;
        if (px == NULL && ++film->fails >= TBO_FILM_TRIES) { /* (decoded here, without the thread: the same limit) */
            tbo_film_drop(film);
            return 0;
        }
        if (px != NULL) {
            film->fails = 0;
        }
    }
    if (px == NULL) {
        return film->tex;
    }
    if (film->tex != 0) {
        film->due -= step;
    }
    h = film->alpha ? film->h / 2 : film->h;
    if (film->tex == 0) {
        film->tex = sBackend->texCreate(film->w, h, GS_TEXFMT_RGBA8, 1);
        if (film->tex == 0) {
            free(px);
            return 0;
        }
    }
    sBackend->texUpload(film->tex, 0, film->w, h, GS_TEXFMT_RGBA8, px, film->w * h * 4); /* (px is the backend's now) */
    return film->tex;
}

/* The Profile's avatar (TBO_FAV_PORTRAIT): the portrait of the player's most used character. The menu says which
   character (Port_TboFavWant, the game's thread); here, when that changes, its portrait file is read and made the
   picture (gs/fight_panels_ui.cpp, as the fight panels read theirs), and the menu learns where the face is in it
   (Port_TboFavFace) to frame it. A character without a portrait is not looked for again until another is asked. */
extern int FightPanels_PortraitPixels(int chara, uint32_t **out, float face[3]);
static SDL_AtomicInt sFavWant;  /* the character asked for, plus 1 (0: none) */
static SDL_AtomicInt sFavReady; /* the character the picture and sFavFace are, plus 1 (0: none yet) */
static float sFavFace[3];
static GsTex sFavTex, sFavOld;
static int sFavHave;            /* what was last read (plus 1), found or not */
static uint32_t sFavShown;      /* the frame sFavTex was last given in */

void Port_TboFavWant(int chara) {
    SDL_SetAtomicInt(&sFavWant, chara >= 0 && chara < 0x100 ? chara + 1 : 0);
}

int Port_TboFavFace(int chara, float face[3]) {
    if (chara < 0 || SDL_GetAtomicInt(&sFavReady) != chara + 1) {
        return 0;
    }
    face[0] = sFavFace[0];
    face[1] = sFavFace[1];
    face[2] = sFavFace[2];
    return 1;
}

static GsTex tbo_fav_texture(void) {
    int want = SDL_GetAtomicInt(&sFavWant);
    GsTex none = sClearTex != 0 ? sClearTex : gsWhite;

    if (sFavOld != 0 && sFavShown != gGsFrame) { /* (one replaced in a frame that had drawn it: freed after it) */
        sBackend->texDestroy(sFavOld);
        sFavOld = 0;
    }
    if (want != sFavHave) {
        uint32_t *px = NULL, i;
        float face[3];
        if (sBackend->texSlotsLeft() <= 0) {
            return none; /* (no room this frame: the next one tries again) */
        }
        sFavHave = want;
        SDL_SetAtomicInt(&sFavReady, 0);
        if (sFavTex != 0) {
            if (sFavShown == gGsFrame) {
                if (sFavOld != 0) sBackend->texDestroy(sFavOld);
                sFavOld = sFavTex;
            } else {
                sBackend->texDestroy(sFavTex);
            }
            sFavTex = 0;
        }
        if (want > 0 && FightPanels_PortraitPixels(want - 1, &px, face)) {
            for (i = 0; i < 256u * 512u; i++) { /* the GS's alpha: 0x80 is opaque */
                uint32_t a = px[i] >> 24;
                px[i] = (px[i] & 0xFFFFFFu) | (((a * 128u + 127u) / 255u) << 24);
            }
            sFavTex = tbo_upload(px, 256, 512); /* (takes px) */
            if (sFavTex != 0) {
                sFavFace[0] = face[0];
                sFavFace[1] = face[1];
                sFavFace[2] = face[2];
                SDL_SetAtomicInt(&sFavReady, want);
                fprintf(stderr, "bt3: profile: avatar of character %d (face %.0f,%.0f)\n", want - 1, face[0], face[1]);
            }
        }
    }
    if (sFavTex == 0) {
        return none;
    }
    sFavShown = gGsFrame;
    return sFavTex;
}

/* 1: the picture is on the card; 0: not yet (the first draw asks for it); -1: no such file (src/battle/stg_c.c, the storm). */
int Port_TboArtState(int id) {
    if (id < 0 || id >= TBO_ART_COUNT || sTboMissing[id]) return -1;
    return sTboTex[id] != 0;
}

#include "bt4_face.inc"

/* A frame of the smoke, one level (shown larger than it is: no smaller copies needed). */
static GsTex smoke_texture(int n) {
    static GsTex tex[TBO_SMOKE_FRAMES];
    static unsigned char missing[TBO_SMOKE_FRAMES];
    uint32_t *lv[12], lw[12], lh[12], y, x;
    SDL_Surface *png, *rgba;
    char path[1024], cwd[768];

    if (tex[n] != 0 || missing[n] || sBackend->texSlotsLeft() <= 4) {
        return tex[n]; /* (0: nothing this frame) */
    }
    snprintf(path, sizeof(path), "%s/tbo/ui/smoke/%02d.png", getcwd(cwd, sizeof(cwd)) != NULL ? cwd : ".", n);
    png = SDL_LoadPNG(path);
    if (png == NULL) {
        snprintf(path, sizeof(path), "port/tbo/ui/smoke/%02d.png", n);
        png = SDL_LoadPNG(path);
    }
    rgba = png != NULL ? SDL_ConvertSurface(png, SDL_PIXELFORMAT_RGBA32) : NULL;
    if (png != NULL) {
        SDL_DestroySurface(png);
    }
    if (rgba == NULL || (lv[0] = malloc((size_t)rgba->w * rgba->h * 4)) == NULL) {
        if (rgba != NULL) {
            SDL_DestroySurface(rgba);
        }
        missing[n] = 1;
        return 0;
    }
    lw[0] = (uint32_t)rgba->w;
    lh[0] = (uint32_t)rgba->h;
    for (y = 0; y < lh[0]; y++) {
        const uint8_t *row = (const uint8_t *)rgba->pixels + (size_t)y * rgba->pitch;

        for (x = 0; x < lw[0]; x++) {
            const uint8_t *c = row + x * 4;

            lv[0][y * lw[0] + x] = (uint32_t)c[0] | (uint32_t)c[1] << 8 | (uint32_t)c[2] << 16 | (uint32_t)((c[3] * 128 + 127) / 255) << 24;
        }
    }
    SDL_DestroySurface(rgba);
    tex[n] = tbo_upload_levels(lv, lw, lh, 1);
    return tex[n];
}

static GsTex tbo_texture(uint32_t id) {
    char path[1024] = {0};
    SDL_Surface *png = NULL, *rgba = NULL;
    uint8_t *native = NULL;
    int nativeW = 0, nativeH = 0;
    uint32_t *px, w, h, x, y;
    GsTex tex;
    const char *base;
    GsTex *cached;
    unsigned char *missing;
    int languageArt = id >= TBO_LANG_BG && id <= TBO_LANG_ARROW_RIGHT;

    /* The main menu's added rows (src/menu/menu_a.c): their lettering is made from the game's own letters. */
    if(id==TBO_MAIN_ONLINE_OFF||id==TBO_MAIN_ONLINE_ON||id==TBO_MAIN_TAG_OFF||id==TBO_MAIN_TAG_ON||
       id==TBO_MAIN_ZW_OFF||id==TBO_MAIN_ZW_ON){
        static const char *const item[3]={"Tenkaichi Budokai Online","Tag Team","Z Warriors"};
        static GsTex lettering[3][2];static int tried[3];
        const int row=id==TBO_MAIN_TAG_OFF||id==TBO_MAIN_TAG_ON?1:id==TBO_MAIN_ZW_OFF||id==TBO_MAIN_ZW_ON?2:0;
        const int on=id==TBO_MAIN_ONLINE_ON||id==TBO_MAIN_TAG_ON||id==TBO_MAIN_ZW_ON;
        if(!tried[row]){
            extern int MenuLabels_Bt4MainItem(const char *,const char *,unsigned char **);
            unsigned char *pics[2]={0};const char *root=getenv("BT3_DATA");
            if(MenuLabels_Bt4MainItem(root?root:"gamedata",item[row],pics))for(int k=0;k<2;k++){
                for(int i=0;i<512*32;i++)pics[k][i*4+3]=(pics[k][i*4+3]*128u+127)/255;
                lettering[row][k]=tbo_upload((uint32_t*)pics[k],512,32); /* upload owns the pixels */
            }else for(int k=0;k<2;k++){
                uint32_t *blank=calloc(1,4);
                if(blank)lettering[row][k]=tbo_upload(blank,1,1);
            }tried[row]=1;
        }return lettering[row][on]?lettering[row][on]:gsWhite;
    }
    /* The PC's Tag Team film and emblem: here the film's still picture and the Tag icon. */
    if(id==TBO_TAG_MOVIE)id=TBO_TAG_ART;
    if(id==TBO_MAIN_TAG_EMBLEM)id=TBO_TAG_ICON;
    if (id >= TBO_TEXT_BASE && id < TBO_TEXT_BASE + TBO_TEXT_SLOTS) {
        return tbo_text_texture(id);
    }
    if (id == TBO_FAV_PORTRAIT) {
        return tbo_fav_texture();
    }
    if (id >= TBO_FACE_BASE && id < TBO_FACE_BASE + FACE_COUNT) {
        return face_texture((int)(id - TBO_FACE_BASE));
    }
    if (id >= TBO_SMOKE_BASE && id < TBO_SMOKE_BASE + TBO_SMOKE_FRAMES) {
        GsTex smoke = smoke_texture((int)(id - TBO_SMOKE_BASE));

        return smoke != 0 ? smoke : face_clear();
    }
    if (id >= TBO_ART_COUNT && !languageArt) {
        return gsWhite;
    }
    if (id == TBO_BG) { /* (BT4's online art has no Raditz bust: only the backdrop's film) */
        GsTex film = tbo_film_texture(&sTboFilm);
        if (film != 0) {
            return film;
        }
    }
    if (id == TBO_HUB_BG) { /* (animated Planet Vegeta sky; falls back to hub_bg.png if absent or on Lite/Tier-0 Android) */
#ifdef __ANDROID__
        int skipBgFilm = Port_Setting("dr_lite", 0) != 0 || Port_Setting("dr_gpu_tier", 1) <= 0;
#else
        int skipBgFilm = 0;
#endif
        if (!skipBgFilm) {
            GsTex film = tbo_film_texture(&sHubBgFilm);
            if (film != 0) {
                return film;
            }
        }
    }
    if (id == TBO_TRUNKS) { /* (no film, or one that cannot be read: trunks.png, its first picture) */
        GsTex film = tbo_film_texture(&sTrunksFilm);
        if (film != 0) {
            return film;
        }
    }
    cached = languageArt ? &sLangTex[id - TBO_LANG_BG] : &sTboTex[id];
    missing = languageArt ? &sLangMissing[id - TBO_LANG_BG] : &sTboMissing[id];
    if (*missing) return gsWhite;
    if (*cached != 0) {
        return *cached;
    }
    if (sBackend->texSlotsLeft() <= 0) {
        return gsWhite; /* (no room this frame: the next one tries again) */
    }
    if (languageArt) {
        if (MenuLabels_LanguageArtPixels((int)id, &native, &nativeW, &nativeH)) {
            w = (uint32_t)nativeW;
            h = (uint32_t)nativeH;
            snprintf(path, sizeof(path), "EU disc PZS3EU0.AFS selector texture %u", (unsigned)id);
        }
    } else {
        base = SDL_GetBasePath();
        snprintf(path, sizeof(path), "%stbo/ui/%s.png", base != NULL ? base : "", kTboNames[id]);
        png = SDL_LoadPNG(path);
        if (png == NULL) {
            /* the current folder, written out whole: on Android SDL opens a relative path inside the APK's assets,
               not in the app's folder where GameActivity copies tbo/ui (every picture was then white) */
            char cwd[768];
            if (getcwd(cwd, sizeof(cwd)) != NULL) {
                snprintf(path, sizeof(path), "%s/tbo/ui/%s.png", cwd, kTboNames[id]);
            } else {
                snprintf(path, sizeof(path), "tbo/ui/%s.png", kTboNames[id]);
            }
            png = SDL_LoadPNG(path);
        }
        if (png == NULL) { /* a source checkout: the pictures where they are kept (port/tbo/ui) */
            snprintf(path, sizeof(path), "port/tbo/ui/%s.png", kTboNames[id]);
            png = SDL_LoadPNG(path);
        }
    }
    rgba = png != NULL ? SDL_ConvertSurface(png, SDL_PIXELFORMAT_RGBA32) : NULL;
    if (png != NULL) {
        SDL_DestroySurface(png);
    }
    if (native == NULL && rgba == NULL) {
        fprintf(stderr, "bt3: artwork: cannot read %s\n", languageArt ? "EU disc selector textures" : path);
        *missing = 1;
        return gsWhite;
    }
    if (rgba != NULL) {
        w = (uint32_t)rgba->w;
        h = (uint32_t)rgba->h;
    }
    px = malloc((size_t)w * h * 4);
    for (y = 0; px != NULL && y < h; y++) {
        const uint8_t *row = native != NULL ? native + (size_t)y * w * 4 : (const uint8_t *)rgba->pixels + (size_t)y * rgba->pitch;
        for (x = 0; x < w; x++) {
            const uint8_t *c = row + x * 4;
            uint32_t imageAlpha = c[3];
            uint32_t a;
            /* The original arrow textures use 127 for their solid pixels. Preserve the antialiased edge while
               bringing the chevron itself up to full opacity over the green selection bar. */
            if (languageArt && id != TBO_LANG_BG) {
                imageAlpha = imageAlpha * 2 > 255 ? 255 : imageAlpha * 2;
            }
            a = (imageAlpha * 128 + 127) / 255; /* the GS's alpha: 0x80 is opaque */
            px[y * w + x] = (uint32_t)c[0] | ((uint32_t)c[1] << 8) | ((uint32_t)c[2] << 16) | (a << 24);
            /* the window: its inside is bands of two teals, which fall anywhere under the lines at the sizes it is
               drawn (src/menu/port_tbo.c, Tb_Panel). Every teal pixel is the darker one; the frame (grey, nearly
               black) is not teal and stays, its round corners with it. */
            if (id == TBO_KIT_WINDOW && c[3] == 255 && c[0] < 60 && c[1] >= 60 && c[1] <= 125 && c[2] + 10 >= c[1] && c[2] <= c[1] + 15) {
                px[y * w + x] = 27u | (86u << 8) | (92u << 16) | (a << 24);
            }
        }
    }
    free(native);
    if (rgba != NULL) SDL_DestroySurface(rgba);
    tex = tbo_upload(px, w, h);
    if (tex == 0) {
        return gsWhite;
    }
    *cached = tex;
    fprintf(stderr, "bt3: artwork: %s (%ux%u)\n", path, (unsigned)w, (unsigned)h);
    return tex;
}

/* Rebuild address indexes after compaction. No cross-address replacement sharing.
   Aliases contain array indices and must be invalidated when entries move. */
static void texture_cache_reindex(void) {
    unsigned i;
    sLast=NULL;sTextureBytes=0;
    memset(sHdAlias,0,sizeof(sHdAlias));
    memset(sTexBucket,0,sizeof(sTexBucket));
    for(i=0;i<(unsigned)gsTexCount;++i) {
        unsigned h=tex_bucket(sTex[i].tex0,sTex[i].texa,sTex[i].gen);
        while(sTexBucket[h])h=(h+1)&(TEX_BUCKETS-1);
        sTexBucket[h]=(uint16_t)(i+1);
        sTextureBytes+=sTex[i].bytes;
    }
}

/* A soft working-set budget, checked in constant time while below its limit.
   Retire only textures absent from four completed frame lists. A single active
   scene may exceed the budget: never destroy a texture referenced by that scene.
   A small eviction band avoids repeatedly throwing out the entire warm cache. */
/* Respect TEX_BYTES_CAP (384-768 MB scaled by RAM & dr_lite), 120-frame retention (900 for remasterUp),
   and LRU eviction via tex_lru_pick() so warm fight/HD textures are never prematurely purged after 4 frames. */
static void texture_cache_trim(void) {
    uint64_t budget = TEX_BYTES_CAP;
    int capCount = TEX_CAP;
    const char *setting = getenv("BT3_TEXTURE_CACHE_MB");
    if (setting) {
        int mb = atoi(setting);
        if (mb >= 32 && mb <= 2048) budget = (uint64_t)mb << 20;
    }
    if (sTextureBytes <= budget && gsTexCount < capCount) return;
    {
        static uint8_t drop[MAX_TEX];
        int i, n = 0, retired = 0;
        uint64_t leftBytes = sTextureBytes;
        int leftCount = gsTexCount;
        memset(drop, 0, (size_t)gsTexCount);
        /* First pass: expire textures unused for > 120 frames (900 frames for remasterUp) */
        for (i = 0; i < gsTexCount; ++i) {
            unsigned ttl = sTex[i].remasterUp ? 900u : 120u;
            if (gGsFrame - sTex[i].last > ttl) {
                drop[i] = 1;
                leftBytes -= sTex[i].bytes;
                leftCount--;
            }
        }
        /* Second pass: if still over cap, use LRU picker to bring down to 7/8 cap (never evicting current frame) */
        if (leftBytes > budget || leftCount >= capCount) {
            static uint8_t lruDrop[MAX_TEX];
            tex_lru_pick(sTex, gsTexCount, gGsFrame, sTextureBytes, budget, capCount, lruDrop);
            for (i = 0; i < gsTexCount; ++i) {
                if (lruDrop[i]) drop[i] = 1;
            }
        }
        for (i = 0; i < gsTexCount; ++i) {
            if (drop[i] && sTex[i].last != gGsFrame) {
                if (sTex[i].remasterUp && sRemUpLiveBytes >= sTex[i].bytes) sRemUpLiveBytes -= sTex[i].bytes;
                sTextureBytes -= sTex[i].bytes;
                sBackend->texDestroy(sTex[i].tex);
                ++retired;
            } else {
                sTex[n++] = sTex[i];
            }
        }
        if (retired) {
            gsTexCount = n;
            texture_cache_reindex();
        }
        if (getenv("BT3_MEMORY_LOG")) {
            fprintf(stderr, "texture working set: frame=%u MiB=%llu/%llu entries=%d retired=%d\n",
                    gGsFrame, (unsigned long long)(sTextureBytes >> 20), (unsigned long long)(budget >> 20), gsTexCount, retired);
        }
    }
}

/* Retire only older HD art when its cache exceeds 192 MiB. Keep this frame's draw references alive. */
static void menu_hd_trim(uint64_t incoming) {
    uint64_t bytes = incoming;
    uint32_t i, n = 0;
    int changed = 0;
    for (i = 0; i < (uint32_t)gsTexCount; ++i) {
        if (sTex[i].replaced == 4) { bytes += (uint64_t)sTex[i].rw * sTex[i].rh * 4; }
    }
    if (bytes <= 192ull * 1024 * 1024) { return; }
    for (i = 0; i < (uint32_t)gsTexCount; ++i) {
        if (bytes > 192ull * 1024 * 1024 && sTex[i].replaced == 4 && sTex[i].last + 4 < gGsFrame) {
            bytes -= (uint64_t)sTex[i].rw * sTex[i].rh * 4;
            sBackend->texDestroy(sTex[i].tex);
            changed = 1;
        } else { sTex[n++] = sTex[i]; }
    }
    if (!changed) { return; }
    gsTexCount = n;
    texture_cache_reindex();
}

/* How much of a texture pack's pictures a frame takes in (BT3_PACK_FRAME_MB, 4 MB; 0: no limit). Each one in is
   copied in the frame (pack_texture) and again into the upload at its end, and the driver then takes it over: with a
   large pack (18 597 DXT5 pictures, mostly 512 x 512 and 1024 x 1024 with their smaller copies) a fight's new
   effects brought 26 to 34 MB into one frame, 13 to 23 ms of uploading and as long again handing the frame over.
   Past the budget a texture keeps the original for a frame or two more and its replacement comes in a following
   frame, the way one whose file is still being read does (pack_arrived). At least one a frame comes in. */
static int pack_budget_take(const TexPackImage *pack) {
    static unsigned frame = ~0u;
    static uint64_t used, budget = ~0ull;
    uint64_t bytes = 0;
    int level;

    if (budget == ~0ull) {
        const char *e = getenv("BT3_PACK_FRAME_MB");
        budget = (uint64_t)(e != NULL ? atoi(e) : 4) * 1024 * 1024;
    }
    if (frame != gGsFrame) {
        frame = gGsFrame;
        used = 0;
    }
    for (level = 0; level < pack->levels; level++) {
        bytes += pack->bytes[level];
    }
    if (budget != 0 && used != 0 && used + bytes > budget) {
        return 0;
    }
    used += bytes;
    return 1;
}

/* A pack's levels into a new texture (the back end takes a copy of each). */
static GsTex pack_texture(const TexPackImage *pack) {
    void *copies[TEXPACK_MAX_LEVELS] = {0};
    GsTex tex;
    int level;
    if (pack->levels < 1 || pack->levels > TEXPACK_MAX_LEVELS) return 0;
    /* Reserve every CPU copy before queuing any GPU upload. If allocation
       fails, keep the existing texture and retry later without a partial
       upload referencing a destroyed GPU handle. */
    for (level = 0; level < pack->levels; level++) {
        copies[level] = malloc(pack->bytes[level]);
        if (copies[level] == NULL) {
            while (level > 0) free(copies[--level]);
            return 0;
        }
        memcpy(copies[level], pack->data[level], pack->bytes[level]);
    }
    tex = sBackend->texCreate(pack->w, pack->h, pack->format, pack->levels);
    if (tex == 0) {
        for (level = 0; level < pack->levels; level++) free(copies[level]);
        return 0;
    }
    for (level = 0; level < pack->levels; level++) {
        uint32_t lw = pack->w >> level ? pack->w >> level : 1, lh = pack->h >> level ? pack->h >> level : 1;
        sBackend->texUpload(tex, level, lw, lh, pack->format, copies[level], pack->bytes[level]);
    }
    return tex;
}

/* At most 64 source texels per new HD texture, only for energy lighting.
   No decoded-image allocation or GPU readback. Source textures are unchanged. */
static void texture_light_average(uint32_t tbp,uint32_t tbw,uint32_t psm,uint32_t tw,uint32_t th,
                                  uint32_t cbp,uint32_t cpsm,int bits,float out[3]) {
    double sum[3]={0,0,0},alpha=0;
    uint32_t nx=tw<8?tw:8,ny=th<8?th:8,x,y;
    for(y=0;y<ny;y++)for(x=0;x<nx;x++) {
        uint32_t c=Gs_VramRead(tbp,tbw,psm,(x*tw+tw/2)/nx,(y*th+th/2)/ny);
        if(bits<=8) {
            uint32_t i=bits==8?(c&0xE7)|((c&8)<<1)|((c&0x10)>>1):c&15;
            c=Gs_Expand(Gs_VramRead(cbp,1,cpsm,i&(bits==8?15:7),i>>(bits==8?4:3)),cpsm);
        } else c=Gs_Expand(c,psm);
        double a=c>>24;
        sum[0]+=(c&255)*a;sum[1]+=((c>>8)&255)*a;sum[2]+=((c>>16)&255)*a;alpha+=a;
    }
    for(x=0;x<3;x++)out[x]=alpha>0?(float)(sum[x]/alpha/255.0):1.0f;
}

/* A texture made from the original while its replacement was still being read: once the file is in, it is made
   again from that, at its first use in a frame. The one it replaces may still be in the lists of the frames before
   (Smooth motion draws the last one again while the game makes the next): it is released a few frames later. */
static void pack_arrived(Tex *c) {
    static struct { GsTex tex; unsigned frame; } old[256];
    static unsigned oldHead, oldTail;
    TexPackImage pack;
    GsTex tex;
    int got;

    while (oldTail != oldHead && old[oldTail & 255].frame + 4 <= gGsFrame) {
        sBackend->texDestroy(old[oldTail++ & 255].tex);
    }
    got = TexPack_Get(c->pack, &pack);
    if (got < 0 || (!sTexPackOn && !TexPack_IsHd(c->pack))) {
        c->pack = -1;
        return;
    }
    if (got == 0 || oldHead - oldTail == 256 || sBackend->texSlotsLeft() < pack.levels || !pack_budget_take(&pack)) {
        return; /* (not yet: asked again at the next frame's first use) */
    }
    tex = pack_texture(&pack);
    if (tex == 0) {
        return;
    }
    old[oldHead & 255].tex = c->tex;
    old[oldHead++ & 255].frame = gGsFrame;
    sTextureBytes-=c->bytes;c->bytes=0;
    for(int level=0;level<pack.levels;++level)c->bytes+=pack.bytes[level];
    sTextureBytes+=c->bytes;
    c->tex = tex;
    c->replaced = 1;
    c->rw = pack.w;
    c->rh = pack.h;
    c->amax = c->packAlpha;
    c->pack = -1;
    c->hdPending = 0; /* A completed pack upload takes precedence over software enlargement. */
    gGpuTexReplaced++;
}

static void menu_hd_arrived(Tex *c) {
    static struct { GsTex tex; unsigned frame; } old[256];
    static unsigned head, tail;
    uint32_t *pixels = NULL, w = c->ow * c->hdPending, h = c->oh * c->hdPending;
    TexPackImage upload;
    GsTex tex;
    int ready;
    while (tail != head && old[tail & 255].frame + 4 <= gGsFrame) sBackend->texDestroy(old[tail++ & 255].tex);
    ready = Bt4MenuHD_Request(NULL, c->ow, c->oh, c->hdPending, c->hdKey, NULL);
    if (ready < 0) { c->hdPending = 0; return; }
    if (!ready || head - tail == 256 || sBackend->texSlotsLeft() < 1) return;
    memset(&upload, 0, sizeof(upload)); upload.levels = 1; upload.bytes[0] = w * h * 4;
    if (!pack_budget_take(&upload)) return;
    if (Bt4MenuHD_Request(NULL, c->ow, c->oh, c->hdPending, c->hdKey, &pixels) != 1) return;
    tex = sBackend->texCreate(w, h, GS_TEXFMT_RGBA8, 1);
    if (!tex) { free(pixels); return; }
    sBackend->texUpload(tex, 0, w, h, GS_TEXFMT_RGBA8, pixels, w * h * 4);
    old[head & 255].tex = c->tex; old[head++ & 255].frame = gGsFrame;
    c->tex = tex; c->rw = w; c->rh = h; c->replaced = 4; c->hdPending = 0;
    sTextureBytes-=c->bytes;c->bytes=(uint64_t)w*h*4;sTextureBytes+=c->bytes;
}

/* Decoding a texture's rows: a large one is shared among worker threads (and the caller), which only read GS memory
   while the caller waits, so nothing after it changes. When a fight's first effects come, one frame decodes 10 to
   100 new textures; on one thread that was 20 to 30 ms of the frame. BT3_TEX_THREADS=<n>: that many workers (0: none;
   by default the logical processors less two, at most 7). */
typedef struct TexDecode {
    uint32_t tbp, tbw, psm, bits, tw, th;
    const uint32_t *lut; /* a palette's colours by index (bits <= 8) */
    uint32_t *px;
} TexDecode;

static void tex_decode_rows(const TexDecode *d, uint32_t y0, uint32_t y1) {
    uint32_t x, y;
    for (y = y0; y < y1; y++) {
        for (x = 0; x < d->tw; x++) {
            uint32_t c = Gs_VramRead(d->tbp, d->tbw, d->psm, x, y);
            /* (alpha is kept as the GS has it, 0x80 = opaque, up to 0xFF: the shader rescales it. Values above 0x80
               matter: the see-through pass gives palettes alpha 0xF9 to write an id) */
            d->px[y * d->tw + x] = d->bits > 8 ? Gs_Expand(c, d->psm) : d->lut[d->bits == 8 ? c & 0xFF : c & 0xF];
        }
    }
}

#define TEX_DECODE_CHUNK 16 /* rows taken at a time */
static pthread_mutex_t sDecLock = PTHREAD_MUTEX_INITIALIZER;
static pthread_cond_t sDecWake = PTHREAD_COND_INITIALIZER, sDecDone = PTHREAD_COND_INITIALIZER;
static const TexDecode *sDecJob;
static unsigned sDecGen, sDecNext, sDecBusy;
static int sDecWorkers = -1;

static void tex_decode_share(const TexDecode *d) { /* takes chunks of rows until there are none left */
    for (;;) {
        uint32_t y0 = __atomic_fetch_add(&sDecNext, TEX_DECODE_CHUNK, __ATOMIC_RELAXED);
        if (y0 >= d->th) {
            return;
        }
        tex_decode_rows(d, y0, y0 + TEX_DECODE_CHUNK < d->th ? y0 + TEX_DECODE_CHUNK : d->th);
    }
}

static void *tex_decode_worker(void *unused) {
    unsigned seen = 0;
    (void)unused;
    for (;;) {
        const TexDecode *d;
        pthread_mutex_lock(&sDecLock);
        while (sDecGen == seen) {
            pthread_cond_wait(&sDecWake, &sDecLock);
        }
        seen = sDecGen;
        d = sDecJob;
        pthread_mutex_unlock(&sDecLock);
        tex_decode_share(d);
        pthread_mutex_lock(&sDecLock);
        if (--sDecBusy == 0) {
            pthread_cond_signal(&sDecDone);
        }
        pthread_mutex_unlock(&sDecLock);
    }
    return NULL;
}

static void tex_decode(const TexDecode *d) {
    if (sDecWorkers < 0) {
        const char *e = getenv("BT3_TEX_THREADS");
        int n = e != NULL ? atoi(e) : SDL_GetNumLogicalCPUCores() - 2, i;
        sDecWorkers = n < 0 ? 0 : n > 7 ? 7 : n;
        for (i = 0; i < sDecWorkers; i++) {
            pthread_t t;
            if (pthread_create(&t, NULL, tex_decode_worker, NULL) != 0) {
                sDecWorkers = i;
                break;
            }
            pthread_detach(t);
        }
    }
    if (sDecWorkers == 0 || d->tw * d->th < 16384) { /* (a small one: waking the workers would cost more) */
        tex_decode_rows(d, 0, d->th);
        return;
    }
    pthread_mutex_lock(&sDecLock);
    sDecJob = d;
    __atomic_store_n(&sDecNext, 0, __ATOMIC_RELAXED);
    sDecBusy = (unsigned)sDecWorkers;
    sDecGen++;
    pthread_cond_broadcast(&sDecWake);
    pthread_mutex_unlock(&sDecLock);
    tex_decode_share(d);
    pthread_mutex_lock(&sDecLock);
    while (sDecBusy != 0) {
        pthread_cond_wait(&sDecDone, &sDecLock);
    }
    pthread_mutex_unlock(&sDecLock);
}

/* GS memory -> an RGBA texture for the current TEX0 (alpha as stored: 0x80 is opaque). The back end makes
   the texture and takes the decoded pixels (freed after it has uploaded them). */
/* Scale2x: edges of a low-resolution picture continued along their slope instead of doubled into steps. dst holds
   (2 * w) x (2 * h). */
static float chip_catmull(float t) {
    float a = t < 0.0f ? -t : t;
    if (a < 1.0f) return (1.5f * a - 2.5f) * a * a + 1.0f;
    if (a < 2.0f) return ((-0.5f * a + 2.5f) * a - 4.0f) * a + 2.0f;
    return 0.0f;
}

static void chip_upscale4x(const uint32_t *src, uint32_t w, uint32_t h, uint32_t *dst) {
    uint32_t dw = w * 4u, dh = h * 4u, ox, oy;
    uint32_t *tmp = malloc((size_t)dw * dh * 4u);
    uint32_t *out = tmp != NULL ? tmp : dst;

    for (oy = 0; oy < dh; oy++) {
        float sy = ((float)oy + 0.5f) * 0.25f - 0.5f;
        int iy = (int)floorf(sy);
        float fy = sy - (float)iy;
        float wy[4];
        int ky;
        for (ky = 0; ky < 4; ky++) wy[ky] = chip_catmull((float)(ky - 1) - fy);
        for (ox = 0; ox < dw; ox++) {
            float sx = ((float)ox + 0.5f) * 0.25f - 0.5f;
            int ix = (int)floorf(sx);
            float fx = sx - (float)ix;
            float wx[4], acc[4] = {0.0f, 0.0f, 0.0f, 0.0f};
            int kx;
            for (kx = 0; kx < 4; kx++) wx[kx] = chip_catmull((float)(kx - 1) - fx);
            for (ky = 0; ky < 4; ky++) {
                int py = iy + ky - 1;
                if (py < 0) py = 0;
                if (py >= (int)h) py = (int)h - 1;
                for (kx = 0; kx < 4; kx++) {
                    int px = ix + kx - 1;
                    float wt = wx[kx] * wy[ky];
                    uint32_t c;
                    if (px < 0) px = 0;
                    if (px >= (int)w) px = (int)w - 1;
                    c = src[(uint32_t)py * w + (uint32_t)px];
                    acc[0] += (float)(c & 0xFFu) * wt;
                    acc[1] += (float)((c >> 8) & 0xFFu) * wt;
                    acc[2] += (float)((c >> 16) & 0xFFu) * wt;
                    acc[3] += (float)((c >> 24) & 0xFFu) * wt;
                }
            }
            {
                int r = (int)(acc[0] + 0.5f), g = (int)(acc[1] + 0.5f), b = (int)(acc[2] + 0.5f), a = (int)(acc[3] + 0.5f);
                if (r < 0) r = 0; else if (r > 255) r = 255;
                if (g < 0) g = 0; else if (g > 255) g = 255;
                if (b < 0) b = 0; else if (b > 255) b = 255;
                if (a < 0) a = 0; else if (a > 255) a = 255;
                out[oy * dw + ox] = (uint32_t)r | ((uint32_t)g << 8) | ((uint32_t)b << 16) | ((uint32_t)a << 24);
            }
        }
    }
    if (tmp != NULL) {
        for (oy = 0; oy < dh; oy++) {
            uint32_t ym = oy > 0 ? oy - 1 : 0, yp = oy + 1 < dh ? oy + 1 : dh - 1;
            for (ox = 0; ox < dw; ox++) {
                uint32_t xm = ox > 0 ? ox - 1 : 0, xp = ox + 1 < dw ? ox + 1 : dw - 1;
                uint32_t c = tmp[oy * dw + ox];
                uint32_t c0 = tmp[ym * dw + ox], c1 = tmp[yp * dw + ox], c2 = tmp[oy * dw + xm], c3 = tmp[oy * dw + xp];
                int k;
                uint32_t packed = (c & 0xFF000000u);
                for (k = 0; k < 24; k += 8) {
                    int v = (int)((c >> k) & 0xFFu);
                    int avg = ((int)((c0 >> k) & 0xFFu) + (int)((c1 >> k) & 0xFFu) + (int)((c2 >> k) & 0xFFu) + (int)((c3 >> k) & 0xFFu)) >> 2;
                    int s = v + ((v - avg) * 3) / 5;
                    if (s < 0) s = 0; else if (s > 255) s = 255;
                    packed |= ((uint32_t)s << k);
                }
                dst[oy * dw + ox] = packed;
            }
        }
        free(tmp);
    }
}

/* The driver could make no texture (out of memory: SDL then gives none instead of crashing, as it did in a TECNO
   KI5k's fight, port/third_party/sdl3-patches/vulkan-texture-null-command-buffer.patch). That one is drawn white,
   and the cache keeps at most 3/4 of what it holds now (TEX_CAP), down to 512: what the sweep frees is what lets
   the driver make the next ones. */
static void tex_cap_cut(void) {
    int cut = gsTexCount * 3 / 4 > 512 ? gsTexCount * 3 / 4 : 512;
    if (sTexCapCut == 0 || cut < sTexCapCut) {
        sTexCapCut = cut;
        fprintf(stderr, "bt3: texture cache: the graphics driver made no texture with %d kept (%s): at most %d from now on\n",
                gsTexCount, SDL_GetError(), cut);
    }
}

static GsTex texture_get(int ctx, int menuHd) {
    uint64_t t0 = gGs.tex0[ctx] & 0x1FFFFFFFFFFFFFFFull, texa = gGs.texa;
    uint32_t tbp = t0 & 0x3FFF, tbw = (t0 >> 14) & 0x3F, psm = (t0 >> 20) & 0x3F, tw = 1u << ((t0 >> 26) & 15), th = 1u << ((t0 >> 30) & 15);
    uint32_t cbp = (t0 >> 37) & 0x3FFF, cpsm = (t0 >> 51) & 15;
    uint32_t bits = (uint32_t)Gs_PsmBits(psm), gen = 0, pages, i, x, y, *px;
    Tex *t;
    uint64_t tex_t0;
    TexPackImage pack;
    uint64_t texBytes = 0;
    uint32_t packMaxAlpha = 255, rw = tw, rh = th;
    int replaced = 0, menuText = 0, sharedText = 0, battleText = 0, hdPending = 0, packWait = -1;
    /* Language labels are composed before a generic HD pack's menu artwork.
     * A pack must not replace Portuguese lettering with its English bitmap. */
    int localizedMenu = gPortMenuMode && getenv("BT4_PTBR_ROOT") != NULL && bits <= 8;
    int originalBootText = Port_GameProfileMenuActive() && MenuText_IsSharedTexture((int)tbp, (int)cbp);
    int selectedFont = 0;
    uint64_t hdKey = 0;

    if (tw > 1024) { tw = 1024; }
    if (th > 1024) { th = 1024; }
    rw = tw; rh = th;
    menuHd = (menuHd || Port_GameProfileMenuActive()) && sMenuHD >= 2 && tw >= 16 && th >= 16;
    pages = ((tbw ? tbw : 1) * 64 * th * (bits == 24 ? 32 : bits) / 8 + 8191) / 8192;
    /* `gen` identifies the CONTENT: a hash over the pages the texture and its palette occupy.
       Passada 2: 256-entry direct-mapped (TEX0, pageEpoch) -> gen dirty cache skips repeated per-frame page+CLUT hashing. */
    {
        extern uint32_t gGsPageEpoch;
        static struct { uint64_t t0; uint32_t epoch, gen; uint8_t ok; } memo[256];
        uint32_t mslot = (uint32_t)(t0 ^ (t0 >> 17) ^ (t0 >> 35)) & 255u;
        if (memo[mslot].ok && memo[mslot].t0 == t0 && memo[mslot].epoch == gGsPageEpoch) {
            gen = memo[mslot].gen;
        } else {
            for (i = 0; i <= pages; i++) {
                gen = (gen ^ Gs_PageHash(tbp / 32 + i)) * 16777619u + i;
            }
            if (bits <= 8) {
                gen = (gen ^ clut_hash(cbp, cpsm, bits == 8 ? 256 : 16)) * 16777619u;
            }
            memo[mslot].t0 = t0;
            memo[mslot].epoch = gGsPageEpoch;
            memo[mslot].gen = gen;
            memo[mslot].ok = 1;
        }
    }
    /* Font replacements follow their settings and resolution. A new label catalog also refreshes cached Battle
       texture identities when the artwork is still on "Original". */
    gen ^= MenuText_TexKey((int)tw, (int)th, bits <= 8, (int)tbp, (int)cbp, MenuText_RasterScale(SCALE));
    if (menuHd) { gen ^= 0xB7404D00u + (uint32_t)sMenuHD; }
    if (originalBootText) { gen ^= 0xB007F017u; }
    gen ^= bits <= 8 ? MenuLabels_ArtKey() : 0; /* the chosen language's menu art ready: decoded again */
    int remToon = Remaster_ToonSharp();
    int toonSharp = sToonWanted ? (Mods_Look()->shading > remToon ? Mods_Look()->shading : remToon) : 0; /* (a fighter's shading ramp, redrawn: its own copy) */
    if (toonSharp > 0) { gen ^= 0x70017000u + (uint32_t)toonSharp * 0x9E3779B1u; }
    if (gDrRemaster.preset > DR_REMASTER_CLASSIC && gDrRemaster.tex_hd > 0) {
        gen ^= 0x52454D00u + (uint32_t)gDrRemaster.tex_hd * 0x010101u;
    }
    if (gsChipUp && tw == 64 && th == 64) {
        gen ^= 0x43484950u; /* (enlarged below: not the same texture as the same chip elsewhere) */
    }
    if (sTexPackOn && TexPack_Count() != 0) {
        gen ^= 0x5BD1E995u; /* with the pack and without it are different textures: switching it takes effect at once */
    }
    if (menuHd) {
        uint32_t h=tex_bucket(t0,texa,gen)&(HD_ALIAS_COUNT-1),n=sHdAlias[h].index;
        if(n<(uint32_t)gsTexCount && sHdAlias[h].handle && sHdAlias[h].tex0==t0 &&
           sHdAlias[h].texa==texa && sHdAlias[h].gen==gen && sTex[n].replaced==4 &&
           sTex[n].tex==sHdAlias[h].handle && sTex[n].hdKey==sHdAlias[h].hdKey) {
            sTex[n].last=gGsFrame;sLast=&sTex[n];return sTex[n].tex;
        }
    }
    if (sLast != NULL && sLast->tex0 == t0 && sLast->texa == texa && sLast->gen == gen) {
        if (sLast->hdPending && sLast->last != gGsFrame) menu_hd_arrived(sLast);
        if (sLast->pack >= 0 && sLast->last != gGsFrame) {
            pack_arrived(sLast);
        }
        sLast->last = gGsFrame;
        return sLast->tex; /* the common case: the same texture as the previous primitive */
    }
    {
        uint32_t h = tex_bucket(t0, texa, gen);
        while (sTexBucket[h] != 0) {
            Tex *c = &sTex[sTexBucket[h] - 1];
            if (c->tex0 == t0 && c->texa == texa && c->gen == gen) {
                if (c->hdPending && c->last != gGsFrame) menu_hd_arrived(c);
                if (c->pack >= 0 && c->last != gGsFrame) {
                    pack_arrived(c);
                }
                c->last = gGsFrame;
                sLast = c;
                return c->tex;
            }
            h = (h + 1) & (TEX_BUCKETS - 1);
        }
    }
    if (sBackend->texSlotsLeft() <= 0) {
        return gsWhite;
    }
    if (gsTexCount >= TEX_CAP || sTexBytes > TEX_BYTES_CAP) {
        /* full (by count, or by size: a texture pack's replacements are large): drop everything not used for two
           seconds; failing that, the least recently used ones (tex_lru_pick), never one this frame uses */
        unsigned keep = gGsFrame > 120 ? gGsFrame - 120 : 0;
        unsigned keepRem = gGsFrame > 900 ? gGsFrame - 900 : 0; /* keep HD stage/fighter textures 15s so VFX churn doesn't force re-upscale dips */
        int n;
        for (n = 0, i = 0; i < (uint32_t)gsTexCount; i++) {
            unsigned thresh = sTex[i].remasterUp ? keepRem : keep;
            if (sTex[i].last >= thresh) {
                sTex[n++] = sTex[i];
            } else {
                sBackend->texDestroy(sTex[i].tex);
                sTexBytes -= sTex[i].bytes;
                if (sTex[i].remasterUp & 2u) {
                    sRemUpLiveBytes = (sRemUpLiveBytes > sTex[i].bytes) ? (sRemUpLiveBytes - sTex[i].bytes) : 0;
                }
            }
        }
        gsTexCount = n;
        if (gsTexCount >= TEX_CAP || sTexBytes > TEX_BYTES_CAP) {
            static uint8_t drop[MAX_TEX];
            tex_lru_pick(sTex, gsTexCount, gGsFrame, sTexBytes, TEX_BYTES_CAP, TEX_CAP, drop);
            for (n = 0, i = 0; i < (uint32_t)gsTexCount; i++) {
                if (!drop[i]) {
                    sTex[n++] = sTex[i];
                } else {
                    sBackend->texDestroy(sTex[i].tex);
                    sTexBytes -= sTex[i].bytes;
                    if (sTex[i].remasterUp & 2u) {
                        sRemUpLiveBytes = (sRemUpLiveBytes > sTex[i].bytes) ? (sRemUpLiveBytes - sTex[i].bytes) : 0;
                    }
                }
            }
            gsTexCount = n;
        }
        texture_cache_reindex();
        if (gsTexCount >= TEX_CAP) {
            return gsWhite; /* this one frame uses more textures than the cache holds */
        }
    }
    tex_t0 = gpu_now();
    selectedFont = MenuText_WantsTexture((int)tw, (int)th, bits <= 8, (int)tbp, (int)cbp);
    /* a texture pack's replacement for this texture, if there is one (gs_texpack.c) */
    TexPack_SetStatic(sTexPackOn);
    if ((sTexPackOn && TexPack_Count() != 0) || bits == 8) {
        int id = TexPack_Lookup(tbp, tbw, psm, tw, th, (uint32_t)((t0 >> 34) & 1), cbp, cpsm, &packMaxAlpha);
        int got = id >= 0 ? TexPack_Get(id, &pack) : -1;
        if (got > 0 && sBackend->texSlotsLeft() >= pack.levels && pack_budget_take(&pack)) {
            int level;
            replaced = 1;
            gGpuTexReplaced++;
            gDrRemasterStats.packPriorityCount++;
            rw = pack.w;
            rh = pack.h;
            for (level = 0; level < pack.levels; level++) {
                texBytes += pack.bytes[level];
            }
        } else if (got >= 0) {
            packWait = id; /* still being read, or this frame's share of the pack is taken: the original until it comes
                              in (pack_arrived) */
        }
    }
    /* A texture pack still uses the game's source pixels to identify Battle text for widescreen geometry. */
    px = !replaced || localizedMenu || selectedFont || originalBootText || MenuText_MayHaveBattleTexture((int)tw, (int)th, bits <= 8) ?
         malloc((size_t)tw * th * 4) : NULL;
    if (!replaced && px == NULL) { return gsWhite; }
    {   /* a palette's colours read and expanded once, by the index as stored (8-bit: the GS's order of the 256 entries
           undone), instead of again for every pixel: most of a fight's effects are 4- and 8-bit */
        uint32_t lut[256];
        if (px != NULL && bits <= 8) {
            for (i = 0; i < (bits == 8 ? 256u : 16u); i++) {
                if (bits == 8) {
                    uint32_t n = (i & 0xE7) | ((i & 8) << 1) | ((i & 0x10) >> 1);
                    lut[i] = Gs_Expand(Gs_VramRead(cbp, 1, cpsm, n & 15, n >> 4), cpsm);
                } else {
                    lut[i] = Gs_Expand(Gs_VramRead(cbp, 1, cpsm, i & 7, i >> 3), cpsm);
                }
            }
        }
        if (px != NULL) {
            TexDecode d = {tbp, tbw, psm, bits, tw, th, lut, px};
            tex_decode(&d);
            {   /* its alpha-weighted hue: at most 64 samples, only when this texture is decoded */
                double sr = 0.0, sg = 0.0, sb = 0.0, sa = 0.0;
                uint32_t n, step = (tw * th + 63) / 64;
                if (!step) step=1;
                for (n = 0; n < tw * th; n += step) {
                    uint32_t c = px[n];
                    double a = (double)(c >> 24);
                    sr += (c & 0xFF) * a; sg += ((c >> 8) & 0xFF) * a; sb += ((c >> 16) & 0xFF) * a; sa += a;
                }
                sTexAvg[0] = sa > 0.0 ? (float)(sr / sa / 255.0) : 1.0f;
                sTexAvg[1] = sa > 0.0 ? (float)(sg / sa / 255.0) : 1.0f;
                sTexAvg[2] = sa > 0.0 ? (float)(sb / sa / 255.0) : 1.0f;
            }
        }
    }
    if(px==NULL && replaced && !gPortMenuMode && (Mods_Look()->energy_light>0 || Remaster_EffectiveEnergyLight()>0))
        texture_light_average(tbp,tbw,psm,tw,th,cbp,cpsm,bits,sTexAvg);
    if (px != NULL && !replaced && bits <= 8) {
        MenuLabels_ArtSwap((unsigned char *)px, (int)tw, (int)th); /* the European picture, in the chosen language */
    }
    if (px != NULL) {
        MenuText_NewTexture(); /* (its label hash is worked out once, for this check and MenuText_Render below) */
        battleText = MenuText_IsBattleTexture((const uint8_t *)px, (int)tw, (int)th, bits <= 8);
    }
    if (replaced && !localizedMenu && !selectedFont && !originalBootText) {
        free(px);
        px = NULL;
    }
    /* The startup language dialog retains its native glyphs unless the user
       selected a font. Other pack images survive when no text replacement matches. */
    if (originalBootText && px != NULL) {
        replaced = 0; packWait = -1; rw = tw; rh = th;
    }
    if ((!replaced || localizedMenu || selectedFont) && px != NULL) {
        int mw, mh;
        uint64_t font_t0 = gpu_now();
        int textScale = MenuText_RasterScale(SCALE);
        uint8_t *text = MenuText_RenderGlyphs((uint8_t *)px, (int)tw, (int)th, (int)tbp, (int)cbp, textScale, &mw, &mh);
        sharedText = text != NULL;
        if (text == NULL) { text = MenuText_Render((uint8_t *)px, (int)tw, (int)th, bits <= 8, textScale, &mw, &mh); }
        if (text != NULL) {
            free(px);
            px = (uint32_t *)text;
            rw = (uint32_t)mw; rh = (uint32_t)mh;
            menuText = 1;replaced=0;packWait=-1;
        }
        if (getenv("BT3_FONT_LOG") != NULL) { /* what a font setting costs: every decoded texture, and the time the text took */
            fprintf(stderr, "font: frame %u: %ux%u %s %.3f ms\n", gGsFrame, (unsigned)tw, (unsigned)th, text != NULL ? "drawn" : "left",
                    (double)(gpu_now() - font_t0) / 1e6);
        }
    }
    if(replaced && px != NULL){free(px);px=NULL;}
    if (menuHd && !replaced && !menuText && px != NULL) {
        uint32_t n;
        hdKey = (14695981039346656037ull ^ tw ^ ((uint64_t)th << 16) ^ ((uint64_t)sMenuHD << 32));
        for (n = 0; n < tw * th; ++n) { hdKey = (hdKey ^ px[n]) * 1099511628211ull; }
        for (n = 0; n < (uint32_t)gsTexCount; ++n) {
            Tex *cached = &sTex[n];
            if (cached->replaced == 4 && cached->hdKey == hdKey && cached->ow == tw && cached->oh == th) {
                uint32_t h=tex_bucket(t0,texa,gen)&(HD_ALIAS_COUNT-1);
                free(px);
                cached->last = gGsFrame;
                sHdAlias[h].tex0=t0;sHdAlias[h].texa=texa;sHdAlias[h].gen=gen;
                sHdAlias[h].index=n;sHdAlias[h].handle=cached->tex;sHdAlias[h].hdKey=hdKey;
                sLast = cached;
                gGpuTexNs += gpu_now() - tex_t0;
                return cached->tex;
            }
        }
        if (Bt4MenuHD_Request(px, (int)tw, (int)th, sMenuHD, hdKey, NULL) >= 0) hdPending = sMenuHD;

    }
    if (toonSharp > 0 && !replaced && !menuText && px != NULL) {
        uint32_t sw = 0, sh = 0;
        uint32_t *sharp = toon_sharpen(px, tw, th, toonSharp, &sw, &sh);
        if (sharp != NULL) {
            free(px);
            px = sharp;
            rw = sw;
            rh = sh;
        }
    }
    if (!replaced && !menuText && px != NULL && gsChipUp && tw == 64 && th == 64 && rw == tw && rh == th) {
        uint32_t *four = malloc(256u * 256u * 4u);

        if (four != NULL) {
            chip_upscale4x(px, 64, 64, four);
            free(px);
            px = four;
            rw = rh = 256;
        }
    }
    /* Remaster Fase 1: Cached procedural Anime HD Upscaler (runs ONCE on decode, strictly when !replaced).
     * Rate-limited during live fights (<= 2/frame) & tightly capped by live sRemUpLiveBytes (zero 28 FPS stalls!). */
    int didRemUp = 0;
    if (!replaced && !menuText && !battleText && !gsChipUp && px != NULL && rw == tw && rh == th &&
        gDrRemaster.preset > DR_REMASTER_CLASSIC && gDrRemaster.tex_hd > 0 &&
        (gPortMenuMode || sRemUpThisFrame < 2)) {
        uint64_t effUsed = (sTexPackOn && TexPack_Count() != 0) ? (sRemUpLiveBytes + (64ull << 20)) : sRemUpLiveBytes;
        uint32_t uw = 0, uh = 0;
        uint32_t *up = Remaster_UpscaleTexture(px, tw, th, &uw, &uh, effUsed);
        if (up != NULL) {
            free(px);
            px = up;
            rw = uw;
            rh = uh;
            didRemUp = 1;
            sRemUpThisFrame++;
            sRemUpLiveBytes += (uint64_t)rw * rh * 4u;
        }
    }
    gGpuTexNs += gpu_now() - tex_t0;
    gDrawTexNs += gpu_now() - tex_t0;
    gDrawNewTex++;
    {
        int mipLevels = replaced ? 1 : Remaster_MipLevels(rw, rh, !menuText && !battleText && !gsChipUp && (rw != tw || rh != th || (tw >= 16 && th >= 16)));
        if (mipLevels > 1 && sBackend->texSlotsLeft() < mipLevels) {
            mipLevels = 1;
        }
        t = &sTex[gsTexCount];
        t->tex = replaced ? pack_texture(&pack) : sBackend->texCreate(rw, rh, GS_TEXFMT_RGBA8, mipLevels);
        if (t->tex == 0) {
            if (!replaced) { /* (RGBA8 is always supported: the driver is out of memory; a pack's format may just not be) */
                tex_cap_cut();
            }
            free(px);
            return gsWhite;
        }
        t->hasMips = (!replaced && mipLevels > 1) ? 1 : 0;
        t->remasterUp = (uint8_t)((t->hasMips ? 1u : 0u) | (didRemUp ? 2u : 0u));
        if (!replaced) {
            /* every texture as it is decoded, raw RGBA with a small header (looking at the game's art); BT3_TEX_DUMP_W=<n>: only those at least n wide */
            if (getenv("BT3_TEX_DUMP") != NULL && (getenv("BT3_TEX_DUMP_W") == NULL || rw >= (uint32_t)atoi(getenv("BT3_TEX_DUMP_W")))) {
                static unsigned n;
                char name[600];
                FILE *df;
                snprintf(name, sizeof(name), "%s/tex_%05u_f%06u_%ux%u.rgba", getenv("BT3_TEX_DUMP"), n++, gGsFrame, (unsigned)rw, (unsigned)rh);
                df = fopen(name, "wb");
                if (df != NULL) {
                    fwrite(px, 1, (size_t)rw * rh * 4, df);
                    fclose(df);
                }
            }
            if (mipLevels <= 1) {
                sBackend->texUpload(t->tex, 0, rw, rh, GS_TEXFMT_RGBA8, px, rw * rh * 4);
            } else {
                uint32_t *cur = px;
                uint32_t cw = rw, ch = rh;
                int lv;
                for (lv = 0; lv < mipLevels; lv++) {
                    uint32_t *next = NULL;
                    if (lv + 1 < mipLevels) {
                        uint32_t nw = cw > 1 ? (cw >> 1) : 1;
                        uint32_t nh = ch > 1 ? (ch >> 1) : 1;
                        next = (uint32_t *)malloc((size_t)nw * nh * 4u);
                        if (next != NULL) {
                            Remaster_Downsample2x(cur, cw, ch, next);
                        }
                    }
                    sBackend->texUpload(t->tex, lv, cw, ch, GS_TEXFMT_RGBA8, cur, cw * ch * 4u);
                    if (next == NULL) break;
                    cur = next;
                    cw = cw > 1 ? (cw >> 1) : 1;
                    ch = ch > 1 ? (ch >> 1) : 1;
                }
            }
        }
    }
    gsTexCount++;
    {
        uint32_t h = tex_bucket(t0, texa, gen);
        while (sTexBucket[h] != 0) {
            h = (h + 1) & (TEX_BUCKETS - 1);
        }
        sTexBucket[h] = (uint16_t)gsTexCount;
    }
    gGpuNewTex++;
    gGpuNewTexPixels += rw * rh;
    sLast = t;
    t->tex0 = t0;
    t->hdKey = hdPending ? hdKey : 0;
    t->hdPending = hdPending;
    t->texa = texa;
    t->gen = gen;
    t->last = gGsFrame;
    t->replaced = replaced ? 1 : sharedText ? 3 : menuText ? 2 : 0;
    t->battleText = battleText;
    t->ow = tw;
    t->oh = th;
    t->rw = rw;
    t->rh = rh;
    t->bytes=(uint64_t)rw*rh*4;
    if(replaced){t->bytes=0;for(int level=0;level<pack.levels;++level)t->bytes+=pack.bytes[level];}
    sTextureBytes+=t->bytes;
    t->amax = replaced ? packMaxAlpha : 255u;
    t->pack = packWait;
    t->packAlpha = packMaxAlpha;
    memcpy(t->avg, sTexAvg, sizeof(t->avg));
    sTexAvg[0] = sTexAvg[1] = sTexAvg[2] = 1.0f;
    return t->tex;
}

/* A 256-colour table at `cbp` (32-bit, the GS's index order undone) as a 256 x 1 texture; alpha as stored. */
static GsTex clut_texture(uint32_t cbp) {
    uint32_t px[256], hash = 2166136261u, i;
    GsTex tex;
    uint32_t *upload;
    int k, old = 0;

    for (i = 0; i < 256; i++) {
        uint32_t n = (i & 0xE7) | ((i & 8) << 1) | ((i & 0x10) >> 1);
        px[i] = Gs_VramRead(cbp, 1, 0, n & 15, n >> 4);
        hash = (hash ^ px[i] ^ (px[i] >> 16)) * 16777619u; /* (the top bits folded in: the alpha is there) */
    }
    for (k = 0; k < MAX_CLUTS; k++) {
        if (sCluts[k].tex != 0 && sCluts[k].hash == hash && memcmp(sClutPx[k], px, sizeof(px)) == 0) {
            sCluts[k].last = gGsFrame;
            return sCluts[k].tex;
        }
        if (sCluts[k].tex == 0 || sCluts[k].last < sCluts[old].last) {
            old = sCluts[k].tex == 0 && sCluts[old].tex == 0 ? old : k;
        }
    }
    if (sBackend->texSlotsLeft() <= 0 || (sCluts[old].tex != 0 && sCluts[old].last == gGsFrame)) {
        return 0;
    }
    if (sCluts[old].tex != 0) {
        sBackend->texDestroy(sCluts[old].tex);
        sCluts[old].tex = 0; /* (until the new one is made: when it is not, the slot must not hand out the old one) */
        sCluts[old].hash = 0;
    }
    upload = malloc(sizeof(px));
    if (upload == NULL) {
        return 0;
    }
    tex = upload != NULL ? sBackend->texCreate(256, 1, GS_TEXFMT_RGBA8, 1) : 0;
    if (tex == 0) {
        free(upload);
        return 0;
    }
    memcpy(upload, px, sizeof(px));
    sBackend->texUpload(tex, 0, 256, 1, GS_TEXFMT_RGBA8, upload, sizeof(px));
    sCluts[old].tex = tex;
    sCluts[old].hash = hash;
    memcpy(sClutPx[old], px, sizeof(px));
    sCluts[old].last = gGsFrame;
    return tex;
}

/* ((A - B) * C >> 7) + D as the pipeline key's blend bits: ks * Cs + kd * Cd with ks, kd from
   {0, 1, C, -C, 1 - C, 1 + C}. Each of A, B, D is source, destination or zero, so bit i of A/B decides
   which side is scaled. Returns the key of pure GS state (bits 0..8); the back end turns it back into
   blend factors. k[i]: 0 nothing, 1 one, 2 C, 3 -C, 4 1 - C, 5 1 + C; i = 0 source, 1 destination.
   Bit 9: the source is scaled by its own alpha in the shader and blended with factor one. The GS takes a source
   alpha above 0x80 as a factor above one (up to 255 / 128), but a blend factor is clamped at one by an 8-bit
   target: an additive layer at alpha 0xFF (the blinding of a Solar Flare: grey 0x80 times 0xFF, white on the PS2)
   was drawn at half. Done where only the source is scaled by As (the destination by nothing or one). */
static uint32_t blend_key(uint64_t alpha, int abe) {
    int A = alpha & 3, B = (alpha >> 2) & 3, C = (alpha >> 4) & 3, D = (alpha >> 6) & 3, k[2], i;

    if (!abe) {
        return 0;
    }
    for (i = 0; i < 2; i++) {
        int c = (A == i) - (B == i), one = D == i;
        k[i] = c == 0 ? one : c > 0 ? (one ? 5 : 2) : (one ? 4 : 3);
    }
    return 1u | (uint32_t)k[0] << 1 | (uint32_t)k[1] << 4 | (uint32_t)C << 7 |
           (uint32_t)(C == 0 && (k[0] == 2 || k[0] == 3) && k[1] <= 1) << 9;
}

/* The pipeline a draw uses: everything a pipeline depends on is in the key (the back end makes and caches
   one pipeline per key, so this is pure GS state -> an index):
   bits 0..9 blend, 10..11 depth test, 12 depth write, 13..14 topology, 16..19 colour write mask,
   20..21 vertices: 0 GS vertices, 1 program 0, 2 program 4, 3 program 6, 22 full-screen table pass,
   23 the fragment shader without its own depth output, 24 flat-shadow stencil mask, 25 that shader with the GS's
   1x sampling of a work buffer (gswb.frag), 27 the draw never discards a pixel (no alpha test, no destination alpha
   test): the fragment shader without `discard`, which lets tile-based GPUs (Mali, Adreno) drop hidden pixels before
   shading them. (26 and 28 are the back end's: gs_gpu.c.)
   flags: 1 the flat-shadow stencil mask, 2 never discards. */
#ifdef __ANDROID__
int gGsFragDepth = 0; /* 0: Early-Z / HSR enabled on Android mobile TBDR GPUs by default (setting "frag_depth") */
#else
int gGsFragDepth = 1; /* 0: no draw writes depth from the fragment shader (Android, weak GPUs: setting "frag_depth") */
#endif
int gGsFastPostFx = 0; /* Passada 2: 0.5x half-res glow/blur work buffers & fast bilinear (no 16-tap block filter) */
int gGsDrs = 0;        /* Passada 2: optional Dynamic Resolution Scaling (0.75x..1.0x) */
int gGsUiNativeRes = 1; /* Phase 1: render 2D HUD, menus & text at native swapchain resolution independent of 3D scale */
uint32_t gGsMergedDraws = 0;
static int sDrsBaseScale4 = 0;
static int sDrsLastSaved = 0;
static int sDrsWasInFight = 0;
static int sDrsResetPending = 0;

void GsGpu_DrsFlush(void) {
    extern void Port_SettingSave(const char *name, int value), Port_SettingsWrite(void);
    if (!gGsDrs || sDrsBaseScale4 < 4 || sScreenCap4 || sScreenFloor4 || gsScale4 < 3 || gsScale4 > sDrsBaseScale4) {
        return;
    }
    if (gsScale4 != sDrsLastSaved) {
        sDrsLastSaved = gsScale4;
        Port_SettingSave("dynamic_start", gsScale4);
        Port_SettingsWrite();
        fprintf(stderr, "bt3: drs: remembered dynamic_start=%d (base %d)\n", gsScale4, sDrsBaseScale4);
    }
}

void GsGpu_DrsSet(int on) {
    extern void Port_SettingSave(const char *name, int value), Port_SettingsWrite(void);
    int en = on != 0;
    gGsDrs = en;
    sDrsResetPending = 1;
    Port_SettingSave("drs", en);
    if (!en) {
        sDrsLastSaved = 0;
        Port_SettingSave("dynamic_start", 0);
        if (sDrsBaseScale4 >= 2 && !sScreenCap4 && !sScreenFloor4 && gsScale4 != sDrsBaseScale4) {
            gsPendingScale4 = sDrsBaseScale4;
        }
    } else if (sDrsBaseScale4 < 2) {
        sDrsBaseScale4 = sScreenCap4 || sScreenFloor4 ? sUserScale4 : (gsPendingScale4 ? gsPendingScale4 : gsScale4);
    }
    Port_SettingsWrite();
}

void GsGpu_DrsTick(double workMs) {
    extern int gPortInMenus;
    extern int gsInterp;
    extern int gsZeroFg;
    extern int Ui_Pauses(void);
    extern int Port_PaceBehindUs(void);
    static double avgWorkMs = 8.0;
    static int highCnt = 0, lowCnt = 0, cooldown = 0;
    if (sDrsResetPending) {
        avgWorkMs = 8.0;
        highCnt = lowCnt = cooldown = 0;
        sDrsResetPending = 0;
    }
    if (!gGsDrs || sDrsBaseScale4 < 4 || sScreenCap4 || sScreenFloor4) {
        highCnt = lowCnt = 0;
        return;
    }
    if (gPortInMenus || Ui_Pauses()) {
        if (sDrsWasInFight && gPortInMenus) {
            sDrsWasInFight = 0;
            GsGpu_DrsFlush();
        }
        highCnt = lowCnt = 0;
        return;
    }
    sDrsWasInFight = 1;
    if (workMs < 0.0 || workMs > 250.0) {
        highCnt = lowCnt = 0;
        return;
    }
    avgWorkMs = avgWorkMs * 0.90 + workMs * 0.10;
    if (cooldown > 0) { cooldown--; return; }
    {
        int thermal = GsAdpf_ThermalLevel();
        int behindUs = Port_PaceBehindUs();
        double workBudget = (gsInterp >= 1 || gsZeroFg >= 2) ? 13.0 : 24.0;
        double downThresh = thermal >= 2 ? workBudget * 0.85 : thermal == 1 ? workBudget * 0.95 : workBudget * 1.05;
        double upThresh = thermal >= 1 ? workBudget * 0.65 : workBudget * 0.72;
        int downFrames = thermal >= 2 ? 12 : 24;
        int minS4 = (sDrsBaseScale4 * 3 + 2) / 4;
        if (minS4 < 3) minS4 = 3;
        if ((avgWorkMs > downThresh || behindUs > 6000) && gsScale4 > minS4) {
            lowCnt = 0;
            if (++highCnt >= downFrames) {
                gsPendingScale4 = gsScale4 - 1;
                highCnt = 0;
                cooldown = 60;
            }
        } else if (thermal < 2 && avgWorkMs < upThresh && behindUs < 1500 && gsScale4 < sDrsBaseScale4) {
            highCnt = 0;
            if (++lowCnt >= 96) {
                gsPendingScale4 = gsScale4 + 1;
                lowCnt = 0;
                cooldown = 60;
            }
        } else {
            highCnt = 0;
            lowCnt = 0;
        }
    }
}

static int pipeline_get(int ctx, int topo, int vu, int flags) {
    uint64_t test = gGs.test[ctx], zb = gGs.zbuf[ctx];
    int zte = (test >> 16) & 1, ztst = (test >> 17) & 3, zwrite = !((zb >> 32) & 1);
    uint32_t bkey, key, wmask, m = (uint32_t)(gGs.frame[ctx] >> 32);

    bkey = blend_key(gGs.alpha[ctx], (int)((gGs.prim >> 6) & 1));
    if (!zte) {
        ztst = 1;
    }
    /* FRAME.FBMSK, in the whole-channel forms ordinary drawing uses (alpha only, everything but alpha, ...):
       a channel whose eight mask bits are all set is not written. Partial masks are not representable. */
    wmask = ((m & 0xFF) != 0xFF ? GS_CC_R : 0) | ((m & 0xFF00) != 0xFF00 ? GS_CC_G : 0) |
            ((m & 0xFF0000) != 0xFF0000 ? GS_CC_B : 0) | ((m & 0xFF000000u) != 0xFF000000u ? GS_CC_A : 0);
    key = bkey | (uint32_t)ztst << 10 | (uint32_t)zwrite << 12 | (uint32_t)topo << 13 | wmask << 16 | (uint32_t)vu << 20 |
          (uint32_t)(flags & 1) << 24 | (flags & 2 ? 1u << 27 : 0);
    {   /* Bit 23: the fragment shader without its own depth output (gsnz.frag; see the end of gs.frag for why
           writing depth in the shader costs). Taken where it changes nothing: a draw that does not write depth
           and tests with "greater or equal" (or not at all). What is in the depth buffer was written through
           the other shader, so it is whole numbers; and z >= N is the same as floor(z) >= N for a whole N.
           ("Greater" is not the same: N + 0.5 > N but floor(N + 0.5) > N is not. Those keep the full shader, and
           so does everything that writes depth.) Measured on an integrated chip at 2x in a fight: 112 pictures a
           second before the depth output existed (0.1.24), 82 with it on every draw (0.1.25 to 0.1.30), and
           with this rule see docs/port/README.md. BT3_NZ=0: every draw with the full shader again (to compare).
           Android: with "frag_depth" off every draw takes it (a tiled GPU loses its early depth test to a shader
           that writes depth; the rare blinking of two surfaces in one plane is the price). */
        static int nz = -1;
        if (nz < 0) { nz = getenv("BT3_NZ") != NULL ? atoi(getenv("BT3_NZ")) : 1; }
        if (nz && ((!zwrite && ztst != 3) || !gGsFragDepth) && vu != 4) {
            key |= 1u << 23;
            /* Bit 25: gswb.frag, which is gsnz.frag with the glow chain's sampling. Those draws (sprites between
               work buffers) write no depth and test "always", so they always qualify for 23. */
            if (sBlockSample && vu == 0) {
                key |= 1u << 25;
            } else if ((flags & 4) && !(bkey & (1u << 9))) {
                /* Bit 30: Passada 2 specialized FP16 fast-path shader (gsfast.frag). */
                key |= 1u << 30;
            }
        }
    }
    if (vu == 4) { /* asked for by depth_clut: the table pass, which only depends on blending and the write mask */
        key = bkey | wmask << 16 | 1u << 22;
    }
    {
        /* The back end finds a pipeline by going through all it has made (some hundreds) and is asked once for
           every primitive: 6% of a fight frame's processor time in a profile. The answer is remembered here by
           key. A pipeline keeps its number for the whole run (they are only ever added), so nothing goes stale. */
        static struct { uint32_t key; int idx; } cache[4096]; /* idx + 1; 0 = empty */
        uint32_t h = (key * 2654435761u) >> 20;
        int i;
        if (cache[h].idx != 0 && cache[h].key == key) {
            return cache[h].idx - 1;
        }
        i = sBackend->pipeGet(key);
        if (i >= 0) {
            cache[h].key = key;
            cache[h].idx = i + 1;
        }
        return i;
    }
}

/* The glow's work buffers at the PS2's own resolution (gfxm_a.c GfxPost_DrawGlow: the 256 x 256 page 0x150, 128 x 128
   0x170 and the two 64 x 64 pages 0x1F6 and 0x1F8, which the sky's glare, the object glow and the blur of distant
   things go through). The chain shrinks the picture into them, blurs it by sampling half a texel to the side and
   adds it back: at the internal resolution half a GS texel is several texels, the filter blended only the two
   nearest and each step just moved the picture (the glow as a sharp copy of the character beside it). Drawn one
   texel per GS pixel, in the top left corner of the target's texture (positions and scissor not scaled up,
   texture coordinates scaled down), the filter is the GS's own, and those passes have SCALE x SCALE fewer pixels
   than at the internal resolution. The picture they come from and go back to stays at it. BT3_GLOW_NATIVE=0: at
   the internal resolution, as before (the glow's sampling in gswb.frag then). */
static float lowres_scale(void) {
    /* Passada 2 Fast Post-FX: run glow/blur work buffers at 0.5x half PS2 resolution (4x-16x fewer pixels). */
    return (gGsFastPostFx && SCALE >= 1.0f) ? 0.5f : 1.0f;
}
static int target_lowres(uint32_t fbp) {
    static int on = -1;
    if (on < 0) { on = getenv("BT3_GLOW_NATIVE") != NULL ? atoi(getenv("BT3_GLOW_NATIVE")) : 1; }
    return on && (SCALE > 1.0f || (gGsFastPostFx && SCALE >= 1.0f)) && (fbp == 0x150 || fbp == 0x170 || fbp == 0x1F6 || fbp == 0x1F8);
}
/* Only while the glow chain runs: GfxPost_DrawGlow marks its start and end in the display list (markers 0x20 and
   0x21, GsGpu_Native). The same pages hold other things between two glows, at the internal resolution as ever:
   the fighters' shadow picture (0x150, drawn by vertex program 0 and laid on the stage), the screen as the lens
   flare, the heat haze and the water wobble take it, the stage's blur. (All four pages at 1x for the whole frame
   took those down to the PS2's resolution as well.) The blur of distant things (stg_b.c StgFog_Draw) has the same
   markers: it is the picture copied at half size into 0x150 and stretched back over it, and with the copy at the
   internal resolution nothing was blurred (at 6x a twelfth of the detail taken out of distant scenery, at 1x more
   than half; reported 2026-10-21). */
static int sInGlowChain;
static int lowres_now(int t) {
    return sInGlowChain && t >= 0 && target_lowres(gsTargets[t].fbp);
}

/* The shared target table's entry for a frame-buffer address. The attachments are the back end's: a new
   slot asks it to make them (GsBackend.targetEnsure), an evicted one to release them (targetDrop). */
int GsDraw_TargetGet(uint32_t fbp, int create) {
    int i, slot;

    for (i = 0; i < gsTargetCount; i++) {
        if (gsTargets[i].fbp == fbp) {
            gsTargets[i].last = gGsFrame;
            return i;
        }
    }
    if (!create) {
        return -1;
    }
    slot = -1;
    {
        /* Every buffer address the game has ever drawn to holds three large textures. The menus and each stage
           use their own set, so one that has not been touched for two seconds gives its slot to the new one. */
        for (i = 0; i < gsTargetCount; i++) {
            if (gsTargets[i].last + 120 < gGsFrame && (slot < 0 || gsTargets[i].last < gsTargets[slot].last)) {
                slot = i;
            }
        }
    }
    /* Reuse an expired attachment (and its already-allocated GPU textures) before allocating another
       full-resolution colour/alpha/depth set. Menu history must not grow the GPU working set. */
    if (slot < 0) {
        if (gsTargetCount >= MAX_TARGETS) {
            return -1;
        }
        slot = gsTargetCount;
        sBackend->targetEnsure(slot);
    }
    gsTargets[slot].fbp = fbp;
    gsTargets[slot].cleared = 0;
    gsTargets[slot].draws = 0;
    gsTargets[slot].stale = 0;
    gsTargets[slot].gen = 0;
    gsTargets[slot].last = gGsFrame;
    if (slot == gsTargetCount) {
        gsTargetCount++;
    }
    return slot;
}

static int pipeline_get(int ctx, int topo, int vu, int flags);

/* Opt-in capture of framebuffer ownership while reproducing screen effects.
   Read-only: it must not create targets or touch their lifetime/generation. */
/* GfxPost_DrawDepthClut as one full-screen pass (the game sends 16 strips; they become one draw). */
static void depth_clut(int ctx) {
    uint64_t sc = gGs.scissor[ctx];
    uint32_t wm = (uint32_t)(gGs.frame[ctx] >> 32);
    GsDraw d, *last = gsDrawCount ? &gsDraws[gsDrawCount - 1] : NULL;

    if (gsDrawCount == MAX_DRAWS) {
        return;
    }
    memset(&d, 0, sizeof(d));
    d.native = 3;
    d.src = gsDepthByteIsFog ? 0 : 1;
    d.target = GsDraw_TargetGet((uint32_t)(gGs.frame[ctx] & 0x1FF), 0);
    /* switched off by the user: the passes that colour the picture (the ones that only write alpha feed the glow) */
    if (d.target < 0 || ((FX_OFF() & 4) && d.src == 0 && wm != 0x00FFFFFFu)) {
        return;
    }
    {
        uint32_t cbp = (uint32_t)((gGs.tex0[ctx] >> 37) & 0x3FFF);
        if (cbp == 0x3E8C) {
            return; /* the outline's own passes: the outline is drawn natively at its marker (outline.frag) */
        }
        if (cbp == 0x3E94 && (FX_OFF() & 2)) {
            return; /* the see-through tint, switched off */
        }
    }
    d.tex = clut_texture((uint32_t)((gGs.tex0[ctx] >> 37) & 0x3FFF));
    if (d.tex == 0) {
        return;
    }
    d.pipeline = pipeline_get(ctx, 0, 4, 0);
    d.blendc = (float)((gGs.alpha[ctx] >> 32) & 0xFF) / 128.0f;
    d.misc[0] = ((gGs.zbuf[ctx] >> 24) & 15) == 0 ? 4294967295.0f : ((gGs.zbuf[ctx] >> 24) & 15) == 1 ? 16777215.0f : 65535.0f;
    d.scissor[0] = (int)(sc & 0x7FF) * SCALE;
    d.scissor[1] = (int)((sc >> 32) & 0x7FF) * SCALE;
    d.scissor[2] = ((int)((sc >> 16) & 0x7FF) + 1) * SCALE - d.scissor[0];
    d.scissor[3] = ((int)((sc >> 48) & 0x7FF) + 1) * SCALE - d.scissor[1];
    if (last != NULL && last->native == 3 && last->tex == d.tex && last->target == d.target && last->pipeline == d.pipeline && last->src == d.src) {
        return; /* the next strip of the same pass */
    }
    d.object=sPresentationObject;
    gsDraws[gsDrawCount++] = d;
}

/* Recorded writes own a work buffer before GPU submission. */
static int target_has_image(int src, int kept, uint64_t tex0) {
    return src >= 0 && (kept || ((tex0 & 0x1F) == 0 &&
           (gsTargets[src].cleared || gsTargets[src].draws) &&
           gsTargets[src].gen == gGsPageGen[gsTargets[src].fbp & 511]));
}

/* (Dragon Rage's recompiled BT4 set this to the buffer being drawn; this BT4 build's frame buffers are the game's own) */
int gGsOtherFbp = -1;
/* The picture itself, not a work buffer: a pass dropped on it does not make it stale. BT4's gGsMainFbp is the buffer
   on show, and the game draws in the other one (gGsOtherFbp): taken for a work buffer, it went stale at the first
   dropped pass, the copy of it for the blur of distant things was not drawn, and the blur read that buffer's address
   in GS memory, the stage's 4-bit textures (the far scenery in blocks of noise). */
static int is_picture(uint32_t fbp) {
    return fbp == (uint32_t)gGsMainFbp || fbp == (uint32_t)gGsOtherFbp;
}

static int draw_state(int ctx, int topo, int sprite, int vu, GsDraw *d, float *us, float *vs) {
    uint64_t prim = gGs.prim, t0 = gGs.tex0[ctx], test = gGs.test[ctx], cl = gGs.clamp[ctx], sc = gGs.scissor[ctx];
    int tme = (prim >> 4) & 1, src;
    float tw = (float)(1u << ((t0 >> 26) & 15)), th = (float)(1u << ((t0 >> 30) & 15));

    *us = *vs = 1.0f;
    /* Passes that only make sense on the PS2's memory layout are not drawn here: they belong to full-screen
       effects that get native versions (see docs/port/README.md). Dropped:
         - drawing through a 16-bit view of the frame buffer (the "channel shuffle" between halves of a pixel),
         - drawing INTO the depth buffer's memory as if it were a picture,
         - sampling the depth buffer's memory, or the top byte of a buffer as an 8-bit index (PSMT8H / T4HL / T4HH). */
    {
        uint32_t fpsm = (uint32_t)((gGs.frame[ctx] >> 24) & 0x3F), fbp = (uint32_t)(gGs.frame[ctx] & 0x1FF), zbp = (uint32_t)(gGs.zbuf[ctx] & 0x1FF);
        uint32_t tpsm = (uint32_t)((t0 >> 20) & 0x3F), tbp = (uint32_t)(t0 & 0x3FFF);
        sWholeFrame = tme && tpsm == 1 && sprite && tbp / 32 == zbp; /* the cross-fade's picture (below) */
        if (Gs_PsmBits(fpsm) != 16 && fbp == zbp && tme) {
            /* The two passes that fill the depth page's spare byte: from the frame's top byte through the fog
               ramp (GfxDepthFog_Draw), or a plain copy of the frame's alpha (GfxPost_CopyAlphaToDepth). */
            gsDepthByteIsFog = tpsm == 0x1B;
            if (tpsm != 0x1B) { /* the copy of the ids: taken now, read by the passes that follow */
                GsDraw c, *last = gsDrawCount ? &gsDraws[gsDrawCount - 1] : NULL;
                memset(&c, 0, sizeof(c));
                c.native = 4;
                c.target = GsDraw_TargetGet(tbp / 32, 0);
                if (c.target >= 0 && gsDrawCount < MAX_DRAWS && !(last != NULL && last->native == 4)) {
                    gsDraws[gsDrawCount++] = c;
                }
            }
        }
        if (Gs_PsmBits(fpsm) == 16 || fbp == zbp) {
            if (fbp != zbp && !is_picture(fbp)) {
                /* A work buffer drawn through a 16-bit view (the outline's edge image): not drawable here, but
                   the game has now written the buffer, so whatever samples it next means this buffer and not the
                   stage textures that share its address. Without this the outline's later passes read those
                   textures as its mask whenever nothing else had drawn into the buffer since the last upload
                   (split screen: blocks of noise over the picture). */
                int t = GsDraw_TargetGet(fbp, 1);
                if (t >= 0) {
                    gsTargets[t].stale = 1;
                    gsTargets[t].cleared = 1;
                    gsTargets[t].gen = gGsPageGen[fbp & 511];
                }
            }
            gsSkipped++;
            return 0;
        }
        if (tme && sprite && tpsm == 0x1B && tbp / 32 == zbp) {
            depth_clut(ctx); /* that byte through a table over the screen: a native pass */
            gsSkipped++;
            return 0;
        }
        /* (Not the cross-fade of a fight's scenes: the frame the game read back is uploaded over the depth page as a
           24-bit picture and drawn from there over the new shot, stg_b.c ScrXfade_Draw. That is a picture like any
           other, taken from GS memory; the passes dropped here read the page as depth or as one of its bytes.) */
        if (tme && tpsm != TBO_PSM && !(tpsm == 1 && sprite && tbp / 32 == zbp) &&
            ((tpsm & 0x30) == 0x30 || tbp / 32 == zbp || tpsm == 0x1B || tpsm == 0x24 || tpsm == 0x2C)) {
            int t = GsDraw_TargetGet(fbp, 0);
            if (t >= 0 && !is_picture(fbp)) {
                gsTargets[t].stale = 1; /* a work buffer missed a pass */
            }
            gsSkipped++;
            return 0;
        }
    }
    memset(d, 0, sizeof(*d));
    d->target = GsDraw_TargetGet((uint32_t)(gGs.frame[ctx] & 0x1FF), 1);
    if (d->target < 0) {
        return 0;
    }
    d->tex = gsWhite;
    if (!tme && sprite) {
        gsTargets[d->target].stale = 0; /* cleared by the game: what is drawn into it from here on is real */
    }
    if (tme && ((t0 >> 20) & 0x3F) == TBO_PSM) {
        d->tex = tbo_texture((uint32_t)((t0 >> 37) & 0x3FFF)); /* a Tenkaichi Budokai Online picture (above texture_get) */
    } else if (tme) {
        int kept = 0;
        src = GsDraw_TargetGet((uint32_t)((t0 & 0x3FFF) / 32), 0);
        if (sWholeFrame) { /* the cross-fade's picture: the frame kept on the card (GsGpu_Snapshot), if there is one */
            int sn = GsDraw_TargetGet(0x1FF, 0);
            if (sn >= 0 && gsTargets[sn].cleared && sn != d->target) {
                src = sn;
                kept = 1;
            }
        }
        /* a frame buffer used as a texture: only if nothing was uploaded over it since it was drawn */
        if (target_has_image(src, kept, t0)) {
            uint32_t tp = (uint32_t)((t0 >> 20) & 0x3F);
            if (gsTargets[src].stale) {
                /* The buffer was meant to hold a copy or a step of an effect that was dropped; what it holds now
                   is whatever was drawn there before (seen as blocks of noise over the picture). */
                /* This copy did not run either. Do not let a later effect read
                   its destination's previous contents as a valid new image. */
                if (gsTargets[d->target].fbp != (uint32_t)gGsMainFbp) {
                    gsTargets[d->target].stale = 1;
                    gsTargets[d->target].cleared = 1;
                    gsTargets[d->target].gen = gGsPageGen[gsTargets[d->target].fbp & 511];
                }
                gsSkipped++;
                return 0;
            }
            /* One buffer drawn into another is how the game builds its screen effects: the glare and the object
               glow (the picture shrunk by its alpha into the 256 x 256 work buffer, down to 64 x 64, blurred
               between two buffers, added back), the blur by depth, the pan blur, the haze. They are ordinary
               textured sprites and strips and are drawn as such. Not drawable: a buffer sampled while it is the
               target, and a buffer read in another pixel format than it was drawn in (the 16-bit views). */
            /* The user's switches act on the pass that puts a work buffer back over the picture: added (the
               glare and the object glow, blend "source + destination") or mixed in by the destination's alpha
               (the blur of distant things). */
            if (sprite && (uint32_t)(gGs.frame[ctx] & 0x1FF) == (uint32_t)gGsMainFbp && ((prim >> 6) & 1) &&
                ((((gGs.alpha[ctx] & 0xFF) == 0x68) && (FX_OFF() & 8)) || (((gGs.alpha[ctx] & 0xFF) == 0x54) && (FX_OFF() & 16)))) {
                gsSkipped++;
                return 0;
            }
            if (src == d->target || tp > 1) {
                if (d->target != src && !is_picture((uint32_t)(gGs.frame[ctx] & 0x1FF))) {
                    gsTargets[d->target].stale = 1; /* a work buffer missed a pass */
                }
                gsSkipped++;
                return 0;
            }
            d->tex = sBackend->targetColor(src);
            d->tex_is_target = 1;
            /* A work buffer (not the picture itself) read with the bilinear filter: the steps of the glow chain
               shrink, blur and add it back by sampling half a texel to the side, which averages two texels. At a
               higher internal resolution half a GS texel is several texels, the filter blends only the two nearest
               (nearly the same colour), and each step just moved the picture: the glow came out as a sharp copy of
               the character beside it (Super Saiyan hair, reported). orig.x = SCALE: gs.frag samples it as the GS
               would at 1x, each GS texel the average of its block. (The picture's own copies, the cross-fade, stay
               sharp: their source is the picture.) Only between work buffers: the passes that lay one over the whole
               picture (the glow added back, the distance blur) read a buffer that is already smooth, and sixteen
               reads for every pixel of the picture took a fight at 2x on an integrated chip from 124 pictures a
               second to 90. */
            static int block = -1; /* BT3_GLOW_BLOCK=0: read as any texture (to compare) */
            if (block < 0) { block = getenv("BT3_GLOW_BLOCK") != NULL ? atoi(getenv("BT3_GLOW_BLOCK")) : 1; }
            /* Outside the glow chain (whose pages are at 1x then: target_lowres) only with "Sharp stage blur" off:
               the stage's blur and the passes like it between work buffers, as the PS2 samples them. On (the
               default), they are sampled at the internal resolution as before 0.1.38: crisper than the console,
               the look of other emulators' upscaling, which players know and preferred (reported). */
            /* And the picture shrunk into such a page while it is at the PS2's resolution (the blur of distant
               things: stg_b.c StgFog_Draw): a filtered read between two of the picture's own texels took a sixth of a
               GS pixel's worth of it at 6x, the leaves' detail came through as hard dots and the copy stretched back
               showed them as squares. Read as the GS reads it at 1x, each GS texel the average of its block. */
            int shrink = lowres_now(d->target) && gsTargets[src].fbp == (uint32_t)gGsMainFbp;
            if (!gGsFastPostFx && block && SCALE > 1 && ((gGs.tex1[ctx] >> 5) & 1) &&
                (shrink || (!(gsSharpBlur && !sInGlowChain) && gsTargets[src].fbp != (uint32_t)gGsMainFbp &&
                            (uint32_t)(gGs.frame[ctx] & 0x1FF) != (uint32_t)gGsMainFbp))) {
                d->orig[0] = (float)SCALE;
                sBlockSample = 1;

            }
            {
                /* The buffer is a corner of a larger texture here, so the GS's own edge handling has to be done
                   by hand: CLAMP gives the texel range per axis (0 repeat and 1 clamp: the texture's size; 2 and
                   3: the region MINU..MAXU). Sampling is held inside it, or the blur steps pull in whatever lies
                   next to the buffer (seen as a box with an edge in the glare). */
                int wms = (int)(cl & 3), wmt = (int)((cl >> 2) & 3);
                float u0 = 0.0f, u1 = tw - 1.0f, v0 = 0.0f, v1 = th - 1.0f;
                if (wms >= 2) { u0 = (float)((cl >> 4) & 0x3FF); u1 = (float)((cl >> 14) & 0x3FF); }
                if (wmt >= 2) { v0 = (float)((cl >> 24) & 0x3FF); v1 = (float)((cl >> 34) & 0x3FF); }
                d->rect[0] = (u0 + 0.5f) / (float)gsTargetW;
                d->rect[1] = (v0 + 0.5f) / (float)gsTargetH;
                d->rect[2] = (u1 + 0.5f) / (float)gsTargetW;
                d->rect[3] = (v1 + 0.5f) / (float)gsTargetH;
            }
            *us = tw / (float)gsTargetW;
            *vs = th / (float)gsTargetH;
            if (lowres_now(src)) { /* (its picture is in the corner: lowres_scale() texels per GS pixel) */
                float lrs = lowres_scale() / (float)SCALE;
                int k;
                for (k = 0; k < 4; k++) {
                    d->rect[k] *= lrs;
                }
                *us *= lrs;
                *vs *= lrs;
                d->orig[0] = 0.0f;
                sBlockSample = 0;
            }
        } else {
            int timed = getenv("BT3_DRAW_LOG") != NULL; /* (two clock reads per draw: only when the log asks) */
            uint64_t tg0 = timed ? gpu_now() : 0;
            d->tex = texture_get(ctx, gPortMenuMode && !vu);
            if (timed) {
                gDrawLookNs += gpu_now() - tg0;
            } /* (BT3_DRAW_LOG: all of the texture lookups, the new ones' work in it) */
        }
    }
    d->sampler = (int)((gGs.tex1[ctx] >> 5) & 1) | ((cl & 3) ? 2 : 0) | (((cl >> 2) & 3) ? 4 : 0);
    /* A replacement is several times the original's size: with the nearest-texel sampling the game asks for on
       its text and 2D art (right for a texture drawn 1:1) it is shown smaller than it is, and its edges come out
       jagged. Replacements are always sampled with filtering. */
    if (d->tex != 0 && sLast != NULL && sLast->tex == d->tex) {
        if (sLast->replaced) {
            d->sampler |= 1 | 8; /* (GsGpu_Draw takes the 8 off again for 2D art) */
        } else if (sLast->hasMips && vu != 0) {
            /* Strictly apply mipmaps + anisotropy to 3D VU geometry (never pre-transformed 2D/VFX where projective q can hit 0 and hang Adreno 650 TP!) */
            d->sampler |= 1 | 8;
        }
    }
    if (gDrRemaster.preset > DR_REMASTER_CLASSIC) {
        int isAdd = ((prim >> 6) & 1) && (((gGs.alpha[ctx] >> 2) & 3) == 2) && (((gGs.alpha[ctx] >> 6) & 3) == 1);
        int zOff = (int)((gGs.zbuf[ctx] >> 32) & 1);
        float ar = (d->tex != 0 && sLast != NULL && sLast->tex == d->tex) ? sLast->avg[0] : 0.5f;
        float ag = (d->tex != 0 && sLast != NULL && sLast->tex == d->tex) ? sLast->avg[1] : 0.5f;
        float ab = (d->tex != 0 && sLast != NULL && sLast->tex == d->tex) ? sLast->avg[2] : 0.5f;
        d->scene_class = Remaster_ClassifyDraw(vu, 0, sprite || ((prim >> 8) & 1),
                                               sInBattleHud || gsAnchor != 0,
                                               isAdd, zOff, ar, ag, ab, 0.5f);
    } else {
        d->scene_class = DR_CLASS_NONE;
    }
    d->mode[0] = !tme ? 0 : d->tex_is_target ? 2 : 1; /* 2: a frame buffer as texture, its alpha is already rescaled */
    /* (BT3_TEX_ALPHA=0 switches the replacement's alpha treatment off, for telling which one a fault comes from) */
    if (d->mode[0] == 1 && sLast != NULL && sLast->tex == d->tex && sLast->replaced == 1 &&
        !(getenv("BT3_TEX_ALPHA") != NULL && atoi(getenv("BT3_TEX_ALPHA")) == 0)) {
        d->mode[0] = 3; /* a texture pack's replacement: the alpha test allows for its filtered, compressed alpha (gs.frag) */
        d->orig[2] = (float)sLast->amax / 128.0f; /* its alpha is kept at or below the original's largest (1.0 = 0x80) */
    }
    d->mode[1] = (int32_t)((t0 >> 35) & 3);
    d->mode[2] = (int32_t)((t0 >> 34) & 1);
    d->mode[3] = (test & 1) && ((test >> 12) & 3) == 0 ? (int32_t)((test >> 1) & 7) + 1 : 0;
    d->misc[0] = d->mode[3] != 0 ? (float)((test >> 4) & 0xFF) : 0.0f;
    d->misc[1] = ((test >> 14) & 1) ? (float)(1 + (int)((test >> 15) & 1)) : 0.0f; /* DATE, DATM */
    d->misc[2] = (float)(gGs.fba[ctx] & 1);
    {   /* alpha test off or "always", no destination alpha test: nothing this draw draws is ever discarded
            (BT3_GPU_DISCARD=1: the shader with discard for every draw, as before) */
        static int always = -1;
        int pflags;
        if (always < 0) {
            always = getenv("BT3_GPU_DISCARD") != NULL;
        }
        pflags = (!always && (d->mode[3] == 0 || d->mode[3] == 2) && d->misc[1] == 0.0f) ? 2 : 0;
        if ((pflags & 2) && d->mode[0] == 1 && d->mode[1] == 0 && d->misc[2] == 0.0f && !sprite && !sBlockSample) {
            pflags |= 4; /* Passada 2: qualifies for specialized FP16 fast-path shader (gsfast.frag) */
        }
        d->pipeline = pipeline_get(ctx, topo, vu, pflags);
        sBlockSample = 0;
    }
    d->blendc = ((prim >> 6) & 1) && (((gGs.alpha[ctx] >> 4) & 3) == 2) ? (float)((gGs.alpha[ctx] >> 32) & 0xFF) / 128.0f : 0.0f;
    {
        /* (a float: SCALE is 1.25, 1.5, 1.75 too, and as an int it was 1 there: every draw cut to the 1x corner of the
           picture, which then filled a part of the screen) */
        float ts = lowres_now(d->target) ? lowres_scale() : SCALE; /* (a work buffer at lowres_scale(): target_lowres) */
        d->scissor[0] = (int)floorf((float)(sc & 0x7FF) * ts);
        d->scissor[1] = (int)floorf((float)((sc >> 32) & 0x7FF) * ts);
        d->scissor[2] = (int)ceilf((float)(((sc >> 16) & 0x7FF) + 1) * ts) - d->scissor[0];
        d->scissor[3] = (int)ceilf((float)(((sc >> 48) & 0x7FF) + 1) * ts) - d->scissor[1];
    }
    return 1;
}

#define GS_Z_LEAD 2.0 /* depth steps: see put() */
/* BT3_DEPTH_FRAC=1: depth as before the whole-number rule (fractions kept, nothing rounded), to compare. */
static int depth_frac(void) {
    static int v = -1;
    if (v < 0) { v = getenv("BT3_DEPTH_FRAC") != NULL; }
    return v;
}

float gsZMax = 16777215.0f; /* the depth buffer's largest value, as the frame's draws had it (the fragment shader rounds with it) */

static void put(const GsVertex *v, float x, float y, float s, float t, float q, uint8_t r, uint8_t g, uint8_t b, uint8_t a, float zmax) {
    Vtx *o = &gsVerts[gsVertCount++];
    o->x = x;
    o->y = y;
    /* The whole number plus a half (see gs.frag; the vertex programs do the same), and GS_Z_LEAD steps towards the
       eye. What the game transforms itself and lays onto scenery of a vertex program (a waterfall on its rock) is
       in front of it by less than a step: on the console both come out as the same whole number, or the fall's
       one higher. Here the rock's number is computed by the GPU and can come out one higher than the console's,
       this pixel and not that one, differently every picture while the camera moves: found by the user as the
       fall blinking sideways in motion (the part it had been missing came and went). With the lead the fall
       wins wherever the two are within those steps. (Not past the nearest depth there is.) */
    o->z = (float)(((double)v->z + (depth_frac() ? 0.0 : 0.5 + ((double)v->z + GS_Z_LEAD < (double)zmax ? GS_Z_LEAD : 0.0))) / zmax);
    gsZMax = depth_frac() ? 0.0f : zmax;
    /* A Z above the depth format's largest value (text and menus are sent at 0xFFFFFFFF with a 24-bit buffer)
       lands past 1.0: a GPU with depth clamping clamps it, one without (Mali) clips the primitive away, and the
       post-fight menu and the memory card messages lost their letters. Clamped here for every GPU. */
    if (o->z > 1.0f) {
        o->z = 1.0f;
    }
    o->r = r; o->g = g; o->b = b; o->a = a;
    o->s = s; o->t = t; o->q = q;
}

/* ---- the wall at the edge of the map, as the game hands it over (see interp_wall) ---- */
typedef struct WallMesh {
    const void *key;      /* the game's mesh (one per fighter and kind) */
    int second, culled, nq;
    float S[16], cam[3];  /* the view's world-to-screen matrix and camera position of the tick */
    float v[24][16];      /* EftBoundVtx: position (4), -, s t (4), colour (4) */
    int idx[15][4];
} WallMesh;
#define WALL_MAX 8
/* The last patches handed over, oldest overwritten. Not "this tick's and the one before's": the game hands them
   over while it builds its list, a vertical blank before that list is shown, so a tick's patches come in before
   the previous tick's real picture is out. Which are a picture's is told by the view's matrix (interp_wall). */
#define WALL_RING 32
static WallMesh sWallRing[WALL_RING];
static uint32_t sWallSeq; /* patches handed over so far */
/* With the render thread (BT3_GS_THREAD) the game hands patches over while the thread may be reading them for the
   tick before's in-between pictures: one patch is written, and the ring read, under this lock. */
static pthread_mutex_t sWallLock = PTHREAD_MUTEX_INITIALIZER;
static uint64_t sWallTex0; /* telemetry only; texture addresses can be reused by attacks and other maps */
/* Packet-construction state belongs to the host, outside gameplay snapshots. */
static int sBoundaryBuildDepth;
void Port_BoundaryBegin(void){++sBoundaryBuildDepth;}
void Port_BoundaryEnd(void){if(sBoundaryBuildDepth>0)--sBoundaryBuildDepth;}
int Port_BoundaryDrawing(void){return sBoundaryBuildDepth>0;}
static float sWallUs = 1.0f, sWallVs = 1.0f;
extern int gsInterp;
extern int gsZeroFg;
extern int Port_NetActive(void);
extern int Port_TagBattleRenderActive(void);

static int interp_active(void) {
    /* Smooth Motion (3D geometry interpolation) is strictly decoupled from ZeroFG v1.3 GPU frame generation. */
    return gsInterp > 0;
}

/* From the game (src/battle/eft_g.c, EftBound_DrawMesh / EftBound_DrawMeshCulled), each time it draws a wall mesh:
   the 24 points before anything is cut off, the quads, the view's matrix. */
void Port_WallMesh(const void *key, int second, int culled, const float *screen, const float *cam, const float *vtx, int quadCount,
                   const void *quads, unsigned long long tex0) {
    WallMesh *m;
    int i;

    if (gPortResim || gsSkipFrame || !interp_active() || Port_TagBattleRenderActive() || quadCount <= 0 || quadCount > 15) {
        return;
    }
    if (getenv("BT3_INTERP_WALLLOG") != NULL && atoi(getenv("BT3_INTERP_WALLLOG")) > 2) {
        extern unsigned gPortVBlanks;
        fprintf(stderr, "wall: hook at frame %u blank %u: key %p second %d culled %d m0 %.4f (have %d)\n", gGsFrame, gPortVBlanks, key, second, culled, screen[0], (int)sWallSeq);
    }
    pthread_mutex_lock(&sWallLock);
    sWallTex0 = tex0;
    m = &sWallRing[sWallSeq++ % WALL_RING];
    m->key = key;
    m->second = second != 0;
    m->culled = culled;
    m->nq = quadCount;
    memcpy(m->S, screen, sizeof(m->S));
    memcpy(m->cam, cam, sizeof(m->cam));
    memcpy(m->v, vtx, sizeof(m->v));
    for (i = 0; i < quadCount; i++) {
        memcpy(m->idx[i], (const uint8_t *)quads + i * 0x20, sizeof(m->idx[i])); /* EftBoundQuad: four vertex numbers, a normal */
    }
    pthread_mutex_unlock(&sWallLock);
}

/* Two draws can be merged into one call when everything they need is the same. `scissor` is compared as
   four ints (the scissor a draw has recorded). */
uint32_t gsOverlayFrom[GS_OVERLAY_MAX], gsOverlayTo[GS_OVERLAY_MAX];
int gsOverlayCount, gsOverlayOn;
uint32_t gsMergeFloor;
int gsBattleHudStart = -1;
void GsDraw_OverlayReset(void) {
    gsOverlayCount = 0;
    gsMergeFloor = 0;
    gsBattleHudStart = -1;
    gsOverlayFrom[0] = 0; /* (still on across the frame's end: the next frame's range starts at its first draw) */
}
int GsDraw_InOverlay(uint32_t n) {
    int k;
    for (k = 0; k < gsOverlayCount; k++) {
        if (n >= gsOverlayFrom[k] && n < gsOverlayTo[k]) {
            return 1;
        }
    }
    return gsOverlayOn && gsOverlayCount < GS_OVERLAY_MAX && n >= gsOverlayFrom[gsOverlayCount];
}

void GsDraw_PrepareNativeUi(int ovlTarget, uint32_t (*pipeKeyFn)(int)) {
    extern int gPortInMenus;
    uint32_t i, floorIdx, tailStart;
    int hasVu = 0, hasNonNative = 0;

    if (!gGsUiNativeRes) {
        gsOverlayCount = 0;
        gsOverlayOn = 0;
        return;
    }
    if (ovlTarget < 0 || gsDrawCount == 0 || pipeKeyFn == NULL) {
        return;
    }
    if (gsOverlayOn && gsOverlayCount < GS_OVERLAY_MAX) {
        gsOverlayTo[gsOverlayCount++] = gsDrawCount;
        gsOverlayOn = 0;
    }
    for (i = 0; i < gsDrawCount; i++) {
        if (gsDraws[i].vu != 0) {
            hasVu = 1;
            break;
        }
    }
    if (!gPortInMenus) {
        if (gsBattleHudStart >= 0 && (uint32_t)gsBattleHudStart < gsDrawCount) {
            floorIdx = (uint32_t)gsBattleHudStart;
        } else if (!hasVu) {
            floorIdx = 1u;
        } else {
            return;
        }
    } else {
        floorIdx = 1u;
    }
    tailStart = gsDrawCount;
    for (i = gsDrawCount; i > floorIdx; i--) {
        const GsDraw *d = &gsDraws[i - 1];
        if (d->target != ovlTarget || d->vu != 0 || d->wall != 0 || d->tex_is_target != 0 ||
            (d->native != 0 && d->native != 5)) {
            break;
        }
        if (!d->native) {
            uint32_t k = pipeKeyFn(d->pipeline);
            if (((k >> 10) & 3) != 1 || (k & (1u << 24)) != 0) {
                break;
            }
            if (i - 1 == 0 && d->mode[0] == 0 && d->count == 6 && d->scissor[0] == 0 && d->scissor[1] == 0) {
                break;
            }
            hasNonNative = 1;
        }
        tailStart = i - 1;
    }
    if (hasNonNative && tailStart < gsDrawCount && gsOverlayCount < GS_OVERLAY_MAX) {
        while (tailStart < gsDrawCount && gsDraws[tailStart].native == 5) {
            tailStart++;
        }
        if (tailStart < gsDrawCount) {
            gsOverlayFrom[gsOverlayCount] = tailStart;
            gsOverlayTo[gsOverlayCount] = gsDrawCount;
            gsOverlayCount++;
        }
    }
}

static int same_state(const GsDraw *a, const GsDraw *b) {
    return !a->native && (uint32_t)(a - gsDraws) >= gsMergeFloor && a->portrait[0] == b->portrait[0] && a->portrait[1] == b->portrait[1] && a->hud == b->hud && a->vu == b->vu && a->wall == b->wall && a->target == b->target && a->tex == b->tex && a->sampler == b->sampler && a->pipeline == b->pipeline &&
           memcmp(a->mode, b->mode, sizeof(a->mode)) == 0 && a->misc[0] == b->misc[0] && a->misc[1] == b->misc[1] &&
           a->misc[2] == b->misc[2] && a->misc[3] == b->misc[3] && a->blendc == b->blendc &&
           memcmp(a->rect, b->rect, sizeof(a->rect)) == 0 && memcmp(a->orig, b->orig, sizeof(a->orig)) == 0 &&
           memcmp(a->scissor, b->scissor, sizeof(a->scissor)) == 0;
}

/* A draw that tests the alpha already in the frame buffer (TEST.DATE: the fill of a HUD bar cut to length by a
   mask, a word shown through a band, and also some of the stage's own layers): at the start of a run of such
   draws, a copy of the alpha bytes is taken for them to read. Called by every way a primitive can be recorded;
   left out of the vertex-program paths at first, the stage's layers tested against the copy the HUD had made the
   frame before, and showed a strip of different-looking scenery where an announcement's band had been. */
static void date_snapshot(const GsDraw *d) {
    GsDraw *prev = gsDrawCount ? &gsDraws[gsDrawCount - 1] : NULL;
    GsDraw c;

    if (d->misc[1] == 0.0f || (prev != NULL && !prev->native && prev->misc[1] != 0.0f && prev->target == d->target)) {
        return;
    }
    memset(&c, 0, sizeof(c));
    c.native = 5;
    c.target = d->target;
    if (gsDrawCount + 1 < MAX_DRAWS) {
        gsDraws[gsDrawCount++] = c;
    }
}

/* The part of the buffer the draws after snapshot `k` (a native 5) read the copied alpha in: the box around the run
   of alpha-testing draws that follows it, in the buffer's own pixels, a little wider. A back end copies only that.
   (The whole buffer was copied each time: nine times a frame for a fight's HUD, whose pieces are small. On an
   integrated graphics chip at 3x those copies were a quarter of the frame's time: 45 pictures a second with them,
   62 without. Measured 2026-10-12.) A draw whose place is worked out by a vertex program is not known here: it
   counts as its scissor. (Until 0.1.38 it meant the whole buffer, 2048 x 2048 at 2x, four times in a fight frame:
   on an integrated chip at 2x 128 pictures a second, 138 with the scissor.) Returns 0 when there is nothing to copy. */
int GsDraw_DateRegion(uint32_t k, int *rx, int *ry, int *rw, int *rh) {
    const GsDraw *c = &gsDraws[k];
    float x0 = 1e9f, y0 = 1e9f, x1 = -1e9f, y1 = -1e9f;
    int W = GS_W * SCALE, H = GS_H * SCALE, ix0, iy0, ix1, iy1, whole = 0, any = 0;
    uint32_t i, j;

    for (i = k + 1; i < gsDrawCount; i++) {
        const GsDraw *d = &gsDraws[i];
        if (d->native || d->misc[1] == 0.0f || d->target != c->target) {
            break;
        }
        any = 1;
        if (d->vu || d->wall) {
            /* placed by a vertex program (or drawn anew between pictures): where is not known here, but nothing of
               it lands outside its scissor, which is the screen's rectangle for a fight's layers */
            float s = (float)SCALE;
            if (d->scissor[2] <= 0 || d->scissor[3] <= 0) {
                continue; /* (draws nothing) */
            }
            if ((float)d->scissor[0] / s < x0) { x0 = (float)d->scissor[0] / s; }
            if ((float)d->scissor[1] / s < y0) { y0 = (float)d->scissor[1] / s; }
            if ((float)(d->scissor[0] + d->scissor[2]) / s > x1) { x1 = (float)(d->scissor[0] + d->scissor[2]) / s; }
            if ((float)(d->scissor[1] + d->scissor[3]) / s > y1) { y1 = (float)(d->scissor[1] + d->scissor[3]) / s; }
            continue;
        }
        for (j = 0; j < d->count; j++) {
            const Vtx *v = &gsVerts[d->first + j];
            if (!(v->x == v->x) || !(v->y == v->y)) { /* not a number: do not trust the box */
                whole = 1;
                break;
            }
            if (v->x < x0) { x0 = v->x; }
            if (v->x > x1) { x1 = v->x; }
            if (v->y < y0) { y0 = v->y; }
            if (v->y > y1) { y1 = v->y; }
        }
    }
    if (!any) {
        return 0;
    }
    {
        static int all = -1; /* BT3_DATE_WHOLE=1: the whole buffer every time, as it was (to compare pictures) */
        if (all < 0) {
            all = getenv("BT3_DATE_WHOLE") != NULL;
        }
        whole = whole || all;
    }
    if (whole || x1 < x0 || y1 < y0) {
        *rx = 0, *ry = 0, *rw = W, *rh = H;
        return 1;
    }
    x0 = (x0 - 2.0f) * (float)SCALE, y0 = (y0 - 2.0f) * (float)SCALE;
    x1 = (x1 + 2.0f) * (float)SCALE, y1 = (y1 + 2.0f) * (float)SCALE;
    ix0 = x0 < 0.0f ? 0 : x0 > (float)W ? W : (int)x0;
    iy0 = y0 < 0.0f ? 0 : y0 > (float)H ? H : (int)y0;
    ix1 = x1 < 0.0f ? 0 : x1 > (float)W ? W : (int)x1 + 1;
    iy1 = y1 < 0.0f ? 0 : y1 > (float)H ? H : (int)y1 + 1;
    if (ix1 > W) { ix1 = W; }
    if (iy1 > H) { iy1 = H; }
    if (ix1 <= ix0 || iy1 <= iy0) {
        return 0; /* the run is off the buffer: nothing reads the copy */
    }
    *rx = ix0, *ry = iy0, *rw = ix1 - ix0, *rh = iy1 - iy0;
    return 1;
}

static void interp_forget(void);
/* Restoring CPU-side GS memory does not restore GPU attachments. Invalidate
   their old contents, including the cinematic snapshot, before the next scene
   can sample them. Bumping their generations would incorrectly bless pictures
   left by the online match as belonging to the restored scene. */
void GsGpu_PagesMoved(uint32_t delta) {
    int i;
    (void)delta;
    for (i = 0; i < gsTargetCount; i++) {
        gsTargets[i].cleared = 0;
        gsTargets[i].stale = 1;
        gsTargets[i].draws = 0;
        gsTargets[i].gen = 0;
    }
    gsDrawCount = gsVertCount = gsVuVertCount = gsVuIdxCount = gsVuUniCount = 0;
    interp_forget();
}

static int sPresentationHudScope;
/* Some queued sprites reach the GS after the enclosing HUD scope has ended.
 * Their explicit 2D anchors still identify them as HUD, never world motion. */
static int presentation_hud(void) {
    return sPresentationHudScope || (!gPortMenuMode && ((gsAnchor>=1 && gsAnchor<=6) || gsAnchor==8));
}
extern int PortHud_Hidden(void);
static int sHudScope;
extern int Mods_HudHidden(void);
void GsGpu_Draw(int type, int ctx, const GsVertex *v) {
    if(presentation_hud() && PortHud_Hidden())return;
    if(sHudScope && (sHudScope & Mods_HudHidden()))return;
    if (GS_NO_PICTURE) { /* a frame that is only being re-run, or one that is skipped: nothing is drawn */
        return;
    }
    uint64_t prim = gGs.prim, t0 = gGs.tex0[ctx];
    int fst = (prim >> 8) & 1, gouraud = (prim >> 3) & 1, n = type == 6 ? 2 : type == 3 ? 3 : type == 1 ? 2 : 1;
    float tw = (float)(1u << ((t0 >> 26) & 15)), th = (float)(1u << ((t0 >> 30) & 15)), us, vs;
    float zmax = ((gGs.zbuf[ctx] >> 24) & 15) == 0 ? 4294967295.0f : ((gGs.zbuf[ctx] >> 24) & 15) == 1 ? 16777215.0f : 65535.0f;
    float s[3], t[3], q[3];
    const GsVertex *flat = &v[n - 1];
    GsDraw d, *last;
    int i, packed2d = 0;

    if (gsVertCount + 6 > MAX_VERTS || gsDrawCount == MAX_DRAWS) {
        return;
    }
    if (!draw_state(ctx, type == 1 ? 1 : type == 0 ? 2 : 0, type == 6, 0, &d, &us, &vs)) {
        return;
    }
    int battleText = !d.tex_is_target && sLast != NULL && sLast->tex == d.tex && sLast->battleText;
    int tbo = (prim >> 4) & 1 && ((t0 >> 20) & 0x3F) == TBO_PSM; /* a Tenkaichi Budokai Online picture */
    if (type == 6 || fst) {
        d.sampler &= 7; /* 2D art: never the smaller copies of a replacement */
    }
    if (tbo) {
        d.sampler |= 1 | 8; /* filtered, with its smaller copies, sampled per output pixel (not per GS pixel) */
        if((gGs.tex1[ctx]&1)&&((t0>>37)&0x3FFF)<TBO_TEXT_BASE)d.sampler&=~8;
        if (((t0 >> 37) & 0x3FFF) >= TBO_TEXT_BASE && getenv("BT4_TEXT_MIPS") != NULL && atoi(getenv("BT4_TEXT_MIPS"))==0) d.sampler &= ~8;
    }
    if ((type == 6 || fst) && !d.tex_is_target && !tbo) {
        /* 2D art: sprites, and triangles with whole-texel coordinates (the logo, HUD pieces drawn as quads):
           texture coordinates per GS pixel (gs.frag). Not for a texture pack's replacement: that has several
           texels per GS pixel, and sampling it once per GS pixel would show it at the original's resolution. */
        /* The setting "2D filtering" (sSmooth2d): the game's own 2D art is sampled at every output pixel too, inside
           the piece's rectangle of its sheet (gs.frag has the rule for it, another than the replacement's). Off,
           a GS pixel of 2D art is one block of output pixels, as on the console. */
        if (((sSmooth2d || gsChipUp) && d.tex != gsWhite) ||
            (sLast != NULL && sLast->tex == d.tex && sLast->replaced && !(getenv("BT3_TEX_2D") != NULL && atoi(getenv("BT3_TEX_2D")) == 0))) {
            packed2d = 1; /* its rectangle is worked out below, from the vertices */
        } else {
            d.misc[3] = (float)SCALE;
        }
    }
    date_snapshot(&d);
    for (i = 0; i < n; i++) {
        if (fst) {
            s[i] = (float)v[i].u / 16.0f / tw * us;
            t[i] = (float)v[i].v / 16.0f / th * vs;
            q[i] = 1.0f;
        } else {
            s[i] = v[i].s * us;
            t[i] = v[i].t * vs;
            q[i] = v[i].q != 0.0f ? v[i].q : 1.0f;
        }
    }
    if (packed2d) {
        /* A texture pack's replacement as 2D art: sampled per output pixel (it has several texels per original
           texel), but only inside the rectangle of the sheet this piece shows on the console: the original texels
           from the one its first GS pixel takes to the one its last GS pixel takes. Without the limit the
           filtering reaches the neighbouring picture of the sheet (lines along HUD panels). */
        int lo[2] = {0, 0}, hi[2] = {0, 0}, k, axis;
        for (axis = 0; axis < 2; axis++) {
            float size = axis ? th : tw, pmin = 0, pmax = 0, cmin = 0, cmax = 0, cAtMin = 0, cAtMax = 0, step, first, lastc;
            for (k = 0; k < n; k++) {
                /* (a sprite's coordinates are both divided by the SECOND vertex's Q, as below) */
                float pos = axis ? v[k].y : v[k].x, c = (axis ? t[k] : s[k]) / (type == 6 ? q[1] : q[k]) * size;
                if (k == 0 || pos < pmin) { pmin = pos; cAtMin = c; }
                if (k == 0 || pos > pmax) { pmax = pos; cAtMax = c; }
                if (k == 0 || c < cmin) { cmin = c; }
                if (k == 0 || c > cmax) { cmax = c; }
            }
            step = pmax > pmin ? (cmax - cmin) / (pmax - pmin) : 0.0f; /* texels per GS pixel */
            first = cAtMax >= cAtMin ? cmin : cmin + step;             /* lowest coordinate a GS pixel takes */
            lastc = cAtMax >= cAtMin ? cmax - step : cmax;             /* highest */
            lo[axis] = (int)floorf(first + 1.0f / 64.0f);
            /* A mirrored piece (coordinates falling along the screen) starts exactly ON the boundary to the next
               picture of the sheet (16.0 down to 8.0): one GS pixel's worth on the console, but the filtered
               replacement blends that neighbour in over a visible stretch when the piece is drawn enlarged
               (a strip of the yellow layer at the end of the second player's health bar). The boundary itself
               does not count as inside. */
            hi[axis] = (int)floorf(lastc + (cAtMax >= cAtMin ? 1.0f / 64.0f : -1.0f / 64.0f)) + 1;
            if (hi[axis] <= lo[axis]) {
                hi[axis] = lo[axis] + 1;
            }
        }
        d.misc[3] = -(float)SCALE;
        d.rect[0] = (float)lo[0] / tw;
        d.rect[1] = (float)lo[1] / th;
        d.rect[2] = (float)hi[0] / tw;
        d.rect[3] = (float)hi[1] / th;
        d.orig[0] = tw;
        d.orig[1] = th;
        /* A replacement follows its piece smoothly whatever "2D filtering" says: sharp means the game's own art as
           blocks of a GS pixel, which a replacement of several texels per GS pixel is not; held to the GS's grid
           its letters stepped one after the other while a piece glided (BT3_TEX_GRID=1: the grid rule, to compare). */
        d.orig[3] = getenv("BT3_TEX_GRID") != NULL && atoi(getenv("BT3_TEX_GRID")) != 0 ? 0.0f : 1.0f;
    }
    if (fst && !d.tex_is_target && (prim & (PORT_PRIM_PORTRAIT_LEFT | PORT_PRIM_PORTRAIT_RIGHT))) {
        /* Resolve one mask across every piece at frame end, after layout. */
        d.portrait[0]=(prim & PORT_PRIM_PORTRAIT_RIGHT)?1.0f:-1.0f;
        sPortraitFrame=gGsFrame;
    }
    if (type == 3 && (prim & PORT_PRIM_BOUNDARY) && !Port_TagBattleRenderActive()) {
        /* Boundary geometry is marked in its sorted packet. A reused TEX0 is
           insufficient: unrelated attack quads could inherit the old mesh. */
        d.wall = 1;
        sWallUs = us;
        sWallVs = vs;
    }
    d.first = gsVertCount;
    if (type == 6) { /* sprite: two corners, flat colour and depth of the second vertex */
        const GsVertex *a = &v[0], *b = &v[1];
        put(b, a->x, a->y, s[0], t[0], 1.0f, b->r, b->g, b->b, b->a, zmax);
        put(b, b->x, a->y, s[1], t[0], 1.0f, b->r, b->g, b->b, b->a, zmax);
        put(b, a->x, b->y, s[0], t[1], 1.0f, b->r, b->g, b->b, b->a, zmax);
        put(b, b->x, a->y, s[1], t[0], 1.0f, b->r, b->g, b->b, b->a, zmax);
        put(b, b->x, b->y, s[1], t[1], 1.0f, b->r, b->g, b->b, b->a, zmax);
        put(b, a->x, b->y, s[0], t[1], 1.0f, b->r, b->g, b->b, b->a, zmax);
        if (!fst) { /* a sprite's texture coordinates are not divided by Q per pixel: do it here */
            for (i = 0; i < 6; i++) {
                gsVerts[d.first + i].s /= q[1];
                gsVerts[d.first + i].t /= q[1];
            }
        }
        if (fst && !d.tex_is_target && sLast != NULL && sLast->tex == d.tex && sLast->replaced == 3) {
            float rect[8];
            int tbp = (int)(t0 & 0x3FFF), cbp = (int)((t0 >> 37) & 0x3FFF);
            if (MenuText_MapGlyph(tbp, cbp, (int)tw, (int)th,
                                  v[0].u/16.0f, v[0].v/16.0f, v[1].u/16.0f, v[1].v/16.0f, rect)) {
                float originalHeight = (v[1].v-v[0].v)/16.0f;
                float yScale = (v[1].y-v[0].y)/originalHeight;
                float y0 = v[0].y - rect[4]*yScale, y1 = v[1].y + rect[5]*yScale;
                int k;
                /* The extra space changes only the drawn quad. Font_DrawGlyph still returns the original
                   advance, so wrapping, alignment and the following character's position are unchanged. */
                for (k = 0; k < 6; k++) {
                    Vtx *o = &gsVerts[d.first+k];
                    int right = k == 1 || k == 3 || k == 4, bottom = k == 2 || k == 4 || k == 5;
                    o->y = bottom ? y1 : y0;
                    o->s = (rect[0]+0.5f+(right ? rect[2] : 0))/rect[6];
                    o->t = (rect[1]+0.5f+(bottom ? rect[3] : 0))/rect[7];
                }
                d.rect[0]=rect[0]/rect[6]; d.rect[1]=rect[1]/rect[7];
                d.rect[2]=(rect[0]+rect[2])/rect[6]; d.rect[3]=(rect[1]+rect[3])/rect[7];
                d.orig[0]=rect[6]; d.orig[1]=rect[7]; d.orig[3]=1.0f; d.misc[3]=-(float)SCALE;
            }
        }
    } else {
        for (i = 0; i < n; i++) {
            const GsVertex *c = gouraud ? &v[i] : flat;
            put(&v[i], v[i].x, v[i].y, s[i], t[i], q[i], c->r, c->g, c->b, c->a, zmax);
        }
    }
    if (d.tex_is_target && type == 6 && v[1].x != v[0].x && v[1].y != v[0].y) {
        /* The GS evaluates texture coordinates at whole pixel positions, a GPU at pixel centres, half a pixel
           later. For one buffer drawn into another that half pixel is not cosmetic: the blur steps of the glow
           chain sample one texel apart on purpose (each step should average two texels and move the picture
           back and forth by half a texel); evaluated at pixel centres they do not blur and move it a whole texel
           every round, which showed as a displaced copy of the scenery in the sky. The coordinates are taken
           half a pixel back instead. (Moving the sprite itself left its first row and column undrawn: a line
           of the wrong brightness along the top of the picture.) */
        float ds = 0.5f * (gsVerts[d.first + 1].s - gsVerts[d.first].s) / (v[1].x - v[0].x);
        float dt = 0.5f * (gsVerts[d.first + 2].t - gsVerts[d.first].t) / (v[1].y - v[0].y);
        uint32_t k;
        for (k = d.first; k < gsVertCount; k++) {
            gsVerts[k].s -= ds;
            gsVerts[k].t -= dt;
        }
        /* Which of the two the chain is. The sky's glare and the glow of characters and objects are the same chain
           (GfxPost_DrawGlow), run once each; it tints its way back up from 64 x 64 into the 128 x 128 page (0x170)
           with its last argument: the glare's level as a grey with alpha 0, the object glow 0x80808080. The page's
           last sprite before the pass that adds the chain to the picture is that one. */
        if ((uint32_t)(gGs.frame[ctx] & 0x1FF) == 0x170) {
            sGlowIsGlare = v[1].a == 0;
        }
        /* the user's strength for the glare and the glow: the pass that adds the blurred buffer to the picture */
        if ((uint32_t)(gGs.frame[ctx] & 0x1FF) == (uint32_t)gGsMainFbp && ((gGs.prim >> 6) & 1) && (gGs.alpha[ctx] & 0xFF) == 0x68) {
            int pc = sGlowIsGlare ? gsGlarePercent : gsGlowPercent;
            for (k = d.first; pc != 100 && k < gsVertCount; k++) {
                gsVerts[k].r = (uint8_t)(gsVerts[k].r * pc / 100 > 255 ? 255 : gsVerts[k].r * pc / 100);
                gsVerts[k].g = (uint8_t)(gsVerts[k].g * pc / 100 > 255 ? 255 : gsVerts[k].g * pc / 100);
                gsVerts[k].b = (uint8_t)(gsVerts[k].b * pc / 100 > 255 ? 255 : gsVerts[k].b * pc / 100);
            }
        }
    }
    {   /* the look a script mod or Remaster asked for: a fight's draws that add light (Cs * (As, Ad or FIX) + Cd: ki
           blasts, beams, sparks, flashes), not the HUD's and not the menus' */
        const ModsLook *lk = Mods_Look();
        int effEnergy = lk->energy > Remaster_EffectiveEnergy() ? lk->energy : Remaster_EffectiveEnergy();
        int effEnergyLight = lk->energy_light > Remaster_EffectiveEnergyLight() ? lk->energy_light : Remaster_EffectiveEnergyLight();
        uint64_t a = gGs.alpha[ctx];
        if ((effEnergy > 0 || effEnergyLight > 0) && !gPortMenuMode && gsAnchor == 0 && ((gGs.prim >> 6) & 1) &&
            d.tex != gsWhite && (a & 3) == 0 && ((a >> 2) & 3) == 2 && ((a >> 6) & 3) == 1) {
            uint32_t k;
            if (effEnergyLight > 0 && !d.tex_is_target && gsTargets[d.target].fbp == (uint32_t)gGsMainFbp) {
                /* a light of the frame, for the grade pass */
                float x0 = 1e9f, y0 = 1e9f, x1 = -1e9f, y1 = -1e9f, z = 0.0f, r = 0.0f, g = 0.0f, b = 0.0f, nv = 0.0f;
                const float *ta = sLast != NULL && sLast->tex == d.tex ? sLast->avg : NULL;
                for (k = d.first; k < gsVertCount; k++) {
                    const Vtx *w = &gsVerts[k];
                    float al = fminf(2.0f, w->a / 128.0f);
                    x0 = fminf(x0, w->x); x1 = fmaxf(x1, w->x); y0 = fminf(y0, w->y); y1 = fmaxf(y1, w->y);
                    z += w->z;
                    r += w->r / 255.0f * al; g += w->g / 255.0f * al; b += w->b / 255.0f * al;
                    nv += 1.0f;
                }
                if (nv > 0.0f && x1 - x0 < 900.0f) { /* (not a full-screen flash: that is no light in a place) */
                    r /= nv; g /= nv; b /= nv;
                    if (ta != NULL) { r *= ta[0]; g *= ta[1]; b *= ta[2]; }
                    light_add(x0, y0, x1, y1, z / nv * gsZMax / 65536.0f, r * 2.0f, g * 2.0f, b * 2.0f);
                }
            }
            if (effEnergy > 0 && !d.tex_is_target) { /* Etapa 1: pure native VFX enhancement (never over-boost PS2 framebuffer post-FX!) */
                float m = 1.0f + 0.42f * effEnergy / 100.0f, sat = 1.0f + 0.32f * effEnergy / 100.0f;
                for (k = d.first; k < gsVertCount; k++) {
                    float r = gsVerts[k].r, g = gsVerts[k].g, b = gsVerts[k].b, l = (r + g + b) / 3.0f;
                    r = (l + (r - l) * sat) * m; g = (l + (g - l) * sat) * m; b = (l + (b - l) * sat) * m;
                    if (r > 215.0f) r = 215.0f + (r - 215.0f) * 40.0f / (40.0f + (r - 215.0f));
                    if (g > 215.0f) g = 215.0f + (g - 215.0f) * 40.0f / (40.0f + (g - 215.0f));
                    if (b > 215.0f) b = 215.0f + (b - 215.0f) * 40.0f / (40.0f + (b - 215.0f));
                    gsVerts[k].r = (uint8_t)fminf(255.0f, fmaxf(0.0f, r));
                    gsVerts[k].g = (uint8_t)fminf(255.0f, fmaxf(0.0f, g));
                    gsVerts[k].b = (uint8_t)fminf(255.0f, fmaxf(0.0f, b));
                }
            }
        }
    }
    /* A piece of a side panel of the HUD (a health bar, a portrait) that can be seen was drawn: the frame it was
       in. What the overlay shows with the HUD (the players' names of an online fight, ui.cpp) asks through
       GsDraw_HudShown, and is not there in an intro or wherever else the game leaves the HUD out. */
    if ((gsAnchor == 1 || gsAnchor == 2 || gsAnchor == 5 || gsAnchor == 6) && (type == 6 || fst) && v[type == 6 ? 1 : 0].a != 0) {
        if (gGsFrame - sHudFrame > 6 || !sHudSeen) { /* BT3_HUD_LOG (testing): when the HUD comes back */
            static int log = -1;
            if (log < 0) { log = getenv("BT3_HUD_LOG") != NULL; }
            if (log) { fprintf(stderr, "hud: drawn from frame %u (last at %u)\n", gGsFrame, sHudSeen ? sHudFrame : 0); }
        }
        sHudFrame = gGsFrame;
        sHudSeen = 1;
    }
    /* (Not the cross-fade's picture: it is the whole frame as it was shown, wide view and all, drawn back over the
       whole frame in strips. Each strip is narrower than the screen, so the rule below took it for a piece of 2D
       art and the old shot was drawn at three quarters of the width over the new one: seen by the user.) */
    if (gPortMenuMode && Port_MenusWide() && Port_IsWide() && (gsAnchor == 21 || gsAnchor == 22) &&
        !sWholeFrame && !d.tex_is_target && !tbo && gsTargets[d.target].fbp == (uint32_t)gGsMainFbp &&
        gsVertCount - d.first <= 6 && gsVertCount + 768 < MAX_VERTS) {
        Vtx source[6];
        unsigned count = gsVertCount - d.first;
        memcpy(source, gsVerts + d.first, count * sizeof(Vtx));
        gsVertCount = d.first + menu_panel_expand(gsVerts + d.first, source, count,
                                                Port_MenuWideScaleX(Port_AspectMilli()));
    }
    /* Scenery uses uniform cover, while menu artwork and HUD pieces keep
       their proportions and the parent clip's left/right/centre anchor. */
    if (gPortMenuMode && Port_MenusWide() && Port_IsWide() && gsAnchor == 10 &&
        !sWholeFrame && !d.tex_is_target && d.mode[0] && !tbo &&
        gsTargets[d.target].fbp == (uint32_t)gGsMainFbp) {
        uint32_t k;
        for (k = d.first; k < gsVertCount; k++) {
            gsVerts[k].y = Port_MenuWideCoverY(gsVerts[k].y, Port_AspectMilli());
        }
    }
    int hudPanel = presentation_hud() && gsAnchor >= 1 && gsAnchor <= 6;
    if (!gsWhole2D && gsAnchor != 20 && Port_IsWide() && (!gPortMenuMode || ((gsAnchor == 9 || (gsAnchor >= 11 && gsAnchor <= 19) || gsAnchor == 23) && Port_MenusWide()) || (gsAnchor == 7 && Port_PageAspectMilli() > 1340) ||
                          (battleText && Port_PageAspectMilli() > 1340)) &&
        !sWholeFrame && (!d.tex_is_target || hudPanel) && !tbo && (hudPanel || type == 6 || fst || battleText || gsAnchor == 8 || (gPortMenuMode && gsAnchor >= 9)) &&
        gsTargets[d.target].fbp == (uint32_t)gGsMainFbp) {
        /* HUD quads keep their layout even when their sheet comes from a render target
           or an animated mask spans most of the page. World effects keep their own rules. */
        /* Widescreen. The 3D scene is projected for a 16:9 picture by the game itself; 2D art is laid out for
           4:3 and would come out a third too wide. Each 2D piece is narrowed to fit the 4:3 composition:
             - panoramic menus retain each parent clip's left/right/centre anchor;
             - in a fight, the left edge, the right edge or the middle for the HUD's left panel, right panel and
               centre parts (markers from the HUD code), so the panels sit at the screen's edges;
             - other 2D pieces, the middle of the screen (see below).
           Only what is drawn into the picture itself: the work buffers of the effects and of the shadow are
           filled with 2D rectangles too, and narrowing those left unfilled bands and stripes in them.
           Left alone: full-screen fills and fades (untextured, full height), and in a fight sprites as wide as
           the screen (flashes, speed lines) and 2D triangles outside the HUD. Battle text is kept in proportion
           even when its atlas piece is almost as wide as the screen. The announcement's mask, streak and rotated
           pieces use the same scale as its word, so their alpha and additive passes remain aligned. */
        float x0 = gsVerts[d.first].x, x1 = x0, y0 = gsVerts[d.first].y, y1 = y0, pivot = -1.0f;
        uint32_t k;
        for (k = d.first; k < gsVertCount; k++) {
            if (gsVerts[k].x < x0) { x0 = gsVerts[k].x; }
            if (gsVerts[k].x > x1) { x1 = gsVerts[k].x; }
            if (gsVerts[k].y < y0) { y0 = gsVerts[k].y; }
            if (gsVerts[k].y > y1) { y1 = gsVerts[k].y; }
        }
        if (type == 6 && !d.mode[0] && y1 - y0 >= 400.0f && !battleText) {
            pivot = -1.0f;
        } else if ((gsAnchor == 9 || gsAnchor == 11 || gsAnchor == 12 || gsAnchor == 16 || gsAnchor == 17 || gsAnchor == 18 ||
                    (gsAnchor >= 13 && gsAnchor <= 15 && (!d.mode[0] || (sFillWide && y1 >= 447.5f) || (y0 <= 0.5f && y1 >= 447.5f)))) && x0 <= 0.5f && x1 >= 511.5f) {
            /* (in the parts that keep the 4:3 screen's full-width pieces at their true shape, 13..15, one covering the
               whole screen, all its height too, still fills: a popup's dimming of what is behind it) */
            /* (in a widescreen menu page, a piece as wide as the whole 4:3 screen is scenery or a tint over all of
               it: it fills the width; untextured (a fade, a tint), in a part that keeps such pieces too as well.
               A menu's untextured pieces narrower than that, a plate's plain body, keep their shape as its art does) */
            pivot = -1.0f;
        } else if (gsAnchor == 9 || (gsAnchor >= 11 && gsAnchor <= 19) || gsAnchor == 23) {
            /* Every piece of the same clip uses the same pivot, including
               masks, glyphs, shadows and the scrolling scissor. */
            pivot = gsAnchor == 11 || gsAnchor == 14 ? 0.0f : gsAnchor == 12 || gsAnchor == 15 ? 512.0f : 256.0f;
            if (gsAnchor == 23) pivot = x0 < 250.0f ? 0.0f : 512.0f;
            int corner = gsAnchor == 16 || gsAnchor == 17 || gsAnchor == 18 ||
                         ((gsAnchor >= 11 && gsAnchor <= 15) && x1 - x0 <= 260.0f && y1 - y0 <= 96.0f && y0 <= 8.0f);
            /* (13, character select: only a sprite the size of a corner's cloud, not the big pictures from the top) */
            if (gsAnchor == 18 && sEdgeTop == 1 && x0 >= 200.0f && x1 >= 511.5f && y1 - y0 >= 440.0f) {
                /* (a character's page: the dark veil over the right of the 4:3 screen, the whole height, behind the introduction and the commentary: from the picture's right edge, against the left
                   edge at its true shape, to the right edge, the picture left bright as on the 4:3 screen. Before the corner clouds' rule below,
                   which took it while it fades in) */
                float from = 256.0f * 1333.333f / (float)Port_AspectMilli();
                for (k = d.first; k < gsVertCount; k++) {
                    gsVerts[k].x = from + (gsVerts[k].x - x0) * (512.0f - from) / (x1 - x0);
                }
                pivot = -1.0f;
            } else if ((corner && y0 <= 8.0f && x0 >= 256.0f && x1 >= 511.5f) ||
                (gsAnchor == 17 && y1 <= 114.0f && x0 >= 256.0f)) {
                /* (17: the counters' frames and icons end by line 113; an item explanation's count badge, a page piece
                   just below them at 117, stays with its window) */
                pivot = 512.0f; /* (a page's piece from the top edge, in the right half against the edge: the corner's clouds;
                                   17: any in the top 120 lines starting in the right half, the shop's counters with their
                                   icons and frames) */
            } else if (gsAnchor == 17 && y1 - y0 > 100.0f && x1 - x0 > 260.0f) {
                pivot = -1.0f; /* (17, the item shop: its room, scenery in big pieces, fills the width; its list's rows,
                                  tabs and price bar, short pieces, keep their true shape in the middle with their text) */
            } else if (gsAnchor == 18 && sEdgeTop == 1 && y1 <= 70.0f && (x0 <= 0.5f || x1 >= 511.5f)) {
                pivot = -1.0f; /* (a character's page: the two halves of the band behind its title, across the width; they
                                  parted at its middle, the more the wider the picture) */
            } else if (gsAnchor == 18 && sEdgeTop == 1 && y0 >= 200.0f) {
                pivot = 256.0f;
            } else if (gsAnchor == 18 && sEdgeTop == 2 && x0 >= 100.0f && y1 <= 400.0f) {
                pivot = 512.0f; /* (Character Reference's list: its window, body, scroll bar and frame, together) */
            } else if (gsAnchor == 18 && x1 >= 511.5f && x0 >= 200.0f) {
                pivot = 512.0f; /* (18: a page's piece cut off at the right edge: a frame whose art is cut there) */
            } else if (gsAnchor == 18 && x0 <= 0.5f && x1 <= 312.0f) {
                pivot = 0.0f;
            } else if (corner && y0 <= 8.0f && x1 <= 256.0f && x0 <= 0.5f) {
                pivot = 0.0f;
            }
        } else if (x1 - x0 >= 480.0f && !hudPanel && gsAnchor != 5 && gsAnchor != 6 && gsAnchor != 8 && !battleText) {
            /* Other screen-wide flashes and speed lines still reach the edges. Announcement bands and streaks
               follow their word's width so the mask and additive layers stay together. */
            pivot = -1.0f;
        } else if (gsAnchor == 7) {
            /* Loading animations keep their left margin and sprite proportions, even in menu mode.
               Scattered items already have their positions spread over the wider page by loading.c. */
            pivot = 0.0f;
        } else if (gsAnchor != 0) {
            pivot = (gsAnchor == 1 || gsAnchor == 5) ? 0.0f : (gsAnchor == 2 || gsAnchor == 6) ? 512.0f : 256.0f;
            if (sHudLayout == 2) {
                pivot = 256.0f;
            } else
            if (gsAnchor == 4) { /* a part without a fixed side (captions: technique names): the side it is on */
                float cx = (x0 + x1) * 0.5f;
                pivot = x1 <= 300.0f || cx < 180.0f ? 0.0f : x0 >= 212.0f || cx > 332.0f ? 512.0f : 256.0f;
            }
        } else {
            /* 2D outside the HUD (the pause menu, messages): one page about the middle of the screen. (Narrowing
               each piece about its own middle pulled panels apart and spread the letters of the text.) A marker
               the game places over a fighter is pulled a little towards the middle by this: known, not handled.
               Sprites as wide as the screen (flashes, speed lines) are left alone. */
            pivot = 256.0f;
        }
        if (pivot >= 0.0f) {
            float narrow = Port_MenuWideScaleX(Port_AspectMilli()); /* 3/4 at 16:9; centered 4:3 menu composition */
            for (k = d.first; k < gsVertCount; k++) {
                gsVerts[k].x = Port_MenuWideTransformX(gsVerts[k].x, pivot, narrow) + (gPortMenuMode ? sNudge : 0.0f);
                gsVerts[k].y += gPortMenuMode ? sNudgeY : 0.0f;
            }
            static int noclip = -1;
            if (noclip < 0) {
                noclip = getenv("BT3_MENU_NOCLIP") != NULL;
            }
            if ((gsAnchor == 9 || (gsAnchor >= 11 && gsAnchor <= 19) || gsAnchor == 23) && (d.scissor[0] > 0 || d.scissor[0] + d.scissor[2] < 512 * SCALE)) {
                /* The game's own clipping window (a roster's bar, which cells scroll through) is in the 4:3 screen's
                   positions: it is narrowed about the same point as the piece, or the cells moved out of it and were
                   cut while scrolling (the more, the wider the picture) */
                float a = (float)d.scissor[0] / (float)SCALE, b = (float)(d.scissor[0] + d.scissor[2]) / (float)SCALE;
                a = pivot + (a - pivot) * narrow;
                b = pivot + (b - pivot) * narrow;
                d.scissor[0] = (int)(a * (float)SCALE);
                d.scissor[2] = (int)(b * (float)SCALE + 0.5f) - d.scissor[0];
            }
            if ((gsAnchor == 9 || (gsAnchor >= 11 && gsAnchor <= 19) || gsAnchor == 23) && !noclip && !(gsAnchor == 13 && y1 - y0 >= 300.0f) && gsAnchor != 19 &&
                !sMenuFree && !menu_piece_moving(&gsVerts[d.first], &gsVerts[gsVertCount - 1], x0, x1, y1 - y0)) {
                /* and what lies beyond the page's edge (plates sliding in) stays out of sight, as on the 4:3 screen.
                   Not character select's big pictures (13, taller than 300): they slide outwards when a stage is
                   chosen, and are not parked off the screen. */
                int lo = (int)((pivot - pivot * narrow) * (float)SCALE), hi = (int)((pivot + (512.0f - pivot) * narrow) * (float)SCALE + 0.5f);
                int r = d.scissor[0] + d.scissor[2];
                d.scissor[0] = d.scissor[0] > lo ? d.scissor[0] : lo;
                d.scissor[2] = (r < hi ? r : hi) - d.scissor[0];
                if (d.scissor[2] < 0) {
                    d.scissor[2] = 0;
                }
            }
        }
    }
    d.hud = presentation_hud() ? (uint32_t)(gsAnchor + 1) : 0;
    d.count = gsVertCount - d.first;
    if (lowres_now(d.target)) { /* into a work buffer at lowres_scale(): its corner (target_lowres) */
        float lrs = lowres_scale() / (float)SCALE;
        uint32_t k;
        for (k = d.first; k < gsVertCount; k++) {
            gsVerts[k].x *= lrs;
            gsVerts[k].y *= lrs;
        }
        if (d.misc[3] > 0.0f) {
            d.misc[3] = lowres_scale();
        }
    }
    gsTargets[d.target].draws++;
    gsTargets[d.target].gen = gGsPageGen[gsTargets[d.target].fbp & 511];
    last = gsDrawCount ? &gsDraws[gsDrawCount - 1] : NULL;
    if (last != NULL && same_state(last, &d)) {
        last->count += d.count; /* same state as the previous primitive: one draw call */
        gGsMergedDraws++;
    } else {
        d.object=sPresentationObject;
    gsDraws[gsDrawCount++] = d;
    }
}

/* Vertex program 6 as a shader: one strip of the ground under a fighter, textured with the shadow page (see
   shaders/vu6.vert). Vertices: four quadwords each (position with an integer "no draw" flag in w, normal, colour
   as floats, a slot the original fills with s, t). A flagged vertex means: the triangle that ends here is not
   drawn (it only joins two real triangles of the strip). */
void GsGpu_DrawVu6(int ctx, const float *vertices, uint32_t count, const float *consts) {
    if (GS_NO_PICTURE) { /* a frame that is only being re-run, or one that is skipped: nothing is drawn */
        return;
    }
    Vu0Uniform u;
    GsDraw d, *last;
    float us, vs;
    uint32_t i, k, flag;

    if (count < 3 || gsVuVertCount + count > MAX_VU_VERTS || gsVuIdxCount + (count - 2) * 3 > MAX_VU_IDX || gsDrawCount == MAX_DRAWS ||
        gsVuUniCount == MAX_VU_UNIFORMS) {
        return;
    }
    if (!draw_state(ctx, 0, 0, 3, &d, &us, &vs)) {
        return;
    }
    date_snapshot(&d);
    memset(&u, 0, sizeof(u));
    memcpy(u.boneA, &consts[0x0C * 4], 64);  /* world -> shadow camera */
    u.pivotA[0] = consts[0x10 * 4];          /* texture scale */
    u.pivotB[0] = us;
    u.pivotB[1] = vs;
    memcpy(u.screen, &consts[0], 64);
    u.misc[0] = (float)(gGs.xyoffset[ctx] & 0xFFFF) / 16.0f;
    u.misc[1] = (float)((gGs.xyoffset[ctx] >> 32) & 0xFFFF) / 16.0f;
    u.misc[2] = ((gGs.zbuf[ctx] >> 24) & 15) == 0 ? 4294967295.0f : ((gGs.zbuf[ctx] >> 24) & 15) == 1 ? 16777215.0f : 65535.0f;
    if (depth_frac()) { u.misc[2] = -u.misc[2]; }
    d.vu = 3;
    d.first = gsVuIdxCount;
    for (i = 0; i + 2 < count; i++) { /* strip -> triangles, without the flagged ones */
        memcpy(&flag, &vertices[(i + 2) * 16 + 3], 4);
        if (flag & 0xFFFF) {
            continue;
        }
        for (k = 0; k < 3; k++) {
            gsVuIdx[gsVuIdxCount++] = gsVuVertCount + i + k;
        }
    }
    d.count = gsVuIdxCount - d.first;
    if (d.count == 0) {
        return;
    }
    for (i = 0; i < count; i++) {
        float *o = &gsVuVerts[gsVuVertCount++ * 12];
        memcpy(o, &vertices[i * 16], 16);          /* position */
        memcpy(o + 4, &vertices[i * 16 + 8], 16);  /* colour */
        memset(o + 8, 0, 16);
    }
    gsTargets[d.target].draws++;
    gsTargets[d.target].gen = gGsPageGen[gsTargets[d.target].fbp & 511];
    u.target[0] = lowres_now(d.target) ? (float)SCALE / lowres_scale() : 1.0f; /* (a work buffer at lowres_scale(): target_lowres) */
    last = gsDrawCount ? &gsDraws[gsDrawCount - 1] : NULL;
    if (last != NULL && same_state(last, &d) && memcmp(&gsVuUni[last->uniform], &u, sizeof(u)) == 0) {
        last->count += d.count;
        gGsMergedDraws++;
        return;
    }
    d.uniform = (int)gsVuUniCount;
    gsVuUni[gsVuUniCount++] = u;
    d.object=sPresentationObject;
    gsDraws[gsDrawCount++] = d;
}

/* Vertex program 4 as a shader: one strip of stage geometry (see shaders/vu4.vert). Vertices: position, colour
   (0..255 floats), texture coordinates, 48 bytes; the screen matrix is VU memory 0..3. */
void GsGpu_DrawVu4(int ctx, const float *vertices, uint32_t count, const float *consts) {
    if (GS_NO_PICTURE) { /* a frame that is only being re-run, or one that is skipped: nothing is drawn */
        return;
    }
    Vu0Uniform u;
    GsDraw d, *last;
    float us, vs;
    uint32_t i, k;

    if (count < 3 || gsVuVertCount + count > MAX_VU_VERTS || gsVuIdxCount + (count - 2) * 3 > MAX_VU_IDX || gsDrawCount == MAX_DRAWS ||
        gsVuUniCount == MAX_VU_UNIFORMS) {
        return;
    }
    if (!draw_state(ctx, 0, 0, 2, &d, &us, &vs)) {
        return;
    }
    date_snapshot(&d);
    memset(&u, 0, sizeof(u));
    memcpy(u.screen, &consts[0], 64);
    u.misc[0] = (float)(gGs.xyoffset[ctx] & 0xFFFF) / 16.0f;
    u.misc[1] = (float)((gGs.xyoffset[ctx] >> 32) & 0xFFFF) / 16.0f;
    u.misc[2] = ((gGs.zbuf[ctx] >> 24) & 15) == 0 ? 4294967295.0f : ((gGs.zbuf[ctx] >> 24) & 15) == 1 ? 16777215.0f : 65535.0f;
    if (depth_frac()) { u.misc[2] = -u.misc[2]; }
    d.vu = 2;
    d.first = gsVuIdxCount;
    for (i = 0; i + 2 < count; i++) { /* strip -> triangles */
        for (k = 0; k < 3; k++) {
            gsVuIdx[gsVuIdxCount++] = gsVuVertCount + i + k;
        }
    }
    d.count = gsVuIdxCount - d.first;
    memcpy(&gsVuVerts[gsVuVertCount * 12], vertices, count * 48);
    gsVuVertCount += count;
    gsTargets[d.target].draws++;
    gsTargets[d.target].gen = gGsPageGen[gsTargets[d.target].fbp & 511];
    u.target[0] = lowres_now(d.target) ? (float)SCALE / lowres_scale() : 1.0f; /* (a work buffer at lowres_scale(): target_lowres) */
    last = gsDrawCount ? &gsDraws[gsDrawCount - 1] : NULL;
    if (last != NULL && same_state(last, &d) && memcmp(&gsVuUni[last->uniform], &u, sizeof(u)) == 0) {
        last->count += d.count;
        gGsMergedDraws++;
        return;
    }
    d.uniform = (int)gsVuUniCount;
    gsVuUni[gsVuUniCount++] = u;
    d.object=sPresentationObject;
    gsDraws[gsDrawCount++] = d;
    /* Passively capture main-scene 3D camera MVP & sky dome telemetry for 3D Wind Breeze (zero map geometry touched!). */
    if (gDrRemaster.preset > DR_REMASTER_CLASSIC && gDrRemaster.wind &&
        gsTargets[d.target].fbp == (uint32_t)gGsMainFbp) {
        int zWriteOff = (int)((gGs.zbuf[ctx] >> 32) & 1);
        if (sWindCamFrame != gGsFrame) {
            sWindCamFrame = gGsFrame;
            sWindHaveSolid = 0;
            sWindUni = u;
            sWindTarget = d.target;
            memcpy(sWindScissor, d.scissor, sizeof(sWindScissor));
            sWindGroundY = 0.0f;
            sWindGroundSamples = 0;
            sWindSkyR = sWindSkyG = sWindSkyB = 0.0f;
            sWindSkyCount = 0;
        }
        if (zWriteOff && d.tex != 0 && sLast != NULL && sLast->tex == d.tex) {
            sWindSkyR += sLast->avg[0];
            sWindSkyG += sLast->avg[1];
            sWindSkyB += sLast->avg[2];
            sWindSkyCount++;
        } else if (!zWriteOff && count >= 3) {
            if (!sWindHaveSolid) {
                sWindUni = u;
                sWindTarget = d.target;
                memcpy(sWindScissor, d.scissor, sizeof(sWindScissor));
                sWindHaveSolid = 1;
            }
            /* Track nearby floor Y passively (never modifies stage vertices) */
            const float *v0 = &vertices[0];
            float sw = u.screen[3]*v0[0] + u.screen[7]*v0[1] + u.screen[11]*v0[2] + u.screen[15];
            if (sw > 40.0f && sw < 450.0f && v0[1] > -120.0f && v0[1] < 120.0f) {
                if (sWindGroundSamples == 0 || v0[1] > sWindGroundY) {
                    sWindGroundY = v0[1]; /* larger Y = lower toward ground since -Y is UP */
                }
                sWindGroundSamples++;
            }
        }
    }
}

/* Vertex program 0 as a shader: one strip of the fighters' models (see shaders/vu0.vert and gs_vu1.c). The strip
   becomes a triangle list of the program's own 48-byte vertices; the constants go into a uniform block. */
void GsGpu_DrawVu0(int layer, int ctx, const float *vertices, uint32_t count, const float *consts) {
    if (GS_NO_PICTURE) { /* a frame that is only being re-run, or one that is skipped: nothing is drawn */
        return;
    }
    Vu0Uniform u;
    GsDraw d, *last;
    float us, vs;
    uint32_t i, k;

    if (count < 3 || gsVuVertCount + count > MAX_VU_VERTS || gsVuIdxCount + (count - 2) * 3 > MAX_VU_IDX || gsDrawCount == MAX_DRAWS ||
        gsVuUniCount == MAX_VU_UNIFORMS) {
        if(getenv("BT3_TAG_RENDER_TRACE") && gGsFrame%150==0) {
            static unsigned reported;
            if(reported!=gGsFrame) { reported=gGsFrame;
                fprintf(stderr,"tagrender geometry limit frame=%u verts=%u idx=%u uniforms=%u draws=%u\n",gGsFrame,gsVuVertCount,gsVuIdxCount,gsVuUniCount,gsDrawCount);
            }
        }
        return;
    }
    sToonWanted = layer == 1; /* (the shading ramp: toon_sharpen) */
    if (!draw_state(ctx, 0, 0, 1, &d, &us, &vs)) {
        sToonWanted = 0;
        return;
    }
    sToonWanted = 0;
    if (layer == 2 && d.misc[1] == 1.0f && d.misc[2] != 0.0f) {
        /* TEST.DATE rejects pixels marked by FBA. Stencil also rejects overlap within this
           draw run, which a single snapshot of the alpha buffer cannot see. */
        d.pipeline = pipeline_get(ctx, 0, 1, 1);
    }
    date_snapshot(&d);
    memcpy(u.boneA, &consts[0], 64);
    memcpy(u.boneB, &consts[16], 64);
    memcpy(u.pivotA, &consts[32], 16);
    memcpy(u.pivotB, &consts[36], 16);
    memcpy(u.screen, &consts[56], 64);
    u.light[0] = consts[40]; u.light[1] = consts[44]; u.light[2] = consts[48]; u.light[3] = consts[52];
    memcpy(u.color0, &consts[88], 16);
    memcpy(u.color1, &consts[92], 16);
    if (layer == 1 && Port_TagDown(8)) { u.color1[3] *= 0.7f; } /* (a softer toon layer) */
    u.misc[0] = (float)(gGs.xyoffset[ctx] & 0xFFFF) / 16.0f;
    u.misc[1] = (float)((gGs.xyoffset[ctx] >> 32) & 0xFFFF) / 16.0f;
    u.misc[2] = ((gGs.zbuf[ctx] >> 24) & 15) == 0 ? 4294967295.0f : ((gGs.zbuf[ctx] >> 24) & 15) == 1 ? 16777215.0f : 65535.0f;
    if (depth_frac()) { u.misc[2] = -u.misc[2]; }
    u.misc[3] = (float)layer;
    u.light2[0] = consts[41]; u.light2[1] = consts[45]; u.light2[2] = consts[49]; u.light2[3] = consts[53];
    d.vu = 1;
    d.first = gsVuIdxCount;
    for (i = 0; i + 2 < count; i++) { /* strip -> triangles */
        if (layer == 4) { /* debris: a flagged vertex does not complete a triangle */
            uint32_t flag;
            memcpy(&flag, &vertices[(i + 2) * 12 + 3], 4);
            if (flag & 0xFFFF) {
                continue;
            }
        }
        for (k = 0; k < 3; k++) {
            gsVuIdx[gsVuIdxCount++] = gsVuVertCount + i + k;
        }
    }
    d.count = gsVuIdxCount - d.first;
    memcpy(&gsVuVerts[gsVuVertCount * 12], vertices, count * 48);
    gsVuVertCount += count;
    gsTargets[d.target].draws++;
    gsTargets[d.target].gen = gGsPageGen[gsTargets[d.target].fbp & 511];
    u.target[0] = lowres_now(d.target) ? (float)SCALE / lowres_scale() : 1.0f; /* (a work buffer at lowres_scale(): target_lowres) */
    last = gsDrawCount ? &gsDraws[gsDrawCount - 1] : NULL;
    if (last != NULL && same_state(last, &d) && memcmp(&gsVuUni[last->uniform], &u, sizeof(u)) == 0) {
        last->count += d.count;
        gGsMergedDraws++;
        return;
    }
    d.uniform = (int)gsVuUniCount;
    gsVuUni[gsVuUniCount++] = u;
    d.object=sPresentationObject;
    gsDraws[gsDrawCount++] = d;
    /* Rim light (script mod or Remaster Fase 2 dynamic Ki rim): after a fighter's shading layer, subtle backlit edge
       sheen (layer 6 of shaders/vu0.vert), ZERO thick outlines, dynamically tinted toward active Ki/Beam lights. */
    if (layer == 1 && gsTargets[d.target].fbp == (uint32_t)gGsMainFbp && gsDrawCount < MAX_DRAWS &&
        gsVuUniCount < MAX_VU_UNIFORMS) {
        const ModsLook *lk = Mods_Look();
        int rimStr = lk->rim;
        float rimR = (float)(lk->rim_color >> 24 & 0xFF);
        float rimG = (float)(lk->rim_color >> 16 & 0xFF);
        float rimB = (float)(lk->rim_color >> 8 & 0xFF);
        if (rimStr <= 0 && gDrRemaster.preset > DR_REMASTER_CLASSIC) {
            float br = 0.0f, bg = 0.0f, bb = 0.0f, bw = 0.0f;
            if (sLightFrame == gGsFrame && sLightCount > 0) {
                for (int li = 0; li < sLightCount; li++) {
                    if (sLights[li].w > bw) {
                        bw = sLights[li].w; br = sLights[li].r; bg = sLights[li].g; bb = sLights[li].b;
                    }
                }
            }
            Remaster_RimLight(&rimStr, &rimR, &rimG, &rimB, br, bg, bb, bw);
        }
        if (rimStr > 0) {
            GsDraw r = d;
            uint64_t alpha = gGs.alpha[ctx], prim = gGs.prim, zbuf = gGs.zbuf[ctx];
            gGs.alpha[ctx] = (alpha & ~0xFFull) | 0x48; /* Cs * As + Cd */
            gGs.prim = prim | (1ull << 6);              /* (blending on) */
            gGs.zbuf[ctx] = zbuf | (1ull << 32);        /* (depth not written) */
            r.pipeline = pipeline_get(ctx, 0, 1, 0);
            gGs.alpha[ctx] = alpha;
            gGs.prim = prim;
            gGs.zbuf[ctx] = zbuf;
            r.tex = gsWhite;
            r.mode[0] = 0; /* untextured: the colour the shader gives */
            r.mode[3] = 0; /* no alpha test */
            r.misc[1] = 0.0f;
            u.misc[3] = 6.0f;
            u.light2[0] = rimR;
            u.light2[1] = rimG;
            u.light2[2] = rimB;
            u.light2[3] = rimStr / 100.0f * 1.35f;
            r.uniform = (int)gsVuUniCount;
            gsVuUni[gsVuUniCount++] = u;
            gsDraws[gsDrawCount++] = r;
        }
    }
}

/* The game uploaded pixels straight into a display buffer (a movie frame). Remembers the place in the frame's
   draw order; the pixels are taken from GS memory at the end of the frame (frame_end). */
/* The frame the game reads back for its cross-fade, kept on the card at the resolution it was drawn in: a target of
   its own (an address no frame buffer of the game has), which the cross-fade's draws then take as their texture
   (draw_state). Read back and uploaded again as the game does it, the old shot came out at the PS2's 512 x 448,
   blocky over the new one (seen by the user as pixelated outlines in an intro). 0 = not kept (the game's own
   way is used). */
#define SNAP_FBP 0x1FF
int GsGpu_Snapshot(uint32_t fbp) {
    int src = GsDraw_TargetGet(fbp, 0), dst;
    if (src < 0 || !gsTargets[src].cleared || gsTargets[src].stale) {
        src = gGsMainFbp >= 0 ? GsDraw_TargetGet((uint32_t)gGsMainFbp, 0) : -1;
    }
    if (sBackend == NULL || sBackend->targetCopy == NULL || src < 0 || !gsTargets[src].cleared || gsTargets[src].stale) {
        return 0;
    }
    dst = GsDraw_TargetGet(SNAP_FBP, 1);
    if (dst < 0 || dst == src) {
        return 0;
    }
    sBackend->targetCopy(src, dst);
    gsTargets[dst].cleared = 1;
    gsTargets[dst].stale = 0;
    gsTargets[dst].gen = gGsPageGen[SNAP_FBP & 511];
    return 1;
}

/* The picture of the frame buffer at `fbp` as the GS has it, 512 x 448 RGBA (the game reads the shown frame back
   for its cross-fade: Gs_StoreImage in gs_core.c). The buffer asked for, or else the frame's own. */
int GsGpu_ReadFrame(uint32_t fbp, uint8_t *rgba) {
    int t = GsDraw_TargetGet(fbp, 0);
    if (t < 0 || !gsTargets[t].cleared || gsTargets[t].stale) {
        t = gGsMainFbp >= 0 ? GsDraw_TargetGet((uint32_t)gGsMainFbp, 0) : -1;
    }
    if (sBackend == NULL || sBackend->targetRead == NULL || t < 0 || !gsTargets[t].cleared || gsTargets[t].stale) {
        return 0;
    }
    return sBackend->targetRead(t, rgba);
}

void GsGpu_FbUpload(int second) {
    if (GS_NO_PICTURE) { /* a frame that is only being re-run, or one that is skipped: nothing is drawn */
        return;
    }
    GsDraw d;

    if (gsDrawCount == MAX_DRAWS) {
        return;
    }
    memset(&d, 0, sizeof(d));
    d.native = 100 + (second != 0);
    d.target = GsDraw_TargetGet(second ? 0x70 : 0, 1);
    if (d.target >= 0) {
        d.object=sPresentationObject;
    gsDraws[gsDrawCount++] = d;
    }
}

/* Test telemetry is read-only and opt-in. It records the exact scene matrices
 * and world positions used by the native HUD, not positions inferred from a screenshot. */
static float sTagTraceView[16],sTagTraceProjection[16],sTagTraceNear;
void Port_TagHudView(const float *v,const float *p,const float *nearZ) {
    if(!getenv("BT4_RENDER_TEST") || !getenv("BT4_TAG_HUD_LOG"))return;
    memcpy(sTagTraceView,v,sizeof(sTagTraceView));memcpy(sTagTraceProjection,p,sizeof(sTagTraceProjection));sTagTraceNear=*nearZ;
}
static void tag_trace_array(const char *key,const float *a,int n) {
    int i;fprintf(stderr,",\"%s\":[",key);for(i=0;i<n;++i)fprintf(stderr,"%s%.8g",i?",":"",a[i]);fprintf(stderr,"]");
}
void Port_TagHudTrace(int actor,int front,int kind,const float *basis,const float *own,const float *pos,const float *head,const float *scr,const float *marker,const float *radar) {
    if(!getenv("BT4_RENDER_TEST") || !getenv("BT4_TAG_HUD_LOG") || gGsFrame%20)return;
    fprintf(stderr,"taghud {\"frame\":%u,\"actor\":%d,\"front\":%d,\"kind\":%d,\"near\":%.8g",gGsFrame,actor,front,kind,sTagTraceNear);
    tag_trace_array("view",sTagTraceView,16);tag_trace_array("projection",sTagTraceProjection,16);
    tag_trace_array("basis",basis,4);tag_trace_array("own",own,3);tag_trace_array("pos",pos,3);tag_trace_array("head",head,3);
    tag_trace_array("screen",scr,3);tag_trace_array("marker",marker,2);tag_trace_array("radar",radar,5);fprintf(stderr,"}\n");
}
/* A script mod's vivid colours, ambient shadows and energy light (bt3.look): native effect 6, a pass over the fight's
   picture before its HUD (shaders/grade.frag); only the back end of SDL's GPU API draws it (gs_gpu.c). */
/* Both SDL GPU backends replay native grade passes in vk_frame_end.
   OpenGL and the retired legacy backend do not implement this pass. */
static int grade_supported(void) {
    if(sBackend==&sVulkanBackend || sBackend==&sGlBackend)return 1;
#ifdef _WIN32
    if(sBackend==&sDirect3D12Backend)return 1;
#endif
    return 0;
}
static void grade_add(void) {
    const ModsLook *lk = Mods_Look();
    GsDraw g;
    float k = lk->vivid / 100.0f;
    float r0[4] = {0}, r1[4] = {0};
    int remNeed = 0;
    int ls;

    if ((lk->vivid <= 0 && lk->ambient <= 0 && lk->energy_light <= 0 && gDrRemaster.preset <= DR_REMASTER_CLASSIC) ||
        !grade_supported() || sGradeFrame == gGsFrame || gsDrawCount >= MAX_DRAWS || gGsMainFbp < 0) {
        return;
    }
    if (gDrRemaster.preset > DR_REMASTER_CLASSIC) {
        float sr = sWindSkyCount > 0 ? sWindSkyR / (float)sWindSkyCount : 0.5f;
        float sg = sWindSkyCount > 0 ? sWindSkyG / (float)sWindSkyCount : 0.5f;
        float sb = sWindSkyCount > 0 ? sWindSkyB / (float)sWindSkyCount : 0.5f;
        Remaster_DetectEnvFlags(Remaster_GetStageId(), sr, sg, sb);
    }
    /* Energy-only needs no copy, mip chain or fullscreen pass without lights (unless Remaster active). */
    if (gDrRemaster.preset <= DR_REMASTER_CLASSIC && lk->vivid <= 0 && lk->ambient <= 0 &&
        (sLightFrame != gGsFrame || sLightCount == 0)) return;
    memset(&g, 0, sizeof(g));
    g.native = 6;
    g.scissor[2]=512*SCALE;g.scissor[3]=448*SCALE; /* displayed picture, not unused target padding */
    g.target = GsDraw_TargetGet((uint32_t)gGsMainFbp, 0);
    if (g.target < 0) {
        return;
    }
    g.misc[0] = 1.0f + 0.30f * k;            /* saturation */
    g.misc[1] = 0.35f * k;                   /* vibrance */
    g.misc[2] = 1.0f + 0.10f * k;            /* contrast */
    g.misc[3] = lk->vivid > 0 ? 1.0f : 0.0f; /* strength (0: the colours as they are) */
    {   /* the ambient shadows: strength, and the ring they look in (10 PS2 pixels, as wide at any shape) */
        static int debug = -1;
        int zpsm = (int)((gGs.zbuf[0] >> 24) & 15);
        if (debug < 0) { debug = getenv("BT3_AO_DEBUG") != NULL ? atoi(getenv("BT3_AO_DEBUG")) : 0; }
        g.orig[0] = lk->ambient / 100.0f * 0.85f;
        g.orig[1] = 10.0f / 512.0f * 1333.333f / (float)Port_PageAspectMilli();
        g.orig[2] = 10.0f / 448.0f;
        g.orig[3] = (float)debug;
        g.blendc = (zpsm == 0 ? 4294967295.0f : zpsm == 1 ? 16777215.0f : 65535.0f) / 65536.0f; /* (depth's maximum) */
    }
    g.rect[0] = -0.4f; g.rect[1] = -0.2f; g.rect[2] = 0.9f; /* the shadows' tint: toward blue-violet */
    g.rect[3] = (float)Port_PageAspectMilli() / 1000.0f * 448.0f / 512.0f; /* a GS pixel's width over its height */
    g.mode[0] = lk->vivid / 2;  /* the balance: half of the scene's colour cast out, with the vivid colours */
    g.mode[1] = lk->energy_light;
    remNeed = Remaster_GradeParams(g.misc, g.rect, &g.orig[0], &g.mode[0], &g.mode[1], r0, r1);
    if (!remNeed && lk->vivid <= 0 && lk->ambient <= 0 && lk->energy_light <= 0) {
        return;
    }
    ls = sLightSet++ % GS_LIGHT_SETS; /* the frame's lights, as a set of their own for the pass */
    gsGradeLightCount[ls] = sLightFrame == gGsFrame ? sLightCount : 0;
    memcpy(gsGradeLights[ls], sLights, sizeof(sLights));
    g.src = ls;
    sLightCount = 0;
    gsDraws[gsDrawCount++] = g;
    sGradeFrame = gGsFrame;
}

/* Etapa 2 (Breeze): Emit 1 single draw call of 3D world-space white anime wind ribbons (Vulkan & OpenGL ES 3.2). */
static void wind_add(void) {
    uint32_t vCount = 0, iCount;
    uint32_t windKey;
    int pipe;
    GsDraw wd;
    if (gDrRemaster.preset <= DR_REMASTER_CLASSIC || !gDrRemaster.wind ||
        sWindCamFrame != gGsFrame || !sWindHaveSolid || sWindTarget < 0 || sWindTarget >= gsTargetCount ||
        gsDrawCount >= MAX_DRAWS || gsVuUniCount >= MAX_VU_UNIFORMS ||
        gsVuVertCount + 400u > MAX_VU_VERTS || gsVuIdxCount + 1600u > MAX_VU_IDX) {
        return;
    }
    iCount = Remaster_BuildWindBreeze(sWindUni.screen, sWindGroundSamples > 0 ? sWindGroundY : 0.0f,
                                      sWindSkyCount, sWindSkyR, sWindSkyG, sWindSkyB,
                                      &gsVuVerts[gsVuVertCount * 12u], MAX_VU_VERTS - gsVuVertCount,
                                      &gsVuIdx[gsVuIdxCount], gsVuVertCount, MAX_VU_IDX - gsVuIdxCount,
                                      &vCount);
    if (iCount == 0 || vCount == 0) {
        return;
    }
    /* Standard alpha blend (0x44), depth test GEQUAL (2), depth write OFF (0), RGB only (no aux), VU4 (2), nz+nd! */
    windKey = blend_key(0x44, 1) | (2u << 10) | (0u << 12) | (0u << 13) |
              ((GS_CC_R | GS_CC_G | GS_CC_B) << 16) | (2u << 20) | (1u << 23) | (1u << 27);
    pipe = sBackend->pipeGet(windKey);
    if (pipe < 0) {
        return;
    }
    memset(&wd, 0, sizeof(wd));
    wd.target = sWindTarget;
    wd.pipeline = pipe;
    wd.vu = 2;
    wd.tex = gsWhite;
    wd.sampler = 0;
    wd.uniform = (int)gsVuUniCount;
    wd.first = gsVuIdxCount;
    wd.count = iCount;
    memcpy(wd.scissor, sWindScissor, sizeof(wd.scissor));
    gsVuUni[gsVuUniCount++] = sWindUni;
    gsVuVertCount += vCount;
    gsVuIdxCount += iCount;
    gsDraws[gsDrawCount++] = wd;
}

void GsGpu_Native(int effect) {
    if((effect&0xF0000000)==0x40000000){sPresentationObject=(uint32_t)effect&0x0FFFFFFF;return;}
    if (effect == 0x66 || effect == 0x67) { /* the select's 2D at the screen's resolution begins / ends (gs_draw.h) */
        if (effect == 0x66 && !gsOverlayOn && gsOverlayCount < GS_OVERLAY_MAX) {
            gsOverlayFrom[gsOverlayCount] = gsDrawCount;
            gsOverlayOn = 1;
            gsMergeFloor = gsDrawCount;
        } else if (effect == 0x67 && gsOverlayOn) {
            gsOverlayTo[gsOverlayCount++] = gsDrawCount;
            gsOverlayOn = 0;
            gsMergeFloor = gsDrawCount;
        }
        return;
    }
    if(effect==0x70 || effect==0x71){
        sInBattleHud = (effect == 0x70);
        sPresentationHudScope=effect==0x70;
        if(effect==0x70 && !GS_NO_PICTURE) {
            wind_add();
            grade_add();
            if (gsBattleHudStart < 0) {
                gsBattleHudStart = (int)gsDrawCount;
                gsMergeFloor = gsDrawCount;
            }
        }
        return;
    }
    if (GS_NO_PICTURE) { /* a frame that is only being re-run, or one that is skipped: nothing is drawn */
        return;
    }
    if (effect >= 0x72 && effect <= 0x77) {
        int bit = 1 << ((effect - 0x72) >> 1);
        sHudScope = (effect & 1) == 0 ? sHudScope | bit : sHudScope & ~bit;
        return;
    }
    uint64_t sc = gGs.scissor[0];
    GsDraw d;

    if(effect==0xC0 || effect==0xC1) { gsNoToon=effect==0xC0; return; }
    if(effect==0x54 || (effect>=0x80 && effect<=0xBF)) { tagHudViewport=effect; return; }
    if(effect==0x5F) { tagHudViewport=0; return; }

    /* 1 = outline. 2 (the see-through tint) is drawn by the generic table pass now (depth_clut), from the game's
       own table. */
    if (effect == 0x19) {
        /* Native TAG portrait quads have already been positioned and scaled by
         * the UI page. Applying the battle's 4:3 correction a second time
         * separates the portrait from its frame on widescreen displays. */
        gsAnchor = 20;
        return;
    } else if (effect == 0x35 || effect == 0x36) {
        gsAnchor = 21 + effect - 0x35;
        return;
    } else if (effect >= 0x22 && effect <= 0x2C) { /* widescreen menus: centre / fill / left / right; centre, left, right, bars too; page; top; edge */
        gsAnchor = effect - 0x22 + 9;
        sEdgeTop = 0;
        sFillWide = 0;
        sNudge = 0.0f;
        sNudgeY = 0.0f;
        return;
    }
    if (effect >= 0x15 && effect <= 0x18) {
        /* 5/6: extended life bar; 7: loading page; 8: an announcement and all its effect layers. */
        gsAnchor = effect - 0x10;
        return;
    }
    if (effect >= 0x10 && effect <= 0x14) {
        gsAnchor = effect == 0x13 ? 0 : effect == 0x14 ? 4 : effect - 0x0F; /* 1 left, 2 right, 3 centre, 4 by position */
        return;
    }
    if (effect == 0x64 || effect == 0x65) { /* the roster's chips: enlarged when decoded (texture_get; BT3's 0x26 / 0x27,
                                                  in BT4 widescreen menu parts) */
        gsChipUp = effect == 0x64;
        return;
    }
    if (effect == 0x62 || effect == 0x63) { /* 2D laid out on the whole window over a 3D scene (port_charsel.c; BT3's 0x24 / 0x25) */
        gsWhole2D = effect == 0x62;
        return;
    }
    if (effect == 0x20 || effect == 0x21) { /* the glow chain begins / ends (target_lowres) */
        sInGlowChain = effect == 0x20;
        return;
    }
    if (effect == 0x2F) { /* widescreen menus: split page; 21/22 are BT4 footer anchors */
        gsAnchor = 23;
        return;
    }
    if (effect == 0x34) { /* widescreen menus: LEFT_ALL moved up (gs_marker.c, PORT_MENU_LEFT_UP) */
        gsAnchor = 14;
        sNudge = 0.0f;
        sNudgeY = -24.0f; /* (Sim Dragon: the health bar level with the Z points counter's digits) */
        return;
    }
    if (effect == 0x33) { /* widescreen menus: CENTER_ALL moved 18 to the right (gs_marker.c, PORT_MENU_CENTER_NUDGE) */
        gsAnchor = 13;
        sNudge = 18.0f;
        sNudgeY = 0.0f;
        return;
    }
    if (effect == 0x32) { /* widescreen menus: in this part too, a piece as wide as the 4:3 screen fills (gs_marker.c) */
        sFillWide = 1;
        return;
    }
    if (effect == 0x30 || effect == 0x31) { /* widescreen menus: PORT_MENU_PAGE_EDGE, the lower part of the page in the
                                                middle (0x30) / the page's list window against the right edge (0x31) */
        gsAnchor = 18;
        sEdgeTop = effect == 0x30 ? 1 : 2;
        return;
    }
    if (effect == 0x2D || effect == 0x2E) {
        sMenuFree = effect == 0x2D;
        return;
    }
    if (effect != 1 || gsDrawCount == MAX_DRAWS || (FX_OFF() & 1)) {
        return;
    }
    gsNative++;
    memset(&d, 0, sizeof(d));
    d.native = effect;
    d.target = GsDraw_TargetGet((uint32_t)(gGs.frame[0] & 0x1FF), 0);
    if (d.target < 0) {
        return;
    }
    d.scissor[0] = (int)(sc & 0x7FF) * SCALE;
    d.scissor[1] = (int)((sc >> 32) & 0x7FF) * SCALE;
    d.scissor[2] = ((int)((sc >> 16) & 0x7FF) + 1) * SCALE - d.scissor[0];
    d.scissor[3] = ((int)((sc >> 48) & 0x7FF) + 1) * SCALE - d.scissor[1];
    d.object=sPresentationObject;
    gsDraws[gsDrawCount++] = d;
}

/* A new resolution multiplier: every render target is dropped and made again at the new size when the game next
   draws to it. Buffers that carry something over from the previous frame start empty for one frame. */
static void interp_scale_changed(void);
/* Between two frames: an online session began or ended under the online screens (see sScreenAside). */
static void screen_scale_session(void) {
    extern int Port_NetSession(void); /* net.c */
    int aside = sScreenFloor4 && Port_NetSession();
    if (aside == sScreenAside) {
        return;
    }
    sScreenAside = aside;
    if (aside) {
        Port_TboFilmFreeOnline();
    }
    gsPendingScale4 = aside ? sUserScale4 : (sUserScale4 > sScreenFloor4 ? sUserScale4 : sScreenFloor4);
    fprintf(stderr, "bt3: online session %s: the online screens' resolution %s\n", aside ? "began" : "ended", aside ? "set aside" : "again");
}

void Port_TagLiteUpdate(int fight);
static int scale_apply(void) {
    { /* (BT4: the Tag Team's light graphics follow its fights from here, between two frames; BT3's Tag Team update
         calls it, BT4's battle code never did, so the launcher's switch did nothing in BT4 until 1.1.0) */
        extern int Port_TagBattleRenderActive(void); /* tag_team_net.c */
        Port_TagLiteUpdate(Port_TagBattleRenderActive());
    }
    screen_scale_session();
    if (gsPendingScale4 == 0 || gsPendingScale4 == gsScale4) {
        gsPendingScale4 = 0;
        return 0;
    }
    /* Saved pictures reference the attachments about to be retired. (BT4decomp) */
    interp_scale_changed();
    gsScale4 = gsPendingScale4; /* the back end's attachments and copies are rebuilt to this size */
    gsPendingScale4 = 0;
    sBackend->scaleChanged();
    gsTargetCount = 0;
    fprintf(stderr, "bt3: internal resolution %gx (%d x %d)\n", (double)SCALE, (int)(512 * SCALE), (int)(448 * SCALE));
    return 1;
}

/* The list of menu labels is made in a thread at start when it is not there (menu_labels.c, menu_text.c). What it
   made is taken into use here, between two frames: the settings window and the texture cache see the fonts for the
   menus appear at no other moment. Not under an online session: it waits until that is over. */
static void menu_labels_apply(void) {
    extern int Port_NetSession(void); /* net.c */
    if (!Port_NetSession()) {
        MenuText_Poll();
    }
}

/* ------------------------------------------------------------------------------------------- the one window */
/* Created (with SDL's video subsystem) before the device / the GL context: everything the user can choose
   about it (BT3_WINDOW, BT3_DISPLAY, BT3_FULLSCREEN, the saved settings, the aspect ratio) is decided here,
   so both back ends show the same window. `opengl` requests a window a GL context can be made current on. */
SDL_Window *GsDraw_WindowCreate(int opengl) {
    extern int Port_AspectMilli(void);
    float want = (float)Port_AspectMilli() / 1000.0f;
    int h = 896, w = (int)((float)h * want + 0.5f), count = 0, pick = 0;
    SDL_DisplayID *displays;
    SDL_PropertiesID props;

    if (!SDL_Init(SDL_INIT_VIDEO)) {
        fprintf(stderr, "bt3: SDL_Init: %s\n", SDL_GetError());
        return NULL;
    }
    displays = SDL_GetDisplays(&count);
    props = SDL_CreateProperties();
    /* The window has the picture's shape: 896 lines high, 4:3 or 16:9 wide (1195 x 896 or 1593 x 896), and
       keeps that shape when it is resized. BT3_WINDOW=WxH gives another start size. */
    if (getenv("BT3_WINDOW") != NULL) {
        sscanf(getenv("BT3_WINDOW"), "%dx%d", &w, &h);
    }
    /* BT3_DISPLAY=n: the n-th display (1 = first) for the window or the full screen; without it the desktop
       places the window. Some desktops (Wayland) ignore a window's position but honour the display of a
       full-screen window. BT3_FULLSCREEN=1 starts in borderless full screen; F11 switches. */
    for (pick = 0; pick < count; pick++) {
        SDL_Rect r;
        SDL_GetDisplayBounds(displays[pick], &r);
        fprintf(stderr, "bt3: display %d: %s, %d x %d\n", pick + 1, SDL_GetDisplayName(displays[pick]), r.w, r.h);
    }
#ifdef __ANDROID__
    /* Android: "aspect_milli" 0 (or none saved) = the screen's own shape, so the fight fills a phone's 19.5:9 or 20:9
       screen with more of the scene (Port_WideFactor: the projection is widened, nothing is stretched). */
    if (count > 0 && Port_Setting("aspect_milli", 0) == 0 && getenv("BT3_ASPECT") == NULL && getenv("BT3_WIDE") == NULL) {
        extern void Port_SetAspectMilli(int milli); /* plat_stub.c */
        SDL_Rect r;
        sAspectAuto = 1;
        if (SDL_GetDisplayBounds(displays[0], &r) && r.w > 0 && r.h > 0) {
            int big = r.w > r.h ? r.w : r.h, small = r.w > r.h ? r.h : r.w;
            Port_SetAspectMilli(big * 1000 / small);
            fprintf(stderr, "bt3: picture shape: the screen's, %d:1000\n", big * 1000 / small);
        }
    }
#endif
    sDisplaySetting = Port_Setting("display", 0);
    pick = getenv("BT3_DISPLAY") != NULL ? atoi(getenv("BT3_DISPLAY")) : sDisplaySetting;
    sFullscreen = (getenv("BT3_FULLSCREEN") != NULL ? atoi(getenv("BT3_FULLSCREEN")) : Port_Setting("fullscreen", 0)) != 0;
#ifdef __ANDROID__
    sFullscreen = 1; /* (the whole screen, without the system's bars) */
#endif
    sWantAspect = want;
    SDL_SetStringProperty(props, SDL_PROP_WINDOW_CREATE_TITLE_STRING, "BT4decomp");
    SDL_SetNumberProperty(props, SDL_PROP_WINDOW_CREATE_WIDTH_NUMBER, w);
    SDL_SetNumberProperty(props, SDL_PROP_WINDOW_CREATE_HEIGHT_NUMBER, h);
    SDL_SetBooleanProperty(props, SDL_PROP_WINDOW_CREATE_RESIZABLE_BOOLEAN, true);
    if (getenv("BT4_RENDER_TEST") != NULL) {
        sFullscreen=0;
        SDL_SetBooleanProperty(props, SDL_PROP_WINDOW_CREATE_HIDDEN_BOOLEAN, true);
    }
    if (opengl) {
        SDL_SetBooleanProperty(props, SDL_PROP_WINDOW_CREATE_OPENGL_BOOLEAN, true);
    }
    if (pick >= 1 && pick <= count) {
        SDL_SetNumberProperty(props, SDL_PROP_WINDOW_CREATE_X_NUMBER, SDL_WINDOWPOS_CENTERED_DISPLAY(displays[pick - 1]));
        SDL_SetNumberProperty(props, SDL_PROP_WINDOW_CREATE_Y_NUMBER, SDL_WINDOWPOS_CENTERED_DISPLAY(displays[pick - 1]));
    } else if (pick != 0) {
        fprintf(stderr, "bt3: BT3_DISPLAY=%d: there are %d displays\n", pick, count);
    }
    SDL_SetBooleanProperty(props, SDL_PROP_WINDOW_CREATE_FULLSCREEN_BOOLEAN, sFullscreen);
    sWindow = SDL_CreateWindowWithProperties(props);
#ifdef _WIN32
    if(sWindow){
        HWND hwnd=(HWND)SDL_GetPointerProperty(SDL_GetWindowProperties(sWindow),SDL_PROP_WINDOW_WIN32_HWND_POINTER,NULL);
        HINSTANCE module=GetModuleHandleW(NULL);
        HICON large=(HICON)LoadImageW(module,MAKEINTRESOURCEW(1),IMAGE_ICON,GetSystemMetrics(SM_CXICON),GetSystemMetrics(SM_CYICON),LR_SHARED);
        HICON small=(HICON)LoadImageW(module,MAKEINTRESOURCEW(1),IMAGE_ICON,GetSystemMetrics(SM_CXSMICON),GetSystemMetrics(SM_CYSMICON),LR_SHARED);
        if(hwnd&&large)SendMessageW(hwnd,WM_SETICON,ICON_BIG,(LPARAM)large);
        if(hwnd&&small)SendMessageW(hwnd,WM_SETICON,ICON_SMALL,(LPARAM)small);
        if(getenv("BT4_RENDER_TEST"))fprintf(stderr,"bt4 game icon: resource=1 large=%d small=%d window=%d\n",large!=NULL,small!=NULL,hwnd!=NULL);
    }
#endif
    SDL_DestroyProperties(props);
    SDL_free(displays);
    if (sWindow != NULL && !sFullscreen) {
        SDL_SetWindowSize(sWindow, (int)((float)h * want + 0.5f), h); /* (the height BT3_WINDOW asked for, at the picture's shape) */
    }
    fprintf(stderr, "bt3: internal resolution %gx (%d x %d)\n", (double)SCALE, (int)(512 * SCALE), (int)(448 * SCALE));
    return sWindow;
}

SDL_Window *GsDraw_Window(void) { return sWindow; }
void GsDraw_WindowDestroy(void) {
    if (sWindow) { SDL_DestroyWindow(sWindow); sWindow = NULL; }
}

void GsDraw_WindowShape(void) {
    float want = (float)Port_AspectMilli() / 1000.0f;
    int w, h;
    sWantAspect = want;
    if (!sFullscreen && sWindow != NULL) {
        SDL_GetWindowSize(sWindow, &w, &h);
        SDL_SetWindowSize(sWindow, (int)((float)h * want + 0.5f), h);
    }
}

void GsDraw_FullscreenSet(int on) {
    if (getenv("BT4_RENDER_TEST") != NULL || sWindow == NULL) {
        return;
    }
    if (SDL_SetWindowFullscreen(sWindow, on != 0)) {
        sFullscreen = on != 0;
    } else {
        fprintf(stderr, "bt3: could not change full screen: %s\n", SDL_GetError());
    }
}

void GsDraw_FullscreenToggle(void) {
    GsDraw_FullscreenSet(!sFullscreen);
    Port_SettingSave("fullscreen", sFullscreen);
    Port_SettingsWrite();
}

int GsDraw_FullscreenEvent(const SDL_Event *ev) {
    static unsigned held;
    if (sWindow == NULL) return 0;
    if (ev->type == SDL_EVENT_KEY_DOWN || ev->type == SDL_EVENT_KEY_UP) {
        unsigned key = ev->key.scancode == SDL_SCANCODE_F11 ? 1 :
            ev->key.scancode == SDL_SCANCODE_RETURN ? 2 :
            ev->key.scancode == SDL_SCANCODE_KP_ENTER ? 4 : 0;
        if (ev->key.windowID != SDL_GetWindowID(sWindow) || !key) return 0;
        if (ev->type == SDL_EVENT_KEY_UP) {
            int used = (held & key) != 0;
            held &= ~key;
            return used;
        }
        if (key != 1 && !(ev->key.mod & SDL_KMOD_ALT) && !(held & key)) return 0;
        held |= key;
        if (!ev->key.repeat) GsDraw_FullscreenToggle();
        return 1;
    }
    if (ev->type == SDL_EVENT_WINDOW_FOCUS_LOST) held = 0;
    if (ev->type == SDL_EVENT_MOUSE_BUTTON_DOWN && ev->button.windowID == SDL_GetWindowID(sWindow) &&
        ev->button.button == SDL_BUTTON_LEFT && ev->button.clicks == 2) {
        GsDraw_FullscreenToggle();
        return 1;
    }
    return 0;
}

/* ------------------------------------------------------------------------------------------- the settings window
   F1 opens it (ui.cpp, Dear ImGui). What the user changes there reaches the renderer through these two: the
   scale, the effects switched off and the glow are shared state; the shape, the full screen and the display
   are the window's. */
/* For the game's code: whether an effect of the settings window is switched off (the bits of fx_off). Asked by the
   one effect that is left out where the game draws it and not here: the blur while the view turns (32,
   src/sys/gfxm_a.c StgPanBlur_Draw), which is several passes through work buffers. */
int Port_FxOff(int bit) {
    return (FX_OFF() & (unsigned)bit) != 0;
}

#ifdef __ANDROID__
static int screen_aspect_milli(void) {
    SDL_Window *w = GsDraw_Window();
    SDL_DisplayID id = w != NULL ? SDL_GetDisplayForWindow(w) : 0;
    SDL_Rect r;
    if (id != 0 && SDL_GetDisplayBounds(id, &r) && r.w > 0 && r.h > 0) {
        int big = r.w > r.h ? r.w : r.h, small = r.w > r.h ? r.h : r.w;
        return big * 1000 / small;
    }
    return 0;
}
#endif

#ifdef __ANDROID__
/* Once a frame (gs_gpu.c, poll_events): with the screen's own shape chosen, the picture follows the window when the
   device turns (the launcher's "sensor" orientation): the long side over the short one in landscape, 4:3 in portrait
   (a tall picture of the game would be a narrow strip of the fight). */
void GsDraw_AspectFollow(void) {
    static int lastW, lastH;
    SDL_Window *w = GsDraw_Window();
    int ww = 0, wh = 0, want;
    if (!sAspectAuto || w == NULL || !SDL_GetWindowSizeInPixels(w, &ww, &wh) || ww <= 0 || wh <= 0 || (ww == lastW && wh == lastH)) {
        return;
    }
    lastW = ww;
    lastH = wh;
    want = wh > ww ? 1000 : ww * 1000 / wh;
    if (want < 1000) { want = 1000; }
    if (want > 4000) { want = 4000; }
    if (want != Port_AspectMilli()) {
        extern void Port_SetAspectMilli(int milli); /* plat_stub.c */
        Port_SetAspectMilli(want);
        fprintf(stderr, "bt3: picture shape follows the window (%d x %d): %d:1000\n", ww, wh, want);
    }
}
#endif

void GsGpu_GetSettings(PortVideo *v) {
    if (sTagLite < 0) { /* (not read yet, before the first fight: any setting changed then wrote "off" over the launcher's choice) */
        sTagLite = Port_Setting("tag_lite", 0) != 0;
    }
    v->scale4 = gGsDrs && sDrsBaseScale4 >= 2 && !sScreenCap4 && !sScreenFloor4
                    ? sDrsBaseScale4
                    : (sScreenCap4 || sScreenFloor4 ? sUserScale4 : gsPendingScale4 ? gsPendingScale4 : gsScale4);
    v->aspectMilli = sAspectAuto ? 0 : Port_AspectMilli(); /* (0: the screen's own shape, Android) */
    v->fullscreen = sFullscreen;
    v->fxOff = (int)gsFxOff;
    v->tagLite = sTagLite > 0;
    v->glow = gsGlowPercent;
    v->filter = gsFilter;
    v->glare = gsGlarePercent;
    v->sharpBlur = gsSharpBlur;
    v->music = gPortMusicPercent;
    v->effects = gPortSePercent;
    v->voices = gPortVoicePercent;
    v->stage = gPortStagePercent;
    v->display = sDisplaySetting;
    v->texPack = sTexPackOn;
    v->texPackCount = TexPack_Count();
    v->menuFont = MenuText_GetFont();
    v->battleFont = MenuText_GetBattleFont();
    v->textFont = MenuText_GetSharedFont();
    v->smooth2d = sSmooth2d;
    v->vsync = Port_Setting("vsync", 0) != 0;
    v->frameSkip = GsDraw_FrameSkip();
    v->hudLayout = sHudLayout;
}

/* Applies what differs from the current state, all of it at once, and keeps it for the next run. */
void GsGpu_SetSettings(const PortVideo *v) {
    PortVideo limited;
    if (sPerformanceMode) {
        limited = *v; limited.scale4 = 4; limited.fxOff |= 1 | 2 | 32;
        limited.glow = 15; limited.glare = 0; limited.sharpBlur = 0; limited.texPack = 0;
        v = &limited;
    }
    PortVideo now;
    GsGpu_GetSettings(&now);
    if (v->scale4 != now.scale4) {
        int userQ = v->scale4 < 2 ? 2 : v->scale4 > 32 ? 32 : v->scale4;
        int q = userQ;
        if (sScreenCap4) { /* (on the online screens: kept for after them, and drawn there at most at the cap) */
            sUserScale4 = userQ;
            q = userQ > sScreenCap4 ? sScreenCap4 : userQ;
        } else if (sScreenFloor4) { /* (on the online screens: kept for after them, drawn there at least at the floor) */
            sUserScale4 = userQ;
            q = sScreenAside || userQ >= sScreenFloor4 ? userQ : sScreenFloor4;
        }
        sDrsBaseScale4 = userQ;
        sDrsLastSaved = 0;
        sDrsResetPending = 1;
        Port_SettingSave("dynamic_start", 0);
        gsPendingScale4 = q; /* applied between two frames */
    }
    if (v->aspectMilli != now.aspectMilli) {
#ifdef __ANDROID__
        int milli = v->aspectMilli == 0 ? screen_aspect_milli() : v->aspectMilli;
        sAspectAuto = v->aspectMilli == 0;
        Port_SetAspectMilli(milli > 0 ? milli : Port_AspectMilli());
#else
        Port_SetAspectMilli(v->aspectMilli);
#endif
        GsDraw_WindowShape();
    }
    if (v->fullscreen != now.fullscreen) {
        GsDraw_FullscreenSet(v->fullscreen);
    }
    gsFxOff = (unsigned)v->fxOff & 255;
    sTagLite = v->tagLite != 0; /* (the next blank of a fight takes it: Port_TagLiteUpdate) */
    gsGlowPercent = v->glow;
    gsFilter = v->filter < 0 || v->filter > 4 ? 0 : v->filter;
    gsGlarePercent = v->glare;
    gsSharpBlur = v->sharpBlur;
    if (v->music != now.music || v->effects != now.effects || v->voices != now.voices || v->stage != now.stage) { /* (the streams that are playing follow at once) */
        gPortMusicPercent = v->music;
        gPortSePercent = v->effects;
        gPortVoicePercent = v->voices;
        gPortStagePercent = v->stage;
        Port_AudioRefresh();
    }
    if (v->hudLayout != now.hudLayout) {
        sHudLayout = v->hudLayout < 0 || v->hudLayout > 2 ? 0 : v->hudLayout;
    }
    if (v->frameSkip != now.frameSkip) {
        GsDraw_FrameSkipSet(v->frameSkip);
    }
    if (v->vsync != now.vsync) { /* (whichever back end draws) */
        GsGpu_Vsync(v->vsync);
        GsGl_Vsync(v->vsync);
        Port_SettingSave("vsync", v->vsync);
    }
    sDisplaySetting = v->display;
    sTexPackOn = v->texPack != 0;
    MenuText_SetFont(v->menuFont);
    MenuText_SetBattleFont(v->battleFont);
    MenuText_SetSharedFont(v->textFont);
    Port_SettingSave("battle_font_id", MenuText_BattleFontIdToSave());
    Port_SettingSave("text_font_id", MenuText_FontId(MenuText_GetSharedFont()));
    Port_SettingSave("menu_font_id", MenuText_FontIdToSave());
    sSmooth2d = v->smooth2d != 0;
    Port_SettingSave("smooth_2d", sSmooth2d);
    if (!sPerformanceMode) Port_SettingSave("texture_pack", sTexPackOn);
    if (!sPerformanceMode) {   /* "scale4" in quarters; "scale" the whole multiplier, for the launcher of an earlier version */
        int q = gGsDrs && sDrsBaseScale4 >= 2 && !sScreenCap4 && !sScreenFloor4
                    ? sDrsBaseScale4
                    : (sScreenCap4 || sScreenFloor4 ? sUserScale4 : gsPendingScale4 ? gsPendingScale4 : gsScale4); /* (the player's own) */
        Port_SettingSave("scale4", q);
        Port_SettingSave("scale", (q + 2) / 4);
    }
    Port_SettingSave("aspect_milli", sAspectAuto ? 0 : Port_AspectMilli());
    Port_SettingSave("fullscreen", sFullscreen);
    if (!sPerformanceMode) Port_SettingSave("fx_off", (int)gsFxOff);
    Port_SettingSave("tag_lite", sTagLite > 0);
    if (!sPerformanceMode) Port_SettingSave("glow", gsGlowPercent);
    Port_SettingSave("filter", gsFilter);
    if (!sPerformanceMode) Port_SettingSave("glare", gsGlarePercent);
    if (!sPerformanceMode) Port_SettingSave("sharp_blur", gsSharpBlur);
    Port_SettingSave("music", gPortMusicPercent);
    Port_SettingSave("effects", gPortSePercent);
    Port_SettingSave("voices", gPortVoicePercent);
    Port_SettingSave("hud_layout", sHudLayout);
    Port_SettingSave("stage_sounds", gPortStagePercent);
    Port_SettingSave("display", sDisplaySetting);
    Port_SettingsWrite();
}

/* The online screens open (cap4 > 0, in quarters) or close (0): see sScreenCap4. Called by menu/port_tbo.c. */
void GsDraw_ScreenScaleCap(int cap4);
/* From the Tag Team's update, every blank of a fight (fight = 1), and at its end (0). */
void Port_TagLiteUpdate(int fight) {
    int on;
    /* (BT4: only the light graphics follow the fight here. gPortTagFight, BT3's own Tag look (Port_TagDown: a softer
       toon layer), stays off as BT4 always had it: the switch must not change how a fight with it off looks.) */
    if (sTagLite < 0) {
        sTagLite = Port_Setting("tag_lite", 0) != 0;
    }
    on = fight && sTagLite > 0;
    if (on != gPortTagLiteOn) {
        gPortTagLiteOn = on;
        GsDraw_ScreenScaleCap(on ? 4 : 0);
        fprintf(stderr, "bt3: Tag Team light graphics %s\n", on ? "on" : "off");
    }
}
/* The redesigned online screens open (floor4 > 0, in quarters) or close (0): see sScreenFloor4. menu/port_tbo.c. */
void GsDraw_ScreenScaleFloor(int floor4) {
    if (sScreenCap4) {
        return; /* (a Tag Team fight's light graphics: the cap rules) */
    }
    if (gGsUiNativeRes && floor4 > 0) {
        floor4 = 0; /* Phase 1: UI/menus already render at native swapchain resolution; never bump 3D scale */
    }
#ifdef __ANDROID__
    if (floor4 > 0) {
        int lite = Port_Setting("dr_lite", 0) != 0;
        int tier = Port_Setting("dr_gpu_tier", 1);
        int maxFloor = tier <= 0 ? (lite ? 6 : 8) : lite ? 8 : 12;
        if (floor4 > maxFloor) {
            floor4 = maxFloor;
        }
    }
#endif
    if (floor4 > 0 && !sScreenFloor4) {
        sUserScale4 = gsPendingScale4 ? gsPendingScale4 : gsScale4;
        sScreenFloor4 = floor4;
        if (sUserScale4 < floor4) {
            gsPendingScale4 = floor4;
        }
    } else if (floor4 <= 0 && sScreenFloor4) {
        sScreenFloor4 = 0;
        sScreenAside = 0;
        gsPendingScale4 = sUserScale4 != gsScale4 ? sUserScale4 : 0;
    }
}
/* The internal resolution, in quarter steps, that just fills the window's height (448 lines of the PS2's picture to
   the screen's pixels, rounded up), 2x to 4x: BT4's new select is sharp at it and draws nothing the screen cannot show.
   At 4x on a phone 1220 pixels high it drew 1792 lines (2048 x 1792) with the stage and the fighter in 3D: 29 fps,
   half speed; at 2.75x (1408 x 1232) the screen gets the same sharpness with half the pixels. */
int GsDraw_ScreenScaleNeeded4(void) {
    int ww = 0, wh = 0, need;
    if (sWindow == NULL || !SDL_GetWindowSizeInPixels(sWindow, &ww, &wh) || wh <= 0) {
        return 12;
    }
    if (ww < wh) { /* (a window still standing up: its long side is the one the game lies along) */
        wh = ww;
    }
    need = (wh * 4 + 447) / 448;
    return need < 8 ? 8 : need > 16 ? 16 : need;
}
/* The floor set now (0: none): BT4's new select takes one only when nobody else has (menu/port_charsel.c). */
int GsDraw_ScreenScaleFloorNow(void) {
    return sScreenFloor4;
}
void GsDraw_ScreenScaleCap(int cap4) {
    if (cap4 > 0 && !sScreenCap4) {
        sUserScale4 = gsPendingScale4 ? gsPendingScale4 : gsScale4;
        sScreenCap4 = cap4;
        if (sUserScale4 > cap4) {
            gsPendingScale4 = cap4;
        }
    } else if (cap4 <= 0 && sScreenCap4) {
        sScreenCap4 = 0;
        gsPendingScale4 = sUserScale4 != gsScale4 ? sUserScale4 : 0;
    }
}

int GsGpu_Init(void) {
    const char *api = getenv("BT3_GPU_API");
    GsBackend *sb;

    /* BT3_SCALE=1.5 and the like; the setting "scale4" in quarters, else the older whole "scale" */
    if (getenv("BT3_SCALE") != NULL) {
        gsScale4 = (int)(atof(getenv("BT3_SCALE")) * 4.0 + 0.5);
    } else {
        gsScale4 = Port_Setting("scale4", 0);
        if (gsScale4 <= 0) {
            gsScale4 = Port_Setting("scale", 2) * 4;
        }
    }
    gsScale4 = gsScale4 < 2 ? 2 : gsScale4 > 32 ? 32 : gsScale4;
    gsPendingScale4 = 0;
    gGsFastPostFx = getenv("BT3_FAST_POSTFX") != NULL ? atoi(getenv("BT3_FAST_POSTFX")) != 0 : Port_Setting("fast_postfx", 0) != 0;
    gGsDrs = getenv("BT3_DRS") != NULL ? atoi(getenv("BT3_DRS")) != 0 : Port_Setting("drs", 0) != 0;
    gGsUiNativeRes = getenv("BT3_UI_NATIVE") != NULL ? atoi(getenv("BT3_UI_NATIVE")) != 0 : Port_Setting("ui_native_res", 1) != 0;
    sDrsBaseScale4 = gsScale4;
    if (gGsDrs && sDrsBaseScale4 >= 4) {
        int minS4 = (sDrsBaseScale4 * 3 + 2) / 4;
        int savedStart = Port_Setting("dynamic_start", 0);
        if (minS4 < 3) minS4 = 3;
        if (savedStart >= minS4 && savedStart <= sDrsBaseScale4) {
            gsScale4 = savedStart;
            sDrsLastSaved = savedStart;
            fprintf(stderr, "bt3: drs: starting from remembered dynamic_start=%d (base %d)\n", savedStart, sDrsBaseScale4);
        }
    }
    gsVerts = malloc(MAX_VERTS * sizeof(Vtx));
    gsVuVerts = malloc(MAX_VU_VERTS * 48);
    gsVuIdx = malloc(MAX_VU_IDX * sizeof(uint32_t));
    gsVuUni = malloc(MAX_VU_UNIFORMS * sizeof(Vu0Uniform));
    gsDraws = malloc(MAX_DRAWS * sizeof(GsDraw));
    /* Saved choices fall back if unavailable; an explicit test/API request is strict. */
    if (api == NULL || strcmp(api, "auto") == 0) {
        int saved = Port_Setting("gpu_api", 0);
        sb = saved == 1 ? &sGlBackend : &sVulkanBackend;
#ifdef _WIN32
        if (saved == 2) { sb = &sDirect3D12Backend; }
        if (saved == 3 || saved == 4) {
            sb=&sDirect3D12Backend;Port_SettingSave("gpu_api",2);Port_SettingsWrite();
            fprintf(stderr,"bt4: retired DirectX preference migrated to DirectX 12\n");
        }
#endif
        api = NULL;
    } else if (strcmp(api, "vk") == 0 || strcmp(api, "vulkan") == 0) {
        sb = &sVulkanBackend;
    } else if (strcmp(api, "gl") == 0 || strcmp(api, "opengl") == 0) {
        sb = &sGlBackend;
#ifdef _WIN32
    } else if (strcmp(api, "dx9") == 0 || strcmp(api, "direct3d9") == 0) {
        sb = &sDirect3D12Backend; /* retired legacy request */
    } else if (strcmp(api, "dx11") == 0 || strcmp(api, "direct3d11") == 0) {
        sb = &sDirect3D12Backend; /* retired legacy request */
    } else if (strcmp(api, "dx12") == 0 || strcmp(api, "direct3d12") == 0) {
        sb = &sDirect3D12Backend;
#endif
    } else {
        fprintf(stderr, "bt3: unknown BT3_GPU_API=%s (try vulkan, gl, dx12 or auto)\n", api);
        return 0;
    }
    int qualityScale = gsScale4;
#ifdef _WIN32
    sPerformanceMode = sb == &sDirect3D9Backend && !getenv("BT4_DX9_QUALITY_TEST");
    if (sPerformanceMode) gsScale4 = 4;
#endif
#ifdef __ANDROID__
    /* Android: the setting "gpu_api" (1 = OpenGL ES 3.2, the OpenGL back end built for ES; else Vulkan) is written by the
       launcher, which picks OpenGL ES for Mali GPUs by itself unless the player chose; if the chosen one cannot start,
       the other is tried (api NULL) */
    fprintf(stderr, "bt3: renderer chosen: %s\n", sb == &sGlBackend ? "OpenGL ES" : "Vulkan");
#endif
    sBackend = sb;
    if (!sb->init()) {
        gsScale4 = qualityScale; sPerformanceMode = 0;
        sBackend = NULL;
        if (api != NULL) { return 0; }
        if (sb != &sVulkanBackend) {
            fprintf(stderr, "bt3: %s unavailable; trying Vulkan\n", sb->name);
            sb = &sVulkanBackend; sBackend = sb;
            if (sb->init()) { goto renderer_ready; }
        }
        if (sb == &sVulkanBackend) {
            /* Vulkan can fail ONCE and work a moment later (2026-11-21, the user's phone: a start-up right after the game was
               left, "vulkan unsupported!" in a millisecond; the next start was fine): the whole session then ran on OpenGL ES,
               at half the speed in the select and with its own faults. Skip retries when the failure is permanent (incompatible
               custom driver or core pipeline probe failure) so fallback to OpenGL ES is immediate. */
            extern int GsGpu_VulkanPermanentFailure(void);
            int tries;

            if (!GsGpu_VulkanPermanentFailure()) {
                for (tries = 1; tries <= 2; tries++) {
                    SDL_Delay(250);
                    sBackend = sb;
                    if (sb->init()) {
                        fprintf(stderr, "bt3: Vulkan started on try %d (after %d ms)\n", tries + 1, tries * 250);
                        goto renderer_ready;
                    }
                    sBackend = NULL;
                    if (GsGpu_VulkanPermanentFailure()) {
                        break;
                    }
                }
            }
        }
        fprintf(stderr, "bt3: Vulkan unavailable; trying OpenGL\n");
        sb = &sGlBackend; sBackend = sb;
        if (!sb->init()) { sBackend = NULL; return 0; }
    }
renderer_ready:
    { extern int Port_GameProfileEnglish(void);
      fprintf(stderr,"bt4: game profile=%s data=%s\n",Port_GameProfileEnglish()?"English":"Spanish",getenv("BT3_DATA")?getenv("BT3_DATA"):"gamedata"); }
    gsWhite = sb->whiteTex();
    gsFxOff = (unsigned)(getenv("BT3_FX_OFF") != NULL ? atoi(getenv("BT3_FX_OFF")) : Port_Setting("fx_off", 0)) & 255;
    gsGlowPercent = getenv("BT3_GLOW") != NULL ? atoi(getenv("BT3_GLOW")) : Port_Setting("glow", GLOW_DEFAULT);
    gsFilter = getenv("BT3_FILTER") != NULL ? atoi(getenv("BT3_FILTER")) : Port_Setting("filter", 0);
    gsFilter = gsFilter < 0 || gsFilter > 4 ? 0 : gsFilter;
    /* (one strength for both until 2026-10-21: a saved "glow" is the glare's too until it has its own) */
    gsGlarePercent = getenv("BT3_GLARE") != NULL ? atoi(getenv("BT3_GLARE")) : Port_Setting("glare", gsGlowPercent);
    gsSharpBlur = (getenv("BT3_SHARP_BLUR") != NULL ? atoi(getenv("BT3_SHARP_BLUR")) : Port_Setting("sharp_blur", 1)) != 0;
    MenuText_SetFontId(Port_Setting("menu_font_id", 0));
    MenuText_SetBattleFontId(Port_Setting("battle_font_id", 0));
    MenuText_SetSharedFontId(Port_Setting("text_font_id", 0));
    gGsAstcOn = getenv("BT3_ASTC") != NULL ? atoi(getenv("BT3_ASTC")) != 0 : Port_Setting("astc", 0) != 0;
#ifdef __ANDROID__
    gGsFragDepth = getenv("BT3_FRAG_DEPTH") != NULL ? atoi(getenv("BT3_FRAG_DEPTH")) != 0 : Port_Setting("frag_depth", 0) != 0;
#else
    gGsFragDepth = getenv("BT3_FRAG_DEPTH") != NULL ? atoi(getenv("BT3_FRAG_DEPTH")) != 0 : Port_Setting("frag_depth", 1) != 0;
#endif
    if (gGsFastPostFx || gGsDrs) {
        fprintf(stderr, "bt3: gpu passada 2: fast_postfx=%d drs=%d base_scale4=%d start_scale4=%d\n", gGsFastPostFx, gGsDrs, sDrsBaseScale4, gsScale4);
    }
    sTexPackOn = Port_Setting("texture_pack", 1) != 0;
    sSmooth2d = getenv("BT3_2D_SMOOTH") != NULL ? atoi(getenv("BT3_2D_SMOOTH")) != 0 : Port_Setting("smooth_2d", 1) != 0;
    if (sPerformanceMode) {
        extern int gsInterp, gsZeroFg; gsInterp = 0; gsZeroFg = 0;
        gsFxOff |= 1u | 2u | 32u; /* outline, glare, camera blur; keep attack effects */
        gsGlowPercent = 15; gsGlarePercent = 0; gsSharpBlur = 0;
        fprintf(stderr,"bt4: DX9 Performance: scale=1 outline=off glare=off camera-blur=off texture-pack=%s\n",sTexPackOn?"on":"off");
    }
    gPortMusicPercent = Port_Setting("music", 100);
    gPortSePercent = Port_Setting("effects", 100);

    sHudLayout = getenv("BT3_HUD") != NULL ? atoi(getenv("BT3_HUD")) : Port_Setting("hud_layout", 0);
    sHudLayout = sHudLayout < 0 || sHudLayout > 2 ? 0 : sHudLayout;
    gPortVoicePercent = Port_Setting("voices", gPortSePercent); /* (one slider before 0.1.30: what it was set to) */
    gPortStagePercent = Port_Setting("stage_sounds", gPortSePercent);
    TexPack_Init();
    return 1;
}

/* ---------------------------------------------------------------------------------- in-between pictures
 * The game computes 30 pictures a second (every loop waits for two vertical blanks). With BT3_INTERP=1 (setting
 * "interp") the renderer shows one more between each two: when the game has finished picture n, the list of n is
 * first replayed with the vertex programs' matrices (bones, pivots, the screen matrix: Vu0Uniform) half way from
 * those of n - 1, and the real n follows one vertical blank later (GsGpu_InterpFlush, from Port_VBlank). The
 * game itself is untouched: same simulation, same inputs, same online play. The cost is that picture n is seen
 * one vertical blank (16.7 ms) later than without.
 *
 * PROTOTYPE. Blended: what the vertex programs draw (fighters, stage, shadows, debris). Not blended: what the
 * game transforms itself (effects, HUD, 2D), which stays that of picture n. A draw of n is paired with the draw
 * of n - 1 at the same place in the list if it is the same kind of draw (signature below); a pair whose model
 * would jump far on screen (a camera cut, a teleport) is not blended, and when most are like that no in-between
 * picture is shown at all. */
int gsInterp = -1;
int gsZeroFg = -1;
int gsZeroFgProfile = 1; /* 0 Performance, 1 Balanced, 2 Quality */
extern int Port_TagBattleRenderActive(void);
static uint32_t sInterpBlkView[MAX_VU_UNIFORMS], sInterpPrevBlkView[MAX_VU_UNIFORMS]; /* the view each block is drawn in (a number made of its draws' scissor rectangle) */
static float sInterpPrevRep[MAX_VU_UNIFORMS][3];
static uint8_t sInterpFollow[MAX_VU_UNIFORMS]; /* the block is scenery that goes with the camera (the far backdrop) */
static double sInterpCamNow[3], sInterpCamWas[3]; /* where the camera stands, this picture and the previous one */
static double sInterpSceneWas[16];                /* the scenery's screen matrix of the previous picture */
static int sInterpHaveCam;
static uint32_t sInterpObject[MAX_VU_UNIFORMS],sInterpPrevObject[MAX_VU_UNIFORMS];
static uint16_t sInterpKind[MAX_VU_UNIFORMS], sInterpPrevKind[MAX_VU_UNIFORMS]; /* which vertex program and layer each block is drawn with */
static uint16_t sInterpBucket2[4096], sInterpChain2[MAX_VU_UNIFORMS];
static float sInterpCamMove; /* GS pixels the camera alone moved the scenery in view this tick (the middle value) */
static float sInterpRep[MAX_VU_UNIFORMS][3]; /* the first vertex of each block's mesh (model space) */
/* The camera's change of this picture (interp_build): previous clip position = sInterpD * this clip position, for
   anything that stands still in the world; and the numbers that turn GS pixels into that clip space. */
static float sInterpD[16], sInterpOffX, sInterpOffY, sInterpZMax;
static int sInterpHaveD;
static Vu0Uniform *sInterpPrev, *sInterpBlend;
static uint32_t *sInterpPrevSig, *sInterpSig;
static uint32_t sInterpPrevCount;
static int sInterpNext;  /* the tick's next picture still to be shown (2..sInterpSteps), 0 = none */
static int sInterpRepeat; /* the tick could not be blended (a camera cut): its pictures are its own, shown again */
static int sInterpSteps = 2;
static unsigned sInterpLastBlank;
static uint64_t sInterpTickNs = 33366700ull; /* how long the tick being shown lasts */
static unsigned gInterpTicks;
static uint64_t sInterpBlendShown, sInterpBlendTook; /* when the in-between picture was handed to the screen; how long replaying its list took */
static struct {
    uint32_t verts, vuVerts, vuIdx, vuUni, draws;
    int anchor;
    unsigned skipped, native;
    unsigned tdraws[MAX_TARGETS];
    int ovlCount, ovlOn, hudStart;
    uint32_t mergeFloor;
    uint32_t ovlFrom[GS_OVERLAY_MAX], ovlTo[GS_OVERLAY_MAX];
} sInterpSaved;
unsigned gInterpShown, gInterpSkipped; /* in-between pictures shown / left out since the start */
static unsigned gInterpCuts, gInterpStatic, gInterpNotMutual;
static unsigned gInterpFollowed, gInterpThrough; /* ticks left without in-between pictures because the camera's way crossed the scenery */
static unsigned gInterpPaired, gInterpUnpaired, gInterpCamera; /* blocks blended / without a partner / of those, moved by the camera's change (BT3_INTERP_LOG) */

/* Equal scissors do not identify a camera: scene, shadow and intermediate
   render targets can use that same rectangle with different projections.
   Mixing them makes a 60-FPS frame zoom/jump even while the native pose is
   paused. Keep model matching AND CPU-transformed effects in the same target. */
static uint32_t interp_target_role(const GsDraw *d) {
    if(d->target<0 || d->target>=gsTargetCount)return 0;
    /* The two alternating display buffers are the SAME camera. Physical
       buffer indices cannot be used as identities across game ticks. */
    uint32_t fbp=gsTargets[d->target].fbp;
    return gGsMainFbp>=0 && fbp==(uint32_t)gGsMainFbp ? 1u : fbp+2u;
}
#define INTERP_SCISSOR_ID(d) ((((uint32_t)(d)->scissor[0] * 73856093u) ^ ((uint32_t)(d)->scissor[1] * 19349663u) ^ ((uint32_t)(d)->scissor[2] * 83492791u) ^ ((uint32_t)(d)->scissor[3] * 2971215073u) ^ (interp_target_role(d) * 0x9E3779B9u)) | 1u)
/* What a uniform block draws, as a number that is the same in the next picture: the kind of each of its draws and
   the first vertices of each (they are in model space: the same mesh has the same numbers every frame, wherever it
   stands in the list; the stage's pieces come and go with what the camera sees, so the place in the list is no
   identity). */
static void interp_signatures(uint32_t *sig) {
    uint32_t n, k, j;

    memset(sig, 0, gsVuUniCount * sizeof(uint32_t));
    memset(sInterpObject,0,gsVuUniCount*sizeof(uint32_t));
    for (n = 0; n < gsDrawCount; n++) {
        const GsDraw *d = &gsDraws[n];
        if (d->vu != 0 && d->uniform >= 0 && (uint32_t)d->uniform < gsVuUniCount) {
            uint32_t h = d->count * 2654435761u ^ (uint32_t)d->vu << 28; /* (not its texture or pipeline: a layer's texture can change every frame) */
            if (sig[d->uniform] == 0 && d->count != 0 && gsVuIdx[d->first] < gsVuVertCount) {
                memcpy(sInterpRep[d->uniform], &gsVuVerts[gsVuIdx[d->first] * 12], 3 * sizeof(float)); /* a point of the mesh */
            }
            for (k = 0; k < 4 && k < d->count; k++) {
                uint32_t v = gsVuIdx[d->first + k];
                if (v < gsVuVertCount) {
                    const uint32_t *w = (const uint32_t *)&gsVuVerts[v * 12];
                    for (j = 0; j < 12; j++) {
                        h = (h ^ w[j]) * 16777619u;
                    }
                }
            }
            sig[d->uniform] = (sig[d->uniform] * 31u + h) | 1u;
            sInterpObject[d->uniform]=d->object;
            sInterpKind[d->uniform] = (uint16_t)(d->vu * 64 + ((int)gsVuUni[d->uniform].misc[3] & 63));
            sInterpBlkView[d->uniform] = INTERP_SCISSOR_ID(d);
            if (d->vu == 3) {
                /* The ground under a fighter that carries its shadow (vertex program 6): its vertices are the piece
                   of ground the fighter stands over, new numbers every picture, so the vertices are no identity.
                   All of them count as the same kind; which fighter's it is, the nearest matrices decide. */
                sig[d->uniform] = 0x53484457u;
            }
        }
    }
}

/* Where the model's pivot lands on the GS screen (pixels), 0 if behind the eye. */
static int interp_screen_pos(const Vu0Uniform *u, float *x, float *y) {
    float p[4], s[4];
    int i;

    for (i = 0; i < 4; i++) { /* boneA * (0 - pivotA, 1) */
        p[i] = -(u->boneA[i] * u->pivotA[0] + u->boneA[4 + i] * u->pivotA[1] + u->boneA[8 + i] * u->pivotA[2]) + u->boneA[12 + i];
    }
    for (i = 0; i < 4; i++) {
        s[i] = u->screen[i] * p[0] + u->screen[4 + i] * p[1] + u->screen[8 + i] * p[2] + u->screen[12 + i];
    }
    if (!(s[3] > 0.0001f) && !(s[3] < -0.0001f)) {
        return 0;
    }
    *x = s[0] / s[3];
    *y = s[1] / s[3];
    return s[3] > 0.0f ? 1 : -1;
}

/* The camera's change, the part for the picture being built, applied to a screen matrix: in double precision. */
static void interp_camera_screen(const float *screen, float *o);

/* 4x4 matrices as the uniform block has them (columns). */
static void interp_mul(const float *a, const float *b, float *o) {
    int c, r;

    for (c = 0; c < 4; c++) {
        for (r = 0; r < 4; r++) {
            o[c * 4 + r] = a[r] * b[c * 4] + a[4 + r] * b[c * 4 + 1] + a[8 + r] * b[c * 4 + 2] + a[12 + r] * b[c * 4 + 3];
        }
    }
}

static int interp_inverse(const float *m, float *o) {
    double a[4][8];
    int i, j, k;

    for (i = 0; i < 4; i++) {
        for (j = 0; j < 4; j++) {
            a[i][j] = m[j * 4 + i];
            a[i][4 + j] = i == j;
        }
    }
    for (i = 0; i < 4; i++) {
        int piv = i;
        double d;
        for (k = i + 1; k < 4; k++) {
            if (fabs(a[k][i]) > fabs(a[piv][i])) { piv = k; }
        }
        if (fabs(a[piv][i]) < 1e-12) {
            return 0;
        }
        if (piv != i) {
            for (j = 0; j < 8; j++) { double x = a[i][j]; a[i][j] = a[piv][j]; a[piv][j] = x; }
        }
        d = a[i][i];
        for (j = 0; j < 8; j++) { a[i][j] /= d; }
        for (k = 0; k < 4; k++) {
            if (k != i) {
                d = a[k][i];
                for (j = 0; j < 8; j++) { a[k][j] -= d * a[i][j]; }
            }
        }
    }
    for (i = 0; i < 4; i++) {
        for (j = 0; j < 4; j++) {
            o[j * 4 + i] = (float)a[i][4 + j];
        }
    }
    return 1;
}

/* Fills sInterpBlend for the frame just recorded; 0 = no in-between picture for this one.
   Each block of this picture is paired with the block of the previous picture that draws the same mesh; of several
   that do (a piece of scenery used more than once) the one whose matrices are nearest. */
static uint16_t sInterpBucket[4096];
static uint16_t sInterpChain[MAX_VU_UNIFORMS];
static uint8_t sInterpUsed[MAX_VU_UNIFORMS];
static int16_t sInterpPair[MAX_VU_UNIFORMS]; /* the previous picture's block each of this picture's was paired with, -1 none */

/* A point of the block's mesh (model space) in clip space: screen matrix * bone * (point - pivot). (A real point of
   the mesh, not the pivot or the origin: for scenery and for the sky's dome those can be beside or behind the eye,
   where a position on the screen means nothing.) */
static void interp_clip_pos(const Vu0Uniform *u, const float *v, float *s) {
    float p[4], m[3];
    int i;

    for (i = 0; i < 3; i++) {
        m[i] = v[i] - u->pivotA[i];
    }
    for (i = 0; i < 4; i++) {
        p[i] = u->boneA[i] * m[0] + u->boneA[4 + i] * m[1] + u->boneA[8 + i] * m[2] + u->boneA[12 + i];
    }
    for (i = 0; i < 4; i++) {
        s[i] = u->screen[i] * p[0] + u->screen[4 + i] * p[1] + u->screen[8 + i] * p[2] + u->screen[12 + i];
    }
}

#include "gs_camera_interp.h"
static double sInterpSceneNow[16];

static double sInterpDd[16], sInterpDtD[16]; /* the camera's change, and the part of it used for the picture being built, in double precision */
static float sInterpDt[16]; /* the camera's change over the part of the tick still to come at the picture being built */
static int sInterpHaveDt;

static int interp_inverse_d(const double *m, double *o) {
    double a[4][8];
    int i, j, k;

    for (i = 0; i < 4; i++) {
        for (j = 0; j < 4; j++) {
            a[i][j] = m[j * 4 + i];
            a[i][4 + j] = i == j;
        }
    }
    for (i = 0; i < 4; i++) {
        int piv = i;
        double d;
        for (k = i + 1; k < 4; k++) {
            if (fabs(a[k][i]) > fabs(a[piv][i])) { piv = k; }
        }
        if (fabs(a[piv][i]) < 1e-300) {
            return 0;
        }
        if (piv != i) {
            for (j = 0; j < 8; j++) { double x = a[i][j]; a[i][j] = a[piv][j]; a[piv][j] = x; }
        }
        d = a[i][i];
        for (j = 0; j < 8; j++) { a[i][j] /= d; }
        for (k = 0; k < 4; k++) {
            if (k != i) {
                d = a[k][i];
                for (j = 0; j < 8; j++) { a[k][j] -= d * a[i][j]; }
            }
        }
    }
    for (i = 0; i < 4; i++) {
        for (j = 0; j < 4; j++) {
            o[j * 4 + i] = a[i][4 + j];
        }
    }
    return 1;
}

static void interp_mul_d(const double *a, const double *b, double *o) {
    int c, r;

    for (c = 0; c < 4; c++) {
        for (r = 0; r < 4; r++) {
            o[c * 4 + r] = a[r] * b[c * 4] + a[4 + r] * b[c * 4 + 1] + a[8 + r] * b[c * 4 + 2] + a[12 + r] * b[c * 4 + 3];
        }
    }
}

static void interp_camera_screen(const float *screen, float *o) {
    double sc[16], r[16];
    int k;

    for (k = 0; k < 16; k++) {
        sc[k] = screen[k];
    }
    interp_mul_d(sInterpDtD, sc, r);
    for (k = 0; k < 16; k++) {
        o[k] = (float)r[k];
    }
}

/* Where the camera of a screen matrix stands in the world: the one point that it sends to "at the eye" (no x, no y,
   no w). 0 = it cannot be said. */
static int interp_camera_centre(const double *screen, double *c) {
    double inv[16];

    if (!interp_inverse_d(screen, inv) || fabs(inv[11]) < 1e-300) {
        return 0;
    }
    c[0] = inv[8] / inv[11];
    c[1] = inv[9] / inv[11];
    c[2] = inv[10] / inv[11];
    return c[0] == c[0] && c[1] == c[1] && c[2] == c[2];
}

/* A bone half way: the average of the two matrices, with each axis given back its length (the average of two
   directions is shorter than either), and, for a bone that holds the place as seen from the camera, the place
   moved around the camera and not through the chord. */
static void interp_bone(const float *p, const float *c, float t, int around, float *o) {
    int col, k;

    for (k = 0; k < 16; k++) {
        o[k] = p[k] + (c[k] - p[k]) * t;
    }
    for (col = 0; col < (around ? 4 : 3); col++) {
        const float *a = &p[col * 4], *b = &c[col * 4];
        float *m = &o[col * 4];
        float la = sqrtf(a[0] * a[0] + a[1] * a[1] + a[2] * a[2]), lb = sqrtf(b[0] * b[0] + b[1] * b[1] + b[2] * b[2]);
        float lm = sqrtf(m[0] * m[0] + m[1] * m[1] + m[2] * m[2]), want = la + (lb - la) * t;
        if (lm > 1e-12f && la > 1e-12f && lb > 1e-12f && lm > 0.3f * want) {
            float f = want / lm;
            m[0] *= f;
            m[1] *= f;
            m[2] *= f;
        }
    }
}

/* (of the view being worked on: interp_build_view) */
static uint32_t jumped, nscreens;
static float D[16];
static const float *screens[16];
static int agreed, bonesInView;
static uint32_t sInterpView; /* the view being worked on: the scissor id of its draws */
static int sInterpWasCut;
#define INTERP_CUT 300.0f /* GS pixels the scenery may move in a tick by the camera alone; more is a cut */

static int interp_build_view(float t, int first) {
    uint32_t i, paired = 0;
    float inv[16], chk[16];

    if (!first) {
        goto blend; /* (who goes with whom and how the camera moved was worked out for the tick's first picture) */
    }
    jumped = 0;
    agreed = 0;
    memset(sInterpBucket, 0xFF, sizeof(sInterpBucket));
    memset(sInterpUsed, 0, sInterpPrevCount);
    for (i = sInterpPrevCount; i-- > 0;) { /* (backwards: each chain lists its blocks in the order of the list) */
        uint32_t b = sInterpPrevSig[i] * 2654435761u >> 20;
        sInterpChain[i] = sInterpBucket[b];
        sInterpBucket[b] = (uint16_t)i;
    }
    /* 1. Each block's partner: the block of the previous picture that draws the same mesh. */
    for (i = 0; i < gsVuUniCount; i++) {
        if (sInterpBlkView[i] != sInterpView) { continue; } /* (one view at a time) */
        const Vu0Uniform *c = &gsVuUni[i];
        const float *cf = (const float *)c;
        float bestDist = 0.0f, bestDist2 = 0.0f;
        int k, best = -1;
        uint16_t j;

        sInterpBlend[i] = *c;
        sInterpPair[i] = -1;
        if (sInterpSig[i] == 0) {
            continue;
        }
        for (j = sInterpBucket[sInterpSig[i] * 2654435761u >> 20]; j != 0xFFFF; j = sInterpChain[j]) {
            /* (a shadow's strips are several blocks with one fighter's matrices, and their number changes with
               the ground: each takes the nearest of the previous picture, used before or not) */
            if (sInterpPrevSig[j] == sInterpSig[i] && sInterpPrevBlkView[j] == sInterpView && sInterpPrevObject[j]==sInterpObject[i] && (!sInterpUsed[j] || sInterpSig[i] == 0x53484457u)) {
                /* Nearest first by where the mesh stands (bones and pivots), and only among equals by the screen
                   matrix. One sum over both let the camera decide: the sky is the same slice of a dome many times
                   over, and while the camera turned, the slice NEXT to a slice had the nearer screen matrix. */
                const float *pf = (const float *)&sInterpPrev[j];
                float dist = 0.0f, dist2 = 0.0f;
                for (k = 0; k < 40; k++) { /* bones, pivots */
                    dist += fabsf(pf[k] - cf[k]);
                }
                for (k = 40; k < 56; k++) { /* screen matrix */
                    dist2 += fabsf(pf[k] - cf[k]);
                }
                if (best < 0 || dist < bestDist || (dist == bestDist && dist2 < bestDist2)) {
                    best = j;
                    bestDist = dist;
                    bestDist2 = dist2;
                }
            }
        }
        if (best >= 0) {
            sInterpUsed[best] = 1;
            sInterpPair[i] = (int16_t)best;
        }
    }
    /* 1b. A second chance for a block without a partner. What a piece of scenery draws changes with what the camera
       sees of it (its strips are culled one by one), and then its vertices do not name it. Where it stands does: the
       block of the previous picture with the same program, layer and the very same bones is the same piece, or one
       that stands exactly like it, which blends to the same thing. For what stands nearly as before (the dome of
       the sky follows the camera) the nearest such block. (Left without partners, the backdrop was placed by the
       camera's change, which does not fit what follows the camera: it slid aside and the cleared picture showed
       through as a grey veil.) */
    {
        memset(sInterpBucket2, 0xFF, sizeof(sInterpBucket2));
        for (i = sInterpPrevCount; i-- > 0;) {
            const uint32_t *w = (const uint32_t *)sInterpPrev[i].boneA;
            uint32_t h = sInterpPrevKind[i], k2;
            for (k2 = 0; k2 < 40; k2++) {
                h = (h ^ w[k2]) * 16777619u;
            }
            h = h * 2654435761u >> 20;
            sInterpChain2[i] = sInterpBucket2[h];
            sInterpBucket2[h] = (uint16_t)i;
        }
        for (i = 0; i < gsVuUniCount; i++) {
        if (sInterpBlkView[i] != sInterpView) { continue; } /* (one view at a time) */
            const Vu0Uniform *c = &gsVuUni[i];
            const uint32_t *w = (const uint32_t *)c->boneA;
            const float *cf = (const float *)c;
            uint32_t h = sInterpKind[i], k2, j2;
            uint16_t j;
            float bestDist = 0.0f, mag = 0.0f;
            int best = -1;

            /* (not the scenery's program: it has no bones, so "stands the same" says nothing there; see 1c) */
            if (sInterpPair[i] >= 0 || sInterpSig[i] == 0 || sInterpSig[i] == 0x53484457u || (sInterpKind[i] >> 6) == 2) {
                continue;
            }
            for (k2 = 0; k2 < 40; k2++) {
                h = (h ^ w[k2]) * 16777619u;
            }
            for (j = sInterpBucket2[h * 2654435761u >> 20]; j != 0xFFFF; j = sInterpChain2[j]) {
                if (sInterpPrevKind[j] == sInterpKind[i] && sInterpPrevBlkView[j] == sInterpView && sInterpPrevObject[j]==sInterpObject[i] && memcmp(sInterpPrev[j].boneA, c->boneA, 40 * sizeof(float)) == 0) {
                    best = j;
                    break;
                }
            }
            if (best < 0) {
                for (k2 = 0; k2 < 40; k2++) {
                    mag += fabsf(cf[k2]);
                }
                for (j2 = 0; j2 < sInterpPrevCount; j2++) {
                    const float *pf = (const float *)&sInterpPrev[j2];
                    float dist = 0.0f;
                    if (sInterpUsed[j2] || sInterpPrevKind[j2] != sInterpKind[i] || sInterpPrevBlkView[j2] != sInterpView || sInterpPrevObject[j2]!=sInterpObject[i]) {
                        continue;
                    }
                    for (k2 = 0; k2 < 40 && dist <= mag * 0.05f; k2++) {
                        dist += fabsf(pf[k2] - cf[k2]);
                    }
                    if (dist <= mag * 0.05f && (best < 0 || dist < bestDist)) {
                        best = (int)j2;
                        bestDist = dist;
                    }
                }
            }
            if (first && best < 0 && i < 14 && getenv("BT3_INTERP_JUMPS") != NULL && (int)gGsFrame == atoi(getenv("BT3_INTERP_JUMPS"))) {
                float nd = 1e30f; int nj = -1, same = 0;
                for (j2 = 0; j2 < sInterpPrevCount; j2++) {
                    const float *pf = (const float *)&sInterpPrev[j2]; float dist = 0.0f;
                    if (sInterpPrevKind[j2] != sInterpKind[i]) { continue; }
                    same++;
                    for (k2 = 0; k2 < 40; k2++) { dist += fabsf(pf[k2] - cf[k2]); }
                    if (dist < nd) { nd = dist; nj = (int)j2; }
                }
                fprintf(stderr, "no partner for block %u: kind %u, %d of that kind before, nearest %d at distance %.3f (size %.3f), used %d; bone row3 %.2f %.2f %.2f; before %.2f %.2f %.2f\n", i, sInterpKind[i], same, nj, nd, mag,
                        nj >= 0 ? sInterpUsed[nj] : -1, c->boneA[12], c->boneA[13], c->boneA[14], nj >= 0 ? sInterpPrev[nj].boneA[12] : 0.0f, nj >= 0 ? sInterpPrev[nj].boneA[13] : 0.0f, nj >= 0 ? sInterpPrev[nj].boneA[14] : 0.0f);
            }
            if (best >= 0) {
                sInterpUsed[best] = 1;
                sInterpPair[i] = (int16_t)best;
            }
        }
    }
    /* 2. The camera's change. For an object standing still, screen matrix = camera * model, so (previous screen) =
       D * (this screen) with one D for all of them: D = previous * inverse(this) of any still object (a pair whose
       bones did not change). Taken from one such pair and accepted when another agrees; a few are tried. */
    {
        int tries = 0;
        uint32_t a, b;

        for (a = 0; a < gsVuUniCount && !agreed && tries < 8; a++) {
        if (sInterpBlkView[a] != sInterpView) { continue; } /* (one view at a time) */
            const Vu0Uniform *c = &gsVuUni[a], *q;
            if (sInterpPair[a] < 0) {
                continue;
            }
            q = &sInterpPrev[sInterpPair[a]];
            if (memcmp(c->boneA, q->boneA, 40 * sizeof(float)) != 0 || !interp_inverse(c->screen, inv)) {
                continue;
            }
            interp_mul(q->screen, inv, D);
            tries++;
            for (b = a + 1; b < gsVuUniCount; b++) {
        if (sInterpBlkView[b] != sInterpView) { continue; } /* (one view at a time) */
                const Vu0Uniform *c2 = &gsVuUni[b], *q2;
                float err = 0.0f, mag = 0.0f;
                int k;
                if (sInterpPair[b] < 0) {
                    continue;
                }
                q2 = &sInterpPrev[sInterpPair[b]];
                if (memcmp(c2->boneA, q2->boneA, 40 * sizeof(float)) != 0) {
                    continue;
                }
                interp_mul(D, c2->screen, chk);
                for (k = 0; k < 16; k++) {
                    err += fabsf(chk[k] - q2->screen[k]);
                    mag += fabsf(q2->screen[k]);
                }
                if (err <= mag * 0.002f) {
                    agreed = 1;
                    {
                        /* The same once more in double precision, and that is the one used. A screen matrix is badly
                           conditioned (a projection), and its inverse in single precision is good to a part in a
                           thousand at best: enough to tell that two pieces share a camera, not enough to draw with.
                           (Scenery placed with it had corners near the eye on the wrong side of it: sheets over the
                           whole screen, a grey veil.) */
                        double sc[16], sp[16], si[16], dd[16];
                        int k3;
                        for (k3 = 0; k3 < 16; k3++) {
                            sc[k3] = c->screen[k3];
                            sp[k3] = q->screen[k3];
                        }
                        memcpy(sInterpSceneWas, sp, sizeof(sp));
                        memcpy(sInterpSceneNow, sc, sizeof(sc));
                        sInterpHaveCam = interp_camera_centre(sc, sInterpCamNow) && interp_camera_centre(sp, sInterpCamWas);
                        if (interp_inverse_d(sc, si)) {
                            interp_mul_d(sp, si, dd);
                            for (k3 = 0; k3 < 16; k3++) {
                                sInterpDd[k3] = dd[k3];
                                D[k3] = (float)dd[k3];
                            }
                        } else {
                            for (k3 = 0; k3 < 16; k3++) {
                                sInterpDd[k3] = D[k3];
                            }
                        }
                    }
                    memcpy(sInterpD, D, sizeof(D));
                    sInterpOffX = c->misc[0];
                    sInterpOffY = c->misc[1];
                    sInterpZMax = c->misc[2];
                }
                break; /* (one witness per candidate) */
            }
        }
        sInterpHaveD = agreed && sInterpZMax > 0.0f;
    }
    /* 2b. Scenery that goes with the camera. The far backdrop is drawn with the scenery's own screen matrix, but its
       vertices are made anew in every picture, around where the camera stands: it has no partner by its vertices,
       and the camera's change, which is right for what stands still, moves it out from around the camera (the
       camera looked at it from outside: a dark sheet over the whole picture, seen whenever it was "placed by the
       camera"). It is known by this: the previous picture has a block of the same kind whose first vertex is this
       one's, less the way the camera went. */
    memset(sInterpFollow, 0, gsVuUniCount);
    if (agreed && sInterpHaveCam) {
        float d[3], dl;
        d[0] = (float)(sInterpCamNow[0] - sInterpCamWas[0]);
        d[1] = (float)(sInterpCamNow[1] - sInterpCamWas[1]);
        d[2] = (float)(sInterpCamNow[2] - sInterpCamWas[2]);
        dl = fabsf(d[0]) + fabsf(d[1]) + fabsf(d[2]);
        for (i = 0; i < gsVuUniCount && dl > 1e-4f; i++) {
        if (sInterpBlkView[i] != sInterpView) { continue; } /* (one view at a time) */
            uint32_t j2;
            const float *r = sInterpRep[i];
            if (sInterpPair[i] >= 0 || sInterpSig[i] == 0 || (sInterpKind[i] >> 6) != 2) {
                continue;
            }
            if (i < 30 && getenv("BT3_INTERP_JUMPS") != NULL && (int)gGsFrame == atoi(getenv("BT3_INTERP_JUMPS"))) {
                float be = 1e30f; int bj = -1, cand = 0;
                for (j2 = 0; j2 < sInterpPrevCount; j2++) {
                    const float *q = sInterpPrevRep[j2]; float e;
                    if (sInterpPrevKind[j2] != sInterpKind[i]) { continue; }
                    cand += !sInterpUsed[j2];
                    e = fabsf(r[0] - q[0] - d[0]) + fabsf(r[1] - q[1] - d[1]) + fabsf(r[2] - q[2] - d[2]);
                    if (e < be) { be = e; bj = (int)j2; }
                }
                fprintf(stderr, "follow? block %u first vertex %.3f %.3f %.3f; camera went %.4f %.4f %.4f; %d free blocks of the kind before; nearest (any) %d off by %.4f, its vertex %.3f %.3f %.3f, used %d\n", i, r[0], r[1], r[2], d[0], d[1], d[2], cand, bj, be,
                        bj >= 0 ? sInterpPrevRep[bj][0] : 0.0f, bj >= 0 ? sInterpPrevRep[bj][1] : 0.0f, bj >= 0 ? sInterpPrevRep[bj][2] : 0.0f, bj >= 0 ? sInterpUsed[bj] : -1);
            }
            for (j2 = 0; j2 < sInterpPrevCount; j2++) {
                const float *q = sInterpPrevRep[j2];
                float e;
                if (sInterpUsed[j2] || sInterpPrevKind[j2] != sInterpKind[i] || sInterpPrevBlkView[j2] != sInterpView || sInterpPrevObject[j2]!=sInterpObject[i]) {
                    continue;
                }
                e = fabsf(r[0] - q[0] - d[0]) + fabsf(r[1] - q[1] - d[1]) + fabsf(r[2] - q[2] - d[2]);
                if (e < 0.02f * dl + 1e-3f * (fabsf(r[0]) + fabsf(r[1]) + fabsf(r[2])) && e < 0.5f * dl) {
                    sInterpFollow[i] = 1;
                    break;
                }
            }
        }
    }
    /* 3. What moved too far to be the same thing a tick later. With the camera's change known, "far" is measured
       after taking the camera out: where the block's pivot would have been if only the camera had moved, against
       where its partner really was. (Measured on the screen as it is, a fast turn of the camera made everything
       "jump": nothing was blended while spinning, which showed as hitches and as things out of step.) A camera that
       itself moved the scenery by most of the screen is a cut: no in-between pictures for this tick. */
    {
        uint32_t still = 0, far = 0, nmove = 0, movN = 0, movBig = 0;
        static float move[256];
        float cam = 0.0f;

        /* how far the camera alone moved the scenery on the screen, typically: the middle of what the still blocks
           in view moved */
        for (i = 0; agreed && i < gsVuUniCount && nmove < 256; i++) {
        if (sInterpBlkView[i] != sInterpView) { continue; } /* (one view at a time) */
            const Vu0Uniform *c = &gsVuUni[i], *q;
            float sc[4], sp[4];
            if (sInterpPair[i] < 0) {
                continue;
            }
            q = &sInterpPrev[sInterpPair[i]];
            if (memcmp(c->boneA, q->boneA, 40 * sizeof(float)) != 0) {
                continue;
            }
            interp_clip_pos(c, sInterpRep[i], sc);
            interp_clip_pos(q, sInterpRep[i], sp);
            if (sc[3] > 1.0f && sp[3] > 1.0f && fabsf(sc[0] / sc[3]) < 4096.0f && fabsf(sc[1] / sc[3]) < 4096.0f) {
                float dx = fabsf(sc[0] / sc[3] - sp[0] / sp[3]), dy = fabsf(sc[1] / sc[3] - sp[1] / sp[3]);
                move[nmove++] = dx > dy ? dx : dy;
            }
        }
        /* The same from the scenery's own vertices: a few hundred of them, those in view now, and where the camera's
           change says they were. (The first vertex of each piece, as above, is seldom in view: with nothing to go
           by, the fighters were asked whether a tick is a cut, and one that dashed past the camera said yes.) */
        if (agreed) {
            uint32_t n2, total = 0, stepV;
            for (n2 = 0; n2 < gsDrawCount; n2++) {
                total += gsDraws[n2].vu == 2 && gsDraws[n2].uniform >= 0 && (uint32_t)gsDraws[n2].uniform < gsVuUniCount && sInterpBlkView[gsDraws[n2].uniform] == sInterpView ? gsDraws[n2].count : 0;
            }
            stepV = total / 400 ? total / 400 : 1;
            nmove = 0;
            for (n2 = 0; n2 < gsDrawCount; n2++) {
                const GsDraw *d = &gsDraws[n2];
                const Vu0Uniform *c;
                uint32_t k2;
                if (d->vu != 2 || d->uniform < 0 || (uint32_t)d->uniform >= gsVuUniCount || sInterpBlkView[d->uniform] != sInterpView) {
                    continue;
                }
                c = &gsVuUni[d->uniform];
                for (k2 = (n2 * 7) % stepV; k2 < d->count; k2 += stepV) {
                    const float *v = &gsVuVerts[gsVuIdx[d->first + k2] * 12];
                    float sc[4], sp[4], x, y;
                    int k3;
                    for (k3 = 0; k3 < 4; k3++) {
                        sc[k3] = c->screen[k3] * v[0] + c->screen[4 + k3] * v[1] + c->screen[8 + k3] * v[2] + c->screen[12 + k3];
                    }
                    if (!(sc[3] > 1.0f)) {
                        continue;
                    }
                    x = sc[0] / sc[3] - c->misc[0];
                    y = sc[1] / sc[3] - c->misc[1];
                    if (x < 0.0f || x > 640.0f || y < 0.0f || y > 448.0f) {
                        continue;
                    }
                    for (k3 = 0; k3 < 4; k3++) {
                        sp[k3] = D[k3] * sc[0] + D[4 + k3] * sc[1] + D[8 + k3] * sc[2] + D[12 + k3] * sc[3];
                    }
                    still++;
                    if (!(sp[3] > 1.0f)) {
                        far++;
                    } else {
                        float dx = fabsf(sc[0] / sc[3] - sp[0] / sp[3]), dy = fabsf(sc[1] / sc[3] - sp[1] / sp[3]);
                        far += dx > INTERP_CUT || dy > INTERP_CUT;
                        if (nmove < 256) {
                            move[nmove++] = dx > dy ? dx : dy;
                        }
                    }
                }
            }
        }
        if (nmove != 0) {
            uint32_t a2, b2;
            for (a2 = 1; a2 < nmove; a2++) { /* (insertion sort: at most 256) */
                float v = move[a2];
                for (b2 = a2; b2 > 0 && move[b2 - 1] > v; b2--) { move[b2] = move[b2 - 1]; }
                move[b2] = v;
            }
            cam = move[nmove / 2];
        }
        sInterpCamMove = cam;

        for (i = 0; i < gsVuUniCount; i++) {
        if (sInterpBlkView[i] != sInterpView) { continue; } /* (one view at a time) */
            const Vu0Uniform *c = &gsVuUni[i], *q;
            float sc[4], sp[4], pr[4];
            int k, bad = 0;

            if (sInterpPair[i] < 0) {
                continue;
            }
            q = &sInterpPrev[sInterpPair[i]];
            interp_clip_pos(c, sInterpRep[i], sc);
            interp_clip_pos(q, sInterpRep[i], sp);
            /* (The camera's change D cannot be applied to a fighter's position: the fighters are drawn through
               another projection than the scenery, and D is in the scenery's. Tried: it put them far away.) What
               moves on its own is judged on the screen as it is, with room for what the camera does to the picture:
               a fighter the camera swings past moves as far as the scenery behind it. */
            memcpy(pr, sc, sizeof(pr));
            (void)k;
            if (memcmp(c->boneA, q->boneA, 40 * sizeof(float)) == 0) {
                /* It stands where it stood: it did not jump, whatever the numbers say (the origin of a piece of
                   scenery can be anywhere, also beside or behind the eye, where a position on the screen is a
                   quotient of two small numbers). Those in view now tell how far the camera moved the scenery: one
                   that was behind the eye a tick ago, or most of a screen away, speaks for a cut. */

            } else if (sInterpSig[i] != 0x53484457u && c->misc[3] <= 1.0f && sc[3] > 1.0f) {
                /* a part of a fighter: did it go far, or to quite another distance? */
                movN++;
                movBig += !(sp[3] > 1.0f) || fabsf(sc[0] / sc[3] - sp[0] / sp[3]) > 160.0f || fabsf(sc[1] / sc[3] - sp[1] / sp[3]) > 120.0f || sc[3] > sp[3] * 1.7f || sp[3] > sc[3] * 1.7f;
            }
            if (memcmp(c->boneA, q->boneA, 40 * sizeof(float)) == 0) {
            } else if (sp[3] > 1.0f && pr[3] > 1.0f && sc[3] > 1.0f && sInterpSig[i] != 0x53484457u) {
                /* (a point behind the eye in either picture is not judged: what is there is not seen) */
                /* Most of the screen in one tick. (It was a third of it: a fighter close to the camera that dashes
                   off moves further than that, was taken for a jump with all its parts, and, being half of all
                   blocks, made the whole tick go without in-between pictures: a hitch of everything at each such
                   moment. A short teleport is now blended, as one picture half way.) */
                bad = fabsf(sp[0] / sp[3] - pr[0] / pr[3]) > 350.0f + 1.5f * cam || fabsf(sp[1] / sp[3] - pr[1] / pr[3]) > 300.0f + 1.5f * cam;
            }
            if (bad && first && getenv("BT3_INTERP_JUMPS") != NULL && (int)gGsFrame == atoi(getenv("BT3_INTERP_JUMPS"))) {
                fprintf(stderr, "jump block %u layer %.0f now %.0f,%.0f w %.1f; was %.0f,%.0f w %.1f; by the camera alone %.0f,%.0f w %.1f; pivot %.1f %.1f %.1f point %.1f %.1f %.1f\n", i, c->misc[3],
                        sc[0] / sc[3], sc[1] / sc[3], sc[3], sp[0] / sp[3], sp[1] / sp[3], sp[3], pr[0] / pr[3], pr[1] / pr[3], pr[3], c->pivotA[0], c->pivotA[1], c->pivotA[2],
                        sInterpRep[i][0], sInterpRep[i][1], sInterpRep[i][2]);
            }
            if (bad) {
                sInterpPair[i] = -1;
                jumped++;
            }
        }
        /* A cut: the scenery in view says so; where there is none to ask (a transformation's or an ultimate's own
           scenes before a backdrop), the fighters do. (With scenery in view the fighters are not asked: one that
           dashes past the camera goes far and to another distance in one tick, and that is no cut.) */
        if (getenv("BT3_INTERP_CUTLOG") != NULL) {
            fprintf(stderr, "cut? frame %u: agreed %d, still in view %u, far %u, camera move %.0f; fighter parts %u, big %u; blocks %u, paired %u\n", gGsFrame, agreed, still, far, cam, movN, movBig, gsVuUniCount,
                    (unsigned)0);
        }
        /* (also: the scenery as a whole went by more than a third of the screen, which no turn of the camera does
           in a thirtieth of a second, the pieces in view or not; and nearly every part of the fighters went far
           while the scenery is no witness or moved a good deal too: the shots of a transformation or an ultimate
           with a little scenery in a corner) */
        if ((still >= 8 ? far * 2 > still || cam > 250.0f : movN >= 6 && movBig * 2 > movN) ||
            (movN >= 6 && movBig * 10 >= movN * 9 && cam > 120.0f)) {
            gInterpCuts++;
            sInterpWasCut = 1;
            return 0;
        }
    }
    /* Do the bones of what moves hold places as seen from the camera (the fighters' do: their screen matrix is the
       same in every picture, the camera is in their bones)? Then a place half way is taken around the camera. */
    bonesInView = 0;
    {
        uint32_t same = 0, other = 0;
        for (i = 0; agreed && i < gsVuUniCount; i++) {
        if (sInterpBlkView[i] != sInterpView) { continue; } /* (one view at a time) */
            const Vu0Uniform *c = &gsVuUni[i], *q;
            if (sInterpPair[i] < 0 || sInterpSig[i] == 0x53484457u || c->misc[3] > 1.0f) {
                continue;
            }
            q = &sInterpPrev[sInterpPair[i]];
            if (memcmp(c->boneA, q->boneA, 16 * sizeof(float)) != 0) {
                if (memcmp(c->screen, q->screen, 64) == 0) { same++; } else { other++; }
            }
        }
        bonesInView = same > 8 && same > other * 4 && sInterpCamMove > 0.5f;
    }
    /* The screen matrices the standing scenery is drawn with (a stage uses one or a few for all its pieces): what
       the camera's change may be applied to. */
    nscreens = 0;
    for (i = 0; agreed && i < gsVuUniCount && nscreens < 16; i++) {
        if (sInterpBlkView[i] != sInterpView) { continue; } /* (one view at a time) */
        const Vu0Uniform *c = &gsVuUni[i];
        uint32_t k2;
        if (sInterpPair[i] < 0 || memcmp(c->boneA, sInterpPrev[sInterpPair[i]].boneA, 40 * sizeof(float)) != 0) {
            continue;
        }
        for (k2 = 0; k2 < nscreens && memcmp(screens[k2], c->screen, 64) != 0; k2++) {
        }
        if (k2 == nscreens) {
            screens[nscreens++] = c->screen;
        }
    }
    /* 3b. Does the camera go THROUGH the scenery between the two pictures? Its two places are both good, but the
       straight way between them need not be: over a rise of the ground, or past the corner of a rock, the camera of
       an in-between picture stands inside the ground and looks at it from below, a dark sheet over the whole picture
       (seen in a low fly-by: the pictures a quarter and nine tenths of the way were right, those between were not).
       So: if the way from the previous place to this one crosses a triangle of the scenery, the tick gets no
       in-between pictures. */
    if (agreed && sInterpHaveCam && getenv("BT3_INTERP_THROUGH") == NULL) {
        float a0[3], d0[3], lo3[3], hi3[3], len;
        uint32_t n2;
        int k3, hit = 0;

        for (k3 = 0; k3 < 3; k3++) {
            a0[k3] = (float)sInterpCamWas[k3];
            d0[k3] = (float)(sInterpCamNow[k3] - sInterpCamWas[k3]);
            lo3[k3] = (a0[k3] < a0[k3] + d0[k3] ? a0[k3] : a0[k3] + d0[k3]) - 0.01f;
            hi3[k3] = (a0[k3] > a0[k3] + d0[k3] ? a0[k3] : a0[k3] + d0[k3]) + 0.01f;
        }
        len = fabsf(d0[0]) + fabsf(d0[1]) + fabsf(d0[2]);
        for (n2 = 0; len > 0.05f && n2 < gsDrawCount && !hit; n2++) {
            const GsDraw *d = &gsDraws[n2];
            uint32_t k2, tri;
            if (d->vu != 2 || d->uniform < 0 || (uint32_t)d->uniform >= gsVuUniCount || sInterpBlkView[d->uniform] != sInterpView) {
                continue;
            }
            for (k2 = 0; k2 < nscreens && memcmp(screens[k2], gsVuUni[d->uniform].screen, 64) != 0; k2++) {
            }
            if (k2 == nscreens) {
                continue;
            }
            for (tri = 0; tri + 3 <= d->count && !hit; tri += 3) {
                const float *v0 = &gsVuVerts[gsVuIdx[d->first + tri] * 12], *v1 = &gsVuVerts[gsVuIdx[d->first + tri + 1] * 12],
                            *v2 = &gsVuVerts[gsVuIdx[d->first + tri + 2] * 12];
                float e1[3], e2[3], pv[3], tv[3], qv[3], det, u, v, tt;
                int out = 0;
                for (k3 = 0; k3 < 3 && !out; k3++) { /* the triangle's box against the way's box */
                    out = (v0[k3] < lo3[k3] && v1[k3] < lo3[k3] && v2[k3] < lo3[k3]) || (v0[k3] > hi3[k3] && v1[k3] > hi3[k3] && v2[k3] > hi3[k3]);
                }
                if (out) {
                    continue;
                }
                for (k3 = 0; k3 < 3; k3++) {
                    e1[k3] = v1[k3] - v0[k3];
                    e2[k3] = v2[k3] - v0[k3];
                    tv[k3] = a0[k3] - v0[k3];
                }
                pv[0] = d0[1] * e2[2] - d0[2] * e2[1];
                pv[1] = d0[2] * e2[0] - d0[0] * e2[2];
                pv[2] = d0[0] * e2[1] - d0[1] * e2[0];
                det = e1[0] * pv[0] + e1[1] * pv[1] + e1[2] * pv[2];
                if (fabsf(det) < 1e-12f) {
                    continue;
                }
                u = (tv[0] * pv[0] + tv[1] * pv[1] + tv[2] * pv[2]) / det;
                if (u < 0.0f || u > 1.0f) {
                    continue;
                }
                qv[0] = tv[1] * e1[2] - tv[2] * e1[1];
                qv[1] = tv[2] * e1[0] - tv[0] * e1[2];
                qv[2] = tv[0] * e1[1] - tv[1] * e1[0];
                v = (d0[0] * qv[0] + d0[1] * qv[1] + d0[2] * qv[2]) / det;
                if (v < 0.0f || u + v > 1.0f) {
                    continue;
                }
                tt = (e2[0] * qv[0] + e2[1] * qv[1] + e2[2] * qv[2]) / det;
                hit = tt > 0.0f && tt < 1.0f;
            }
        }
        if (hit) {
            gInterpThrough++;
            sInterpWasCut = 1;
            return 0;
        }
    }
    /* 4. The blend. */
blend:
    sInterpHaveDt = 0;
    if (agreed && getenv("BT3_INTERP_LINEAR") == NULL) {
        double camera[16], inverse[16];
        /* Interpolate the actual eye, quaternion and projection parameters.
           Rejected/non-perspective views keep the existing linear fallback. */
        if (GsCamera_Blend(sInterpSceneWas,sInterpSceneNow,t,camera) && interp_inverse_d(sInterpSceneNow,inverse)) {
            interp_mul_d(camera,inverse,sInterpDtD);
            for (int j=0;j<16;j++)sInterpDt[j]=(float)sInterpDtD[j];
            sInterpHaveDt=1;
        }
    }
    for (i = 0; i < gsVuUniCount; i++) {
        if (sInterpBlkView[i] != sInterpView) { continue; } /* (one view at a time) */
        const Vu0Uniform *c = &gsVuUni[i];
        Vu0Uniform *o = &sInterpBlend[i];
        int k, scenery = 0, part = 0;

        if (agreed) {
            uint32_t k2;
            for (k2 = 0; k2 < nscreens && memcmp(screens[k2], c->screen, 64) != 0; k2++) {
            }
            scenery = k2 < nscreens;
        }

        if (first && i >= 10 && i <= 42 && getenv("BT3_INTERP_JUMPS") != NULL && (int)gGsFrame == atoi(getenv("BT3_INTERP_JUMPS"))) {
            const Vu0Uniform *q = sInterpPair[i] >= 0 ? &sInterpPrev[sInterpPair[i]] : NULL;
            float sc[4], sp[4] = {0, 0, 0, 0};
            uint32_t n2, tris = 0; int pipe = -1, target = -1;
            for (n2 = 0; n2 < gsDrawCount; n2++) {
                if (gsDraws[n2].vu != 0 && (uint32_t)gsDraws[n2].uniform == i) { tris += gsDraws[n2].count / 3; pipe = gsDraws[n2].pipeline; target = gsDraws[n2].target; }
            }
            interp_clip_pos(c, sInterpRep[i], sc);
            if (q != NULL) { interp_clip_pos(q, sInterpRep[i], sp); }
            for (n2 = 0; n2 < gsDrawCount; n2++) {
                if (gsDraws[n2].vu != 0 && (uint32_t)gsDraws[n2].uniform == i) {
                    const float *v0 = &gsVuVerts[gsVuIdx[gsDraws[n2].first] * 12], *v1 = &gsVuVerts[gsVuIdx[gsDraws[n2].first + gsDraws[n2].count - 1] * 12];
                    fprintf(stderr, "  block %u draw %u: %u indices, tex %lx target-tex %d sampler %d mode %d %d %d %d misc %.1f %.1f %.1f %.1f blendc %.2f | v0 %.2f %.2f %.2f %.3f col %.0f %.0f %.0f %.0f | vlast %.2f %.2f %.2f %.3f\n", i, n2, gsDraws[n2].count,
                            (unsigned long)gsDraws[n2].tex, gsDraws[n2].tex_is_target, gsDraws[n2].sampler, gsDraws[n2].mode[0], gsDraws[n2].mode[1], gsDraws[n2].mode[2], gsDraws[n2].mode[3],
                            gsDraws[n2].misc[0], gsDraws[n2].misc[1], gsDraws[n2].misc[2], gsDraws[n2].misc[3], gsDraws[n2].blendc, v0[0], v0[1], v0[2], v0[3], v0[4], v0[5], v0[6], v0[7], v1[0], v1[1], v1[2], v1[3]);
                    break;
                }
            }
            fprintf(stderr, "block %u kind %u sig %08x pair %d scenery %d tris %u pipe %d target %d | now %.0f,%.0f w %.2f | was %.0f,%.0f w %.2f | colour %.0f %.0f %.0f %.0f\n", i, sInterpKind[i], sInterpSig[i], sInterpPair[i], scenery, tris, pipe, target,
                    sc[0] / sc[3], sc[1] / sc[3], sc[3], q ? sp[0] / sp[3] : 0.0f, q ? sp[1] / sp[3] : 0.0f, sp[3], c->color0[0], c->color0[1], c->color0[2], c->color0[3]);
        }
        if (getenv("BT3_INTERP_ONE") != NULL) { /* testing: leave the blocks from..to as picture n has them */
            int lo2 = 0, hi2 = -1;
            sscanf(getenv("BT3_INTERP_ONE"), "%d-%d", &lo2, &hi2);
            if ((int)i >= lo2 && (int)i <= hi2 && getenv("BT3_INTERP_PART") == NULL) {
                continue;
            }
            part = (int)i >= lo2 && (int)i <= hi2 ? atoi(getenv("BT3_INTERP_PART")) : 0;
        }
        if (getenv("BT3_INTERP_SKIP") != NULL) { /* testing: leave a kind of block as picture n has it */
            int what = atoi(getenv("BT3_INTERP_SKIP"));
            if ((what == 1 && sInterpSig[i] == 0x53484457u) || (what == 2 && c->misc[3] == 2.0f) || (what == 3 && c->misc[3] <= 1.0f && sInterpSig[i] != 0x53484457u) ||
                (what == 4 && c->misc[3] >= 3.0f)) {
                continue;
            }
            if ((what == 5 || what == 6) && sInterpPair[i] >= 0 && c->misc[3] <= 1.0f && sInterpSig[i] != 0x53484457u &&
                (what == 6) == (memcmp(c->boneA, sInterpPrev[sInterpPair[i]].boneA, 40 * sizeof(float)) == 0)) {
                continue;
            }
            if (what == 7 && sInterpPair[i] < 0) {
                continue;
            }
        }
        if (sInterpFollow[i]) {
            /* with the camera: the scenery's matrix of this in-between picture, and the piece moved to where that
               picture's camera stands */
            double m[16], ct[3], dd3[3], col[4];
            int ok;
            if (sInterpHaveDt) {
                double sc[16];
                for (k = 0; k < 16; k++) { sc[k] = c->screen[k]; }
                interp_mul_d(sInterpDtD, sc, m);
            } else {
                for (k = 0; k < 16; k++) { m[k] = sInterpSceneWas[k] + ((double)c->screen[k] - sInterpSceneWas[k]) * t; }
            }
            ok = interp_camera_centre(m, ct);
            if (ok) {
                dd3[0] = ct[0] - sInterpCamNow[0];
                dd3[1] = ct[1] - sInterpCamNow[1];
                dd3[2] = ct[2] - sInterpCamNow[2];
                for (k = 0; k < 4; k++) {
                    col[k] = m[k] * dd3[0] + m[4 + k] * dd3[1] + m[8 + k] * dd3[2] + m[12 + k];
                }
                for (k = 0; k < 12; k++) { o->screen[k] = (float)m[k]; }
                for (k = 0; k < 4; k++) { o->screen[12 + k] = (float)col[k]; }
                gInterpFollowed++;
            }
            continue;
        }
        if (sInterpPair[i] >= 0) {
            const Vu0Uniform *q = &sInterpPrev[sInterpPair[i]];
            const float *pf = (const float *)q, *cf = (const float *)c;
            float *of = (float *)o;
            /* boneA, boneB, pivotA, pivotB, screen: the first 56 floats; colours and misc stay picture n's. The four
               after them are a fighter's light direction, which turns with it, and for the scenery's program
               something else: how bright the piece is drawn. A piece of scenery paired with another one that stands
               like it (the second chance above) got the average of two brightnesses: the grey veil over a whole
               in-between picture, whenever the pieces on screen changed. */
            for (k = 0; k < ((sInterpKind[i] >> 6) == 1 && c->misc[3] <= 1.0f ? 60 : 56); k++) {
                of[k] = pf[k] + (cf[k] - pf[k]) * t;
            }
            if (memcmp(c->boneA, q->boneA, 40 * sizeof(float)) == 0) {
                /* it stands as it stood: its bones are this picture's to the last bit (pieces of scenery laid over
                   each other must come out at exactly the same depth) */
                memcpy(o->boneA, c->boneA, 40 * sizeof(float));
            } else if (sInterpSig[i] != 0x53484457u && (c->misc[3] <= 1.0f || c->misc[3] == 5.0f || c->misc[3] == 6.0f)) { /* (a model's two bones: layers 0/1/5/6 including Rim Light) */
                /* Layer 5 is the reflection of a shiny model (program 1's second texture), drawn over the same
                   triangles as its layer 0. With the plain average of the matrices above, its triangles were a
                   little smaller and elsewhere than the layer's under it, in the in-between pictures only: the
                   two fought for the depth and the shine came and went with every picture (Perfect Cell's black
                   parts; seen by the user, reproduced from a recording). Both go the same way now. */
                int around = bonesInView && !scenery && memcmp(c->screen, q->screen, 64) == 0;
                interp_bone(q->boneA, c->boneA, t, around, o->boneA);
                interp_bone(q->boneB, c->boneB, t, around, o->boneB);
            }
            if (memcmp(c->screen,q->screen,sizeof(c->screen))==0) {
                /* Never move a stationary projection using another pass's camera. */
                memcpy(o->screen,c->screen,sizeof(c->screen));
            } else if (scenery && sInterpHaveDt) {
                interp_camera_screen(c->screen, o->screen);
            }
            paired++;
        } else if (agreed && sInterpSig[i] != 0) {
            /* No partner (a piece of scenery that came into view, a mesh whose strips changed, something that
               jumped): it would stand ahead of its blended neighbours, a seam. What moved for it is at least the
               camera. Only for what is drawn with the scenery's own screen matrix: the camera's change is in that
               projection, and a block in another one (a fighter's, an effect's) comes out anywhere. (Seen: a grey
               veil over a whole in-between picture as a fighter flew past the camera.) */
            if (!scenery) {
                continue;
            }
            if (first && getenv("BT3_INTERP_JUMPS") != NULL && (int)gGsFrame == atoi(getenv("BT3_INTERP_JUMPS"))) {
                uint32_t n2, tris = 0, draws = 0;
                int vu = 0, pipe = 0;
                for (n2 = 0; n2 < gsDrawCount; n2++) {
                    if (gsDraws[n2].vu != 0 && (uint32_t)gsDraws[n2].uniform == i) { tris += gsDraws[n2].count / 3; draws++; vu = gsDraws[n2].vu; pipe = gsDraws[n2].pipeline; }
                }
                fprintf(stderr, "camera-placed block %u: program kind %d, layer %.0f, %u draws, %u triangles, pipeline %d, colour %.0f %.0f %.0f %.0f, bone moves %d\n", i, vu, c->misc[3], draws, tris, pipe,
                        c->color0[0], c->color0[1], c->color0[2], c->color0[3], c->boneA[12] != 0.0f || c->boneA[13] != 0.0f);
            }
            if (getenv("BT3_INTERP_ONE") != NULL && (int)i == atoi(getenv("BT3_INTERP_ONE"))) {
                continue;
            }
            if (sInterpHaveDt) {
                interp_camera_screen(c->screen, o->screen);
            } else {
                interp_mul(D, c->screen, chk);
                for (k = 0; k < 16; k++) {
                    o->screen[k] = chk[k] + (c->screen[k] - chk[k]) * t;
                }
            }
            gInterpCamera++;
        }
        if (part == 1) { /* testing: only the screen matrix of these blocks is blended */
            memcpy(o->boneA, c->boneA, 40 * sizeof(float));
            memcpy(o->light, c->light, 16);
        } else if (part == 2) { /* only bones and pivots */
            memcpy(o->screen, c->screen, 64);
            memcpy(o->light, c->light, 16);
        } else if (part == 3) { /* only the four after the screen matrix */
            memcpy(o->boneA, c->boneA, 40 * sizeof(float));
            memcpy(o->screen, c->screen, 64);
        }
    }
    if (first && getenv("BT3_INTERP_FRAMES") != NULL) { /* testing: one line per picture */
        static FILE *fp;
        extern unsigned gPortVBlanks;
        if (fp == NULL) { fp = fopen(getenv("BT3_INTERP_FRAMES"), "w"); }
        if (fp != NULL) {
            fprintf(fp, "%u %u blocks %u paired %u jumped %u previous %u camera %d\n", gPortVBlanks, gGsFrame, gsVuUniCount, paired, jumped, sInterpPrevCount, agreed * 100 + (int)nscreens);
            { uint32_t f2 = 0, i2; for (i2 = 0; i2 < gsVuUniCount; i2++) { f2 += sInterpFollow[i2]; } fprintf(fp, "  follow %u\n", f2); }
        }
    }
    gInterpPaired += paired;
    gInterpUnpaired += gsVuUniCount - paired;
    /* (Whether the tick is a cut was decided from the still scenery above. Only where there is none, a fighter alone
       before a backdrop, do many jumps mean one.) */
    return paired != 0 && (agreed || jumped * 2 <= paired);
}

/* The views of the picture: split screen has two, each with its own camera, and the rendering of a fighter's shadow
   is one of its own. A view is told by the scissor rectangle its draws are made with. Everything above is done for
   one view at a time (sInterpView), with what it found about that view's camera kept from the tick's first picture
   to its later ones. (Done for the picture as a whole, the second view of a split screen was given the first
   view's camera: none of what depends on the camera worked in it.) */
#define INTERP_MAX_VIEWS 8
typedef struct InterpViewState {
    uint32_t id;
    int ok, cut, scenery;
    float D[16], offX, offY, zMax, Dt[16], camMove;
    double sceneNow[16], Dd[16], DtD[16], camNow[3], camWas[3], sceneWas[16];
    int haveD, haveDt, haveCam, agreed, bonesInView;
    uint32_t jumped, nscreens;
    const float *screens[16];
} InterpViewState;
static InterpViewState sInterpViews[INTERP_MAX_VIEWS];
static int sInterpViewCount, sInterpViewLoaded = -1;

static void interp_view_save(InterpViewState *v) {
    memcpy(v->D, D, sizeof(D));
    v->offX = sInterpOffX; v->offY = sInterpOffY; v->zMax = sInterpZMax; v->camMove = sInterpCamMove;
    memcpy(v->Dt, sInterpDt, sizeof(v->Dt));
    memcpy(v->sceneNow, sInterpSceneNow, sizeof(v->sceneNow));
    memcpy(v->Dd, sInterpDd, sizeof(v->Dd));
    memcpy(v->DtD, sInterpDtD, sizeof(v->DtD));
    memcpy(v->camNow, sInterpCamNow, sizeof(v->camNow));
    memcpy(v->camWas, sInterpCamWas, sizeof(v->camWas));
    memcpy(v->sceneWas, sInterpSceneWas, sizeof(v->sceneWas));
    v->haveD = sInterpHaveD; v->haveDt = sInterpHaveDt; v->haveCam = sInterpHaveCam;
    v->agreed = agreed; v->bonesInView = bonesInView; v->jumped = jumped; v->nscreens = nscreens;
    memcpy(v->screens, screens, sizeof(v->screens));
}

static void interp_view_load(const InterpViewState *v) {
    memcpy(D, v->D, sizeof(D));
    memcpy(sInterpD, v->D, sizeof(sInterpD));
    sInterpOffX = v->offX; sInterpOffY = v->offY; sInterpZMax = v->zMax; sInterpCamMove = v->camMove;
    memcpy(sInterpDt, v->Dt, sizeof(v->Dt));
    memcpy(sInterpSceneNow, v->sceneNow, sizeof(v->sceneNow));
    memcpy(sInterpDd, v->Dd, sizeof(v->Dd));
    memcpy(sInterpDtD, v->DtD, sizeof(v->DtD));
    memcpy(sInterpCamNow, v->camNow, sizeof(v->camNow));
    memcpy(sInterpCamWas, v->camWas, sizeof(v->camWas));
    memcpy(sInterpSceneWas, v->sceneWas, sizeof(v->sceneWas));
    sInterpHaveD = v->haveD; sInterpHaveDt = v->haveDt; sInterpHaveCam = v->haveCam;
    agreed = v->agreed; bonesInView = v->bonesInView; jumped = v->jumped; nscreens = v->nscreens;
    memcpy(screens, v->screens, sizeof(v->screens));
}

/* For the pieces (interp_build_verts): what is known of the camera of view `id`. 0 = the view has no in-between
   picture this tick (a cut in it): its pieces stay this picture's. */
static int interp_view_select(uint32_t id) {
    int k;

    if (sInterpViewLoaded >= 0 && sInterpViews[sInterpViewLoaded].id == id) {
        return !sInterpViews[sInterpViewLoaded].cut;
    }
    for (k = 0; k < sInterpViewCount; k++) {
        if (sInterpViews[k].id == id) {
            interp_view_load(&sInterpViews[k]);
            sInterpViewLoaded = k;
            return !sInterpViews[k].cut;
        }
    }
    /* a view without any block of a vertex program (the HUD's rectangle): no camera */
    sInterpHaveD = sInterpHaveDt = sInterpHaveCam = 0;
    sInterpCamMove = 0.0f;
    sInterpViewLoaded = -1;
    return 1;
}

#include "gs_rim_interp.h"
static int interp_build(float t, int first) {
    uint32_t i;
    int k, okAny = 0, cutAny = 0, okScenery = 0;

    if (gsVuUniCount == 0 || sInterpPrevCount == 0) {
        return 0;
    }
    memcpy(sInterpBlend, gsVuUni, gsVuUniCount * sizeof(Vu0Uniform));
    if (first) {
        sInterpViewCount = 0;
        for (i = 0; i < gsVuUniCount; i++) {
            if (sInterpSig[i] == 0) {
                continue;
            }
            for (k = 0; k < sInterpViewCount && sInterpViews[k].id != sInterpBlkView[i]; k++) {
            }
            if (k == sInterpViewCount) {
                if (sInterpViewCount == INTERP_MAX_VIEWS) {
                    /* No capacity is preferable to borrowing another target's
                       camera. This block keeps its real pose for this tick. */
                    sInterpSig[i] = 0;
                    continue;
                } else {
                    memset(&sInterpViews[k], 0, sizeof(sInterpViews[k]));
                    sInterpViews[k].id = sInterpBlkView[i];
                    sInterpViewCount++;
                }
            }
            sInterpViews[k].scenery |= (sInterpKind[i] >> 6) == 2;
        }
    }
    for (k = 0; k < sInterpViewCount; k++) {
        InterpViewState *v = &sInterpViews[k];
        sInterpView = v->id;
        if (first) {
            sInterpWasCut = 0;
            sInterpHaveD = sInterpHaveDt = sInterpHaveCam = 0;
            sInterpCamMove = 0.0f;
            v->ok = interp_build_view(t, 1);
            v->cut = sInterpWasCut;
            interp_view_save(v);
        } else if (v->ok) {
            interp_view_load(v);
            interp_build_view(t, 0);
            interp_view_save(v);
        }
        okAny |= v->ok;
        cutAny |= v->cut;
        okScenery |= v->ok && v->scenery;
    }
    sInterpViewLoaded = -1;
    GsRim_Align(sInterpBlend,gsVuUni,sInterpKind,sInterpObject,sInterpBlkView,gsVuUniCount);
    /* a cut where no view with scenery goes on: no in-between picture at all (the shots of a transformation) */
    return okAny && !(cutAny && !okScenery);
}

/* ---- the primitives the game transformed itself (effects, beams, dust, the HUD): Vtx in GS pixels ----
 * They have no matrix to blend, so their vertices are: each triangle of this picture is paired with a triangle of
 * the previous picture that is drawn the same way (texture, pipeline, target) and lies nearest, looked for around
 * the same place in the run of such triangles (particles keep their order while others are born and die). A
 * triangle whose nearest partner is far away keeps this picture's position (a beam's tip, a new spark, a cut).
 * 2D art (sprites with whole-texel coordinates: HUD, text) must also show the same piece of its texture, or a
 * changing text would slide from the old letters' places. */
typedef struct InterpPrim {
    uint32_t sig, first; /* first: index of its first vertex */
    uint32_t kind;       /* sig without the number of triangles: how it is drawn */
    uint32_t base;       /* kind without the texture (interp_kinds_follow) */
    uint32_t view;       /* the view it is drawn in (INTERP_SCISSOR_ID) */
    uint8_t flat2d, tris; /* tris: how many triangles the piece has (a quad: 2) */
} InterpPrim;
#define INTERP_PIECE_MAX 16 /* triangles of one piece (a longer strip is cut into several) */
#define INTERP_MAX_PRIMS (MAX_VERTS / 3)
#define INTERP_WINDOW 48      /* triangles before and after the same place in the run */
#define INTERP_FAR 90.0f      /* GS pixels a vertex may move in a tick and still be blended */
#define INTERP_FAR_2D 5.0f    /* the same for 2D art (HUD, text) */
static Vtx *sInterpPrevVerts, *sInterpBlendVerts;
static InterpPrim *sInterpPrevPrims, *sInterpPrims;
static uint32_t sInterpPrevPrimCount, sInterpPrimCount, sInterpPrevVertCount;
static uint8_t *sInterpPrimUsed;
static unsigned gInterpTris, gInterpTrisBlended, gInterpTrisCamera;

/* Where a vertex the game transformed itself was one picture earlier if the thing it belongs to stood still: back to
   clip space (its q is 1 / w), through the camera's change, and to pixels again. 0 = it cannot be said. */
static int interp_reproject_with(const float *D, const Vtx *v, float *x, float *y, float *z) {
    float w, c[4], p[4], zs, zadd;
    int i;

    if (!(v->q > 1e-20f) || !(v->q < 1e20f)) {
        return 0;
    }
    /* The depth the game gave the corner: what put() stored is that plus a half and the lead (GS_Z_LEAD). Taken as
       it is, a far corner (depth about 1000 of 16 million, where one step is a long way) was put back in the world
       well in front of where it is, and the camera's sideways movement then moved it too far: a distant waterfall
       jumped sideways in every in-between picture (found by the user). */
    zadd = depth_frac() ? 0.0f : 0.5f;
    zs = v->z * sInterpZMax - zadd;
    if (getenv("BT3_INTERP_ZRAW") != NULL) { /* (testing: the stored depth as it is, the fault this corrects) */
        zs += zadd;
        zadd = 0.0f;
    } else if (!depth_frac() && zs < sInterpZMax - (float)GS_Z_LEAD) {
        zs -= (float)GS_Z_LEAD;
        zadd += (float)GS_Z_LEAD;
    }
    w = 1.0f / v->q;
    c[0] = (v->x + sInterpOffX) * w;
    c[1] = (v->y + sInterpOffY) * w;
    c[2] = zs * w;
    c[3] = w;
    for (i = 0; i < 4; i++) {
        p[i] = D[i] * c[0] + D[4 + i] * c[1] + D[8 + i] * c[2] + D[12 + i] * c[3];
    }
    if (!(p[3] > w * 0.05f)) { /* behind the eye then, or nearly */
        return 0;
    }
    *x = p[0] / p[3] - sInterpOffX;
    *y = p[1] / p[3] - sInterpOffY;
    *z = (p[2] / p[3] + zadd) / sInterpZMax; /* (stored the way put() stores it) */
    return 1;
}

static int interp_reproject(const Vtx *v, float *x, float *y, float *z) {
    return interp_reproject_with(sInterpD, v, x, y, z);
}

static int sInterpTrust; /* the piece is of a kind known to stand still in the world: no further questions */
/* Moves a piece by the camera's change. 0 = not possible (it keeps this picture's place). */
static int interp_piece_camera(const InterpPrim *c, float t) {
    const Vtx *cv = &gsVerts[c->first];
    Vtx *ov = &sInterpBlendVerts[c->first];
    float x[INTERP_PIECE_MAX * 3], y[INTERP_PIECE_MAX * 3], z[INTERP_PIECE_MAX * 3];
    int k, nv = c->tris * 3;

    if (!sInterpTrust) {   /* Not what faces the screen flat (every corner at the same depth: a banner, a flash, a sprite of the HUD
           drawn with perspective numbers): that is laid onto the screen, not standing in the world. (The "Fight!"
           banner slid down with the camera.) */
        float q0 = cv[0].q, q1 = q0;
        for (k = 1; k < nv; k++) {
            if (cv[k].q < q0) { q0 = cv[k].q; }
            if (cv[k].q > q1) { q1 = cv[k].q; }
        }
        if (!(q1 - q0 > q1 * 1e-4f)) {
            return 0;
        }
    }
    for (k = 0; k < nv; k++) {
        if (!interp_reproject(&cv[k], &x[k], &y[k], &z[k]) || fabsf(x[k] - cv[k].x) > 40.0f + 3.0f * sInterpCamMove || fabsf(y[k] - cv[k].y) > 40.0f + 3.0f * sInterpCamMove) {
            return 0;
        }
    }
    if (!sInterpTrust) {
        /* Is that where such a thing was? The camera's change is in the scenery's projection; a piece drawn through
           another one (what belongs to a fighter: its dust, its aura, the dark sheet of a close-up) comes out
           anywhere, also over the whole screen (seen: a grey veil over one in-between picture). So the previous
           picture must have had a piece drawn the same way roughly where this one is said to have been. (Roughly:
           the sky's panels are cut off at the screen's edge differently in every picture.) */
        float x0 = x[0], x1 = x0, y0 = y[0], y1 = y0, area;
        uint32_t j;
        int found = 0;

        for (k = 1; k < nv; k++) {
            if (x[k] < x0) { x0 = x[k]; } if (x[k] > x1) { x1 = x[k]; }
            if (y[k] < y0) { y0 = y[k]; } if (y[k] > y1) { y1 = y[k]; }
        }
        area = (x1 - x0) * (y1 - y0);
        for (j = 0; j < sInterpPrevPrimCount && !found; j++) {
            const InterpPrim *q = &sInterpPrevPrims[j];
            const Vtx *pv;
            float a0, a1, b0, b1, ix, iy, parea;
            int n2, m;
            if (q->kind != c->kind) {
                continue;
            }
            pv = &sInterpPrevVerts[q->first];
            n2 = q->tris * 3;
            a0 = a1 = pv[0].x;
            b0 = b1 = pv[0].y;
            for (m = 1; m < n2; m++) {
                if (pv[m].x < a0) { a0 = pv[m].x; } if (pv[m].x > a1) { a1 = pv[m].x; }
                if (pv[m].y < b0) { b0 = pv[m].y; } if (pv[m].y > b1) { b1 = pv[m].y; }
            }
            ix = (x1 < a1 ? x1 : a1) - (x0 > a0 ? x0 : a0);
            iy = (y1 < b1 ? y1 : b1) - (y0 > b0 ? y0 : b0);
            parea = (a1 - a0) * (b1 - b0);
            /* the two cover much the same part of the screen (a sheet of dust near the camera overlaps anything) */
            found = ix > 0.0f && iy > 0.0f && ix * iy > 0.35f * (area > parea ? area : parea);
        }
        if (!found) {
            return 0;
        }
    }
    for (k = 0; k < nv; k++) {
        float xt, yt, zt;
        if (sInterpHaveDt && interp_reproject_with(sInterpDt, &cv[k], &xt, &yt, &zt)) {
            ov[k].x = xt; /* where the camera, part of its way, sees the corner */
            ov[k].y = yt;
            ov[k].z = zt;
        } else {
            ov[k].x = x[k] + (cv[k].x - x[k]) * t;
            ov[k].y = y[k] + (cv[k].y - y[k]) * t;
            ov[k].z = z[k] + (cv[k].z - z[k]) * t;
        }
    }
    return 1;
}
static unsigned gInterpWhy[5]; /* no like-drawn triangle before; all too far; 2D with another piece of texture; standing still; (spare) */

static int interp_prim_cmp(const void *a, const void *b) {
    const InterpPrim *x = a, *y = b;
    return x->sig != y->sig ? (x->sig < y->sig ? -1 : 1) : x->first < y->first ? -1 : x->first > y->first;
}

/* The triangles of the recorded frame's own-transformed draws, sorted by how they are drawn and then by order. */
static uint32_t interp_prims(InterpPrim *out) {
    uint32_t n, k, count = 0;

    for (n = 0; n < gsDrawCount; n++) {
        const GsDraw *d = &gsDraws[n];
        uint32_t role;

        /* Not the passes that draw one buffer into another (the glow's and the explosions' smaller copies, the
           blur): their rectangles are in the coordinates of whichever buffer they fill, and a rectangle of one pass
           blended with that of another is a square of garbage. They stay this picture's. */
        /* Screen-space HUD geometry belongs to this tick, never to a world-space motion partner. */
        if ((d->hud && !(getenv("BT4_RENDER_TEST") && getenv("BT4_HUD_INTERP_REFERENCE"))) || d->vu != 0 || d->native != 0 || d->count % 3 != 0 || d->tex_is_target) {
            continue;
        }
        /* Which buffer it draws into, in a way that is the same next picture: the game shows its two frame buffers
           in turn, so "the picture's own buffer" is one role; any other buffer is itself. */
        role = d->target >= 0 && d->target < gsTargetCount && gGsMainFbp >= 0 && gsTargets[d->target].fbp == (uint32_t)gGsMainFbp
                   ? 0u : 1u + (d->target >= 0 && d->target < gsTargetCount ? gsTargets[d->target].fbp : 0x3FFu);
        /* The unit that is paired and moved is a PIECE: triangles that follow each other and share an edge (the two
           halves of a sprite or of a puff of smoke, a strip). Paired one triangle at a time, the halves of a quad
           found different partners and the quad came apart into wedges (seen in every explosion). */
        for (k = 0; k + 3 <= d->count && count < INTERP_MAX_PRIMS;) {
            uint32_t tris = 1;
            while (k + (tris + 1) * 3 <= d->count && tris < INTERP_PIECE_MAX) {
                const Vtx *a = &gsVerts[d->first + k + (tris - 1) * 3], *b = a + 3;
                int shared = 0, x, y;
                for (x = 0; x < 3; x++) {
                    for (y = 0; y < 3; y++) {
                        if (a[x].x == b[y].x && a[x].y == b[y].y) {
                            shared++;
                            break;
                        }
                    }
                }
                if (shared < 2) {
                    break;
                }
                tris++;
            }
            out[count].view = INTERP_SCISSOR_ID(d);
            out[count].sig = ((uint32_t)d->tex * 2654435761u) ^ ((uint32_t)d->pipeline * 40503u) ^ (role * 0x9E3779B1u) ^ (tris * 0x85EBCA6Bu) ^ (out[count].view * 0xC2B2AE35u);
            out[count].kind = ((uint32_t)d->tex * 2654435761u) ^ ((uint32_t)d->pipeline * 40503u) ^ (role * 0x9E3779B1u) ^ (out[count].view * 0xC2B2AE35u);
            out[count].base = ((uint32_t)d->pipeline * 40503u) ^ (role * 0x9E3779B1u) ^ (out[count].view * 0xC2B2AE35u);
            out[count].sig ^= d->object*0x27D4EB2Du;
            out[count].kind ^= d->object*0x27D4EB2Du;
            out[count].base ^= d->object*0x27D4EB2Du;
            out[count].first = d->first + k;
            out[count].flat2d = d->misc[3] != 0.0f;
            out[count].tris = (uint8_t)tris;
            count++;
            k += tris * 3;
        }
    }
    qsort(out, count, sizeof(InterpPrim), interp_prim_cmp);
    return count;
}

/* Which kinds of piece stand still in the world, asked corner by corner and once a tick: a kind does if most of a
   sample of its corners, taken back by the camera's change, lie on corners of the same kind in the previous picture.
   (Asked piece by piece it missed what is cut into pieces differently in every picture: the sheets of a waterfall,
   long strips that are cut at the screen's edge. Their pieces were paired by nearness with other parts of the
   sheet and the fall was pinched or grew a wedge in the in-between pictures.) */
#define INTERP_MAX_KINDS 512
static struct { uint32_t kind, count, seen, tested, landed; uint8_t flat, isStatic; } sInterpKinds[INTERP_MAX_KINDS];
static uint32_t sInterpKindCount;
static uint32_t *sInterpPrevByKind;

static int interp_bykind_cmp(const void *a, const void *b) {
    uint32_t x = sInterpPrevPrims[*(const uint32_t *)a].kind, y = sInterpPrevPrims[*(const uint32_t *)b].kind;
    return x < y ? -1 : x > y;
}

static int interp_kind_find(uint32_t kind, int add) {
    uint32_t k;

    for (k = 0; k < sInterpKindCount; k++) {
        if (sInterpKinds[k].kind == kind) {
            return (int)k;
        }
    }
    if (!add || sInterpKindCount == INTERP_MAX_KINDS) {
        return -1;
    }
    memset(&sInterpKinds[sInterpKindCount], 0, sizeof(sInterpKinds[0]));
    sInterpKinds[sInterpKindCount].kind = kind;
    return (int)sInterpKindCount++;
}

/* A surface whose texture is another one this tick (a waterfall's water is a few pictures shown in turn; a texture
   put into GS memory again) is a kind that was not there a tick ago, and the kind it was is gone. Nothing of it was
   found in the previous picture then, so all of it stayed where this tick has it while the scenery around it was
   drawn part of the way: a distant waterfall a camera's step to the side for one in-between picture in about
   twenty-five (found by the user, on a video of his screen). The previous picture's pieces of the kind that is
   gone are given the new kind's name, where the two are drawn the same way but for the texture. */
static void interp_kinds_follow(void) {
    enum { MAXK = 512 };
    static uint32_t ck[MAXK], cb[MAXK], pk[MAXK], pb[MAXK];
    uint32_t nc = 0, np = 0, i, j, changed = 0;

    for (i = 0; i < sInterpPrimCount; i++) {
        for (j = 0; j < nc && ck[j] != sInterpPrims[i].kind; j++) {
        }
        if (j == nc && nc < MAXK) {
            ck[nc] = sInterpPrims[i].kind;
            cb[nc++] = sInterpPrims[i].base;
        }
    }
    for (i = 0; i < sInterpPrevPrimCount; i++) {
        for (j = 0; j < np && pk[j] != sInterpPrevPrims[i].kind; j++) {
        }
        if (j == np && np < MAXK) {
            pk[np] = sInterpPrevPrims[i].kind;
            pb[np++] = sInterpPrevPrims[i].base;
        }
    }
    for (i = 0; i < nc; i++) {
        uint32_t take = np, a;
        for (j = 0; j < np && pk[j] != ck[i]; j++) {
        }
        if (j < np) {
            continue; /* it was there */
        }
        for (j = 0; j < np; j++) { /* one that is gone, drawn the same way; only if there is exactly one such */
            if (pb[j] != cb[i]) {
                continue;
            }
            for (a = 0; a < nc && ck[a] != pk[j]; a++) {
            }
            if (a < nc) {
                continue; /* (still there) */
            }
            if (take != np) {
                take = np + 1;
                break;
            }
            take = j;
        }
        if (take < np) {
            for (a = 0; a < sInterpPrevPrimCount; a++) {
                if (sInterpPrevPrims[a].kind == pk[take]) {
                    sInterpPrevPrims[a].kind = ck[i];
                    sInterpPrevPrims[a].sig = ck[i] ^ ((uint32_t)sInterpPrevPrims[a].tris * 0x85EBCA6Bu);
                }
            }
            pk[take] = ck[i];
            changed = 1;
        }
    }
    if (changed) {
        qsort(sInterpPrevPrims, sInterpPrevPrimCount, sizeof(InterpPrim), interp_prim_cmp);
    }
}

static void interp_static_kinds(void) {
    uint32_t i, j;

    sInterpKindCount = 0;
    if (sInterpPrevPrimCount == 0) {
        return;
    }
    if (sInterpPrevByKind == NULL) {
        sInterpPrevByKind = malloc(INTERP_MAX_PRIMS * sizeof(uint32_t));
    }
    for (i = 0; i < sInterpPrevPrimCount; i++) {
        sInterpPrevByKind[i] = i;
    }
    qsort(sInterpPrevByKind, sInterpPrevPrimCount, sizeof(uint32_t), interp_bykind_cmp);
    for (i = 0; i < sInterpPrimCount; i++) {
        int e = interp_kind_find(sInterpPrims[i].kind, 1);
        if (e >= 0) {
            sInterpKinds[e].count++;
            sInterpKinds[e].flat |= sInterpPrims[i].flat2d;
        }
    }
    for (i = 0; i < sInterpPrimCount; i++) {
        const InterpPrim *c = &sInterpPrims[i];
        int e = interp_kind_find(c->kind, 0), k, nv = c->tris * 3;
        uint32_t stride, a, b;
        if (e < 0 || sInterpKinds[e].flat) {
            continue;
        }
        if (!interp_view_select(c->view) || !sInterpHaveD) { /* (its view's camera; none, or a cut there: not asked) */
            continue;
        }
        stride = sInterpKinds[e].count / 16 + 1;
        if (sInterpKinds[e].seen++ % stride != 0) {
            continue;
        }
        /* the previous picture's pieces of the kind: a range of the list sorted by kind */
        a = 0;
        b = sInterpPrevPrimCount;
        while (a < b) {
            uint32_t m = (a + b) / 2;
            if (sInterpPrevPrims[sInterpPrevByKind[m]].kind < c->kind) { a = m + 1; } else { b = m; }
        }
        for (k = 0; k < nv; k += 2) { /* (every other corner) */
            const Vtx *cv = &gsVerts[c->first + k];
            float px, py, pz;
            int found = 0;
            if (!interp_reproject(cv, &px, &py, &pz)) {
                continue;
            }
            sInterpKinds[e].tested++;
            for (j = a; j < sInterpPrevPrimCount && !found; j++) {
                const InterpPrim *q = &sInterpPrevPrims[sInterpPrevByKind[j]];
                const Vtx *pv = &sInterpPrevVerts[q->first];
                int m, n2 = q->tris * 3;
                if (q->kind != c->kind) {
                    break;
                }
                for (m = 0; m < n2; m++) {
                    if (fabsf(pv[m].x - px) <= 1.0f && fabsf(pv[m].y - py) <= 1.0f) {
                        found = 1;
                        break;
                    }
                }
            }
            sInterpKinds[e].landed += found;
        }
    }
    for (i = 0; i < sInterpKindCount; i++) {
        sInterpKinds[i].isStatic = sInterpKinds[i].tested >= 2 && sInterpKinds[i].landed * 10 >= sInterpKinds[i].tested * 6;
    }
}

/* ---- the wall at the edge of the map in an in-between picture ------------------------------------------------
 * The wall is not scenery: the game builds it anew every tick as a patch of 6 x 4 points on the map's cylinder,
 * centred on the fighter's bearing and height (EftBound_BuildWall), with a texture that is laid out in the world
 * and scrolls, and cuts its triangles off at the edges of the view before the GS gets them. As pieces moved by the
 * camera's change it tore: the patch travels with the fighter, and its cut pieces are different ones every tick
 * (two attempts on the pieces, "none moves if one cannot" and "all move if most can", both looked worse). So the
 * game hands over the patch itself (Port_WallMesh), and an in-between picture gets the patch part of the way
 * between the two ticks' (points, texture coordinates, colours), seen by the camera part of its way: the tick's
 * own wall triangles are taken out of that picture and these put in their place.
 * The points go through the tick's own world-to-screen matrix and then the camera's change for the part of the
 * way (sInterpDt), which is how every other piece of scenery gets there. Only the plane in front of the eye is
 * cut here; the screen's edges are the GPU's. */
static struct { uint32_t draw, first, count; } sWallPatch[WALL_MAX];
static int sWallPatches;

typedef struct WallPt { float p[4], s, t, col[4]; } WallPt;

static void wall_lerp_pt(WallPt *o, const WallPt *a, const WallPt *b, float k) {
    int i;
    for (i = 0; i < 4; i++) {
        o->p[i] = a->p[i] + (b->p[i] - a->p[i]) * k;
        o->col[i] = a->col[i] + (b->col[i] - a->col[i]) * k;
    }
    o->s = a->s + (b->s - a->s) * k;
    o->t = a->t + (b->t - a->t) * k;
}

/* One triangle of the patch (already at its part of the way, in the world): through the matrices, cut at the eye's
   plane, written as up to two triangles. Returns the vertices written. */
static uint32_t wall_tri(Vtx *out, uint32_t room, const WallMesh *m, const WallPt *w3, float wNear, const float *Dt, float zBias) {
    WallPt in[3], poly[9];
    int i, k, n = 0;
    uint32_t made = 0;
    float fs = (float)(int)w3[0].s, ft = (float)(int)w3[0].t; /* (the game takes the first corner's whole repeats off all three) */

    for (i = 0; i < 3; i++) {
        float c[4];
        in[i] = w3[i];
        in[i].s -= fs;
        in[i].t -= ft;
        for (k = 0; k < 4; k++) {
            c[k] = m->S[k] * w3[i].p[0] + m->S[4 + k] * w3[i].p[1] + m->S[8 + k] * w3[i].p[2] + m->S[12 + k];
        }
        for (k = 0; k < 4; k++) {
            in[i].p[k] = Dt[k] * c[0] + Dt[4 + k] * c[1] + Dt[8 + k] * c[2] + Dt[12 + k] * c[3];
        }
    }
    /* Cut as the game cuts it (EftGfx_DrawPolyScaledZ: five planes, before the division): at the eye's plane and
       at the edges of the view with its margin (seen in what reaches the GS: x from -29.69 to 541.69, y from -26
       to 474). Not only for the eye's plane: the GS shades a triangle straight across the screen, so where the
       corners are decides the colours in between. Left whole, with corners far outside, the wall came out a
       little brighter towards the top than the game's own (the test BT3_INTERP_WALLTEST showed it). */
    n = 3;
    memcpy(poly, in, sizeof(in));
    for (k = 0; k < 5 && n >= 3; k++) {
        WallPt next[9];
        float dist[9];
        int m2 = 0;
        for (i = 0; i < n; i++) {
            const float *q = poly[i].p;
            dist[i] = k == 0 ? q[3] - wNear :
                      k == 1 ? q[0] - (sInterpOffX - 29.69f) * q[3] :
                      k == 2 ? (sInterpOffX + 541.69f) * q[3] - q[0] :
                      k == 3 ? q[1] - (sInterpOffY - 26.0f) * q[3] : (sInterpOffY + 474.0f) * q[3] - q[1];
        }
        for (i = 0; i < n; i++) {
            int j = (i + 1) % n;
            if (dist[i] >= 0.0f) {
                next[m2++] = poly[i];
            }
            if ((dist[i] >= 0.0f) != (dist[j] >= 0.0f)) {
                wall_lerp_pt(&next[m2++], &poly[i], &poly[j], dist[i] / (dist[i] - dist[j]));
            }
        }
        n = m2;
        memcpy(poly, next, sizeof(WallPt) * (size_t)n);
    }
    for (i = 2; i < n && made + 3 <= room; i++) {
        const WallPt *tri[3] = {&poly[0], &poly[i - 1], &poly[i]};
        for (k = 0; k < 3; k++) {
            const WallPt *v = tri[k];
            Vtx *o = &out[made++];
            float q = 1.0f / v->p[3], z = v->p[2] * q;
            int ch;
            uint8_t bytes[4];
            z += zBias + (float)GS_Z_LEAD; /* (the lead every piece the game transforms itself has: put()) */
            z = z < 0.0f ? 0.0f : z > sInterpZMax - 1.0f ? sInterpZMax - 1.0f : z;
            for (ch = 0; ch < 4; ch++) {
                float cc = v->col[ch] < 0.0f ? 0.0f : v->col[ch] > 255.0f ? 255.0f : v->col[ch];
                bytes[ch] = (uint8_t)cc;
            }
            o->x = v->p[0] * q - sInterpOffX;
            o->y = v->p[1] * q - sInterpOffY;
            o->z = (floorf(z) + 0.5f) / sInterpZMax;
            o->s = v->s * q * sWallUs;
            o->t = v->t * q * sWallVs;
            o->q = q;
            o->r = bytes[0]; o->g = bytes[1]; o->b = bytes[2]; o->a = bytes[3];
        }
    }
    return made;
}

static void interp_wall_restore(void) {
    while (sWallPatches > 0) {
        sWallPatches--;
        gsDraws[sWallPatch[sWallPatches].draw].first = sWallPatch[sWallPatches].first;
        gsDraws[sWallPatch[sWallPatches].draw].count = sWallPatch[sWallPatches].count;
    }
    /* (not the vertex count: the back end has emptied the lists, and the tick's own counts are put back for its
       real picture by interp_counts_restore; a count left here read as "the game has drawn already" and the tick's
       real picture and its being remembered were dropped) */
}

static void interp_wall_into(float t, Vtx *buf, int test);

static void interp_wall(float t) {
    interp_wall_into(t, sInterpBlendVerts, getenv("BT3_INTERP_WALLTEST") != NULL);
}

/* The tick's real picture, while in-between pictures are shown: its wall drawn the same way, at the tick itself. */
static void interp_wall_real(void) {
    if (getenv("BT3_INTERP_WALLGAME") == NULL) { /* (the switch: the game's own triangles in the real picture, to compare) */
        interp_wall_into(1.0f, gsVerts, 1);
    }
}

static void interp_wall_into_locked(float t, Vtx *buf, int test);
static void interp_wall_into(float t, Vtx *buf, int test) {
    pthread_mutex_lock(&sWallLock);
    interp_wall_into_locked(t, buf, test);
    pthread_mutex_unlock(&sWallLock);
}
static void interp_wall_into_locked(float t, Vtx *buf, int test) {
    static const float kSame[16] = {1, 0, 0, 0, 0, 1, 0, 0, 0, 0, 1, 0, 0, 0, 0, 1};
    /* BT3_INTERP_WALLTEST=1 (with BT3_INTERP_ONLY): the patch as it is at the tick itself, seen by the tick's own
       camera. The picture must then be the game's own picture of the tick: the test that what is drawn here is
       what the game draws. */
    const float *Dt = test ? kSame : sInterpDt;
    uint32_t ids[4], n;
    int idx0[4], nids = 0, k, i;

    if (test) {
        t = 1.0f;
    }

    sWallPatches = 0;
    if (getenv("BT3_INTERP_WALLLOG") != NULL && sWallSeq != 0) {
        uint32_t wd = 0, wv = 0;
        for (n = 0; n < gsDrawCount; n++) {
            if (gsDraws[n].wall) { wd++; wv += gsDraws[n].count; }
        }
        fprintf(stderr, "wall: frame %u: %d patches handed over so far, %u draws with %u vertices are the wall's (tex0 %llx)\n", gGsFrame, (int)sWallSeq, wd, wv, (unsigned long long)sWallTex0);
    }
    if (sWallSeq == 0 || getenv("BT3_INTERP_NOWALL") != NULL) {
        return;
    }
    for (n = 0; n < gsDrawCount; n++) { /* the views the wall is drawn in, the left one first */
        const GsDraw *d = &gsDraws[n];
        uint32_t id;
        if (!d->wall || d->vu || d->native || d->count < 3) {
            continue;
        }
        id = INTERP_SCISSOR_ID(d);
        for (k = 0; k < nids && ids[k] != id; k++) {
        }
        if (k == nids && nids < 4) {
            for (i = nids; i > 0 && gsDraws[idx0[i - 1]].scissor[0] > d->scissor[0]; i--) {
                ids[i] = ids[i - 1];
                idx0[i] = idx0[i - 1];
            }
            ids[i] = id;
            idx0[i] = (int)n;
            nids++;
        }
    }
    for (k = 0; k < nids; k++) {
        Vtx *out = &buf[gsVertCount];
        uint32_t room = MAX_VERTS - gsVertCount, made = 0;
        float wNear = 0.0f;
        int mi, first = -1, used = 0;

        if (!interp_view_select(ids[k]) || (!sInterpHaveDt && !test)) {
            continue; /* a cut, or no camera known: the wall stays this tick's */
        }
        for (n = 0; n < gsDrawCount; n++) { /* how near the game lets it come to the eye: the nearest corner it drew */
            const GsDraw *d = &gsDraws[n];
            uint32_t j;
            if (d->wall && !d->vu && !d->native && INTERP_SCISSOR_ID(d) == ids[k]) {
                for (j = 0; j < d->count; j++) {
                    float w = gsVerts[d->first + j].q > 0.0f ? 1.0f / gsVerts[d->first + j].q : 0.0f;
                    if (w > 0.0f && (wNear == 0.0f || w < wNear)) {
                        wNear = w;
                    }
                }
            }
        }
        if (!(wNear > 0.0f)) {
            continue;
        }
        for (mi = 0; mi < WALL_RING && mi < (int)sWallSeq; mi++) { /* from the newest back */
            const WallMesh *m = &sWallRing[(sWallSeq - 1 - (uint32_t)mi) % WALL_RING], *p = m;
            float cam[3];
            int q, c, pi;
            /* The game hands the patch over once per camera it draws for (both, in a two-player battle, also when
               only one view is shown): this picture's are those with the matrix its scenery is drawn with. Each
               once (the newest). */
            for (pi = 0; pi < (int)nscreens && memcmp(screens[pi], m->S, sizeof(m->S)) != 0; pi++) {
            }
            if (pi == (int)nscreens) {
                continue;
            }
            for (pi = 0; pi < mi; pi++) {
                const WallMesh *o = &sWallRing[(sWallSeq - 1 - (uint32_t)pi) % WALL_RING];
                if (o->key == m->key && o->culled == m->culled && memcmp(o->S, m->S, sizeof(m->S)) == 0) {
                    break;
                }
            }
            if (pi < mi) {
                continue;
            }
            used++;
            /* the same patch a tick before: the one handed over last before this one for the same camera */
            for (pi = mi + 1; pi < WALL_RING && pi < (int)sWallSeq; pi++) {
                const WallMesh *o = &sWallRing[(sWallSeq - 1 - (uint32_t)pi) % WALL_RING];
                if (o->key == m->key && o->second == m->second && o->culled == m->culled) {
                    p = o;
                    break;
                }
            }
            for (c = 0; c < 3; c++) {
                cam[c] = p->cam[c] + (m->cam[c] - p->cam[c]) * t;
            }
            for (q = 0; q < m->nq; q++) {
                WallPt w[4];
                int j;
                for (j = 0; j < 4; j++) {
                    int vi = m->idx[q][j];
                    const float *a, *b;
                    float as, at;
                    if (vi < 0 || vi >= 24) {
                        break;
                    }
                    a = p->v[vi];
                    b = m->v[vi];
                    as = a[8];
                    at = a[9];
                    /* (the texture's scroll starts again at a whole repeat: the same place, one further) */
                    if (b[8] - as > 0.5f) { as += 1.0f; } else if (b[8] - as < -0.5f) { as -= 1.0f; }
                    if (b[9] - at > 0.5f) { at += 1.0f; } else if (b[9] - at < -0.5f) { at -= 1.0f; }
                    for (c = 0; c < 3; c++) {
                        w[j].p[c] = a[c] + (b[c] - a[c]) * t;
                    }
                    w[j].p[3] = 1.0f;
                    w[j].s = as + (b[8] - as) * t;
                    w[j].t = at + (b[9] - at) * t;
                    for (c = 0; c < 4; c++) {
                        w[j].col[c] = a[12 + c] + (b[12 + c] - a[12 + c]) * t;
                    }
                }
                if (j < 4) {
                    continue;
                }
                if (m->culled) { /* only the quads that face the camera, as the game decides it */
                    float e1[3], e2[3], nrm[3], dv[3];
                    for (c = 0; c < 3; c++) {
                        e1[c] = w[1].p[c] - w[0].p[c];
                        e2[c] = w[2].p[c] - w[1].p[c];
                        dv[c] = w[1].p[c] - cam[c];
                    }
                    nrm[0] = e2[1] * e1[2] - e2[2] * e1[1];
                    nrm[1] = e2[2] * e1[0] - e2[0] * e1[2];
                    nrm[2] = e2[0] * e1[1] - e2[1] * e1[0];
                    if (!(nrm[0] * dv[0] + nrm[1] * dv[1] + nrm[2] * dv[2] < 0.0f)) {
                        continue;
                    }
                }
                {
                    WallPt ta[3] = {w[0], w[1], w[2]}, tb[3] = {w[2], w[1], w[3]};
                    /* Two fighters at the same stretch of the wall: two patches in one surface. In the game, which
                       of them a pixel shows over the other falls to the last bit of its depth, triangle by triangle;
                       drawn here the bits fall differently and the wall changed its shade in triangles from the real
                       picture to the in-between one. So each patch is drawn a few depth steps in front of the one
                       before it (every later one is then drawn over the earlier, everywhere), and the tick's real
                       picture gets the wall drawn this way too (interp_wall_real), so that the pictures agree. */
                    made += wall_tri(out + made, room - made, m, ta, wNear, Dt, 4.0f * (float)(WALL_RING - mi));
                    made += wall_tri(out + made, room - made, m, tb, wNear, Dt, 4.0f * (float)(WALL_RING - mi));
                }
            }
        }
        if (getenv("BT3_INTERP_WALLLOG") != NULL) {
            fprintf(stderr, "wall: frame %u view %d of %d: %d patches are this view's, %u vertices made, nearest w %.2f\n", gGsFrame, k, nids, used, made, wNear);
        }
        if (used == 0) {
            continue; /* none of the patches is this view's: its wall stays this tick's */
        }
        /* the tick's own wall triangles of this view give way: the first of its draws takes the new ones, the
           others (and the first, if there is nothing to show) are drawn as nothing */
        for (n = 0; n < gsDrawCount; n++) {
            GsDraw *d = &gsDraws[n];
            uint32_t j;
            if (!d->wall || d->vu || d->native || d->count < 3 || INTERP_SCISSOR_ID(d) != ids[k]) {
                continue;
            }
            if (first < 0 && made > 0 && sWallPatches < WALL_MAX) {
                first = (int)n;
                sWallPatch[sWallPatches].draw = n;
                sWallPatch[sWallPatches].first = d->first;
                sWallPatch[sWallPatches].count = d->count;
                sWallPatches++;
                d->first = gsVertCount;
                d->count = made;
                gsVertCount += made;
                continue;
            }
            for (j = 1; j < d->count; j++) {
                buf[d->first + j] = buf[d->first];
            }
        }
    }
}

static void interp_build_verts(float t) {
    uint32_t i, lo = 0;
    int staticKind = 0;
    static unsigned forFrame = ~0u;

    if (forFrame != gGsFrame) {
        forFrame = gGsFrame;
        interp_kinds_follow();
        interp_static_kinds();
    }

    memcpy(sInterpBlendVerts, gsVerts, gsVertCount * sizeof(Vtx));
    memset(sInterpPrimUsed, 0, sInterpPrevPrimCount);
    for (i = 0; i < sInterpPrimCount;) {
        uint32_t sig = sInterpPrims[i].sig, end = i, pEnd, r;

        while (end < sInterpPrimCount && sInterpPrims[end].sig == sig) { end++; }
        while (lo < sInterpPrevPrimCount && sInterpPrevPrims[lo].sig < sig) { lo++; }
        pEnd = lo;
        while (pEnd < sInterpPrevPrimCount && sInterpPrevPrims[pEnd].sig == sig) { pEnd++; }
        if (!interp_view_select(sInterpPrims[i].view)) { /* a cut in this piece's view: it stays this picture's */
            i = end;
            lo = pEnd;
            continue;
        }
        gInterpTris += end - i;
        /* Is this kind of piece something that stands still in the world (the translucent wall at the edge of the
           map, drawn as a grid of like tiles; marks on the ground)? Then every piece of it goes by the camera's
           change, exactly. (Paired by nearness, a tile of the wall found its neighbour, and as the tiles shown
           change with where the fighters are, parts of the wall stood a tile off in the in-between pictures: a break
           across it that came and went.) It is known by this: taken back by the camera's change, the pieces land
           on pieces of the previous picture, corner for corner. Only asked while the camera moves: when it stands,
           everything would pass. */
        staticKind = 0;
        if (pEnd > lo && !sInterpPrims[i].flat2d && sInterpHaveD) { /* (also while the camera stands: what lands then did not move) */
            uint32_t stepS = (end - i) / 24 ? (end - i) / 24 : 1, tested = 0, okS = 0, rs, j;
            for (rs = 0; rs < end - i; rs += stepS) {
                const InterpPrim *c = &sInterpPrims[i + rs];
                const Vtx *cv = &gsVerts[c->first];
                float px[INTERP_PIECE_MAX * 3], py[INTERP_PIECE_MAX * 3], pz;
                int k, nv = c->tris * 3, can = 1, found = 0;
                for (k = 0; k < nv && can; k++) {
                    can = interp_reproject(&cv[k], &px[k], &py[k], &pz);
                }
                if (!can) {
                    continue;
                }
                tested++;
                for (j = lo; j < pEnd && !found; j++) {
                    const Vtx *pv = &sInterpPrevVerts[sInterpPrevPrims[j].first];
                    for (k = 0; k < nv; k++) {
                        if (fabsf(pv[k].x - px[k]) > 1.0f || fabsf(pv[k].y - py[k]) > 1.0f) {
                            break;
                        }
                    }
                    found = k == nv;
                }
                okS += found;
            }
            /* (half of them is enough: the tiles of the wall that are shown change from picture to picture, and
               the new ones have nothing to land on) */
            staticKind = okS >= 1 && okS * 2 >= tested;
            if (getenv("BT3_INTERP_DUMP") != NULL && (int)gGsFrame == atoi(getenv("BT3_INTERP_DUMP"))) {
                const InterpPrim *c = &sInterpPrims[i];
                const Vtx *cv = &gsVerts[c->first];
                float bx = 0.0f, by = 0.0f, bz = 0.0f, bd = 1e9f;
                int can = interp_reproject(&cv[0], &bx, &by, &bz);
                for (j = lo; j < pEnd; j++) {
                    const Vtx *pv = &sInterpPrevVerts[sInterpPrevPrims[j].first];
                    float dd = fabsf(pv[0].x - bx) + fabsf(pv[0].y - by);
                    if (dd < bd) { bd = dd; }
                }
                fprintf(stderr, "kind %08x tris %d: %u now, %u before; tested %u, landed %u; first corner %.1f,%.1f q %.5f -> by the camera %.1f,%.1f (%d), nearest first corner before %.1f away\n", c->kind, c->tris, end - i, pEnd - lo, tested, okS,
                        cv[0].x, cv[0].y, cv[0].q, bx, by, can, bd);
            }
        }
        {
            int e = interp_kind_find(sInterpPrims[i].kind, 0);
            int byCorners = e >= 0 && sInterpKinds[e].isStatic;
            if (getenv("BT3_INTERP_DUMP") != NULL && (int)gGsFrame == atoi(getenv("BT3_INTERP_DUMP")) && e >= 0) {
                fprintf(stderr, "  kind %08x by corners: %u pieces, %u corners tested, %u landed -> %d (by pieces %d)\n", sInterpPrims[i].kind, sInterpKinds[e].count, sInterpKinds[e].tested, sInterpKinds[e].landed, byCorners, staticKind);
            }
            if (byCorners && !staticKind) {
                /* all of them, also those with nothing like them before */
                uint32_t r3;
                sInterpTrust = 1;
                for (r3 = 0; r3 < end - i; r3++) {
                    if (interp_piece_camera(&sInterpPrims[i + r3], t)) {
                        gInterpTrisCamera++;
                        gInterpStatic++;
                    }
                }
                sInterpTrust = 0;
                i = end;
                lo = pEnd;
                continue;
            }
        }
        if (pEnd == lo) {
            gInterpWhy[0] += end - i;
            for (r = 0; sInterpHaveD && r < end - i; r++) {
                if (!sInterpPrims[i + r].flat2d && interp_piece_camera(&sInterpPrims[i + r], t)) {
                    gInterpTrisCamera++;
                }
            }
        }
        for (r = 0; pEnd > lo && r < end - i; r++) {
            const InterpPrim *c = &sInterpPrims[i + r];
            const Vtx *cv = &gsVerts[c->first];
            /* the same place in the previous run, counted from the nearer end (births and deaths happen at one) */
            uint32_t n = end - i, m = pEnd - lo;
            uint32_t at = r < n / 2 || n > m + r ? (r < m ? r : m - 1) : m - (n - r);
            uint32_t from = at > INTERP_WINDOW ? at - INTERP_WINDOW : 0, to = at + INTERP_WINDOW + 1 < m ? at + INTERP_WINDOW + 1 : m, j;
            int best = -1, k, sawFar = 0, sawUv = 0, nv = c->tris * 3, big = 0;
            float bestD = 0.0f, ex[INTERP_PIECE_MAX * 3], ey[INTERP_PIECE_MAX * 3];

            if (staticKind) {
                sInterpTrust = 1;
                if (interp_piece_camera(c, t)) {
                    gInterpTrisCamera++;
                    gInterpStatic++;
                }
                sInterpTrust = 0;
                continue;
            }

            /* Big pieces and pieces cut off at the edge of the screen are scenery the game transforms itself (the
               sky's panels): cut differently every picture, so "the nearest like piece" is another panel or another
               cut of it, and panels blended towards different partners leave streaks between them. They stand still
               in the world: the camera's change says exactly where each of their corners was. */
            if (!c->flat2d && sInterpHaveD) {
                float x0 = cv[0].x, x1 = x0, y0 = cv[0].y, y1 = y0;
                for (k = 1; k < nv; k++) {
                    if (cv[k].x < x0) { x0 = cv[k].x; } if (cv[k].x > x1) { x1 = cv[k].x; }
                    if (cv[k].y < y0) { y0 = cv[k].y; } if (cv[k].y > y1) { y1 = cv[k].y; }
                }
                if (x0 < -8.0f || y0 < -8.0f || x1 > 520.0f || y1 > 456.0f || (x1 - x0) * (y1 - y0) > 6000.0f) {
                    int okc = interp_piece_camera(c, t);
                    if (getenv("BT3_INTERP_DUMP") != NULL && (int)gGsFrame == atoi(getenv("BT3_INTERP_DUMP"))) {
                        fprintf(stderr, "big piece kind %08x tris %d at %.0f,%.0f..%.0f,%.0f q %.5f..%.5f: by the camera %d\n", c->kind, c->tris, x0, y0, x1, y1, cv[0].q, cv[nv - 1].q, okc);
                    }
                    if (okc) {
                        gInterpTrisCamera++;
                        continue;
                    }
                }
            }

            /* How far a partner may be: with room for what the camera does to the picture (while it turns fast,
               everything is far on the screen, and nothing was blended). Not by taking the camera's change out of
               each corner: effects that belong to a fighter are in the fighters' projection, which that change does
               not fit. */
            {
                float bx0 = cv[0].x, bx1 = bx0, by0 = cv[0].y, by1 = by0;
                for (k = 0; k < nv; k++) {
                    ex[k] = cv[k].x;
                    ey[k] = cv[k].y;
                    if (cv[k].x < bx0) { bx0 = cv[k].x; } if (cv[k].x > bx1) { bx1 = cv[k].x; }
                    if (cv[k].y < by0) { by0 = cv[k].y; } if (cv[k].y > by1) { by1 = cv[k].y; }
                }
                big = (bx1 - bx0) * (by1 - by0) > 25000.0f;
            }
            for (j = from; j < to; j++) {
                const Vtx *pv;
                float d = 0.0f, far = 0.0f;
                if (sInterpPrimUsed[lo + j]) {
                    continue;
                }
                pv = &sInterpPrevVerts[sInterpPrevPrims[lo + j].first];
                if (!big) { /* (or the partner is such a sheet) */
                    float bx0 = pv[0].x, bx1 = bx0, by0 = pv[0].y, by1 = by0;
                    for (k = 1; k < nv; k++) {
                        if (pv[k].x < bx0) { bx0 = pv[k].x; } if (pv[k].x > bx1) { bx1 = pv[k].x; }
                        if (pv[k].y < by0) { by0 = pv[k].y; } if (pv[k].y > by1) { by1 = pv[k].y; }
                    }
                    if ((bx1 - bx0) * (by1 - by0) > 25000.0f) {
                        continue;
                    }
                }
                for (k = 0; k < nv; k++) {
                    float dx = fabsf(pv[k].x - ex[k]), dy = fabsf(pv[k].y - ey[k]);
                    d += dx + dy;
                    if (dx > far) { far = dx; }
                    if (dy > far) { far = dy; }
                }
                /* 2D art moves only a little or not at all: the digits of a number that changes are the same few
                   glyphs in new places, and the nearest "same glyph" is a different digit of the old number (the
                   damage counter lost digits in the in-between pictures) */
                /* A piece that covers a large part of the screen (a sheet of dust or a flash near the camera) is
                   blended only if it hardly moved: half way between two such sheets is a veil over everything. */
                if (far > (c->flat2d ? INTERP_FAR_2D : big ? 12.0f : INTERP_FAR + 1.5f * sInterpCamMove)) {
                    sawFar = 1;
                    continue;
                }
                if (c->flat2d && (fabsf(pv[0].s - cv[0].s) > 0.01f || fabsf(pv[0].t - cv[0].t) > 0.01f || fabsf(pv[2].s - cv[2].s) > 0.01f ||
                                  fabsf(pv[2].t - cv[2].t) > 0.01f)) {
                    sawUv = 1;
                    continue;
                }
                if (best < 0 || d < bestD) {
                    best = (int)j;
                    bestD = d;

                }
            }
            if (best >= 0 && bestD > 4.0f * (float)nv) {
                /* The partner must want this piece too: if another piece of this picture lies clearly nearer to it,
                   it is that one's, and this piece has none (a tile of the sea that came into view, or one cut off
                   at the screen's edge into another number of triangles: paired with a tile some way off, it stood
                   half way to it for one picture, a blue square on the beach). */
                const Vtx *pv = &sInterpPrevVerts[sInterpPrevPrims[lo + best].first];
                uint32_t n = end - i, r0 = r > INTERP_WINDOW ? r - INTERP_WINDOW : 0, r1 = r + INTERP_WINDOW + 1 < n ? r + INTERP_WINDOW + 1 : n, r2;
                for (r2 = r0; r2 < r1; r2++) {
                    const Vtx *ov2 = &gsVerts[sInterpPrims[i + r2].first];
                    float d2 = 0.0f;
                    if (r2 == r) {
                        continue;
                    }
                    for (k = 0; k < nv && d2 < bestD * 0.6f; k++) {
                        d2 += fabsf(pv[k].x - ov2[k].x) + fabsf(pv[k].y - ov2[k].y);
                    }
                    if (d2 < bestD * 0.6f) {
                        best = -1;
                        gInterpNotMutual++;
                        break;
                    }
                }
            }
            if (best >= 0) {
                const Vtx *pv = &sInterpPrevVerts[sInterpPrevPrims[lo + best].first];
                Vtx *ov = &sInterpBlendVerts[c->first];
                sInterpPrimUsed[lo + best] = 1;
                if (bestD != 0.0f && getenv("BT3_INTERP_DUMP") != NULL && (int)gGsFrame == atoi(getenv("BT3_INTERP_DUMP"))) {
                    float x0 = 1e9f, x1 = -1e9f, y0 = 1e9f, y1 = -1e9f, px0 = 1e9f, px1 = -1e9f, py0 = 1e9f, py1 = -1e9f;
                    for (k = 0; k < nv; k++) {
                        if (cv[k].x < x0) { x0 = cv[k].x; } if (cv[k].x > x1) { x1 = cv[k].x; }
                        if (cv[k].y < y0) { y0 = cv[k].y; } if (cv[k].y > y1) { y1 = cv[k].y; }
                        if (pv[k].x < px0) { px0 = pv[k].x; } if (pv[k].x > px1) { px1 = pv[k].x; }
                        if (pv[k].y < py0) { py0 = pv[k].y; } if (pv[k].y > py1) { py1 = pv[k].y; }
                    }
                    fprintf(stderr, "piece sig %08x tris %d flat %d rank %u/%u<-%u/%u now %.0f,%.0f..%.0f,%.0f before %.0f,%.0f..%.0f,%.0f d %.0f\n", c->sig, c->tris, c->flat2d,
                            r, end - i, (unsigned)best, pEnd - lo, x0, y0, x1, y1, px0, py0, px1, py1, bestD);
                }
                bestD = 0.0f;
                for (k = 0; k < nv; k++) {
                    bestD += fabsf(pv[k].x - cv[k].x) + fabsf(pv[k].y - cv[k].y);
                }
                if (bestD != 0.0f) {
                    for (k = 0; k < nv; k++) {
                        ov[k].x = pv[k].x + (cv[k].x - pv[k].x) * t;
                        ov[k].y = pv[k].y + (cv[k].y - pv[k].y) * t;
                        ov[k].z = pv[k].z + (cv[k].z - pv[k].z) * t;
                        /* (the texture coordinates stay this picture's: a puff of an explosion shows another cell of
                           its animated texture every picture, and half way between two cells is a square of both) */
                    }
                    gInterpTrisBlended++;
                } else {
                    gInterpWhy[3]++;
                }
            } else {
                gInterpWhy[sawUv ? 2 : sawFar ? 1 : 4]++;
                /* no partner (new, or too fast): at least the camera's change is known */
                if (!c->flat2d && sInterpHaveD && interp_piece_camera(c, t)) {
                    gInterpTrisCamera++;
                }
            }
        }
        i = end;
        lo = pEnd;
    }
}

static void interp_remember(void) {
    {
        InterpPrim *swap = sInterpPrevPrims;
        sInterpPrevPrims = sInterpPrims;
        sInterpPrims = swap;
        sInterpPrevPrimCount = sInterpPrimCount;
        memcpy(sInterpPrevVerts, gsVerts, gsVertCount * sizeof(Vtx));
        sInterpPrevVertCount = gsVertCount;
    }
    memcpy(sInterpPrev, gsVuUni, gsVuUniCount * sizeof(Vu0Uniform));
    memcpy(sInterpPrevSig, sInterpSig, gsVuUniCount * sizeof(uint32_t));
    memcpy(sInterpPrevObject,sInterpObject,gsVuUniCount*sizeof(uint32_t));
    memcpy(sInterpPrevKind, sInterpKind, gsVuUniCount * sizeof(uint16_t));
    memcpy(sInterpPrevBlkView, sInterpBlkView, gsVuUniCount * sizeof(uint32_t));
    memcpy(sInterpPrevRep, sInterpRep, gsVuUniCount * sizeof(sInterpRep[0]));
    sInterpPrevCount = gsVuUniCount;
}

/* BT3_PRESENT_LOG=<file>: one line per picture shown: time in microseconds, kind (B in-between, R the real one
   after it, S a picture shown alone), the vertical blank count. For measuring how evenly the pictures come. */
static void interp_present_log(char kind) {
    static FILE *fp;
    static int tried;
    extern unsigned gPortVBlanks;

    if (!tried) {
        tried = 1;
        fp = getenv("BT3_PRESENT_LOG") != NULL ? fopen(getenv("BT3_PRESENT_LOG"), "w") : NULL;
        if (fp != NULL) {
            setvbuf(fp, NULL, _IOLBF, 0); /* (whole lines: a run that is ended from outside keeps what it had) */
        }
    }
    if (fp != NULL) {
        fprintf(fp, "%llu %c %u\n", (unsigned long long)(gpu_now() / 1000ull), kind, gPortVBlanks);
    }
}

/* How many pictures a tick is shown as: 1 = the game's own (30 a second), 2 = one in-between picture (60), 4 = three
   (120), 8 = seven (240). The setting "interp" is 0..3. */
static int interp_steps(void) {
    return gsInterp <= 0 ? 1 : gsInterp == 1 ? 2 : gsInterp == 2 ? 4 : 8;
}

extern int GsGpu_ZeroFgActive(void);
extern void GsGpu_ZeroFgSetFirstPhase(float phase);
extern void GsGpu_ZeroFgReset(void);
extern int GsGpu_ZeroFgShow(float phase, int cut);
static int sZfgNext, sZfgSteps;
static uint64_t sZfgShownAt, sZfgTickNs, sZfgTookNs;

/* Changing resolution retires attachments used by every saved picture.
 * Do not replay that picture, or pair its geometry with the next resolution. */
static void interp_scale_changed(void) {
    sInterpNext = 0;
    sInterpRepeat = 0;
    sInterpPrevCount = 0;
    sInterpPrevPrimCount = 0;
    sInterpPrevVertCount = 0;
    sZfgNext = 0;
    GsGpu_ZeroFgReset();
    memset(&sInterpSaved, 0, sizeof(sInterpSaved));
}

static void interp_counts_restore(void) {
    int i;

    gsVertCount = sInterpSaved.verts;
    gsVuVertCount = sInterpSaved.vuVerts;
    gsVuIdxCount = sInterpSaved.vuIdx;
    gsVuUniCount = sInterpSaved.vuUni;
    gsDrawCount = sInterpSaved.draws;
    gsAnchor = sInterpSaved.anchor;
    gsSkipped = sInterpSaved.skipped;
    gsNative = sInterpSaved.native;
    gsOverlayCount = sInterpSaved.ovlCount;
    gsOverlayOn = sInterpSaved.ovlOn;
    gsBattleHudStart = sInterpSaved.hudStart;
    gsMergeFloor = sInterpSaved.mergeFloor;
    memcpy(gsOverlayFrom, sInterpSaved.ovlFrom, sizeof(gsOverlayFrom));
    memcpy(gsOverlayTo, sInterpSaved.ovlTo, sizeof(gsOverlayTo));
    for (i = 0; i < gsTargetCount && i < MAX_TARGETS; i++) {
        gsTargets[i].draws = sInterpSaved.tdraws[i];
    }
}

/* A machine that cannot show the asked number of pictures in the time of a tick gets fewer of them, or none: each
   in-between picture costs what a real one does, so asking for more than fit made the whole game run slowly (on
   an integrated GPU at 8x and "240": a picture every 186 ms, the fight at an eighth of its speed), and every
   in-between picture, its faults included, then stood for that long. sInterpCostNs: what showing one picture
   takes, smoothed; sInterpCap: the most pictures a 33 ms tick may have now (8, 4, 2 or 1). */
static uint64_t sInterpCostNs;
static void interp_forget(void) {
    sInterpNext = sInterpPrevCount = sInterpPrevPrimCount = sInterpPrevVertCount = 0;
    sInterpHaveCam = sInterpHaveD = sInterpHaveDt = 0;
    sInterpViewCount = 0;
    sInterpViewLoaded = -1;
}
static int sInterpCap = 8;
static unsigned sInterpLate; /* ticks in a row the game itself was more than a blank behind with in-between pictures */

/* The player chose smooth motion or ZeroFG again (ui_android.inc): measured from the full count, not from a cap a
   heavy scene left. */
void GsGpu_InterpReset(void) {
    sInterpCap = 8;
    sInterpCostNs = 0;
    sInterpLate = 0;
    sZfgNext = 0;
    GsGpu_ZeroFgReset();
}

static void interp_cost(uint64_t ns) {
    extern int Port_PaceBehindUs(void);         /* plat_stub.c */
    extern unsigned long long Port_BlankNs(void);
    static int told;
    int was = sInterpCap;
    /* What the pictures of a tick may take. With the render thread they have nearly all of it, as the game computes
       the next tick beside them; 70% was the one-thread budget and cut a Galaxy S22 to 30 pictures a second for ~50 s
       at 100% speed (a picture in 11.7 ms, 1.1.0). */
    uint64_t budget = gsOnRenderThread ? 33366700ull * 94 / 100 : 33366700ull * 7 / 10;
    unsigned lateLim = gsOnRenderThread ? 45 : 30;

    {   /* Not the first pictures of a run: they create the pipelines and load what the first screens need, and
           took long enough on any machine to switch the in-between pictures off for a moment and say so (seen in
           the user's log on a fast graphics card: "shows a picture in 12.0 ms" at the logos). */
        static unsigned seen;
        if (seen < 300) {
            seen++;
            return;
        }
    }
    if (ns > 100000000ull) { /* (one long pause, a load or a stall, does not count for more than this) */
        ns = 100000000ull;
    }
    sInterpCostNs = sInterpCostNs == 0 ? ns : (sInterpCostNs * 7 + ns) / 8;
    if (getenv("BT3_INTERP_NOCAP") != NULL) {
        return;
    }
    /* down when the pictures take more than the budget, or when the game itself stays more than a blank behind
       its grid for ~half a second with in-between pictures (they are what slows it: a Poco F7 fought at 78-88% with
       two pictures a tick and at 94-97% with one, 1.1.0; frame skipping, when on, catches up first and this does not
       come); up again when one step more would take less than 70% of the budget and the game is on time */
    while (sInterpCap > 1 && sInterpCostNs * (uint64_t)sInterpCap > budget) {
        sInterpCap /= 2;
    }
    sInterpLate = sInterpCap > 1 && Port_PaceBehindUs() > (int)(Port_BlankNs() / 1000ull) ? sInterpLate + 1 : 0;
    if (sInterpLate >= lateLim) {
        sInterpCap /= 2;
        sInterpLate = 0;
    }
    if (sInterpCap == was && sInterpCap < 8 && sInterpLate == 0 && sInterpCostNs * (uint64_t)sInterpCap * 2 < budget * 7 / 10) {
        sInterpCap *= 2;
    }
    /* every change that matters to what is shown (a cap above the steps asked for changes nothing): the swinging
       players report; at most 40 lines a run */
    if (sInterpCap != was && (sInterpCap < interp_steps() || was < interp_steps()) && told < 40) {
        told++;
        fprintf(stderr, "bt3: smooth motion: at most %d pictures a tick now (a picture in %.1f ms, the game %s)%s\n", sInterpCap,
                (double)sInterpCostNs / 1000000.0, sInterpCap > was ? "on time" : "behind or the pictures too slow",
                told == 40 ? "; no more of these lines" : "");
    }
}

/* Shows picture `step` of the tick's sInterpSteps: the list replayed `step / steps` of the way from the previous
   tick; the last one is the tick itself. The recorded list has to be in place (interp_counts_restore). */
static void interp_show(int step) {
    if (step >= 2) {
        gDrawStartNs = SDL_GetTicksNS(); /* Phase 3: exclude VBlank sleep between interp steps from DRS workMs */
    }
    if (sInterpRepeat) {
        /* A tick the in-between pictures could not be made for (a camera cut, a new scene): its own picture again, at
           the moments they would have been shown. The same picture as before (the eye sees the cut either way), but
           pictures keep coming at the same rate: a frame counter's lows, and a display that follows the pictures'
           rate (G-Sync, FreeSync), no longer see a tick's worth of nothing at every cut. */
        uint64_t t0 = gpu_now();
        sBackend->frameEnd();
        interp_cost(gpu_now() - t0);
        interp_present_log(step < sInterpSteps ? 'D' : 'R');
        if (step >= sInterpSteps) {
            sInterpRepeat = 0;
        }
        return;
    }
    if (step < sInterpSteps) {
        Vu0Uniform *real = gsVuUni;
        Vtx *realVerts = gsVerts;
        float t = getenv("BT3_INTERP_T") != NULL ? (float)atof(getenv("BT3_INTERP_T")) : (float)step / (float)sInterpSteps;

        if (step > 1) {
            interp_build(t, 0); /* (the first was built to decide whether the tick can be blended at all) */
        }
        if (getenv("BT3_INTERP_STEPLOG") != NULL) {
            fprintf(stderr, "step %d of %d, t %.3f, frame %u\n", step, sInterpSteps, t, gGsFrame);
        }
        if (getenv("BT3_INTERP_3D") == NULL) { /* (BT3_INTERP_3D=1: the vertex programs' draws only, as the first prototype) */
            interp_build_verts(t);
            interp_wall(t);
            gsVerts = sInterpBlendVerts;
        }
        gsVuUni = sInterpBlend;
        if (getenv("BT3_INTERP_REALONLY") == NULL) { /* (testing: only the ticks' real pictures are shown, numbered as without in-between pictures) */
            uint64_t t0 = gpu_now();
            sBackend->frameEnd();
            interp_cost(gpu_now() - t0);
        } else {
            gsVertCount = gsVuVertCount = gsVuIdxCount = gsVuUniCount = gsDrawCount = 0; GsDraw_OverlayReset(); /* (as the back end leaves them) */
        }
        interp_wall_restore();
        gsVuUni = real;
        gsVerts = realVerts;
        interp_present_log('B');
        gInterpShown++;
    } else {
        interp_remember(); /* (only now: the in-between pictures were built from the previous tick's copy) */
        interp_wall_real();
        {
            uint64_t t0 = gpu_now();
            sBackend->frameEnd();
            interp_cost(gpu_now() - t0);
        }
        interp_wall_restore();
        interp_present_log('R');
        scale_apply();
        menu_labels_apply();
    }
}

/* The tick's pictures after the first. They are due at even distances over the tick (33.4 ms / steps), counted from
   when the first was shown: that is when the game had finished computing the tick, a millisecond or two after a
   vertical blank, so "at the next blank" came too early (measured with one in-between picture: 15 ms after it, then
   18 ms to the next). Called from Port_VBlank before it waits for the blank (`ahead` = what may be waited for here:
   the pictures that fall before the blank) and after (those at it).
   all = 1: the game is back with a new tick: what is left is dropped, except the tick's real picture. */
/* The next of the tick's pictures (the in-between ones, then the real one). 0: BT3_INTERP_ONLY ended them there. */
static int interp_show_next(void) {
    if (sInterpNext == sInterpSteps && getenv("BT3_INTERP_ONLY") != NULL) {
        sInterpNext = 0; /* testing: only in-between pictures are shown (so a screenshot holds one) */
        sInterpRepeat = 0;
        interp_counts_restore();
        interp_remember();
        gsVertCount = gsVuVertCount = gsVuIdxCount = gsVuUniCount = gsDrawCount = 0; GsDraw_OverlayReset();
        return 0;
    }
    interp_counts_restore();
    {
        int step = sInterpNext;
        sInterpNext = step == sInterpSteps ? 0 : step + 1;
        interp_show(step);
    }
    return 1;
}

/* When the tick's next picture is due. */
static uint64_t interp_due(void) {
    uint64_t due = sInterpBlendShown + (uint64_t)(sInterpNext - 1) * (sInterpTickNs / (uint64_t)sInterpSteps);
    return due > sInterpBlendTook ? due - sInterpBlendTook : 0; /* (replaying the list takes that long again) */
}

/* With the render thread (BT3_GS_THREAD) the tick's pictures after the first are its: it shows each when it is due,
   right after the list, while the game computes the next tick (the game's thread does not call the pump then).
   When the game hands its next list over early, GsGpu_InterpHurry: the real picture at once, as the pump's `all`. */
static volatile int sInterpHurry;
void GsGpu_InterpHurry(int on) { /* (1 from the game's thread; 0 by the render thread as it starts a list: a hurry is for
                                    the list it is running, not one that comes after it) */
    __atomic_store_n(&sInterpHurry, on, __ATOMIC_RELEASE);
}
static uint64_t zfg_due(void) {
    uint64_t stepNs = sZfgSteps > 0 ? (sZfgTickNs / (uint64_t)sZfgSteps) : 16683350ull;
    uint64_t due = sZfgShownAt + (uint64_t)(sZfgNext - 1) * stepNs;
    return due > sZfgTookNs ? due - sZfgTookNs : 0;
}

static void zfg_show_next(void) {
    int step = sZfgNext;
    uint64_t t0;
    float phase;
    if (step <= 0 || step > sZfgSteps) {
        sZfgNext = 0;
        return;
    }
    sZfgNext = (step >= sZfgSteps) ? 0 : step + 1;
    phase = (step >= sZfgSteps) ? 1.0f : (float)step / (float)sZfgSteps;
    t0 = gpu_now();
    GsGpu_ZeroFgShow(phase, 0);
    {
        uint64_t took = gpu_now() - t0;
        if (took > 4000000ull) { took = 4000000ull; }
        sZfgTookNs = sZfgTookNs == 0 ? took : (sZfgTookNs * 3 + took) / 4;
    }
}

void GsGpu_InterpRun(void) {
    extern void PortInput_Pump(void); /* gs_input.c: the window's events (the window is this thread's) */
    while (sInterpNext != 0 && sBackend != NULL) {
        uint64_t due = interp_due(), now;
        if (getenv("BT3_UNCAPPED") == NULL) {
            while ((now = gpu_now()) < due && !__atomic_load_n(&sInterpHurry, __ATOMIC_ACQUIRE)) {
                SDL_DelayPrecise(due - now < 1000000ull ? due - now : 1000000ull); /* (a millisecond at a time: a hurry is seen) */
                PortInput_Pump();
            }
        }
        if (__atomic_load_n(&sInterpHurry, __ATOMIC_ACQUIRE)) {
            sInterpNext = sInterpSteps; /* the game is back with its next tick: what is left is dropped, but the real picture */
        }
        if (!interp_show_next()) {
            break;
        }
    }
    while (sZfgNext != 0 && sBackend != NULL) {
        uint64_t due = zfg_due(), now;
        if (getenv("BT3_UNCAPPED") == NULL) {
            while ((now = gpu_now()) < due && !__atomic_load_n(&sInterpHurry, __ATOMIC_ACQUIRE)) {
                SDL_DelayPrecise(due - now < 1000000ull ? due - now : 1000000ull);
                PortInput_Pump();
            }
        }
        if (__atomic_load_n(&sInterpHurry, __ATOMIC_ACQUIRE)) {
            sZfgNext = sZfgSteps;
        }
        zfg_show_next();
    }
    __atomic_store_n(&sInterpHurry, 0, __ATOMIC_RELEASE);
}

void GsGpu_InterpPump(int ahead_ms, int all) {

    if ((sInterpNext == 0 && sZfgNext == 0) || sBackend == NULL || (Gs_RenderThreaded() && !Gs_OnRenderThread())) {
        return; /* (with the render thread the pictures are its: GsGpu_InterpRun) */
    }
    if (sZfgNext != 0 && sInterpNext == 0) {
        while (sZfgNext != 0) {
            uint64_t due = zfg_due(), now = gpu_now();
            if (all) {
                sZfgNext = sZfgSteps;
            } else if (getenv("BT3_UNCAPPED") == NULL) {
                if (ahead_ms < 0) {
                    extern int Port_VBlankUsLeft(void);
                    uint64_t left = (uint64_t)Port_VBlankUsLeft() * 1000ull, wait = now < due ? due - now : 0;
                    if (wait + sZfgTookNs + 500000ull > left) {
                        return;
                    }
                } else if (now < due && due - now > (uint64_t)ahead_ms * 1000000ull) {
                    return;
                }
                if (now < due) {
                    SDL_DelayPrecise(due - now);
                }
            }
            zfg_show_next();
        }
        return;
    }
    if (gsDrawCount != 0 || gsVertCount != 0 || gsVuUniCount != 0) {
        /* the game drew before the tick's pictures were shown: its new draws would be mixed into the kept list */
        static int said;
        if (!said) {
            said = 1;
            fprintf(stderr, "bt3: interp: draws recorded before the tick's pictures were shown; they are dropped\n");
        }
        sInterpNext = 0;
        return;
    }
    while (sInterpNext != 0) {
        uint64_t due = interp_due(), now = gpu_now();

        if (all) {
            sInterpNext = sInterpSteps;
        } else if (getenv("BT3_UNCAPPED") == NULL) {
            if (ahead_ms < 0) {
                /* before a vertical blank: only a picture that is shown and done with before the blank is due,
                   so that the blank (the game's clock: input, sound) is never made late */
                extern int Port_VBlankUsLeft(void);
                uint64_t left = (uint64_t)Port_VBlankUsLeft() * 1000ull, wait = now < due ? due - now : 0;
                if (wait + sInterpBlendTook + 700000ull > left) {
                    return;
                }
            } else if (now < due && due - now > (uint64_t)ahead_ms * 1000000ull) {
                return; /* not yet: at the next blank */
            }
            if (now < due) {
                SDL_DelayPrecise(due - now);
            }
        }
        if (!interp_show_next()) {
            return;
        }
    }
}

int GsGpu_BackendIsGl(void) {
    return sBackend == &sGlBackend;
}

void GsGpu_InterpFlush(void) { /* (the name Port_VBlank knew it by) */
    GsGpu_InterpPump(6, 0);
}

/* ---- frame skipping ------------------------------------------------------------------------------------------
 * The game advances one step per picture and knows no other clock, so a machine that needs longer than a tick
 * to show a picture ran the game itself slowly. When the game is more than a vertical blank behind its grid as a
 * picture is finished, the NEXT tick is computed without being drawn (its drawing is left out the way a re-run
 * frame's is: GS_NO_PICTURE) and nothing is shown for it; the grid (plat_stub.c: a blank that is already due is
 * not waited for) then catches up. At most kSkipMax ticks in a row, so that something is shown at least every
 * fifth tick; a machine too slow for that slows down as before. Setting "frame_skip" (F1, Video), on by default.
 * Only helps where the showing is what takes the time (a weak graphics chip), not the computing. */
int gsSkipFrame;
static int sSkipOn = -1, sSkipRun;
static unsigned sSkipped; /* (BT3_GS_VERBOSE) */

int GsDraw_FrameSkip(void) {
    if (sSkipOn < 0) {
        sSkipOn = getenv("BT3_FRAME_SKIP") != NULL ? atoi(getenv("BT3_FRAME_SKIP")) != 0 : Port_Setting("frame_skip", 1) != 0;
    }
    return sSkipOn;
}

void GsDraw_FrameSkipSet(int on) {
    sSkipOn = on != 0;
    Port_SettingSave("frame_skip", sSkipOn);
}

/* The game's own pace (100%), beside plat_stub.c's grid, which runs at the speed chosen: when its coming vertical
 * blank is due at that pace. Above 100% at the player's own speed, ticks are left out only to keep up with this one,
 * never to reach the faster grid: BT3 on a moto g31 at "Game speed" 150% (its menus too) left out up to four ticks in
 * five for it, a slideshow (1.1.0); there the game now goes as fast as it shows its pictures. Never more than a blank
 * ahead (time to spare in an easy scene is no credit for a heavy one after it); a tenth of a second behind (a
 * loading, a pause) starts it again from now, as the grid does. */
static uint64_t sOwnNext;
static unsigned sOwnBlanks;

static int own_pace_behind_us(void) {
    extern unsigned gPortLiveBlanks; /* plat_stub.c: the blanks the game went through (not re-runs) */
    const uint64_t blank = 16683350ull; /* (plat_stub.c BLANK_NS at 1000) */
    uint64_t t = gpu_now();

    sOwnNext += (uint64_t)(gPortLiveBlanks - sOwnBlanks) * blank;
    sOwnBlanks = gPortLiveBlanks;
    if (sOwnNext > t + blank || (t > sOwnNext && t - sOwnNext >= 100000000ull)) {
        sOwnNext = t + blank;
    }
    return t > sOwnNext ? (int)((t - sOwnNext) / 1000ull) : 0;
}

static void skip_decide(void) {
    extern int Port_PaceBehindUs(void);        /* plat_stub.c */
    extern int Port_SpeedMilli(void);          /* plat_stub.c: online the match's or the Tag room's, else the player's */
    extern int Port_NetSession(void);          /* net.c */
    extern int Port_TagNetwork(void), Port_TagLocalBattle(void); /* tag_team_net.c */
    extern volatile int gPortNetWindowClose;   /* (any picture the settings or online window waits for is shown) */
    extern int gPortOverlayOpen;
    extern int Port_TagCatchup(void);
    int behind = Port_PaceBehindUs(), late = (int)(Port_BlankNs() / 1000ull), own = own_pace_behind_us();
    int skip;

    /* (online, a match or a Tag room: its pace, as before; the Local Room and a fight against CPUs are the player's) */
    if (Port_SpeedMilli() > 1000 && !Port_NetSession() && !Port_NetActive() &&
        !(Port_TagBattleRenderActive() && Port_TagNetwork() && !Port_TagLocalBattle())) {
        behind = own;
        late = 16683;
    }
    skip = GsDraw_FrameSkip() && getenv("BT3_UNCAPPED") == NULL && getenv("BT3_SHOT") == NULL && !gPortOverlayOpen &&
           behind > late && sSkipRun < 4;

    /* Consume every authoritative simulation step after a local stall, but
     * render one complete picture per five steps while catching up. This is
     * separate from interpolation and does not reduce the chosen resolution. */
    if(Port_TagBattleRenderActive() && Port_TagCatchup() && !gPortOverlayOpen)
        skip=sSkipRun<4;

    if (getenv("BT3_SKIP_FORCE") != NULL) { /* testing: every other tick is left out, whatever the clock says */
        skip = sSkipRun == 0;
    }

    (void)gPortNetWindowClose;
    sSkipRun = skip ? sSkipRun + 1 : 0;
    sSkipped += (unsigned)skip;
    gsSkipFrame = skip;
    if (getenv("BT3_GS_VERBOSE") != NULL && gGsFrame % 120 == 0 && sSkipped != 0) {
        fprintf(stderr, "skip: %u ticks were not shown in the last 120 pictures (the game was %d.%d ms behind just now)\n", sSkipped, behind / 1000, behind / 100 % 10);
        sSkipped = 0;
    }
}

void GsGpu_FrameEnd(void) {
    if(Port_TagBattleRenderActive()){
        static int reported;
        if(!reported&&getenv("BT4_RENDER_TEST")&&getenv("BT4_TAG_RENDER_AUDIT")){
            reported=1;fprintf(stderr,"tag render audit: actor-identities=1 interpolation-requested=%d\n",gsInterp);
        }
    }
    sInGlowChain = 0; /* (a chain is always within one frame) */
    if (GS_RESIM) { /* a frame that is only being re-run: nothing was recorded, nothing is shown */
        return;
    }
    static unsigned sPackToldAt;
    if (gGsFrame % 600 == 0 && gGsFrame != 0 && gGsFrame != sPackToldAt && sTexPackOn && TexPack_Count() != 0) {
        sPackToldAt = gGsFrame;
        /* (the launcher reads it: a pack none of whose textures the game asked for, LastRun.kt) */
        fprintf(stderr, "bt3: texture pack: %u textures replaced so far\n", gGpuTexReplaced);
    }
    if (gsSkipFrame) {
        /* A skipped tick: nothing was recorded. The tick before's last pictures, if any are still waiting, are
           shown now (its real one); nothing can be blended over the gap, so the next tick has no in-between
           picture. */
        if (sInterpNext != 0) {
            GsGpu_InterpPump(0, 1);
        }
        sInterpPrevCount = 0;
        sInterpPrevPrimCount = 0;
        gsVertCount = gsVuVertCount = gsVuIdxCount = gsVuUniCount = gsDrawCount = 0; GsDraw_OverlayReset();
        skip_decide();
        return;
    }
    if(sPortraitFrame==gGsFrame)GsPortrait_Finalize(gsDraws,gsDrawCount,gsVerts,(float)SCALE);
    uint64_t t0 = gpu_now();
    if (sBackend != NULL) {
        int i;

        if (getenv("BT3_SCALE_FLIP") != NULL && atoi(getenv("BT3_SCALE_FLIP")) > 0 && gGsFrame % (unsigned)atoi(getenv("BT3_SCALE_FLIP")) == 0) {
            gsPendingScale4 = gsScale4 == 4 ? 5 : 4; /* testing: the resolution changes every N pictures (1x and 1.25x) */
        }
        if (sInterpNext != 0) { /* (pictures still waiting: the game did not reach its vertical blanks in between) */
            uint32_t verts = gsVertCount, vuVerts = gsVuVertCount, vuIdx = gsVuIdxCount, vuUni = gsVuUniCount, draws = gsDrawCount;
            /* cannot happen in the order the game works in (the list of the new tick is complete here); if it does,
               the old tick's pictures are gone with its list */
            if (verts != 0 || vuVerts != 0 || vuIdx != 0 || vuUni != 0 || draws != 0) {
                sInterpNext = 0;
            }
        }
        if (gsInterp < 0) {
            /* An explicit native-30 choice is not an obsolete profile. */
            gsInterp = getenv("BT3_INTERP") != NULL ? atoi(getenv("BT3_INTERP")) : Port_Setting("interp", 1);
            gsInterp = gsInterp < 0 ? 0 : gsInterp > 3 ? 3 : gsInterp;
            gsZeroFg = Port_Setting("zero_fg", 0);
            if (gsZeroFg != 2 && gsZeroFg != 3 && gsZeroFg != 4) gsZeroFg = 0;
            gsZeroFgProfile = Port_Setting("zero_fg_profile", 1);
            if (gsZeroFgProfile < 0 || gsZeroFgProfile > 2) gsZeroFgProfile = 1;
            if (gsZeroFg >= 2) gsInterp = 0;
        }
        /* Allocate the interpolation history only when it is actually enabled,
           including when enabled later from F1. Native rendering needs none. */
        if (interp_active() && sInterpPrev == NULL) {
            sInterpPrev = malloc(MAX_VU_UNIFORMS * sizeof(Vu0Uniform));
            sInterpBlend = malloc(MAX_VU_UNIFORMS * sizeof(Vu0Uniform));
            sInterpPrevSig = malloc(MAX_VU_UNIFORMS * sizeof(uint32_t));
            sInterpSig = malloc(MAX_VU_UNIFORMS * sizeof(uint32_t));
            sInterpPrevVerts = malloc(MAX_VERTS * sizeof(Vtx));
            sInterpBlendVerts = malloc(MAX_VERTS * sizeof(Vtx));
            sInterpPrevPrims = malloc(INTERP_MAX_PRIMS * sizeof(InterpPrim));
            sInterpPrims = malloc(INTERP_MAX_PRIMS * sizeof(InterpPrim));
            sInterpPrimUsed = malloc(INTERP_MAX_PRIMS);
            if(!sInterpPrev || !sInterpBlend || !sInterpPrevSig || !sInterpSig ||
               !sInterpPrevVerts || !sInterpBlendVerts || !sInterpPrevPrims || !sInterpPrims || !sInterpPrimUsed) {
                free(sInterpPrev);sInterpPrev=NULL;free(sInterpBlend);sInterpBlend=NULL;
                free(sInterpPrevSig);sInterpPrevSig=NULL;free(sInterpSig);sInterpSig=NULL;
                free(sInterpPrevVerts);sInterpPrevVerts=NULL;free(sInterpBlendVerts);sInterpBlendVerts=NULL;
                free(sInterpPrevPrims);sInterpPrevPrims=NULL;free(sInterpPrims);sInterpPrims=NULL;
                free(sInterpPrimUsed);sInterpPrimUsed=NULL;
                gsInterp=0;
                gsZeroFg=0;
                fprintf(stderr,"bt3: interpolation history allocation failed; using native presentation\n");
            }
        }
        {
            /* A scene the game shows at 60 a second (one vertical blank per picture: menus, the character select) has
               half the time per tick and needs half the pictures: none at "60", one at "120". How many blanks this
               tick will last is taken from the last one. */
            extern unsigned gPortVBlanks;
            unsigned blanks = gPortVBlanks - sInterpLastBlank;
            sInterpLastBlank = gPortVBlanks;
            blanks = blanks < 1 ? 1 : blanks > 2 ? 2 : blanks;
            sInterpSteps = (interp_steps() < sInterpCap ? interp_steps() : sInterpCap) * (int)blanks / 2;
            sInterpTickNs = (uint64_t)blanks * Port_BlankNs();
        }
        if (interp_active()) {
            interp_signatures(sInterpSig);
            sInterpPrimCount = interp_prims(sInterpPrims);
        }
        if (interp_active() && sInterpSteps > 1 && interp_build(getenv("BT3_INTERP_T") != NULL ? (float)atof(getenv("BT3_INTERP_T")) : 1.0f / (float)sInterpSteps, 1)) {
            uint64_t before;

            sInterpSaved.verts = gsVertCount;
            sInterpSaved.vuVerts = gsVuVertCount;
            sInterpSaved.vuIdx = gsVuIdxCount;
            sInterpSaved.vuUni = gsVuUniCount;
            sInterpSaved.draws = gsDrawCount;
            sInterpSaved.anchor = gsAnchor;
            sInterpSaved.skipped = gsSkipped;
            sInterpSaved.native = gsNative;
            sInterpSaved.ovlCount = gsOverlayCount;
            sInterpSaved.ovlOn = gsOverlayOn;
            sInterpSaved.hudStart = gsBattleHudStart;
            sInterpSaved.mergeFloor = gsMergeFloor;
            memcpy(sInterpSaved.ovlFrom, gsOverlayFrom, sizeof(gsOverlayFrom));
            memcpy(sInterpSaved.ovlTo, gsOverlayTo, sizeof(gsOverlayTo));
            for (i = 0; i < gsTargetCount && i < MAX_TARGETS; i++) {
                sInterpSaved.tdraws[i] = gsTargets[i].draws;
            }
            before = gpu_now();
            sInterpRepeat = 0; /* (a blendable tick: its pictures are blends) */
            interp_show(1); /* the first in-between picture; the others and the real one follow (GsGpu_InterpPump) */
            sInterpBlendShown = gpu_now();
            sInterpBlendTook = sInterpBlendShown - before;
            if (sInterpBlendTook > 4000000ull) {
                sInterpBlendTook = 4000000ull;
            }
            sInterpNext = 2;
            if (getenv("BT3_INTERP_LOG") != NULL && (gInterpTicks++ % 300) == 299) {
                fprintf(stderr, "interp: %u in-between pictures shown, %u ticks without; blocks: %u blended, %u not\n", gInterpShown, gInterpSkipped, gInterpPaired, gInterpUnpaired);
                fprintf(stderr, "interp:   of those without a partner, %u moved with the camera\n", gInterpCamera);
                fprintf(stderr, "interp:   effects and 2D: %u triangles, %u moved, %u still; not paired: %u new kind, %u too far, %u other texture piece, %u none free\n",
                        gInterpTris, gInterpTrisBlended, gInterpWhy[3], gInterpWhy[0], gInterpWhy[1], gInterpWhy[2], gInterpWhy[4]);
                fprintf(stderr, "interp:   pieces moved by the camera's change: %u, of them of kinds that stand still: %u\n", gInterpTrisCamera, gInterpStatic);
                gInterpStatic = 0;
                fprintf(stderr, "interp:   ticks where the camera's way went through the scenery: %u; cuts: %u\n", gInterpThrough, gInterpCuts);
                gInterpTrisCamera = 0;
                memset(gInterpWhy, 0, sizeof(gInterpWhy));
                gInterpPaired = gInterpUnpaired = gInterpCamera = gInterpTris = gInterpTrisBlended = 0;
            }
        } else {
            uint64_t t1;
            /* Smooth motion on and the tick due more than one picture, but not blendable (a cut): its picture is shown
               now and again at the in-between pictures' moments (sInterpRepeat), from the same list, kept as an
               in-between tick keeps it. Not where nothing is shown (BT3_INTERP_REALONLY, a run without pictures). */
            int hasPendingFree = SDL_GetAtomicInt(&sPendingOnlineFilmFree) != 0;
            int repeat = !hasPendingFree && interp_active() && sInterpSteps > 1 && !GS_NO_PICTURE && gsDrawCount != 0 && getenv("BT3_INTERP_REALONLY") == NULL &&
                         getenv("BT3_INTERP_NOREPEAT") == NULL &&
                         /* not when the resolution changes after this picture (scale_apply below): every render target the
                            kept list draws to is dropped there, and replaying it crashed in SDL (BeginRenderPass on a
                            released texture: a player's log, Xclipse 530, smooth motion on, 1x to 1.25x at a fight's start) */
                         (gsPendingScale4 == 0 || gsPendingScale4 == gsScale4);
            if (interp_active()) {
                interp_remember();
                gInterpSkipped++;
            }
            if (repeat) {
                sInterpSaved.verts = gsVertCount;
                sInterpSaved.vuVerts = gsVuVertCount;
                sInterpSaved.vuIdx = gsVuIdxCount;
                sInterpSaved.vuUni = gsVuUniCount;
                sInterpSaved.draws = gsDrawCount;
                sInterpSaved.anchor = gsAnchor;
                sInterpSaved.skipped = gsSkipped;
                sInterpSaved.native = gsNative;
                sInterpSaved.ovlCount = gsOverlayCount;
                sInterpSaved.ovlOn = gsOverlayOn;
                sInterpSaved.hudStart = gsBattleHudStart;
                sInterpSaved.mergeFloor = gsMergeFloor;
                memcpy(sInterpSaved.ovlFrom, gsOverlayFrom, sizeof(gsOverlayFrom));
                memcpy(sInterpSaved.ovlTo, gsOverlayTo, sizeof(gsOverlayTo));
                for (i = 0; i < gsTargetCount && i < MAX_TARGETS; i++) {
                    sInterpSaved.tdraws[i] = gsTargets[i].draws;
                }
            }
            {
                extern int Port_PaceBehindUs(void);
                int zfgSteps = 0;
                if (!interp_active() && gsZeroFg >= 2 && !Port_NetActive() && !GS_NO_PICTURE && gsDrawCount != 0 &&
                    (gsPendingScale4 == 0 || gsPendingScale4 == gsScale4) && GsGpu_ZeroFgActive()) {
                    int blanksNow = (int)(sInterpTickNs / (Port_BlankNs() > 0 ? Port_BlankNs() : 16683350ull));
                    if (blanksNow < 1) { blanksNow = 1; }
                    if (blanksNow > 2) { blanksNow = 2; }
                    zfgSteps = (gsZeroFg <= 4 ? gsZeroFg : 4) * blanksNow / 2;
                }
                if (zfgSteps > 1) {
                    GsGpu_ZeroFgSetFirstPhase(1.0f / (float)zfgSteps);
                } else {
                    GsGpu_ZeroFgSetFirstPhase(0.0f);
                }
                t1 = gpu_now();
                sBackend->frameEnd();
                {
                    uint64_t nowEnd = gpu_now();
                    uint64_t frameDur = nowEnd - t1;
                    if (zfgSteps > 1 && frameDur < 33000000ull) {
                        uint64_t stepNs = sInterpTickNs / (uint64_t)zfgSteps;
                        uint64_t lead = frameDur / 2;
                        if (lead > stepNs * 4 / 10) { lead = stepNs * 4 / 10; }
                        sZfgShownAt = nowEnd > lead ? nowEnd - lead : nowEnd;
                        sZfgSteps = zfgSteps;
                        sZfgNext = 2;
                        sZfgTickNs = sInterpTickNs;
                        if (sZfgTookNs == 0) { sZfgTookNs = 800000ull; }
                    } else {
                        sZfgNext = 0;
                    }
                    interp_cost(frameDur);
                }
            }
            interp_present_log('S');
            /* A resize invalidates the list just saved for repeated pictures. */
            int resized = scale_apply();
            tbo_pending_free();
            menu_labels_apply();
            if (repeat && !resized) {
                sInterpBlendShown = gpu_now();
                sInterpBlendTook = sInterpBlendShown - t1 < 4000000ull ? sInterpBlendShown - t1 : 4000000ull;
                sInterpRepeat = 1;
                sInterpNext = 2;
            }
        }
    }
    gGpuEndNs += gpu_now() - t0;
    skip_decide();
}

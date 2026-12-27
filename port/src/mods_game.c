/*
 * Script mods, the game's side (the scripts themselves: port/src/gs/mods.c; docs/port/mods.md). Once per blank on the
 * game's thread this file reads what the scripts are given of a fight beyond the gauges (fight_panels.c reads those):
 * where each fighter is. And it is where the camera hook in src/battle/btl_cam.c (BtlCam_UpdateView) comes in: the
 * pose the game gives the battle view each frame is handed to the scripts' on_camera and the pose they return is
 * the one built and drawn.
 *
 * That pose is only drawn: nothing of the fight reads it back (include/battle/btl_char_cam.h: only
 * BtlCharApi_GetCamPose reads ChrCam.pos / rot; stick movement goes by ChrCam.yaw), and the game builds the view
 * from the fighter camera again at the start of the next frame. The other readers of the view are drawing, effects
 * and sound (include/battle/btl_cam.h). Blanks run again after a rollback, and self-check runs (BT3_SYNCTEST), get
 * the game's pose as it is. Cuts (techniques, transformations), fixed and frozen cameras are not handed over.
 *
 * Nothing here draws a game random number or writes anything but that view. This file's variables are not game
 * state (port/tools/make_state.py).
 */
#include <math.h>
#include <stdint.h>
#include <stdlib.h>
#include <string.h>

#include "gs/mods.h"
#include "port_addr.h"

#if (defined(__x86_64__) || defined(__aarch64__)) && defined(__clang__)
#undef __ptr32 /* the Windows headers of mingw define these two away */
#undef __uptr
#define GAME_PTR *__ptr32 __uptr
#else
#define GAME_PTR *
#endif

extern int gPortResim; /* gs/state.c: blanks being run again */
extern void GAME_PTR gBtlChars;
extern void GAME_PTR gBtlSeq;
extern void GAME_PTR gBtlCamView;
extern void GAME_PTR BtlChar_FindByObjId(int objId);
extern void GAME_PTR BtlChar_FindBySide(int side);
extern int BtlChar_TestFlag(void GAME_PTR chr, unsigned n);
extern int ChrCam_IsCutActive(void GAME_PTR chr);
extern int Battle_IsSplitScreen(void);

#define CHR_POSE 0x10        /* include/battle/btl_act_a.h: the pose block; pos at +0x00 */
#define POSE_YAW 0x94        /* ... heading yaw */
#define CHR_CAM_TARGET 0x450 /* include/battle/btl_char_cam.h: ChrCam target */

static ModsGame sGame;
static ModsCam sCam;
static int sCamOut;

static void rdf(float *out, uint8_t GAME_PTR p, int off, int n) {
    int i;
    uint32_t v;

    for (i = 0; i < n; i++) { /* (the bits as they are: no float operation in this software-float file) */
        v = *(uint32_t GAME_PTR)(p + off + i * 4);
        memcpy(&out[i], &v, 4);
    }
}

/* n floats at a game address (Port_Ptr) <-> here, as bits */
static void rda(float *out, uint32_t addr, int n) {
    memcpy(out, Port_Ptr(addr), (size_t)n * 4);
}
static void wra(uint32_t addr, const float *in, int n) {
    memcpy(Port_Ptr(addr), in, (size_t)n * 4);
}

void PortMods_GameTick(void) {
    int side;
    uint8_t GAME_PTR chr;

    if (gPortResim) {
        return;
    }
    memset(&sGame, 0, sizeof(sGame));
    if (gBtlChars != NULL && gBtlSeq != NULL) {
        for (side = 0; side < 2; side++) {
            chr = (uint8_t GAME_PTR)BtlChar_FindBySide(side);
            if (chr != NULL) {
                sGame.f[side].found = 1;
                rdf(sGame.f[side].pos, chr, CHR_POSE, 3);
                rdf(&sGame.f[side].yaw, chr, CHR_POSE + POSE_YAW, 1);
            }
        }
        sGame.battle = sGame.f[0].found && sGame.f[1].found;
        sGame.split = sGame.battle && Battle_IsSplitScreen();
        if (sGame.battle && gBtlCamView != NULL) {
            rdf(sGame.w2s, (uint8_t GAME_PTR)gBtlCamView, 0x140, 16);
            sGame.hasView = 1;
        }
    }
    Mods_Tick();
}

int PortMods_Read(ModsGame *out) {
    memcpy(out, &sGame, sizeof(*out));
    return sGame.battle;
}

int PortMods_CamGet(ModsCam *out) {
    memcpy(out, &sCam, sizeof(*out));
    return 1;
}

void PortMods_CamSet(const ModsCam *cam) {
    memcpy(sCam.pos, cam->pos, sizeof(sCam.pos));
    memcpy(sCam.rot, cam->rot, sizeof(sCam.rot));
    sCam.zoom = cam->zoom;       /* (as BT4's: the zoom and the stage collision a script chose were dropped here) */
    sCam.collide = cam->collide;
    sCamOut = 1;
}

/* From BtlCam_UpdateView (src/battle/btl_cam.c): `pos` and `rot` are the addresses of the view's pose in game
   memory, just copied from the side's fighter camera. */
/* What the scripts asked of this side's camera besides its pose, for src/battle/btl_cam.c: the zoom (thousandths,
   1000 the game's) and whether the pose is to be kept out of the stage. The game's values when no mod changed it. */
static int sZoom[2] = {1000, 1000}, sCollide[2];
int Port_ModsCamZoom(int side) {
    return side >= 0 && side < 2 ? sZoom[side] : 1000;
}
int Port_ModsCamCollide(int side) {
    return side >= 0 && side < 2 ? sCollide[side] : 0;
}

/* Native presentation-only Sparking! ZERO camera (camera_style == 1):
   Wider pulled-back framing (+36% capped at +140u, +14% height, 0.88x wider FOV), smooth inertia, floor protection,
   and stage collision via BtlCam_PortCollide. Never touches ChrCam, BattleWork, inputs, or RNG (100% online-safe). */
typedef struct {
    int have;
    float pos[3];
    float rot[3];
    float gamePos[3];
    float gameYaw;
} SzCamState;
static SzCamState sSzCam[2];

static float sz_wrap_angle(float a) {
    const float pi = 3.14159265f;
    while (a > pi) a -= 2.0f * pi;
    while (a < -pi) a += 2.0f * pi;
    return a;
}

static void sz_apply_native(int side, ModsCam *cam) {
    SzCamState *st = &sSzCam[side & 1];
    float dx, dy, dz, dist, scale, maxScale, want[3], floorY;
    float rx, ry, rz, jx, jy, jz, jlen, alpha;
    if (cam->cut) {
        st->have = 0;
        return;
    }
    dx = cam->pos[0] - cam->target[0];
    dy = cam->pos[1] - cam->target[1];
    dz = cam->pos[2] - cam->target[2];
    dist = sqrtf(dx * dx + dy * dy + dz * dz);
    scale = 1.36f;
    if (dist > 0.001f) {
        maxScale = (dist + 140.0f) / dist;
        if (scale > maxScale) scale = maxScale;
    }
    want[0] = cam->target[0] + dx * scale;
    want[1] = cam->target[1] + dy * scale - dist * 0.14f * 0.55f;
    want[2] = cam->target[2] + dz * scale;
    /* +Y is down in BT3/BTBR: never dip below the game camera's floor height */
    floorY = (cam->pos[1] < cam->target[1] ? cam->pos[1] : cam->target[1]) + 1.2f;
    if (want[1] > floorY) want[1] = floorY;

    /* Re-aim pitch slightly toward target so fighter stays centered vertically */
    {
        float fdx = cam->target[0] - want[0];
        float fdy = cam->target[1] - want[1];
        float fdz = cam->target[2] - want[2];
        float hdist = sqrtf(fdx * fdx + fdz * fdz);
        float odx = cam->target[0] - cam->pos[0];
        float ody = cam->target[1] - cam->pos[1];
        float odz = cam->target[2] - cam->pos[2];
        float ohdist = sqrtf(odx * odx + odz * odz);
        if (hdist > 0.01f && ohdist > 0.01f) {
            float pitchDiff = atan2f(-fdy, hdist) - atan2f(-ody, ohdist);
            rx = cam->rot[0] + pitchDiff;
        } else {
            rx = cam->rot[0];
        }
        ry = cam->rot[1];
        rz = cam->rot[2];
    }

    if (st->have) {
        jx = want[0] - st->gamePos[0];
        jy = want[1] - st->gamePos[1];
        jz = want[2] - st->gamePos[2];
        jlen = sqrtf(jx * jx + jy * jy + jz * jz);
        if (jlen > dist * 0.9f + 1.0f || fabsf(sz_wrap_angle(ry - st->gameYaw)) > 0.9f) {
            st->have = 0;
        }
    }
    st->gamePos[0] = want[0]; st->gamePos[1] = want[1]; st->gamePos[2] = want[2];
    st->gameYaw = ry;
    if (!st->have) {
        st->pos[0] = want[0]; st->pos[1] = want[1]; st->pos[2] = want[2];
        st->rot[0] = rx; st->rot[1] = ry; st->rot[2] = rz;
        st->have = 1;
    } else {
        alpha = 0.28f;
        st->pos[0] += (want[0] - st->pos[0]) * alpha;
        st->pos[1] += (want[1] - st->pos[1]) * alpha;
        st->pos[2] += (want[2] - st->pos[2]) * alpha;
        st->rot[0] += sz_wrap_angle(rx - st->rot[0]) * alpha;
        st->rot[1] += sz_wrap_angle(ry - st->rot[1]) * alpha;
        st->rot[2] += sz_wrap_angle(rz - st->rot[2]) * alpha;
    }
    cam->pos[0] = st->pos[0]; cam->pos[1] = st->pos[1]; cam->pos[2] = st->pos[2];
    cam->rot[0] = st->rot[0]; cam->rot[1] = st->rot[1]; cam->rot[2] = st->rot[2];
    cam->zoom = 0.88f;
    cam->collide = 1;
    sCamOut = 1;
}

extern int Port_Setting(const char *name, int def);

void Port_ModsCamera(int side, int objId, int pos, int rot) {
    static int synctest = -1;
    uint8_t GAME_PTR chr;
    int szOn, wantLua;

    if (side >= 0 && side < 2) {
        sZoom[side] = 1000;
        sCollide[side] = 0;
    }
    if (synctest < 0) {
        synctest = getenv("BT3_SYNCTEST") != NULL;
    }
    szOn = Port_Setting("camera_style", 0) != 0;
    wantLua = Mods_WantCamera();
    if (gPortResim || synctest || side < 0 || side > 1 || (!wantLua && !szOn)) {
        if (!szOn && side >= 0 && side < 2) sSzCam[side].have = 0;
        return;
    }
    chr = (uint8_t GAME_PTR)BtlChar_FindByObjId(objId);
    if (chr == NULL) {
        return;
    }
    memset(&sCam, 0, sizeof(sCam));
    sCam.side = side;
    /* the game's own camera work: cuts, fixed and frozen cameras (fighter flags 0xCC, 0xCD, 0xDC, 0xB8) */
    sCam.cut = ChrCam_IsCutActive(chr) || BtlChar_TestFlag(chr, 0xCC) || BtlChar_TestFlag(chr, 0xDC) ||
               BtlChar_TestFlag(chr, 0xB8) || BtlChar_TestFlag(chr, 0xCD);
    rda(sCam.pos, (uint32_t)pos, 3);
    rda(sCam.rot, (uint32_t)rot, 3);
    rdf(sCam.target, chr, CHR_CAM_TARGET, 3);
    sCam.zoom = 1.0f;
    sCam.collide = 1;
    sCamOut = 0;
    if (wantLua) {
        Mods_Camera();
    }
    if (!sCamOut && szOn) {
        sz_apply_native(side, &sCam);
    } else if (!szOn) {
        sSzCam[side].have = 0;
    }
    if (sCamOut) {
        wra((uint32_t)pos, sCam.pos, 3);
        wra((uint32_t)rot, sCam.rot, 3);
        sZoom[side] = (int)(sCam.zoom * 1000.0f + 0.5f);
        sCollide[side] = sCam.collide;
    }
}

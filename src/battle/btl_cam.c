#include "common.h"
#include "main.h"
#include "battle/battle.h"
#include "battle/btl_cam.h"
#ifdef PORT
#include "battle/stg_a.h" /* (script mods' camera: the stage) */
#endif
#include "battle/btl_demo_cam.h"
#include "sys/heap.h"
#include "sys/pad.h"
#include "battle/tag_team.h"
#include "battle/tag_options.h"
#include "battle/tag_clash.h"
#ifdef PORT
#include "../../port/src/gs/tag_net.h"
#include "battle/tag_fusion.h"
#include "battle/btl_scene.h"
#endif

static BtlCamView nativeViews[TAG_TEAM_CAPACITY];
static s32 nativeSharedActor = -1;
static BtlCamView *battle_view(s32 i) { return TagTeam_Active() ? &nativeViews[i] : &gBtlCam->views[i]; }
void BtlCam_GetFrustumSize(f32 *out) {
    View *v=gBtlCamView;
    out[0]=(v->scissorX1-v->scissorX0+1)*0.5f/v->aspectX;
    out[1]=(v->scissorY1-v->scissorY0+1)*0.5f/v->aspectY;
    out[2]=v->screenDist;
}

static void native_layout(BtlCamView *v, s32 split) {
    s32 r[4];
    View_InitLayout(&v->view, VIEW_LAYOUT_FULL);
    if (split) {
        TagTeam_ViewRect(v->index, r);
        v->view.centerX = 1792.0f + r[0] + r[2] * 0.5f;
        v->view.centerY = 1824.0f + r[1] + r[3] * 0.5f;
        v->view.screenDist = 433.0f * r[3] / 448.0f;
        v->view.scissorX0 = r[0]; v->view.scissorX1 = r[0] + r[2] - 1;
        v->view.scissorY0 = r[1]; v->view.scissorY1 = r[1] + r[3] - 1;
        View_BuildProjection(&v->view);
    }
    v->split = split;
}


/* Battle camera, 0x23E040-0x23F620. See battle/btl_cam.h for the structures and the per-frame flow. */

extern void *memset(void *dst, s32 c, u32 n);
extern s32 rand(void);

/* Vector / matrix maths (VU0 macro-mode routines at 0x120098..0x1222xx). */
extern void Vec4_Set(Vec4 *dst, f32 x, f32 y, f32 z, f32 w);
extern void Vec4_Copy(Vec4 *dst, Vec4 *src);
extern void Vec4_Add(Vec4 *dst, Vec4 *a, Vec4 *b);
extern void Vec4_Scale(Vec4 *dst, Vec4 *src, f32 scale);
extern void Vec4_SetZeroW1(Vec4 *dst);               /* dst = 0 */
extern void Vec4_SetZero(Vec4 *dst);               /* dst = 0 */
extern f32 Vec3_DistSq(Vec4 *a, Vec4 *b);         /* distance */
extern void Mtx_StoreIdentity(Mtx44 *dst);
extern void Mtx_Mul(Mtx44 *a, Mtx44 *b, Mtx44 *dst); /* matrix product */
extern void Mtx_Copy(Mtx44 *dst, Mtx44 *src);      /* copy */
extern void Mtx_InverseRT(Mtx44 *dst, Mtx44 *src);      /* gives the camera axes as rows 0..2 */
extern void Vu0Screen_SetMulMtx(Mtx44 *a, Mtx44 *b);          /* product into VU0 registers ... */
extern void Vu0Screen_StoreMtx(Mtx44 *dst);                /* ... stored here */
extern void Vu0Clip_SetMulMtx(Mtx44 *a, Mtx44 *b);
extern void Vu0Clip_StoreMtx(Mtx44 *dst);
extern void Vu0Screen_LoadMtx(Mtx44 *src);                /* loads the world-to-screen matrix into VU0 registers */
extern void Vu0Clip_LoadMtx(Mtx44 *src);                /* loads the world-to-clip matrix into VU0 registers */
extern void Vu0View_SetRotTrans(Vec4 *rot, Vec4 *trans);  /* rotation + translation matrix into VU0 registers ... */
extern void Vu0View_StoreMtx(Mtx44 *dst);                /* ... stored here */

/* Battle side. */
extern s32 BattleSide_GetObjId(s32 side);                 /* id of the side's fighter object */
extern s32 BattleReplay_IsActive(void);
extern s32 BattleSide_GetControl(s32 side);
extern void BtlCharApi_GetCamPose(s32 objId, Vec4 *pos, Vec4 *rot); /* the fighter camera's pose */
extern s32 BtlCharApi_HasCamPriority(s32 objId);                /* the fighter camera's priority */
extern s32 BtlCharApi_GetMgrUnk134(void);
extern s32 StgCol_TraceSphere(s32 obj, void *seg, Vec4 *hitPos, f32 *frac, void *unk);
extern s32 BtlStage_FindZoneNear(s32 arg0, Vec4 *pos);
extern s32 D_002FF280[2];

extern View gDbgCamView;
extern s32 gDbgCamLocked;

/* Rebuilds the projection matrices of a view from its parameters. */
void View_BuildProjection(View *view) {
    Mtx44 tmp;
    f32 zScale;
    f32 zOfs;
    f32 hw;
    f32 hh;
    f32 ox;
    f32 oy;
    f32 l;
    f32 r;
    f32 t;
    f32 b;
    f32 s;

    zOfs = (-view->zMax * view->nearZ + view->zMin * view->farZ) / (view->farZ - view->nearZ);
    hw = view->nearZ * view->screenSize.x / view->screenDist;
    hh = view->nearZ * view->screenSize.y / view->screenDist;
    zScale = view->farZ * view->nearZ * (view->zMax - view->zMin) / (view->farZ - view->nearZ);
    ox = (view->centerX - 2048.0f) / (view->screenSize.x * view->aspectX);
    oy = (view->centerY - 2048.0f) / (view->screenSize.y * view->aspectY);

    Mtx_StoreIdentity(&view->view2screen);
    view->view2screen.m[0][0] = view->screenDist * view->unk258;
    view->view2screen.m[1][1] = view->screenDist * view->unk258;
    view->view2screen.m[2][2] = 0.0f;
    view->view2screen.m[3][2] = 1.0f;
    view->view2screen.m[2][3] = 1.0f;
    view->view2screen.m[3][3] = 0.0f;
    Mtx_StoreIdentity(&tmp);
    tmp.m[0][0] = view->aspectX;
    tmp.m[1][1] = view->aspectY;
    tmp.m[2][2] = zScale;
    tmp.m[3][0] = view->centerX;
    tmp.m[3][1] = view->centerY;
    tmp.m[3][2] = zOfs;
    Mtx_Mul(&view->view2screen, &tmp, &view->view2screen);

    s = view->nearZ / view->screenDist;
    l = (-256.0f - (view->centerX - 2048.0f)) / view->aspectX * s;
    r = (256.0f - (view->centerX - 2048.0f)) / view->aspectX * s;
    b = (-224.0f - (view->centerY - 2048.0f)) / view->aspectY * -s;
    t = (224.0f - (view->centerY - 2048.0f)) / view->aspectY * -s;
    s = 1.0f / (r - l);
    view->unk1C0.m[0][0] = 2.0f * view->nearZ * s;
    view->unk1C0.m[0][1] = 0.0f;
    view->unk1C0.m[0][2] = (r + l) * s;
    view->unk1C0.m[0][3] = 0.0f;
    s = 1.0f / (b - t);
    view->unk1C0.m[1][0] = 0.0f;
    view->unk1C0.m[1][1] = 2.0f * view->nearZ * s;
    view->unk1C0.m[1][2] = (b + t) * s;
    view->unk1C0.m[1][3] = 0.0f;
    s = 1.0f / (view->farZ - view->nearZ);
    view->unk1C0.m[2][0] = 0.0f;
    view->unk1C0.m[2][1] = 0.0f;
    view->unk1C0.m[2][2] = -view->nearZ * s;
    view->unk1C0.m[2][3] = -(view->farZ * view->nearZ) * s;
    view->unk1C0.m[3][0] = 0.0f;
    view->unk1C0.m[3][1] = 0.0f;
    view->unk1C0.m[3][2] = -1.0f;
    view->unk1C0.m[3][3] = 0.0f;

    Mtx_StoreIdentity(&view->view2clip);
    view->view2clip.m[0][0] = 2.0f * view->nearZ / (2.0f * hw) * view->unk258;
    view->view2clip.m[1][1] = 2.0f * view->nearZ / (2.0f * hh) * view->unk258;
    view->view2clip.m[2][2] = (view->farZ + view->nearZ) / (view->farZ - view->nearZ);
    view->view2clip.m[2][3] = 1.0f;
    view->view2clip.m[3][2] = view->farZ * view->nearZ * -2.0f / (view->farZ - view->nearZ);
    view->view2clip.m[3][3] = 0.0f;
    Mtx_StoreIdentity(&tmp);
    tmp.m[3][0] = ox;
    tmp.m[3][1] = oy;
    Mtx_Mul(&view->view2clip, &tmp, &view->view2clip);

    Mtx_StoreIdentity(&view->unk100);
    view->unk100.m[0][0] = view->screenDist * view->aspectX * hw / view->nearZ;
    view->unk100.m[1][1] = view->screenDist * view->aspectY * hh / view->nearZ;
    view->unk100.m[2][2] = (view->zMin - view->zMax) * 0.5f;
    view->unk100.m[3][0] = 2048.0f;
    view->unk100.m[3][1] = 2048.0f;
    view->unk100.m[3][2] = (view->zMax + view->zMin) * 0.5f;
    view->unk100.m[3][3] = 1.0f;
}

#ifdef PORT
extern f32 Port_WideFactor(void); /* widescreen on PC (port/src/plat_stub.c) */
#endif

/* Stores the projection parameters (the larger aspect factor becomes 1) and rebuilds the projection. */
void View_SetProjection(View *view, Vec4 *screenSize, f32 screenDist, f32 aspectX, f32 aspectY, f32 centerX,
                        f32 centerY, f32 zMin, f32 zMax, f32 nearZ, f32 farZ, f32 unk258) {
#ifdef PORT
    aspectY *= Port_WideFactor(); /* 1, or 4/3 for a 16:9 picture: the same height of view, more to the sides */
#endif
    Vec4_Copy(&view->screenSize, screenSize);
    view->screenDist = screenDist;
    view->centerX = centerX;
    view->centerY = centerY;
    view->zMin = zMin;
    view->zMax = zMax;
    view->nearZ = nearZ;
    view->farZ = farZ;
    view->unk258 = unk258;
    view->aspectX = aspectX;
    view->aspectY = aspectY;
    if (aspectX > 1.0f) {
        view->aspectX = 1.0f;
        view->aspectY = aspectY / aspectX;
    }
    if (view->aspectY > 1.0f) {
        f32 y = view->aspectY;
        f32 x = view->aspectX;
        view->aspectY = 1.0f;
        view->aspectX = x / y;
    }
    View_BuildProjection(view);
}

/* Combines the projections with the view matrix, records the camera position and makes the view current. */
void View_UpdateMatrices(View *view, Vec4 *pos) {
#ifdef PORT
    {
        /* PC build: the picture's shape can be changed while the game runs (the settings window), and a view's
           projection is only worked out when the view is set up, at the start of a fight or of a scene: changed in
           a fight, the picture was shown at the new shape with the old projection, stretched, until the next
           fight. The view is held to the shape of now: its two factors as View_SetProjection makes them of
           `aspect` (the larger becomes 1), and the projection again when they are not those. With the shape
           unchanged the factors are the same numbers and nothing is done. */
        f32 y = view->aspect * Port_WideFactor();
        f32 x = 1.0f;
        f32 dx, dy;
        if (view->aspect > 0.0f) {
            if (y > 1.0f) {
                x = 1.0f / y;
                y = 1.0f;
            }
            dx = view->aspectX - x;
            dy = view->aspectY - y;
            if (dx > 0.0005f || dx < -0.0005f || dy > 0.0005f || dy < -0.0005f) {
                view->aspectX = x;
                view->aspectY = y;
                View_BuildProjection(view);
            }
        }
    }
#endif
    Vu0Screen_SetMulMtx(&view->view2screen, &view->world2view2);
    Vu0Screen_StoreMtx(&view->world2screen);
    Vu0Clip_SetMulMtx(&view->view2clip, &view->world2view2);
    Vu0Clip_StoreMtx(&view->world2clip);
    Vec4_Copy(&view->pos, pos);
    gBtlCamView = view;
}

/* Builds the world-to-view matrix of a camera at pos with rotation rot into both destinations. */
void View_SetTransform(Mtx44 *dst0, Mtx44 *dst1, Vec4 *pos, Vec4 *rot) {
    Vec4 trans;
    Mtx44 m;

    trans.x = -pos->x;
    trans.y = -pos->y;
    trans.z = -pos->z;
    trans.w = 1.0f;
    rot->w = 1.0f;
    Vu0View_SetRotTrans(rot, &trans);
    Vu0View_StoreMtx(&m);
    Mtx_Copy(dst0, &m);
    Mtx_Copy(dst1, &m);
}

/* Loads the view's combined matrices for drawing, optionally sets its scissor, and makes it current. */
void View_Apply(View *view, s32 scissor) {
    Vu0Screen_LoadMtx(&view->world2screen);
    Vu0Clip_LoadMtx(&view->world2clip);
    if (scissor != 0) {
        View_ApplyScissor((ViewScissor *)view);
    }
    gBtlCamView = view;
}

/* Horizontal (XZ) distance from pos to the current view's camera. */
f32 View_GetDistXZ(Vec4 *pos) {
    Vec4 a;
    Vec4 b;

    Vec4_Set(&a, pos->x, 0.0f, pos->z, 1.0f);
    Vec4_Set(&b, gBtlCamView->pos.x, 0.0f, gBtlCamView->pos.z, 1.0f);
    return Vec3_DistSq(&a, &b);
}

/* Gives a view the projection and scissor of a screen layout (full, left half, right half). */
void View_InitLayout(View *view, s32 layout) {
    Vec4 size;
    s32 split;
    s32 left;

    view->aspect = 1.1666667f;
    switch (layout) {
        case VIEW_LAYOUT_FULL:
            split = 0;
            left = 0;
            break;
        case VIEW_LAYOUT_LEFT:
            split = 1;
            left = 1;
            break;
        case VIEW_LAYOUT_RIGHT:
            split = 1;
            left = 0;
            break;
        default:
            return;
    }
    if (split == 0) {
        Vec4_Set(&size, 2047.0f, 2047.0f, 0.1f, 16777215.0f);
        View_SetProjection(view, &size, 433.0f, 1.0f, view->aspect, 2048.0f, 2048.0f, 1.0f, 10877000.0f, 0.3f,
                           65536.0f, 1.0f);
        view->scissorX0 = 0;
        view->scissorX1 = 511;
        view->scissorY0 = 0;
        view->scissorY1 = 447;
    } else {
        size.x = 1919.0f;
        size.y = 2047.0f;
        size.z = 0.1f;
        size.w = 16777215.0f;
        if (left == 1) {
            View_SetProjection(view, &size, 433.0f, 1.0f, view->aspect, 1920.0f, 2048.0f, 1.0f, 10877000.0f, 0.3f,
                               65536.0f, 1.0f);
            view->scissorX0 = 0;
            view->scissorX1 = 254;
            view->scissorY0 = 0;
            view->scissorY1 = 447;
        } else {
            View_SetProjection(view, &size, 433.0f, 1.0f, view->aspect, 2176.0f, 2048.0f, 1.0f, 10877000.0f, 0.3f,
                               65536.0f, 1.0f);
            view->scissorX0 = 257;
            view->scissorX1 = 511;
            view->scissorY0 = 0;
            view->scissorY1 = 447;
        }
    }
}

/* Copies a layout template over a battle view and records whether it is a half-screen one. */
void BtlCam_SetViewLayout(BtlCamView *view, s32 layout) {
    if (layout != 0) {
        if (layout < 0) {
            return;
        }
        if (layout >= 3) {
            return;
        }
        view->split = 1;
    } else {
        view->split = 0;
    }
    view->view = *(layout + gBtlCam->layouts);
}

/* Builds the three layout templates and gives the two battle views their layout for the screen mode. */
void BtlCam_InitViews(void) {
    s32 i;

    if (TagTeam_Active()) {
        memset(nativeViews, 0, sizeof(nativeViews));
        for (i = 0; i < TagTeam_CameraCount(); i++) {
            nativeViews[i].index = i;
            native_layout(&nativeViews[i], TagTeam_CameraCount() > 1);
        }
        return;
    }
    View_InitLayout(&gBtlCam->layouts[0], VIEW_LAYOUT_FULL);
    View_InitLayout(&gBtlCam->layouts[1], VIEW_LAYOUT_LEFT);
    View_InitLayout(&gBtlCam->layouts[2], VIEW_LAYOUT_RIGHT);
    if (Battle_IsSplitScreen()) {
        for (i = 0; i < 2; i++) {
            gBtlCam->views[i].index = i;
            BtlCam_SetViewLayout(&gBtlCam->views[i], i == 0 ? VIEW_LAYOUT_LEFT : VIEW_LAYOUT_RIGHT);
        }
    } else {
        for (i = 0; i < 2; i++) {
            gBtlCam->views[i].index = i;
            BtlCam_SetViewLayout(&gBtlCam->views[i], VIEW_LAYOUT_FULL);
        }
    }
}

#ifdef PORT
/* A camera mod's zoom, kept in the view's own projection (view2screen, view2clip): the passes that build their
   transform from the view's parts (the ground shadows, Vu1Pkt_LoadProg6: view2screen * world2view2) then agree with
   the picture; zoomed only for the moment of View_UpdateMatrices, the shadows were drawn with the game's projection
   and a moved camera, in the wrong place. The projection without the zoom is kept here, per view, and the zoom put
   on it again each frame (never on itself). A projection the game made anew (a new picture shape, a split-screen
   layout copied over the view) is recognised by not being the zoomed one, and becomes the base. Returns 1 when
   the view's projection was replaced since the last call (the caller zooms and builds again). */
static Mtx44 sPortBase[2][2], sPortZoomed[2][2];
static s32 sPortZoomOn[2];

static s32 Mtx_PortSame(Mtx44 *a, Mtx44 *b) {
    s32 i;
    for (i = 0; i < 16; i++) {
        if (((f32 *)a)[i] != ((f32 *)b)[i]) {
            return 0;
        }
    }
    return 1;
}

static s32 BtlCam_PortZoom(BtlCamView *view, s32 zoom) {
    s32 k = view->index & 1;
    s32 replaced = 0;
    f32 z;
    if (sPortZoomOn[k]) {
        if (Mtx_PortSame(&view->view.view2screen, &sPortZoomed[k][0]) && Mtx_PortSame(&view->view.view2clip, &sPortZoomed[k][1])) {
            view->view.view2screen = sPortBase[k][0]; /* (back to the game's, to zoom it afresh) */
            view->view.view2clip = sPortBase[k][1];
        } else {
            replaced = 1; /* (made anew by the game: that is the base now) */
        }
    }
    sPortZoomOn[k] = 0;
    if (zoom == 1000 || zoom <= 0) {
        return replaced;
    }
    z = (f32)zoom / 1000.0f;
    sPortBase[k][0] = view->view.view2screen;
    sPortBase[k][1] = view->view.view2clip;
    view->view.view2screen.m[0][0] *= z;
    view->view.view2screen.m[1][1] *= z;
    view->view.view2clip.m[0][0] *= z;
    view->view.view2clip.m[1][1] *= z;
    sPortZoomed[k][0] = view->view.view2screen;
    sPortZoomed[k][1] = view->view.view2clip;
    sPortZoomOn[k] = 1;
    return replaced;
}
#endif

#ifdef PORT
/* The zoom the script mods asked for each view (thousandths, 1000 the game's: port/src/mods_game.c), set by
   BtlCam_UpdateView. How much wider than the game's the selected view is drawn: the culling of what is drawn (the
   stage's frustum, src/battle/stg_a.c; the effects' clip planes, eft_a.c) widens by as much, or what the wider view
   shows at its edges is left out. 1 without (never narrower than the game's). */
static s32 sPortZoomView[2] = {1000, 1000};
f32 Port_CamCull(void) {
    s32 zoom;
    if (gBtlCam == NULL || gBtlCam->cur == NULL) {
        return 1.0f;
    }
    zoom = sPortZoomView[gBtlCam->cur->index & 1];
    return zoom > 0 && zoom < 1000 ? 1000.0f / (f32)zoom : 1.0f;
}

/* A pose the script mods gave (view->pos) kept out of the stage: traced from what the fighter's camera looks at
   (the fighter) to it, as the game traces its own camera (btl_char_cam_modes.c), and a hit stops it a clearance
   (4: a fifth of a fighter) before the stage: on the surface its face filled the picture. Held (hysteresis): a
   nearer limit is taken at once (eased), a farther one only after the way has been clear for 15 frames, then eased
   out; the game's camera sways, and a limit that came and went with it made the view wobble. The trace only reads
   the stage; the collision's query mode it sets (which the game's effect queries also use) is put back. */
static void BtlCam_PortCollide(BtlCamView *view, s32 objId) {
    extern void *BtlChar_FindByObjId(s32 objId);
    extern s32 gStgColMode;
    static f32 sHeld[2] = {1.0f, 1.0f};
    static s32 sClear[2];
    u8 *chr = BtlChar_FindByObjId(objId);
    s32 v = view->index & 1, mode, hit, i;
    Vec4 target, at;
    f32 f = 1.0f, len = 0.0f, got = 0.0f;

    if (chr == NULL) {
        return;
    }
    target = *(Vec4 *)(chr + 0x450); /* (ChrCam.target, include/battle/btl_char_cam.h) */
    mode = gStgColMode;
    gStgColMode = 0;
    hit = BtlCam_TraceStage(&at, &view->pos, &target, NULL, NULL);
    gStgColMode = mode;
    if (hit) {
        for (i = 0; i < 3; i++) {
            f32 a = ((f32 *)&view->pos)[i] - ((f32 *)&target)[i], b = ((f32 *)&at)[i] - ((f32 *)&target)[i];
            len += a * a;
            got += b * b;
        }
        f = len > 0.0001f ? (__builtin_sqrtf(got) - 4.0f) / __builtin_sqrtf(len) : 0.0f;
        f = f < 0.0f ? 0.0f : f > 1.0f ? 1.0f : f;
    }
    if (f < sHeld[v]) {
        sHeld[v] += (f - sHeld[v]) * 0.5f;
        sClear[v] = 0;
    } else if (++sClear[v] >= 15) {
        sHeld[v] += (f - sHeld[v]) * 0.1f;
    }
    f = sHeld[v];
    for (i = 0; i < 3; i++) {
        ((f32 *)&view->pos)[i] = ((f32 *)&target)[i] + f * (((f32 *)&view->pos)[i] - ((f32 *)&target)[i]);
    }
}
#endif

/* Turns a battle view's pose into its matrices and optionally loads them for drawing. */
void BtlCam_BuildView(BtlCamView *view, s32 apply) {
    View_SetTransform(&view->view.world2view, &view->view.world2view2, &view->pos, &view->rot);
#ifdef PORT
    {
        s32 zoom = sPortZoomView[view->index & 1];
        BtlCam_PortZoom(view, zoom); /* (the zoom kept in the view: every pass that builds from its parts agrees) */
        View_UpdateMatrices(&view->view, &view->pos);
        if (BtlCam_PortZoom(view, zoom)) { /* (the projection was built again inside: zoomed again) */
            View_UpdateMatrices(&view->view, &view->pos);
        }
    }
#else
    View_UpdateMatrices(&view->view, &view->pos);
#endif
    if (apply != 0) {
        View_Apply(&view->view, 1);
    }
}

/* Clears the camera block, rebuilds the views, selects view 0 and resets the demo camera. */
void BtlCam_Reset(void) {
    memset(gBtlCam, 0, sizeof(BtlCam));
    BtlCam_InitViews();
    gBtlCam->cur = battle_view(0);
    DemoCam_Reset();
}

/* Allocates the camera block and the demo camera, and initialises the battle views. */
void BtlCam_Init(void) {
    gBtlCam = Heap_Alloc(sizeof(BtlCam), 0x20, 0, HEAP_ANY);
    DemoCam_Init();
    BtlCam_Reset();
}

/* Frees the camera block and the demo camera. */
void BtlCam_Term(void) {
    Heap_Free(gBtlCam);
    gBtlCam = NULL;
    DemoCam_Term();
}

/* Per frame: copies one side's fighter camera pose and priority into the selected view and builds it. */
void BtlCam_UpdateView(s32 side) {
    BtlCamView *view = gBtlCam->cur;
    s32 objId = BattleSide_GetObjId(TagTeam_Active() ? TagTeam_ViewActor(side) : side);

    if (TagTeam_Active()) {
        extern s32 TagTeam_CameraActor(s32);
        objId=BattleSide_GetObjId(TagTeam_CameraActor(TagTeam_ViewActor(side)));
    }

    if (TagTeam_Active()) nativeSharedActor = -1;

    if (Battle_IsSplitScreen()) {
        BtlCam_SetLayout(1, 0);
    }
    BtlCharApi_GetCamPose(objId, &view->pos, &view->rot);
#ifdef PORT
    {   /* PC only: the script mods' on_camera (port/src/mods_game.c, docs/port/mods.md) may change this view's copy of
           the pose, which is only drawn: nothing of the fight reads it back. */
        extern void Port_ModsCamera(s32 side, s32 objId, s32 pos, s32 rot); /* (addresses in game memory) */
        extern s32 Port_ModsCamZoom(s32 side);
        extern s32 Port_ModsCamCollide(s32 side);
        Port_ModsCamera(side, objId, (s32)(u32)&view->pos, (s32)(u32)&view->rot);
        sPortZoomView[view->index & 1] = Port_ModsCamZoom(side); /* (the zoom, the stage: what they also asked) */
        if (Port_ModsCamCollide(side)) {
            BtlCam_PortCollide(view, objId);
        }
    }
#endif
    view->priority = BtlCharApi_HasCamPriority(objId);
    extern s32 BtlCharApi_HasAuthoredCamera(s32);
    if(TagTeam_Active() && !view->priority && !BtlCharApi_HasAuthoredCamera(objId)) {
        extern void BtlCharApi_GetNodePos(s32,s32,Vec4 *);
        Vec4 anchor,desired;
        extern f32 TagGiant_Camera(s32);
        f32 factor=Port_TagOption(TAG_OPT_CAMERA_DISTANCE)*0.01f*TagGiant_Camera(objId);
        BtlCharApi_GetNodePos(objId,0x11,&anchor);
        desired=view->pos;
        desired.x=anchor.x+(desired.x-anchor.x)*factor;
        desired.y=anchor.y+(desired.y-anchor.y)*factor;
        desired.z=anchor.z+(desired.z-anchor.z)*factor;
        if(factor!=1.0f) BtlCam_TraceStage(&view->pos,&desired,&anchor,NULL,NULL);
    }
    BtlCam_BuildView(view, 1);
    if(TagTeam_Active()) {
        extern s32 DemoCam_ApplyFighter(s32,View *,Vec4 *);
        DemoCam_ApplyFighter(TagTeam_CameraActor(TagTeam_ViewActor(side)),&view->view,&view->pos);
    }
}

/* Segment test from `to` towards `from` against the stage collision: where a camera may stand. */
s32 BtlCam_TraceStage(Vec4 *out, Vec4 *from, Vec4 *to, f32 *frac, s32 *hitObj) {
    Vec4 a;
    Vec4 b;
    struct {
        Vec4 a;
        Vec4 b;
        f32 radius;
    } seg;
    Vec4 hitPos;
    u8 unk[0x40];
    f32 t;
    s32 objA;
    s32 objB;
    s32 obj;
    s32 ret;
    f32 f;

    Vec4_Copy(out, from);
    if (Battle_GetWork()->flags & BATTLE_FLAG_LOADING) {
        if (frac != NULL) {
            *frac = 1.0f;
        }
        return 0;
    }
    Vec4_Copy(&a, to);
    Vec4_Copy(&b, from);
    objA = BtlStage_FindZoneNear(-1, &a);
    objB = BtlStage_FindZoneNear(-1, &b);
    Vec4_Copy(&seg.a, &a);
    Vec4_Copy(&seg.b, &b);
    seg.radius = 2.0f;
    /* The three outcomes are written out separately; a shared `hit:` label allocates registers differently. */
    if (objA != objB) {
        obj = objA;
        if (StgCol_TraceSphere(obj, &seg, &hitPos, &t, unk) != 0) {
            Vec4_Copy(out, &hitPos);
            ret = 1;
            f = t;
        } else {
            obj = objB;
            if (StgCol_TraceSphere(obj, &seg, &hitPos, &t, unk) != 0) {
                Vec4_Copy(out, &hitPos);
                ret = 1;
                f = t;
            } else {
                ret = 0;
                f = 1.0f;
            }
        }
    } else {
        obj = objA;
        if (StgCol_TraceSphere(obj, &seg, &hitPos, &t, unk) != 0) {
            Vec4_Copy(out, &hitPos);
            ret = 1;
            f = t;
        } else {
            f = 1.0f;
            ret = 0;
        }
    }
    if (frac != NULL) {
        *frac = f;
    }
    if (hitObj != NULL) {
        *hitObj = obj;
    }
    return ret;
}

/* Which view to show full screen when neither camera asks for it. */
s32 BtlCam_GetDefaultView(void) {
    if (Battle_GetMode() == 8) {
        if (BattleSide_GetControl(0) != 0) {
            return BattleSide_GetControl(1) == 0 ? 1 : D_002FF280[0];
        }
        return 0;
    }
    if (BattleReplay_IsActive() != 0) {
        return BtlCharApi_GetMgrUnk134();
    }
    return 0;
}

/* Split-screen only: switches the selected view between its half (1) and the full screen (0), rebuilding it. */
void BtlCam_SetLayout(s32 split, s32 apply) {
    if (TagTeam_Active()) {
        native_layout(gBtlCam->cur, split);
        BtlCam_BuildView(gBtlCam->cur, apply);
        return;
    }
    if (Battle_IsSplitScreen()) {
        BtlCamView *view = gBtlCam->cur;

        if (split != view->split) {
            if (split == 1) {
                BtlCam_SetViewLayout(view, view->index == 0 ? VIEW_LAYOUT_LEFT : VIEW_LAYOUT_RIGHT);
            } else {
                BtlCam_SetViewLayout(view, VIEW_LAYOUT_FULL);
            }
            BtlCam_BuildView(gBtlCam->cur, apply);
        }
    }
}

/* The view whose camera has the higher priority; on a tie the default view if the priority is > 0, else -1. */
s32 BtlCam_GetPriorityView(void) {
    if (TagTeam_Active()) {
        s32 a;
        for (a = 0; a < TagTeam_Count(); a++) {
            extern s32 TagTeam_ShareClashCamera(s32);
            extern s32 DemoCam_FighterActive(s32);
            s32 clash=BtlClash_State(a);
            /* Beam struggles use the native fixed participant camera, which
               does not request full screen by itself. The mod's explicit
               sharing option must still be able to promote that camera. */
            s32 beamClash=clash>=1 && clash<=5 && BtlClash_Opponent(a)>=0;
            if ((beamClash || BtlCharApi_HasCamPriority(BattleSide_GetObjId(a)) || DemoCam_FighterActive(a)) && TagTeam_ShareClashCamera(a)) return a;
        }
        return -1;
    }
    s32 best = -1;
    s32 bestPri = -9999;
    s32 count = 0;
    s32 i;

    for (i = 0; i < 2; i++) {
        s32 pri = gBtlCam->views[i].priority;

        if (bestPri < pri) {
            bestPri = pri;
            best = i;
            count = 1;
        } else if (pri == bestPri) {
            count++;
        }
    }
    if (count >= 2) {
        if (bestPri > 0) {
            return BtlCam_GetDefaultView();
        }
        return -1;
    }
    return best;
}

/* Makes one of the two battle views the selected and current one. */
void BtlCam_SelectView(s32 idx) {
    gBtlCam->cur = battle_view(idx);
    gBtlCamView = &gBtlCam->cur->view;
}

/* Loads the selected view's matrices (and scissor) for drawing. */
void BtlCam_ApplyView(s32 scissor) {
    View_Apply(&gBtlCam->cur->view, scissor);
}

#ifdef PORT
extern int Port_NetView(void); /* port/src/gs/net.c: the local player's view (0 or 1), or -1 */
#endif
/* Decides whether one full-screen view replaces the per-player views this frame; returns 1 if so. */
s32 BtlCam_UpdateOverride(void) {
    s32 ret = 0;
    s32 idx;
    if (TagTeam_Active()) {
        idx = BtlCam_GetPriorityView();
        nativeSharedActor = -1;
        if (idx >= 0 || (!TagNet_Active() && TagTeam_VisibleViews() == 1)) {
            BtlCam_SelectView(0);
            nativeSharedActor = idx >= 0 ? idx : TagTeam_ViewActor(0);
            if (idx >= 0) BtlCharApi_GetCamPose(BattleSide_GetObjId(idx), &gBtlCam->cur->pos, &gBtlCam->cur->rot);
            BtlCam_SetLayout(0, 1);
            {
                extern s32 DemoCam_ApplyFighter(s32,View *,Vec4 *);
                /* SetLayout rebuilds the matrix. Restore the participant's
                   authored shot even when it only owns this one local view;
                   the shared-camera setting concerns other players. */
                s32 camera=idx>=0?idx:TagTeam_CameraActor(TagTeam_ViewActor(0));
                DemoCam_ApplyFighter(camera,&gBtlCam->cur->view,&gBtlCam->cur->pos);
            }
            ret = 1;
        }
        if (DemoCam_IsActive()) {
            BtlCam_SelectView(0);
            BtlCam_SetLayout(0, 1);
            DemoCam_Update();
            ret = 1;
        }
        { extern s32 TagBeam_ShowcaseCamera(void); if(TagBeam_ShowcaseCamera())ret=1; }
        { extern s32 TagLobby_TestCamera(void); if(TagLobby_TestCamera())ret=1; }
        { extern void TagModeRush_CheckCameras(s32);TagModeRush_CheckCameras(ret); }
        return ret;
    }

    if (!Battle_IsSplitScreen() || BattleReplay_IsActive() != 0) {
        idx = BtlCam_GetPriorityView();
        if (idx < 0) {
            idx = BtlCam_GetDefaultView();
        }
        BtlCam_SelectView(idx);
        ret = 1;
        BtlCam_ApplyView(1);
        BtlCam_SetLayout(0, 1);
    } else {
        idx = BtlCam_GetPriorityView();
#ifdef PORT
        /* Online play: both machines run the two-player game with its two cameras, and each shows only its own
           player's view, full screen. That is this function's own case of "one view has priority", with the
           local player's view taking the place when the game itself gives none priority. */
        if (idx < 0) {
            idx = Port_NetView();
        }
#endif
        if (idx >= 0) {
            BtlCam_SelectView(idx);
            ret = 1;
            BtlCam_SetLayout(0, 1);
        }
    }
    if (DemoCam_IsActive() != 0) {
        DemoCam_Update();
        ret = 1;
    }
    return ret;
}

/* Clears the debug camera's own view and gives it the full-screen layout. */
void DbgCam_Init(void) {
    memset(&gDbgCamView, 0, sizeof(View));
    View_InitLayout(&gDbgCamView, VIEW_LAYOUT_FULL);
}

/* Free-fly camera: the pad's sticks pan (L1 held) or turn and dolly the pose, then the view is built and applied. */
void DbgCam_Update(View *view, Vec4 *pos, Vec4 *rot, s32 pad, f32 speed) {
    Mtx44 axes;
    Vec4 move;
    Vec4 tmp;
    Pad *p = &gPad[pad];
    f32 x = 0.0f;
    f32 y = 0.0f;
    f32 z = 0.0f;
    s32 pan;

    if (view == NULL) {
        view = &gDbgCamView;
    }
    pan = 0;
    if (p->gameHeld & PADG_L1) {
        pan = 1;
    }
    if (p->gameLeft[0] > 0.1f || p->gameLeft[0] < -0.1f) {
        x = p->gameLeft[0] * 0.5f + x;
    }
    if (p->gameLeft[1] > 0.1f || p->gameLeft[1] < -0.1f) {
        y += p->gameLeft[1] * 0.5f;
    }
    if (p->gameRight[1] > 0.1f || p->gameRight[1] < -0.1f) {
        z += p->gameRight[1] * 0.5f;
    }
    if (gDbgCamLocked != 0) {
        x = 0.0f;
        pan = 0;
        y = 0.0f;
        z = 0.0f;
    }
    memset(&move, 0, sizeof(Vec4));
    memset(&tmp, 0, sizeof(Vec4));
    Mtx_InverseRT(&axes, &view->world2view2);
    if (pan) {
        Vec4_Scale(&tmp, (Vec4 *)axes.m[0], x * speed);
        Vec4_Add(&move, &move, &tmp);
        Vec4_Scale(&tmp, (Vec4 *)axes.m[1], y * speed);
        Vec4_Add(&move, &move, &tmp);
    }
    Vec4_Scale(&tmp, (Vec4 *)axes.m[2], -z * speed);
    Vec4_Add(&move, &move, &tmp);
    Vec4_Add(pos, pos, &move);
    if (!pan) {
        rot->x -= y * 0.04f;
        rot->y += x * 0.04f;
        if (rot->x < -1.57f) {
            rot->x = -1.57f;
        }
        if (rot->x > 1.57f) {
            rot->x = 1.57f;
        }
        if (rot->y < -3.14159265f) {
            rot->y += 6.2831853f;
        }
        if (rot->y > 3.14159265f) {
            rot->y -= 6.2831853f;
        }
    }
    View_SetTransform(&view->world2view, &view->world2view2, pos, rot);
    View_UpdateMatrices(view, pos);
    View_Apply(view, 1);
}

/* Non-zero makes DbgCam_Update ignore the pad. */
void DbgCam_SetLocked(s32 locked) {
    gDbgCamLocked = locked;
}

/* Registers a shake request in the first slot it dominates, unless a slot already dominates it. */
void CamShake_Add(CamShake *shake, f32 strength, f32 time) {
    s32 i;

    for (i = 0; i < 4; i++) {
        if (shake->time[i] <= time && shake->strength[i] <= strength) {
            shake->time[i] = time;
            shake->strength[i] = strength;
            return;
        }
        if (time <= shake->time[i] && strength <= shake->strength[i]) {
            break;
        }
    }
}

/* Counts every shake slot down by one frame (1/30 s) and clears the expired ones. */
void CamShake_Tick(CamShake *shake) {
    s32 i;

    for (i = 0; i < 4; i++) {
        shake->time[i] -= 0.033333333f;
        if (shake->time[i] < 0.0f) {
            shake->time[i] = 0.0f;
            shake->strength[i] = 0.0f;
        }
    }
}

/* Produces this frame's random position and rotation offsets from the strongest shake slot. */
void CamShake_Calc(CamShake *shake, Vec4 *posOfs, Vec4 *rotOfs) {
    f32 strength = 0.0f;
    f32 time = 0.0f;
    f32 amp;
    s32 i;

    for (i = 0; i < 4; i++) {
        if (strength < shake->strength[i]) {
            time = shake->time[i];
            strength = shake->strength[i];
        }
    }
    Vec4_SetZeroW1(posOfs);
    Vec4_SetZero(rotOfs);
    if (strength > 0.0f) {
        amp = time * 0.05f * strength;
        if (amp > 0.1f) {
            amp = 0.1f;
        }
        rotOfs->x = ((rand() & 0xFF) - 0x7F) * 0.0078125f * amp;
        rotOfs->y = ((rand() & 0xFF) - 0x7F) * 0.0078125f * amp;
        posOfs->x = ((rand() & 0xFF) - 0x7F) * 0.5f * amp;
        posOfs->y = ((rand() & 0xFF) - 0x7F) * 0.5f * amp;
        posOfs->z = ((rand() & 0xFF) - 0x7F) * 0.5f * amp;
    }
}

/* Time left of the strongest shake slot (0 when none is active). */
f32 CamShake_GetTime(CamShake *shake) {
    f32 time = 0.0f;
    f32 strength = 0.0f;
    s32 i;

    for (i = 0; i < 4; i++) {
        if (strength < shake->strength[i]) {
            time = shake->time[i];
            strength = shake->strength[i];
        }
    }
    return time;
}

s32 TagTeam_CurrentViewActor(void) {
    s32 v;
    if (TagTeam_Active() && nativeSharedActor >= 0 && gBtlCamView == &nativeViews[0].view)
        return nativeSharedActor;
    if(TagTeam_Active()) for(v=0;v<TagTeam_CameraCount();v++)
        if(gBtlCamView==&nativeViews[v].view) return TagTeam_ViewActor(v);
    return TagTeam_ViewActor(gBtlCam->cur->index);
}

BtlCamView *BtlCam_GetNativeView(s32 i) { return battle_view(i); }

#ifdef PORT
/* The network presents one camera without changing the canonical player cameras
   used by input targeting or the simulated battle. Restore them before the
   next vertical blank, so rewind snapshots never contain a spectator choice. */
static BtlCamView onlineSavedView;
static BtlCamView *onlineSavedCurrent;
static View *onlineSavedMatrix;
static s32 onlineSavedActor,onlineSavedSingle,onlineDrawing,onlineActor;
static unsigned long long onlineSavedRandom,onlineDigest;
/* Both of the game's random generators, around anything only this copy draws: the C library's (gPortRandNext) and
   the game's Mersenne twister (gRandState: the HUD, cameras and effects draw from it while drawing, and the CPU
   fighters decide with it). Only the first was put back before: each copy drew its own camera's HUD and effects,
   used different numbers, and the CPUs then decided differently: games out of sync. */
extern u32 gRandState[624];extern s32 gRandIndex;extern unsigned long long gPortRandNext;
/* And the third: the VU0 R register's generator (Rand_Float01 / Rand_FloatRange, port/src/mathf_pc.c). Effects drawn
   with this copy's camera step it; left as drawing found it, the next blank's particles came out with other lives
   on each copy (a 2026-11-03 log: 7 more EftPart10_InitPtcl on one phone, then rand() apart: out of sync). */
extern u32 gPortVu0R;
static u32 onlineSavedVu0R,localSavedVu0R;
static u32 onlineSavedMt[624];static s32 onlineSavedMtIndex;
static u32 localSavedMt[624];static s32 localSavedMtIndex;static unsigned long long localSavedRandom;static s32 localSaved;
void TagOnline_LocalDrawBegin(void) {
    s32 i;
    localSaved=TagNet_Active() && TagTeam_Active();
    if(!localSaved)return;
    localSavedRandom=gPortRandNext;localSavedMtIndex=gRandIndex;localSavedVu0R=gPortVu0R;
    for(i=0;i<624;i++)localSavedMt[i]=gRandState[i];
    { extern void TagNet_RandDrawing(int); TagNet_RandDrawing(1); }
}
void TagOnline_LocalDrawEnd(void) {
    s32 i;
    if(!localSaved)return;
    gPortRandNext=localSavedRandom;gRandIndex=localSavedMtIndex;gPortVu0R=localSavedVu0R;
    for(i=0;i<624;i++)gRandState[i]=localSavedMt[i];
    { extern void TagNet_RandDrawing(int); TagNet_RandDrawing(0); }
    localSaved=0;
}
extern unsigned long long gPortRandNext;
extern s32 BtlScene_IsSingleView(void);
extern void BtlScene_SetSingleView(s32);
s32 TagOnline_PresentationActor(s32 fallback) { return onlineDrawing?onlineActor:fallback; }
/* The fighter this copy's player controls (-1: none, a spectator): the battle's own control seat first (it follows
   takeovers), else the room's owner list read the way Port_TagOnlineSetup assigns actors. Both are the same on every
   copy of the match. Android: guests saw the host's fighter (view 0) instead of their own; this does not depend on
   the published status or on the per-player camera seat having been filled. */
static s32 online_own_actor(s32 role) {
    TagNetConfig c;
    s32 own=TagTeam_ControlActor(role),m,t,i,actor=0;
    if(own>=0 && own<TagTeam_Count())return TagFusion_Owner(own);
    TagNet_CopyConfig((u32)&c);
    if(c.practice)return -1;
    for(m=0;m<5;m++)for(t=0;t<2;t++)if(m<c.size[t]) {
        i=(t?c.size[0]:0)+m;
        if(c.owner[i]==role && !(c.party && c.mode==TL_GAUNTLET && t==1))return actor<TagTeam_Count()?TagFusion_Owner(actor):-1;
        actor++;
    }
    return -1;
}
s32 TagOnline_BeginDraw(void) {
    s32 actor,chosen,view=0,role=TagNet_Role(),i,t,m,own=-1,shared;
    TagNetConfig c;
    if(!TagNet_Active() || !TagTeam_Active())return 0;
    if(role>=0 && role<TN_PLAYERS)own=online_own_actor(role);
    /* A player whose own fighter is down follows the battle's spectator choice for that seat (a teammate). */
    if(own>=0)actor=TagTeam_Spectating(role)?TagTeam_ViewActor(role):own;
    else if(role>=0 && role<TN_PLAYERS && !TagNet_Observer())actor=TagTeam_ViewActor(role);
    else {
        TagNet_CopyConfig((u32)&c);chosen=TagNet_View();actor=0;
        for(m=0;m<5;m++)for(t=0;t<2;t++)if(m<c.size[t]) {
            i=(t?c.size[0]:0)+m;if(i==chosen)goto found;
            actor++;
        }
        actor=0;
found:  actor=TagFusion_Owner(actor);
    }
    { extern void DemoCam_DrawSave(void),TagNet_RandDrawing(int); DemoCam_DrawSave(); TagNet_RandDrawing(1); }
    { extern unsigned long long TagOnline_Digest(void); extern int TagNet_DrawAudit(void); onlineDigest=TagNet_DrawAudit()?TagOnline_Digest():0; }
    onlineActor=actor;onlineSavedRandom=gPortRandNext;onlineSavedMtIndex=gRandIndex;onlineSavedVu0R=gPortVu0R;
    for(i=0;i<624;i++)onlineSavedMt[i]=gRandState[i];
    onlineSavedView=nativeViews[0];onlineSavedCurrent=gBtlCam->cur;onlineSavedMatrix=gBtlCamView;
    /* The raw field, as EndDraw puts it back: BtlScene_IsSingleView() is 1 whenever the screen is not split (online
       play), and writing that back set the battle's singleView after every drawn blank but not after re-run ones, so
       the battle's state depended on which blanks were shown (from the Tag Team mod's 9b02e8c). */
    onlineSavedActor=nativeSharedActor;onlineSavedSingle=gBtlScene->singleView;onlineDrawing=1;
    /* One local viewport does not mean a shared cinematic. IsSingleView also returns true for ordinary online
       gameplay, whose camera belongs to this client. Only an actual camera override (a move's shared camera, a demo
       camera) replaces that view. */
    shared=nativeSharedActor>=0 || DemoCam_IsActive();
    { extern void TagNet_CameraNote(int,int,int,int,int,int,int);
      TagNet_CameraNote(role,own,actor,shared,role>=0&&role<TN_PLAYERS?TagTeam_ViewActor(role):-1,onlineSavedSingle,BtlCam_GetPriorityView()); }
    { extern void Port_TagViewTrace(s32,s32,s32,s32,s32,s32,s32);
      Port_TagViewTrace(role,actor,TagTeam_ControlActor(role),TagTeam_CameraCount(),shared,nativeSharedActor,TagNet_IsPractice()); }
    if(shared)nativeViews[0]=*gBtlCam->cur;
    else {
        for(i=0;i<TagTeam_CameraCount();i++)if(TagTeam_ViewActor(i)==actor){view=i;break;}
        nativeViews[0]=nativeViews[view];
        if(i==TagTeam_CameraCount()) {
            chosen=TagTeam_CameraActor(actor);
            BtlCharApi_GetCamPose(BattleSide_GetObjId(chosen),&nativeViews[0].pos,&nativeViews[0].rot);
        }
    }
    nativeViews[0].index=0;BtlCam_SelectView(0);nativeSharedActor=actor;
    if(!shared) {
        BtlCam_SetLayout(0,1);
        { extern s32 DemoCam_ApplyFighter(s32,View *,Vec4 *);
          DemoCam_ApplyFighter(TagTeam_CameraActor(actor),&nativeViews[0].view,&nativeViews[0].pos); }
    }
    if(TagNet_Observer() && TagNet_FreeCamera((float *)&nativeViews[0].pos,(float *)&nativeViews[0].rot))BtlCam_SetLayout(0,1);
    BtlScene_SetSingleView(1);BtlCam_ApplyView(1);
    return 1;
}
void TagOnline_EndDraw(void) {
    if(!onlineDrawing)return;
    nativeViews[0]=onlineSavedView;gBtlCam->cur=onlineSavedCurrent;gBtlCamView=onlineSavedMatrix;
    nativeSharedActor=onlineSavedActor;BtlScene_SetSingleView(onlineSavedSingle);View_Apply(gBtlCamView,0);onlineDrawing=0;
    gPortRandNext=onlineSavedRandom;gRandIndex=onlineSavedMtIndex;gPortVu0R=onlineSavedVu0R;
    { s32 k; for(k=0;k<624;k++)gRandState[k]=onlineSavedMt[k]; }
    { extern void DemoCam_DrawRestore(void),TagNet_RandDrawing(int); DemoCam_DrawRestore(); TagNet_RandDrawing(0); }
    { /* (the battle as drawing found it, and as it left it: the same, or the log says where it changed) */
      extern unsigned long long TagOnline_Digest(void); extern void TagNet_DrawChanged(unsigned long long,unsigned long long);
      extern int TagNet_DrawAudit(void);
      if(TagNet_DrawAudit()){unsigned long long after=TagOnline_Digest(); if(after!=onlineDigest)TagNet_DrawChanged(onlineDigest,after);} }
}
#endif

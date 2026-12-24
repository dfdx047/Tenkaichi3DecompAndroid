#include "common.h"
#include "battle/view_a.h"
#ifdef DRAGONRAGE_BTBR
#include "btbr_patches.h"
#endif
#include "battle/orbit_cam.h"
#include "sys/common.h"
#include "sys/fade.h"
#include "sys/file.h"
#include "sys/heap.h"
#ifdef PORT
#include "battle/bobj_a.h"
extern void Bpe_Decode(void *src, void *dst, s32 *size);
extern void Port_TagTeamFatal(const char *message);
#endif

/*
 * ChrView, 0x25D468..0x25DE68: the character model viewer of the menus. It runs the battle's object, stage and
 * scene modules without a battle: one character model at a time on a backdrop (file 0x197), turned with the
 * orbit camera. All callers of the public functions are in the menu overlay. See battle/view_a.h.
 *
 * A new model is loaded by a job (ChrView_StepLoad) into the buffer that is not on screen; the old model is
 * destroyed when the new one has been set up, three frames after its object was created.
 */

extern void *memset(void *dst, s32 c, u32 n);

/* local views of the battle modules used here */
typedef struct ChrViewBattleWork {
    /* 0x0000 */ u8 unk0[0x19F0];
    /* 0x19F0 */ u64 flags; /* 0x100 = paused */
} ChrViewBattleWork;

typedef struct ChrViewStage {
    /* 0x00 */ s32 unk0[2];
    /* 0x08 */ s32 flags;   /* bit 0: not ready */
} ChrViewStage;

/* gCommonRes->unk20: the viewer keeps its backdrop file there */
typedef struct ChrViewCommon {
    /* 0x00 */ s32 unk0;
    /* 0x04 */ void *stage;
} ChrViewCommon;

extern ChrViewBattleWork *Battle_GetWork(void);
extern s32 File_GetSize(s32 id);
extern void BtlRes_LoadSingle(s32 fromHeap, void *slot, s32 model);
extern s32 BtlObj_Create(s32 type, void *res, s32 active);
extern u8 *BtlObj_Get(s32 id);
extern s32 BtlObj_Destroy(s32 id);
#ifndef PORT
extern void BtlObjAnim_PlayModel(u8 *obj, s32 anim, s32 mode);
#endif
extern void BtlObj_SetPartVisible(u8 *obj, u32 part, s32 on);
extern void BtlObj_Init(s32 prealloc);
extern void BtlObj_Term(void);
extern void BtlObj_SetUnk44FC4(f32 value);
extern void BtlObj_UpdateAll(void);
extern void BtlObj_UpdateVisibility(s32 view);
extern void BtlObj_FinishVisibility(s32 split);
extern void BtlStage_Update(void);
extern void BtlStage_Term(void);
extern void BtlScene_Init(s32 layerMask);
extern void BtlScene_Term(void);
extern void BtlScene_Update(void);
extern void BtlScene_Draw(s32 first);
extern void StgAmb_Init(void);
extern void StgAmb_Term(void);
extern void StgModel_InitStage(void);
extern void StgFx_Init(void);
extern void StgFx_Term(void);
extern void StgFx_DrawPreNoCheck(void);
extern void Gfx_MarkPass(s32 pass);
extern void Gfx_AddDefaultEnv(void);
extern void Ot_Init(void);
extern void Ot_Term(void);
extern s32 Ot_Draw(void);
extern void Dma_ResetBuffers(void);
extern void Adx_StopAll(void);
extern void Load_RunBlocking(void);
extern void Dbg_ProfMark(void *prof);
extern void Dbg_ProfColor(void *prof, u32 color);
extern void StgModel_Cull(void *view);
extern void StgModel_Draw(void *view);
extern void BtlObjDraw_Draw(void);

extern u8 gBattleProf[];
extern ChrViewStage *gBtlStage;

/* sys/file.h declares two parameters; the call passes a third (0), which File_Request ignores */
extern void *File_Request3(s32 id, void *buf, s32 unused) __asm__("File_Request");

/* Defined here: this object's .sdata (0x2FF108). */
ChrView *gChrView = NULL;

#define BTL_OBJ_FLAGS(obj) (*(u32 *)((obj) + 0xA40))

/* File id of a character's model: costume n, or its damaged version. */
s32 ChrView_GetModelFile(s32 chara, s32 costume, s32 damaged) {
#ifdef DRAGONRAGE_BTBR
    return Btbr_ModelFile(chara, costume, damaged);
#elif defined(PORT)
    {
        extern s32 PortGame_IsBT4(void);
        extern s32 Port_SkinFile(s32 chara, s32 code, s32 kind, s32 variant);

        if (!PortGame_IsBT4() && costume >= 8) {
            return Port_SkinFile(chara, costume, 0, damaged != 0);
        }
    }
    return PortGame_Model(chara,costume,damaged);
#endif
    if (damaged != 0) {
        return chara * 10 + costume + (CHRVIEW_FILE_FIRST + 4);
    }
    return chara * 10 + costume + CHRVIEW_FILE_FIRST;
}

/* The character's entry in the table of common file 4, NULL for an id that is not a character. */
ChrViewInfo *ChrView_GetCharaInfo(u32 chara) {
    ChrViewInfo *table = PACK_AT(gCommonRes->data[2], 1);
    if (chara >= PortGame_CharacterCount()) {
        return NULL;
    }
    return &table[chara];
}

/* Takes a model buffer off the free list. */
ChrViewSlot *ChrView_AllocSlot(void) {
    ChrViewSlot *slot = (ChrViewSlot *)SList_PopFront(&gChrView->free);

    if (slot == NULL) {
        return NULL;
    }
    return slot;
}

/* Puts a model buffer back on the free list. */
s32 ChrView_FreeSlot(ChrViewSlot *slot) {
    if (slot != NULL) {
        SList_PushFront(&gChrView->free, &slot->node);
        return 1;
    }
    return 0;
}

/* The viewer, which starts with its load job. */
ChrView *ChrView_Get(void) {
    return gChrView;
}

/* The model on screen. */
ChrViewSlot *ChrView_GetCur(void) {
    return gChrView->cur;
}

void ChrView_SetCur(ChrViewSlot *slot) {
    gChrView->cur = slot;
}

/* 1 while a model is being loaded. */
s32 ChrView_IsLoading(void) {
    return gChrView->loading;
}

void ChrView_SetLoading(s32 loading) {
    gChrView->loading = loading;
}

/* Points the orbit camera at a character: target height and distance come from the character table. */
void ChrView_SetupCamera(s32 chara) {
    ChrViewInfo *info = ChrView_GetCharaInfo(chara);

    if (info != NULL) {
        OrbitCam_Reset();
        OrbitCam_SetFloorClamp(1);
        OrbitCam_SetTarget(0.0f, info->targetY, 0.0f);
        OrbitCam_SetAngles(0.0f, 3.14159265f, 0.0f);
        OrbitCam_SetDist(info->dist);
        if (gChrView->zoom != 0) {
            OrbitCam_SetDistRange(3.0f, 100.0f);
        } else {
            OrbitCam_SetDistRange(info->dist, info->dist);
        }
        OrbitCam_SetPitchLimit(0.78539816f);
    }
}

/* Load job: waits, reads the model into a free buffer, creates its object, and after three frames swaps it in. */
#ifdef PORT
#include <stdio.h>
static s32 sChrViewCap; /* the room of each model buffer of the viewer that is up */
#endif
s32 ChrView_StepLoad(ChrViewJob *job) {
    s32 file;
    ChrViewSlot *old;

    switch (job->state) {
    case 0:
        ChrView_SetLoading(1);
        if (job->count++ >= gChrView->delay) {
            job->state++;
        }
        if (gChrView->delay != 0) {
            break;
        }
        /* fall through */
    case 1:
        file = ChrView_GetModelFile(job->chara, job->costume, job->damaged);
        job->slot = ChrView_AllocSlot();
        if (job->slot == NULL) {
            return 1;
        }
#ifdef PORT
        if (sChrViewCap > 0 && File_GetSize(file) > sChrViewCap) { /* (read whole, it would be written past the buffer) */
            fprintf(stderr, "bt3: viewer: model file %d is %d bytes, more than its buffer (%d): not shown\n", (int)file,
                    (int)File_GetSize(file), (int)sChrViewCap);
            ChrView_FreeSlot(job->slot);
            job->slot = NULL;
            ChrView_SetLoading(0);
            return 1;
        }
#endif
        BtlRes_LoadSingle(0, &job->slot->file, file);
        job->state++;
        break;
    case 2:
        if (File_UpdateRequests() == 0) {
            return 0;
        }
        job->slot->obj = BtlObj_Create(3, &job->slot->file, 1);
        job->obj = BtlObj_Get(job->slot->obj);
#ifdef PORT
        {
            BobjObj *obj = (BobjObj *)job->obj;
            /* B14 moved the viewer stance out of several costume files.
               Motion zero in the fighter's animation bank is that same idle. */
            if (PortGame_IsBT4() && !obj->mdl.modelAnims[gChrView->anim]) {
                s32 id = PortGame_Animation(job->chara), size = File_GetSize(id), decoded = 0;
                u32 *bank = File_LoadSync(id, NULL, 0);
                u32 start = bank[1] & ~3u, end = bank[2] & ~3u;
                if (bank[0] < 1 || bank[0] > 512 || start < (bank[0]+2)*4 ||
                    end <= start+4 || end > (u32)size ||
                    *(u32 *)((u8 *)bank+start) < 148 ||
                    *(u32 *)((u8 *)bank+start) > (u32)PortGame_AnimationCapacity())
                    Port_TagTeamFatal("Invalid character viewer idle animation.");
                Bpe_Decode((u8 *)bank+start, job->slot->idleMotion, &decoded);
                Heap_Free(bank);
                if (PortGame_CheckAnimation(job->slot->idleMotion, decoded) < 0)
                    Port_TagTeamFatal("Invalid character viewer idle animation.");
                obj->mdl.modelAnims[gChrView->anim] = job->slot->idleMotion;
            }
            BtlObjAnim_PlayModel(obj, gChrView->anim, 2);
        }
#else
        BtlObjAnim_PlayModel(job->obj, gChrView->anim, 2);
#endif
        BTL_OBJ_FLAGS(job->obj) &= ~0x02000000;
        BtlObj_SetPartVisible(job->obj, 0, 0);
        job->count = 0;
        job->state++;
        /* fall through */
    case 3:
        if (job->count++ >= 3) {
            ChrView_SetupCamera(job->chara);
            BtlObj_SetPartVisible(job->obj, 0, 1);
            old = ChrView_GetCur();
            if (old != NULL) {
                BtlObj_Destroy(old->obj);
                ChrView_FreeSlot(old);
            }
            ChrView_SetCur(job->slot);
            gChrView->stageOn = 1;
            gChrView->visible = 1;
            StgAmb_Init();
            ChrView_SetLoading(0);
            return 1;
        }
        break;
    default:
        return 1;
    }
    return 0;
}

/* Job run once by ChrView_Init: reads the backdrop file. */
s32 ChrView_StepLoadStage(ChrViewJob *job) {
    ChrViewCommon *res = (ChrViewCommon *)gCommonRes->unk20;

    switch (job->state) {
    case 0:
        res->stage = File_Request3(DISC_RESOURCE(CHRVIEW_FILE_STAGE, 0x619), NULL, 0);
        job->state++;
        break;
    case 1:
        return File_UpdateRequests() != 0;
    default:
        return 1;
    }
    return 0;
}

/* Stops a load in progress: frees its buffer (and its object, if it was created) and empties the job queue. */
s32 ChrView_CancelLoad(void) {
    if (ChrView_IsLoading() == 1) {
        if (gChrView->job.slot != NULL) {
            if (gChrView->job.state >= 3) {
                BtlObj_Destroy(gChrView->job.slot->obj);
            }
            ChrView_FreeSlot(gChrView->job.slot);
        }
        File_CancelRequests();
        Job_Clear();
        ChrView_SetLoading(0);
        return 1;
    }
    return 0;
}

/* Takes the model off the screen. Returns 1 if there was one. */
s32 ChrView_Hide(void) {
    ChrViewSlot *slot = ChrView_GetCur();

    gChrView->stageOn = 0;
    StgAmb_Term();
    gChrView->visible = 0;
    if (ChrView_IsLoading() == 1) {
        ChrView_CancelLoad();
    }
    if (slot != NULL) {
        BtlObj_Destroy(slot->obj);
        ChrView_FreeSlot(slot);
        ChrView_SetCur(NULL);
        return 1;
    }
    return 0;
}

/* Starts loading a character model; it replaces the one on screen when it is ready. */
s32 ChrView_Show(s32 chara, s32 costume, s32 damaged) {
    ChrViewJob *job;

    if (ChrView_IsLoading() == 1) {
        ChrView_CancelLoad();
    }
    job = &ChrView_Get()->job;
    memset(job, 0, sizeof(ChrViewJob));
    job->step = ChrView_StepLoad;
    job->chara = chara;
    job->costume = costume;
    job->damaged = damaged;
    Job_Push((Job *)job);
    return 1;
}

/* One frame of the viewer: camera from pad 0, objects, then the stage, the model and the scene are drawn. */
void ChrView_Update(void) {
    View *view;

    OrbitCam_Update(1);
    Dbg_ProfMark(gBattleProf);
    if (gChrView->stageOn != 0) {
        gBtlStage->flags &= ~1;
    } else {
        gBtlStage->flags |= 1;
    }
    BtlObj_UpdateAll();
    Dbg_ProfColor(gBattleProf, 0x80FFFFFF);
    if (ChrView_IsVisible()) {
        BtlObj_UpdateVisibility(0);
        BtlObj_FinishVisibility(0);
        BtlStage_Update();
        BtlScene_Update();
        view = gBtlCamView;
        Dbg_ProfMark(gBattleProf);
        Gfx_MarkPass(1);
        StgModel_Cull(view);
        StgModel_Draw(view);
        Dbg_ProfColor(gBattleProf, 0x80FF4040);
        Dbg_ProfMark(gBattleProf);
        Gfx_MarkPass(3);
        StgFx_DrawPreNoCheck();
        Dbg_ProfColor(gBattleProf, 0x80FFFFFF);
        Dbg_ProfMark(gBattleProf);
        Gfx_MarkPass(2);
        BtlObjDraw_Draw();
        Dbg_ProfColor(gBattleProf, 0x8040FF40);
        Gfx_MarkPass(0);
        Dbg_ProfMark(gBattleProf);
        Gfx_MarkPass(4);
        Gfx_AddDefaultEnv();
        BtlScene_Draw(1);
        Ot_Draw();
        Dbg_ProfColor(gBattleProf, 0x804040FF);
        Dbg_ProfMark(gBattleProf);
        Gfx_MarkPass(0);
        Dbg_ProfColor(gBattleProf, 0x804040FF);
    }
}

/* Non-zero once a model is on screen. */
s32 ChrView_IsVisible(void) {
    return gChrView->visible;
}

/* Starts the viewer: two model buffers, the battle object, stage and scene modules, the backdrop, a fade in. */
void ChrView_Init(void) {
#ifdef PORT
    sChrViewCap = CHRVIEW_MODEL_SIZE;
#endif
    s32 i;
    ChrViewJob *job;

    Battle_GetWork()->flags &= ~0x100;
    gChrView = Heap_Alloc(sizeof(ChrView), 0x20, 0, HEAP_ANY);
    memset(gChrView, 0, sizeof(ChrView));
    gChrView->anim = 7;
    for (i = 0; i < CHRVIEW_SLOT_COUNT; i++) {
        gChrView->slot[i].file[0].buf = Heap_Alloc(
#ifdef PORT
            PortGame_IsBT4() ? 0xE6800 :
#endif
            CHRVIEW_MODEL_SIZE, 0x40, 0, HEAP_ANY);
        gChrView->slot[i].file[0].size = 0;
        gChrView->slot[i].file[0].id = -1;
        *(s32 *)gChrView->slot[i].file[0].buf = 0;
#ifdef PORT
        if (PortGame_IsBT4())
            gChrView->slot[i].idleMotion = Heap_Alloc(PortGame_AnimationCapacity(), 0x20, 0, HEAP_ANY);
#endif
        SList_PushFront(&gChrView->free, &gChrView->slot[i].node);
    }
    BtlObj_Init(0);
    BtlObj_SetUnk44FC4(1.0f);
    OrbitCam_Init();
    Job_Clear();
    job = &ChrView_Get()->job;
    memset(job, 0, sizeof(ChrViewJob));
    job->step = ChrView_StepLoadStage;
    Job_Push((Job *)job);
    Load_RunBlocking();
    StgModel_InitStage();
    StgAmb_Term();
    StgFx_Init();
    Ot_Init();
    BtlScene_Init(8);
    Fade_Start(0, 1, 1.0f);
}

#ifdef PORT
/* ---- the character selects' fighter (src/menu/port_charsel.c) ----
   Runs in a world of its own, whatever the mode, online above all. Port_WorldEnter (port/src/gs/state.c) puts in the
   game's variables what this code left in them the frame before, and Port_WorldLeave puts the game's values back; what
   it allocates comes from a part of the port's memory no saved state holds (Heap_Alloc while the world is in), and it
   reads its files by itself, away from the game's file queue. So no game variable, heap block, file request or random
   number is different for having shown a fighter: the two sides of an online match stay the same with this on one of
   them only, and the screen below (a Training, a lobby) leaves it no less room. All that stays is what it adds to
   the frame's display list, like any drawing. It is never torn down: the world is just forgotten.

   The fighter plays the entrance pose of a fight's intro (motion 0x180, as BtlCtrl_StartEntrance has it) and goes on
   into its own hold (0x181 in a loop, as BtlAct_Action01); without one it stays on its last frame. */
#include <stdio.h>
#define CHRVIEW_PORT_ANIM_SIZE 0x160800 /* BTL_RES_ANIM0_SIZE */
#ifdef DRAGONRAGE_BTBR
#define CHRVIEW_PORT_MOTION_SIZE 0x10000 /* Beta 5 expanded motion buffer (64 KB) */
#else
#define CHRVIEW_PORT_MOTION_SIZE 0xC000 /* BOBJ_WORK_LAYER_SIZE */
#endif
#define CHRVIEW_PORT_MODEL_MIN 0x4000   /* a number with no costume behind it is a stub of 2,048 bytes */
#ifdef __APPLE__
#define CHRVIEW_HOST __attribute__((section("__DATA,__porthst")))
#else
#define CHRVIEW_HOST __attribute__((section(".porthst")))
#endif
extern void Port_WorldEnter(void);
extern void Port_WorldLeave(void);
extern void Port_WorldForget(void);
extern void Port_WorldCaptureBegin(void);
extern void Port_WorldCaptureEnd(void);
extern void Port_WorldNoteDma(u32 a, u32 b, s32 size);
extern s32 File_PortReadRaw(s32 id, void *buf, s32 cap);
extern s32 File_PortReadRawStart(s32 id, void *buf, s32 cap);
extern s32 File_PortSize(s32 id);
extern s32 File_PortReadRawPoll(s32 job);
extern void File_PortReadRawCancel(void);
extern u32 Port_LoadTimeUs(void);
extern s32 BtlObjAnim_PortPlay(u8 *obj, void *buf, s32 anim, s32 mode);
extern s32 BtlObjAnim_PortStopped(u8 *obj);
extern void BtlObjAnim_PortPlace(u8 *obj, f32 x, f32 yaw, f32 scale, const f32 *feet);
extern s32 BtlObjAnim_PortFeet(u8 *obj, f32 *feet);
extern u32 *gDmaCur;
extern s32 gDmaVif1Started;
extern u32 gDmaBuf[2];
extern s32 gDmaBufSize;

/* what the screen reads with the game's values in place */
static CHRVIEW_HOST s32 sHostVisible[2], sHostPedestal[2];
static CHRVIEW_HOST f32 sHostCx[2], sHostCy[2], sHostRx[2], sHostRy[2];
static CHRVIEW_HOST void *sHostStage;
static CHRVIEW_HOST s32 sHostLive;

/* in the world only: one viewer a side (two people choosing, the select in two halves) */
static ChrView *sPortView[2];
static void *sPortMotion[2][CHRVIEW_SLOT_COUNT];
static s32 sPortStanding[2];
static s32 sPortChara[2], sPortCostume[2], sPortShown[2];
static f32 sPortX[2];
static ChrViewSlot *sPortNew[2];
static s32 sPortCount[2];
/* how far the feet of the fighter shown, and of the one on its way, are from where they belong */
static f32 sPortFeet[2][3];
static f32 sPortFeetNew[2][3];
static s32 sPortPinned[2], sPortPinnedNew[2];
/* A fighter whose files are being read (ChrView_PortReadStep): by a thread of the port's, while the frames go on. Read
   in the frame, as before, they made the frame where the cursor came to rest tens of milliseconds longer on this
   machine alone; online the other machine (on the game's own select) then waited for this one or went back over the
   blanks it had guessed, and both dropped frames. */
static ChrViewSlot *sPortReading[2]; /* the buffer its files go into; NULL: none being read */
static s32 sPortReadJob[2];          /* the read under way (File_PortReadRawStart); 0: it was read in the frame */
static s32 sPortReadGot[2];          /* (that one's bytes) */
static s32 sPortReadCap[2];          /* (the room it was given) */
/* Each slot's model and motion buffers as large as they were made: the game's sizes, or a mod's larger file. */
static s32 sPortCap[2][CHRVIEW_SLOT_COUNT][2];
static s32 sPortReadStep[2];         /* 0 its costume's model, 1 the first costume's model instead, 2 its motions */
static s32 sPortReadChara[2], sPortReadCostume[2], sPortReadModel[2];
static u32 sPortReadSince[2];

/* The fighters kept on the pedestal by their feet; every other one stands where its motion puts it. */
#define CHRVIEW_CHARA_GARLIC_JR 118
#define CHRVIEW_CHARA_SLUG 123
#define CHRVIEW_CHARA_METAL_COOLER 128
#define CHRVIEW_CHARA_TAOPAIPAI 148

static s32 ChrView_PortPinned(s32 chara) {
    return chara == CHRVIEW_CHARA_GARLIC_JR || chara == CHRVIEW_CHARA_SLUG || chara == CHRVIEW_CHARA_METAL_COOLER ||
           chara == CHRVIEW_CHARA_TAOPAIPAI;
}

s32 ChrView_PortVisible(s32 side) {
    return sHostVisible[side];
}

s32 ChrView_PortPedestal(s32 side, f32 *cx, f32 *cy, f32 *rx, f32 *ry) {
    *cx = sHostCx[side];
    *cy = sHostCy[side];
    *rx = sHostRx[side];
    *ry = sHostRy[side];
    return sHostPedestal[side];
}

static void *ChrView_PortMem(s32 size) {
    return Heap_Alloc(size, 0x40, 0, HEAP_ANY);
}

static void ChrView_PortOneView(s32 side) {
    s32 i;

    sPortView[side] = gChrView = ChrView_PortMem(sizeof(ChrView));
    memset(gChrView, 0, sizeof(ChrView));
    memset(sPortCap[side], 0, sizeof(sPortCap[side])); /* (the buffers below are the game's sizes again) */
    gChrView->anim = 7;
    for (i = 0; i < CHRVIEW_SLOT_COUNT; i++) {
        gChrView->slot[i].file[0].buf = ChrView_PortMem(CHRVIEW_MODEL_SIZE);
        gChrView->slot[i].file[0].id = -1;
        gChrView->slot[i].file[1].buf = ChrView_PortMem(CHRVIEW_PORT_ANIM_SIZE);
        gChrView->slot[i].file[1].id = -1;
        sPortMotion[side][i] = ChrView_PortMem(CHRVIEW_PORT_MOTION_SIZE);
        SList_PushFront(&gChrView->free, &gChrView->slot[i].node);
    }
    sPortChara[side] = -1;
    sPortCostume[side] = -1;
    sPortShown[side] = -1;
    sPortNew[side] = NULL;
}

static void ChrView_PortInit(s32 split) {
    ChrViewCommon *res = (ChrViewCommon *)gCommonRes->unk20;
    s32 got;

    Battle_GetWork()->flags &= ~0x100;
    ChrView_PortOneView(0);
    sPortView[1] = NULL;
    if (split) {
        ChrView_PortOneView(1);
    }
    BtlObj_Init(0);
    BtlObj_SetUnk44FC4(1.0f);
    OrbitCam_Init();
    OrbitCam_SetPadLocked(1);
    res->stage = ChrView_PortMem(0x400000);
    got = File_PortReadRaw(CHRVIEW_FILE_STAGE, res->stage, 0x400000);
    fprintf(stderr, "bt3: select: the viewer's world is up (backdrop %d bytes, %d side(s))\n", (int)got, (int)(split ? 2 : 1));
    StgModel_InitStage();
    StgFx_Init();
    Ot_Init();
    BtlScene_Init(8);
    Fade_Start(0, 1, 1.0f);
}

/* One of a fighter's files, into buf: begun on the port's thread, or (no thread) read now. */
static void ChrView_PortRead(s32 side, s32 id, void *buf, s32 cap) {
    sPortReadCap[side] = cap;
    sPortReadJob[side] = File_PortReadRawStart(id, buf, cap);
    if (sPortReadJob[side] == 0) {
        sPortReadGot[side] = File_PortReadRaw(id, buf, cap);
    }
}

/* The room of a slot's model (f 0) or motion (f 1) buffer. */
static s32 ChrView_PortCap(s32 side, ChrViewSlot *slot, s32 f) {
    s32 at = slot - sPortView[side]->slot;
    s32 cap = sPortCap[side][at][f];

    return cap > 0 ? cap : f == 0 ? CHRVIEW_MODEL_SIZE : CHRVIEW_PORT_ANIM_SIZE;
}

/* A read that filled its buffer to the end: a mod's model or motions can be larger than the game's buffer. A fight's
   File_Request reads a file whole whatever the buffer, so such a fighter shows there; here it was cut at the buffer's
   size and the select showed no fighter (or a broken one). The slot's buffer is made as large as the file (the
   viewer's own memory, never the game's) and 1 returned: the file is to be read again into it. 0: it was whole. */
static s32 ChrView_PortGrow(s32 side, ChrViewSlot *slot, s32 f, s32 id, s32 got) {
    s32 at = slot - sPortView[side]->slot;
    s32 size, room;
    void *buf;

    if (got < sPortReadCap[side] || (size = File_PortSize(id)) <= got) {
        return 0;
    }
    room = (size + 0xFFFF) & ~0xFFFF;
    buf = ChrView_PortMem(room);
    if (buf == NULL) {
        fprintf(stderr, "bt3: select: file %d is %d bytes, more than its buffer (%d), and no room for it: cut\n", (int)id, (int)size,
                (int)got);
        return 0;
    }
    fprintf(stderr, "bt3: select: file %d is %d bytes, more than its buffer (%d, a mod's): read again whole\n", (int)id, (int)size,
            (int)got);
    Heap_Free(slot->file[f].buf);
    slot->file[f].buf = buf;
    sPortCap[side][at][f] = room;
    ChrView_PortRead(side, id, buf, room);
    return 1;
}

/* Begins reading a fighter into a free buffer of this side's viewer. 0: no buffer free. */
static s32 ChrView_PortLoad(s32 side, s32 chara, s32 costume) {
    ChrViewSlot *slot = ChrView_AllocSlot();

    if (slot == NULL) {
        return 0;
    }
    sPortReading[side] = slot;
    sPortReadChara[side] = chara;
    sPortReadCostume[side] = costume;
    sPortReadModel[side] = ChrView_GetModelFile(chara, costume, 0);
    sPortReadStep[side] = 0;
    sPortReadSince[side] = Port_LoadTimeUs();
    ChrView_PortRead(side, sPortReadModel[side], slot->file[0].buf, ChrView_PortCap(side, slot, 0));
    return 1;
}

static void ChrView_PortDrop(ChrViewSlot *slot);

/* This side shows no fighter. */
static void ChrView_PortNone(void) {
    if (gChrView->cur != NULL) {
        ChrView_PortDrop(gChrView->cur);
        gChrView->cur = NULL;
        gChrView->visible = 0;
    }
}

/* A frame of the reading: when its files are there, the fighter's object is made. chara and costume: the fighter wanted
   now (one read for a fighter no longer wanted is let go: the next frame reads the one that is). */
static void ChrView_PortReadStep(s32 side, s32 chara, s32 costume) {
    ChrViewSlot *slot = sPortReading[side];
    s32 got = sPortReadJob[side] != 0 ? File_PortReadRawPoll(sPortReadJob[side]) : sPortReadGot[side];
    s32 at;
    u32 *head;
    u8 *obj;

    if (got < 0) {
        return; /* (still being read) */
    }
    sPortReadJob[side] = 0;
    head = (u32 *)slot->file[0].buf;
    if (chara != sPortReadChara[side] || costume != sPortReadCostume[side]) {
        ChrView_FreeSlot(slot);
        sPortReading[side] = NULL;
        return;
    }
    if (sPortReadStep[side] == 0 && got < CHRVIEW_PORT_MODEL_MIN) {
#ifdef DRAGONRAGE_BTBR
        s32 fallback = 0;
#else
        s32 fallback = (costume >= 8 && (((costume - 8) & 3) != 0)) ? (8 + ((costume - 8) & ~3)) : 0;
#endif

        sPortReadModel[side] = ChrView_GetModelFile(chara, fallback, 0);
        sPortReadStep[side] = 1;
        ChrView_PortRead(side, sPortReadModel[side], head, ChrView_PortCap(side, slot, 0));
        return;
    }
    if (ChrView_PortGrow(side, slot, sPortReadStep[side] < 2 ? 0 : 1, sPortReadStep[side] < 2 ? sPortReadModel[side] : slot->file[1].id, got)) {
        return; /* (a mod's larger file: read again whole) */
    }
    head = (u32 *)slot->file[0].buf;
    if (sPortReadStep[side] < 2) {
        /* (what was read has the table a model starts with, and the entries BtlObjMdl_BindFiles goes through) */
        if (got < CHRVIEW_PORT_MODEL_MIN || head[3] == head[4] || head[2] == head[3] || head[12] == head[13]) {
            fprintf(stderr, "bt3: select: fighter %d has no model (file %d, %d bytes; entries 2..4 %x %x %x, 12..13 %x %x)\n", (int)chara,
                    (int)sPortReadModel[side], (int)got, got >= 64 ? (unsigned)head[2] : 0u, got >= 64 ? (unsigned)head[3] : 0u,
                    got >= 64 ? (unsigned)head[4] : 0u, got >= 64 ? (unsigned)head[12] : 0u, got >= 64 ? (unsigned)head[13] : 0u);
            ChrView_FreeSlot(slot);
            sPortReading[side] = NULL;
            ChrView_PortNone();
            return;
        }
        slot->file[0].id = sPortReadModel[side];
        slot->file[0].size = got;
        memset(slot->file[1].buf, 0, 0x1000); /* an empty motion file leaves an empty table */
#ifdef DRAGONRAGE_BTBR
        {
            s32 animId = Btbr_AnimationFile(chara, costume);
            if (costume != 0 && File_PortSize(animId) <= 2048) {
                animId = Btbr_AnimationFile(chara, 0);
            }
            slot->file[1].id = animId;
        }
#elif defined(PORT)
        {
            extern s32 PortGame_IsBT4(void);
            extern s32 Port_SkinFile(s32 chara, s32 code, s32 kind, s32 variant);

            slot->file[1].id = (!PortGame_IsBT4() && costume >= 8) ? Port_SkinFile(chara, costume, 8, 0) : (chara * 10 + CHRVIEW_FILE_FIRST + 8);
        }
#else
        slot->file[1].id = chara * 10 + CHRVIEW_FILE_FIRST + 8;
#endif
        sPortReadStep[side] = 2;
        ChrView_PortRead(side, slot->file[1].id, slot->file[1].buf, ChrView_PortCap(side, slot, 1));
        return;
    }
    slot->file[1].size = got;
    sPortReading[side] = NULL;
    fprintf(stderr, "bt3: select: fighter %d read in %u ms, beside the frames\n", (int)chara,
            (unsigned)((Port_LoadTimeUs() - sPortReadSince[side]) / 1000u));
    at = slot - gChrView->slot;
    slot->obj = BtlObj_Create(3, &slot->file, 1);
    if (slot->obj < 0) {
        ChrView_FreeSlot(slot);
        ChrView_PortNone();
        return;
    }
    obj = BtlObj_Get(slot->obj);
    /* (Taopaipai's entrance comes flying from far off, on his pillar: he goes straight to his hold) */
    if (chara == CHRVIEW_CHARA_TAOPAIPAI && BtlObjAnim_PortPlay(obj, sPortMotion[side][at], 0x181, 2)) {
        sPortStanding[side] = 1;
    } else if (BtlObjAnim_PortPlay(obj, sPortMotion[side][at], 0x180, 1)) {
        sPortStanding[side] = 0;
    } else {
        BtlObjAnim_PlayModel(obj, gChrView->anim, 2);
        sPortStanding[side] = 1;
    }
    BTL_OBJ_FLAGS(obj) &= ~0x32000000; /* (no shadow pass for it, already while it is not on screen) */
    BtlObj_SetPartVisible(obj, 0, 0);
    sPortNew[side] = slot;
    sPortCount[side] = 0;
    memset(sPortFeetNew[side], 0, sizeof(sPortFeetNew[side]));
    sPortPinnedNew[side] = ChrView_PortPinned(chara);
    sPortShown[side] = chara;
}

/* A point of the world on the screen's 512 x 448, by the frame's camera. */
static void ChrView_PortProject(f32 x, f32 y, f32 z, f32 *sx, f32 *sy) {
    Mtx44 *m = &gBtlCamView->world2screen;
    f32 w = x * m->m[0][3] + y * m->m[1][3] + z * m->m[2][3] + m->m[3][3];

    if (w == 0.0f) {
        w = 1.0f;
    }
    *sx = (x * m->m[0][0] + y * m->m[1][0] + z * m->m[2][0] + m->m[3][0]) / w - 1792.0f;
    *sy = (x * m->m[0][1] + y * m->m[1][1] + z * m->m[2][1] + m->m[3][1]) / w - 1824.0f;
}

static void ChrView_PortDrop(ChrViewSlot *slot) {
    BtlObj_Destroy(slot->obj);
    ChrView_FreeSlot(slot);
}

/* One frame. For each side the fighter wanted (chara < 0: none), standing at screenX on the screen's 512 across and turned
   by yaw. split: two people choosing, two fighters in one view: one camera, framed for the first character and a little
   back, each fighter scaled to what its own framing would have made of it. What the screen drew before this stays
   behind them. */
void ChrView_PortFrame(f32 *screenX, f32 *yaw, s32 *chara, s32 *costume, s32 split) {
    u32 *dma = gDmaCur;
    s32 vif = gDmaVif1Started;
    ChrViewCommon *res;
    void *gameStage;
    s32 side;
    s32 sides = split ? 2 : 1;
    s32 any = 0;
    ChrViewInfo *ref = ChrView_GetCharaInfo(0);

    {
        extern void ChrView_PortStageEnd(void);

        ChrView_PortStageEnd();
    }
    Port_WorldEnter();
    gDmaCur = dma;
    gDmaVif1Started = vif;
    res = (ChrViewCommon *)gCommonRes->unk20;
    gameStage = res->stage;
    res->stage = sHostStage;

    if (!sHostLive) {
        Port_WorldNoteDma(gDmaBuf[0], gDmaBuf[1], gDmaBufSize);
        Port_WorldCaptureBegin();
        ChrView_PortInit(split);
        Port_WorldCaptureEnd();
        sHostLive = 1;
        if (split) {
            gChrView = sPortView[0];
            ChrView_SetupCamera(0);
            OrbitCam_SetDistRange(ref->dist / 0.8f, ref->dist / 0.8f);
            OrbitCam_SetDist(ref->dist / 0.8f);
        }
    }
    for (side = 0; side < sides; side++) {
        static CHRVIEW_HOST s32 sDebChara[2] = {-2, -2}, sDebCostume[2] = {-2, -2};
        static CHRVIEW_HOST u32 sDebUs[2] = {0, 0};
        u32 nowUs = Port_LoadTimeUs();

        gChrView = sPortView[side];
        if (chara[side] != sDebChara[side] || costume[side] != sDebCostume[side]) {
            sDebChara[side] = chara[side];
            sDebCostume[side] = costume[side];
            sDebUs[side] = nowUs;
        }
        /* a new fighter: wait 150ms when scrolling rapidly across the grid (keeps UI locked at 60 FPS and prevents
           PS2 heap churn/OOM when browsing many fighters), unless no fighter is shown yet. */
        if (sPortReading[side] != NULL) {
            ChrView_PortReadStep(side, chara[side], costume[side]);
        } else if (sPortNew[side] == NULL && (chara[side] != sPortChara[side] || costume[side] != sPortCostume[side])) {
            s32 settled = (gChrView->cur == NULL) || ((u32)(nowUs - sDebUs[side]) >= 150000u);
            if (settled) {
#ifdef DRAGONRAGE_BTBR
                s32 ok = chara[side] >= 0 && chara[side] < (s32)PortGame_CharacterCount() && ChrView_PortLoad(side, chara[side], costume[side]);
#else
                s32 ok = chara[side] >= 0 && chara[side] < CHRVIEW_CHARA_COUNT && ChrView_PortLoad(side, chara[side], costume[side]);
#endif

                if (!ok) {
                    ChrView_PortNone();
                }
                sPortChara[side] = chara[side];
                sPortCostume[side] = costume[side];
            }
        }
        if (sPortNew[side] != NULL && sPortCount[side]++ >= 3) {
            ChrViewSlot *fresh = sPortNew[side];

            sPortNew[side] = NULL;
            if (!split) {
                ChrView_SetupCamera(sPortShown[side]);
            }
            BtlObj_SetPartVisible(BtlObj_Get(fresh->obj), 0, 1);
            if (gChrView->cur != NULL) {
                ChrView_PortDrop(gChrView->cur);
            }
            gChrView->cur = fresh;
            memcpy(sPortFeet[side], sPortFeetNew[side], sizeof(sPortFeet[side]));
            sPortPinned[side] = sPortPinnedNew[side];
            gChrView->stageOn = 1;
            gChrView->visible = 1;
        }
    }
    OrbitCam_Update(0);
    gBtlStage->flags &= ~1;
    for (side = 0; side < sides; side++) {
        ChrViewSlot *cur;

        gChrView = sPortView[side];
        cur = gChrView->cur;
        sHostVisible[side] = gChrView->visible;
        any |= gChrView->visible;
        if (cur != NULL) {
            u8 *obj = BtlObj_Get(cur->obj);
            ChrViewInfo *info = ChrView_GetCharaInfo(sPortShown[side]);
            f32 scale = 1.0f;

            if (!sPortStanding[side] && BtlObjAnim_PortStopped(obj)) {
                BtlObjAnim_PortPlay(obj, sPortMotion[side][cur - gChrView->slot], 0x181, 2);
                sPortStanding[side] = 1;
            }
            if (info != NULL) {
                f32 a;
                f32 b;
                f32 unused;
                f32 h = split ? ref->targetY : info->targetY;

                ChrView_PortProject(0.0f, h, 0.0f, &a, &unused);
                ChrView_PortProject(1.0f, h, 0.0f, &b, &unused);
                sPortX[side] = b != a ? (screenX[side] - a) / (b - a) : 0.0f;
                if (split && info->dist > 0.0f) {
                    scale = ref->dist / info->dist;
                }
            }
            BTL_OBJ_FLAGS(obj) &= ~0x30000000; /* no hard shadow: the screen lays a soft one on the pedestal */
            if (sPortPinned[side]) {
                BtlObjAnim_PortPlace(obj, sPortX[side], yaw[side], scale, &sPortFeet[side][0]);
            } else {
                BtlObjAnim_PortPlace(obj, sPortX[side], yaw[side], scale, NULL);
            }
        }
    }
    BtlObj_UpdateAll();
    for (side = 0; side < sides; side++) {
        ChrViewSlot *cur = sPortView[side]->cur;
        f32 now[3];
        s32 k;

        sHostPedestal[side] = 0;
        /* (eased: a pose going on to the next does not jump, and a walk on the spot does not rock the fighter) */
        if (cur != NULL && sPortPinned[side] && BtlObjAnim_PortFeet(BtlObj_Get(cur->obj), now)) {
            for (k = 0; k < 3; k++) {
                sPortFeet[side][k] += (now[k] - sPortFeet[side][k]) * 0.2f;
            }
        }
        if (sPortNew[side] != NULL && sPortPinnedNew[side]) {
            BtlObjAnim_PortFeet(BtlObj_Get(sPortNew[side]->obj), sPortFeetNew[side]);
        }
    }
    if (any) {
        gChrView = sPortView[0];
        BtlObj_UpdateVisibility(0);
        BtlObj_FinishVisibility(0);
        BtlStage_Update();
        BtlScene_Update();
        Gfx_MarkPass(2);
        BtlObjDraw_Draw();
        Gfx_MarkPass(0);
        Gfx_MarkPass(4);
        Gfx_AddDefaultEnv();
        BtlScene_Draw(1);
        Ot_Draw();
        Gfx_MarkPass(0);
        for (side = 0; side < sides; side++) {
            ChrViewInfo *info = ChrView_GetCharaInfo(sPortShown[side]);

            if (info != NULL && sPortView[side]->visible) {
                f32 s = split && info->dist > 0.0f ? ref->dist / info->dist : 1.0f;
                f32 r = info->targetY * s * 0.62f;
                f32 cx;
                f32 cy;
                f32 ex;
                f32 ey;
                f32 fx;
                f32 fy;

                ChrView_PortProject(sPortX[side], 0.0f, 0.0f, &cx, &cy);
                ChrView_PortProject(sPortX[side] + r, 0.0f, 0.0f, &ex, &ey);
                ChrView_PortProject(sPortX[side], 0.0f, r, &fx, &fy);
                sHostCx[side] = cx;
                sHostCy[side] = cy;
                sHostRx[side] = ex > cx ? ex - cx : cx - ex;
                sHostRy[side] = fy > cy ? fy - cy : cy - fy;
                sHostPedestal[side] = 1;
            }
        }
    }

    sHostStage = res->stage;
    res->stage = gameStage;
    dma = gDmaCur;
    vif = gDmaVif1Started;
    Port_WorldLeave();
    gDmaCur = dma;
    gDmaVif1Started = vif;
}

/* The screen is left: the world is forgotten, nothing of it was ever in the game. */
void ChrView_PortEnd(void) {
    {
        extern void ChrView_PortStageEnd(void);

        ChrView_PortStageEnd(); /* (the stage select's arena, if that is the world up) */
    }
    File_PortReadRawCancel(); /* (no fighter's file is written into the viewer's memory any more: it is let go) */
    if (sHostLive) {
        Port_WorldForget();
    }
    sHostLive = 0;
    sHostVisible[0] = sHostVisible[1] = 0;
    sHostPedestal[0] = sHostPedestal[1] = 0;
    sHostStage = NULL;
}

/* ---- the stage select's arena (src/menu/port_stagesel.c) ----
   The stage under the cursor in 3D behind the choice, filmed by its own intro cameras (the three cuts a fight opens
   with, BtlSeqStageIntro), over and over. The same kind of world as the fighters' above: the stage file is read from the
   disc in use into the world's memory and nothing of it reaches the game. Another stage: the world is forgotten and made
   again. Returns 1 when this frame drew it, 0 when there is nothing to show (the caller keeps its picture). */
#ifdef DRAGONRAGE_BTBR
extern int Btbr_StageFile(int kind, int stage);
extern int Btbr_StageSelectable(int id);
#define CHRVIEW_PORT_STAGES 134 /* Beta 5 native stages (0..133) */
#define CHRVIEW_PORT_STAGE_ID(s) Btbr_StageFile(0, (s))
#else
#define CHRVIEW_PORT_STAGE_FILE 0x171 /* battle/battle_work.h BTL_FILE_STAGE (+ stage) */
#define CHRVIEW_PORT_STAGES 0x3E /* the disc's and the added ones (0x23 is "random", no arena of its own) */
/* A stage's model file (battle/battle_load.c BTL_STAGE_MODEL): the disc's, or an added stage's own. Read through the
   port's file layer, so a modified disc's and a mod's stages are the ones seen. */
#define CHRVIEW_PORT_STAGE_ID(s) ((s) >= 0x24 ? 0xD48 + 70000 + ((s) - 0x24) : (s) + CHRVIEW_PORT_STAGE_FILE)
#endif
#define CHRVIEW_PORT_STAGE_MAX 0x1800000
extern void DemoCam_Init(void);
extern s32 DemoCam_PlayStageAnim(s32 idx);
extern s32 DemoCam_IsActive(void);
extern s32 DemoCam_Update(void);
extern void StgAmb_SetSeScale(f32 scale);
extern void StgAmb_SetBgmScale(f32 scale);
extern void sceGsSyncPath();
static CHRVIEW_HOST s32 sStgLive, sStgCut;
static CHRVIEW_HOST s32 sStgId, sStgBad; /* the stage in the world, the one that could not be (both +1; 0 none) */
static CHRVIEW_HOST void *sStgFile;

void ChrView_PortStageEnd(void) {
    if (sStgLive) {
        sceGsSyncPath(0, 0); /* (what the last frame drew is read out of the world's memory) */
        Port_WorldForget();
    }
    sStgLive = 0;
    sStgId = 0;
}

static s32 ChrView_PortStageCut(void) {
    s32 k;

    for (k = 0; k < 3; k++) {
        s32 cut = sStgCut;

        sStgCut = (sStgCut + 1) % 3;
        if (DemoCam_PlayStageAnim(cut)) {
            return 1;
        }
    }
    return 0;
}

s32 ChrView_PortStageFrame(s32 stage) {
    u32 *dma;
    s32 vif, size, ok = 1;
    ChrViewCommon *res;
    void *gameStage;

#ifdef DRAGONRAGE_BTBR
    if (stage < 0 || stage >= CHRVIEW_PORT_STAGES || stage == 0x23 || !Btbr_StageSelectable(stage) || !Port_WorldCan()) {
#else
    if (stage < 0 || stage >= CHRVIEW_PORT_STAGES || stage == 0x23 || PortGame_IsBT4() || !Port_WorldCan()) {
#endif
        ChrView_PortStageEnd();
        return 0;
    }
    if (sStgLive && sStgId != stage + 1) {
        ChrView_PortStageEnd();
    }
    if (sStgBad == stage + 1) {
        return 0;
    }
    size = File_PortSize(CHRVIEW_PORT_STAGE_ID(stage));
    if (size <= 0 || size > CHRVIEW_PORT_STAGE_MAX) {
        sStgBad = stage + 1;
        return 0;
    }
    if (!sStgLive && sHostLive) { /* (one world at a time: the fighters' is made again when their screen is back) */
        sceGsSyncPath(0, 0);
        ChrView_PortEnd();
        sPortReading[0] = sPortReading[1] = NULL;
    }
    dma = gDmaCur;
    vif = gDmaVif1Started;
    Port_WorldEnter();
    gDmaCur = dma;
    gDmaVif1Started = vif;
    res = (ChrViewCommon *)gCommonRes->unk20;
    gameStage = res->stage;
    if (!sStgLive) {
        s32 cap = (size + 0x7FF) & ~0x7FF;
        u32 since = Port_LoadTimeUs();

        Port_WorldNoteDma(gDmaBuf[0], gDmaBuf[1], gDmaBufSize);
        Port_WorldCaptureBegin();
        Battle_GetWork()->flags &= ~0x100;
        BtlObj_Init(0);
        BtlObj_SetUnk44FC4(1.0f);
        sStgFile = Heap_Alloc(cap, 0x40, 0, HEAP_ANY);
        res->stage = sStgFile;
        ok = sStgFile != NULL && File_PortReadRaw(CHRVIEW_PORT_STAGE_ID(stage), sStgFile, cap) > 0;
        if (ok) {
            StgModel_InitStage();
            StgAmb_Term();
            StgFx_Init();
            Ot_Init();
            BtlScene_Init(8);
            DemoCam_Init();
            sStgCut = 0;
            ok = ChrView_PortStageCut();
            Fade_Start(0, 1, 1.0f);
        }
        Port_WorldCaptureEnd();
        sStgLive = 1;
        sStgId = stage + 1;
        fprintf(stderr, "bt3: stage select: arena %d (%d bytes) %s in %u ms\n", (int)stage, (int)size, ok ? "up" : "FAILED",
                (unsigned)((Port_LoadTimeUs() - since) / 1000));
    }
    res->stage = sStgFile;
    if (ok) {
        StgAmb_SetBgmScale(0.0f);
        StgAmb_SetSeScale(0.0f);
        if (!DemoCam_IsActive()) {
            ChrView_PortStageCut();
        }
        gBtlStage->flags &= ~1;
        DemoCam_Update();
        BtlStage_Update();
        BtlScene_Update();
        Gfx_MarkPass(1);
        StgModel_Cull(gBtlCamView);
        StgModel_Draw(gBtlCamView);
        Gfx_MarkPass(3);
        StgFx_DrawPreNoCheck();
        Gfx_MarkPass(0);
        Gfx_MarkPass(4);
        Gfx_AddDefaultEnv();
        BtlScene_Draw(1);
        Ot_Draw();
        Gfx_MarkPass(0);
    }
    res->stage = gameStage;
    dma = gDmaCur;
    vif = gDmaVif1Started;
    Port_WorldLeave();
    gDmaCur = dma;
    gDmaVif1Started = vif;
    if (!ok) {
        ChrView_PortStageEnd();
        sStgBad = stage + 1;
    }
    return ok;
}

/* PC build, for a screen that opens the viewer while it is up (the mod grid of the character select): as ChrView_Init,
   with its backdrop read in the background instead of behind the loading screen. The screen steps the jobs
   (Job_Run) each frame and calls ChrView_PortInitDone until it says 1; only then is the viewer used. */
static s32 sChrViewPortReady; /* (ChrView_PortInitDone: the rest of the set-up is done) */
static s32 sChrViewKeepMusic; /* (ChrView_PortTermKeepMusic) */
extern void MapBgm_Stop(void);

void ChrView_Term(void);

/* As ChrView_Term, for a screen opened over another whose music plays on (the mod grid of the character select):
   every sound is not stopped, only the stage's. */
void ChrView_PortTermKeepMusic(void) {
    sChrViewKeepMusic = 1;
    ChrView_Term();
    sChrViewKeepMusic = 0;
}

void ChrView_PortInitAsync(void) {
    s32 i;

    sChrViewPortReady = 0;
    sChrViewCap = PORT_MODVIEW_MODEL_SIZE;
    ChrViewJob *job;

    Battle_GetWork()->flags &= ~0x100;
    gChrView = Heap_Alloc(sizeof(ChrView), 0x20, 0, HEAP_ANY);
    memset(gChrView, 0, sizeof(ChrView));
    gChrView->anim = 7;
    for (i = 0; i < CHRVIEW_SLOT_COUNT; i++) {
        gChrView->slot[i].file[0].buf = Heap_Alloc(PORT_MODVIEW_MODEL_SIZE, 0x40, 0, HEAP_ANY);
        gChrView->slot[i].file[0].size = 0;
        gChrView->slot[i].file[0].id = -1;
        *(s32 *)gChrView->slot[i].file[0].buf = 0;
        SList_PushFront(&gChrView->free, &gChrView->slot[i].node);
    }
    BtlObj_Init(0);
    BtlObj_SetUnk44FC4(1.0f);
    OrbitCam_Init();
    Job_Clear();
    job = &ChrView_Get()->job;
    memset(job, 0, sizeof(ChrViewJob));
    job->step = ChrView_StepLoadStage;
    Job_Push((Job *)job);
}

/* 1 once the backdrop is in and the viewer is set up (it then does the rest of what ChrView_Init does after its
   load); 0 while it is still being read. */
s32 ChrView_PortInitDone(void) {
    if (gChrView == NULL) {
        return 0;
    }
    if (sChrViewPortReady) {
        return 1;
    }
    if (Job_Run()) {
        return 0;
    }
    {
        StgModel_InitStage();
        StgAmb_Term();
        StgFx_Init();
        Ot_Init();
        BtlScene_Init(8);
        sChrViewPortReady = 1;
    }
    return 1;
}
#endif

/* Ends the viewer and frees everything ChrView_Init set up, the backdrop file included. */
void ChrView_Term(void) {
    s32 i;

    BtlObj_Term();
    for (i = 0; i < CHRVIEW_SLOT_COUNT; i++) {
        Heap_Free(gChrView->slot[i].file[0].buf);
#ifdef PORT
        if (gChrView->slot[i].idleMotion) Heap_Free(gChrView->slot[i].idleMotion);
#endif
    }
    Heap_Free(gChrView);
    File_CancelRequests();
    Job_Clear();
    OrbitCam_Term();
    StgFx_Term();
    BtlStage_Term();
    BtlScene_Term();
    Ot_Term();
    Dma_ResetBuffers();
#ifdef PORT
    if (sChrViewKeepMusic) { /* (only the stage's looping sound: the screen's music goes on) */
        MapBgm_Stop();
    } else {
        Adx_StopAll();
    }
#else
    Adx_StopAll();
#endif
    Heap_Free(((ChrViewCommon *)gCommonRes->unk20)->stage);
    Fade_ResetAll();
}

extern int TagBattle_Active(void);
#include "common.h"
#ifdef PORT
#include "battle/ai_brain.h"
#endif
#include "battle/emotes.h"
#include <stdlib.h>
#include <stdio.h>
#include "battle/battle.h"
#include "battle/tag_team_native.h"
#include "sys/adx.h"
#include "sys/dma.h"
#include "sys/job.h"
#include "sys/pad.h"
#include "sys/game_pad.h"
#include "battle/training.h"
#include "menu/port_screen.h"
#include "menu/tbo_art.h"

#include "tag_team_hud.inc"
#include "tag_team_result.inc"
#include "tag_team_online.inc"
extern s32 *BtlMember_GetActiveGauge(void *);
extern s32 BtlSeq_GetState(void);
#include "dev_rules.inc"
#ifdef BT4_TAG_TEAM_EXPANDED
#include "tag_team_assist.inc"
#include "battle/btl_input.h"
#include "tag_team_revive.inc"
#include "tag_team_relay.inc"
#include "battle/tag_team_fusion.h"
s32 TagFusion_Ticking(void){return BtlSeq_IsFighting() && !(Battle_GetWork()->flags&(BATTLE_FLAG_PAUSE|BATTLE_FLAG_LOADING));}
void TagFusion_TestPause(s32 on){if(getenv("BT4_RENDER_TEST")&&getenv("BT4_TAG_FUSION_TEST")){if(on)Battle_GetWork()->flags|=BATTLE_FLAG_PAUSE;else Battle_GetWork()->flags&=~BATTLE_FLAG_PAUSE;}}
#include "tag_team_assist_audit.inc"
#include "tag_team_relay_audit.inc"
#include "tag_team_revive_audit.inc"
#include "tag_team_spectator_audit.inc"
#include "tag_team_rules_audit.inc"
#include "tag_team_damage_audit.inc"
#include "tag_team_online_coop_audit.inc"

static void TagOffline_UpdateSplitSpectators(void) {
    if (!Battle_IsSplitScreen() || TagBattle_Network()) return;
    const s32 canWatch = BtlSeq_IsFighting() &&
        !(Battle_GetWork()->flags & (BATTLE_FLAG_PAUSE | BATTLE_FLAG_LOADING));
    for (s32 player = 0; player < PAD_COUNT; ++player) {
        const u32 pressed = canWatch ? gPad[player].gamePressed : 0;
        const s32 direction = pressed & (PADG_R1 | PADG_RIGHT) ? 1 :
                              pressed & (PADG_L1 | PADG_LEFT) ? -1 : 0;
        const f32 *stick = gPad[player].right;
        const f32 yaw = canWatch && (stick[0] > .15f || stick[0] < -.15f) ? stick[0] : 0;
        const f32 pitch = canWatch && (stick[1] > .15f || stick[1] < -.15f) ? stick[1] : 0;
        TagBattle_UpdateSplitSpectator(player, direction, yaw, pitch);
    }
}
#endif

static void TagOffline_ResetBeans(void){
    extern int Port_TagOfflineBeans(void);
    s32 actor, beans=Port_TagOfflineBeans();
    for(actor=0;actor<10;++actor)sTagBeans[actor]=beans;
}

static void TagOffline_UseBeans(void){
    extern int Port_TagOfflineBeans(void);
    extern void BtlMember_AddHealth(void *,s32);
    s32 actor;
    if(!Port_TagOfflineBeans()||!BtlSeq_IsFighting()||
       (Battle_GetWork()->flags&(BATTLE_FLAG_PAUSE|BATTLE_FLAG_LOADING)))return;
    for(actor=0;actor<TagBattle_Count();++actor){
        s32 hp,maximum;
        if(!sTagBeans[actor])continue;
        const TagHealthRule *healthRule = TagBattle_HealthRule(actor);
        if (healthRule && healthRule->frozen) continue;
        hp=BtlCharApi_GetHp(actor);
        maximum=BtlCharApi_GetHpMax(actor);
        if(hp<=0||hp>=maximum)continue;
        if(BattleSide_GetControl(actor)==BTL_CONTROL_PAD){
            Pad *pad=TagBattle_CommandPad(actor);
            if(!(pad->held&PAD_L2)||!(pad->pressed&PAD_SELECT))continue;
            TagBattle_ConsumeCommand(actor,PAD_SELECT);
        }else if(hp>maximum/4)continue;
        BtlMember_AddHealth(BtlChar_Get(actor),maximum-hp);
        --sTagBeans[actor];
        if(getenv("BT4_RENDER_TEST"))
            fprintf(stderr,"tag offline: healed actor=%d, beans=%d\n",actor,sTagBeans[actor]);
    }
}

/*
 * Battle scene top level, 0x12B570..0x12BD58. The frame order, the pause/restart/exit protocol and the
 * split-screen differences are described in include/battle/battle.h.
 *
 * Everything this file calls is another module; the ones still called func_XXXXXXXX are described here
 * from a first read of their code (not decompiled):
 *
 *   sound       Snd_StopBankAndResume(n)   two sound-driver commands (0xA, then 6 with (n, 0)); n = 0x3C at restart
 *               Snd_SendFighters      per-frame, walks both sides' fighters through 0x207460 / 0x2074B8
 *   scene mgr   BtlScene_Init(0) init / BtlScene_Term term / BtlScene_Reset(0) reset / BtlScene_Update and
 *               BtlScene_PostUpdate the two per-frame updates / BtlScene_Draw(first) draw / BtlScene_SetSingleView(v)
 *               stores v in mgr+0x24. Next module (0x12C9F0..), state at gp 0x2FE9A0 (0x34 bytes); its
 *               init also runs BtlPool_Init.
 *               BtlScene_CheckStageChange      per-frame, not in modes 4..7: walks a table of that module (count at +0x6400)
 *   loader      BtlLoad_PollCharaRequest / BtlLoad_PollObjectRequest   per side: poll 0x20B200 / 0x20B248 for a pending request and
 *               push a loader Job (step functions 0x1278B0 / 0x127680), i.e. in-battle streaming
 *               BattleResult_Finish      at Term: fills the BattleResult block (calls 0x128BC8)
 *   fighters    BtlChars_CheckStart, BtlChars_SampleInput, BtlChars_UpdateInput, BtlChars_UpdateMain, BtlChars_PostScene, BtlChars_EndFrame:
 *               each is a loop "for every BtlChar_Get(i): per-fighter step", skipped under
 *               BATTLE_FLAG_PAUSE and/or BATTLE_FLAG_LOADING. They are the phases of the fighter update.
 *               BtlAiMgr_Init init / BtlAiMgr_Term term / BtlAiMgr_Update update: 0xA60-byte block at gp
 *               0x2FEB10 holding two 0x520-byte entries (one per side)
 *               StgNav_Init init / StgNav_Term term: 0x14-byte manager at gp 0x2FEB0C with two 0xC00 buffers
 *               EftDet_Update      four sub-updates (0x1AF8D8, 0x1B0910, 0x1B10F0, 0x1B0030), skipped when paused
 *   stage       StgModel_InitStage binds the stage data from gCommonRes->0x24; BtlStage_Reset reset,
 *               BtlStage_Term term (state at gp 0x2FEBE0); StgModel_Cull(view) and StgModel_Draw(view)
 *               draw the stage for one view (skipped under BATTLE_FLAG_LOADING)
 *               BtlStage_Update      per-frame update of the 0x24xxxx stage-side systems (skipped when LOADING)
 *   effects     StgFx_Init init / StgFx_Term term / StgFx_Reset reset of a group of a dozen
 *               subsystems (0x105F30..0x109848 and 0x244000..0x248000), enable word at gp 0x2FF208;
 *               StgFx_DrawPre, StgFx_DrawNop, StgFx_DrawPost, StgFx_DrawOverlay are its four draw passes
 *   objects     BtlObj_UpdateAll per-frame update of the object list (lighting colour, list walk);
 *               BtlObj_UpdateVisibility(view) builds the visibility data of every listed object for one view;
 *               BtlObj_FinishVisibility(split) finishes it for 1 (split == 0) or 2 views
 *   gfx         Ot_Init init / Ot_Term term of a 0x48-byte block at gp 0x2FE8A0;
 *               Gfx_AddDefaultEnv emits a direct GS packet (0x102208) before the fighter pass;
 *               Ot_Draw ends the fighter pass; Gfx_MarkPass(n) is an empty stub taking a pass id
 *               BtlObjDraw_Draw      a full-screen pass between the first two effect passes
 *   overlays    Font_FlushAll (0x23A2D0(0)); FontIcon_Stub23D1E0 is an empty stub
 *   menu side   Gsc_Update walks the list at 0x333B80; BtlScript_Update acts in sequence states 3 and 5 only
 */

extern s32 gBtlCamView;    /* current view, set by BtlCam_SelectView / BtlCam_ApplyView */
extern s32 gBattleProf[];  /* argument of the stripped profiler stubs */

extern void Gfx_BeginFrame(void);
extern void Gfx_EndFrame(s32 vsyncs);
extern void Snd_Update(void);
extern void Fade_Start(s32 idx, s32 dir, f32 seconds);
extern void Fade_ResetAll(void);
extern void Dbg_ProfMark(s32 *prof);
extern void Dbg_ProfColor(s32 *prof, u32 rgba);

extern void Battle_ResetWork(void);
extern void Battle_Load(void);
extern void Battle_Unload(void);
extern void Battle_UpdateWork(void);

extern void BtlChar_AllocAll(s32 sides);
extern void BtlChar_FreeAll(void);
extern void BtlChar_ResetAll(void);

extern void BtlCam_Init(void);
extern void BtlCam_Term(void);
extern void BtlCam_SelectView(s32 view);
extern void BtlCam_ApplyView(s32 setScissor);
extern void BtlCam_UpdateView(s32 view);
extern s32 BtlCam_UpdateOverride(void);

extern void BtlGame_Reset(void);
extern void BtlGame_Init(void);
extern void BtlGame_Term(void);
extern void BtlGame_PreUpdate(void);
extern s32 BtlGame_Update(void);
extern void BtlGame_Draw(void);

extern void Gfx_AddDefaultEnv(void);
extern void Gfx_MarkPass(s32 pass);
extern void Ot_Init(void);
extern void Ot_Term(void);
extern void Ot_Draw(void);
extern void BtlObjDraw_Draw(void);
extern void StgModel_InitStage(void);
extern void StgModel_Cull(s32 view);
extern void StgModel_Draw(s32 view);
extern void Snd_StopBankAndResume(s32 arg);
extern void Snd_SendFighters(void);
extern void BtlLoad_PollObjectRequest(void);
extern void BtlLoad_PollCharaRequest(void);
extern void BattleResult_Finish(void);
extern void BtlScene_Init(s32 arg);
extern void BtlScene_Term(void);
extern void BtlScene_Update(void);
extern void BtlScene_PostUpdate(void);
extern void BtlScene_Reset(s32 arg);
extern void BtlScene_Draw(s32 first);
extern void BtlScene_SetSingleView(s32 singleView);
extern void BtlScene_CheckStageChange(void);
extern void EftDet_Update(void);
extern void StgNav_Term(void);
extern void StgNav_Init(void);
extern void BtlAiMgr_Init(void);
extern void BtlAiMgr_Term(void);
extern void BtlAiMgr_Update(void);
extern void BtlChars_SampleInput(void);
extern void BtlChars_CheckStart(void);
extern void BtlChars_UpdateInput(void);
extern void BtlChars_UpdateMain(void);
extern void BtlChars_PostScene(void);
extern void BtlChars_EndFrame(void);
extern void Font_FlushAll(void);
extern void FontIcon_Stub23D1E0(void);
extern void BtlStage_Reset(void);
extern void BtlStage_Term(void);
extern void BtlStage_Update(void);
extern void StgFx_Reset(void);
extern void StgFx_Init(void);
extern void StgFx_Term(void);
extern void StgFx_DrawPre(void);
extern void StgFx_DrawNop(void);
extern void StgFx_DrawPost(void);
extern void StgFx_DrawOverlay(void);
extern void BtlObj_UpdateAll(void);
extern void BtlObj_UpdateVisibility(s32 view);
extern void BtlObj_FinishVisibility(s32 split);
extern void Gsc_Update(void);
extern void BtlScript_Update(void);
#ifdef PORT
extern void PortPanels_SetBattleActive(s32 active);
#endif
#ifdef PORT
#include "duel_round.inc"
#endif
/* Puts every battle subsystem back to the start of a match (first start and rematch) and fades in over 1 s. */
s32 Battle_Restart(void) {
#ifdef PORT
    /* The preceding frame can still reference models and effect buffers that
       the reload/reset below is about to release. */
    sceGsSyncPath(0, 0);
    BtlEmote_Reset();
#endif
    Snd_StopBankAndResume(0x3C);
#ifdef BT4_TAG_TEAM_EXPANDED
    /* Clear temporary pad ownership before the native roster reads its pads. */
    TagFusion_Reset();
#endif
    TagBattle_ResetPairs();
    if(TagBattle_Network())TagOnline_Reset();
    sTagResultActive=0;
    if(TagBattle_Active()){extern void BattleReplay_SetActive(s32 active);BattleReplay_SetActive(0);}
#ifdef PORT
    BtlAiMgr_FinishAdaptive(BattleResult_GetFlags());
#endif
    Battle_ResetWork();
    BtlScene_Reset(0);
    StgFx_Reset();
    BtlGame_Reset();
    BtlStage_Reset();
    BtlChar_ResetAll();
    Training_Restart();
    TagOffline_ResetBeans();
#ifdef BT4_TAG_TEAM_EXPANDED
    TagAssist_Reset();
    TagRelay_Reset();
    TagRevive_Reset();
#endif
    Fade_ResetAll();
    Fade_Start(0, 1, 1.0f);
    return 0;
}

/* Loads the battle data, creates every battle subsystem, then starts the first match. */
s32 Battle_Init(void) {
    DevRules_Reset();
    {extern void Port_TagBattleRenderSet(s32);Port_TagBattleRenderSet(TagBattle_Active());}
#ifdef PORT
    Duel_EnterRound(0);
#endif
    Battle_Load();
    StgFx_Init();
    StgModel_InitStage();
    BtlChar_AllocAll(TagBattle_Count());
    BtlAiMgr_Init();
#ifdef PORT
    BtlAiMgr_StartAdaptive();
#endif
    BtlCam_Init();
    StgNav_Init();
    BtlGame_Init();
    Ot_Init();
    BtlScene_Init(0);
    Battle_Restart();
#ifdef PORT
    if (getenv("BT4_RENDER_TEST") && getenv("BT4_ZW_TEST_FIGHT")) {
        extern s32 BattleSide_GetStartCostume(s32 side);
        if (BattleSide_GetStartCostume(0) >= 8 || BattleSide_GetStartCostume(1) >= 8) {
            puts("BT4 Z Warriors: custom fighter battle initialized");
            fflush(stdout);
        }
    }
#endif
#ifdef PORT
    PortPanels_SetBattleActive(1);
#endif
    return 0;
}

/* Stores the result and destroys every battle subsystem. */
s32 Battle_Term(void) {
#ifdef PORT
    PortPanels_SetBattleActive(0);
    sceGsSyncPath(0, 0);
#endif
    {extern void Port_TagBattleRenderSet(s32);Port_TagBattleRenderSet(0);}
    BattleResult_Finish();
#ifdef PORT
    BtlAiMgr_FinishAdaptive(BattleResult_GetFlags());
#endif
    Adx_StopAll();
    BtlChar_FreeAll();
    BtlCam_Term();
    BtlScene_Term();
    Ot_Term();
    StgFx_Term();
    BtlStage_Term();
    BtlAiMgr_Term();
    StgNav_Term();
    BtlGame_Term();
    Battle_Unload();
    Fade_ResetAll();
    Dma_ResetBuffers();
    Job_Clear();
    return 0;
}

/* One frame of simulation: fighters, scene, loaders, cameras, visibility. Returns 0 when one full-screen view is forced. */
s32 Battle_Update(void) {
    s32 i;
    s32 singleView;
    extern void Heap_TagCheck(s32 phase);
    Heap_TagCheck(0);


    BtlChars_UpdateInput();
#ifdef BT4_TAG_TEAM_EXPANDED
    TagFusion_Update();
    TagAssist_Update();
    TagRelay_Update();
    TagRevive_Update();
#endif
    Heap_TagCheck(10);
    BtlChars_UpdateMain();
    Heap_TagCheck(1);
    BtlScene_Update();
    Heap_TagCheck(2);
    EftDet_Update();
    Heap_TagCheck(3);
    BtlScene_PostUpdate();
    BtlChars_PostScene();
    Heap_TagCheck(4);
    BtlScene_CheckStageChange();
    BtlLoad_PollCharaRequest();
    BtlLoad_PollObjectRequest();
    BtlStage_Update();
    Heap_TagCheck(5);
    BtlCam_SelectView(0);
    BtlCam_UpdateView(0);
    BtlCam_SelectView(1);
    BtlCam_UpdateView(1);
    singleView = BtlCam_UpdateOverride();
    BtlChars_EndFrame();
    Heap_TagCheck(6);
    BtlObj_UpdateAll();
    if (Battle_IsSplitScreen() && !singleView) {
        for (i = 0; i < 2; i++) {
            BtlCam_SelectView(i);
            BtlCam_ApplyView(0);
            BtlObj_UpdateVisibility(i);
        }
        BtlObj_FinishVisibility(1);
    } else {
        BtlObj_UpdateVisibility(0);
        BtlObj_FinishVisibility(0);
    }
    BtlScene_SetSingleView(singleView);
    return singleView == 0;
}

/* Draws the frame with one view: stage, effects, fighters, effects, HUD, overlays. */
s32 Battle_Draw(void) {
    s32 *prof = gBattleProf;
    s32 view = gBtlCamView;
    { extern void TagBattle_HudCaptureView(void *view); TagBattle_HudCaptureView((void *)view); }

    Dbg_ProfMark(prof);
    Gfx_MarkPass(1);
    StgModel_Cull(view);
    StgModel_Draw(view);
#ifdef PORT
    if(getenv("BT4_RENDER_TEST")&&getenv("BT4_MAP_ART_CAPTURE")){Gfx_MarkPass(0);return 0;}
#endif
    Dbg_ProfColor(prof, 0x80FF4040);
    Dbg_ProfMark(prof);
    Gfx_MarkPass(3);
    StgFx_DrawPre();
    Dbg_ProfColor(prof, 0x80FFFFFF);
    Dbg_ProfMark(prof);
    Gfx_MarkPass(2);
    BtlObjDraw_Draw();
    Dbg_ProfColor(prof, 0x8040FF40);
    Dbg_ProfMark(prof);
    Gfx_MarkPass(3);
    StgFx_DrawNop();
    Dbg_ProfColor(prof, 0x80FFFFFF);
    Dbg_ProfMark(prof);
    Gfx_MarkPass(4);
    Gfx_AddDefaultEnv();
    BtlScene_Draw(1);
    Ot_Draw();
    Dbg_ProfColor(prof, 0x804040FF);
    Dbg_ProfMark(prof);
    Gfx_MarkPass(3);
    StgFx_DrawPost();
    Dbg_ProfColor(prof, 0x80FFFFFF);
    Dbg_ProfMark(prof);
    Gfx_MarkPass(0);
    BtlGame_Draw();
    Dbg_ProfColor(prof, 0x80FF40FF);
    Dbg_ProfMark(prof);
    Gfx_MarkPass(0);
    Font_FlushAll();
    FontIcon_Stub23D1E0();
    Dbg_ProfColor(prof, 0x80FF40FF);
    Dbg_ProfMark(prof);
    Gfx_MarkPass(3);
    StgFx_DrawOverlay();
    Dbg_ProfColor(prof, 0x80FFFFFF);
    Gfx_MarkPass(0);
    return 0;
}

/* Draws the frame with two views: the stage pass and the fighter pass run once per view, the rest once. */
s32 Battle_DrawSplit(void) {
    s32 i;

    Dbg_ProfMark(gBattleProf);
    Gfx_MarkPass(1);
    for (i = 0; i < 2; i++) {
        BtlCam_SelectView(i);
        BtlCam_ApplyView(1);
        StgModel_Cull(gBtlCamView);
        StgModel_Draw(gBtlCamView);
    }
    Dbg_ProfColor(gBattleProf, 0x80FF4040);
    Dbg_ProfMark(gBattleProf);
    Gfx_MarkPass(3);
    StgFx_DrawPre();
    Dbg_ProfColor(gBattleProf, 0x80FFFFFF);
    Dbg_ProfMark(gBattleProf);
    Gfx_MarkPass(2);
    BtlObjDraw_Draw();
    Dbg_ProfColor(gBattleProf, 0x8040FF40);
    Dbg_ProfMark(gBattleProf);
    Gfx_MarkPass(3);
    StgFx_DrawNop();
    Dbg_ProfColor(gBattleProf, 0x80FFFFFF);
    Dbg_ProfMark(gBattleProf);
    Gfx_MarkPass(4);
    Gfx_AddDefaultEnv();
    for (i = 0; i < 2; i++) {
        BtlCam_SelectView(i);
        BtlCam_ApplyView(1);
        BtlScene_Draw(i == 0);
        Ot_Draw();
    }
    Dbg_ProfColor(gBattleProf, 0x804040FF);
    Dbg_ProfMark(gBattleProf);
    Gfx_MarkPass(3);
    StgFx_DrawPost();
    Dbg_ProfColor(gBattleProf, 0x80FFFFFF);
    Dbg_ProfMark(gBattleProf);
    Gfx_MarkPass(0);
    BtlGame_Draw();
    Dbg_ProfColor(gBattleProf, 0x80FF40FF);
    Dbg_ProfMark(gBattleProf);
    Gfx_MarkPass(0);
    Font_FlushAll();
    FontIcon_Stub23D1E0();
    Dbg_ProfColor(gBattleProf, 0x80FF40FF);
    Dbg_ProfMark(gBattleProf);
    Gfx_MarkPass(3);
    StgFx_DrawOverlay();
    Dbg_ProfColor(gBattleProf, 0x80FFFFFF);
    Gfx_MarkPass(0);
    return 0;
}

/* Runs battle frames until the sequence reports the end; restarts the match when BATTLE_FLAG_RESTART is raised. */
#ifdef PORT
s32 gPortPhotoFrozen;
#endif
void Battle_Loop(void) {
    s32 draw;
    s32 done=0;

    do {
        s32 devPauseOwned=0;
        if (Battle_GetWork()->flags & BATTLE_FLAG_RESTART) {
#ifdef PORT
            Duel_EnterRound(0);
#endif
            Battle_Restart();
            Battle_GetWork()->flags &= ~BATTLE_FLAG_RESTART;
        }
        if(!TagBattle_Network())Job_Run();
        if(TagBattle_Network()){
            s32 ready,dir;
            if (!TagOnline_ReplayActive()) Pad_Update();
            dir=(gPad[0].gamePressed&(PADG_R1|PADG_RIGHT))?1:(gPad[0].gamePressed&(PADG_L1|PADG_LEFT))?-1:0;
            TagBattle_UpdateSpectator(dir);ready=TagOnline_Tick();
            if(ready<0){
                extern void Port_TagRollbackStop(void);
                Port_TagRollbackStop();
                fprintf(stderr,"tag online disconnected: %s\n",Port_TagError());
                TagBattle_SetReturn(2);TagOnline_Ending();Port_TagClose();
                BattleResult_Set(BTL_RESULT_ABORT,0);break;
            }
            if(!ready){Snd_Update();TagOnline_WaitDraw();continue;}
            /* Streaming jobs can commit character and stage changes. Advance
               them on the shared simulation frame, once, not on every poll. */
            Job_Run();
        }
        Gfx_BeginFrame();
        /* Online pad delivery belongs to gameplay, independently of the
         * optional developer pause/rule controls. */
        if(!TagBattle_Network()&&Port_NetActive())Pad_Update();
        if(DevRules_Online()){
            devPauseOwned=DevPause_Begin(DevRules_NetworkTick());
        }
#ifdef PORT
        {
            extern s32 Port_PhotoFly(void), Port_NetSession(void);
            gPortPhotoFrozen = Port_PhotoFly() && !Port_NetActive() && !Port_NetSession() &&
                !TagBattle_Network() && BtlSeq_IsFighting() &&
                !(Battle_GetWork()->flags & (BATTLE_FLAG_PAUSE | BATTLE_FLAG_LOADING));
            if (gPortPhotoFrozen) Battle_GetWork()->flags |= BATTLE_FLAG_PAUSE;
        }
#endif
        if (!(Battle_GetWork()->flags & BATTLE_FLAG_PAUSE)) {
            Gsc_Update();
            BtlScript_Update();
        }
        BtlChars_CheckStart();
        if(!TagBattle_Network()&&!Port_NetActive())Pad_Update();
        if(TagBattle_Active()){
            static s32 spectatorTestFrames;
            if(getenv("BT4_RENDER_TEST") && getenv("BT4_TAG_SPECTATOR_TEST") && TagBattle_Spectating()){
                ++spectatorTestFrames;
                if(spectatorTestFrames==60)gPad[0].gamePressed|=PADG_R1;
                if(spectatorTestFrames==120)gPad[0].gamePressed|=PADG_L1;
            }else spectatorTestFrames=0;
            s32 dir=(gPad[0].gamePressed&(PADG_R1|PADG_RIGHT))?1:(gPad[0].gamePressed&(PADG_L1|PADG_LEFT))?-1:0;
            TagBattle_UpdatePairs();if(!TagBattle_Network())TagBattle_UpdateSpectator(dir);
            TagOffline_UseBeans();
#ifdef BT4_TAG_TEAM_EXPANDED
            TagCoop_NetworkSetup();
            TagJoint_TestPads();
            TagDamage_TestPads();
            TagRelay_TestPads();
            TagRevive_TestPads();
            TagSpectator_TestPads();
            TagOffline_UpdateSplitSpectators();
            TagFusion_ReadPads();
            TagRelay_ReadPads();
            TagAssist_ReadPads();
#endif
        }
        if(TagBattle_Active()){
            s32 actor;
            extern s32 BtlCharApi_GetHp(s32 actor);
            for(actor=0;actor<TagBattle_Count();++actor)
                if(BtlCharApi_GetHp(TagBattle_Target(actor))<=0)TagBattle_CycleTarget(actor);
        }
        Snd_Update();
        Snd_SendFighters();
#ifdef PORT
        if (!gPortPhotoFrozen)
#endif
        {
            Training_Tick();
            BtlGame_PreUpdate();
        }
        Battle_UpdateWork();
        BtlAiMgr_Update();
#ifdef BT4_TAG_TEAM_EXPANDED
        TagJoint_TestInput();
        TagDamage_TestInput();
        TagRelay_TestInput();
        TagRevive_TestInput();
        TagSpectator_TestInput();
        {extern void TagFusion_TestInput(void);TagFusion_TestInput();}
        TagRevive_PrepareInput();
        TagAssist_PrepareInput();
        TagCoop_NetworkInput();
#endif
        BtlChars_SampleInput();
        draw = Battle_Update();
#ifdef BT4_TAG_TEAM_EXPANDED
        TagJoint_TestAfter();
        TagDamage_TestAfter();
        TagRelay_TestAfter();
        TagRevive_TestAfter();
        TagSpectator_TestAfter(draw);
        {extern void TagFusion_TestAfterFrame(void);TagFusion_TestAfterFrame();}
        TagCoop_NetworkAfter();
        TagRules_Test();
#endif
#ifdef PORT
        done = gPortPhotoFrozen ? 0 : BtlGame_Update();
#else
        done = BtlGame_Update();
#endif
        if(TagBattle_Network()&&(done||!BtlSeq_IsFighting()))TagOnline_ConfirmTransition();
        if (TagBattle_Local() && BtlSeq_IsFighting() && getenv("BT4_RENDER_TEST") && getenv("BT4_TAG_HEALTH_TEST")) {
            extern void TagHealth_TestAudit(void);
            TagHealth_TestAudit();
            exit(0);
        }
        if(TagBattle_Network())TagOnline_Trace();
#ifdef PORT
        {
            extern s32 Mods_SplitScreen(void),Port_PresentationSplitDrawing(s32);
            extern s32 BtlCam_PresentationSplitBegin(void);
            extern void BtlCam_PresentationSplitEnd(void),BtlObj_PresentationSplitSave(void),BtlObj_PresentationSplitRestore(void);
            extern s32 gPortResim;
            if(!gPortPhotoFrozen && !gPortResim && Mods_SplitScreen() && BtlSeq_IsFighting() && BtlCam_PresentationSplitBegin()) {
                s32 pane;
                BtlObj_PresentationSplitSave();
                Port_PresentationSplitDrawing(1);
                for(pane=0;pane<2;++pane){BtlCam_SelectView(pane);BtlCam_ApplyView(0);BtlObj_UpdateVisibility(pane);}
                BtlObj_FinishVisibility(1);
                Battle_DrawSplit();
                Port_PresentationSplitDrawing(0);
                BtlObj_PresentationSplitRestore();
                BtlCam_PresentationSplitEnd();
            } else
#endif
        if (Battle_IsSplitScreen() && draw) {
            Battle_DrawSplit();
        } else {
            Battle_Draw();
        }
#ifdef PORT
        }
#endif
        TagBattle_ResultDraw();
        if(getenv("BT4_RENDER_TEST")&&getenv("BT4_TAG_OFFLINE_BATTLE_CAPTURE")&&BtlSeq_IsFighting()){
            static s32 captureFrames;
            if(++captureFrames==120){extern void Port_TagUiCapture(s32);Port_TagUiCapture(93);}
        }
        DevPause_End(devPauseOwned);
#ifdef PORT
        if (gPortPhotoFrozen) Battle_GetWork()->flags &= ~BATTLE_FLAG_PAUSE;
#endif
        Gfx_EndFrame(2);
        Dma_Flush();
    } while (!done);
}

/* Runs one whole battle scene; called by Game_Main after the menu overlay returns. */
s32 Battle_Main(void) {
    s32 tagLocal;
#ifdef PORT
    extern void Port_PhotoBattleSet(s32 active);
#endif
    Battle_GetWork()->running = 1;
    TagOnline_Reset();
    Battle_Init();
#ifdef PORT
    Port_PhotoBattleSet(1);
#endif
    Battle_Loop();
#ifdef PORT
    Port_PhotoBattleSet(0);
    gPortPhotoFrozen = 0;
#endif
    tagLocal=TagBattle_Local();
    Battle_Term();
    if(tagLocal){printf("tag local: finished and unloaded\n");fflush(NULL);}
    Battle_GetWork()->running = 0;
    return 1;
}

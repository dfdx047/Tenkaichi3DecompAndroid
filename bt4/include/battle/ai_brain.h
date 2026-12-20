#ifndef BATTLE_AI_BRAIN_H
#define BATTLE_AI_BRAIN_H

#include "types.h"

/*
 * Persistent adaptive CPU brain.
 * Replaces the menu difficulty ladder: cpuLevel and the 14 button rates
 * are rewritten from remembered match experience plus the live fight.
 *
 * Drop-in: compile src/battle/ai_brain.c with the port and call the hooks
 * marked in btl_ai_mgr.c. Memory file defaults to "ai_brain.bin" next to
 * the runtime (override with BT4_AI_BRAIN).
 */

#define AI_BRAIN_ACTIONS 32
#define AI_BRAIN_RATES 14
#define AI_BRAIN_DIST 3
#define AI_BRAIN_SLOTS 512
#define AI_BRAIN_VERSION 1

void BtlAiMgr_ArmAdaptive(void);
void BtlAiMgr_StartAdaptive(void);
void BtlAiMgr_FinishAdaptive(s32 winner);
void AiBrain_Init(const char *path);
void AiBrain_Shutdown(void);

/* Call once when a CPU fighter enters a live fight. */
void AiBrain_BeginSide(s32 side, s32 myChar, s32 oppChar);

/*
 * One observation per AI frame, before Think.
 * oppAction/oppClass come from BtlAiStatus. dist is centre distance.
 * oppButtons is the human/CPU pad the opponent actually sent this frame
 * (0 if unknown). myWon is unused here.
 */
void AiBrain_Observe(s32 side, s32 oppAction, s32 oppClass, f32 dist, u32 oppButtons);

/*
 * Rewrites *level (0..29) and rate[14] from memory + live style.
 * baseLevel is ignored on purpose: the menu difficulty no longer drives the CPU.
 * Returns 1 when this side is under brain control.
 */
s32 AiBrain_Apply(s32 side, s32 *level, s8 rate[AI_BRAIN_RATES]);

/* Call when the fight ends. cpuWon: 1 win, 0 loss, -1 draw/unknown. */
void AiBrain_CancelSide(s32 side);
void AiBrain_EndSide(s32 side, s32 cpuWon);
void AiBrain_Save(void);

s32 AiBrain_MatchCount(void);
s32 AiBrain_SlotCount(void);
s32 AiBrain_Enabled(void);
void AiBrain_SetEnabled(s32 on);

#endif

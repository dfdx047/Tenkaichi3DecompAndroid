#ifdef PORT
#include "battle/ai_brain.h"
#include "battle/btl_input.h"

#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <time.h>
#ifdef _WIN32
#include <windows.h>
#endif

typedef struct AiLive {
    s32 active;
    s32 myChar;
    s32 oppChar;
    s32 frames;
    s32 distFrames[AI_BRAIN_DIST];
    u32 actions[AI_BRAIN_ACTIONS];
    u32 recent[AI_BRAIN_ACTIONS];
    u32 buttons;
    s32 lastLevel;
    const struct AiSlot *memory;
    s8 liveBias[AI_BRAIN_RATES];
} AiLive;

typedef struct AiSlot {
    u16 myChar;
    u16 oppChar;
    u32 matches;
    u32 wins;
    u32 losses;
    u16 actionW[AI_BRAIN_ACTIONS]; /* opponent action weight, 0..65535 */
    u16 distW[AI_BRAIN_DIST];
    s8 rateBias[AI_BRAIN_RATES];   /* added to base rates after a fight */
    s8 levelBias;                  /* added to a fixed skilled baseline */
    u8 used;
    u8 pad;
} AiSlot;

typedef struct AiFile {
    u32 magic; /* 'AIBR' */
    u32 version;
    u32 totalMatches;
    u32 usedSlots;
    AiSlot slots[AI_BRAIN_SLOTS];
} AiFile;

static AiFile gBrain;
static AiLive gLive[8];
static char gPath[512];
static s32 gReady;
static s32 gEnabled = 1;
static s32 gDirty;
static s32 gPractice, gControl;
static s32 gLastSaved;
static s32 gTelemetry[13];

static u32 AiHash(s32 myChar, s32 oppChar) {
    u32 x = (u32)(myChar + 1) * 0x9E3779B1u ^ (u32)(oppChar + 3) * 0x85EBCA77u;
    return x % AI_BRAIN_SLOTS;
}

static s32 ClampI(s32 v, s32 lo, s32 hi) {
    if (v < lo) return lo;
    if (v > hi) return hi;
    return v;
}

static s32 DistBand(f32 dist) {
    if (dist < 80.0f) return 0;
    if (dist < 220.0f) return 1;
    return 2;
}

static s32 ActionBin(s32 oppAction, s32 oppClass, u32 buttons) {
    if (buttons & BTLB_BLAST) return buttons & BTLB_CHARGE ? 31 : 30;
    if (buttons & BTLB_CHARGE) return 29;
    if (buttons & BTLB_R3) return 28;
    if (buttons & BTLB_GUARD) return 27;
    if (buttons & BTLB_DASH) return 26;
    if (buttons & BTLB_RUSH) return 25;
    s32 a = oppAction >= 0 ? oppAction : oppClass;
    if (a < 0) a = 0;
    return a % 25;
}

/* Which of the 14 virtual buttons should rise to answer a style bin. */
static void CounterRow(s32 bin, s8 out[AI_BRAIN_RATES]) {
    static const s32 map[8] = {0, 1, 2, 3, 9, 8, 11, 12};
    memset(out, 0, AI_BRAIN_RATES);
    /* Spread a counter across a few buttons so one bin cannot max every rate. */
    out[map[bin & 7]] = 18;
    out[map[(bin + 3) & 7]] = 10;
    out[map[(bin + 5) & 7]] = -6;
    if (bin == 25 || bin == 26 || bin == 30 || bin == 31) {
        out[2] = 32; /* guard against rushes, approaches and projectiles */
        out[1] = 20;
        out[5] = -20;
    } else if (bin == 27 || bin == 28 || bin == 29) {
        out[0] = 22; /* pressure while the opponent defends, charges or transforms */
        out[1] = 21;
        out[2] = 0;
    }
}

static AiSlot *FindSlot(s32 myChar, s32 oppChar, s32 create) {
    u32 h = AiHash(myChar, oppChar);
    u32 i;
    AiSlot *empty = NULL;
    AiSlot *weak = &gBrain.slots[h];

    for (i = 0; i < AI_BRAIN_SLOTS; i++) {
        AiSlot *s = &gBrain.slots[(h + i) % AI_BRAIN_SLOTS];
        if (s->used && s->myChar == (u16)myChar && s->oppChar == (u16)oppChar) {
            return s;
        }
        if (!s->used && empty == NULL) empty = s;
        if (s->used && s->matches < weak->matches) weak = s;
    }
    if (!create) return NULL;
    if (empty == NULL) {
        /* Evict the least-played memory so the brain stays bounded. */
        memset(weak, 0, sizeof(*weak));
        empty = weak;
        if (gBrain.usedSlots > 0) gBrain.usedSlots--;
    }
    memset(empty, 0, sizeof(*empty));
    empty->used = 1;
    empty->myChar = (u16)myChar;
    empty->oppChar = (u16)oppChar;
    gBrain.usedSlots++;
    return empty;
}

static void DefaultPath(char *dst, size_t n) {
    const char *env = getenv("BT4_AI_BRAIN");
    if (env && env[0]) {
        snprintf(dst, n, "%s", env);
        return;
    }
    snprintf(dst, n, "ai_brain.bin");
}

void AiBrain_Init(const char *path) {
    FILE *f;
    memset(&gBrain, 0, sizeof(gBrain));
    memset(gLive, 0, sizeof(gLive));
    gBrain.magic = 0x52424941u;
    gBrain.version = AI_BRAIN_VERSION;
    DefaultPath(gPath, sizeof(gPath));
    if (path && path[0]) snprintf(gPath, sizeof(gPath), "%s", path);
    f = fopen(gPath, "rb");
    if (f) {
        AiFile tmp;
        size_t n = fread(&tmp, 1, sizeof(tmp), f);
        fclose(f);
        if (n == sizeof(tmp) && tmp.magic == 0x52424941u && tmp.version == AI_BRAIN_VERSION) {
            gBrain = tmp;
        }
    }
    gReady = 1;
    gDirty = 0;
}

void AiBrain_Shutdown(void) {
    if (gDirty) AiBrain_Save();
    gReady = 0;
}

s32 AiBrain_Enabled(void) { return gEnabled; }
void AiBrain_SetEnabled(s32 on) { gEnabled = on ? 1 : 0; }
s32 AiBrain_MatchCount(void) { return (s32)gBrain.totalMatches; }
s32 AiBrain_SlotCount(void) { return (s32)gBrain.usedSlots; }

void AiBrain_BeginSide(s32 side, s32 myChar, s32 oppChar) {
    AiLive *L;
    AiSlot *slot;
    if (!gReady) AiBrain_Init(NULL);
    if (side < 0 || side >= 8) return;
    L = &gLive[side];
    memset(L, 0, sizeof(*L));
    L->active = 1;
    L->myChar = myChar < 0 ? 0 : myChar;
    L->oppChar = oppChar < 0 ? 0 : oppChar;
    slot = FindSlot(L->myChar, L->oppChar, 0);
    L->memory = slot;
}

void AiBrain_Observe(s32 side, s32 oppAction, s32 oppClass, f32 dist, u32 oppButtons) {
    AiLive *L;
    s32 bin, band, i;
    s8 row[AI_BRAIN_RATES];
    if (!gEnabled || side < 0 || side >= 8) return;
    L = &gLive[side];
    if (!L->active) return;
    L->frames++;
    bin = ActionBin(oppAction, oppClass, oppButtons);
    L->actions[bin]++;
    band = DistBand(dist);
    L->distFrames[band]++;
    L->buttons |= oppButtons;

    /* Same frame, no queue. A handful of integer adds; no alloc, no I/O. */
    {
        s32 best = bin;
        for (i = 0; i < AI_BRAIN_ACTIONS; i++) {
            L->recent[i] -= (L->recent[i] + 31) / 32;
        }
        L->recent[bin] += 32;
        for (i = 0; i < AI_BRAIN_ACTIONS; i++) {
            if (L->recent[i] > L->recent[best]) best = i;
        }
        CounterRow(best, row);
        for (i = 0; i < AI_BRAIN_RATES; i++) {
            /* 1/16 step toward the counter so it moves immediately but does not flip every frame. */
            s32 delta = (s32)row[i] - L->liveBias[i];
            s32 v = L->liveBias[i] + (delta > 0 ? (delta + 7) / 8 : (delta - 7) / 8);
            L->liveBias[i] = (s8)ClampI(v, -40, 40);
        }
        if (band == 0) {
            L->liveBias[0] = (s8)ClampI(L->liveBias[0] + 1, -40, 40);
            L->liveBias[1] = (s8)ClampI(L->liveBias[1] + 1, -40, 40);
        } else if (band == 2) {
            L->liveBias[2] = (s8)ClampI(L->liveBias[2] + 1, -40, 40);
        }
    }
}

s32 AiBrain_Apply(s32 side, s32 *level, s8 rate[AI_BRAIN_RATES]) {
    AiLive *L;
    AiSlot *slot;
    s32 i, base, bias, strength;
    if (!gEnabled || !level || !rate) return 0;
    if (side < 0 || side >= 8) return 0;
    L = &gLive[side];
    if (!L->active) AiBrain_BeginSide(side, 0, 0);
    slot = L->memory;
    /* Use the selected difficulty as the baseline and as the intensity of adaptation. */
    base = ClampI(*level, 0, 29);
    strength = 8 + base;
    bias = L->liveBias[0] / 8;
    if (slot) bias += slot->levelBias;
    *level = ClampI(base + bias * strength / 24, 0, 29);
    L->lastLevel = *level - base;
    for (i = 0; i < AI_BRAIN_RATES; i++) {
        s32 adjustment = L->liveBias[i];
        if (slot) adjustment += slot->rateBias[i];
        s32 v = (s32)rate[i] + adjustment * strength / 24;
        /* Floor so a remembered style cannot zero every option. */
        if (v < 4) v = 4;
        if (v > 100) v = 100;
        rate[i] = (s8)v;
    }
    return 1;
}

static void BlendSlot(AiSlot *slot, const AiLive *L, s32 cpuWon) {
    s32 i, total = 0;
    s32 learn = (cpuWon == 0) ? 3 : (cpuWon == 1 ? 1 : 2);

    slot->matches++;
    if (cpuWon == 1) slot->wins++;
    else if (cpuWon == 0) slot->losses++;

    for (i = 0; i < AI_BRAIN_ACTIONS; i++) total += (s32)L->actions[i];
    if (total < 1) total = 1;
    for (i = 0; i < AI_BRAIN_ACTIONS; i++) {
        s32 sample = (s32)(((u64)L->actions[i] * 65535u) / (u32)total);
        s32 prev = slot->actionW[i];
        /* EMA 1/4 toward this fight, heavier when the CPU lost. */
        s32 mix = prev + ((sample - prev) * learn) / 8;
        slot->actionW[i] = (u16)ClampI(mix, 0, 65535);
    }
    total = L->distFrames[0] + L->distFrames[1] + L->distFrames[2];
    if (total < 1) total = 1;
    for (i = 0; i < AI_BRAIN_DIST; i++) {
        s32 sample = ((s64)L->distFrames[i] * 65535) / total;
        s32 prev = slot->distW[i];
        slot->distW[i] = (u16)ClampI(prev + ((sample - prev) * learn) / 8, 0, 65535);
    }
    for (i = 0; i < AI_BRAIN_RATES; i++) {
        s32 v = slot->rateBias[i] + ((s32)L->liveBias[i] - slot->rateBias[i]) * learn / 8;
        slot->rateBias[i] = (s8)ClampI(v, -40, 40);
    }
    {
        s32 lv = L->lastLevel;
        s32 v = slot->levelBias + (lv - slot->levelBias) * learn / 8;
        slot->levelBias = (s8)ClampI(v, -12, 11);
    }
}

void AiBrain_CancelSide(s32 side) {
    if (side >= 0 && side < 8) gLive[side].active = 0;
}

void AiBrain_EndSide(s32 side, s32 cpuWon) {
    AiLive *L;
    AiSlot *slot;
    if (!gEnabled || side < 0 || side >= 8) return;
    L = &gLive[side];
    if (!L->active || L->frames < 30) {
        L->active = 0;
        return;
    }
    if (gPractice) { L->active = 0; return; }
    slot = FindSlot(L->myChar, L->oppChar, 1);
    if (slot) BlendSlot(slot, L, cpuWon);
    gBrain.totalMatches++;
    gDirty = 1;
    L->active = 0;
    /* Flush every fight so a crash does not drop the lesson. */
    AiBrain_Save();
}

void AiBrain_Save(void) {
    FILE *f;
    char tmp[540];
    if (!gReady) return;
    snprintf(tmp, sizeof(tmp), "%s.tmp", gPath);
    f = fopen(tmp, "wb");
    if (!f) return;
    if (fwrite(&gBrain, 1, sizeof(gBrain), f) != sizeof(gBrain)) {
        fclose(f);
        remove(tmp);
        return;
    }
    if (fclose(f) != 0) {
        remove(tmp);
        return;
    }
#ifdef _WIN32
    if (!MoveFileExA(tmp, gPath, MOVEFILE_REPLACE_EXISTING)) {
#else
    if (rename(tmp, gPath) != 0) {
#endif
        remove(tmp);
        return;
    }
    gDirty = 0;
    gLastSaved = (s32)time(NULL);
}

/* Called from the options overlay. Commands are consumed by the game thread. */
void Port_AdaptiveCommand(int command) {
    __atomic_store_n(&gControl, command, __ATOMIC_RELEASE);
}

int Port_AdaptiveInfo(int field) {
    if (field < 0 || field >= (int)(sizeof(gTelemetry) / sizeof(gTelemetry[0]))) return 0;
    return __atomic_load_n(&gTelemetry[field], __ATOMIC_RELAXED);
}

void AiBrain_PumpControls(int active) {
    const int command = __atomic_exchange_n(&gControl, 0, __ATOMIC_ACQUIRE);
    AiLive *live = gLive[1].active ? &gLive[1] : &gLive[0];
    const int hasFight = active && live->active;
    if (!hasFight) {
        __atomic_store_n(&gTelemetry[0], 0, __ATOMIC_RELAXED);
        return;
    }
    if (command == 1) gPractice = !gPractice;
    if (command == 2) {
        AiSlot *slot = FindSlot(live->myChar, live->oppChar, 0);
        if (slot) {
            for (int side = 0; side < 8; ++side) if (gLive[side].memory == slot) gLive[side].memory = NULL;
            memset(slot, 0, sizeof(*slot));
            if (gBrain.usedSlots) --gBrain.usedSlots;
            gDirty = 1;
            AiBrain_Save();
        }
        AiBrain_BeginSide((int)(live - gLive), live->myChar, live->oppChar);
    }
    if (command == 3 && gPractice && live->frames >= 30) {
        AiSlot *slot = FindSlot(live->myChar, live->oppChar, 1);
        if (slot) {
            BlendSlot(slot, live, -1);
            live->memory = slot;
            gDirty = 1;
            AiBrain_Save();
        }
        AiBrain_BeginSide((int)(live - gLive), live->myChar, live->oppChar);
    }
    const int values[13] = {hasFight, gPractice, live->frames, live->myChar, live->oppChar,
        live->memory ? (int)(live->memory - gBrain.slots) : -1, live->lastLevel, live->liveBias[0],
        live->liveBias[1], live->liveBias[2], gLastSaved, (int)gBrain.totalMatches, (int)gBrain.usedSlots};
    for (int field = 0; field < 13; ++field) __atomic_store_n(&gTelemetry[field], values[field], __ATOMIC_RELAXED);
}
#endif

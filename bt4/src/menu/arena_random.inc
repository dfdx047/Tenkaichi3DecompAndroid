/* A local map, its effects and the asynchronous models must not draw from
 * the random sequence used by the next shared select or battle. Keep both
 * generators and their indices in rollback-managed game storage. */
#include "sys/rand.h"
typedef struct ArenaRandom {
    u32 state[RAND_N];
    s32 index;
    unsigned long long next;
} ArenaRandom;
static ArenaRandom arenaVisual, arenaGame;
static int arenaIsolate;
static void Arena_RandomCopy(ArenaRandom *r, int restore) {
    extern u32 gRandState[RAND_N];
    extern s32 gRandIndex;
    extern unsigned long long gPortRandNext;
    if (restore) {
        memcpy(gRandState,r->state,sizeof r->state);
        gRandIndex=r->index;
        gPortRandNext=r->next;
    } else {
        memcpy(r->state,gRandState,sizeof r->state);
        r->index=gRandIndex;
        r->next=gPortRandNext;
    }
}
static void Arena_VisualBegin(void) {
    if (!arenaIsolate) return;
    Arena_RandomCopy(&arenaGame,0);
    Arena_RandomCopy(&arenaVisual,1);
}
static void Arena_VisualEnd(void) {
    if (!arenaIsolate) return;
    Arena_RandomCopy(&arenaVisual,0);
    Arena_RandomCopy(&arenaGame,1);
}

/* Shared duel sequence. These are game globals (restored on rollback), never
 * renderer counters. Both the in-place restart and a new Battle_Load advance
 * exactly once. Returning to the roster does not consume a round. */
#include "sys/rand.h"
static u32 sDuelSeed, sDuelRounds;
void Duel_EnterRound(int selector) {
    extern int Port_NetActive(void);
    extern unsigned Port_NetSeed(void);
    extern void Port_Srand(unsigned);
    extern int Port_Rand(void);
    u32 seed, key[4];
    int i;
    if (!Port_NetActive() || TagBattle_Network()) {
        sDuelRounds = sDuelSeed = 0;
        return;
    }
    seed = Port_NetSeed();
    if (seed != sDuelSeed) {
        sDuelSeed = seed;
        sDuelRounds = 0;
    }
    /* Preserve the opening sequence as well as the explicit zero-seed test
     * mode. Start subsequent selects and fights on separate shared streams.
     * Never derive these from local time, rendering, the winner or the pad. */
    if (seed && sDuelRounds) {
        seed ^= 0x9e3779b9u * sDuelRounds;
        seed ^= selector ? 0x53454c45u : 0x46494748u;
        Port_Srand(seed);
        for (i = 0; i < 4; ++i) key[i] = (u32)Port_Rand();
        Rand_SeedByArray(key, 4);
    }
    if (!selector) ++sDuelRounds;
}

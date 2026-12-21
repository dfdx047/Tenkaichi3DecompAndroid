#ifndef BT4_DUEL_PACE_H
#define BT4_DUEL_PACE_H
#include <stdint.h>

/* Presentation only. One decision per live DMA list on the game thread.
   Never change input, the simulation grid, prediction limits or network timeouts. */
typedef struct {
    uint64_t last, debt, period, waits;
    unsigned live, reduced, skipped;
    int valid;
} DuelPace;
enum { DUEL_FULL, DUEL_NATIVE, DUEL_SKIP };

static int DuelPace_Step(DuelPace *d, int active, int replay, uint64_t now, unsigned live,
                         uint64_t blank, uint64_t network, uint64_t late) {
    if (!active || !blank) {
        *d = (DuelPace){0};
        return DUEL_FULL;
    }
    /* The game may re-run several old frames before the next live one. Account
       for their cost once, with no extra credit for replayed vertical blanks. */
    d->waits += network;
    if (replay) return DUEL_FULL;
    const unsigned count = live - d->live;
    if (!d->valid || now < d->last || blank != d->period || count > 2 ||
        now-d->last > 1000000000ull) {
        *d = (DuelPace){.last=now,.period=blank,.live=live,.valid=1};
        return DUEL_FULL;
    }
    if (!count) return d->reduced ? DUEL_NATIVE : DUEL_FULL;
    const uint64_t elapsed = now-d->last, budget = count*blank;
    const uint64_t local = elapsed > d->waits ? elapsed-d->waits : 0;
    const uint64_t waited = d->waits;
    d->last=now; d->live=live; d->waits=0;
    /* Leeway for timer precision and the existing 1 ms/blank clock balancer.
       A late graphics submission is charged even when the vblank grid reset
       after 100 ms. Peer waits alone cannot put the fast side into recovery. */
    const uint64_t slack = count * 1250000ull;
    if (local > budget + slack) {
        d->debt += local-budget;
        if (d->debt > 4*budget) d->debt=4*budget;
    } else {
        const uint64_t paid = (local<budget ? budget-local : 0) + 250000ull;
        d->debt = d->debt > paid ? d->debt-paid : 0;
    }
    /* A small sustained deficit can be below the per-frame jitter allowance.
       Use the scheduler's actual arrears for that case, only on a local overrun. */
    if (!waited && local>budget && late>blank && late>d->debt)
        d->debt=late<4*budget ? late : 4*budget;
    /* A single short scheduling hiccup should not cut a healthy player's
       presentation rate for a whole second. Extend the hold only under load. */
    if (d->debt >= budget/2) d->reduced=45;
    else if (d->debt >= budget/6 && d->reduced<3) d->reduced=3;
    else if (d->reduced) --d->reduced;
    /* Prefer one real frame over interpolated duplicates. Discard only the
       picture if genuinely late, never more than four consecutive live lists. */
    /* If even a pictureless step costs the whole interval, more consecutive
       drops would starve display/input feedback with little benefit. */
    if (d->debt >= budget/2 && d->skipped<4 && (!d->skipped || local<budget)) {
        ++d->skipped;
        return DUEL_SKIP;
    }
    d->skipped=0;
    return d->reduced ? DUEL_NATIVE : DUEL_FULL;
}
#endif

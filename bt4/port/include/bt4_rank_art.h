#ifndef BT4_RANK_ART_H
#define BT4_RANK_ART_H

#define BT4_RANK_ART_COLUMNS 12
#define BT4_RANK_ART_ROWS 5
#define BT4_RANK_ART_WIDTH 204
#define BT4_RANK_ART_HEIGHT 136

static inline int Bt4RankArt_Tier(int rating) {
    static const int minimum[] = {0, 1000, 2500, 3000, 5000};
    int tier = 0;
    while (tier < 4 && rating >= minimum[tier + 1])
        ++tier;
    return tier;
}

static inline unsigned Bt4RankArt_Frame(int tier, unsigned milliseconds) {
    static const unsigned duration[] = {0, 0, 100, 120, 110};
    return duration[tier] ? milliseconds / duration[tier] % BT4_RANK_ART_COLUMNS : 0;
}
#endif

export const FILTER_TIMEOUT_MS = 90_000;
export const RANKED_FLOOR_TOP = 10;
export const STREAK_DOUBLE_WIN = 20;
const MAX_RATING = 100_000;
const RATING_K = 40;

export function rankedV2(core) {
    return core.one("SELECT value FROM online_meta WHERE key='ranked_v2'")?.value === '1';
}

export function regionGroup(continent) {
    if (continent === 'NA' || continent === 'SA') return continent;
    if (continent === 'EU' || continent === 'AF' || continent === 'AS' || continent === 'OC') return continent;
    return '';
}

export function searchPreference(points, regionOnly, region) {
    if (points !== undefined && !['similar', 'higher', 'any'].includes(points)) throw new Error('BAD_RANKED_FILTER');
    if (regionOnly !== undefined && typeof regionOnly !== 'boolean') throw new Error('BAD_RANKED_FILTER');
    return {points: points ?? 'similar', region: regionOnly ? regionGroup(region) : ''};
}

export function acceptsOpponent(own, other, now) {
    if (now - own.made >= FILTER_TIMEOUT_MS) return true;
    if (own.region && other.region && own.region !== other.region) return false;
    const gap = other.rating - own.rating;
    if (own.points === 'higher') return gap > 0;
    if (own.points === 'similar') return Math.abs(gap) <= 180;
    return true;
}

/* Smooth small records toward 50%; the rating remains the primary signal. */
export function opponentDistance(own, other) {
    const winRate = ({wins = 0, losses = 0}) => (wins + 6) / (wins + losses + 12);
    const record = 80 * Math.abs(winRate(own) - winRate(other));
    const confidence = Math.min(own.skill_samples ?? 0, other.skill_samples ?? 0, 8) / 8;
    const mechanics = confidence
        ? 30 * Math.abs(own.counter_rate - other.counter_rate) + 15 * Math.min(1, Math.abs(own.combo_avg - other.combo_avg) / 20)
        : 0;
    return Math.abs(own.rating - other.rating) + record + mechanics;
}

export function scoreRankedWinner(winnerRating, loserRating, winStreak, topRanked) {
    const upset = 1 / (1 + 10 ** ((winnerRating - loserRating) / 400));
    const ordinary = Math.max(topRanked ? RANKED_FLOOR_TOP : 1, Math.round(RATING_K * upset));
    const multiplier = winStreak >= STREAK_DOUBLE_WIN ? 2 : 1;
    const gain = Math.min(MAX_RATING - winnerRating, ordinary * multiplier);
    return {gain, loss: Math.min(loserRating, Math.max(1, Math.round(RATING_K * upset))),
        bonus: Math.max(0, gain - ordinary)};
}

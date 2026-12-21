/* One list of base warriors for duel, teams and tournaments. Cache only the
   graph during this call, not across editor saves or online catalog changes.
   Each node/edge is visited once. A closed form cycle gets its first member
   as an accessible base, without duplicating forms reached from other bases. */
extern s32 PortZw_NetActive(void);

s32 PortZw_ListWarriors(s32 *out, s32 max) {
    static s32 edge[PORT_ZW_ROSTER_LIMIT][4];
    static u8 degree[PORT_ZW_ROSTER_LIMIT], warrior[PORT_ZW_ROSTER_LIMIT];
    static u8 form[PORT_ZW_ROSTER_LIMIT], seen[PORT_ZW_ROSTER_LIMIT];
    static s32 queue[PORT_ZW_ROSTER_LIMIT];
    s32 i, j, n = Port_SkinCount(), count = 0, head = 0, tail = 0;

    if (out == NULL || max <= 0) return 0;
    if (n > PORT_ZW_ROSTER_LIMIT) n = PORT_ZW_ROSTER_LIMIT;
    /* Saved forms are independent selectable fighters online, even when
       another player's copy is linked to them as a transformation. */
    if (PortZw_NetActive()) {
        for (i = 0; i < n && count < max; i++) {
            if (Port_SkinIsWarrior(i)) out[count++] = i;
        }
        return count;
    }
    memset(form, 0, sizeof(form));
    memset(seen, 0, sizeof(seen));
    for (i = 0; i < n; i++) {
        warrior[i] = Port_SkinIsWarrior(i) != 0;
        degree[i] = warrior[i] ? Port_SkinForms(i, edge[i]) : 0;
        if (degree[i] > 4) degree[i] = 4;
        for (j = 0; j < degree[i]; j++) {
            s32 to = edge[i][j];
            if (to >= 0 && to < n) form[to] = 1;
        }
    }
    for (i = 0; i < n; i++) {
        if (warrior[i] && !form[i]) {
            seen[i] = 1;
            queue[tail++] = i;
        }
    }
    /* root=-1 drains the real bases first. Remaining components contain a
       cycle; expose one base per newly reachable component in skin order. */
    for (i = -1; i < n; i++) {
        if (i >= 0 && warrior[i] && !seen[i]) {
            seen[i] = 1;
            form[i] = 0;
            queue[tail++] = i;
        }
        while (head < tail) {
            s32 from = queue[head++];
            for (j = 0; j < degree[from]; j++) {
                s32 to = edge[from][j];
                if (to >= 0 && to < n && warrior[to] && !seen[to]) {
                    seen[to] = 1;
                    queue[tail++] = to;
                }
            }
        }
    }
    for (i = 0; i < n && count < max; i++) {
        if (warrior[i] && !form[i]) out[count++] = i;
    }
    return count;
}

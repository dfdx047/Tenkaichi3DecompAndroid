/* ---- The Tenkaichi Budokai Online screens as their approved templates (04/12/2026) ----
 * The templates: previas-bt3-tbo-trunks/tbo.py (and Menu-TBO-BT3-Ninho-do-Tempo/previas), a picture 2000 x 900. Every
 * piece here is laid out in those pixels over the window (TL_X / TL_Y, as the profile's PF_X), with the template's
 * sizes: its letters (Kanit ExtraBold Italic) of size S are the screens' letters of scale S / 42, their middle where
 * the template's "lm" anchor put them (S * 0.031 under it); its plates (kit_bar, kit_sel) stretched to the box as it
 * puts them; its windows (kit_window); its chips, keys and cards as rounded boxes in their colours.
 * What a template shows that the game does not have (pings, the rounds, the room list) is not drawn: the rest is in
 * its place. Included by port_tbo.c (it uses that file's state). */

#define TL_W(v) ((f32)(v) * (512.0f - 2.0f * Ps_Left()) / 2000.0f)
#define TL_X(v) (Ps_Left() + TL_W(v))
#define TL_Y(v) ((f32)(v) * 448.0f / 900.0f)
#define TLC(r, g, b) Ps_Rgba(r, g, b, 0x80)
#define TL_WHITE TLC(255, 255, 255)
#define TL_NAVY TLC(10, 20, 60)
#define TL_GOLD TLC(255, 190, 70)
#define TL_CYAN TLC(120, 225, 255)
#define TL_GREEN TLC(130, 255, 140)
#define TL_SOFT TLC(160, 215, 255)
#define TL_SEL_LINE TLC(150, 60, 0)
#define TL_BAR_LINE TLC(30, 20, 70)
#define TL_BOX_Y 718.0f /* the prompts' line, above the box */

extern int Port_TrLine(const char *original, char *out, int size);

/* the template's pixels in one of the page's units across */
static f32 Tl_Unit(void) {
    return 2000.0f / (512.0f - 2.0f * Ps_Left());
}

/* A line of letters at (x, y) of the template ("lm": x its left, y its middle; align 1 its middle, 2 its right),
   filled from top to bottom, outlined; squeezed to maxw template pixels if wider (0: no limit). */
static void Tl_TextG(f32 x, f32 y, char *s, f32 size, u32 top, u32 bottom, u32 line, s32 align, f32 maxw) {
    f32 sc = size / 42.0f;

    if (s == NULL || s[0] == 0) {
        return;
    }
    Ps_Align(align);
    Ps_TextEx(TL_X(x), Ps_TextTop(TL_Y(y + 0.031f * size), sc), s, sc, maxw > 0.0f ? TL_W(maxw) : 0.0f, top, bottom, line);
    Ps_Align(0);
}

static void Tl_Text(f32 x, f32 y, char *s, f32 size, u32 fill, u32 line, s32 align, f32 maxw) {
    Tl_TextG(x, y, s, size, fill, fill, line, align, maxw);
}

static f32 Tl_TextW(char *s, f32 size) {
    return Ps_TextWidth(s, size / 42.0f) * Tl_Unit();
}

/* the template's title(): a dark shadow, then the orange letters with their brown edge */
static void Tl_Title(f32 x, f32 y, char *s, f32 size) {
    Tl_Text(x + 4.0f, y + 5.0f, s, size, TLC(70, 20, 0), TLC(70, 20, 0), 0, 0.0f);
    Tl_TextG(x, y, s, size, TLC(255, 205, 95), TLC(255, 150, 35), TLC(120, 40, 0), 0, 0.0f);
}

static void Tl_Label(f32 x, f32 y, char *s) {
    Tl_Text(x, y, s, 28.0f, TL_GOLD, TLC(60, 20, 0), 0, 0.0f);
}

/* The page coming in (Tb_PageIn): a piece whose top is at the template's y is still this far left (Ps_Cascade: the
   rows one after another, from the left). The windows and the letters move by themselves (Ps_Panel, Ps_TextEx); the
   plates and shapes drawn here go between Tl_In and Tl_Out. */
static void Tl_In(f32 ty) {
    Ps_SetShift(Ps_Cascade(TL_Y(ty)));
}

static void Tl_Out(void) {
    Ps_SetShift(0.0f);
}

static void Tl_Sprite(s32 id, f32 x0, f32 y0, f32 x1, f32 y1) {
    Tl_In(y0);
    Ps_Sprite(id, TL_X(x0), TL_Y(y0), TL_X(x1), TL_Y(y1), 0.0f, 0.0f, 1.0f, 1.0f, PS_PLAIN, 0x80);
    Tl_Out();
}

static void Tl_Panel(f32 x0, f32 y0, f32 x1, f32 y1) {
    Ps_Panel(TBO_KIT_WINDOW, TL_X(x0), TL_Y(y0), TL_X(x1), TL_Y(y1), 0x80);
}

/* a quarter of an ellipse round (cx, cy), radii in the template's pixels: q 0 top left, 1 top right, 2 bottom right,
   3 bottom left */
static const f32 kTlQuarter[9][2] = {{1.0f, 0.0f}, {0.9808f, 0.1951f}, {0.9239f, 0.3827f}, {0.8315f, 0.5556f}, {0.7071f, 0.7071f},
                                     {0.5556f, 0.8315f}, {0.3827f, 0.9239f}, {0.1951f, 0.9808f}, {0.0f, 1.0f}};
static void Tl_Corner(f32 cx, f32 cy, f32 r, s32 q, u32 c) {
    f32 sx = q == 1 || q == 2 ? 1.0f : -1.0f;
    f32 sy = q >= 2 ? 1.0f : -1.0f;
    f32 px = TL_X(cx), py = TL_Y(cy);
    s32 k;

    for (k = 0; k < 8; k++) {
        Ps_Quad(px, py, px, py, TL_X(cx + sx * r * kTlQuarter[k][0]), TL_Y(cy + sy * r * kTlQuarter[k][1]),
                TL_X(cx + sx * r * kTlQuarter[k + 1][0]), TL_Y(cy + sy * r * kTlQuarter[k + 1][1]), c, c, c, c);
    }
}

static void Tl_RoundFill(f32 x0, f32 y0, f32 x1, f32 y1, f32 r, u32 c) {
    f32 m = (x1 - x0 < y1 - y0 ? x1 - x0 : y1 - y0) * 0.5f;

    if (r > m) {
        r = m;
    }
    if (r < 1.0f) {
        Ps_Rect(TL_X(x0), TL_Y(y0), TL_X(x1), TL_Y(y1), c, c);
        return;
    }
    Ps_Rect(TL_X(x0 + r), TL_Y(y0), TL_X(x1 - r), TL_Y(y1), c, c);
    Ps_Rect(TL_X(x0), TL_Y(y0 + r), TL_X(x0 + r), TL_Y(y1 - r), c, c);
    Ps_Rect(TL_X(x1 - r), TL_Y(y0 + r), TL_X(x1), TL_Y(y1 - r), c, c);
    Tl_Corner(x0 + r, y0 + r, r, 0, c);
    Tl_Corner(x1 - r, y0 + r, r, 1, c);
    Tl_Corner(x1 - r, y1 - r, r, 2, c);
    Tl_Corner(x0 + r, y1 - r, r, 3, c);
}

/* the template's rounded_rectangle(): filled, its edge `ew` pixels */
static void Tl_Round(f32 x0, f32 y0, f32 x1, f32 y1, f32 r, u32 fill, u32 edge, f32 ew) {
    Tl_In(y0);
    if (ew > 0.0f) {
        Tl_RoundFill(x0, y0, x1, y1, r, edge);
        Tl_RoundFill(x0 + ew, y0 + ew, x1 - ew, y1 - ew, r - ew, fill);
    } else {
        Tl_RoundFill(x0, y0, x1, y1, r, fill);
    }
    Tl_Out();
}

/* the template's chip(): a capsule of colour rgb with a white edge, its words white edged in half the colour.
   Returns its width (right: x is its right end). */
static f32 Tl_Chip(f32 x, f32 y, char *s, f32 size, s32 r, s32 g, s32 b, s32 right) {
    f32 w = Tl_TextW(s, size) + 36.0f, h = size + 20.0f;

    if (right) {
        x -= w;
    }
    Tl_Round(x, y, x + w, y + h, h * 0.5f, TLC(r, g, b), TLC(255, 255, 255), 2.0f);
    Tl_Text(x + w * 0.5f, y + h * 0.5f + 1.0f, s, size, TL_WHITE, TLC(r / 2, g / 2, b / 2), 1, 0.0f);
    return w;
}

/* the template's pill(): a plate (gold under the cursor), its name, its value at the right */
static void Tl_Pill(f32 x0, f32 y0, f32 x1, f32 y1, char *name, s32 sel, f32 size, char *value, u32 vcol) {
    f32 cy = (y0 + y1) * 0.5f + 1.0f;

    Tl_Sprite(sel ? TBO_KIT_SEL : TBO_KIT_BAR, x0, y0, x1, y1);
    Tl_Text(x0 + 70.0f, cy, name, size, TL_WHITE, sel ? TL_SEL_LINE : TL_BAR_LINE, 0, (x1 - x0) * (value[0] != 0 ? 0.5f : 0.8f));
    if (value[0] != 0) {
        Tl_Text(x1 - 66.0f, cy, value, size * 0.8f, sel ? TL_WHITE : vcol, TL_NAVY, 2, (x1 - x0) * 0.42f);
    }
}

/* A row of a page's list: the template's plate, or under the cursor the larger gold one (18 wider each side, 4 higher). */
static void Tl_Row(f32 x0, f32 y0, f32 x1, f32 y1, char *name, s32 sel, f32 size, char *value, u32 vcol) {
    if (sel) {
        Tl_Pill(x0 - 18.0f, y0 - 4.0f, x1 + 16.0f, y1 + 4.0f, name, 1, size + 6.0f, value, vcol);
    } else {
        Tl_Pill(x0, y0, x1, y1, name, 0, size, value, vcol);
    }
}

/* a ring (the searches' clock): its track, and the arc from the top round to `turn` (0..1) */
static void Tl_Ring(f32 cx, f32 cy, f32 r, f32 w, f32 turn, u32 track, u32 arc) {
    s32 k, n = 72;

    Tl_In(cy - r);
    for (k = 0; k < n; k++) {
        f32 a0 = -1.5707963f + 6.2831853f * (f32)k / (f32)n;
        f32 a1 = -1.5707963f + 6.2831853f * (f32)(k + 1) / (f32)n;
        u32 c = (f32)(k + 1) <= turn * (f32)n ? arc : track;
        f32 ro = r + w * 0.5f, ri = r - w * 0.5f;

        Ps_Quad(TL_X(cx + cosf(a0) * ro), TL_Y(cy + sinf(a0) * ro), TL_X(cx + cosf(a1) * ro), TL_Y(cy + sinf(a1) * ro),
                TL_X(cx + cosf(a0) * ri), TL_Y(cy + sinf(a0) * ri), TL_X(cx + cosf(a1) * ri), TL_Y(cy + sinf(a1) * ri), c, c, c, c);
    }
    Tl_Out();
}

/* a white arrow (the language's choice): d -1 left, 1 right */
static void Tl_Arrow(f32 x, f32 y, f32 d) {
    u32 c = TL_WHITE;

    Tl_In(y - 26.0f);
    Ps_Quad(TL_X(x), TL_Y(y - 12.0f), TL_X(x), TL_Y(y + 12.0f), TL_X(x + 16.0f * d), TL_Y(y), TL_X(x + 16.0f * d), TL_Y(y), c, c, c, c);
    Tl_Out();
}

/* A word of the screens translated (its English is the catalogue's key), for a line made of pieces. */
static char *Tl_Tr(char *english, char *out, s32 size) {
    if (!Port_TrLine(english, out, size)) {
        Ps_Copy(out, english, size);
    }
    return out;
}

/* ---- the header: the menu's name over each page's title (the hub: its big title, ONLINE under it) ---- */
static char *Tl_PageTitle(void) {
    switch (sTb->mode) {
    case TB_WAIT:
        return sTb->host == 1 ? "Your Room" : sTb->host == 2 && sTbWaitCross ? "CrossPlay" : sTb->host == 2 ? "Quick Match" : "Join Room";
    case TB_JOIN:
        return "Join Room";
    case TB_RANKED:
    case TB_RKWAIT:
        return "Ranked Match";
    case TB_CREATE:
        return "Lobby";
    default:
        return sTbTitle[sTb->mode];
    }
}

static void Tl_Header(void) {
    f32 bob = 5.0f * sinf((f32)sTb->frames * 0.045f); /* (it floats: a slow rise and fall, as the old heading did) */

    if (sTb->mode == TB_HUB) {
        Tl_Title(95.0f, 72.0f + bob, "TENKAICHI BUDOKAI", 74.0f);
        Tl_Text(108.0f, 140.0f + bob, "ONLINE", 42.0f, TL_WHITE, TLC(20, 30, 110), 0, 0.0f);
        return;
    }
    Tl_Text(95.0f, 42.0f + bob, "TENKAICHI BUDOKAI ONLINE", 30.0f, TLC(250, 250, 255), TLC(20, 30, 90), 0, 0.0f);
    Tl_Title(95.0f, 98.0f + bob, Tl_PageTitle(), 60.0f);
}

/* ---- the box at the foot (the template's bottom()): one line of 36, or two of 30 when it does not fit ---- */
static void Tl_Box(void) {
    Ps_Panel(TBO_KIT_WINDOW, TL_X(60.0f), TL_Y(765.0f), TL_X(1940.0f), TL_Y(882.0f), 0x80);
}

static void Tl_BoxText(char *say) {
    static char tr[512], said[512], one[2][256];
    static s32 saidLang = -1, lines;
    s32 k, at, cut;

    if (say == NULL || say[0] == 0) {
        return;
    }
    if (saidLang != sTb->lang || strncmp(say, said, sizeof(said) - 1) != 0) {
        Ps_Copy(said, say, sizeof(said));
        saidLang = sTb->lang;
        Tl_Tr(say, tr, sizeof(tr));
        if (Tl_TextW(tr, 36.0f) <= 1790.0f) {
            Ps_Copy(one[0], tr, sizeof(one[0]));
            lines = 1;
        } else { /* two lines: as many words on the first as fit at 30 */
            cut = 0;
            for (at = 0; tr[at] != 0 && at < 255; at++) {
                if (tr[at] == ' ') {
                    for (k = 0; k < at; k++) {
                        one[0][k] = tr[k];
                    }
                    one[0][at] = 0;
                    if (Tl_TextW(one[0], 30.0f) > 1790.0f) {
                        break;
                    }
                    cut = at;
                }
            }
            if (cut == 0) {
                cut = at;
            }
            for (k = 0; k < cut && k < 255; k++) {
                one[0][k] = tr[k];
            }
            one[0][k] = 0;
            while (tr[cut] == ' ') {
                cut++;
            }
            Ps_Copy(one[1], tr + cut, sizeof(one[1]));
            lines = 2;
        }
    }
    if (lines == 1) {
        Tl_Text(110.0f, 823.0f, one[0], 36.0f, TL_WHITE, TL_NAVY, 0, 1790.0f);
    } else {
        Tl_Text(110.0f, 802.0f, one[0], 30.0f, TL_WHITE, TL_NAVY, 0, 1790.0f);
        Tl_Text(110.0f, 845.0f, one[1], 30.0f, TL_WHITE, TL_NAVY, 0, 1790.0f);
    }
}

/* What the box says on the pages laid out as the templates (their lines); "": the page's own (Tb_Help). */
static char *Tl_Say(void) {
    if (sTb->say > 0) {
        return "";
    }
    switch (sTb->mode) {
    case TB_HUB:
        switch (sTb->hubCur) {
        case HUB_LANG:
            return "Change the language of every screen: Portuguese, English or Spanish.";
        case HUB_QUICK:
            return "Find an opponent at your level right now. Region: Auto.";
        case HUB_RANKED:
            return "Matches worth ranking points. Climb the ladder!";
        case HUB_ROOM:
            return "A room with a code for one friend: they type it on Join Room.";
        case HUB_JOIN:
            return "Type a room code to join it.";
        case HUB_LOBBY:
            return "A lobby for up to 8 friends: your rules, rematches and tournaments!";
        case HUB_CROSS:
            return "Android and PC together: quick match vs PC only, rooms for all.";
        case HUB_PROFILE:
            return "Your name, rating, wins and the ranking.";
        default:
            return "";
        }
    case TB_QUICK:
        return "Find an opponent at your level right now. Region: Auto.";
    case TB_WAIT:
        return sTb->host == 1 ? "When your friend joins, the fight starts." : sTb->host == 2 ? "The fight starts by itself when a rival is found." : "";
    case TB_ROOM:
        return "Create a room with a code and invite your friends.";
    case TB_JOIN:
        return "Type the code your friend sent.";
    case TB_CROSS:
        return "Android vs PC: face whoever plays on a computer.";
    case TB_RANKED:
        return "Matches worth ranking points. Climb the ladder!";
    case TB_RKWAIT:
        return "Looking for a rival with a rating close to yours.";
    case TB_BOARD:
        return "The best fighters of the community, by rating.";
    default:
        return "";
    }
}

/* ---- the hub (the template's draw_menu): the language's row, the seven plates, the cursor ---- */
static char *sTlHubCaps[HUB_ITEMS] = {"QUICK MATCH", "RANKED MATCH", "LOBBY", "JOIN ROOM", "FRIENDS", "TOURNAMENT", "REPLAYS", "LEADERBOARD",
                                      "PROFILE", "LANGUAGE", "PLAY AGAINST", "2 VS 2", "CREATE ROOM", "CROSSPLAY", "FRIENDLY MATCH", "TAG TEAM MATCH"};
#define TL_LANG_Y 202.0f
#define TL_BAR_Y(i) (262.0f + 64.0f * (f32)(i)) /* plate i of the list (0 the first under the language) */

static void Tl_HubBox(s32 row, f32 *x0, f32 *y0, f32 *x1, f32 *y1, s32 sel) {
    if (row < HUB_SMALL) {
        *x0 = sel ? 50.0f : 90.0f, *x1 = sel ? 740.0f : 700.0f;
        *y0 = TL_LANG_Y - (sel ? 26.0f : 23.0f), *y1 = TL_LANG_Y + (sel ? 26.0f : 23.0f);
    } else {
        f32 y = TL_BAR_Y(row - HUB_SMALL);

        *x0 = sel ? 40.0f : 90.0f, *x1 = sel ? 900.0f : 830.0f;
        *y0 = y - (sel ? 32.0f : 28.0f), *y1 = y + (sel ? 32.0f : 28.0f);
    }
}

static void Tl_Hub(void) {
    s32 i, cur = Tb_HubRow(sTb->hubCur);
    f32 x0, y0, x1, y1, y;

    for (i = 0; i < HUB_ROWS; i++) {
        s32 item = sTbHubOrder[i], sel = i == cur;

        Tl_HubBox(i, &x0, &y0, &x1, &y1, sel);
        Tl_Sprite(sel ? TBO_KIT_SEL : TBO_KIT_BAR, x0, y0, x1, y1);
        if (i < HUB_SMALL) {
            f32 vx = x1 - 90.0f;

            Tl_Text(x0 + 62.0f, TL_LANG_Y + 1.0f, sTlHubCaps[item], 30.0f, TL_WHITE, sel ? TL_SEL_LINE : TL_BAR_LINE, 0, 260.0f);
            Tl_Text(vx, TL_LANG_Y + 1.0f, sTbLangName[sTb->lang], 30.0f, sel ? TL_WHITE : TL_CYAN, TL_NAVY, 2, 260.0f);
            if (sel) {
                Tl_Arrow(vx - Tl_TextW(sTbLangName[sTb->lang], 30.0f) - 18.0f, TL_LANG_Y, -1.0f);
                Tl_Arrow(vx + 18.0f, TL_LANG_Y, 1.0f);
            }
        } else {
            y = TL_BAR_Y(i - HUB_SMALL);
            Tl_Text(x0 + 80.0f, y + 1.0f, sTlHubCaps[item], sel ? 42.0f : 40.0f, TL_WHITE, sel ? TL_SEL_LINE : TL_BAR_LINE, 0, x1 - x0 - 260.0f);
            if (item == HUB_CROSS) {
                Tl_Chip(x1 - 70.0f, y - 22.0f, "NEW", 26.0f, 40, 170, 90, 1);
            }
        }
    }
    {   /* the cursor beside the chosen one, rocking */
        f32 cx = (cur < HUB_SMALL ? 24.0f : 14.0f) + 5.0f * sinf((f32)sTb->frames * 0.117f);

        y = cur < HUB_SMALL ? TL_LANG_Y : TL_BAR_Y(cur - HUB_SMALL);
        Tl_In(y - 32.0f);
        Ps_Quad(TL_X(cx), TL_Y(y - 15.0f), TL_X(cx), TL_Y(y + 15.0f), TL_X(cx + 22.0f), TL_Y(y), TL_X(cx + 22.0f), TL_Y(y), TL_WHITE, TL_WHITE,
                TL_WHITE, TL_WHITE);
        Tl_Out();
    }
}

/* the hub's row at the template's (x, y), -1 none */
static s32 Tl_HubAt(f32 px, f32 py) {
    s32 i;
    f32 x0, y0, x1, y1;

    for (i = 0; i < HUB_ROWS; i++) {
        Tl_HubBox(i, &x0, &y0, &x1, &y1, 1);
        if (px >= TL_X(0.0f) && px <= TL_X(x1) && py >= TL_Y(y0) && py <= TL_Y(y1)) {
            return i;
        }
    }
    return -1;
}

/* a page's row at (px, py) of the page: the template's box x0..x1, y0..y1 */
static s32 Tl_Hit(f32 px, f32 py, f32 x0, f32 y0, f32 x1, f32 y1) {
    return px >= TL_X(x0) && px <= TL_X(x1) && py >= TL_Y(y0) && py <= TL_Y(y1);
}

/* the battle's name in the template's words */
static char *Tl_Battle(s32 teams) {
    return teams ? "TEAMS (UP TO 5)" : "1 VS 1";
}

/* ---- Quick Match (02-partida-rapida): the battle, the region, the time (no limit: not chosen), Search; who waits ---- */
#define TL_QK_Y(i) (236.0f + 74.0f * (f32)(i))
static void Tl_Quick(void) {
    static char line[96], count[32];
    s32 q = sQk2v2 ? 0 : sTb->queue, n = Port_LobbyQueueWaiting(q);
    s32 cur = sTb->qkCur;

    Tl_Panel(40.0f, 165.0f, 1080.0f, 548.0f);
    Tl_Label(80.0f, 206.0f, "CHOOSE YOUR BATTLE");
    Tl_Row(70.0f, TL_QK_Y(0), 1050.0f, TL_QK_Y(0) + 62.0f, "Mode", cur == 0, 40.0f, sQk2v2 ? "2 VS 2" : Tl_Battle(sTb->queue), TL_CYAN);
    Tl_Row(70.0f, TL_QK_Y(1), 1050.0f, TL_QK_Y(1) + 62.0f, "Region", cur == 1, 40.0f, sTbRegionName[sTb->region], TL_CYAN);
    Tl_Row(70.0f, TL_QK_Y(2), 1050.0f, TL_QK_Y(2) + 62.0f, "Time", 0, 40.0f, "NO LIMIT", TL_CYAN);
    if (cur == 2) {
        Tl_Pill(52.0f, 456.0f, 1066.0f, 526.0f, "Search", 1, 46.0f, "", 0);
    } else {
        Tl_Pill(70.0f, 460.0f, 1050.0f, 522.0f, "Search", 0, 40.0f, "", 0);
    }
    Tl_Panel(40.0f, 566.0f, 1080.0f, 748.0f);
    Tl_Label(80.0f, 606.0f, "ONLINE NOW");
    Tl_Text(80.0f, 656.0f, sQk2v2 ? "2 vs 2" : q ? "Teams" : "1 on 1", 36.0f, TL_WHITE, TL_NAVY, 0, 500.0f);
    if (n < 0) {
        Ps_Copy(count, "...", sizeof(count));
    } else {
        sprintf(count, Tb_Fmt("%d PLAYERS"), (int)n);
    }
    Tl_Text(1040.0f, 656.0f, count, 32.0f, TL_GREEN, TLC(10, 40, 20), 2, 440.0f);
    sprintf(line, Tb_Fmt("PLAYERS THERE FIRST, EVERYONE AFTER %d S"), (int)QK_REGION_WIDEN);
    Tl_Text(80.0f, 708.0f, sTb->region == 0 ? "RIVALS NEAR YOU FIRST, THEN ANYWHERE" : sTb->region == QK_REGIONS - 1 ? "THE NEXT RIVAL, WHEREVER: THE FASTEST" : line,
            26.0f, TL_SOFT, TL_NAVY, 0, 960.0f);
}

static void Tl_QuickTouch(f32 x, f32 y) {
    static const s32 row[4] = {0, 1, -1, 2};
    s32 i;

    for (i = 0; i < 4; i++) {
        if (row[i] >= 0 && Tl_Hit(x, y, 40.0f, i < 3 ? TL_QK_Y(i) - 4.0f : 452.0f, 1080.0f, i < 3 ? TL_QK_Y(i) + 66.0f : 530.0f)) {
            sTb->qkCur = row[i];
            gPad[0].gamePressed |= PADG_CROSS;
        }
    }
}

/* ---- the searches (03-procurando-rival) and Your Room (05-sala-criada) ---- */
static void Tl_WaitRoom(void) {
    static char code[16], rules[96], a[48], b[48];
    s32 cross = Match_CrossPlay();

    Ps_Copy(code, Port_LobbyCode(), sizeof(code));
    if (code[0] == 0) {
        Ps_Copy(code, "...", sizeof(code));
    }
    Tl_Panel(40.0f, 165.0f, 1080.0f, 420.0f);
    Tl_Label(80.0f, 206.0f, "ROOM CODE");
    Tl_Text(560.0f, 300.0f, code, 104.0f, TLC(255, 215, 90), TLC(110, 40, 0), 1, 900.0f);
    Tl_Text(560.0f, 380.0f, "Send this code to your friend", 28.0f, TL_SOFT, TL_NAVY, 1, 900.0f);
    Tl_Panel(40.0f, 438.0f, 1080.0f, 748.0f);
    Tl_Label(80.0f, 478.0f, sTb->found ? "PLAYERS 2/2" : "PLAYERS 1/2");
    Tl_Sprite(TBO_KIT_SEL, 52.0f, 506.0f, 1066.0f, 586.0f);
    Tl_Text(130.0f, 534.0f, Port_NetNameGet(), 42.0f, TL_WHITE, TL_SEL_LINE, 0, 800.0f);
    Tl_Text(130.0f, 568.0f, "ROOM OWNER  -  ANDROID  -  READY", 22.0f, TL_WHITE, TL_SEL_LINE, 0, 800.0f);
    Tl_Sprite(TBO_KIT_BAR, 70.0f, 600.0f, 1050.0f, 676.0f);
    if (sTb->found) {
        Tl_Text(150.0f, 638.0f, "A PLAYER JOINED!", 38.0f, TL_GREEN, TL_BAR_LINE, 0, 800.0f);
    } else {
        Tl_Text(150.0f, 638.0f, "Waiting for a player...", 38.0f, TLC(190, 205, 235), TL_BAR_LINE, 0, 800.0f);
    }
    {
        f32 x = 80.0f;

        if (cross) {
            x += Tl_Chip(x, 692.0f, "CROSSPLAY ON", 24.0f, 40, 170, 90, 0) + 20.0f;
        }
        Ps_Copy(rules, Tl_Tr(Tl_Battle(cross ? sCxQueue : sRmBattle), a, sizeof(a)), sizeof(rules)); /* (no "%s": Ps_Cat) */
        Ps_Cat(rules, "  -  ", sizeof(rules));
        Ps_Cat(rules, Tl_Tr(sTbTime[sRmTime], b, sizeof(b)), sizeof(rules));
        Tl_Chip(x, 692.0f, rules, 24.0f, 40, 110, 220, 0);
    }
}

static void Tl_Wait(void) {
    static char clock[16], chip[96], word[64], line[96];
    s32 secs = (sTb->frames - sTb->waitFrom) / 60;
    f32 x, w1, w2;
    char *head;
    char *chip2;

    if (sTb->host == 1) {
        Tl_WaitRoom();
        return;
    }
    Tl_Panel(40.0f, 165.0f, 1080.0f, 748.0f);
    Tl_Ring(560.0f, 345.0f, 125.0f, 18.0f, (f32)(secs % 60) / 60.0f + (f32)((sTb->frames - sTb->waitFrom) % 60) / 3600.0f, TLC(30, 50, 130),
            TLC(255, 160, 40));
    sprintf(clock, "%02d:%02d", (int)(secs / 60), (int)(secs % 60));
    Tl_Text(560.0f, 347.0f, clock, 64.0f, TL_WHITE, TL_NAVY, 1, 0.0f);
    if (sTb->host == 2 && sTbWaitCross) {
        s32 n = Port_LobbyQueueWaiting(sTb->queue);

        head = sTb->found ? "YOUR RIVAL IS HERE!" : n > 0 ? "JOINING A PC PLAYER'S ROOM..." : "WAITING FOR A PC PLAYER...";
        Ps_Copy(chip, Tl_Tr("PC ONLY", word, sizeof(word)), sizeof(chip));
        chip2 = Tl_Battle(sTb->queue);
        Ps_Copy(line, "ONLY PC RIVALS HERE", sizeof(line));
    } else if (sTb->host == 2) {
        s32 widen = Port_LobbyWiden();
        const char *from = Port_LobbyRivalRegion();

        head = sTb->found ? "YOUR RIVAL IS HERE!" : "SEARCHING FOR A RIVAL...";
        if (sTb->found && from[0] != 0) {
            Ps_Copy(chip, "RIVAL FROM", sizeof(chip));
            Ps_Cat(chip, " ", sizeof(chip));
            Ps_Cat(chip, from, sizeof(chip));
        } else {
            Ps_Copy(chip, "REGION:", sizeof(chip));
            Ps_Cat(chip, " ", sizeof(chip));
            Ps_Cat(chip, Tl_Tr(sTbRegionName[sTb->region], word, sizeof(word)), sizeof(chip));
        }
        chip2 = sQk2v2 ? "2 VS 2" : Tl_Battle(sTb->queue);
        if (sTb->found) {
            line[0] = 0;
        } else if (sTb->region > 0 && sTb->region < QK_REGIONS - 1 && widen > 0 && secs >= widen) {
            Ps_Copy(line, "NO ONE THERE: SEARCHING EVERYWHERE", sizeof(line));
        } else if (sTb->region > 0 && sTb->region < QK_REGIONS - 1) {
            sprintf(line, Tb_Fmt("PLAYERS THERE FIRST, EVERYONE AFTER %d S"), (int)(widen > 0 ? widen : QK_REGION_WIDEN));
        } else if (sTb->region == 0 && widen > 0 && secs >= widen) {
            Ps_Copy(line, "NO ONE NEARBY: SEARCHING EVERYWHERE", sizeof(line));
        } else if (sTb->region == 0) {
            Ps_Copy(line, "RIVALS NEAR YOU FIRST, THEN ANYWHERE", sizeof(line));
        } else {
            Ps_Copy(line, "THE NEXT RIVAL, WHEREVER: THE FASTEST", sizeof(line));
        }
    } else { /* a lobby's code typed: looking for it */
        head = "LOOKING FOR THE LOBBY...";
        Ps_Copy(chip, sTb->code, sizeof(chip));
        chip2 = "LOBBY";
        line[0] = 0;
    }
    Tl_Text(560.0f, 528.0f, head, 50.0f, sTb->found ? TL_GREEN : TL_WHITE, TL_NAVY, 1, 960.0f);
    w1 = Tl_TextW(chip, 26.0f) + 36.0f;
    w2 = Tl_TextW(chip2, 26.0f) + 36.0f;
    x = 560.0f - (w1 + w2 + 24.0f) * 0.5f;
    Tl_Chip(x, 582.0f, chip, 26.0f, 40, 110, 220, 0);
    Tl_Chip(x + w1 + 24.0f, 582.0f, chip2, 26.0f, 40, 170, 90, 0);
    Tl_Text(560.0f, 690.0f, line, 26.0f, TL_SOFT, TL_NAVY, 1, 960.0f);
}

/* ---- Create Room (04-criar-sala): its kind (a code: not chosen), the battle, the time, Create Room ---- */
#define TL_RM_Y(i) (234.0f + 72.0f * (f32)(i))
static void Tl_Room(void) {
    Tl_Panel(40.0f, 165.0f, 1080.0f, 600.0f);
    Tl_Label(80.0f, 206.0f, "ROOM SETTINGS");
    Tl_Row(70.0f, TL_RM_Y(0), 1050.0f, TL_RM_Y(0) + 60.0f, "Kind", 0, 38.0f, "PRIVATE (CODE)", TL_CYAN);
    Tl_Row(70.0f, TL_RM_Y(1), 1050.0f, TL_RM_Y(1) + 60.0f, "Mode", sRmCur == 0, 38.0f, Tl_Battle(sRmBattle), TL_CYAN);
    Tl_Row(70.0f, TL_RM_Y(2), 1050.0f, TL_RM_Y(2) + 60.0f, "Time", sRmCur == 1, 38.0f, sTbTime[sRmTime], TL_CYAN);
    if (sRmCur == 2) {
        Tl_Pill(52.0f, 452.0f, 1066.0f, 522.0f, "Create Room", 1, 46.0f, "", 0);
    } else {
        Tl_Pill(70.0f, 456.0f, 1050.0f, 518.0f, "Create Room", 0, 38.0f, "", 0);
    }
    Tl_Text(80.0f, 560.0f, "The room gets a code for you to send to your friend.", 26.0f, TL_SOFT, TL_NAVY, 0, 960.0f);
}

static void Tl_RoomTouch(f32 x, f32 y) {
    if (Tl_Hit(x, y, 40.0f, TL_RM_Y(1) - 4.0f, 1080.0f, TL_RM_Y(1) + 64.0f)) {
        sRmCur = 0;
        gPad[0].gamePressed |= PADG_CROSS;
    } else if (Tl_Hit(x, y, 40.0f, TL_RM_Y(2) - 4.0f, 1080.0f, TL_RM_Y(2) + 64.0f)) {
        sRmCur = 1;
        gPad[0].gamePressed |= PADG_CROSS;
    } else if (Tl_Hit(x, y, 40.0f, 448.0f, 1080.0f, 526.0f)) {
        sRmCur = 2;
        gPad[0].gamePressed |= PADG_CROSS;
    }
}

/* ---- Join Room (06-entrar-na-sala): the six boxes, the template's keys (three rows of ten, then 4 to 9), DELETE and
   JOIN beside the last ones. The pad moves on that grid (Tl_JoinPad); PASTE and BY ADDRESS, which the template does
   not show, stay: a finger on the boxes or R1 pastes, L1 opens Join by Address. ---- */
static const char kTlJoinKeys[TL_JOIN_ROWS][11] = {"ABCDEFGHIJ", "KLMNOPQRST", "UVWXYZ0123", "456789"};
#define TL_KEY_X(c) (80.0f + 96.0f * (f32)(c))
#define TL_KEY_Y(r) (360.0f + 78.0f * (f32)(r))

/* the cursor on the grid: its row 0..3, its column 0..9 (on the last row 6 is DELETE, 8 JOIN) */
static void Tl_JoinFix(void) {
    if (sTb->keyRow < 0 || sTb->keyRow >= TL_JOIN_ROWS) {
        sTb->keyRow = TL_JOIN_ROWS - 1;
        sTb->keyCol = TL_JOIN_OK;
    }
    if (sTb->keyCol < 0 || sTb->keyCol > 9) {
        sTb->keyCol = 0;
    }
    if (sTb->keyRow == TL_JOIN_ROWS - 1 && sTb->keyCol >= 6) {
        sTb->keyCol = sTb->keyCol >= TL_JOIN_OK ? TL_JOIN_OK : TL_JOIN_DELETE;
    }
}

/* The pad on Join's keys: 0, a key's letter, or -TB_KEY_DELETE / -TB_KEY_OK, when cross is pressed. */
static s32 Tl_JoinPad(void) {
    Pad *pad = &gPad[0];
    s32 last = TL_JOIN_ROWS - 1;

    Tl_JoinFix();
    if (pad->gameRepeat & (PADG_RIGHT | PADG_RIGHT2)) {
        if (sTb->keyRow == last) {
            sTb->keyCol = sTb->keyCol < 5 ? sTb->keyCol + 1 : sTb->keyCol == 5 ? TL_JOIN_DELETE : sTb->keyCol == TL_JOIN_DELETE ? TL_JOIN_OK : 0;
        } else {
            sTb->keyCol = (sTb->keyCol + 1) % 10;
        }
        Snd_PlaySe(1, 0);
    } else if (pad->gameRepeat & (PADG_LEFT | PADG_LEFT2)) {
        if (sTb->keyRow == last) {
            sTb->keyCol = sTb->keyCol == 0 ? TL_JOIN_OK : sTb->keyCol == TL_JOIN_OK ? TL_JOIN_DELETE : sTb->keyCol == TL_JOIN_DELETE ? 5 : sTb->keyCol - 1;
        } else {
            sTb->keyCol = (sTb->keyCol + 9) % 10;
        }
        Snd_PlaySe(1, 0);
    }
    if (pad->gameRepeat & (PADG_DOWN | PADG_DOWN2)) {
        sTb->keyRow = (sTb->keyRow + 1) % TL_JOIN_ROWS;
        Snd_PlaySe(1, 0);
    } else if (pad->gameRepeat & (PADG_UP | PADG_UP2)) {
        sTb->keyRow = (sTb->keyRow + TL_JOIN_ROWS - 1) % TL_JOIN_ROWS;
        Snd_PlaySe(1, 0);
    }
    Tl_JoinFix();
    if (pad->gamePressed & PADG_CROSS) {
        if (sTb->keyRow == last && sTb->keyCol == TL_JOIN_DELETE) {
            return -TB_KEY_DELETE;
        }
        if (sTb->keyRow == last && sTb->keyCol == TL_JOIN_OK) {
            return -TB_KEY_OK;
        }
        return (u8)kTlJoinKeys[sTb->keyRow][sTb->keyCol];
    }
    if (pad->gamePressed & PADG_R1) {
        return -TB_KEY_PASTE;
    }
    if (pad->gamePressed & PADG_L1) {
        return -TB_KEY_ADDR;
    }
    return 0;
}

static void Tl_Key(f32 x0, f32 y0, f32 x1, f32 y1, char *s, s32 sel, f32 size) {
    Tl_Round(x0, y0, x1, y1, 12.0f, sel ? TLC(255, 150, 40) : TLC(22, 36, 110), sel ? TLC(255, 235, 170) : TLC(110, 150, 255), sel ? 3.0f : 2.0f);
    Tl_Text((x0 + x1) * 0.5f, (y0 + y1) * 0.5f + 1.0f, s, size, TL_WHITE, sel ? TL_SEL_LINE : TL_NAVY, 1, x1 - x0 - 10.0f);
}

/* the box of the key at (r, c): DELETE over 6-7 of the last row, JOIN over 8-9 */
static void Tl_KeyBox(s32 r, s32 c, f32 *x0, f32 *y0, f32 *x1, f32 *y1) {
    *y0 = TL_KEY_Y(r), *y1 = *y0 + 68.0f;
    if (r == TL_JOIN_ROWS - 1 && c >= TL_JOIN_DELETE) {
        *x0 = c >= TL_JOIN_OK ? 848.0f : 656.0f, *x1 = c >= TL_JOIN_OK ? 1028.0f : 828.0f;
        return;
    }
    *x0 = TL_KEY_X(c), *x1 = TL_KEY_X(c) + 84.0f;
}

#define TL_CODE_X(i) (150.0f + 116.0f * (f32)(i) + ((i) >= CODE_LEN / 2 ? 44.0f : 0.0f))
static void Tl_Join(void) {
    char one[2] = {0, 0};
    s32 i, r, c;
    f32 x0, y0, x1, y1;

    Tl_Panel(40.0f, 165.0f, 1080.0f, 748.0f);
    Tl_Label(80.0f, 206.0f, "TYPE THE CODE");
    for (i = 0; i < CODE_LEN; i++) {
        s32 at = i == sTb->codeLen;
        f32 x = TL_CODE_X(i);

        if (i == CODE_LEN / 2) { /* (the code as it is said: three, a dash, three) */
            Tl_Text(x - 22.0f - 8.0f, 282.0f, "-", 60.0f, TL_WHITE, TL_NAVY, 1, 0.0f);
        }
        Tl_Round(x, 236.0f, x + 100.0f, 330.0f, 14.0f, TLC(14, 24, 80), at ? TLC(255, 170, 50) : TLC(110, 150, 255), at ? 4.0f : 2.0f);
        if (i < sTb->codeLen) {
            one[0] = sTb->code[i];
            Tl_Text(x + 50.0f, 284.0f, one, 62.0f, TL_WHITE, TL_NAVY, 1, 0.0f);
        }
        if (at && (sTb->frames / 16) & 1) {
            Tl_In(236.0f);
            Ps_Rect(TL_X(x + 30.0f), TL_Y(312.0f), TL_X(x + 70.0f), TL_Y(318.0f), TLC(255, 170, 50), TLC(255, 170, 50));
            Tl_Out();
        }
    }
    for (r = 0; r < TL_JOIN_ROWS; r++) {
        for (c = 0; kTlJoinKeys[r][c] != 0; c++) {
            one[0] = kTlJoinKeys[r][c];
            Tl_KeyBox(r, c, &x0, &y0, &x1, &y1);
            Tl_Key(x0, y0, x1, y1, one, sTb->keyRow == r && sTb->keyCol == c, 34.0f);
        }
    }
    Tl_KeyBox(TL_JOIN_ROWS - 1, TL_JOIN_DELETE, &x0, &y0, &x1, &y1);
    Tl_Key(x0, y0, x1, y1, "DELETE", sTb->keyRow == TL_JOIN_ROWS - 1 && sTb->keyCol == TL_JOIN_DELETE, 28.0f);
    Tl_KeyBox(TL_JOIN_ROWS - 1, TL_JOIN_OK, &x0, &y0, &x1, &y1);
    Tl_Key(x0, y0, x1, y1, "JOIN", sTb->keyRow == TL_JOIN_ROWS - 1 && sTb->keyCol == TL_JOIN_OK, 28.0f);
    Tl_Text(80.0f, 708.0f, "The code has 6 letters and numbers.", 26.0f, TL_SOFT, TL_NAVY, 0, 960.0f);
}

static void Tl_JoinTouch(f32 x, f32 y) {
    s32 r, c;
    f32 x0, y0, x1, y1;

    if (Tl_Hit(x, y, TL_CODE_X(0) - 10.0f, 226.0f, TL_CODE_X(CODE_LEN - 1) + 110.0f, 340.0f)) { /* the boxes: paste */
        gPad[0].gamePressed |= PADG_R1;
        return;
    }
    for (r = 0; r < TL_JOIN_ROWS; r++) {
        for (c = 0; c < 10; c++) {
            if (r == TL_JOIN_ROWS - 1 && c > 5 && c != TL_JOIN_DELETE && c != TL_JOIN_OK) {
                continue;
            }
            Tl_KeyBox(r, c, &x0, &y0, &x1, &y1);
            if (Tl_Hit(x, y, x0 - 6.0f, y0 - 5.0f, x1 + 6.0f, y1 + 5.0f)) {
                sTb->keyRow = r;
                sTb->keyCol = c;
                gPad[0].gamePressed |= PADG_CROSS;
                return;
            }
        }
    }
}

/* ---- CrossPlay (08-crossplay): the two machines, VS, and its options (with the rooms, which mix everyone) ---- */
static void Tl_Device(f32 x0, f32 y0, f32 x1, f32 y1, s32 phone, char *name, char *online) {
    f32 cx = (x0 + x1) * 0.5f, k = (y1 - y0) / 260.0f;

    Tl_Round(x0, y0, x1, y1, 22.0f, TLC(18, 34, 110), TLC(110, 160, 255), 3.0f);
    if (phone) {
        Tl_Round(cx - 42.0f * k, y0 + 30.0f * k, cx + 42.0f * k, y0 + 170.0f * k, 14.0f * k, TLC(30, 60, 170), TL_WHITE, 5.0f);
        Tl_Round(cx - 30.0f * k, y0 + 46.0f * k, cx + 30.0f * k, y0 + 146.0f * k, 4.0f, TLC(90, 180, 255), 0, 0.0f);
        Tl_Round(cx - 6.0f * k, y0 + 152.0f * k, cx + 6.0f * k, y0 + 164.0f * k, 6.0f * k, TL_WHITE, 0, 0.0f);
    } else {
        Tl_Round(cx - 90.0f * k, y0 + 34.0f * k, cx + 90.0f * k, y0 + 140.0f * k, 10.0f * k, TLC(30, 60, 170), TL_WHITE, 5.0f);
        Tl_In(y0);
        Ps_Rect(TL_X(cx - 74.0f * k), TL_Y(y0 + 48.0f * k), TL_X(cx + 74.0f * k), TL_Y(y0 + 126.0f * k), TLC(90, 180, 255), TLC(90, 180, 255));
        Ps_Quad(TL_X(cx - 14.0f * k), TL_Y(y0 + 140.0f * k), TL_X(cx + 14.0f * k), TL_Y(y0 + 140.0f * k), TL_X(cx - 24.0f * k), TL_Y(y0 + 166.0f * k),
                TL_X(cx + 24.0f * k), TL_Y(y0 + 166.0f * k), TL_WHITE, TL_WHITE, TL_WHITE, TL_WHITE);
        Tl_Out();
    }
    Tl_Text(cx, y0 + 202.0f * k, name, 40.0f, TL_WHITE, TL_NAVY, 1, x1 - x0 - 30.0f);
    Tl_Text(cx, y0 + 240.0f * k, online, 24.0f, TL_GREEN, TLC(10, 40, 20), 1, x1 - x0 - 30.0f);
}

#define TL_CX_Y(i) (516.0f + 58.0f * (f32)(i)) /* the middle of option i */
static void Tl_Cross(void) {
    static char android[32], pc[32], waiting[32];
    static char *label[4] = {"Mode", "Search", "Create Room", "Join Room"};
    s32 on = DrNet_Online(), n = Port_LobbyQueueWaiting(sCxQueue), i;
    s32 key = Match_CrossPlayKey();

    Tl_Panel(40.0f, 165.0f, 1080.0f, 432.0f);
    if (on > 0) {
        sprintf(android, Tb_Fmt("%d ONLINE"), (int)on);
    } else {
        Ps_Copy(android, "ONLINE", sizeof(android));
    }
    if (n >= 0) {
        sprintf(pc, Tb_Fmt("%d WAITING"), (int)n);
    } else {
        Ps_Copy(pc, "...", sizeof(pc));
    }
    Tl_Device(80.0f, 184.0f, 470.0f, 414.0f, 1, "ANDROID", android);
    Tl_Device(650.0f, 184.0f, 1040.0f, 414.0f, 0, "PC", pc);
    Tl_Text(560.0f, 299.0f, "VS", 96.0f * (1.0f + 0.04f * sinf((f32)sTb->frames * 0.09f)), TLC(255, 215, 60), TLC(130, 40, 0), 1, 0.0f);
    Tl_Panel(40.0f, 448.0f, 1080.0f, 748.0f);
    Tl_Label(80.0f, 476.0f, "OPTIONS");
    for (i = 0; i < 4; i++) {
        char *value;
        u32 vcol = TL_CYAN;

        if (i == 0) {
            value = Tl_Battle(sCxQueue);
        } else if (i == 1) {
            if (n > 0) {
                sprintf(waiting, Tb_Fmt("%d PC WAITING"), (int)n);
                value = waiting;
                vcol = TL_GREEN;
            } else if (!key) {
                value = "OFFICIAL BUILD ONLY";
                vcol = TLC(200, 200, 212);
            } else {
                value = "PC ONLY";
            }
        } else {
            value = "ANDROID + PC";
        }
        Tl_Row(70.0f, TL_CX_Y(i) - 25.0f, 1050.0f, TL_CX_Y(i) + 25.0f, label[i], sCxCur == i, 36.0f, value, vcol);
    }
}

static void Tl_CrossTouch(f32 x, f32 y) {
    s32 i;

    for (i = 0; i < 4; i++) {
        if (Tl_Hit(x, y, 40.0f, TL_CX_Y(i) - 29.0f, 1080.0f, TL_CX_Y(i) + 29.0f)) {
            sCxCur = i;
            gPad[0].gamePressed |= PADG_CROSS;
        }
    }
}

/* ---- Ranked Match (10-ranqueada): the choices, your card, how it works ---- */
#define TL_RK_Y(i) (236.0f + 78.0f * (f32)(i))
static void Tl_Ranked(void) {
    static char *label[RK_COUNT] = {"Search for a Rival", "Ranking", "Update Profile"};
    static char rating[16], pos[48], w[16], l[16], d[16];
    s32 i;
    f32 x0 = 720.0f, x1 = 1100.0f, cx = (x0 + x1) * 0.5f;

    Tl_Panel(40.0f, 165.0f, 700.0f, 600.0f);
    Tl_Label(80.0f, 206.0f, "CHOOSE");
    for (i = 0; i < RK_COUNT; i++) {
        Tl_Row(70.0f, TL_RK_Y(i), 680.0f, TL_RK_Y(i) + 62.0f, label[i], sTb->rkCur == i, 38.0f, i == RK_BATTLE ? (sTb->rkMode ? "TEAM" : "SINGLE") : "",
               TL_CYAN);
    }
    Tl_Panel(x0, 165.0f, x1, 600.0f);
    Tl_Label(x0 + 40.0f, 207.0f, "YOUR RATING");
    if (!sTbRk.profile) {
        if (sTbRk.state < 0 || sTbRk.msg != 0) {
            Tl_Text(cx, 315.0f, "Profile unavailable", 28.0f, TLC(255, 160, 140), TL_NAVY, 1, 320.0f);
            Tl_Text(cx, 355.0f, "Select Update Profile", 22.0f, TL_SOFT, TL_NAVY, 1, 320.0f);
        } else {
            Tl_Text(cx, 330.0f, "Loading profile...", 30.0f, TL_WHITE, TL_NAVY, 1, 320.0f);
        }
    } else {
        sprintf(rating, "%d", (int)sTbRk.rating);
        Tl_Text(cx, 295.0f, rating, 96.0f, TL_WHITE, TL_NAVY, 1, 330.0f);
        {
            char *tier = Tb_RkTier(sTbRk.rank);

            Tl_Chip(cx - (Tl_TextW(tier, 26.0f) + 36.0f) * 0.5f, 355.0f, tier, 26.0f, 40, 110, 220, 0);
        }
        sprintf(pos, Tb_Fmt("#%d IN THE RANKING"), (int)sTbRk.position);
        Tl_Text(cx, 437.0f, pos, 32.0f, TL_GOLD, TLC(60, 20, 0), 1, 330.0f);
        sprintf(w, "%d", (int)sTbRk.wins);
        sprintf(l, "%d", (int)sTbRk.losses);
        sprintf(d, "%d", (int)sTbRk.draws);
        Tl_Text(x0 + 70.0f, 500.0f, w, 44.0f, TL_GREEN, TL_NAVY, 1, 0.0f);
        Tl_Text(cx, 500.0f, l, 44.0f, TLC(255, 140, 125), TL_NAVY, 1, 0.0f);
        Tl_Text(x1 - 70.0f, 500.0f, d, 44.0f, TL_SOFT, TL_NAVY, 1, 0.0f);
        Tl_Text(x0 + 70.0f, 540.0f, "W", 24.0f, TL_WHITE, TL_NAVY, 1, 0.0f);
        Tl_Text(cx, 540.0f, "L", 24.0f, TL_WHITE, TL_NAVY, 1, 0.0f);
        Tl_Text(x1 - 70.0f, 540.0f, "D", 24.0f, TL_WHITE, TL_NAVY, 1, 0.0f);
    }
    Tl_Panel(40.0f, 618.0f, 1100.0f, 748.0f);
    Tl_Label(80.0f, 656.0f, "HOW IT WORKS");
    Tl_Text(80.0f, 704.0f, "Win, go up. Lose, go down. Points only change when both results match.", 24.0f, TL_WHITE, TL_NAVY, 0, 980.0f);
}

static void Tl_RankedTouch(f32 x, f32 y) {
    s32 i;

    for (i = 0; i < RK_COUNT; i++) {
        if (Tl_Hit(x, y, 40.0f, TL_RK_Y(i) - 4.0f, 700.0f, TL_RK_Y(i) + 66.0f)) {
            sTb->rkCur = i;
            gPad[0].gamePressed |= PADG_CROSS;
        }
    }
}

/* ---- Ranked's search (11-ranqueada-procurando) ---- */
static void Tl_RankedWait(void) {
    static char clock[16], chip[48], rival[48];
    s32 secs = (sTb->frames - sTb->waitFrom) / 60;
    char *mode = sTb->rkMode ? "TEAM" : "SINGLE";
    f32 w1, w2, x;

    Tl_Panel(40.0f, 165.0f, 1080.0f, 748.0f);
    Tl_Ring(560.0f, 330.0f, 115.0f, 18.0f, (f32)(secs % 60) / 60.0f, TLC(30, 50, 130), TLC(255, 200, 60));
    sprintf(clock, "%d:%02d", (int)(secs / 60), (int)(secs % 60));
    Tl_Text(560.0f, 332.0f, clock, 64.0f, TL_WHITE, TL_NAVY, 1, 0.0f);
    if (sTbRk.state == 3 && sTbRk.peer[0] != 0) {
        Tl_Text(560.0f, 500.0f, "YOUR RIVAL IS HERE!", 44.0f, TL_GREEN, TL_NAVY, 1, 960.0f);
        Ps_Copy(rival, "RIVAL:", sizeof(rival));
        Ps_Cat(rival, " ", sizeof(rival));
        Ps_Cat(rival, sTbRk.peer, sizeof(rival));
    } else {
        Tl_Text(560.0f, 500.0f, "SEARCHING FOR A RIVAL AT YOUR LEVEL...", 44.0f, TL_WHITE, TL_NAVY, 1, 960.0f);
        rival[0] = 0;
    }
    if (sTbRk.profile) {
        sprintf(chip, Tb_Fmt("RATING %d"), (int)sTbRk.rating);
    } else {
        chip[0] = 0;
    }
    w1 = Tl_TextW(mode, 26.0f) + 36.0f;
    w2 = chip[0] != 0 ? Tl_TextW(chip, 26.0f) + 36.0f + 24.0f : 0.0f;
    x = 560.0f - (w1 + w2 + (rival[0] != 0 ? Tl_TextW(rival, 26.0f) + 60.0f : 0.0f)) * 0.5f;
    x += Tl_Chip(x, 552.0f, mode, 26.0f, 40, 110, 220, 0) + 24.0f;
    if (chip[0] != 0) {
        x += Tl_Chip(x, 552.0f, chip, 26.0f, 200, 120, 30, 0) + 24.0f;
    }
    if (rival[0] != 0) {
        Tl_Chip(x, 552.0f, rival, 26.0f, 40, 170, 90, 0);
    }
    Tl_Text(560.0f, 650.0f, "Rival found: the fight starts by itself.", 28.0f, TL_WHITE, TL_NAVY, 1, 960.0f);
    Tl_Text(560.0f, 692.0f, "If it takes long, the rating range opens bit by bit.", 24.0f, TL_SOFT, TL_NAVY, 1, 960.0f);
}

/* ---- Ranking (12-ranking): the best five, then you ---- */
static void Tl_Board(void) {
    static char pos[8], rating[16];
    static const u8 medal[3][3] = {{255, 190, 40}, {200, 210, 225}, {205, 130, 70}};
    s32 i, rows = sTbRk.boardCount < 5 ? sTbRk.boardCount : 5;

    Tl_Panel(40.0f, 165.0f, 1220.0f, 748.0f);
    Tl_Chip(80.0f, 190.0f, "GENERAL", 24.0f, 255, 150, 40, 0);
    Tl_Text(90.0f, 266.0f, "#", 22.0f, TL_GOLD, TLC(60, 20, 0), 0, 0.0f);
    Tl_Text(170.0f, 266.0f, "PLAYER", 22.0f, TL_GOLD, TLC(60, 20, 0), 0, 0.0f);
    Tl_Text(1170.0f, 266.0f, "RATING", 22.0f, TL_GOLD, TLC(60, 20, 0), 2, 0.0f);
    if (sTbRk.board != 2) {
        Tl_Text(170.0f, 330.0f, sTbRk.board == 1 ? "Updating the ranking..." : "The ranking did not answer: X tries again.", 30.0f, TL_WHITE, TL_NAVY, 0, 980.0f);
        return;
    }
    for (i = 0; i < rows + 2; i++) {
        f32 y = 288.0f + 62.0f * (f32)i, cy = y + 28.0f;
        s32 me = i == rows + 1;
        u32 st = me ? TL_SEL_LINE : TL_BAR_LINE;

        if (i == rows) {
            Tl_Text(630.0f, y + 26.0f, ".  .  .", 30.0f, TL_SOFT, TL_NAVY, 1, 0.0f);
            continue;
        }
        if (me && (!sTbRk.profile || sTbRk.position <= rows)) {
            break;
        }
        Tl_Sprite(me ? TBO_KIT_SEL : TBO_KIT_BAR, me ? 56.0f : 64.0f, y, me ? 1204.0f : 1196.0f, y + 54.0f);
        if (i < 3 && !me) {
            Tl_Round(84.0f, cy - 18.0f, 120.0f, cy + 18.0f, 18.0f, TLC(medal[i][0], medal[i][1], medal[i][2]), TLC(255, 255, 255), 2.0f);
        }
        sprintf(pos, "%d", (int)(me ? sTbRk.position : i + 1));
        sprintf(rating, "%d", (int)(me ? sTbRk.rating : sTbRk.boardRating[i]));
        Tl_Text(102.0f, cy + 1.0f, pos, 26.0f, TL_WHITE, st, 1, 0.0f);
        if (me) { /* (no pointer kept in between: the game's pointers are 4 bytes) */
            Tl_Text(170.0f, cy, Port_NetNameGet(), 30.0f, TL_WHITE, st, 0, 700.0f);
        } else {
            Tl_Text(170.0f, cy, sTbRk.boardName[i], 30.0f, TL_WHITE, st, 0, 700.0f);
        }
        Tl_Text(1170.0f, cy, rating, 30.0f, TL_WHITE, st, 2, 0.0f);
    }
}

/* The pages laid out as the templates (the others keep their own, under the templates' header, box and prompts). */
static s32 Tl_Laid(void) {
    switch (sTb->mode) {
    case TB_HUB:
    case TB_QUICK:
    case TB_WAIT:
    case TB_ROOM:
    case TB_JOIN:
    case TB_CROSS:
    case TB_RANKED:
    case TB_RKWAIT:
    case TB_BOARD:
        return 1;
    default:
        return 0;
    }
}

static void Tl_Page(void) {
    switch (sTb->mode) {
    case TB_HUB:
        Tl_Hub();
        break;
    case TB_QUICK:
        Tl_Quick();
        break;
    case TB_WAIT:
        Tl_Wait();
        break;
    case TB_ROOM:
        Tl_Room();
        break;
    case TB_JOIN:
        Tl_Join();
        break;
    case TB_CROSS:
        Tl_Cross();
        break;
    case TB_RANKED:
        Tl_Ranked();
        break;
    case TB_RKWAIT:
        Tl_RankedWait();
        break;
    case TB_BOARD:
        Tl_Board();
        break;
    default:
        break;
    }
}

/* a finger on a page laid out as its template: 1 taken */
static s32 Tl_Touch(f32 x, f32 y) {
    s32 row;

    switch (sTb->mode) {
    case TB_HUB:
        if ((row = Tl_HubAt(x, y)) >= 0) {
            sTb->hubCur = sTbHubOrder[row];
            gPad[0].gamePressed |= PADG_CROSS;
        }
        return 1;
    case TB_QUICK:
        Tl_QuickTouch(x, y);
        return 1;
    case TB_ROOM:
        Tl_RoomTouch(x, y);
        return 1;
    case TB_JOIN:
        Tl_JoinTouch(x, y);
        return 1;
    case TB_CROSS:
        Tl_CrossTouch(x, y);
        return 1;
    case TB_RANKED:
        Tl_RankedTouch(x, y);
        return 1;
    default:
        return 0;
    }
}

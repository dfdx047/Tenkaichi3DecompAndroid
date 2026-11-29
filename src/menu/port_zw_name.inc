/* Z Warriors' name screen as the approved template (mods-zwarriors/previa_nome.py, 2026-11-29): the warrior's card
   with the name as it is typed, the keyboard in its panel, the four actions, and Shin (his animated picture, the
   animated backdrop is the screen's own) talking in a balloon in King Kai's place. Included by port_zw.c after the
   touch screens' kit (Zt_*). Positions are the template's pixels at 2400 x 1080 (its 2000 x 900 times 1.2).
   (No characters outside ASCII in this file: the ptr32 step breaks on them. Use \ octal escapes.) */
#define KN_KX(c) (84.0f + (f32)(c) * 134.4f)  /* a key's left edge */
#define KN_KY(r) (497.0f + (f32)(r) * 96.0f)  /* its top */
#define KN_KW 120.0f
#define KN_KH 82.0f
#define KN_ACT_Y0 893.0f
#define KN_ACT_Y1 972.0f
static const f32 kKnActX[KB_ACTS][2] = {{84.0f, 480.0f}, {506.0f, 830.0f}, {857.0f, 1037.0f}, {1063.0f, 1423.0f}};
#define KN_TAB_Y0 218.0f
#define KN_TAB_Y1 274.0f
static const f32 kKnTabX[2][2] = {{310.0f, 530.0f}, {550.0f, 770.0f}};
enum { KN_FOOT_TYPE, KN_FOOT_DEL, KN_FOOT_CASE, KN_FOOT_TAB, KN_FOOT_OK, KN_FOOT_BACK, KN_FEET };
static s32 sKnIme; /* the phone's keyboard asked for (closed again whenever the screen opens) */
static f32 sKnFoot[KN_FEET][2]; /* where each of the foot's prompts was drawn (template pixels), for a finger */

static char *Kn_L(char *pt, char *en, char *es) {
    extern int Port_TagLang(void);
    s32 l = Port_TagLang();

    return l == 1 ? pt : l == 2 ? es : en;
}

static void Kn_Text(f32 x, f32 y, char *s, f32 size, f32 width, u32 fill, u32 line, s32 align, s32 alpha) {
    Mx_TextC(ZT_X(x), ZT_Y(y), s, ZT_CAP(size), width > 0.0f ? ZT_X(width) : 0.0f, fill, fill, line, align, alpha);
}

/* Shin's line for the screen (a note of the editor's goes first). */
static char *Kn_Line(void) {
    if (sZw->noteT > 0) {
        return sZw->note;
    }
    if (sZw->nameWhich == 9) {
        return Kn_L("Conte aos outros guerreiros quem voc\303\252 \303\251. Eles v\303\243o ler isto na Oficina!",
                    "Tell the other warriors who you are. They will read this in the Workshop!",
                    "\302\241Cuenta a los dem\303\241s guerreros qui\303\251n eres! Lo leer\303\241n en el Taller.");
    }
    if (sZw->nameWhich >= 2) {
        return Kn_L("D\303\252 um nome \303\240 sua t\303\251cnica e grite bem alto! (Vazio: o nome original.)",
                    "Name your technique and shout it loud! (Empty: its own name.)",
                    "\302\241Ponle nombre a tu t\303\251cnica y gr\303\255talo fuerte! (Vac\303\255o: su nombre original.)");
    }
    if (sZw->nameWhich == 1) {
        return Kn_L("Um t\303\255tulo conta a sua hist\303\263ria antes mesmo da luta come\303\247ar!",
                    "A title tells your story before the fight even begins!",
                    "\302\241Un t\303\255tulo cuenta tu historia antes de que empiece el combate!");
    }
    return Kn_L("Um nome forte desperta um poder ainda maior. Escolha com sabedoria!",
                "A strong name awakens an even greater power. Choose wisely!",
                "Un nombre fuerte despierta un poder a\303\272n mayor. \302\241Elige con sabidur\303\255a!");
}

static void Kb_DrawNew(void) {
    s32 i, n = Ps_Len(sZw->text), max = sZw->nameWhich == 9 ? 150 : 30;
    f32 in = Zw_In(sZw->modeT, 14);
    char shown[180], line[40];
    char *sub = NULL;
    u32 white = ZT_WHITE, ink = ZT_INK, purple = ZT_C(110, 80, 210), lav = ZT_C(200, 190, 255);

    if (sZw->modeT == 0) {
        sKnIme = 0;
    }
    /* the heading */
    Zw_Title(sZw->nameWhich == 9 ? "WORKSHOP BIO" : sZw->nameWhich >= 2 ? "TECHNIQUE NAME" : sZw->nameWhich ? "WARRIOR TITLE" : "WARRIOR NAME");
    Kn_Text(258.0f, 142.0f, sZw->nameWhich >= 2 ? Kn_L("Como a sua t\303\251cnica vai ser chamada?", "What will your technique be called?", "\302\277C\303\263mo se llamar\303\241 tu t\303\251cnica?")
                                               : Kn_L("Como o seu guerreiro vai ser chamado?", "What will your warrior be called?", "\302\277C\303\263mo se llamar\303\241 tu guerrero?"),
            34.0f, 820.0f, white, ZT_C(24, 30, 78), 0, (s32)(128.0f * in));
    /* the warrior's card: the name as it is typed */
    {
        f32 dx = -60.0f * (1.0f - in);

        Mx_Box(ZW_N_CARD, ZT_X(48.0f + dx), ZT_Y(192.0f), ZT_X(1368.0f + dx), ZT_Y(449.0f), ZT_S(40.0f), (s32)(128.0f * in));
        Mx_Disc(ZT_X(176.0f + dx), ZT_Y(320.0f), ZT_S(184.0f), Mx_Rgba(255, 210, 70, 0x80), Mx_Rgba(240, 160, 30, 0x80));
        Mx_Disc(ZT_X(176.0f + dx), ZT_Y(320.0f), ZT_S(158.0f), Mx_Rgba(96, 70, 170, 0x80), Mx_Rgba(60, 40, 120, 0x80));
        line[0] = n > 0 ? sZw->text[0] : '?';
        line[1] = 0;
        if (line[0] >= 'a' && line[0] <= 'z') {
            line[0] -= 0x20;
        }
        Kn_Text(176.0f + dx, 322.0f, line, 100.0f, 0.0f, ZT_C(255, 232, 140), ZT_C(60, 30, 10), 1, 0x80);
        if (sZw->nameWhich < 2) {
            for (i = 0; i < 2; i++) {
                s32 on = i == sZw->nameWhich;

                Mx_Bar(on ? ZW_PILL : ZW_T_GREY, ZT_X(kKnTabX[i][0] + dx), ZT_Y(KN_TAB_Y0), ZT_X(kKnTabX[i][1] + dx), ZT_Y(KN_TAB_Y1), on ? 0x80 : 0x58);
                Kn_Text((kKnTabX[i][0] + kKnTabX[i][1]) * 0.5f + dx, (KN_TAB_Y0 + KN_TAB_Y1) * 0.5f, i ? Kn_L("T\303\215TULO", "TITLE", "T\303\215TULO") : Kn_L("NOME", "NAME", "NOMBRE"),
                        29.0f, 200.0f, on ? ink : ZT_C(220, 226, 255), on ? ZT_C(255, 240, 200) : ink, 1, 0x80);
            }
            sub = sZw->nameWhich ? sZw->w.name : sZw->w.title;
        } else {
            Mx_Bar(ZW_PILL, ZT_X(kKnTabX[0][0] + dx), ZT_Y(KN_TAB_Y0), ZT_X(kKnTabX[1][1] + dx), ZT_Y(KN_TAB_Y1), 0x80);
            Kn_Text((kKnTabX[0][0] + kKnTabX[1][1]) * 0.5f + dx, (KN_TAB_Y0 + KN_TAB_Y1) * 0.5f,
                    sZw->nameWhich == 9 ? Kn_L("BIOGRAFIA", "BIO", "BIOGRAF\303\215A") : Kn_L("T\303\211CNICA", "TECHNIQUE", "T\303\211CNICA"), 29.0f, 420.0f, ink, ZT_C(255, 240, 200), 1, 0x80);
        }
        if (n > 44) { /* (a long bio: its end, where it is being written) */
            sprintf(shown, "...%s%s", sZw->text + n - 44, (sZw->frames / 20) & 1 ? "_" : " ");
        } else {
            sprintf(shown, "%s%s", sZw->text, (sZw->frames / 20) & 1 ? "_" : " ");
        }
        Kn_Text(314.0f + dx, 336.0f, shown, sZw->nameWhich == 9 ? 52.0f : 91.0f, 1010.0f, white, ZT_C(10, 14, 50), 0, 0x80);
        if (sub != NULL && sub[0] != 0) {
            Kn_Text(317.0f + dx, 408.0f, sub, 31.0f, 760.0f, lav, ZT_C(10, 14, 50), 0, 0x80);
        }
        sprintf(line, "%d/%d", n, max);
        Kn_Text(1330.0f + dx, 408.0f, line, 29.0f, 0.0f, ZT_C(200, 210, 255), ZT_C(10, 14, 50), 2, 0x80);
        Kn_Text(1330.0f + dx, 236.0f, Kn_L("Toque no nome: teclado do celular", "Touch the name: the phone's keyboard", "Toca el nombre: teclado del m\303\263vil"),
                22.0f, 520.0f, ZT_C(255, 214, 90), ZT_C(10, 14, 50), 2, 0x80);
    }
    /* the keyboard */
    Mx_Box(ZW_N_PANEL, ZT_X(48.0f), ZT_Y(475.0f), ZT_X(1464.0f), ZT_Y(979.0f), ZT_S(40.0f), (s32)(128.0f * in));
    for (i = 0; i < KB_KEYS; i++) {
        s32 lit = i == sZw->keyCur, r = i / KB_COLS, c = i % KB_COLS;
        f32 k = Zw_In(sZw->modeT - c - r * 2, 10);
        f32 grow = lit ? 6.0f + 3.0f * Zw_Beat(40) : 0.0f;
        f32 x0 = KN_KX(c) - grow, y0 = KN_KY(r) - grow + 30.0f * (1.0f - k), x1 = KN_KX(c) + KN_KW + grow, y1 = KN_KY(r) + KN_KH + grow + 30.0f * (1.0f - k);
        char s[2];

        if (k <= 0.01f) {
            continue;
        }
        if (lit) {
            Mx_Box(ZW_T_GLOW, ZT_X(x0 - 24.0f), ZT_Y(y0 - 20.0f), ZT_X(x1 + 24.0f), ZT_Y(y1 + 20.0f), ZT_S(40.0f), (s32)(100.0f * k));
        }
        Mx_Box(lit ? ZW_N_KEY_SEL : ZW_N_KEY, ZT_X(x0), ZT_Y(y0), ZT_X(x1), ZT_Y(y1), ZT_S(26.0f), (s32)(128.0f * k));
        s[0] = kKeys[sZw->keyPage][i];
        s[1] = 0;
        Kn_Text((x0 + x1) * 0.5f, (y0 + y1) * 0.5f + 2.0f, s, 48.0f, 0.0f, lit ? ink : white, lit ? ZT_C(255, 240, 200) : ZT_C(10, 14, 50), 1, (s32)(128.0f * k));
    }
    for (i = 0; i < KB_ACTS; i++) {
        static const s32 kArt[KB_ACTS] = {ZW_N_BLUE, ZW_N_RED, ZW_N_PURPLE, ZW_N_GREEN};
        s32 lit = KB_KEYS + i == sZw->keyCur;
        f32 k = Zw_In(sZw->modeT - 8 - i * 2, 10), grow = lit ? 6.0f + 3.0f * Zw_Beat(40) : 0.0f;
        f32 x0 = kKnActX[i][0] - grow, x1 = kKnActX[i][1] + grow, y0 = KN_ACT_Y0 - grow + 30.0f * (1.0f - k), y1 = KN_ACT_Y1 + grow + 30.0f * (1.0f - k);
        char *label = i == 0 ? Kn_L("ESPA\303\207O", "SPACE", "ESPACIO") : i == 1 ? Kn_L("APAGAR", "DELETE", "BORRAR") : i == 2 ? (sZw->keyPage ? "AB" : "Aa")
                                                                                                               : Kn_L("PRONTO", "DONE", "LISTO");

        if (k <= 0.01f) {
            continue;
        }
        if (lit) {
            Mx_Box(ZW_T_GLOW, ZT_X(x0 - 24.0f), ZT_Y(y0 - 20.0f), ZT_X(x1 + 24.0f), ZT_Y(y1 + 20.0f), ZT_S(40.0f), (s32)(100.0f * k));
        }
        Mx_Bar(kArt[i], ZT_X(x0), ZT_Y(y0), ZT_X(x1), ZT_Y(y1), (s32)(128.0f * k));
        if (lit) {
            Mx_Bar(ZW_T_RING, ZT_X(x0 - 6.0f), ZT_Y(y0 - 6.0f), ZT_X(x1 + 6.0f), ZT_Y(y1 + 6.0f), (s32)(128.0f * k));
        }
        Kn_Text((x0 + x1) * 0.5f, (y0 + y1) * 0.5f, label, 38.0f, x1 - x0 - 30.0f, white, ZT_C(10, 14, 50), 1, (s32)(128.0f * k));
    }
    /* Shin, and his balloon */
    {
        f32 sin_ = Zw_In(sZw->modeT - 4, 18), b = Zw_In(sZw->modeT - 14, 12);

        Mx_Fit(ZW_SHIN, ZT_X(2114.0f) + ZT_X(300.0f) * (1.0f - sin_), ZT_Y(562.0f) + ZT_S(6.0f) * Zw_Beat(110), ZT_S(840.0f), (s32)(128.0f * sin_));
        if (b > 0.01f) {
            static char last[200];
            static char wrapped[4][64];
            static s32 lines;
            char *say = Kn_Line();
            f32 cap = ZT_CAP(31.0f);
            s32 a = (s32)(128.0f * b);
            f32 grow = 20.0f * (1.0f - b);

            if (strcmp(say, last) != 0) {
                Ps_Copy(last, say, sizeof(last));
                lines = Mx_Wrap(say, cap, ZT_X(460.0f), wrapped, 4);
                if (lines < 1) {
                    lines = 1;
                    Ps_Copy(wrapped[0], say, 64);
                }
            }
            Mx_Box(ZW_N_BALLOON, ZT_X(1397.0f + grow), ZT_Y(187.0f + grow), ZT_X(1925.0f - grow), ZT_Y(437.0f - grow), ZT_S(64.0f), a);
            Mx_Pic(ZW_N_TAIL, ZT_X(1915.0f), ZT_Y(288.0f), ZT_X(2045.0f), ZT_Y(400.0f), a);
            Kn_Text(1440.0f, 234.0f, "SHIN", 38.0f, 0.0f, purple, white, 0, a);
            for (i = 0; i < lines && i < 4; i++) {
                f32 y = lines >= 4 ? 276.0f + (f32)i * 38.0f : 290.0f + (f32)i * 44.0f;

                Mx_TextC(ZT_X(1440.0f), ZT_Y(y), wrapped[i], lines >= 4 ? cap * 0.85f : cap, ZT_X(460.0f), ink, ink, white, 0, a);
            }
        }
    }
    /* the foot: the pad's buttons */
    {
        static const s32 kKind[KN_FEET] = {0, 1, 6, 14, 7, 2};
        f32 x = 96.0f;
        u32 lav2 = ZT_C(235, 236, 255);

        Mx_Bar(ZW_T_NAVY, ZT_X(48.0f), ZT_Y(991.0f), ZT_X(1920.0f), ZT_Y(1068.0f), 0x70);
        for (i = 0; i < KN_FEET; i++) {
            char *label = i == KN_FOOT_TYPE ? Kn_L("Escrever", "Type", "Escribir") : i == KN_FOOT_DEL ? Kn_L("Apagar", "Delete", "Borrar")
                        : i == KN_FOOT_CASE ? "Aa" : i == KN_FOOT_TAB ? Kn_L("Nome / T\303\255tulo", "Name / title", "Nombre / t\303\255tulo")
                        : i == KN_FOOT_OK ? Kn_L("Pronto", "Done", "Listo") : Kn_L("Cancelar", "Cancel", "Cancelar");
            f32 bw;

            if (i == KN_FOOT_TAB && sZw->nameWhich >= 2) {
                sKnFoot[i][0] = sKnFoot[i][1] = -1.0f;
                continue;
            }
            bw = Mx_ButtonW(kKind[i], ZT_S(44.0f)) / (MX_W / 2400.0f);
            sKnFoot[i][0] = x - 10.0f;
            Mx_Button(kKind[i], ZT_X(x), ZT_Y(1030.0f), ZT_S(44.0f));
            x += bw + 14.0f;
            Kn_Text(x, 1030.0f, label, 32.0f, 0.0f, lav2, ZT_C(10, 14, 50), 0, 0x80);
            x += Mx_TextW(label, ZT_CAP(32.0f)) / (MX_W / 2400.0f) + 52.0f;
            sKnFoot[i][1] = x - 30.0f;
        }
    }
}

/* A finger on the name screen (template pixels): a key or an action is pressed, a tab chosen, a prompt of the foot
   done. */
static void Kb_Tap(f32 x, f32 y) {
    s32 r, c, i;
    extern void Port_TextKeyboard(int on); /* port/src/gs/gs_gpu.c */

    if (x >= 290.0f && x <= 1368.0f && y >= 290.0f && y <= 449.0f) { /* the name: the phone's own keyboard, open or closed */
        sKnIme = !sKnIme;
        Port_TextKeyboard(sKnIme);
        Snd_PlaySe(1, 0);
        return;
    }

    for (r = 0; r < KB_KEYS / KB_COLS; r++) {
        for (c = 0; c < KB_COLS; c++) {
            if (x >= KN_KX(c) - 6.0f && x <= KN_KX(c) + KN_KW + 6.0f && y >= KN_KY(r) - 6.0f && y <= KN_KY(r) + KN_KH + 6.0f) {
                sZw->keyCur = r * KB_COLS + c;
                Kb_Press(sZw->keyCur);
                return;
            }
        }
    }
    for (i = 0; i < KB_ACTS; i++) {
        if (x >= kKnActX[i][0] && x <= kKnActX[i][1] && y >= KN_ACT_Y0 - 6.0f && y <= KN_ACT_Y1 + 6.0f) {
            sZw->keyCur = KB_KEYS + i;
            Kb_Press(sZw->keyCur);
            return;
        }
    }
    if (sZw->nameWhich < 2 && y >= KN_TAB_Y0 - 8.0f && y <= KN_TAB_Y1 + 8.0f) {
        for (i = 0; i < 2; i++) {
            if (x >= kKnTabX[i][0] && x <= kKnTabX[i][1] && i != sZw->nameWhich) {
                Kb_Switch();
                return;
            }
        }
    }
    if (y >= 985.0f) {
        for (i = 0; i < KN_FEET; i++) {
            if (x >= sKnFoot[i][0] && x <= sKnFoot[i][1]) {
                switch (i) {
                case KN_FOOT_TYPE: Kb_Press(sZw->keyCur); break;
                case KN_FOOT_DEL: Kb_Press(KB_KEYS + 1); break;
                case KN_FOOT_CASE: Kb_Press(KB_KEYS + 2); break;
                case KN_FOOT_TAB: Kb_Switch(); break;
                case KN_FOOT_OK: Kb_Done(); break;
                case KN_FOOT_BACK: Kb_Back(); Snd_PlaySe(1, 2); break;
                }
                return;
            }
        }
    }
}

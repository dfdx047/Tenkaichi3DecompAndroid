/* Tenkaichi Budokai Online: its pictures, drawn by the renderer at their own resolution. Each is tbo/ui/<name>.png
   next to the program; the game asks for one by its number (src/menu/port_tbo.c), the renderer reads and keeps it
   (port/src/gs/gs_draw.c, tbo_texture). Plain C, no other headers: both sides include it. The pictures are made by
   port/build/ml/tbo_assets.py from the Flow art in online_design/elements. */
#ifndef TBO_ART_H
#define TBO_ART_H

#define TBO_BASE_ART_LIST(X) \
    X(TBO_BG, "bg")                         /* the tournament grounds, 16:9 */ \
    X(TBO_CREST, "crest")                   /* the tournament's crest */ \
    X(TBO_HOSTS_MIC_WAVE, "hosts_mic_wave") /* Goten and Trunks, one picture per pose */ \
    X(TBO_HOSTS_BINOCULARS, "hosts_binoculars") \
    X(TBO_HOSTS_ARMS_CROSSED, "hosts_arms_crossed") \
    X(TBO_HOSTS_PUZZLED, "hosts_puzzled") \
    X(TBO_HOSTS_CHEER, "hosts_cheer") \
    X(TBO_HOSTS_THUMBS_UP, "hosts_thumbs_up") \
    X(TBO_KIT_SEL, "kit_sel")               /* the interface pieces: the chosen bar, */ \
    X(TBO_KIT_BAR, "kit_bar")               /* a bar, */ \
    X(TBO_KIT_DIALOG, "kit_dialog")         /* the hosts' box, */ \
    X(TBO_KIT_WINDOW, "kit_window")         /* a window, */ \
    X(TBO_KIT_GOLD, "kit_gold")             /* the gold capsule, */ \
    X(TBO_KIT_STEEL, "kit_steel")           /* the steel capsule */ \
    X(TBO_BTN_CROSS, "btn_cross")           /* the pad's buttons, in the order of the prompts' kinds */ \
    X(TBO_BTN_SQUARE, "btn_square") \
    X(TBO_BTN_TRIANGLE, "btn_triangle") \
    X(TBO_BTN_LEFTRIGHT, "btn_leftright") \
    X(TBO_BTN_CIRCLE, "btn_circle") \
    X(TBO_BTN_START, "btn_start") \
    X(TBO_TAG_HUD_PREVIEW, "tag_hud_preview") \
    X(TBO_TAG_HUD_FACES, "tag_hud_faces") \
    X(TBO_KIT_BAR_COMPACT, "kit_bar_compact") \
    X(TBO_KIT_SEL_COMPACT, "kit_sel_compact") \
    X(TBO_RADAR, "radar")                   /* the Dragon Radar of the search: its frames, 11 a row (src/menu/port_tbo.c Tb_Radar) */ \
    X(TBO_TAG_ART, "tag_team_art") \
    X(TBO_TAG_ICON, "tag_team_icon") \
    X(TBO_TAG_LOGO, "tag_team_logo") \
    X(TBO_TAG_BUTTONS_EN, "tag_team_buttons_en") \
    X(TBO_TAG_BUTTONS_ES, "tag_team_buttons_es") \
    X(TBO_TAG_BUTTONS_PT, "tag_team_buttons_pt") \
    X(TBO_TAG_LOGO_OFF, "tag_team_logo") \
    X(TBO_DISCORD, "discord") \
    X(TBO_BTN_XBOX_A, "btn_xbox_a") \
    X(TBO_BTN_XBOX_B, "btn_xbox_b") \
    X(TBO_BTN_XBOX_X, "btn_xbox_x") \
    X(TBO_BTN_XBOX_Y, "btn_xbox_y") \
    X(TBO_BTN_XBOX_MENU, "btn_xbox_menu") \
    X(TBO_BTN_XBOX_LB, "btn_xbox_lb") \
    X(TBO_BTN_XBOX_LT, "btn_xbox_lt") \
    X(TBO_BTN_XBOX_LS, "btn_xbox_ls") \
    X(TBO_BTN_XBOX_RB, "btn_xbox_rb") \
    X(TBO_BTN_XBOX_RT, "btn_xbox_rt") \
    X(TBO_BTN_XBOX_RS, "btn_xbox_rs") \
    X(TBO_DIOS_CLIPS, "dios_tube_clips") \
    X(TBO_DIOS_CRT, "dios_tube_crt") \
    X(TBO_DIOS_STUDIO, "dios_tube_studio") \
    X(TBO_DIOS_BADGES, "dios_tube_badges") \
    X(TBO_FUKKATSU_TITLE, "fukkatsu_title") \
    X(TBO_FUKKATSU_BEERUS, "fukkatsu_beerus") \
    X(TBO_FUKKATSU_VEGETA, "fukkatsu_vegeta") \
    X(TBO_FUKKATSU_FRIEZA, "fukkatsu_frieza") \
    X(TBO_FUKKATSU_GOKU, "fukkatsu_goku")

#define TBO_ZW_ART_LIST(X) \
    X(MM_BG, "mm_bg")               /* the Mod Manager's pictures (src/menu/port_mmkit.c), in mm_sizes.h's order */ \
    X(MM_BAR, "mm_bar") \
    X(MM_BAR_SEL, "mm_bar_sel") \
    X(MM_TAB, "mm_tab") \
    X(MM_TAB_SEL, "mm_tab_sel") \
    X(MM_BAR_GREY, "mm_bar_grey") \
    X(MM_NAVBAR, "mm_navbar") \
    X(MM_FIELD, "mm_field") \
    X(MM_KEY, "mm_key") \
    X(MM_WINDOW_DARK, "mm_window_dark") \
    X(MM_CARD, "mm_card") \
    X(MM_WINDOW, "mm_window") \
    X(MM_EMBLEM, "mm_emblem") \
    X(MM_PLATFORM, "mm_platform") \
    X(MM_FOLDER, "mm_folder") \
    X(MM_FOLDER_MOD, "mm_folder_mod") \
    X(MM_FOLDER_BATCH, "mm_folder_batch") \
    X(MM_ZIP, "mm_zip") \
    X(MM_KEYCAP, "mm_keycap") \
    X(MM_KEYCAP_SEL, "mm_keycap_sel") \
    X(MM_CELL, "mm_cell") \
    X(MM_UP, "mm_up") \
    X(MM_DOWN, "mm_down") \
    X(MM_LEFT, "mm_left") \
    X(MM_RIGHT, "mm_right") \
    X(MM_BALL, "mm_ball") \
    X(MM_LOCK, "mm_lock") \
    X(MM_PIP, "mm_pip") \
    X(MM_PIP_OFF, "mm_pip_off") \
    X(MM_BG_DUSK, "mm_bg_dusk")     /* the character select's mod grid */ \
    X(RB_BG, "rb_bg")  /* the Raging Blast style select (src/menu/port_rbsel.c), in rb_sizes.h's order */ \
    X(RB_CAPSULE, "rb_capsule") \
    X(RB_CELL, "rb_cell") \
    X(RB_CELL_BACK, "rb_cell_back") \
    X(RB_CURSOR_1P, "rb_cursor_1p") \
    X(RB_CURSOR_2P, "rb_cursor_2p") \
    X(RB_BAR_BLUE, "rb_bar_blue") \
    X(RB_BAR_RED, "rb_bar_red") \
    X(RB_PANEL, "rb_panel") \
    X(RB_TAB, "rb_tab") \
    X(RB_PILL, "rb_pill") \
    X(RB_PILL_SEL, "rb_pill_sel") \
    X(RB_SLOT, "rb_slot") \
    X(RB_COIN, "rb_coin") \
    X(RB_COIN_SEL, "rb_coin_sel") \
    X(RB_UP, "rb_up") \
    X(RB_DOWN, "rb_down") \
    X(RB_FRAME, "rb_frame") \
    X(ZW_BG, "zw_bg")  /* Z Warriors (src/menu/port_zw.c), in zw_sizes.h's order */ \
    X(ZW_KK_THUMB, "zw_kk_thumb") \
    X(ZW_KK_THINK, "zw_kk_think") \
    X(ZW_KK_LAUGH, "zw_kk_laugh") \
    X(ZW_KK_POINT, "zw_kk_point") \
    X(ZW_EMBLEM, "zw_emblem") \
    X(ZW_PLATFORM, "zw_platform") \
    X(ZW_PORTRAIT, "zw_portrait") \
    X(ZW_HALO, "zw_halo") \
    X(ZW_BAR, "zw_bar") \
    X(ZW_BAR_SEL, "zw_bar_sel") \
    X(ZW_WINDOW, "zw_window") \
    X(ZW_DIALOG, "zw_dialog") \
    X(ZW_PILL, "zw_pill") \
    X(ZW_PILL_STEEL, "zw_pill_steel") \
    X(ZW_FIELD, "zw_field") \
    X(ZW_RING, "zw_ring") \
    X(ZW_RING_SEL, "zw_ring_sel") \
    X(ZW_KEY, "zw_key") \
    X(ZW_KEY_SEL, "zw_key_sel") \
    X(ZW_SECTION, "zw_section") \
    X(ZW_UP, "zw_up") \
    X(ZW_DOWN, "zw_down") \
    X(ZW_PORTRAITS_0, "zw_portraits_0") \
    X(ZW_PORTRAITS_1, "zw_portraits_1") \
    X(ZW_PORTRAITS_2, "zw_portraits_2") \
    X(ZW_PORTRAITS_3, "zw_portraits_3") \
    X(ZW_BT3_PORTRAITS_0, "zw_bt3_portraits_0") \
    X(ZW_BT3_PORTRAITS_1, "zw_bt3_portraits_1") \
    X(ZW_BT3_PORTRAITS_2, "zw_bt3_portraits_2") \
    X(TBO_RANK_CARDS, "ranked_cards") \
    X(TBO_ONLINE_ARENA, "online_arena") \
    X(TBO_ONLINE_DAISHINKAN, "online_daishinkan")

/* Dragon Rage's own pictures (its redesigned screens), numbered after Z Warriors' so the ids above keep their places. */
#define TBO_DR_ART_LIST(X) \
    X(TBO_TM_NAME, "tm_name")               /* the player's name plate at the top, */ \
    X(TBO_TM_KEY, "tm_key")                 /* a key of the keypads, */ \
    X(TBO_TM_KEY_ON, "tm_key_on")           /* the key under the cursor, */ \
    X(TBO_TD_WIN, "td_win") /* the redesigned screens' pieces (port/tools/tbo_redesign.py) */ \
    X(TBO_TD_TAB, "td_tab") \
    X(TBO_TD_OPT, "td_opt") \
    X(TBO_TD_OPT_ON, "td_opt_on") \
    X(TBO_TD_KEY, "td_key") \
    X(TBO_TD_KEY_ON, "td_key_on") \
    X(TBO_TD_CHIP, "td_chip") \
    X(TBO_TD_CHIP_ON, "td_chip_on") \
    X(TBO_TD_VAL, "td_val") \
    X(TBO_TD_VAL_ON, "td_val_on") \
    X(TBO_TD_BTN, "td_btn") \
    X(TBO_TD_BOX, "td_box") \
    X(TBO_TD_PLATE, "td_plate") \
    X(TBO_TD_BAND, "td_band") \
    X(TBO_TD_CAPS, "td_caps") \
    X(TBO_TD_VIGNETTE, "td_vignette") \
    X(TBO_STORM_BOLT, "storm_bolt") /* four lightning bolts side by side, 256 x 1024 each (our own drawing): the full power storm (stg_c.c) */ \
    X(TBO_FLAGS, "flags")           /* the countries' flags, Profile and Global Top (port/tools/tbo_flags.py, include/menu/tbo_flags.h) */ \
    X(TBO_CS_PANEL, "cs_panel")     /* BT4's new character select, its pieces (port/tools/cs_select_art.py): a panel, */ \
    X(TBO_CS_LIT, "cs_lit")         /* the chosen one, */ \
    X(TBO_CS_PLAIN, "cs_plain")     /* a plain row, */ \
    X(TBO_CS_CARD, "cs_card")       /* a card, */ \
    X(TBO_CS_PILL, "cs_pill")       /* a button's pill, */ \
    X(TBO_CS_PILL_ON, "cs_pill_on") /* and lit */ \
    X(TBO_HUB_BG, "hub_bg")         /* the Online main screen's new look (port/tools/tbo_hub_art.py): the meadow, */ \
    X(TBO_HUB_ROW, "hub_row")       /* a mode's row of navy glass, */ \
    X(TBO_HUB_ROW_ON, "hub_row_on") /* the chosen one's gold plate, */ \
    X(TBO_HUB_ICONS, "hub_icons")   /* the modes' badges (unlit, lit), */ \
    X(TBO_HUB_LOGO, "hub_logo")     /* the BT4 ONLINE seal, */ \
    X(TBO_HUB_CHIP, "hub_chip")     /* a chip of facts, */ \
    X(TBO_TRUNKS, "trunks")         /* and Trunks (his film trunks.mpg, colours above and how solid below: gs_draw.c) */ \
    X(TBO_HUB_PAGE, "hub_page")     /* the inner pages' backdrop: the meadow dimmed (port/tools/tbo_kit_template.py) */ \
    X(TBO_TD_WIN_GOLD, "td_win_gold") /* the inner pages' pieces (port/tools/tbo_page_art.py): a window with a gold edge, */ \
    X(TBO_TD_CARD_ON, "td_card_on") /* the chosen card, */ \
    X(TBO_TD_CELL, "td_cell")       /* a light cell, */ \
    X(TBO_TD_TILE, "td_tile")       /* a room code's letter */ \
    X(TBO_CS_FRAME, "cs_frame")     /* the select's portrait edge, */ \
    X(TBO_CS_FRAME_SEL, "cs_frame_sel") /* the chosen one's, */ \
    X(TBO_CS_STAR_ON, "cs_star_on") /* its stars, */ \
    X(TBO_CS_STAR_OFF, "cs_star_off") /* and unlit */

/* The game and renderer exchange these IDs in GS packets. Appending PNGs
   must not renumber the IDs used by existing menu objects. */
#define TBO_MAIN_ONLINE_OFF 60
#define TBO_MAIN_ONLINE_ON 61
#define TBO_MAIN_TAG_OFF 62
#define TBO_MAIN_TAG_ON 63
#define TBO_TAG_MOVIE 64
#define TBO_MAIN_TAG_EMBLEM 65
#define TBO_DIOS_GIF 66

#define TBO_ART_LIST(X) TBO_BASE_ART_LIST(X) TBO_ZW_ART_LIST(X) TBO_DR_ART_LIST(X)
#define TBO_ART_ENUM(id, name) id,
enum { TBO_BASE_ART_LIST(TBO_ART_ENUM) TBO_BASE_ART_COUNT };
enum { TBO_ZW_ART_START = 79, TBO_ZW_ART_LIST(TBO_ART_ENUM) TBO_DR_ART_LIST(TBO_ART_ENUM) TBO_ART_COUNT };
#undef TBO_ART_ENUM
typedef char TboArtIdsMustNotOverlapMainMenu[(TBO_BASE_ART_COUNT <= TBO_MAIN_ONLINE_OFF &&
                                             TBO_ZW_ART_START >= TBO_DIOS_GIF) ? 1 : -1];

/* The texture format that marks a draw as one of these pictures (a reserved PSM value the GS has no format for and
   the game never uses); the picture's number is in the palette address (CBP), the size given is 1024 x 1024 so
   that UVs 0..1024 cover the whole picture whatever its own size. */
#define TBO_PSM 0x05
#define TBO_TEX0(picture) (1ULL | (1ULL << 14) | ((unsigned long long)TBO_PSM << 20) | (10ULL << 26) | \
                          (10ULL << 30) | (1ULL << 34) | ((unsigned long long)(picture) << 37))

/* The lines of letters (port/src/gs/tbo_text.c) are drawn the same way: numbers TBO_TEXT_BASE and on, one per line
   the screens write, the picture made from a TrueType font of the font list. */
#define TBO_TEXT_BASE 0x100
#define TBO_TEXT_SLOTS 256
/* The last place is not a line: a picture the game made (PortTbo_SetPicture: Z Warriors' texture painting), drawn as
   one picture instead of a rectangle a pixel */
#define TBO_PICTURE (TBO_TEXT_BASE + TBO_TEXT_SLOTS - 1)
int PortTbo_SetPicture(const unsigned int *rgba, int w, int h); /* RGBA, the GS's alpha (0x80 opaque); 1 kept */

/* Native artwork for the first-run language selector, decoded from the player's EU disc. */
#define TBO_LANG_BG 0x200
#define TBO_LANG_ARROW_LEFT 0x201
#define TBO_LANG_ARROW_RIGHT 0x202
#define TBO_MAIN_ZW_OFF 0x203
#define TBO_MAIN_ZW_ON 0x204
#define TBO_BAN_ART 0x230
#define TBO_RANKED_BALL_BASE 0x220 /* empty, then one through seven stars */

/* The Profile's avatar (Android): the large portrait of the player's most used character, the character select's own
   (256 x 512; gs/gs_draw.c reads it when the character changes, Port_TboFavWant / Port_TboFavFace). */
#define TBO_FAV_PORTRAIT 0x210

/* BT4's large portraits cut round the face (port/src/gs/bt4_face.inc): TBO_FACE_BASE + fighter, 136 x 176. */
#define TBO_FACE_BASE 0x1000

/* The cartoon smoke across the way to the battle (the user's film of 28/11, its frames: port/tbo/ui/smoke/NN.png,
   white and gray on clear). */
#define TBO_SMOKE_BASE 0x1200
#define TBO_SMOKE_FRAMES 48
void Port_TboFavWant(int chara);               /* the character whose portrait the picture is to be (-1: none) */
int Port_TboFavFace(int chara, float face[3]); /* 1 when the picture is that character's: its face point and head size */

#endif

/*
 * The fight panels (gs/ui.cpp): the side bars of a 4:3 fight in a wide window show each side's fighter, its team and
 * its gauges. This file reads them once per blank on the game's thread (Port_VBlank, plat_stub.c) into a copy the
 * render thread takes (PortPanels_Read).
 *
 * It only reads: nothing here writes the game's memory or draws a random number, so the game runs the same with it
 * on or off and an online session stays in step. Blanks being run again after a rollback are skipped. Its own
 * variables are not game state.
 *
 * The fighter is read at its offsets (include/battle/btl_char_member.h: BtlMemberChr, BtlMember, BtlMemberGauge);
 * the port's files do not include the game's headers.
 */
#include <stddef.h>
#include <stdint.h>
#include <stdio.h>
#include <string.h>

#include "gs/fight_panels.h"
#include "gs/mods.h"
#include "gs/tag_hud.h"
#include "port_addr.h" /* (Port_Ptr: a game address as a pointer) */

#if (defined(__x86_64__) || defined(__aarch64__)) && defined(__clang__)
#undef __ptr32 /* the Windows headers of mingw define these two away */
#undef __uptr
#define GAME_PTR *__ptr32 __uptr
#else
#define GAME_PTR *
#endif

extern int gPortResim; /* gs/state.c: blanks being run again */
extern int gsSkipFrame;

/* The native overlay may reuse these slots outside the battle scene. */
extern void GAME_PTR gBtlChars;
extern void GAME_PTR gBtlSeq;
typedef struct {
    char unk0[0x30];
    uint32_t flags; /* 0x30: HUD_SHOW_* */
} FpHud;
extern FpHud GAME_PTR gHud; /* include/battle/hud_a.h; read only while this battle's roster and sequence are there */
#define HUD_SHOW_GAUGES 0x01

extern void GAME_PTR BtlChar_FindBySide(int side);
extern int BtlCharApi_GetChara(int objId);
extern int BtlChar_TestFlag(void GAME_PTR chr, unsigned n);
#define CHR_POWERED_UP 6

extern int Port_FilePath(int ptid, int flid, const char *fname, char *out, int size); /* plat_file.c */
#define FACE_FILE 0x71C /* BT4: TS_FACE_FILE / UB_FACE_FILE, the character select's portraits */
#define CHARA_MAX 0x100 /* BT4 includes forms beyond BT3's 161 base character ids */

/* include/battle/btl_char_member.h: BtlMemberChr */
#define CHR_ACTIVE 0x994
#define CHR_MEMBER_COUNT 0x998
#define CHR_SWITCH_TARGET 0x9A0
#define CHR_MEMBERS 0x9A4
#define MEMBER_SIZE 0xA4
#define MEMBER_CHARA 0x00
#define MEMBER_COSTUME 0x04
#define MEMBER_PRESENT 0x08
#define MEMBER_GAUGE 0x40 /* hp, hpMax, unk8, ki, kiMax, blast, blastMax, maxPower */
#define CHR_COMBO 0xD40   /* damage, hits, timer: the combo landing on this fighter */

/* The moves (HUD mods): include/battle/btl_tech_b.h. Read only: the cost readers and the action / input queries
   only read the fighter; the names are read here from the fighter's own name list (battle object + 0xBC, what
   HudPrompt_DrawNames gives BtlMenu_SetScript2; entry n of it is technique slot n, as BtlCtrl_GetTechPromptPad1's
   index), parsed as BtlText_FindEntry does but without its shared state (the menu's script pointer). */
extern int BtlAct_GetCurrent(void GAME_PTR chr);
extern int BtlAnim_GetId(void GAME_PTR chr);
extern int BtlInput_IsHeld(void GAME_PTR chr, unsigned mask);
extern int BattleSide_IsCpu(int side); /* (a side's control word: 2 the computer; read only) */
extern int BtlSuper_GetKiCost(void GAME_PTR chr, int slot);
extern int BtlSkill_GetBlastCost(void GAME_PTR chr, int slot);
extern void GAME_PTR BtlChar_GetObj(void GAME_PTR chr);
#define BTLB_CHARGE 0x200
#define OBJ_NAMES 0xBC

/* The name of entry n of a name list (u16 text: lines "xx[&NNN]*...name" after a first character): UTF-8 */
static void entry_name(const uint16_t *p, int n, char *out, int size) {
    int k = 0;
    out[0] = '\0';
    if (p == NULL) {
        return;
    }
    p += 1;
    while (*p != 0) {
        const uint16_t *line;
        p += 2;
        if (p[-1] == 0 || p[-2] == 0) {
            return;
        }
        if (p[0] == '&') {
            p += 4; /* (an unlock condition: the entry counts whatever it says) */
        }
        if (p[0] == '@') {
            return;
        }
        if (p[0] == '*') {
            if (n <= 0) {
                int i;
                for (i = 0; i < 4 && p[i] != 0; i++) {
                }
                for (line = p + i; *line != 0 && *line != 10 && *line != 13 && k < size - 4; line++) {
                    unsigned c = *line;
                    if (c < 0x80) {
                        out[k++] = (char)c;
                    } else if (c < 0x800) {
                        out[k++] = (char)(0xC0 | (c >> 6));
                        out[k++] = (char)(0x80 | (c & 0x3F));
                    } else {
                        out[k++] = (char)(0xE0 | (c >> 12));
                        out[k++] = (char)(0x80 | ((c >> 6) & 0x3F));
                        out[k++] = (char)(0x80 | (c & 0x3F));
                    }
                }
                while (k > 0 && out[k - 1] == ' ') {
                    k--;
                }
                out[k] = '\0';
                return;
            }
            n--;
        }
        while (*p != 0 && *p != 10 && *p != 13) {
            p++;
        }
        if (*p != 0) {
            p++;
        }
    }
}


static FpState sState;           /* the copy the render thread reads */
static volatile unsigned sSeq;   /* odd while it is written */
static int sWritten;
static int sBattleActive;

void PortPanels_SetBattleActive(int active) {
    sBattleActive = active;
}

int PortPanels_BattleActive(void) {
    return sBattleActive && gBtlChars != NULL && gBtlSeq != NULL;
}

/* Which portrait each slot's path is for, so the files are looked up only when a member changes. */
static int sPathKey[2][FP_MEMBERS];
static char sPath[2][FP_MEMBERS][FP_PATH];

static TagHudState sTagState;
static struct { int count[2],viewer[2];TagHudFloating item[2][4]; } sFloatingAllies;
void Port_TagAllyHudReset(void){memset(&sFloatingAllies,0,sizeof(sFloatingAllies));}
void Port_TagAllyHudFeed(int pane,int viewer,int actor,int x,int y){
    int i;
    if(pane<0||pane>1||actor<0||actor>=10||x<0||x>100000||y<0||y>100000)return;
    i=sFloatingAllies.count[pane];if(i>=4)return;
    sFloatingAllies.viewer[pane]=viewer;sFloatingAllies.count[pane]=i+1;
    sFloatingAllies.item[pane][i]=(TagHudFloating){actor,x,y};
}
static unsigned sTagSeq;
static int sTagPathKey[10];
static char sTagPath[10][FP_PATH];
static int rd(uint8_t GAME_PTR p,int off);
extern int TagBattle_Active(void),TagBattle_Count(void),TagBattle_ViewActor(void),TagBattle_Target(int),TagBattle_Allied(int,int);
extern int Battle_IsSplitScreen(void),BattleSide_GetObjId(int);
extern void GAME_PTR BtlChar_Get(int);
int Port_TagActorName(int actor,char *out,int cap) {
    extern int Port_CachedFighterName(int,char *,int);
    extern int Port_SkinFighterName(int,int,char *,int);
    if(!PortPanels_BattleActive()||actor<0||actor>=TagBattle_Count())return 0;
    {
        uint8_t GAME_PTR chr=(uint8_t GAME_PTR)BtlChar_Get(actor);
        int chara=BtlCharApi_GetChara(BattleSide_GetObjId(actor));
        int costume=0;
        if(chr){
            int active=rd(chr,CHR_ACTIVE),count=rd(chr,CHR_MEMBER_COUNT);
            if(active>=0&&active<count&&count<=5) costume=rd(chr+CHR_MEMBERS+active*MEMBER_SIZE,MEMBER_COSTUME);
        }
        if(Port_SkinFighterName(chara,costume,out,cap))return 1;
        return Port_CachedFighterName(chara,out,cap);
    }
}

static void tag_snapshot(void) {
    static TagHudState st;
    int i;
    memset(&st,0,sizeof(st));
    if(PortPanels_BattleActive()&&TagBattle_Active()){
        st.active=1;st.count=TagBattle_Count();
        if(st.count<1||st.count>10)st.count=0;
        st.view=TagBattle_ViewActor();st.target=TagBattle_Target(st.view);st.split=Battle_IsSplitScreen();
        st.views[0]=0;st.views[1]=1;
#ifdef BT4_TAG_TEAM_EXPANDED
        if(st.split){
            extern int TagBattle_SplitViewActor(int), TagBattle_SplitSpectating(int);
            st.views[0]=TagBattle_SplitViewActor(0);
            st.views[1]=TagBattle_SplitViewActor(1);
            st.spectating[0]=TagBattle_SplitSpectating(0);
            st.spectating[1]=TagBattle_SplitSpectating(1);
        }
#endif
        if(Mods_SplitScreen()){
            st.split=1;st.views[0]=Port_PresentationSplitActor(0);st.views[1]=Port_PresentationSplitActor(1);
            st.spectating[1]=1; /* additional camera never grants another fighter's inputs */
        }
        if(st.split)for(i=0;i<2;++i)if(sFloatingAllies.viewer[i]==st.views[i]){
            st.floatingCount[i]=sFloatingAllies.count[i];
            memcpy(st.floating[i],sFloatingAllies.item[i],sizeof(st.floating[i]));
        }
        for(i=0;i<st.count;++i){
            TagHudActor *a=&st.actor[i];
            uint8_t GAME_PTR chr=(uint8_t GAME_PTR)BtlChar_Get(i);
            uint8_t GAME_PTR m;
            int active,count,key;
            if(!chr)continue;
            active=rd(chr,CHR_ACTIVE);count=rd(chr,CHR_MEMBER_COUNT);
            if(active<0||active>=count||count>5)continue;
            m=chr+CHR_MEMBERS+active*MEMBER_SIZE;
            a->found=1;a->team=TagBattle_Allied(i,st.view)?0:1;a->cpu=BattleSide_IsCpu(i)!=0;
            a->portrait.present=rd(m,MEMBER_PRESENT)!=0;
#ifdef BT4_TAG_TEAM_EXPANDED
            {extern int TagFusion_Absent(int),TagFusion_Controller(int);
             if(TagFusion_Absent(i))a->portrait.present=0;
             a->cpu=BattleSide_IsCpu(TagFusion_Controller(i))!=0;}
#endif
            a->portrait.chara=BtlCharApi_GetChara(BattleSide_GetObjId(i));
            a->portrait.costume=rd(m,MEMBER_COSTUME);a->portrait.hp=rd(m,MEMBER_GAUGE);a->portrait.hpMax=rd(m,MEMBER_GAUGE+4);
            a->ki=rd(m,MEMBER_GAUGE+12);a->kiMax=rd(m,MEMBER_GAUGE+16);
            a->blast=rd(m,MEMBER_GAUGE+20);a->blastMax=rd(m,MEMBER_GAUGE+24);a->maxPower=rd(m,MEMBER_GAUGE+28);
            a->poweredUp=BtlChar_TestFlag(chr,CHR_POWERED_UP)!=0;
            key=(a->portrait.chara<<10 | (a->portrait.costume&1023))+1;
            if(key!=sTagPathKey[i]){
                extern int Port_SkinPortraitPath(int,int,char *,int);
                sTagPathKey[i]=key;sTagPath[i][0]=0;
                if(a->portrait.chara>=0&&a->portrait.chara<CHARA_MAX){
                    if(!Port_SkinPortraitPath(a->portrait.chara,a->portrait.costume,sTagPath[i],FP_PATH))
                        Port_FilePath(1,FACE_FILE+a->portrait.chara-1,NULL,sTagPath[i],FP_PATH);
                }
            }
            {
                extern int Port_SkinFighterName(int,int,char *,int);
                Port_SkinFighterName(a->portrait.chara,a->portrait.costume,a->portrait.name,(int)sizeof(a->portrait.name));
            }
            memcpy(a->portrait.path,sTagPath[i],FP_PATH);
        }
    }else memset(sTagPathKey,0,sizeof(sTagPathKey));
    __atomic_add_fetch(&sTagSeq,1,__ATOMIC_ACQ_REL);memcpy(&sTagState,&st,sizeof(st));
    __atomic_add_fetch(&sTagSeq,1,__ATOMIC_RELEASE);
}
int PortPanels_TagRead(TagHudState *out) {
    int tries;unsigned a,b;
    for(tries=0;tries<64;++tries){
        a=__atomic_load_n(&sTagSeq,__ATOMIC_ACQUIRE);if(a&1)continue;
        memcpy(out,&sTagState,sizeof(*out));__atomic_thread_fence(__ATOMIC_ACQUIRE);
        b=__atomic_load_n(&sTagSeq,__ATOMIC_ACQUIRE);if(a==b)return out->active;
    }
    memset(out,0,sizeof(*out));return 0;
}

static int rd(uint8_t GAME_PTR p, int off) {
    return *(int GAME_PTR)(p + off);
}

static void portrait_path(int side, int slot, int chara, int costume) {
    extern int Port_SkinPortraitPath(int chara, int costume, char *out, int cap);
    int key = (chara << 10 | (costume & 0x3FF)) + 1, id;

    if (sPathKey[side][slot] == key) {
        return;
    }
    sPathKey[side][slot] = key;
    sPath[side][slot][0] = '\0';
    if (chara < 0 || chara >= CHARA_MAX) {
        return;
    }
    if (Port_SkinPortraitPath(chara, costume, sPath[side][slot], FP_PATH)) {
        return;
    }
    id = FACE_FILE + chara; /* (a file under mods/ wins, as for the game's own reads) */
    if (!Port_FilePath(1, id - 1, NULL, sPath[side][slot], FP_PATH)) {
        sPath[side][slot][0] = '\0';
    }
}

int Port_ProfilePortraitPath(int chara,char *out,int capacity) {
    if(chara<0||chara>=CHARA_MAX||capacity<=0)return 0;
    return Port_FilePath(1,FACE_FILE+chara-1,NULL,out,capacity);
}

static void read_side(FpState *st, int side) {
    extern int PortMods_ViewActor(int side);
    extern int BattleSide_GetObjId(int side);
    FpSide *s = &st->side[side];
    int actor=PortMods_ViewActor(side);
    uint8_t GAME_PTR chr = (uint8_t GAME_PTR)BtlChar_FindBySide(actor);
    uint8_t GAME_PTR foe = (uint8_t GAME_PTR)BtlChar_FindBySide(PortMods_ViewActor(side ^ 1));
    uint8_t GAME_PTR m;
    int i, objChara;

    memset(s, 0, sizeof(*s));
    s->next = -1;
    if (chr == NULL) {
        return;
    }
    s->active = rd(chr, CHR_ACTIVE);
    s->count = rd(chr, CHR_MEMBER_COUNT);
    if (s->count < 1 || s->count > FP_MEMBERS || s->active < 0 || s->active >= s->count) {
        return;
    }
    s->found = 1;
    objChara = BtlCharApi_GetChara(BattleSide_GetObjId(actor));
    for (i = 0; i < s->count; i++) {
        FpMember *o = &s->m[i];
        m = chr + CHR_MEMBERS + i * MEMBER_SIZE;
        o->present = rd(m, MEMBER_PRESENT) != 0;
        o->chara = i == s->active && objChara >= 0 && objChara < CHARA_MAX ? objChara : rd(m, MEMBER_CHARA);
        o->costume = rd(m, MEMBER_COSTUME);
        o->hp = rd(m, MEMBER_GAUGE + 0x00);
        o->hpMax = rd(m, MEMBER_GAUGE + 0x04);
        if (o->present) {
            extern int Port_SkinFighterName(int chara, int costume, char *out, int cap);
            portrait_path(side, i, o->chara, o->costume);
            memcpy(o->path, sPath[side][i], FP_PATH);
            Port_SkinFighterName(o->chara, o->costume, o->name, (int)sizeof(o->name));
        }
    }
    m = chr + CHR_MEMBERS + s->active * MEMBER_SIZE;
    s->ki = rd(m, MEMBER_GAUGE + 0x0C);
    s->kiMax = rd(m, MEMBER_GAUGE + 0x10);
    s->blast = rd(m, MEMBER_GAUGE + 0x14);
    s->blastMax = rd(m, MEMBER_GAUGE + 0x18);
    s->maxPower = rd(m, MEMBER_GAUGE + 0x1C);
    s->poweredUp = BtlChar_TestFlag(chr, CHR_POWERED_UP) != 0;
    i = rd(chr, CHR_SWITCH_TARGET); /* (raw: BtlMember_GetSwitchTarget would move it) */
    if (i >= 0 && i < s->count && i != s->active && s->m[i].present && s->m[i].hp > 0) {
        s->next = i;
    }
    s->action = BtlAct_GetCurrent(chr);
    {
        extern int BtlSide_GetSwitchGauge(int actor), Port_HudPromptVisible(int side);
        s->switchGauge = BtlSide_GetSwitchGauge(actor);
        s->promptShown = Port_HudPromptVisible(side);
    }
    s->anim = BtlAnim_GetId(chr);
    s->chargeHeld = BtlInput_IsHeld(chr, BTLB_CHARGE) != 0;
    s->cpu = BattleSide_IsCpu(actor) != 0;
#ifdef BT4_TAG_TEAM_EXPANDED
    {extern int TagFusion_Controller(int);if(TagBattle_Active())s->cpu=BattleSide_IsCpu(TagFusion_Controller(actor))!=0;}
#endif
    {
        uint8_t GAME_PTR obj = (uint8_t GAME_PTR)BtlChar_GetObj(chr);
        uint32_t at = obj != NULL ? (uint32_t)rd(obj, OBJ_NAMES) : 0;
        const uint16_t *names = at != 0 ? (const uint16_t *)Port_Ptr(at) : NULL;
        for (i = 0; i < FP_MOVES; i++) {
            entry_name(names, i, s->moves[i].name, (int)sizeof(s->moves[i].name));
            s->moves[i].cost = s->moves[i].name[0] == '\0' ? 0 : i < 2 ? BtlSkill_GetBlastCost(chr, i) : BtlSuper_GetKiCost(chr, i);
        }
    }
    if (foe != NULL) {
        s->comboDamage = rd(foe, CHR_COMBO + 0x00);
        s->comboHits = rd(foe, CHR_COMBO + 0x04);
        s->comboTimer = rd(foe, CHR_COMBO + 0x08);
    }
}

/* What the game's HUD is given (src/battle/hud_b.c, hud_c_b.c, hud_e_c.c), for HUDs the port draws (the script mods):
   1 timer (value, is a clock), 2 status icons (mask, raised), 3 combo hits, 4 combo damage, 5 event message. Blanks
   run again after a rollback give nothing (they were given already, or will be). */
static struct {
    int timer, timerClock, timerSet;
    int statMask[2], statUp[2], hits[2], damage[2], msg[2];
    unsigned hitSeq[2], msgSeq[2];
} sFeed = {0, 1, 0, {0, 0}, {0, 0}, {0, 0}, {-1, -1}, {0, 0}, {0, 0}, {0, 0}};

void Port_HudFeed(int kind, int side, int a, int b) {
    if (gPortResim || side < 0 || side > 1) {
        return;
    }
    switch (kind) {
    case 1: sFeed.timer = a; sFeed.timerClock = b; sFeed.timerSet = 1; break;
    case 2: sFeed.statMask[side] = a & 15; sFeed.statUp[side] = b & 15; break;
    case 3:
        if (a != sFeed.hits[side]) {
            sFeed.hitSeq[side]++;
        }
        sFeed.hits[side] = a;
        break;
    case 4: sFeed.damage[side] = a; break;
    case 5: sFeed.msg[side] = a; sFeed.msgSeq[side]++; break;
    }
}

void PortPanels_GameTick(void) {
    static FpState st;
    FpHud GAME_PTR h;

    if (gPortResim || gsSkipFrame) {
        return;
    }
    tag_snapshot();
    memset(&st, 0, sizeof(st));
    if (PortPanels_BattleActive()) {
        read_side(&st, 0);
        read_side(&st, 1);
        st.battle = st.side[0].found && st.side[1].found;
        h = gHud;
        st.gauges = st.battle && h != NULL && (h->flags & HUD_SHOW_GAUGES) != 0;
    }
    if (!st.battle) {
        memset(sPathKey, 0, sizeof(sPathKey)); /* (a mod switched between fights is looked up again) */
        sFeed.timerSet = 0;
        sFeed.statMask[0] = sFeed.statMask[1] = 0;
        sFeed.hits[0] = sFeed.hits[1] = 0;
        sFeed.damage[0] = sFeed.damage[1] = -1;
    } else {
        int s;
        st.timer = sFeed.timer;
        st.timerClock = sFeed.timerClock;
        st.timerSet = sFeed.timerSet;
        for (s = 0; s < 2; s++) {
            st.side[s].statMask = sFeed.statMask[s];
            st.side[s].statUp = sFeed.statUp[s];
            st.side[s].hudHits = sFeed.hits[s];
            st.side[s].hudDamage = sFeed.damage[s];
            st.side[s].hitSeq = sFeed.hitSeq[s];
            st.side[s].msg = sFeed.msg[s];
            st.side[s].msgSeq = sFeed.msgSeq[s];
        }
    }
    __atomic_add_fetch(&sSeq, 1, __ATOMIC_ACQ_REL);
    memcpy(&sState, &st, sizeof(st));
    __atomic_add_fetch(&sSeq, 1, __ATOMIC_ACQ_REL);
    sWritten = 1;
}

int PortPanels_Read(FpState *out) {
    unsigned a, b;
    int tries;

    if (!sWritten) {
        return 0;
    }
    for (tries = 0; tries < 64; tries++) {
        a = __atomic_load_n(&sSeq, __ATOMIC_ACQUIRE);
        if (a & 1) {
            continue;
        }
        memcpy(out, &sState, sizeof(*out));
        __atomic_thread_fence(__ATOMIC_ACQUIRE);
        b = __atomic_load_n(&sSeq, __ATOMIC_ACQUIRE);
        if (a == b) {
            return 1;
        }
    }
    return 0;
}

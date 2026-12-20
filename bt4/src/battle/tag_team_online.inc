/* Fixed simulation frames. Waiting renders the last completed state and polls
 * transport; it does not advance physics, AI, timers or action scripts. */
#include "battle/btl_input.h"
#include "battle/emotes.h"
#include "battle/btl_char_ctl.h"
extern int Port_TagPhase(void),Port_TagNetwork(void),Port_TagHost(void),Port_TagSeat(void),Port_TagDelay(void);
extern int Port_TagAllLoaded(void),Port_TagAllArmed(void),Port_TagTakeFrame(u8 out[10][18]);
extern int Port_TagSendInput(u32 frame,const u8 pad[18]);
extern unsigned Port_TagSeed(void);
extern void Port_TagPoll(void),Port_TagCommand(int,int,int),Port_TagClose(void);
extern const char *Port_TagError(void);
extern void *BtlChar_Get(s32 actor);
extern void BtlCam_SelectView(s32 view),BtlCam_ApplyView(s32 scissor);
static u8 sTagOnlinePads[10][18];
static Pad sTagCommandPads[10];
static u32 sTagCommandHeld[10];
static u32 sTagConsumed[10];
static u32 sTagSourceHeld[10],sTagSourcePressed[10];
u32 TagBattle_SourcePressed(s32 actor){return actor>=0&&actor<10?sTagSourcePressed[actor]:0;}
static s32 TagOnline_InputActor(s32 actor){
#ifdef BT4_TAG_TEAM_EXPANDED
    extern s32 TagFusion_InputActor(s32);actor=TagFusion_InputActor(actor);
#endif
    return actor>=0&&actor<10?actor:0;
}
void *TagBattle_CommandPad(s32 actor){
    extern s32 BattleSide_GetPad(s32);
    if(TagBattle_Network())return &sTagCommandPads[TagOnline_InputActor(actor)];
    s32 pad=BattleSide_GetPad(actor);return &gPad[pad>=0&&pad<PAD_COUNT?pad:0];
}
void *TagBattle_SourceCommandPad(s32 actor){
    return TagBattle_Network()?&sTagCommandPads[actor>=0&&actor<10?actor:0]:TagBattle_CommandPad(actor);
}
void TagBattle_ConsumeCommand(s32 actor,u32 rawMask){
    if(!TagBattle_Network()||actor<0||actor>=10)return;
    u32 mask=0;
    if(rawMask&PAD_R3)mask|=BTLB_R3|BTLB_L3R3;
    if(rawMask&PAD_SELECT)mask|=BTLB_SELECT;
    if(rawMask&PAD_CROSS)mask|=BTLB_DASH|BTLB_CROSS;
    sTagConsumed[TagOnline_InputActor(actor)]|=mask;
}
static void TagOnline_CommandPads(void){
    for(s32 i=0;i<10;++i){
        const u8 v=sTagOnlinePads[i][17];Pad *p=&sTagCommandPads[i];
        u32 buttons;memcpy(&buttons,sTagOnlinePads[i],4);sTagSourcePressed[i]=buttons&~sTagSourceHeld[i];sTagSourceHeld[i]=buttons;
        u32 held=(v&1?PAD_R3:0)|(v&2?PAD_L2:0)|(v&4?PAD_SELECT:0)|(v&8?PAD_CROSS:0)|(v&16?PAD_L3:0);
        memset(p,0,sizeof(*p));p->held=held;p->pressed=held&~sTagCommandHeld[i];p->repeat=p->pressed;
        p->gameHeld=(v&1?PADG_R3:0)|(v&2?PADG_L2:0)|(v&4?PADG_SELECT:0)|(v&8?PADG_CROSS:0)|(v&16?PADG_L3:0);
        p->gamePressed=(p->pressed&PAD_R3?PADG_R3:0)|(p->pressed&PAD_L2?PADG_L2:0)|(p->pressed&PAD_SELECT?PADG_SELECT:0)|(p->pressed&PAD_CROSS?PADG_CROSS:0)|(p->pressed&PAD_L3?PADG_L3:0);
        p->gameRepeat=p->gamePressed;sTagCommandHeld[i]=held;sTagConsumed[i]=0;
    }
}
static u32 sTagOnlineFrame;
static s32 sTagReplayAudit;
extern void Port_TagReplayAuditReset(void);
extern void Port_TagRollbackReset(void),Port_TagRollbackReconcile(u32 frame),Port_TagRollbackSent(u32 frame);
extern s32 Port_TagRollbackEnabled(void),Port_TagRollbackReplay(void),Port_TagRollbackSkipSend(u32 frame);
extern s32 Port_TagRollbackUnconfirmed(u32 frame),Port_TagRollbackGet(u32 frame,s32 allow,u8 pad[10][18]);
static u32 sTagOnlinePressed;
static u32 sTagOnlinePausePressed,sTagOnlinePauseRepeat;
static s32 sTagOnlinePausePending;
static s32 sTagOnlineCaptured;
static s32 sTagOnlineEnding;
extern void Port_TagMenuSet(int,int);
static u32 sTagOnlineWaitStarted;
extern unsigned Port_TagMenuMillis(void);
extern void Port_TagCapture(void);
static void TagOnline_Ending(void){sTagOnlineEnding=1;}
extern void Port_TagHash(u32 frame,u32 hash),Port_TagYield(void);
extern void Port_TagHashActor(s32,u32,u32,u32,u32,u32,u32,u32,u32,u32,u32);
static s32 sTagOnlineSent,sTagOnlineLoaded,sTagOnlineAck,sTagOnlineArm,sTagOnlineStart;
s32 TagBattle_Network(void){return TagBattle_Active()&&Port_TagNetwork();}
u8 *TagBattle_NetPad(s32 actor){
    static u8 sampled[10][18];s32 source=TagOnline_InputActor(actor);if(actor<0||actor>=10)actor=0;
    memcpy(sampled[actor],sTagOnlinePads[source],18);u32 buttons;memcpy(&buttons,sampled[actor],4);
    buttons&=~sTagConsumed[source];memcpy(sampled[actor],&buttons,4);return sampled[actor];
}
s32 TagBattle_NetCameraDistance(s32 actor){
    if(actor<0||actor>=10)return 0;
    const u8 value=sTagOnlinePads[actor][10];
    return value>=0x80&&value<=0x82?value-0x80:0;
}
/* Byte 8 is a one-frame sequence command, separate from fighter buttons and
 * the local combat pause menu. Every peer consumes the same delivered frame. */
s32 TagBattle_NetIntroSkip(void){
    s32 i;for(i=0;i<TagBattle_Count();++i)if(sTagOnlinePads[i][8]&1)return 1;
    return 0;
}
static void TagOnline_Reset(void){
    s32 i;extern void Port_Srand(u32),Rand_SeedByArray(u32 *,s32);extern s32 Port_Rand(void);
    u32 key[4];sTagOnlineCaptured=0;sTagOnlinePressed=0;sTagOnlinePausePressed=sTagOnlinePauseRepeat=0;sTagOnlinePausePending=0;sTagOnlineEnding=0;sTagOnlineWaitStarted=0;sTagOnlineFrame=sTagOnlineSent=sTagOnlineLoaded=sTagOnlineAck=sTagOnlineArm=sTagOnlineStart=0;
    memset(sTagSourceHeld,0,sizeof(sTagSourceHeld));memset(sTagSourcePressed,0,sizeof(sTagSourcePressed));
    memset(sTagCommandPads,0,sizeof(sTagCommandPads));memset(sTagCommandHeld,0,sizeof(sTagCommandHeld));memset(sTagConsumed,0,sizeof(sTagConsumed));
    memset(sTagOnlinePads,0,sizeof(sTagOnlinePads));for(i=0;i<10;++i)sTagOnlinePads[i][4]=sTagOnlinePads[i][5]=127;
    Port_TagMenuSet(0,0);
    sTagReplayAudit=0;
    if(!TagBattle_Network())return;
    sTagReplayAudit=getenv("BT4_RENDER_TEST") && getenv("BT4_TAG_LOCAL_TEST") && getenv("BT4_TAG_REPLAY_AUDIT");
    if (sTagReplayAudit) Port_TagReplayAuditReset();
    else Port_TagRollbackReset();
    Port_Srand(Port_TagSeed());for(i=0;i<4;++i)key[i]=Port_Rand();Rand_SeedByArray(key,4);
}
extern s32 Port_TagReplayAuditActive(void),Port_TagReplayAuditAtCheck(u32 frame);
extern s32 Port_TagReplayAuditInput(u32 frame, u8 out[10][18]);
extern void Port_TagReplayAuditRecord(u32 frame, const u8 pad[10][18]);
extern void Port_TagReplayAuditCheck(u32 frame, u32 checksum);

static s32 TagOnline_ReplayActive(void) {
    return (sTagReplayAudit && Port_TagReplayAuditActive()) || Port_TagRollbackReplay();
}

static u32 TagOnline_ReplayChecksum(void) {
    u32 hash = 2166136261u;
    s32 actor, i;
    extern s32 BtlAct_GetCurrent(void *);
    for (actor = 0; actor < TagBattle_Count(); ++actor) {
        f32 position[4];
        u32 bits[4];
        BtlCharApi_GetPos(actor, position);
        memcpy(bits, position, sizeof(bits));
        for (i = 0; i < 3; ++i) hash = (hash ^ bits[i]) * 16777619u;
        hash = (hash ^ BtlCharApi_GetHp(actor)) * 16777619u;
        hash = (hash ^ BtlSide_GetKi(actor)) * 16777619u;
        hash = (hash ^ BtlAct_GetCurrent(BtlChar_Get(actor))) * 16777619u;
        hash = (hash ^ TagBattle_Target(actor)) * 16777619u;
    }
    return hash;
}

static s32 TagOnline_CanPredict(s32 sequence) {
    extern s32 BtlSeq_GetTimeLeft(void),BtlStage_IsReady(void),DemoCam_IsActive(void);
    extern s32 BtlAct_GetCurrent(void *);
    s32 i;
    if(sequence!=3 || (Battle_GetWork()->flags&(BATTLE_FLAG_PAUSE|BATTLE_FLAG_PAUSE_MENU)) ||
        sTagOnlinePausePending || !BtlStage_IsReady() || DemoCam_IsActive()) return 0;
    const s32 timeLeft=BtlSeq_GetTimeLeft();
    if(timeLeft>=0&&timeLeft<=3)return 0;
    for(i=0;i<TagBattle_Count();++i){
        const s32 act=BtlAct_GetCurrent(BtlChar_Get(i));
        /* Stay on confirmed frames around specials, throws, transformations and knock-outs. */
        if(BtlCharApi_GetHp(i)<=10000 || act>0xAF || (act>=0x63 && act<=0x67)) return 0;
    }
    return 1;
}

static void TagOnline_ConfirmTransition(void) {
    extern void Port_TagRollbackFence(u32);
    Port_TagRollbackFence(sTagOnlineFrame);
}

static s32 TagOnline_Tick(void){
    s32 phase,sequence;
    extern s32 BtlSeq_GetState(void);
    if (sTagReplayAudit) {
        if (Port_TagReplayAuditAtCheck(sTagOnlineFrame)) Port_TagReplayAuditCheck(sTagOnlineFrame, TagOnline_ReplayChecksum());
        if (Port_TagReplayAuditInput(sTagOnlineFrame + 1, sTagOnlinePads)) {
            TagOnline_CommandPads();
            ++sTagOnlineFrame;
            return 1;
        }
    }
    Port_TagPoll();phase=Port_TagPhase();sequence=BtlSeq_GetState();
    sTagOnlinePressed|=gPad[0].pressed;
    if(sTagResultActive||sTagOnlineEnding){sTagOnlinePausePressed=sTagOnlinePauseRepeat=0;sTagOnlinePausePending=0;Port_TagMenuSet(0,0);return 1;}
    if(phase==6||phase==0)return -1;
    if(phase==3){
        if(!sTagOnlineLoaded){Port_TagCommand(6,0,0);sTagOnlineLoaded=1;}
        if(Port_TagHost()&&Port_TagAllLoaded()&&!sTagOnlineArm){Port_TagCommand(7,0,0);sTagOnlineArm=1;}
        return 0;
    }
    if(phase==4){
        if(!sTagOnlineAck){Port_TagCommand(8,0,0);sTagOnlineAck=1;}
        if(Port_TagHost()&&Port_TagAllArmed()&&!sTagOnlineStart){Port_TagCommand(9,0,0);sTagOnlineStart=1;}
        return 0;
    }
    if(phase!=5)return 0;
    if(!sTagReplayAudit)Port_TagRollbackReconcile(sTagOnlineFrame);
    if(!sTagOnlineSent&&getenv("BT4_RENDER_TEST")&&getenv("BT4_TAG_PAUSE_TEST")&&Port_TagHost()&&sTagOnlineFrame>=650){
        static s32 step;extern void Port_TagUiCapture(int);
        ++step;gPad[0].gamePressed=gPad[0].gameRepeat=0;
        if(getenv("BT4_TAG_RETURN_TEST")){
            if(step==1)gPad[0].gamePressed=PADG_START;
            if(step==20||step==24)gPad[0].gamePressed=PADG_DOWN;
            if(step==28||step==50)gPad[0].gamePressed=PADG_CROSS;
            if(step==45)gPad[0].gamePressed=PADG_UP;
            if(step==16||step==35)Port_TagUiCapture(step==16?1:2);
        }else{
        if(step==1||step==70)gPad[0].gamePressed=PADG_START;
        if(step==30)gPad[0].gamePressed=gPad[0].gameRepeat=PADG_DOWN;
        if(step==50)gPad[0].gamePressed=PADG_TRIANGLE;
        if(step==90)gPad[0].gamePressed=PADG_CROSS;
        if(step==12)Port_TagUiCapture(1);
        if(step==35)Port_TagUiCapture(2);
        if(step==60)Port_TagUiCapture(3);
        if(step==100){Port_TagUiCapture(4);fprintf(stderr,"tag pause fixture: START DOWN TRIANGLE START CROSS completed\n");}
        }
    }
    if(sequence==3 && (gPad[0].gamePressed&PADG_START))sTagOnlinePausePending=1;
    if(sTagOnlinePausePending||(Battle_GetWork()->flags&BATTLE_FLAG_PAUSE_MENU)){
        sTagOnlinePausePressed|=gPad[0].gamePressed;
        sTagOnlinePauseRepeat|=gPad[0].gameRepeat;
    }
    if(!sTagOnlineSent && Port_TagRollbackSkipSend(sTagOnlineFrame))sTagOnlineSent=1;
    if(!sTagOnlineSent){
        u8 packet[18]={0};s32 actor=Port_TagSeat();Pad *pad=&gPad[0];
        BtlInputChr *chr=BtlChar_Get(actor);u32 buttons=BtlInput_RemapButtons(pad->held|sTagOnlinePressed,chr->input.mask);
        /* Input is mapped on its owner's machine; another player's key config
         * cannot reinterpret it. Commands/double taps use shared fighter state. */
        memcpy(packet,&buttons,4);packet[4]=BtlInput_StickToByte(pad->left[0]);packet[5]=BtlInput_StickToByte(pad->left[1]);
        packet[6]=(sTagOnlinePressed&PAD_L3)!=0;
        if(pad->data[17]&0x80)packet[6]|=(pad->data[17]&7)<<1;
        packet[6]|=pad->data[17]&0x30;
        packet[7]=pad->status==0||pad->status==1?pad->status:2;
        packet[8]=sequence!=3 && (sTagOnlinePressed&PAD_START)?1:0;
        packet[BTL_EMOTE_PAD_BYTE]=pad->data[BTL_EMOTE_PAD_BYTE];
        {u32 raw=pad->held|sTagOnlinePressed;
            packet[17]=(raw&PAD_R3?1:0)|(raw&PAD_L2?2:0)|(raw&PAD_SELECT?4:0)|(raw&PAD_CROSS?8:0)|(raw&PAD_L3?16:0);}
        if (pad->data[BTL_EMOTE_PAD_FLAGS] & BTL_EMOTE_PAD_VARIANT)
            packet[BTL_EMOTE_PAD_FLAGS] |= BTL_EMOTE_TAG_VARIANT;
        if(sTagOnlinePausePending||(Battle_GetWork()->flags&BATTLE_FLAG_PAUSE_MENU)){memset(packet,0,sizeof(packet));packet[4]=packet[5]=127;}
        if(!sTagOnlinePausePending&&!(Battle_GetWork()->flags&BATTLE_FLAG_PAUSE_MENU)&&getenv("BT4_RENDER_TEST")&&getenv("BT4_TAG_ONLINE_TEST")){
            u32 n=sTagOnlineFrame,held=0;packet[4]=packet[5]=127;
            if(n%240<70)held=BTLB_DASH|BTLB_UP;
            else if(n%240<140)held=BTLB_RUSH|BTLB_ANY_FACE|BTLB_SQUARE;
            else if(n%240<190)held=BTLB_CHARGE;
            else held=BTLB_BLAST|BTLB_BLAST2|BTLB_TRIANGLE;
            memcpy(packet,&held,4);packet[6]=n%150==0;packet[7]=0;
        }
        if(getenv("BT4_RENDER_TEST")&&getenv("BT4_TAG_COOP_TEST")){
            s32 mode=atoi(getenv("BT4_TAG_COOP_TEST"));if(mode==4)mode=2;u32 n=sTagOnlineFrame,held=0;packet[4]=packet[5]=127;packet[6]=packet[8]=packet[17]=0;
            if(mode==1){if(actor==0&&n>=600&&n<604){packet[17]=3;held=BTLB_CHARGE|BTLB_R3;}
                if(actor==2&&n>=610&&n<614){packet[17]=1;held=BTLB_R3;}}
            if(mode==2){if(actor==2&&n>=610&&n<614){packet[17]=1;held=BTLB_R3;}
                if(n>=1000&&n<1004)held=BTLB_RUSH|BTLB_BLAST|BTLB_CIRCLE;
                if(n>=1050&&n<1054){packet[17]=17;held=BTLB_R3|BTLB_L3R3;}}
            if(mode==5&&actor==0){
                if(n==600){packet[17]=4;held=BTLB_SELECT;}
                if(n==620){packet[6]=1;packet[17]=16;}
                if(n==640){packet[6]=1;packet[17]=18;held=BTLB_CHARGE;}
                if(n==655){packet[6]=1;packet[17]=16;held=BTLB_LOCKON;}
                if(n==675){packet[6]=0x21;packet[17]=16;} /* L3 and D-pad configuration */
                if(n==690){packet[6]=0x11;packet[17]=16;} /* L3 and right stick configuration */
                if(n==705){packet[6]=1;packet[17]=17;held=BTLB_R3|BTLB_L3R3;}
            }
            memcpy(packet,&held,4);
        }
        /* Transport adds the owner's camera distance in byte 10. Other
         * reserved bytes stay zero; Dev and Test use the same online rules. */
        if(!Port_TagSendInput(sTagOnlineFrame+Port_TagDelay(),packet))return -1;
        Port_TagRollbackSent(sTagOnlineFrame);
        sTagOnlinePressed=0;
        sTagOnlineSent=1;
    }
    if(getenv("BT4_RENDER_TEST")&&getenv("BT4_TAG_WAIT_TEST")){
        static s32 waitTick;if(++waitTick%4){if(!sTagOnlineWaitStarted)sTagOnlineWaitStarted=Port_TagMenuMillis();return 0;}
    }
    const s32 ready=sTagReplayAudit?Port_TagTakeFrame(sTagOnlinePads):
        Port_TagRollbackGet(sTagOnlineFrame,Port_TagRollbackEnabled()&&TagOnline_CanPredict(sequence),sTagOnlinePads);
    if(!ready){if(!sTagOnlineWaitStarted)sTagOnlineWaitStarted=Port_TagMenuMillis();return 0;}
    TagOnline_CommandPads();
    if(sTagOnlinePausePressed||sTagOnlinePauseRepeat){
        gPad[0].gamePressed|=sTagOnlinePausePressed;
        gPad[0].gameRepeat|=sTagOnlinePauseRepeat;
        sTagOnlinePausePressed=sTagOnlinePauseRepeat=0;
        sTagOnlinePausePending=0;
    }
    ++sTagOnlineFrame;sTagOnlineSent=0;
    if(getenv("BT4_RENDER_TEST")&&getenv("BT4_TAG_INPUT_AUDIT")) {
        u32 hash=2166136261u; s32 a,b;
        for(a=0;a<TagBattle_Count();++a)for(b=0;b<18;++b)hash=(hash^sTagOnlinePads[a][b])*16777619u;
        fprintf(stderr,"tag delivered input: frame=%u hash=%08X p0=%02X%02X%02X%02X p1=%02X%02X%02X%02X\n",sTagOnlineFrame,hash,
            sTagOnlinePads[0][0],sTagOnlinePads[0][1],sTagOnlinePads[0][2],sTagOnlinePads[0][3],
            sTagOnlinePads[1][0],sTagOnlinePads[1][1],sTagOnlinePads[1][2],sTagOnlinePads[1][3]);
    }
    if(TagBattle_NetIntroSkip() && sequence!=3)
        fprintf(stderr,"tag sequence: shared START frame=%u state=%d\n",sTagOnlineFrame,sequence);

    /* Opt-in reproduction of the first Hit rush in a real network room.
     * Apply on a shared simulation tick, never from a client's local vblank. */
    if(getenv("BT4_RENDER_TEST")&&getenv("BT4_TAG_HIT_REPRO")){
        extern s32 BtlSeq_GetState(void);
        extern s32 *BtlSeq_GetClock(void);
        extern s32 TagBattle_Count(void),TagBattle_SetTarget(s32,s32);
        extern s32 BtlStage_FindZoneNear(s32,Vec4 *);
        extern s32 *BtlMember_GetActiveGauge(void *);
        extern s32 BtlAct_GetTechniqueAction(void *,s32),BtlAct_GetCurrent(void *);
        extern void BtlAct_Request(void *,s32);
        static s32 fired,entered,recovered;
        s32 i,actor=getenv("BT4_TAG_HIT_ACTOR")?atoi(getenv("BT4_TAG_HIT_ACTOR")):0;
        s32 victim=actor^1,slot=atoi(getenv("BT4_TAG_HIT_REPRO"));
        for(i=0;i<TagBattle_Count();++i){
            *(s32 *)((u8 *)BtlChar_Get(i)+0x1278)=0;
            memset(sTagOnlinePads[i],0,18);sTagOnlinePads[i][4]=sTagOnlinePads[i][5]=127;
        }
        if(!fired&&BtlSeq_GetState()==3&&BtlSeq_GetClock()[0]>=30){
            for(i=0;i<TagBattle_Count();++i){
                f32 pos[4]={350.f,-150.f,350.f+i*40.f,1.f},rot[4]={0.f,0.f,0.f,0.f};
                void *chr=BtlChar_Get(i);
                BtlAct_Request(chr,0xB);
                if(i==actor){pos[0]=0.f;pos[2]=-40.f;}
                if(i==victim){pos[0]=0.f;pos[2]=0.f;rot[1]=3.14159265f;}
                BtlChar_Place(chr,(Vec4 *)pos,(Vec4 *)rot,BtlStage_FindZoneNear(-1,(Vec4 *)pos));
            }
            TagBattle_SetTarget(actor,victim);TagBattle_SetTarget(victim,actor);
            {s32 *g=BtlMember_GetActiveGauge(BtlChar_Get(actor));g[3]=g[4];}
            BtlAct_Request(BtlChar_Get(actor),BtlAct_GetTechniqueAction(BtlChar_Get(actor),slot));
            fired=1;fprintf(stderr,"hit online repro: first-request frame=%u actor=%d victim=%d slot=%d\n",sTagOnlineFrame,actor,victim,slot);
        }
        if(fired){
            s32 action=BtlAct_GetCurrent(BtlChar_Get(actor));
            if(action>=0x106&&action<=0x13B)entered=1;
            if(entered&&action<0xFD){
                if(++recovered==120)fprintf(stderr,"hit online repro: recovered frame=%u action=%x\n",sTagOnlineFrame,action);
            }else recovered=0;
        }
    }

    if(sTagOnlineFrame==650 && getenv("BT4_RENDER_TEST") && getenv("BT4_TAG_NET_CUT_TEST")){
        extern s32 *BtlMember_GetActiveGauge(void *);
        extern s32 BtlAct_GetTechniqueAction(void *,s32);
        extern void BtlAct_Request(void *,s32);
        void *chr=BtlChar_Get(0);s32 *gauge=BtlMember_GetActiveGauge(chr);
        gauge[3]=gauge[4];BtlAct_Request(chr,BtlAct_GetTechniqueAction(chr,3));
        fprintf(stderr,"tag net cut fixture: native technique requested at shared frame=650\n");
    }
    if (sTagReplayAudit) Port_TagReplayAuditRecord(sTagOnlineFrame, sTagOnlinePads);
    sTagOnlineWaitStarted=0;
    {extern void Port_TagWaitResumed(void),Port_TagWaitClear(void);Port_TagWaitResumed();Port_TagWaitClear();}
    return 1;
}
/* Waiting must not rebuild PS2 draw lists: the effect uploads, palettes and
 * double-buffered DMA work are generated once per simulation frame. Reuse the
 * backend's existing held-frame path, which also processes window events. */
static void TagOnline_WaitDraw(void){
    extern void Port_TagWait(int phase,int menu,int cursor,int show);
    extern void EftVram_GetCursor(s32 *,s32 *);
    extern s32 BtlAiMgr_GetFrame(void);
    s32 image,clut,afterImage,afterClut,ai=BtlAiMgr_GetFrame();
    static s32 checked;
    EftVram_GetCursor(&image,&clut);
    Port_TagWait(Port_TagPhase(),0,0,
        Port_TagPhase()<5 || Port_TagMenuMillis()-sTagOnlineWaitStarted>=750);
    if(getenv("BT4_RENDER_TEST")&&getenv("BT4_TAG_RENDER_AUDIT")){
        EftVram_GetCursor(&afterImage,&afterClut);
        if(image!=afterImage||clut!=afterClut||ai!=BtlAiMgr_GetFrame()){
            fprintf(stderr,"tag held-frame audit FAILED: wait modified effect cursors or AI\n");exit(3);
        }
        if(++checked%100==0)fprintf(stderr,"tag held-frame audit: waits=%d no-scene-redraw=1 cursors-stable=1 ai-stable=1\n",checked);
    }
}
/* Position checks must tolerate harmless sub-pixel floating-point rounding
 * differences between PCs. Keep 1/16 world-unit precision while still
 * detecting movement that can affect combat. */
static u32 TagOnline_PositionHashWord(f32 position){
    f32 scaled=position*16.0f;
    return (u32)(s32)(scaled+(scaled>=0.0f?0.5f:-0.5f));
}
static void TagOnline_Trace(void){
    if(getenv("BT4_RENDER_TEST")&&getenv("BT4_TAG_RENDER_SEQUENCE")&&sTagOnlineFrame>=600&&sTagOnlineFrame<660)Port_TagCapture();
    if(!sTagOnlineCaptured&&sTagOnlineFrame>=1050&&getenv("BT4_RENDER_TEST")&&getenv("BT4_TAG_ONLINE_CAPTURE")){
        s32 i,safe=1;extern s32 ChrCam_IsCutActive(void *),DemoCam_IsActive(void);
        for(i=0;i<TagBattle_Count();++i)if(ChrCam_IsCutActive(BtlChar_Get(i)))safe=0;
        if(DemoCam_IsActive())safe=0;
        if(safe||sTagOnlineFrame>=1800){Port_TagCapture();sTagOnlineCaptured=1;}
    }
    if(sTagResultActive||sTagOnlineEnding||sTagOnlineFrame%30||Port_TagRollbackUnconfirmed(sTagOnlineFrame))return;
    {u32 hash=2166136261u; s32 i,k,count=TagBattle_Count();extern s32 BtlAct_GetCurrent(void *),BtlCharApi_GetChara(s32),BtlCharApi_GetCostume(s32);
        hash^=(u32)count;hash*=16777619u;
        for(i=0;i<count;++i){f32 pos[4];u32 words[10];
            BtlCharApi_GetPos(i,pos);words[0]=TagOnline_PositionHashWord(pos[0]);words[1]=TagOnline_PositionHashWord(pos[1]);words[2]=TagOnline_PositionHashWord(pos[2]);
            words[3]=BtlCharApi_GetHp(i);words[4]=BtlSide_GetKi(i);
            words[5]=BtlAct_GetCurrent(BtlChar_Get(i));words[6]=TagBattle_Target(i);
            words[7]=TagBattle_Team(i);words[8]=BtlCharApi_GetChara(i);words[9]=BtlCharApi_GetCostume(i);
            Port_TagHashActor(i,words[0],words[1],words[2],words[3],words[4],words[5],words[6],words[7],words[8],words[9]);
            for(k=0;k<10;++k){hash^=words[k];hash*=16777619u;}}
        Port_TagHash(sTagOnlineFrame,hash);
        if(!getenv("BT4_RENDER_TEST")||!getenv("BT4_TAG_ONLINE_TEST"))return;
        fprintf(stderr,"tag online frame=%u hash=%08X actors=%d seat=%d hp0=%d hp1=%d char0=%d char1=%d\n",sTagOnlineFrame,hash,count,Port_TagSeat(),BtlCharApi_GetHp(0),BtlCharApi_GetHp(1),BtlCharApi_GetChara(0),BtlCharApi_GetChara(1));fflush(stderr);
        if(sTagOnlineFrame>=2100){fprintf(stderr,"tag online test completed\n");fflush(NULL);exit(0);}
    }
}

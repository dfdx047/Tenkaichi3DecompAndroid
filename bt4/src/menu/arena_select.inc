/* Local selector. Never touch the pick, stage, input or network. */
extern int Port_Setting(const char *,int);
extern void Arena_Publish(const int *);
extern void Mm_ViewOpen(void), Mm_ViewClose(void);
extern void Mm_ViewWant(s32,s32,s32,s32,s32), Mm_ViewCamera(f32,f32,s32), Mm_ViewDraw(f32,f32,f32);
extern s32 Mm_ViewKey(void), Mm_ViewLoading(void), ChrView_PortInitDone(void);
extern int gArenaViewer;
extern int gPortOverlayOpen;
extern int gArenaStage;
extern int gArenaHide;
static int arenaVisible,arenaSide,arenaReady,arenaShownKey;
extern s32 Snd_IsBankLoaded(u32);
extern void Snd_LoadBankFile(u32,s32), Snd_UnloadBank(u32);
extern s32 Snd_PlaySeEx(u32,s32,s32,s32,s32);
static int arenaOwnBank,arenaQuiet,arenaExit;
static void Arena_Zip(int incoming){
    int pct=Port_Setting("arena_zip_volume",30);
    if(!arenaOwnBank || arenaQuiet || pct<=0)return;
    if(pct>100)pct=100;
    int level=((incoming?62:47)*pct+50)/100;
    int pitch=Port_Setting("arena_zip_soft",0)?-8:(incoming?0:180);
    int handle=Snd_PlaySeEx(4,0x20,level?level:1,0,pitch);
    if(getenv("BT4_RENDER_TEST"))fprintf(stderr,"Arena zip in=%d volume=%d pitch=%d handle=%d\n",incoming,level,pitch,handle);
    arenaQuiet=4;
}
extern s32 ChrTbl_GetCost(s32);
static s32 arenaOpen,arenaBusy,arenaPic,arenaKey,arenaAge,arenaShow,arenaMap;

#include "arena_random.inc"
#include "arena_pair.inc"
#include "arena_map.inc"
static void Arena_StartFor(int stageCount,s32 *stageIds) {
    s32 i;
    extern void Duel_EnterRound(int);
    Map_Reset();mapFighter[0]=mapFighter[1]=-1;
    Duel_EnterRound(1);
    arenaOpen=arenaShow=arenaPic=arenaBusy=0;
    arenaQuiet=arenaExit=arenaReady=arenaVisible=arenaAge=arenaOwnBank=0;
    arenaKey=arenaSide=arenaShownKey=gArenaStage=-1;
    gArenaHide=0;
    Arena_Publish(NULL);
    arenaDual=1;
    Arena_ResetPair();
    arenaIsolate=0;
    if(!Port_Setting("arena_select",0) && Port_Setting("stage_select_classic",0))return;
    { extern int Port_NetActive(void); arenaIsolate=Port_NetActive(); }
    if(arenaIsolate)Arena_RandomCopy(&arenaVisual,0);
    Arena_VisualBegin();
    arenaQuiet=arenaExit=0;
    arenaOwnBank=!Snd_IsBankLoaded(4);
    if(arenaOwnBank)Snd_LoadBankFile(4,0x14A);
    arenaMap=Port_Setting("arena_stage",0);
    gArenaStage=-1;
    arenaVisible=arenaReady=0;
    arenaShownKey=arenaSide=-1;gArenaHide=1;
    for(i=0;i<stageCount && arenaMap>=0 && arenaMap<99;i++) {
        if(stageIds[i]==arenaMap && arenaMap!=CHARSEL_STAGE_RANDOM &&
           arenaMap!=STGGRID_ID_LOCKED && arenaMap!=STGGRID_ID_EMPTY) {
            gArenaStage=arenaMap;
            arenaPic=1;
            break;
        }
    }
    arenaKey=-1;arenaAge=0;
    gArenaViewer=1; Mm_ViewOpen();
    arenaOpen=arenaBusy=1;
    Arena_VisualEnd();
}
static void Arena_Start(void){ Arena_StartFor(gCharSel->stageCount,gCharSel->stageIds); }
static void Arena_Stop(void) {
    if(!arenaOpen)return;
    Arena_Publish(NULL);
    Arena_VisualBegin();
    Mm_ViewClose(); gArenaViewer=0;
    gArenaStage=-1; gArenaHide=0;
    if(arenaOwnBank)Snd_UnloadBank(4);
    Arena_VisualEnd();
    arenaIsolate=0;
    arenaOwnBank=arenaReady=0;
    arenaOpen=arenaBusy=arenaShow=arenaPic=0;
    Arena_ResetPair();
}
static void Arena_Tick(void) {
    int a[56]={0};
    s32 side=gCharSel->turn,i,j,key=-1,model=0,color=0,first,idx,n;
    CharSelSide *s;
    MChrCell *cell;
    arenaShow=0;

    if(gCharSel->faceState==CHARSEL_LOAD_IDLE && gCharSel->stageState==CHARSEL_LOAD_IDLE && !arenaBusy &&
       !(gCharSel->flags & CHARSEL_FLAG10)){
        int wantStage=(gCharSel->flags & CHARSEL_STAGE_PHASE)!=0 && !Port_Setting("stage_select_classic",0);
        int enabled=Port_Setting("arena_select",0) || wantStage;
        if(!arenaOpen && enabled && !gPortOverlayOpen && (!PortCharSel_Shown(0) || wantStage))Arena_Start();
        else if(arenaOpen && !enabled && !gPortOverlayOpen)Arena_Stop();
    }
    if(!arenaOpen)return;
    if(arenaQuiet>0)--arenaQuiet;
    if((gCharSel->flags&CHARSEL_STAGE_PHASE) && gCharSel->stage){
        if(ModernStageTick(gCharSel->stage->stage,gCharSel->stage->row,gCharSel->stage->col,
            gCharSel->stage->state==CHARSEL_ST_BGM,gCharSel->stage->bgm,gCharSel->stage->bgmPlaying,
            gCharSel->stageCount,gCharSel->stageIds,gCharSel->bgmCount,gCharSel->bgmIds,
            gCharSel->faceState!=CHARSEL_LOAD_READ && gCharSel->stageState==CHARSEL_LOAD_IDLE,!!(gCharSel->flags&CHARSEL_LEAVING)))return;
    }
    if(!Map_Leave())return;
    if(arenaDual){Arena_TickPair();return;}

    if(side<0||side>1)side=0;
    s=gCharSel->side[side];
    idx=s->row*7+s->col;
    if(!(gCharSel->flags&(CHARSEL_STAGE_PHASE|CHARSEL_FLAG10))
       && idx>=0 && idx<gCharSel->masterCount[side] && idx<MCHR_CELL_MAX
       && (s->state==CHARSEL_ST_GRID || s->state==CHARSEL_ST_FORM || s->state==CHARSEL_ST_ITEMSET || s->state==CHARSEL_ST_COLOR)
       && !(s->flags & CHARSEL_SIDE_CUSTOM) && !gPortSelSkin[side] && sZwSel[side]<0 && !PortZw_OnTile(side)
       && s->chara>=0 && s->chara<250 && (s->chara<161 || s->chara>164)) {
        arenaShow=1;
        model=s->chara;
        if(s->state==CHARSEL_ST_COLOR && s->colorPlate>=0 && s->colorPlate<gCharSel->colorCount[side])color=s->colorPlate;
        if(color<8 && color<ChrTbl_WrapCostume(model,NULL))key=0x71000+model*32+color;
        else arenaShow=0;
    }
    if(key!=arenaKey && key>=0 && arenaVisible){arenaExit=4;Arena_Zip(0);}
    arenaSide=side;arenaKey=key;
    /* Only a READ uses the shared asynchronous queue. Prioritize the new
       model before the legacy portrait even starts its own request. */
    if(arenaBusy || (gCharSel->faceState!=CHARSEL_LOAD_READ && gCharSel->stageState==CHARSEL_LOAD_IDLE)){
        if(ChrView_PortInitDone()){
            arenaReady=1;
            Mm_ViewWant(key,model,color,-1,1);
            arenaBusy=Mm_ViewLoading();
        }else arenaBusy=1;
    }
    if(!arenaShow){Arena_Publish(NULL);return;}
    arenaVisible=arenaReady && Mm_ViewKey()>=0;
    if(arenaVisible && arenaShownKey!=Mm_ViewKey()){
        arenaShownKey=Mm_ViewKey();arenaAge=0;arenaExit=0;
    }
    if(arenaVisible && arenaAge<24)++arenaAge;
    if(arenaAge==3)Arena_Zip(1);
    gArenaHide=!arenaVisible || arenaAge<3;
    cell=&gCharSel->cells[side][idx];
    first=s->row-2;
    if(first>gCharSel->rows[side]-5)first=gCharSel->rows[side]-5;
    if(first<0)first=0;
    a[0]=1;a[1]=side;a[2]=model;a[3]=s->state;a[4]=idx-first*7;
    a[5]=s->row;a[6]=gCharSel->rows[side];a[7]=s->customPlate;
    a[8]=color;a[9]=s->state==CHARSEL_ST_COLOR?gCharSel->colorCount[side]:ChrTbl_WrapCostume(model,NULL);
    n=cell->formCount;if(n>7)n=7;
    a[10]=n>0?n:1;
    for(i=0;i<a[10];i++)a[11+i]=n>0?cell->form[i]:model;
    for(i=0;i<35;i++){
        j=first*7+i;
        a[18+i]=j<gCharSel->masterCount[side] && j<MCHR_CELL_MAX?gCharSel->cells[side][j].id:MCHR_EMPTY;
    }
    a[53]=arenaVisible;a[54]=ChrTbl_GetCost(model);
    a[55]=arenaExit?-arenaExit--:arenaAge;
    Arena_Publish(a);
}
static void Arena_Model(void) {
    if(mapActive){Map_Draw();return;}
    if(arenaDual){Arena_DrawPair();return;}
    if(arenaKey<0 || !arenaReady)return;
    int id=(arenaShownKey-0x71000)/32;
    f32 place[3]={731.f,598.f,id==22?330.f:id==221?365.f:390.f};
    Mm_ViewPairDraw(place,3.11f,place,3.11f);
}

void ModernTeamStart(int count,s32 *list){Arena_StartFor(count,list);}
void ModernTeamEnd(void){Arena_Stop();rosterTeams=NULL;rosterSolo=0;}
int ModernTeamBusy(void){return arenaBusy;}
int ModernTeamTick(ArenaPairFrame *f,int show,int ready){
    if(!arenaOpen)return 0;
    if(!Map_Leave())return 1;
    rosterTeams=f;rosterAllowed=show;rosterCanRead=ready;
    if(arenaQuiet>0)--arenaQuiet;
    Arena_TickPair();rosterTeams=NULL;
    return arenaShow ? (gArenaStage<0?1:2):0;
}
void ModernTeamDraw(void){if(mapActive){Map_Draw();return;}rosterTeamInput=1;Arena_DrawPair();rosterTeamInput=0;}

/* Single entrant screens use the same nine-word grid cells. Read a snapshot
   only. Keep their item dialogs, team management and end sequence native. */
void RosterSoloStart(void){
    int stage=Port_Setting("arena_stage",0);
    if(stage<0||stage>80)stage=0;
    ModernTeamStart(1,&stage);rosterSolo=1;
}
int RosterSoloShow(int *grid,int count,int *entry,int step,int model,int loading,int slot){
    static ArenaPairFrame frame;
    if(!arenaOpen)return 0;
    int ready=loading!=2,valid=entry&&grid&&count>0&&count<=165&&(step==0||step==1||step==2||step==5);
    memset(&frame,0,sizeof frame);
    ArenaSideFrame *f=&frame.p[0];
    int *a=f->v;
    f->skin=f->mod=frame.p[1].skin=frame.p[1].mod=-1;
    a[2]=frame.p[1].v[2]=-1;frame.p[1].v[1]=-1;
    int idx=-1;
    if(valid&&(unsigned)entry[0]<7&&(unsigned)entry[1]<24)idx=entry[1]*7+entry[0];
    if(idx<0||idx>=count)return ModernTeamTick(&frame,0,ready);
    int first=entry[1]-2,rows=(count+6)/7;
    if(first>rows-5)first=rows-5;
    if(first<0)first=0;
    a[0]=1;a[1]=slot;a[3]=step;a[4]=idx-first*7;a[5]=entry[1];a[6]=rows;a[7]=entry[5];
    for(int j=0;j<35;j++)a[18+j]=first*7+j<count?grid[9*(first*7+j)]:164;
    int *cell=grid+9*idx;
    if(!step && cell[0]>=161&&cell[0]<=163)f->tile=2+cell[0]-161;
    else if((unsigned)model<250&&(model<161||model>164)){
        a[2]=model;a[9]=ChrTbl_WrapCostume(model,NULL);a[54]=ChrTbl_GetCost(model);
        if(step==5&&entry[6]>=0&&entry[6]<8&&entry[6]<a[9])a[8]=entry[6];
        a[10]=cell[1]>0&&cell[1]<=7?cell[1]:1;
        for(int k=0;k<a[10];k++){a[11+k]=cell[1]?cell[2+k]:model;if(a[11+k]==model)f->form=k;}
    }
    if(ModernTeamTick(&frame,1,ready)){Port_MenuPage(0);ModernTeamDraw();return 1;}
    return 0;
}

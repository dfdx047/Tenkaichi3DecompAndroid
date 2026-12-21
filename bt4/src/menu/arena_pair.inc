#include "../../port/include/arena_pair.h"
extern void Arena_PublishPair(const ArenaPairFrame *);
extern void Mm_ViewPair(s32,s32,s32,s32,s32,s32,s32,s32,s32);
extern void Mm_ViewPairDraw(const f32 *,f32,const f32 *,f32);
extern int Mm_ArenaReading(void),Mm_ArenaSecond(void);
static int arenaDual;
typedef struct { int key, model, mod, skin, color, form, age, exitTicks, visibleKey, visibleModel; } ArenaTarget;
static ArenaTarget arenaTargets[2];
static int arenaSerial;
static void Arena_ResetPair(void) {
    int i;
    memset(arenaTargets,0,sizeof arenaTargets);
    for(i=0;i<2;i++) arenaTargets[i].key=arenaTargets[i].mod=-1;
    arenaTargets[0].visibleKey=arenaTargets[1].visibleKey=-1;
    arenaTargets[0].exitTicks=arenaTargets[1].exitTicks=0;
    arenaSerial=0;
}
static int Arena_Index(int row,int col,int count) {
    if(row<0 || col<0 || col>=7 || count<=col || row>(count-1-col)/7)return -1;
    return row*7+col;
}
extern void Port_ArenaArtPath(int mod,char *path);
static void Arena_Art(int skin,char *dst){
    if(skin>=0 && skin<Port_SkinCount())Port_ArenaArtPath(Port_SkinMod(skin),dst);
}
static int Arena_ReadSide(int side,ArenaSideFrame *out) {
    CharSelSide *s=gCharSel->side[side];
    int i,n,j,first,at,idx,skin=-1,mod=-1,model,color=0,form=0;
    int *a=out->v;
    MChrCell *cell;
    int count=gCharSel->masterCount[side],zcount=sZwRoster[side].count;
    out->skin=out->mod=-1;
    a[0]=1;a[1]=side;a[2]=-1;a[4]=-1;
    for(i=0;i<35;i++) a[18+i]=MCHR_EMPTY;
    if(!s || !gCharSel->cells[side] || count>MCHR_CELL_MAX)return 0;
    a[3]=s->state;
    idx=Arena_Index(s->row,s->col,count);
    if(idx<0)return 0;
    cell=&gCharSel->cells[side][idx];
    int ids[MCHR_CELL_MAX];
    for(i=0;i<count;i++)ids[i]=gCharSel->cells[side][i].id;
    ArenaVisibleCells(a,ids,count,idx);
    a[7]=s->customPlate;out->sets=gCharSel->customRows[side];
    if(s->state==CHARSEL_ST_GRID && cell->id>=MCHR_RANDOM && cell->id<=MCHR_CUSTOM){
        out->tile=2+cell->id-MCHR_RANDOM;return 0;
    }
    if(s->state==CHARSEL_ST_GRID && cell->id==MCHR_ZW){out->tile=1;return 0;}
    if(s->state==CHARSEL_ST_COLOR || s->state==CHARSEL_ST_DONE)color=PORT_COSTUME(s->colorPlate);
    if(s->state==PORT_ST_ZW || s->state==PORT_ST_ZWFORM || sZwSel[side]>=0 ||
       (s->state==CHARSEL_ST_DONE && gPortSelSkin[side]>=8)){
        PortModInfo m;
        if(zcount<1 || zcount>PORT_ZW_MAX)return 0;
        at=Arena_Index(sZwRow[side],sZwCol[side],zcount);
        if(at<0)return 0;
        n=sZwRoster[side].forms[at];
        if(n<1 || n>5)return 0;
        if(s->state==PORT_ST_ZW)skin=sZwRoster[side].skin[at];
        else if(s->state==PORT_ST_ZWFORM){
            form=sZwPick[side];
            if(form<0 || form>=n)return 0;
            skin=sZwRoster[side].form[at][form];
        }else if(s->state==CHARSEL_ST_DONE){
            int code=gPortSelSkin[side];
            if(code<8)return 0;
            skin=(code-8)/4;color=PORT_COSTUME(code);
        }else skin=sZwSel[side];
        if(skin<0 || skin>=Port_SkinCount())return 0;
        mod=Port_SkinMod(skin);
        if(mod<0 || mod>=Port_ModCount())return 0;
        model=Port_SkinChara(skin);
        a[9]=Port_SkinCostumes(skin);
        if(color>=4 || color<0 || color>=a[9])return 0;
        a[6]=(zcount+6)/7;a[5]=sZwRow[side];first=a[5]-2;
        if(first>a[6]-5)first=a[6]-5;
        if(first<0)first=0;
        a[4]=at-first*7;a[5]=first;
        for(i=0;i<35;i++){
            j=first*7+i;
            a[18+i]=j<zcount?1024+j:MCHR_EMPTY;
            if(j<zcount)Arena_Art(sZwRoster[side].skin[j],out->art[i]);
        }
        for(i=0;i<n;i++){
            a[11+i]=1024+i;
            Arena_Art(sZwRoster[side].form[at][i],out->art[35+i]);
            if(sZwRoster[side].form[at][i]==skin)form=i;
        }
        Port_ModGetInfo(mod,&m);
        memcpy(out->name,m.white[0]?m.white:m.name,m.white[0]?sizeof m.white:sizeof m.name);
        memcpy(out->title,m.yellow,sizeof m.yellow);
        out->name[sizeof out->name-1]=0;out->title[sizeof out->title-1]=0;
    }else{
        if(s->state!=CHARSEL_ST_GRID && s->state!=CHARSEL_ST_FORM &&
           s->state!=CHARSEL_ST_ITEMSET && s->state!=CHARSEL_ST_COLOR &&
           s->state!=CHARSEL_ST_DONE)return 0;
        if((s->flags&CHARSEL_SIDE_CUSTOM) || (cell->id==MCHR_ZW && s->state!=CHARSEL_ST_DONE))return 0;
        model=s->state==CHARSEL_ST_DONE?s->picked:s->chara;
        if(model<0 || model>=250 || (model>=MCHR_RANDOM && model<=MCHR_EMPTY))return 0;
        a[9]=ChrTbl_WrapCostume(model,NULL);
        if(color==-2 && Bt4_DamageSlot(model)==-2)++a[9];
        else if(color<0 || color>=8 || color>=a[9])return 0;
        n=cell->formCount;if(n>7)n=7;
        for(i=0;i<n;i++){a[11+i]=cell->form[i];if(a[11+i]==model)form=i;}
        if(n<=0){n=1;a[11]=model;}
        a[54]=ChrTbl_GetCost(model);
    }
    if(model<0 || model>=250 || (model>=MCHR_RANDOM && model<=MCHR_EMPTY))return 0;
    out->damaged=outfitDamage[side] && (s->state==CHARSEL_ST_COLOR||s->state==CHARSEL_ST_DONE);
    a[2]=model;a[8]=color;a[10]=n;out->skin=skin;out->mod=mod;out->form=form;
    return 1;
}
static int rosterSolo,rosterTeamInput;
static ArenaPairFrame *rosterTeams;
static int rosterAllowed,rosterCanRead;
static int mapFighter[2]={-1,-1};
static void Arena_UpdatePair(void){
    static ArenaPairFrame frame;
    memset(&frame,0,sizeof frame);
    ArenaTarget *p=arenaTargets,*q=p+1;
    int i,show=rosterTeams?rosterAllowed:!(gCharSel->flags&(CHARSEL_STAGE_PHASE|CHARSEL_FLAG10));
    /* Let the native item editor own its modal overlay during detailed edits. */
    for(i=0;i<2;i++)if(!rosterTeams && gCharSel->side[i]){
        int st=gCharSel->side[i]->state;
        if(st==CHARSEL_ST_ITEMS || st==CHARSEL_ST_ITEMINFO || st==CHARSEL_ST_CUSTOM)show=0;
    }
    for(i=0;i<2;i++){
        ArenaSideFrame *f=&frame.p[i];
        ArenaTarget *t=p+i;
        if(rosterTeams)*f=rosterTeams->p[i];
        if(!show || !(rosterTeams?f->v[2]>=0:Arena_ReadSide(i,f))){t->key=t->visibleKey=t->mod=-1;t->age=t->exitTicks=0;continue;}
        mapFighter[i]=f->v[2];
        if(t->key<0 || t->model!=f->v[2] || t->skin!=f->skin || t->mod!=f->mod ||
           t->form!=f->form || t->color!=f->v[8]+4096*f->damaged){
            if(t->visibleKey>=0){t->exitTicks=4;Arena_Zip(0);}
            t->key=++arenaSerial;t->model=f->v[2];t->skin=f->skin;t->mod=f->mod;
            t->form=f->form;t->color=f->v[8]+4096*f->damaged;
        }
    }
    if(arenaBusy || (rosterTeams?rosterCanRead:(gCharSel->faceState!=CHARSEL_LOAD_READ && gCharSel->stageState==CHARSEL_LOAD_IDLE))){
        if(ChrView_PortInitDone()){
            arenaReady=1;
            Mm_ViewPair(p->key<0 && q->key>=0 && Mm_ViewKey()<0?0:p->key,p->key<0?0:p->model,p->key<0?0:p->color,p->key<0?-1:p->mod,q->key,q->model,q->color,q->mod,show);
            arenaBusy=Mm_ViewLoading() || Mm_ArenaReading();
        }else arenaBusy=1;
    }
    arenaShow=show;
    if(!show){Arena_Publish(NULL);return;}
    for(i=0;i<2;i++){
        ArenaTarget *t=p+i;
        if(arenaReady && t->key>=0 && (i?Mm_ArenaSecond():Mm_ViewKey())==t->key){
            if(t->visibleKey!=t->key){t->age=t->exitTicks=0;t->visibleKey=t->key;t->visibleModel=t->model;}
            frame.p[i].v[53]=1;
        }
        if(t->age<24)t->age++;
        if(t->visibleKey>=0){
            if(t->age==4)Arena_Zip(1);
            frame.p[i].v[55]=t->exitTicks?-t->exitTicks--:t->age;
        }
    }
    gArenaHide=!arenaReady || Mm_ViewKey()<0;
    Arena_PublishPair(&frame);
}
static void Arena_TickPair(void){
    Arena_VisualBegin();
    Arena_UpdatePair();
    Arena_VisualEnd();
}
static void Arena_DrawPair(void){
    extern int ModernPose(int);
    f32 place[2][3],yaw[2]; int i;
    if(!arenaReady)return;
    for(i=0;i<2;i++){
        ArenaTarget *t=arenaTargets+i;

        extern int Port_NetActive(void);
        place[i][0]=rosterSolo?688.f:(i?865.f:511.f);
        int turns=!Port_NetActive() && !rosterSolo && !rosterTeamInput && gCharSel && gCharSel->players!=1;
        unsigned pose=turns?(i==gCharSel->turn?(unsigned)ModernPose(0):0):(unsigned)ModernPose(i);
        f32 zoom=pose?(pose>>16)*.001f:1.f;
        yaw[i]=(i?3.93f:2.24f)+((short)(pose&65535))*.001f;
        place[i][1]=t->key<0||t->visibleKey<0||t->age<3?-3000.f:409.f;
        /* Reserve clearance below the title for hair, poses and the zoom control. */
        place[i][2]=(t->visibleModel==22?264.f:t->visibleModel==43?276.f:298.f)*zoom;
        if(place[i][2]>326.f)place[i][2]=326.f;
    }
    Arena_VisualBegin();
    Mm_ViewPairDraw(place[0],yaw[0],place[1],yaw[1]);
    arenaBusy=Mm_ViewLoading() || Mm_ArenaReading();
    Arena_VisualEnd();
}

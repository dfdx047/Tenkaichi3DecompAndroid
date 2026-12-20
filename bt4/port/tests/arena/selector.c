/* Exercise the actual CharSel reader with two Z skins sharing one template.
   No file I/O, no reimplementation of the state reader here. */
#include "../../../src/menu/menu_c_e.c"
#include <assert.h>
static CharSel sel;
static ArenaPairFrame published;
int gArenaHide;
u32 gRandState[RAND_N];
s32 gRandIndex;
unsigned long long gPortRandNext;
static int volume=30,calls,last;
int Port_Setting(const char *key,int fallback){return !strcmp(key,"arena_zip_volume")?volume:fallback;}
int Snd_PlaySeEx(unsigned bank,int id,int vol,int pan,int pitch){
    assert(bank==4 && id==32 && !pan);calls++;last=vol;return 1;
}
void Port_ArenaArtPath(int m,char *dst){snprintf(dst,700,"mod-%d",m);}
int Port_SkinCount(void){return 2;}
int Port_ModCount(void){return 5;}
int Port_SkinMod(int skin){assert(skin==0 || skin==1);return skin+3;}
int Port_SkinChara(int skin){(void)skin;return 6;}
int Port_SkinCostumes(int skin){(void)skin;return 4;}
int ChrTbl_WrapCostume(int model,int *c){(void)model;(void)c;return 8;}
int ChrTbl_GetCost(int model){(void)model;return 5;}
void Port_ModGetInfo(int id,PortModInfo *out){
    *out=(PortModInfo){0};
    snprintf(out->white,sizeof out->white,"%s",id==3?"Goku Af SSJ9 de un Alma Entera":"Goku AF");
    snprintf(out->yellow,sizeof out->yellow,"%s",id==3?"SSJ9 De un Alma Entera":"SSJ 10 Poder Prohibido");
}
void Arena_PublishPair(const ArenaPairFrame *p){published=*p;}
void Arena_Publish(const int *p){assert(!p);published=(ArenaPairFrame){0};}
int ChrView_PortInitDone(void){return 1;}
int Mm_ViewLoading(void){return 0;}
int Mm_ArenaReading(void){return 0;}
static int first=-1,second=-1;
int Mm_ArenaSecond(void){return second;}
int Mm_ViewKey(void){return first;}
void Mm_ViewPair(int k,int c,int o,int m,int k2,int c2,int o2,int m2,int rested){
    if(!rested)return;
    assert(m==arenaTargets[0].mod && m2==arenaTargets[1].mod);
    assert(o>=0 && o<8 && o2>=0 && o2<8);
    first=k;second=k2;
}
int main(void){
    arenaOwnBank=1;Arena_Zip(1);assert(last==19 && calls==1);
    Arena_Zip(1);assert(calls==1);
    arenaQuiet=0;volume=0;Arena_Zip(0);assert(calls==1);
    volume=150;Arena_Zip(0);assert(last==47 && calls==2);
    arenaOwnBank=0;puts("Teleport levels, mute and overlap guard OK");
    gCharSel=&sel;
    sel.faceState=sel.stageState=CHARSEL_LOAD_IDLE;
    for(int i=0;i<2;i++){
        sel.cells[i]=sel.grid[i];sel.side[i]=&sel.sideData[i];
        sel.masterCount[i]=7;sel.rows[i]=1;
        sel.grid[i][0].id=6;sel.grid[i][1].id=MCHR_ZW;
        sel.side[i]->chara=6;sZwRoster[i].count=2;
        for(int j=0;j<2;j++){
            sZwRoster[i].skin[j]=sZwRoster[i].form[j][0]=j;
            sZwRoster[i].forms[j]=1;
        }
    }
    Arena_ResetPair();Arena_TickPair();
    for(int marker=161;marker<=163;marker++){
        sel.side[1]->col=2;sel.grid[1][2].id=marker;
        Arena_TickPair();
        assert(arenaShow && published.p[1].tile==marker-159 && published.p[1].v[2]<0 && arenaTargets[1].visibleKey<0);
    }
    sel.side[1]->col=0;Arena_TickPair();
    puts("Random, locked and password tiles stay in Modern Roster with no fighter");
    int normal=first;
    assert(normal>0 && second>0 && arenaShow);
    sel.side[1]->col=1;Arena_TickPair();
    assert(published.p[1].tile && first==normal && arenaShow);
    sel.side[1]->state=PORT_ST_ZW;sZwCol[1]=1;Arena_TickPair();
    int selected=second;
    assert(first==normal && published.p[1].mod==4);
    sel.side[0]->col=1;sel.side[0]->state=PORT_ST_ZW;Arena_TickPair();
    assert(published.p[0].art[35][4]!=published.p[1].art[35][4]);
    assert(first!=normal && second==selected && published.p[0].mod==3);
    assert(published.p[0].v[2]==published.p[1].v[2]);
    sel.side[1]->state=CHARSEL_ST_DONE;
    gPortSelSkin[1]=PORT_SKIN_CODE(1,3);Arena_TickPair();
    assert(second!=selected && published.p[1].v[8]==3 && published.p[1].skin==1);
    selected=second;
    sel.side[0]->state=PORT_ST_ZWFORM;sZwPick[0]=5;Arena_TickPair();
    assert(second==selected && published.p[0].v[2]==-1);
    sZwPick[0]=0;sZwCol[0]=1;Arena_TickPair();
    assert(second==selected && published.p[0].mod==4);
    sel.flags=CHARSEL_STAGE_PHASE;Arena_TickPair();assert(!arenaShow);
    sel.flags=0;sel.side[0]->state=CHARSEL_ST_GRID;Arena_TickPair();
    assert(arenaShow && published.p[0].tile && published.p[1].skin==1);
    puts("CharSel pair: grid, Z, shared template, outfit, invalid form, stage and return OK");
}

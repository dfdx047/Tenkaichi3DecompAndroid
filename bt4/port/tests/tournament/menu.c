/* Drive the actual menu's per-frame handlers with synthetic button presses. */
#include "../../../src/menu/port_tbo.c"
#include <assert.h>
static int exits,points,dir;
int main(void){
    static TboScreen test;
    sTb=&test; sTb->mode=TB_BRACKET;
    sTbLv.owner=1; sTbLv.state=2; sTbLv.mode=1; sTbLv.tour=1;
    sTbLv.tourSize=2; sTbLv.tourA[0]=0; sTbLv.tourB[0]=1;
    sTbLv.tourChoose=sTbLv.tourOn=-1; sTbLv.tourMe=0;
    assert(Tb_LobbyNews() && sTb->lbPop==LB_POP_LEAVE && sTb->lbPopCur==1);
    gPad[0].gamePressed=PADG_CROSS;
    Tb_LobbyPopUpdate();
    assert(!exits);
    puts("OK   |  Salir / No por defecto / sala conservada");
    sTb->lbPopCur=0;
    Tb_LobbyPopUpdate();
    assert(exits==1);
    puts("OK   |  Salir / Si confirmado / una salida");
    Tb_BracketOpen();
    gPad[0].gamePressed=PADG_SQUARE;
    Tb_BracketUpdate(1);
    assert(sTb->brAward && sTb->brCur==2);
    dir=-1; gPad[0].gamePressed=0; Tb_BracketUpdate(1);
    dir=0; gPad[0].gamePressed=PADG_CROSS; Tb_BracketUpdate(1);
    assert(!points && sTb->brAward==2);
    Tb_BracketUpdate(1);
    assert(points==1 && !sTb->brAward);
    puts("OK   |  Cuadrado / jugador B / doble confirmacion");
    sTbLv.tourScore=4;
    assert(!strcmp(Tb_BracketActName(BR_ACT_READY),"Fight Again"));
    puts("OK   |  Serie abierta / opcion Volver a pelear");
}
Pad gPad[PAD_COUNT];
void Port_LobbyDo(int act,int a,int b){if(act==LOBBY_LEAVE)exits++;}
void Port_LobbyAward(int side,int m,unsigned gen,int score){assert(side==1 && !m && !score);points++;}
int Port_NetSessionsEnded(void){return 1;}
int Port_NetTakeTournamentExit(void){return 1;}
void PortTbo_TextMode(int active){}
void PortTbo_CommunityBounds(int active,float a,float b,float c,float d){}
s32 Snd_PlaySe(u32 a,s32 b){return 0;}
void Ps_Copy(char *d,const char *s,s32 n){snprintf(d,n,"%s",s);}
s32 Ps_Move(s32 *cur,s32 count){return 0;}
s32 Ps_Side(void){return dir;}
void Ps_Prompt(s32 kind,char *label){}
int Port_LobbyExportBracket(void){return 0;}

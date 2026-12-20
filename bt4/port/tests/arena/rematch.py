"""Production rematch logic with synthetic object list, fake IO/GS and two independent timelines."""
from pathlib import Path
from tempfile import TemporaryDirectory
import subprocess
root=Path(__file__).resolve().parents[3]
def block(path,start,stop='\n}'):
    body=(root/path).read_text()
    i=body.index(start)
    return body[i:body.index(stop,i)+(2 if stop=='\n}' else 0)]+'\n'
c=r'''
#include <assert.h>
#include <stdio.h>
#include <string.h>
#include "sys/rand.h"
u32 gRandState[RAND_N],gRandMag01[2]={0,RAND_MATRIX_A};
s32 gRandIndex;
unsigned long long gPortRandNext;
int net=1,tag;
unsigned seed=0xdec16;
int Port_NetActive(void){return net;}
int TagBattle_Network(void){return tag;}
unsigned Port_NetSeed(void){return seed;}
'''
c+=block('port/src/plat_sys.c','void Port_Srand(','\n}') # also includes Port_Rand
c+=block('src/sys/rand.c','void Rand_Seed(','void Rand_Init(')
c+=r'''
#include "battle/duel_round.inc"
#include "menu/arena_random.inc"
typedef struct BtlObjNode {struct BtlObjNode *link;int id;struct {int active;} obj;} BtlObjNode;
BtlObjNode nodes[12];
#define BtlObj_GetUsedList() nodes
#define List_GetHead(x) (x)
#define List_GetNext(x) (*(x))
int gArenaViewer=1, sMvHand,sMvPitch,sMvShown,sMvRequested,arenaPairCanRead;
int gArenaPublished,gArenaStale,arenaDisplayed,arenaWanted,sMvExtraKey,arenaSecondModel;
int init,blanks,cancel,hidden,fence,terminated,cleared;
struct {int reading;} sMmExtra[1];
void *gPortTPose,*gChrView;
void sceGsSyncPath(int a,int b){fence=1;}
int ChrView_PortStageReady(void){return init;}
int ChrView_PortInitDone(void){assert(0);return 0;}
int ChrView_IsLoading(void){return 1;}
void File_CancelRequests(void){assert(fence);cancel=1;}
void ChrView_Hide(void){assert(init&&cancel);hidden++;}
void Mm_ExtrasTerm(void){assert(cancel&&!sMmExtra[0].reading);}
void Job_Clear(void){cleared=1;}
void Port_ModPreview(int i){assert(i==-1);}
void ChrView_PortTermKeepMusic(void){assert(cleared&&cancel);terminated=1;}
void Job_Run(void){assert(0);}
void Gfx_BeginFrame(void){}
void Gfx_EndFrame(int n){blanks+=n;}
void Dma_Flush(void){}
void File_Stub264D90(void){}
'''
c+=block('src/battle/btl_obj.c','void BtlObj_ArenaPair(')
c+=block('src/menu/port_modmgr.c','void Mm_ViewClose(')
c+=r'''
static unsigned timeline[128][6];
static unsigned draw(void){return Rand_Next()^(unsigned)Port_Rand();}
static void check(int peer,int r,int i){
    unsigned value=draw();
    if(!peer)timeline[r][i]=value;else assert(value==timeline[r][i]);
}
static void play(int peer){
    net=0;Duel_EnterRound(1);net=1;
    Rand_Seed(45);Port_Srand(70);
    for(int r=0;r<128;r++){
        if(r%3!=2){
            Duel_EnterRound(1);
            arenaIsolate=peer;
            Arena_RandomCopy(&arenaVisual,0);
            for(int i=0;i<4;i++){
                if(peer){
                    Arena_VisualBegin();
                    for(int j=0;j<17*r+i;j++)draw();
                    Arena_VisualEnd();
                }
                check(peer,r,i);
            }
        }
        u32 before=sDuelRounds;
        Duel_EnterRound(0);
        assert(sDuelRounds==before+1);
        check(peer,r,4);
        for(int i=0;i<300;i++)draw();
        check(peer,r,5);
        if(peer)for(int j=0;j<r+1;j++)draw();
    }
}
int main(void){
    for(int k=0;k<12;k++){nodes[k].id=k;nodes[k].link=k==11?NULL:&nodes[k+1];}
    for(int i=-1;i<12;i++)for(int j=-1;j<12;j++){
        for(int k=0;k<12;k++)nodes[k].obj.active=1;
        BtlObj_ArenaPair(i,j);
        for(int k=0;k<12;k++)assert(nodes[k].obj.active==(k==i||k==j));
    }
    puts("169 pairs with 12 occupied objects: only committed IDs active");
    for(int i=0;i<1000;i++){
        gChrView=nodes;init=i&1;sMmExtra[0].reading=(i>>1)&1;
        cancel=hidden=fence=terminated=cleared=0;arenaDisplayed=sMvShown=sMvRequested=4;
        Mm_ViewClose();
        assert(!blanks&&terminated&&hidden==init&&arenaDisplayed==-1&&sMvShown==-1&&sMvRequested==-1);
    }
    puts("1000 closes including incomplete stage / pending reads: 0 emulated blanks");
    play(0);play(1);
    puts("128 rounds on two simulated paths: select, direct restart, unequal visual RNG loads OK");
    tag=1;unsigned long long old=gPortRandNext;Duel_EnterRound(0);
    assert(!sDuelRounds&&old==gPortRandNext);
    tag=0;seed=0;Duel_EnterRound(0);Duel_EnterRound(0);assert(old==gPortRandNext);
    puts("tag and zero seed exclusions OK");
}
'''
with TemporaryDirectory() as d:
    exe=Path(d)/'again'
    subprocess.run(['gcc','-std=gnu11','-O2','-fsanitize=undefined','-fno-sanitize-recover=all',
                    '-I'+str(root/'include'),'-I'+str(root/'src'),'-x','c','-','-o',exe],input=c,text=True,check=True)
    subprocess.run([exe],check=True)

"""Extract and exercise the actual camera branches, with fake battle and view I/O."""
from pathlib import Path
from tempfile import TemporaryDirectory
import subprocess
p=Path('src/battle/btl_cam.c').read_text()
body=p[p.index('static void BtlCam_PortMods('):]
body=body[:body.index('\n}')+2]
free=p[p.index('static s32 BtlCam_PortFreeCamera(s32 selected) {'):]
free=free[free.index('    if(gPortResim){'):free.index('    PortSpectator_SetInputActive')]
src='''
#include <stdio.h>
#include <assert.h>
#include "bt4_damage.h"
#include "bt4_catalog.h"
typedef int s32;typedef unsigned u32;
typedef struct {int index,pos,rot;} BtlCamView;
static int stage=5,spec,mods=1,advances,shown;
static int sPortFreeCamLive=1,sPortFreeCamMode=1,gBtlCam=1;
static struct {int view;} sPortFreeCam={81};
void View_Apply(int *p,int i){shown=*p;}
struct Pose{int valid,modified,side,obj,zoom,stage,pos,rot;unsigned blank;};
static struct Pose sPortCameraPose[2];
int gPortResim,sPortZoomView[2];
u32 gPortLiveBlanks=33;
int Battle_GetStage(void){return stage;}
int PortSpectator_Mode(void){return spec;}
int Mods_WantCamera(void){return mods;}
int Mods_SplitScreen(void){return 0;}
int Port_PresentationSplitDrawing(int i){return 0;}
void Port_NaturalFightCamera(int i,int p,int r){advances++;}
int Port_ModsCamera(int s,int o,int p,int r,int paused){advances++;return mods;}
int Port_ModsCamZoom(int i){return 925;}
int Port_ModsCamCollide(int i){return 0;}
void BtlCam_PortCollide(BtlCamView*v,int i){assert(0);}
void BtlCam_SmoothOnline(BtlCamView*v,int obj){v->pos+=72;v->rot+=11;}
struct Work{int flags;} work;
#define Battle_GetWork() (&work)
#define BATTLE_FLAG_PAUSE 1
''' +body+'''
int check_free(int mode){
''' + free+'''
return 0;
}
int main(){
 for(int k=0;k<2;k++){
    BtlCamView v={k,10+k,3};
    gPortResim=0;
    BtlCam_PortMods(&v,k,k+3);
    gPortResim=1;
    int initial=advances;
    for(int n=1;n<=64;n++)for(int step=0;step<n;step++){
       v.pos=v.rot=sPortZoomView[k]=0;
       BtlCam_PortMods(&v,k,k+3);
       assert(v.pos==82+k && v.rot==14 && sPortZoomView[k]==925 && advances==initial);
       shown=0;assert(check_free(1)==1 && shown==81);
       assert(check_free(0)==0 && check_free(2)==0);
    }
    v.pos=1;BtlCam_PortMods(&v,k,123);assert(v.pos==1);
    stage++;BtlCam_PortMods(&v,k,k+3);assert(v.pos==1);stage--;
    mods=0;BtlCam_PortMods(&v,k,k+3);assert(v.pos==1);mods=1;
 }
 puts("PASS 4160 camera steps, depths 1..64, both sides, zoom, spectator, switches, stale object/stage guards");
 int extra=0,keep=0;
 for(int i=0;i<250;i++){
    int count=Bt4_DamageSlot(i),known=0;
    for(int j=0;j<8;j++)if(Bt4_IsDamage(i,j)&&j!=count)known++;
    if(known){keep++;assert(count==-1);}
    if(count==-1)continue;
    extra++;assert(Bt4_DamageBase(i,count)>=0);
    if(count==-2){
       for(int c=1;c<=9;c++){
         /* R5 toggles damage separately. Color navigation wraps within the real slots. */
         assert(Bt4_Cycle(i,0,c,-1)==c-1 && Bt4_Cycle(i,c-1,c,1)==0);
         assert(Bt4_Cycle(i,-2,c,1)==0 && Bt4_Cycle(i,-2,c,-1)==0);
         for(int j=0;j<c;j++)assert(Bt4_Cycle(i,Bt4_Cycle(i,j,c,1),c,-1)==j);
       }
    }else assert(count>=1&&count<8);
 }
 assert(extra==208&&keep==27);
 printf("PASS %d new damage entries and %d preserved, no duplicated slots\\n",extra,keep);
}
'''
with TemporaryDirectory() as d:
 out=Path(d)/'probe'
 subprocess.run(['cc','-std=gnu11','-Wno-pointer-to-int-cast','-Iport/include','-x','c','-','-o',out],input=src.encode(),check=True)
 subprocess.run([out],check=True)

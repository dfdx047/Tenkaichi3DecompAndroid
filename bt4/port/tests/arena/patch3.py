"""Test production controls, camera fit and audio routing with synthetic devices and banks."""
from pathlib import Path
import tempfile,subprocess
root=Path(__file__).resolve().parents[3]
def part(name,a,b=None):
    src=(root/name).read_text()
    pos=src.index(a)
    return src[pos:src.index(b or '\n}',pos)+(0 if b else 2)]+'\n'
gs='port/src/gs/'
code=r'''
#include <algorithm>
#include <atomic>
#include <cassert>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <cmath>
#include "gs_voice_files.h"
using std::max;
using f32=float;
struct MmCharaInfo {float dist;};
static int owner=-1, spectator, sOpen, buttons;
struct PortStickView {float raw[2][2];};
static float sticks[2];
static void PortInput_StickView(int i,PortStickView*v){v->raw[1][0]=sticks[i];}
int Port_NetActive(){return owner>=0;}
int Port_NetMe(){return owner;}
int Port_NetSpectating(){return spectator;}
struct Vec{float x=0,y=0;};
struct Io{Vec MousePos,MouseDelta;float DeltaTime=.03f,MouseWheel=0;} input;
namespace ImGui{
Io& GetIO(){return input;}
bool IsMouseClicked(int){return buttons;}
bool IsMouseDown(int){return buttons;}
bool IsMouseDoubleClicked(int){return false;}
}
#define ImClamp std::clamp
#define ImMax std::max
int gUiPresentX=0,gUiPresentW=1920;
#define SAVE_FLAG_ALT_VOICE 1
struct Save{int flags=1;} save,*gSaveData=&save;
int sVoiceAlt=0;
FILE *Port_BankFopen(const char*,const char*){return fopen("/dev/null","rb");}
'''
code+=part(gs+'ui.cpp','static std::atomic<int> modernPose','#include "arena_ui.inc"')
code+=part(gs+'arena_ui.inc','static std::atomic<bool> arenaFull','extern "C" void Arena_PublishPair')
code+=part('src/menu/port_modmgr.c','static f32 Arena_FitScale')
code+=part('src/sys/adx.c','int Port_LiveVoiceAlt(')
code+=part(gs+'net.c','static int own_voice_alt(')
code+=part(gs+'net.c','int Port_NetVoiceAlt(')
code+=part(gs+'net.c','int Port_PlayJapanese(')
code+=part(gs+'snd_adx.c','static const char *voice_own_path')
code+=r'''
int main(){
  auto turn=[](int i){return (short)ModernPose(i);};
  for(owner=0;owner<2;owner++){
    sticks[0]=1;sticks[1]=-1; modernControls(true);
    assert(turn(owner)>0 && !turn(1-owner));
    int prev=turn(owner);sticks[0]=0;buttons=1;
    input.MousePos.x=owner?10:1890;input.MouseDelta.x=45;input.MouseWheel=1;
    modernControls(true);
    assert(turn(owner)>prev && !ModernPose(1-owner) && (ModernPose(owner)>>16)>1000);
    buttons=0;input.MouseWheel=0;
  }
  owner=-1;sticks[0]=1;modernControls(true);assert(turn(0)>0&&turn(1)<0);
  modernControls(false);assert(!ModernPose(0)&&!ModernPose(1));
  puts("PASS local controllers + host/join stick, zoom, mouse over rival, session reset");
  for(int w:{540,800,1000,1280,1440,1920,2560,3440,5120})for(int h:{540,720,1024,1080,1200,1440,1920}){
    arenaFull=false;assert(!Arena_AspectMilli());assert(fabs(Arena_PresentAspect(w,h,1333)-1.333f)<.0001f);
    arenaFull=true;assert(fabs(Arena_PresentAspect(w,h,1333)*h-w)<.001f);
    assert(abs(Arena_AspectMilli()-round(1000.f*w/h))<=1);
  }
  for(float a:{1.f,3.f,9.f,40.f})for(float b:{1.f,3.f,9.f,40.f})for(float h:{.18f,.32f,.39f,.425f}){
    MmCharaInfo info{b};float dist=a*.647f/.38f;
    float s=Arena_FitScale(1.f,dist,h,&info,0.f);
    assert(fabs(s*b*.647f/dist-h)<1e-5);
  }
  puts("PASS 63 viewport transitions + 64 camera scale combinations");
  char buf[512];
  auto check=[&](const char*from,const char*to){assert(!strcmp(voice_own_path(from,buf,sizeof buf),to));};
  save.flags=1;assert(!own_voice_alt());check("pzs4us0/25002.bin","pzs4us0/25002.bin");
  save.flags=0;assert(own_voice_alt());check("pzs4us0/25002.bin","pzs4us0/00002.bin");
  check("pzs4us0/50001.bin","pzs4us0/25001.bin");check("pzs4us0/00002.bin","pzs4us0/00002.bin");
  check("pzs4us1/02416.bin","pzs4us1/02360.bin");check("pzs4us2/31372.bin","pzs4us2/30000.bin");
  check("pzs4us3/15000.bin","pzs4us3/00000.bin");check("pzs4us3/29999.bin","pzs4us3/14999.bin");
  sVoiceAlt=own_voice_alt();owner=1;save.flags=1;check("pzs4us0/25002.bin","pzs4us0/00002.bin");
  owner=-1;check("pzs4us0/25002.bin","pzs4us0/25002.bin");
  puts("PASS live menu switch, host-independent audio, 4 partitions, no double conversion");
}
'''
with tempfile.TemporaryDirectory() as d:
    exe=Path(d)/'probe'
    subprocess.run(['g++','-x','c++','-std=c++17','-fsanitize=undefined','-fno-sanitize-recover=all','-I',str(root/gs),'-','-o',exe],input=code,text=True,check=True)
    subprocess.run([exe],check=True)

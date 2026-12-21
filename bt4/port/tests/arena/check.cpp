#include <initializer_list>
#include "imgui.h"
#include "imgui_internal.h"
#include <mutex>
#include <cassert>
#include <cmath>
#include <cstdio>
#include <cstring>
#include <cstdlib>
struct SDL_GPUTexture {};
static ImFont *sFontBold;
static int gUiPresentX=12,gUiPresentY=8,gUiPresentW,gUiPresentH,language;
static int f1_language(){return language;}
static bool Port_ProfileRosterName(int,char *out,int n){
    snprintf(out,n,"Nombre largo de prueba para el selector, Transformación de prueba");
    return true;
}
extern "C" int Port_PortraitRGBA(const char*,unsigned char*){return 0;}
static int attempts;
static bool Port_ProfileRosterPortrait(int,unsigned char*){++attempts;return false;}
static SDL_GPUTexture tex;
static int live;
static SDL_GPUTexture* Ui_Texture(unsigned char *p,int w,int h){
    assert(w>=16 && w<=256 && w==h && !p[3] && p[((h/2)*w+w/2)*4+3]==255);
    free(p);assert(++live==1);return &tex;
}
static void Ui_TextureFree(SDL_GPUTexture *t){assert(t==&tex && --live==0);}
static int padStyle=-1, footerButtons;
extern "C" int PortInput_XboxGlyphs(int side){if(padStyle<0)return side==1;assert(side==0);++footerButtons;return padStyle;}
#include "arena_ui.inc"
extern "C" int PortStages_Count(){return 0;}
extern "C" int PortSongs_Count(){return 0;}
extern "C" const char *PortStages_Name(int){return "";}
extern "C" const char *PortSongs_Name(int){return "";}
extern "C" void Port_ArenaRatings(int,int *a,int *m){*a=language?12345:-1;*m=language?98765:-1;}
int main(){
    ImGui::CreateContext();
    auto &io=ImGui::GetIO();io.IniFilename=nullptr;
    unsigned char *pixels; int w,h;
    io.Fonts->GetTexDataAsRGBA32(&pixels,&w,&h);
    const int sizes[][2]={{320,240},{800,600},{960,640},{1366,768},{1280,800},{1680,1050},{2048,1080},{2560,1440},{3840,1600},{3840,1080},{5120,2160},{7680,2160},{7680,4320},{5120,1440},{1920,540},{1280,1024},{1000,1000},{900,1600},{640,480},{1024,768},{1280,720},{1439,810},{1920,1080},{1920,1200},{2560,1080},{3440,1440},{3840,2160}};
    int cases=0;
    for(auto &size:sizes){
        gUiPresentW=size[0];gUiPresentH=size[1];
        io.DisplaySize=ImVec2(size[0]+24,size[1]+16);
        for(language=0;language<3;++language)for(int side:{0,1})for(int phase:{0,1,2,5})for(int loaded:{0,1})for(int fx=-4;fx<=14;++fx){
            int a[56]={1,side,6,phase,34,11,12,3,7,8,7},copy[56];
            for(int i=0;i<7;++i)a[11+i]=i;
            for(int i=0;i<35;++i)a[18+i]=i+10;
            a[52]=256;a[53]=loaded;a[54]=12;a[55]=fx;
            Arena_Publish(a);assert(arenaRead(copy)&&!memcmp(a,copy,sizeof a));
            attempts=0;
            ImGui::NewFrame();arenaDraw(copy);ImGui::Render();
            assert(attempts==3);
            auto *d=ImGui::GetDrawData();assert(d->TotalVtxCount>0);
            for(auto *list:d->CmdLists)for(auto &v:list->VtxBuffer){
                float x=v.pos.x-gUiPresentX,y=v.pos.y-gUiPresentY;
                assert(std::isfinite(x)&&std::isfinite(y));
                assert(x>=-1 && x<=size[0]+1 && y>=-1 && y<=size[1]+1);
            }
            arenaClear();Arena_Publish(nullptr);assert(!arenaRead(copy));++cases;
        }
        printf("%d x %d OK (%d cumulative)\n",size[0],size[1],cases);
        for(language=0;language<3;language++)for(int focus=0;focus<3;focus++)for(int style:{0,1}){
            padStyle=style;footerButtons=0;
            ArenaPairFrame m={};
            m.map.visible=1;m.map.focus=focus;m.map.stage=79;
            for(int i=0;i<6;i++)m.map.grid[i]=75+i;
            for(int i=0;i<5;i++)m.map.tracks[i]=215+i;
            ImGui::NewFrame();arenaDrawPair(m);ImGui::Render();
            assert(footerButtons==2);padStyle=-1;
            for(auto *l:ImGui::GetDrawData()->CmdLists)for(auto &v:l->VtxBuffer){
                assert(v.pos.x>=gUiPresentX-1 && v.pos.x<=gUiPresentX+size[0]+1);
                assert(v.pos.y>=gUiPresentY-1 && v.pos.y<=gUiPresentY+size[1]+1);
            }
        }
        int dual=0;
        for(language=0;language<3;language++)for(int p:{0,1,2,5,7,64,65})for(int q:{0,1,2,5,7,64,65})for(int mask=0;mask<4;mask++){
            ArenaPairFrame frame={},copy={};
            int a[56]={};
            for(int i=0;i<2;i++){
                auto &f=frame.p[i];
                bool mod=mask&(1<<i);
                f.skin=mod?i:-1;f.mod=mod?100+i:-1;
                f.v[0]=1;f.v[1]=i;f.v[2]=6;f.v[3]=i?q:p;
                f.v[4]=i;f.v[6]=12;f.v[7]=i;f.v[8]=i?7:0;f.v[9]=i?8:1;f.v[10]=mod?1:7;
                for(int j=0;j<35;j++)f.v[18+j]=mod?(j<2?1024+j:164):j;
                if(!mod)f.v[18+i]=256;
                for(int j=0;j<7;j++)f.v[11+j]=mod?1024:j;
                strcpy(f.name,i?"Goku AF":"Goku Af SSJ9 de un Alma Entera");
                strcpy(f.title,i?"SSJ 10 Poder Prohibido":"SSJ9 De un Alma Entera");
            }
            Arena_PublishPair(&frame);
            assert(arenaRead(a,&copy) && !a[0] && !memcmp(&frame,&copy,sizeof copy));
            attempts=0;
            ImGui::NewFrame();arenaDrawPair(copy);ImGui::Render();
            assert(attempts==(mask==3?0:3));
            auto *d=ImGui::GetDrawData();assert(d->TotalVtxCount>0);
            for(auto *list:d->CmdLists)for(auto &v:list->VtxBuffer){
                float x=v.pos.x-gUiPresentX,y=v.pos.y-gUiPresentY;
                assert(std::isfinite(x)&&std::isfinite(y));
                assert(x>=-1 && x<=size[0]+1 && y>=-1 && y<=size[1]+1);
            }
            // Measure the rendered panel outline, including compact and mixed rosters.
            float lo[2]={1e6,1e6},hi[2]={},top[2]={1e6,1e6},bot[2]={};
            for(auto *list:d->CmdLists)for(auto &v:list->VtxBuffer){
                if(v.col!=IM_COL32(6,15,30,232))continue;
                float x=v.pos.x-gUiPresentX,y=v.pos.y-gUiPresentY;
                int side=x>size[0]*.5f;
                lo[side]=ImMin(lo[side],x);hi[side]=ImMax(hi[side],x);
                top[side]=ImMin(top[side],y);bot[side]=ImMax(bot[side],y);
            }
            assert(fabsf(lo[0]+hi[1]-size[0])<.01f && fabsf(lo[1]+hi[0]-size[0])<.01f);
            assert(top[0]==top[1] && bot[0]==bot[1]);
            arenaClear();Arena_Publish(nullptr);assert(!arenaRead(a,&copy));++dual;
        }
        printf("Pair mirrored edges %dx%d OK (%d)\n",size[0],size[1],dual);
    }
    // Exercise every aspect_milli used from 4:3 through 32:9, including
    // in-flight changes of size, team edit, map reveal and music focus.
    int swept=0;
    for(int ratio=1333;ratio<=3556;++ratio){
        gUiPresentW=ratio;gUiPresentH=1000;
        io.DisplaySize=ImVec2(ratio+24,1016);
        language=ratio%3;
        for(int step=0;step<5;++step){
            ArenaPairFrame f={};
            for(int i=0;i<2;i++){
                auto &s=f.p[i];s.skin=-1;s.team=1;s.count=5;s.cursor=(ratio+i)%6;
                s.v[0]=1;s.v[1]=i;s.v[2]=6;s.v[3]=(i==step)?6:5;
                s.v[18]=256;s.v[9]=4;s.v[10]=1;s.damaged=i;
                for(int k=0;k<5;k++)s.ids[k]=k+1;
            }
            if(step>=2){
                auto &m=f.map;m.visible=1;m.focus=step-2;m.clock=ratio%60;
                m.age=ratio%15;m.ready=ratio%2;m.stage=46;m.rows=11;m.row=6;
                m.count=99;m.cursor=21;m.moveAge=ratio%10;m.dir=ratio%2?1:-1;
                m.focusAge=ratio%15;m.exitTick=step==2?ratio%21:0;
                for(int k=0;k<6;k++)m.grid[k]=74+k;
            }
            ImGui::NewFrame();arenaDrawPair(f);ImGui::Render();
            auto *d=ImGui::GetDrawData();assert(d->TotalVtxCount>0);
            for(auto *l:d->CmdLists)for(auto &v:l->VtxBuffer){
                float x=v.pos.x-gUiPresentX,y=v.pos.y-gUiPresentY;
                assert(std::isfinite(x)&&std::isfinite(y));
                if(x< -1 || x>ratio+1 || y< -1 || y>1001)fprintf(stderr,"bounds %d %d %f %f\n",ratio,step,x,y);
                assert(x>=-1 && x<=ratio+1 && y>=-1 && y<=1001);
            }
            arenaClear();++swept;
        }
    }
    printf("PASS %d responsive frames across 2224 aspect settings\n",swept);
    ImGui::DestroyContext();
}

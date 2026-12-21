from pathlib import Path
from tempfile import TemporaryDirectory
import subprocess
s=Path("src/battle/view_b.c").read_text()
src=r"""
#include <stdio.h>
#include <string.h>
#include <assert.h>
typedef int s32;typedef float f32;
typedef struct {float mul[4],add[4],x,y;} TextBoxClipProp;
#include "menu/tbo_art.h"
#define PS_PLAIN 0x808080
int team; int langTest,xbox,lines,aspect,side,icons,pieces;float edge,baseline;typedef unsigned int u32;
#define Ps_Tint(x) (x)
int Port_MenusWide(void){return aspect>1333;}
int Port_MenuPartNow(void){return (side?3:2)+3*team;}
int Port_PageAspectMilli(void){return aspect;}
int PortTbo_TextId(const char *s,int k){return 1;}
int PortTbo_TextInfo(int id,int what){return langTest==2?21500:13500;}
void Ps_SpriteScreen(int id,float x,float y,float r,float bot,float a,float b,float c,float d,int tint,int alpha){
 assert(x>=0 && r>x && r<=512 && bot<=69 && alpha==128);
 if(id==TBO_KIT_STEEL){
  assert(y-baseline>=7 && bot-y==24);
  if(pieces)assert(x==edge);
  edge=r;pieces++;return;
 }
 assert(pieces==3 && bot-y>=22 && tint>PS_PLAIN);
 assert(id==(xbox?TBO_BTN_XBOX_X:TBO_BTN_SQUARE));
 assert(x>=0 && r>x && r<=512 && y>=46 && bot<=70 && alpha==128);icons++;
}
int Port_GameProfileLanguage(void){return langTest;}
int Port_GameProfileEnglish(void){return langTest==1;}
int PortInput_XboxGlyphs(int player){assert(player==side);return xbox;}
#define Ps_Rgba(...) 1
void Gfx_AddDefaultEnv(){}
char last[200],label[100];
void Bt4Costume_Line(char *text,float x,float y,float cap,float width,int a,int b,int alpha){
 assert(alpha>0);lines++;strcpy(last,text);
 if(lines==2){assert(strstr(text,"Logo de Kaiosama") && strstr(text,"1/8"));baseline=y;}
 if(lines==3){assert(y-baseline>=23);strcpy(label,text);}
}
"""
src+=s[s.index('typedef struct Bt4CostumeCaption'):s.index('} Bt4CostumeCaption;')+20]
i=s.index('static void Bt4Costume_DrawCaption')
src+=s[i:s.index('\n}',i)+2]
src+=r"""
int main(){
 TextBoxClipProp prop={0};prop.mul[3]=1;
 Bt4CostumeCaption c={0};c.number=1;c.total=8;strcpy(c.name,"Logo de Kaiosama");
 for(team=0;team<2;team++)for(side=0;side<2;side++)for(aspect=1000;aspect<=3600;aspect+=100)for(langTest=0;langTest<3;langTest++)for(xbox=0;xbox<=1;xbox++)for(c.damage=0;c.damage<=1;c.damage++){
  prop.x=(side?410:102)-24;c.player=side;pieces=icons=0;lines=0;Bt4Costume_DrawCaption(&c,&prop);
  assert(lines==4 && icons==1 && !strchr(last,'['));
  assert(strstr(label,langTest==0?"Ropas dañadas":langTest==1?"Damaged clothes":"Roupas danificadas"));
  assert(strstr(last,c.damage?(langTest==0?"Sí":langTest==1?"Yes":"Sim"):(langTest==2?"Não":"No")));
  puts(last);
 }
}
"""
with TemporaryDirectory() as d:
 subprocess.run(['gcc','-Iinclude','-x','c','-','-o',d+'/test'],input=src,text=True,check=True)
 subprocess.run([d+'/test'],check=True)

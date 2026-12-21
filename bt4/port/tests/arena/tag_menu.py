from pathlib import Path
from tempfile import TemporaryDirectory
import subprocess,re
src=Path('src/menu/port_tbo.c').read_text()
for removed in ['TB_TAG_BATTLE_RULES','TAG_OFF_BATTLE_RULES','TAG_NET_BATTLE_RULES','BT4_TAG_NET_RULE_UI_TEST','"Battle rules"']:
    assert removed not in src,removed
for key in ('offlineLabels','offlineHelp'):
    t=src.split(key+'[TAG_OFF_ROWS]={',1)[1].split('};',1)[0]
    assert len(re.findall(r'"[^"]+"',t))==9
assert 'TAG_OFF_HEALTH,TAG_OFF_START,TAG_OFF_ROWS' in src
code="""
#include <assert.h>
#include <string.h>
typedef int s32;
enum {PADG_CROSS=1,PADG_TRIANGLE=2, TB_TAG_ROOM,TB_TAG,TB_TAG_SHARED,TB_TAG_HEALTH,TB_TAG_RECOVERY,TB_TAG_FUSION,TB_TAG_OPTIONS};
struct { int gamePressed; } gPad[1];
int sTagSharedCur,sTagConfigRoom,sTagDetailReturn,sTagHealthRow,sTagHealthSlot,sTagFighterPage,sTagRecoveryRow,sTagFusionRow,sTagSettingsRow,mode,editable;
const char *keySeen;
#define Ps_Prompt(a,b) ((void)0)
#define Snd_PlaySe(a,b) ((void)0)
#define Ps_Side() 0
#define Tb_TagSharedEditable() editable
#define Tb_TagSharedLive() 1
#define Tb_TagOptionSave(k,v) (keySeen=(k))
#define Tb_TagHealthSettings(x) ((void)0)
#define Tb_SetMode(x) (mode=(x))
#define Ps_Move(ptr,n) assert((n)==6 && *(ptr)>=0 && *(ptr)<6)
"""
code+=re.search(r'enum \{TAG_SHARED_PRESETS,.*?;',src)[0]
code+=src[src.index("static void Tb_TagSharedUpdate("):src.index("static void Tb_DrawTagSharedText(")]
code+="""
int main(){
 int target[]={0,TB_TAG_HEALTH,TB_TAG_RECOVERY,0,TB_TAG_FUSION,TB_TAG_OPTIONS};
 for(int room=0;room<2;room++)for(editable=0;editable<=1;editable++)for(int i=0;i<6;i++){
    mode=0; keySeen=0; sTagConfigRoom=room;sTagSharedCur=i;
    gPad[0].gamePressed=PADG_CROSS;Tb_TagSharedUpdate(1);
    assert(mode==target[i]);
    if(editable&&(i==0||i==3))assert(keySeen&&!strcmp(keySeen,i==0?"tag_off_custom":"tag_off_joint"));
    else assert(!keySeen);
    gPad[0].gamePressed=PADG_TRIANGLE;Tb_TagSharedUpdate(1);
    assert(mode==(room?TB_TAG_ROOM:TB_TAG));
 }
}
"""
with TemporaryDirectory() as d:
    subprocess.run(['cc','-std=c99','-x','c','-','-o',d+'/test'],input=code,text=True,check=True)
    subprocess.run([d+'/test'],check=True)
print('OK 24 shared settings scenarios, offline labels and help, no rules screen')

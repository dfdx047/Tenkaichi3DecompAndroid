from pathlib import Path
import subprocess,tempfile
s=Path('src/battle/btl_cam.c').read_text()
def extract(name):
 a=s.index(name)
 return s[a:s.index('\n}',a)+2]
source="""
#include <assert.h>
#include <math.h>
typedef float f32;
typedef int s32;
typedef unsigned u32;
typedef struct{float x,y,z,w;} Vec4;
typedef struct{Vec4 pos,rot;} BtlCamView;
u32 gPortLiveBlanks,replayBlank;int replaySeen;
float Vec3_DistSq(Vec4 *a,Vec4 *b){return (a->x-b->x)*(a->x-b->x);}
"""+extract('static int correcting(')+extract('static void BtlCam_BlendOnlinePose(')+"""
int main(){
 replaySeen=1;replayBlank=0xfffffffeU;
 for(int i=0;i<8;i++){
    gPortLiveBlanks=replayBlank+i;
    assert(correcting()==(i<5));
    BtlCamView v={{1,0,0,1},{0,-3.13f,0,1}};
    Vec4 p={0},r={0,3.13f,0,1};
    BtlCam_BlendOnlinePose(&v,&p,&r);
    assert(fabsf(v.pos.x-(i<5?.36f:.8f))<.001f);
    assert(fabsf(v.rot.y)>3.12f);
 }
}
"""
with tempfile.TemporaryDirectory() as d:
 exe=d+'/blend'
 subprocess.run(['gcc','-x','c','-','-o',exe],input=source,text=True,check=True)
 subprocess.run([exe],check=True)
 print('PASS correction window, counter rollover and angular wrap')

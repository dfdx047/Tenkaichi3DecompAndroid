from pathlib import Path
import tempfile,subprocess
s=Path('src/battle/view_a_e.c').read_text()
def function(name):
 start=s.index(name)
 return s[start:s.index('\n}',start)+2]
c='#include <assert.h>\n#define STGGRID_COLS 6\ntypedef int s32;\n'
for f in ['static s32 StgGrid_IsStage(', 's32 StgGrid_MoveRightWrap(', 'void StgGrid_MoveDown(', 'void StgGrid_MoveUp(']:
 c+=function(f)+'\n'
c+="""
int main(){
 int ids[132],r,c;
 for(int rows=1;rows<=22;rows++){
   for(int i=0;i<rows*6;i++)ids[i]=-1;
   r=-100;c=6; StgGrid_MoveUp(ids,&c,&r,rows);
   assert(r>=0&&r<rows&&c>=0&&c<6);
   ids[0]=46;ids[rows*6-1]=57;
   for(int i=0;i<10000;i++){
    if(i%3)StgGrid_MoveUp(ids,&c,&r,rows);
    else StgGrid_MoveDown(ids,&c,&r,rows);
    assert(r>=0&&r<rows&&c>=0&&c<6&&StgGrid_IsStage(ids[r*6+c]));
   }
 }
}
"""
with tempfile.TemporaryDirectory() as d:
 exe=d+'/rows'
 subprocess.run(['gcc','-x','c','-','-fsanitize=address,undefined','-no-pie','-o',exe],input=c,text=True,check=True)
 subprocess.run([exe],check=True)
 print('PASS 220000 vertical moves, sparse and empty grids, ASan + UBSan')

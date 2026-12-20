"""Compile the runtime file selection against an isolated test directory."""
from pathlib import Path
import subprocess, tempfile
s = Path("port/src/plat_file.c").read_text()
code = s[s.index("extern long Bt4DuelRead"):s.index("/* A file outside the archives, named relative")]
with tempfile.TemporaryDirectory() as temp:
    root=Path(temp)
    src=root/"models.c"
    src.write_text(r'''
#include <stdio.h>
#include <string.h>
#include <assert.h>
#include "bt4_goku_costumes.h"
static char active[128];
static char *sPartDir[8] = {"","","","base"};
static void *open_rel(const char *rel){snprintf(active,sizeof active,"%s",rel);return active;}
void Port_GokuCostumePath(const char *r,char *p,unsigned n){snprintf(p,n,"%s",r);}
static int online;
static unsigned grants[2];
int Port_NetExclusiveCostumes(void){return online;}
int Port_GohanSaiyamanReady(void){return 0;}
unsigned Port_ExclusiveCostumeGrants(int side){return grants[side];}
''' + code + r'''
static int ready;
long Bt4DuelRead(int index,long offset,void *dst,size_t n){assert(index==-1);return ready?1:-1;}
int main(void){
 assert(!Port_ExclusiveCostumeAssetsReady());
 assert(!ADXF_OpenAfs(3,150000));
 ready=1;
 assert(Port_ExclusiveCostumeAssetsReady());
 for(int i=0;i<12;i++){
  char p[128];snprintf(p,sizeof p,"tbo/exclusive-costumes/%02d.bin",i-i%2);
  assert(!strcmp(ADXF_OpenAfs(3,150000+i),p));
 }
 for(int side=0;side<2;side++)for(online=0;online<2;online++)for(int mask=0;mask<4;mask++){
  grants[side]=mask;grants[1-side]=3-mask;
  for(int i=0;i<5;i++)assert(Bt4Costume_Allowed(side,Bt4Costume_GohanFormAt(i),7)==(online&&(mask&1)));
  assert(Bt4Costume_Allowed(side,165,4)==(online&&(mask&2)));
 }
 ready=0;
 assert(!ADXF_OpenAfs(3,150011));
 puts("PASS 12 slots, 96 permission cases, empty, active and cleared cache");
}
''')
    (root/'tbo/exclusive-costumes').mkdir(parents=True)
    subprocess.run(['cc','-Iport/include',str(src),'-o',str(root/'models')],check=True)
    subprocess.run([str(root/'models')],cwd=root,check=True)

#include "arena_pair.h"
#include <assert.h>
#include <stdio.h>
int main(void){
 int ids[165],a[56]={0},n=0;
 for(int i=0;i<165;i++)ids[i]=(i>=21&&i<35)?162:i%13==12?164:i%100;
 for(int i=0;i<165;i++){
  ArenaVisibleCells(a,ids,165,i);
  if(ids[i]==162||ids[i]==164){assert(a[4]==-1);continue;}
  assert(a[4]>=0&&a[4]<35&&a[18+a[4]]==ids[i]);
  for(int j=0;j<35;j++)assert(a[18+j]!=162&&a[18+j]!=164);
  assert(a[5]>=0&&a[5]+5<=a[6]);n++;
 }
 for(int i=0;i<165;i++)ids[i]=164;
 ids[7]=161;ids[15]=163;ids[80]=256;
 ArenaVisibleCells(a,ids,165,80);
 assert(a[4]==2&&a[18]==161&&a[19]==163&&a[20]==256&&a[21]==164);
 printf("PASS %d cursor positions, two locked rows, partial row, special cells\n",n);
}

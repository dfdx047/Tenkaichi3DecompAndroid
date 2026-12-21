#ifndef BT4_ARENA_PAIR_H
#define BT4_ARENA_PAIR_H
/* No game pointers cross this boundary. The first 56 words retain the r3 layout.
   Grid entries >= 1024 are Z roster positions. Never look them up as base IDs. */
typedef struct {
    int v[56]; int damaged;
    int team, count, cursor, cost, ids[5], sets;
    int skin, mod, form, tile;
    char name[64], title[40];
    char art[42][700]; /* grid 0..34, forms 35..41 */
} ArenaSideFrame;
typedef struct {
    int visible,stage,col,row,rows,focus,cursor,count,grid[6],tracks[5],age,ready,preview,exitTick,clock,focusAge,moveAge,dir;
} ArenaMapFrame;
typedef struct { ArenaSideFrame p[2]; ArenaMapFrame map; } ArenaPairFrame;
/* Only compact the presentation snapshot. Never reorder the game or the network selection. */
static inline void ArenaVisibleCells(int *a,const int *ids,int count,int cursor){
    int n=0,selected=-1,i,first,rows,visible[165];
    if(count>165)count=165;
    for(i=0;i<count;i++){
        int id=ids[i];
        if(id<0 || id==162 || id==164)continue;
        if(i==cursor)selected=n;
        visible[n++]=id;
    }
    rows=(n+6)/7;
    first=selected<0?0:selected/7-2;
    if(first>rows-5)first=rows-5;
    if(first<0)first=0;
    a[4]=selected<0?-1:selected-first*7;
    a[5]=first;a[6]=rows;
    for(i=0;i<35;i++)a[18+i]=first*7+i<n?visible[first*7+i]:164;
}
int ModernStageTick(int,int,int,int,int,int,int,int*,int,int*,int,int);
#endif

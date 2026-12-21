#include <assert.h>
#include <time.h>
#include "state.c"
enum { PAGES=128, DEPTH=9, BYTES=PAGES*PG };
static unsigned char expected[DEPTH][BYTES];
static unsigned rng=0x1674u;
static unsigned next_rand(void){rng=rng*1664525u+1013904223u;return rng;}
static void reset_list(void) {
    sDirtyCount=0;
    memset((void *)sDirtyMark,0,PAGES);
}
static void history(int all) {
    reset_list();
    for(int k=0;k<DEPTH;++k) {
        Roll *r=sRoll[k];
        r->n=0;r->id=++sRollId;
        memcpy(expected[k],sTrack[0].base,BYTES);
        for(int i=0;i<PAGES;++i) {
            unsigned g=all?i:next_rand()%PAGES;
            if(!all&&next_rand()%5==0)continue;
            dirty_note(g);
            if(all||next_rand()%4) {
                size_t at=(size_t)g*PG+(all?0:next_rand()%PG);
                sTrack[0].base[at]^=1;
            }
        }
        if(k!=DEPTH-1){roll_record_pages(r,sDirtyCount);reset_list();}
    }
}
static void baseline(int target) {
    for(unsigned i=0;i<sDirtyCount;++i) {
        unsigned g=sDirty[i];
        uint8_t *sh,*m=page_at(g,&sh);
        memcpy(m,sh,PG);
    }
    for(int j=DEPTH-2;j>=target;--j){
        Roll *r=sRoll[j];
        for(unsigned i=0;i<r->n;++i){
            uint8_t *sh,*m=page_at(r->pg[i],&sh);
            touch_page(r->pg[i]);
            memcpy(m,r->data+i*PG,PG);
            memcpy(sh,r->data+i*PG,PG);
        }
    }
}
int main(void){
    sTrackPages=PAGES;sTracks=2;
    uint8_t *live=aligned_alloc(PG,BYTES),*shadow=aligned_alloc(PG,BYTES);
    memset(live,0,BYTES);memset(shadow,0,BYTES);
    sTrack[0]=(Track){live,shadow,37,0};
    sTrack[1]=(Track){live+37*PG,shadow+37*PG,PAGES-37,37};
    sDirty=calloc(PAGES,sizeof(*sDirty));sDirtyMark=calloc(PAGES,1);
    sStamp=calloc(PAGES,sizeof(*sStamp));sRestored=calloc((PAGES+7)/8,1);
    sRolls=DEPTH;
    for(int i=0;i<DEPTH;i++)sRoll[i]=calloc(1,sizeof(Roll));
    sRoll[0]->id=++sRollId;
    for(unsigned i=0;i<PAGES;i++)dirty_note(i);
    roll_record_pages(sRoll[0],sDirtyCount);
    assert(!sRoll[0]->n&&!sRoll[0]->cap);
    for(int t=0;t<180;t++) {
        history(0);
        int target=t%DEPTH;
        roll_restore_pages(target,sDirtyCount);
        assert(!memcmp(live,expected[target],BYTES));
        assert(!memcmp(shadow,expected[target],BYTES));
    }
    puts("rollback: 180 full snapshot comparisons OK, unchanged 128 pages stored 0");
    history(1);
    for(int i=0;i<DEPTH-1;++i)assert(sRoll[i]->n==PAGES);
    for(int trial=0;trial<6;trial++){
        clock_t start=clock();
        for(int j=0;j<120;j++){
            if(trial%2)roll_restore_pages(0,PAGES);
            else baseline(0);
        }
        double us=(clock()-start)*1e6/CLOCKS_PER_SEC/120;
        assert(!memcmp(live,expected[0],BYTES)&&!memcmp(shadow,expected[0],BYTES));
        printf("%s: %.1f us per restore (8 histories x 128 shared pages)\n",trial%2?"RC2":"base",us);
    }
    for(int i=0;i<DEPTH;i++){free(sRoll[i]->pg);free(sRoll[i]->data);free(sRoll[i]);}
    free(sRestored);free(sStamp);free((void *)sDirtyMark);free(sDirty);free(live);free(shadow);
}

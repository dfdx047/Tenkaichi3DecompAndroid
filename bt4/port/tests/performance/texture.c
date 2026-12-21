#include <assert.h>
#include "gs_draw.c"
uint32_t gGsPageGen[512];
unsigned gGsFrame;
static unsigned reads,calls,created,fail;
uint32_t Gs_PageHash(uint32_t page) {
    ++calls;
    return (page&511)*77+gGsPageGen[page&511]*77689;
}
uint32_t Gs_VramRead(uint32_t bp,uint32_t bw,uint32_t psm,uint32_t x,uint32_t y) {
    ++reads;
    return x+y*16+bp*256+(gGsPageGen[(bp/32+(y>=8))&511]<<24);
}
static GsTex create(uint32_t w,uint32_t h,int fmt,int levels){return ++created;}
static int slots(void){return 64;}
static void destroy(GsTex tex){}
static int upload(GsTex t,int l,uint32_t w,uint32_t h,int fmt,const void *px,uint32_t n){
    assert(n==1024);free((void *)px);return !fail;
}
int main(void){
    GsBackend mock={.texSlotsLeft=slots,.texCreate=create,.texDestroy=destroy,.texUpload=upload};
    sBackend=&mock;
    for(unsigned first=0;first<512;first+=5){
        for(unsigned n=1;n<=80;n++) {
            for(unsigned j=0;j<3;j++) {
                if(j==2)gGsPageGen[(first+n/2)&511]++;
                unsigned hash=0;
                for(unsigned i=0;i<n;i++)hash=(hash^Gs_PageHash(first+i))*16777619u+i;
                calls=0;
                assert(hash==page_fold(first,first+n-1));
                if(j==1&&n>=4&&n<=64&&first+n<=512)assert(!calls);
            }
        }
    }
    GsTex t=clut_texture(16383);
    assert(t && reads==256);
    for(int i=0;i<1000;i++)assert(clut_texture(16383)==t);
    assert(reads==256);
    gGsPageGen[0]++;
    assert(t!=clut_texture(16383)&&reads==512);
    gGsPageGen[511]++;
    assert(clut_texture(16383)==3&&reads==768);
    fail=1;assert(!clut_texture(328));
    fail=0;assert(clut_texture(328));
    puts("24720 page folds OK, CLUT reuse, wrap, alpha and upload retry OK");
}

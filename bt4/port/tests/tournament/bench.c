/* Build this same harness against the tag and the candidate. No network I/O. */
#include "net_lobby.c"
#include <assert.h>
static volatile unsigned digest;
int NetIo_Sock(void){return 1;}
__attribute__((noinline)) void NetIo_Send(const void *p,int n,const struct sockaddr_in *to){
    __asm__ volatile("" : : "r"(p) : "memory");
    digest+=get(p,3)+n+to->sin_port;
}
static int cmp(const void *a,const void *b){
    uint64_t x=*(const uint64_t*)a,y=*(const uint64_t*)b;
    return (x>y)-(x<y);
}
int main(void){
    review_entrants(TOUR);
    t_new();
    for(int k=1;k<LOBBY_SLOTS;k++){
        sL.m[k].on=sL.m[k].supportsFullTournament=sL.m[k].supportsExpandedTournament=1;
        sL.m[k].addr.sin_port=k;
        sL.m[k].nonce=456+k;
    }
    uint64_t times[11];
    for(int j=0;j<11;j++){
        uint64_t start=now_ns();
        for(int i=0;i<10000;i++) state_all();
        times[j]=now_ns()-start;
    }
    qsort(times,11,sizeof(*times),cmp);
    printf("state_all / 33 destinos / %.3f us por envio global\n",times[5]/1e7);
}

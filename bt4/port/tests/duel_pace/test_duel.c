/* Virtual-time regression. No socket or graphics driver. Both peers send
   one input per live blank, wait at their prediction boundary and process
   exactly the same numbered blanks, irrespective of picture count. */
#include "../../src/gs/duel_pace.h"
#include <assert.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#define MS 1000000ull
#define TICKS 6000
typedef struct {
    DuelPace state;
    uint64_t now, next, wait, busy, sent[TICKS+1], total_wait;
    int skips, reduced, shown, consecutive, maxrun, oldskip;
} Machine;
typedef struct {double speed; int slow_skips,fast_skips;} Result;
static Result pair(unsigned pace,int old,int slow,int gpu,int cpu,int latency,int limit,int threaded,int legacySkip,int extra){
    const uint64_t period=16683350ull*100/pace;
    Machine a[2]={0};
    for(int i=0;i<2;i++)a[i].next=period;
    for(int tick=0;tick<TICKS;tick++){
        for(int i=0;i<2;i++){
            Machine *p=&a[i];
            if(!(tick%2)){
                if(threaded && p->busy>p->now)p->now=p->busy;
                uint64_t late=p->now>p->next && p->now-p->next<100*MS ? p->now-p->next:0;
                int mode=old ? (p->oldskip ? DUEL_SKIP : DUEL_FULL) :
                    DuelPace_Step(&p->state,1,0,p->now,tick,period,p->wait,late);
                p->wait=0;
                p->skips+=mode==DUEL_SKIP;
                p->reduced+=mode==DUEL_NATIVE;
                p->shown+=mode!=DUEL_SKIP;
                p->consecutive=mode==DUEL_SKIP?p->consecutive+1:0;
                if(p->consecutive>p->maxrun)p->maxrun=p->consecutive;
                uint64_t display=mode==DUEL_SKIP?0:(i==slow?gpu:5)*MS;
                if(mode==DUEL_FULL && extra) display*=2;
                p->busy=p->now+display;
                if(!threaded)p->now=p->busy;
                if(old){
                    uint64_t behind=p->busy>p->next?p->busy-p->next:0;
                    p->oldskip=legacySkip && behind>period && behind<100*MS && p->consecutive<4;
                }
                p->now+=(i==slow?cpu:2)*MS;
            }
            if(p->now>p->next && p->now-p->next>=100*MS)p->next=p->now;
            if(p->now<p->next)p->now=p->next;
            p->next+=period;
            p->sent[tick]=p->now;
        }
        for(int i=0;i<2;i++){
            Machine *p=&a[i];
            int need=tick-limit;
            if(need>=0){
                uint64_t arrival=a[!i].sent[need]+latency*MS;
                if(arrival>p->now){
                    uint64_t wait=arrival-p->now;p->total_wait+=wait;p->wait+=wait;
                    p->now=arrival;
                    if(p->now>p->next){
                        uint64_t over=p->now-p->next;
                        p->next+=wait<over?wait:over;
                    }
                }
            }
        }
    }
    for(int i=0;i<2;i++){
        assert(a[i].shown+a[i].skips==TICKS/2 && a[i].maxrun<=4);
        for(int t=1;t<TICKS;t++)assert(a[i].sent[t]>=a[i].sent[t-1]);
    }
    uint64_t end=a[0].now>a[1].now?a[0].now:a[1].now;
    double speed=TICKS*16683350.0*100/end;
    printf("P%d %s J%d GPU=%d CPU=%d ms link=%d ms limit=%d target=%u%% sim=%.2f%% skip=%d/%d native=%d/%d\n",
        old?3:4,threaded?"thread":"serial",slow+1,gpu,cpu,latency,limit,pace,speed,a[0].skips,a[1].skips,a[0].reduced,a[1].reduced);
    return (Result){speed,a[slow].skips,a[!slow].skips};
}
int main(void){
    DuelPace d={0};const uint64_t blank=14634517;
    uint64_t n=0;unsigned live=0;
    assert(DuelPace_Step(&d,1,0,n,live,blank,0,0)==DUEL_FULL);
    for(int i=0;i<300;i++){
        n+=2*blank+120*MS;live+=2;
        assert(DuelPace_Step(&d,1,0,n,live,blank,120*MS,0)==DUEL_FULL);
    }
    assert(DuelPace_Step(&d,1,1,n+45*MS,live,blank,0,0)==DUEL_FULL);
    assert(d.last==n);
    n+=55*MS;live+=2;
    assert(DuelPace_Step(&d,1,0,n,live,blank,0,0)==DUEL_SKIP);
    for(int i=0;i<70;i++){
        live+=2;n+=i?blank*2:2*MS;
        int m=DuelPace_Step(&d,1,0,n,live,blank,0,0);
        if(i==0)assert(m==DUEL_NATIVE);
        if(i>50)assert(m==DUEL_FULL);
    }
    assert(DuelPace_Step(&d,0,0,n,live,blank,0,0)==0&&!d.valid);
    for(int i=0;i<2;i++)for(int thread=0;thread<2;thread++){
        Result old=pair(114,1,i,50,3,28,7,thread,0,0);
        Result fix=pair(114,0,i,50,3,28,7,thread,0,0);
        assert(old.speed<75 && fix.speed>112 && !fix.fast_skips && fix.slow_skips>0);
        Result ok=pair(114,0,i,6,3,40,8,thread,1,1);
        assert(ok.speed>113.8 && !ok.slow_skips && !ok.fast_skips);
        pair(114,1,i,37,3,25,6,thread,1,1);
        Result dup=pair(114,0,i,37,3,25,6,thread,1,1);
        assert(dup.speed>111 && !dup.fast_skips);
        /* Render cost of two draws crosses the old 100 ms reset threshold. */
        Result reset=pair(114,1,i,66,3,28,7,thread,1,1);
        Result load=pair(114,0,i,66,3,28,7,thread,1,1);
        assert(reset.speed<50 && load.speed>110 && !load.fast_skips);
        Result wait=pair(114,0,i,4,3,120,1,thread,1,0);
        assert(!wait.fast_skips && !wait.slow_skips);
    }
    Result cpu=pair(114,0,0,4,55,25,6,0,1,0);
    assert(cpu.slow_skips<=TICKS/4 && !cpu.fast_skips);
    pair(114,0,1,175,3,25,6,1,1,0);
    pair(100,0,0,42,3,12,3,0,1,0);
    pair(120,0,1,42,3,12,3,1,1,0);
    puts("PASS bounded recovery, rollback accounting, wait exclusion, both roles, two render paths");
}

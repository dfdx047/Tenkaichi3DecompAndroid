/* Offline test. Exercise the actual lobby implementation without game data or sockets. */
#include "net_lobby.c"
#include <assert.h>
static int capture, packets;
int NetIo_Sock(void){return capture ? 1 : -1;}
void NetIo_Send(const void *p,int bytes,const struct sockaddr_in *to){
    const int k = to->sin_port;
    assert(capture && k > 0 && k < LOBBY_SLOTS);
    uint8_t expected[STATE_EXT_BYTES];
    if (get(p,1)==T_L_STATE) {
        assert(bytes==state_put(expected,k,LOBBY_SLOTS));
        assert(!memcmp(expected,p,bytes));
    } else {
        assert(get(p,1)==T_L_BRACKET && bytes==BRACKET_BYTES);
        bracket_put(expected,TOUR);
        assert(!memcmp(expected,p,bytes));
    }
    packets++;
}
void NetIo_End(int why,const char *note){abort();}
int NetIo_SessionMode(void){return 0;}
int NetIo_SessionStarting(void){return 0;}
int PortChat_PlayerMuted(const char *name){return 0;}

static void series(int size){
    review_entrants(size);
    t_new();
    int m=sL.t.cur, target=Lobby_TournamentWinsNeeded(size,m);
    int a=t_part(m,0), b=t_part(m,1);
    sL.matchTournamentSeries=sL.matchTournamentResult=1;
    sL.t.side[0]=a; sL.t.side[1]=b;
    for (int i=0;i<2;i++) sL.players[i]=t_ready_member(i);
    for (int i=0;i<2*target-1;i++){
        t_ready_set(sL.players[0],1,now_ns());
        assert(!t_can_start());
        t_ready_set(sL.players[1],1,now_ns());
        assert(t_can_start());
        ++sL.gen; sL.phase=1; sL.t.playing=m;
        for (int j=0;j<2;j++){
            int k=sL.players[j];
            int result=i%2 ? RES_SIDE1 : RES_SIDE0;
            if (k) {sL.m[k].resGen=sL.gen; sL.m[k].res=result;}
            else {sL.resGen=sL.gen; sL.res=result;}
        }
        t_decide(); t_decide();
        assert(sL.phase==1 && !sL.seriesRestartUntil && sL.t.playing==-1);
        assert(sL.t.seriesWins[m][0]==1+i/2 && sL.t.seriesWins[m][1]==(i+1)/2);
        printf("FT%d  |  %d - %d  |  %s\n",target,sL.t.seriesWins[m][0],sL.t.seriesWins[m][1],
              sL.t.win[m]==a ? "serie cerrada" : "victoria / espera dos votos");
        match_over();
        if(i<2*target-2) assert(!sL.t.readySides && !t_can_start() && sL.t.cur==m);
    }
    assert(sL.t.win[m]==a && sL.t.how[m]==HOW_PLAYED);
}
int main(void){
    setenv("BT4_RENDER_TEST","1",1);
    Port_LobbyReviewFixture(32);
    puts("OK   |  Cuadros de 2 a 32 jugadores / 496 cruces");
    series(4); series(2);
    review_entrants(2); t_new();
    int m=sL.t.cur, b=t_part(m,1);
    uint32_t gen=sL.t.gen;
    sL.on=2; t_award(1,m,gen,0); sL.on=1;
    sL.phase=1; t_award(1,m,gen,0); sL.phase=0;
    t_award(1,m+1,gen,0); t_award(1,m,gen+1,0);
    assert(!tour_score(m));
    uint64_t now=now_ns();
    t_ready_tick(now);
    member_drop(1,"test",1);
    t_ready_tick(now+61*SEC);
    assert(sL.t.state==1 && !sL.t.readyDeadline && sL.t.cur==m);
    int held=t_entrant(102);
    assert(held>=0 && sL.t.dropSecs[held]==90);
    puts("OK   |  Desconexion / lugar reservado al segundo 61");
    t_award(1,m,gen,0); t_award(1,m,gen,0);
    assert(tour_score(m)==4 && sL.t.win[m]<0);
    puts("OK   |  Anfitrion +1 / duplicado ignorado / 0 - 1");
    t_award(1,m,gen,4); t_award(1,m,gen,8);
    assert(sL.t.win[m]==b && sL.t.how[m]==HOW_CHOSEN && sL.t.champ==b);
    puts("OK   |  Anfitrion +2 / 0 - 3 / campeon confirmado");
    review_entrants(TOUR); t_new();
    StateBatch batch={0};
    capture=1;
    for(int k=1;k<LOBBY_SLOTS;k++){
        sL.m[k].id=500+k; sL.m[k].nonce=1000+k;
        sL.m[k].supportsExpandedTournament=sL.m[k].supportsFullTournament=1;
        sL.m[k].addr.sin_port=k;
        state_send(k,&batch);
    }
    assert(packets==66);
    puts("OK   |  33 destinos / 66 paquetes identicos byte a byte");
    return 0;
}

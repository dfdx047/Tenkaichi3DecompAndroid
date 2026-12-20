#include "net.c"
#include <assert.h>
static void deliver(unsigned first) {
    uint8_t packet[SPEC_HEAD + 2*PAD + 1];
    uint32_t header[8]={MAGIC,T_SPEC_DATA,first,1,5,0,2*PAD+1,0};
    memcpy(packet,header,SPEC_HEAD);
    packet[SPEC_HEAD]=3;
    memset(packet+SPEC_HEAD+1,first+1,2*PAD);
    spec_take(packet,sizeof(packet));
}
int main(void){
    deliver(0);deliver(3);deliver(2);deliver(4);
    assert(sLogN==1);
    deliver(1);
    assert(sLogN==5);
    deliver(2);
    assert(sLogN==5);
    for(int i=0;i<5*2*PAD;i++) assert(sLog[i]==i/(2*PAD)+1);
    puts("OK   |  Espectador / 0 3 2 4 1 2 -> 0 1 2 3 4");
    for (unsigned i=65; i>5; --i) { deliver(i); deliver(i); }
    assert(sLogN==5);
    deliver(5);
    assert(sLogN==66);
    for(int i=0;i<66*2*PAD;++i)assert(sLog[i]==i/(2*PAD)+1);
    puts("OK   |  60 future packets, reversed and duplicated, no gap skipped");
    free(sLog);
}
int Lobby_RouteSend(const void *data,int n,const struct sockaddr_in *to){return 1;}
int Lobby_IsMember(const struct sockaddr_in *from){return 1;}
int Relay_IsPeer(const struct sockaddr_in *to){return 0;}
void Relay_Send(int sock,const void *data,int len,const struct sockaddr_in *to){abort();}
int Lobby_Active(void){return 1;}
int Lobby_SpectatorMayRetry(void){return 0;}
int Port_SessionCan(void){return 0;}
void Port_UiNotice(const char *s){abort();}
const char *Port_GetEnv(const char *name){return NULL;}

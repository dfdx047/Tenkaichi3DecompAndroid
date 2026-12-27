/* Dedicated TAG TEAM TCP room service and native client. Existing 1v1

 * matchmaking/rollback is untouched. This first transport targets LAN/private

 * servers; it does not claim NAT traversal or production Internet hosting.

 * Compile TT_SERVER_MAIN for the standalone server, otherwise the game facade.

 */

#include "../../include/tag_team_wire.h"

#include <stdio.h>

#include <stdlib.h>

#include <string.h>

#include <time.h>
int gPortTagUiCaptureRequest;
void Port_TagUiCapture(int index) {
    if(getenv("BT4_RENDER_TEST"))gPortTagUiCaptureRequest=index;
}

#ifdef _WIN32

#include <winsock2.h>

#include <ws2tcpip.h>

typedef SOCKET TtSocket;

#define TT_INVALID INVALID_SOCKET

static void sock_init(void){static int started;WSADATA w;if(!started&&WSAStartup(MAKEWORD(2,2),&w)==0)started=1;}

static int would_block(void){int e=WSAGetLastError();return e==WSAEWOULDBLOCK||e==WSAEINPROGRESS;}

static void nonblock(TtSocket s){u_long one=1;ioctlsocket(s,FIONBIO,&one);}

#else

#include <sys/socket.h>

#include <arpa/inet.h>
#include <netinet/tcp.h>

#include <unistd.h>

#include <fcntl.h>

#include <errno.h>

typedef int TtSocket;

#define TT_INVALID (-1)

#define closesocket close

static void sock_init(void){}

static int would_block(void){return errno==EAGAIN||errno==EWOULDBLOCK||errno==EINPROGRESS;}

static void nonblock(TtSocket s){int fl=fcntl(s,F_GETFL,0);fcntl(s,F_SETFL,(fl<0?0:fl)|O_NONBLOCK);}

#endif

static void no_delay(TtSocket s){int one=1;setsockopt(s,IPPROTO_TCP,TCP_NODELAY,(const char*)&one,sizeof(one));}

#include "../tag_team.c"

#include "../tag_team_wire.c"

#define TT_IO_QUEUE (TT_WIRE_BYTES*32)

typedef struct TtChannel {

    TtSocket sock;

    unsigned char in[TT_WIRE_BYTES],out[TT_IO_QUEUE];

    int used,begin,end,failed;

} TtChannel;

static void channel_close(TtChannel *c){if(c->sock!=TT_INVALID)closesocket(c->sock);memset(c,0,sizeof(*c));c->sock=TT_INVALID;}

static int channel_queue(TtChannel *c,const unsigned char *p){

    if(c->end+TT_WIRE_BYTES>TT_IO_QUEUE){

        memmove(c->out,c->out+c->begin,c->end-c->begin);c->end-=c->begin;c->begin=0;

    }

    if(c->end+TT_WIRE_BYTES>TT_IO_QUEUE)return 0;

    memcpy(c->out+c->end,p,TT_WIRE_BYTES);c->end+=TT_WIRE_BYTES;return 1;

}

static int channel_flush(TtChannel *c){

    if(c->failed)return 0;

#ifdef MSG_NOSIGNAL
    while(c->begin<c->end){int n=send(c->sock,(const char*)c->out+c->begin,c->end-c->begin,MSG_NOSIGNAL);
#else
    while(c->begin<c->end){int n=send(c->sock,(const char*)c->out+c->begin,c->end-c->begin,0);
#endif

        if(n<0)return would_block();

        if(!n)return 0;

        c->begin+=n;

    }c->begin=c->end=0;return 1;

}

/* 1 full message, 0 would block, -1 disconnected. Preserves fragmented input. */

static int channel_read(TtChannel *c){

    while(c->used<TT_WIRE_BYTES){int n=recv(c->sock,(char*)c->in+c->used,TT_WIRE_BYTES-c->used,0);

        if(n<0)return would_block()?0:-1;

        if(!n)return -1;

        c->used+=n;

    }c->used=0;return 1;

}

static uint64_t read64(const unsigned char*p){return Ttw_Read(p)|(uint64_t)Ttw_Read(p+4)<<32;}



#ifdef TT_SERVER_MAIN

#define TT_CONNECTIONS 48

#define TT_ROOMS 8

typedef struct {TtChannel io;uint32_t id,ack;int room;time_t heard;} Peer;

typedef struct {TtRoom state;char code[7];TtInputs inputs;} Room;

static Peer peers[TT_CONNECTIONS];static Room rooms[TT_ROOMS];static uint32_t serial=100;

static void notify(int room,int only,int result){

    int i;unsigned char packet[TT_WIRE_BYTES];TtRoom empty;

    memset(&empty,0,sizeof(empty));

    for(i=0;i<TT_CONNECTIONS;++i)if(peers[i].io.sock!=TT_INVALID&&(only==i||(only<0&&peers[i].room==room))){

        if(room>=0&&rooms[room].state.options_hash){Ttw_OptionsSnapshot(packet,&rooms[room].state);
            if(!channel_queue(&peers[i].io,packet))peers[i].io.failed=1;}
        Ttw_Snapshot(packet,room>=0?&rooms[room].state:&empty,peers[i].id,result,room>=0?rooms[room].code:NULL);
        Ttw_Write(packet+508,peers[i].ack);

        if(!channel_queue(&peers[i].io,packet))peers[i].io.failed=1;

    }

}

static void drop(int i){

    int room=peers[i].room;channel_close(&peers[i].io);peers[i].room=-1;

    if(room>=0){Tt_Leave(&rooms[room].state,peers[i].id);notify(room,-1,TT_OK);

        if(!Tt_Humans(&rooms[room].state))memset(&rooms[room],0,sizeof(Room));}

}

static int code_exists(const char *code){int i;for(i=0;i<TT_ROOMS;++i)if(!memcmp(rooms[i].code,code,6))return 1;return 0;}

static void make_code(char *out){

    static const char alphabet[]="ABCDEFGHJKLMNPQRSTUVWXYZ23456789";int i;

    do{for(i=0;i<6;++i)out[i]=alphabet[rand()%32];out[6]=0;}while(code_exists(out));

}

static void command(int i){

    Peer *p=&peers[i];unsigned char *b=p->io.in;int cmd=(int)Ttw_Read(b+4),rc=TT_BAD_PHASE,j;

    uint32_t epoch=Ttw_Read(b+8);TtRoom *r=p->room>=0?&rooms[p->room].state:NULL;

    if(Ttw_Read(b)!=TT_PROTOCOL){drop(i);return;}

    p->ack=Ttw_Read(b+508);

    if(cmd==TTW_PING){notify(p->room,i,TT_OK);return;}

    if(cmd==TTW_OPEN&&!r){

        int size=(int)Ttw_Read(b+12),time_limit=(int)Ttw_Read(b+16),delay=(int)Ttw_Read(b+20);

        int fill=(int)Ttw_Read(b+52),difficulty=(int)Ttw_Read(b+56);
        uint32_t rules=Ttw_Read(b+TTW_OPEN_BATTLE_RULES);

        if(size<2||size>5||time_limit<0||time_limit>4||delay<0||delay>12||fill<0||fill>1||difficulty<0||difficulty>4){notify(-1,i,TT_BAD_CHOICE);return;}
        if(rules>TT_RULE_MASK||(rules&&Ttw_Read(b+64))){notify(-1,i,TT_BAD_CHOICE);return;}

        TtOptions options;int extended=Ttw_Read(b+TTW_OPEN_OPTIONS)!=0;
        if(extended&&!Ttw_GetOptions(b+TTW_OPEN_OPTIONS,&options)){notify(-1,i,TT_BAD_CHOICE);return;}
        for(j=0;j<TT_ROOMS;++j)if(!rooms[j].state.phase){

            char name[20],code[7];memcpy(name,b+32,19);name[19]=0;make_code(code);

            Tt_Open(&rooms[j].state,p->id,name,size,read64(b+24));

            rooms[j].state.time=time_limit;rooms[j].state.delay=delay;
            rooms[j].state.battle_rules=rules;
            Tt_SetMode(&rooms[j].state,p->id,rooms[j].state.epoch,Ttw_Read(b+60));
            if(extended){rooms[j].state.options=options;rooms[j].state.options_hash=Tt_OptionsHash(&rooms[j].state);}

            if(fill)Tt_FillCPU(&rooms[j].state,p->id,rooms[j].state.epoch,difficulty);

            memcpy(rooms[j].code,code,7);p->room=j;notify(j,i,TT_OK);

            printf("room created %s seats=%d\n",code,size*2);fflush(stdout);return;

        }notify(-1,i,TT_FULL);return;

    }

    if(cmd==TTW_JOIN&&!r){

        char name[20];memcpy(name,b+32,19);name[19]=0;

        for(j=0;j<TT_ROOMS;++j)if(rooms[j].state.phase&&!memcmp(rooms[j].code,b+12,6)){

            rc=(rooms[j].state.battle_rules&&Ttw_Read(b+TTW_JOIN_BATTLE_RULES)<1)||(rooms[j].state.options_hash&&Ttw_Read(b+TTW_JOIN_BATTLE_RULES)<(rooms[j].state.options.version==TT_OPTION_COMBAT_VERSION?3u:2u))
                ?TT_MISMATCH:Tt_Join(&rooms[j].state,p->id,name,read64(b+24));

            if(!rc){p->room=j;notify(j,-1,TT_OK);printf("room joined %s seats=%d\n",rooms[j].code,Tt_Count(&rooms[j].state));fflush(stdout);}

            else notify(-1,i,rc);

            return;

        }notify(-1,i,TT_BAD_MEMBER);return;

    }

    if(r)switch(cmd){

    case TTW_SELECT:rc=Tt_BeginSelect(r,p->id,epoch);break;

    case TTW_CANCEL_SELECT:rc=Tt_CancelSelect(r,p->id,epoch);break;

    case TTW_CHOOSE:{uint16_t items[8];int seat=Ttw_Read(b+20)==0xffffffffu?Tt_Seat(r,p->id):(int)Ttw_Read(b+20);
        if(!r->options.version){rc=Tt_ChooseSeat(r,p->id,epoch,seat,(int)Ttw_Read(b+12),(int)Ttw_Read(b+16));break;}
        for(int k=0;k<8;++k)items[k]=b[24+k*2]|(unsigned)b[25+k*2]<<8;
        rc=Tt_ChooseItems(r,p->id,epoch,seat,(int)Ttw_Read(b+12),(int)Ttw_Read(b+16),items);break;}
    case TTW_OPTIONS:{TtOptions options;rc=Ttw_GetOptions(b+24,&options)?Tt_SetOptions(r,p->id,epoch,&options):TT_BAD_CHOICE;break;}

    case TTW_LOAD:

        rc=Tt_BeginLoad(r,p->id,epoch,read64(b+24));

        if(!rc)Tt_InputsReset(&rooms[p->room].inputs,r->epoch,Tt_Count(r));

        break;

    case TTW_LOADED:rc=Tt_Loaded(r,p->id,epoch,read64(b+24));break;

    case TTW_ARM:rc=Tt_Arm(r,p->id,epoch);break;

    case TTW_ACK:rc=Tt_ArmAck(r,p->id,epoch);break;

    case TTW_START:rc=Tt_Start(r,p->id,epoch);break;
    case TTW_BATTLE_RULES:rc=Tt_SetBattleRules(r,p->id,epoch,Ttw_Read(b+12));break;
    case TTW_TEAMS:rc=Tt_SetTeams(r,p->id,epoch,Ttw_Read(b+12),Ttw_Read(b+16));break;
    case TTW_ARENA:rc=Tt_SetArena(r,p->id,epoch,Ttw_Read(b+12),Ttw_Read(b+16),Ttw_Read(b+20));break;
    case TTW_SLOT:rc=Tt_SetSlot(r,p->id,epoch,Ttw_Read(b+12),Ttw_Read(b+16),Ttw_Read(b+20));break;

    case TTW_INPUT:

        if(r->phase==TT_FIGHT){

            unsigned char pads[TT_MAX_PLAYERS][TT_PAD_BYTES],neutral[TT_PAD_BYTES]={0,0,0,0,127,127};

            TtInputs *q=&rooms[p->room].inputs;

            uint32_t frame=Ttw_Read(b+12);

            /* The connection owns its seat. A packet cannot select another fighter. */

            rc=Tt_InputPut(q,epoch,Tt_Seat(r,p->id),frame,b+16);

            if(!rc){

                for(j=0;j<r->team_size*2;++j)if(r->players[j].cpu)

                    Tt_InputPut(q,epoch,j,frame,neutral);

                while(Tt_InputTake(q,pads)==TT_OK){

                    unsigned char packet[TT_WIRE_BYTES];int k;

                    Ttw_Request(packet,TTW_FRAME,r->epoch);Ttw_Write(packet+12,q->next-1);

                    memcpy(packet+16,pads,sizeof(pads));

                    for(k=0;k<TT_CONNECTIONS;++k)if(peers[k].io.sock!=TT_INVALID&&peers[k].room==p->room)

                        if(!channel_queue(&peers[k].io,packet))peers[k].io.failed=1;

                }

                return;

            }

        }

        break;

    default:rc=TT_BAD_CHOICE;break;

    }

    notify(p->room,rc?i:-1,rc);

}

int main(int argc,char **argv){

    TtSocket listener;struct sockaddr_in address;int i,port=argc>1?atoi(argv[1]):26010;

    const char *bind_ip=argc>2?argv[2]:"127.0.0.1";

    if(port<1||port>65535)return 2;

    sock_init();srand((unsigned)time(NULL));

    for(i=0;i<TT_CONNECTIONS;++i){peers[i].io.sock=TT_INVALID;peers[i].room=-1;}

    listener=socket(AF_INET,SOCK_STREAM,IPPROTO_TCP);if(listener==TT_INVALID)return 3;

    memset(&address,0,sizeof(address));address.sin_family=AF_INET;address.sin_port=htons((unsigned short)port);

    if(inet_pton(AF_INET,bind_ip,&address.sin_addr)!=1)return 4;

    if(bind(listener,(struct sockaddr*)&address,sizeof(address))||listen(listener,16))return 5;

    nonblock(listener);printf("TAG TEAM development room server %s:%d protocol %08X\n",bind_ip,port,TT_PROTOCOL);fflush(stdout);

    for(;;){

        TtSocket accepted=accept(listener,NULL,NULL);

        if(accepted!=TT_INVALID){for(i=0;i<TT_CONNECTIONS;++i)if(peers[i].io.sock==TT_INVALID)break;

            if(i==TT_CONNECTIONS)closesocket(accepted);else{memset(&peers[i],0,sizeof(Peer));

                peers[i].io.sock=accepted;peers[i].id=++serial;peers[i].room=-1;peers[i].heard=time(NULL);nonblock(accepted);no_delay(accepted);notify(-1,i,TT_OK);}}

        for(i=0;i<TT_CONNECTIONS;++i)if(peers[i].io.sock!=TT_INVALID){

            int n,work=0;

            if(!channel_flush(&peers[i].io)||time(NULL)-peers[i].heard>30){drop(i);continue;}

            while(work++<16&&(n=channel_read(&peers[i].io))>0){peers[i].heard=time(NULL);command(i);if(peers[i].io.sock==TT_INVALID)break;}

            if(peers[i].io.sock!=TT_INVALID&&n<0)drop(i);

        }

        {struct timeval tv={0,5000};fd_set rd;FD_ZERO(&rd);FD_SET(listener,&rd);select((int)listener+1,&rd,NULL,NULL,&tv);}

    }

}

#else

static void write64(unsigned char*p,uint64_t v){Ttw_Write(p,(uint32_t)v);Ttw_Write(p+4,(uint32_t)(v>>32));}

static TtChannel client={TT_INVALID};static TtRoom state;static uint32_t member;
static unsigned tag_stats_epoch,tag_stats_seed;static int tag_stats_finished;static char tag_stats_descriptor[8192];

static char room_code[7],error[128];static time_t last_ping,last_heard;static int connecting;

#ifdef __ANDROID__
/* Android (Dragon Rage prototype): the participant-hosted room (tag_team_p2p.cpp, WebRTC) through Dragon Net, and the
   local room; inert stand-ins for the other transports (the TCP/WebSocket servers, the direct route, voice) */
#include "tag_team_offline.inc"
#include "net_chat.h" /* (PortChat_ReportReason: the room chat's reports) */
#else
#include "tag_team_ws.h"
#include "net_chat.h"
#include "tag_team_direct.h"
#endif
#include "tag_team_p2p.h"
#include "tag_signal.h"
#include "update_sign.h"
static int tag_direct_supported,tag_direct_ticket,tag_direct_route;
static Uint64 tag_direct_ticket_at;
void Port_TagIncomingWake(void){
#ifdef _WIN32
    if(sTagWs.receiveWake)SetEvent(sTagWs.receiveWake);
#else
    if(sTagWs.lock){SDL_LockMutex(sTagWs.lock);if(sTagWs.receiveReady)SDL_SignalCondition(sTagWs.receiveReady);SDL_UnlockMutex(sTagWs.lock);}
#endif
}
#include "voice.h"
static int voice_ticket;static Uint64 voice_ticket_at;

#ifdef _WIN32
BOOLEAN WINAPI SystemFunction036(PVOID,ULONG);
#endif
static int tag_random(void *out,unsigned size){
#ifdef _WIN32
    return SystemFunction036(out,size)!=0;
#else
    FILE *f=fopen("/dev/urandom","rb");int ok;if(!f)return 0;
    ok=fread(out,1,size,f)==size;fclose(f);return ok;
#endif
}

static int cpu_fill,cpu_difficulty=2,local_room,ws_mode,ws_started,peer_mode;
static int configured_ffa,configured_quick;
static unsigned char shared_options_packet[TT_WIRE_BYTES];
static int shared_options_pending;
static unsigned tag_pending_coop;
void Port_TagModeOptions(int free_for_all,int quick){configured_ffa=free_for_all==1;configured_quick=quick==1;}
int Port_TagFreeForAll(void){return state.free_for_all;}
/* Local Room only: a Free for All fought in teams ("squads"). The room keeps its two columns (team 0 and 1: the
 * lobby's two lists and the draft's two turns); a fighter's own team is its lobby slot divided by local_squad_size,
 * counted from 0. 1: every fighter alone, the classic Free for All. Online rooms never use it: the wire format has
 * no field for it, so their Free for All stays six fighters alone. */
static int local_squad_size=1;
int Port_TagSquadSize(void){return local_room&&state.free_for_all&&local_squad_size>1?local_squad_size:1;}
int Port_TagSquad(int seat){
    if(Port_TagSquadSize()<2||seat<0||seat>=TT_MAX_PLAYERS)return -1;
    return state.players[seat].lobby_slot/local_squad_size;
}
int Port_TagQueueWaiting(int queue){
    int counts[3];unsigned long long content; /* (Supabase's discovery, or Dragon Net: tag_signal.h) */
    if(queue<0||queue>=3||Port_TagDataFingerprint(&content)!=1||!TagSignal_QueueCounts(content,counts))return -1;
    return counts[queue];
}

static char ws_endpoint[384];

static void request(unsigned char *p);

static TtInputs received;
static int solo_cpu_fight(void);
#include "tag_team_sync_client.inc"

/* A room with one human has no remote fighter input to synchronize. Keep its
 * server membership and result protocol, but schedule its already-known input
 * locally so CPU play does not run at one round trip per simulation tick. A
 * second human cannot join a fight in progress; all multiplayer rooms retain
 * their authoritative frame queue. */
static int solo_cpu_fight(void){
    return state.phase==TT_FIGHT&&state.host==member&&Tt_Humans(&state)==1;
}

int Port_TagLocalBattle(void){return local_room||solo_cpu_fight();}

static int configured_left,configured_right,configure_pending;

static char chat_lines[6][192];static int chat_count;

static int cancel_pending;

void Port_TagWaitClear(void);
void Port_TagWaitResumed(void);

extern void Port_TagMenuSet(int,int);

int Port_TagDraftPending(void){return cancel_pending;}

void Port_TagInitialTeams(int left,int right){configured_left=left;configured_right=right;configure_pending=1;}

/* The room's load digest is a match-setup checksum, not a language or UI checksum.
 * Include the complete roster so a 2v2..5v5 session checks every selected fighter. */
static uint64_t tag_load_digest_word(uint64_t hash,uint32_t value){
    int i;for(i=0;i<4;++i){hash=(hash^(uint8_t)(value>>(i*8)))*0x100000001b3ULL;}return hash;
}
static uint64_t tag_load_digest(const TtRoom *r){
    uint64_t hash=0xcbf29ce484222325ULL;int i,count=Tt_Capacity(r);
    hash=tag_load_digest_word(hash,TT_PROTOCOL);
    hash=tag_load_digest_word(hash,(uint32_t)r->free_for_all);
    hash=tag_load_digest_word(hash,(uint32_t)r->content);
    hash=tag_load_digest_word(hash,(uint32_t)(r->content>>32));
    hash=tag_load_digest_word(hash,(uint32_t)r->team_size);
    hash=tag_load_digest_word(hash,(uint32_t)r->time);
    hash=tag_load_digest_word(hash,(uint32_t)r->delay);
    hash=tag_load_digest_word(hash,(uint32_t)count);
    if(count<0)count=0;if(count>TT_MAX_PLAYERS)count=TT_MAX_PLAYERS;
    for(i=0;i<count;++i){
        const TtPlayer *p=&r->players[i];
        hash=tag_load_digest_word(hash,(uint32_t)i);
        hash=tag_load_digest_word(hash,(uint32_t)p->team);
        hash=tag_load_digest_word(hash,(uint32_t)p->chara);
        hash=tag_load_digest_word(hash,(uint32_t)p->costume);
        hash=tag_load_digest_word(hash,(uint32_t)p->cpu);
        hash=tag_load_digest_word(hash,(uint32_t)p->difficulty);
        hash=tag_load_digest_word(hash,(uint32_t)p->confirmed);
    }
    return hash;
}

const char *Port_TagEndpoint(void){const char *s=getenv("BT4_TAG_SERVER");return s&&s[0]?s:TagSignal_Project();}

/* Keep clipboard strings and the 64-bit release fingerprint in the native
 * facade. The menu only passes its bounded code and receives a status. */
int Port_TagCopyCode(void){
    extern void PortTbo_Copy(const char *);
    if(strlen(room_code)!=6)return 0;
    PortTbo_Copy(room_code);return 1;
}
int Port_TagJoinCode(const char *code){
    unsigned long long content=0;char canonical[7];int i;
    extern const char *Port_NetNameGet(void);
    if(!code){snprintf(error,sizeof(error),"Enter a six-character room code.");return 0;}
    for(i=0;i<6;++i){unsigned char c=(unsigned char)code[i];
        if(c>='a'&&c<='z')c-=32;
        if(!((c>='A'&&c<='Z'&&c!='I'&&c!='O')||(c>='2'&&c<='9'))){snprintf(error,sizeof(error),"Use the six characters shown in the Tag Team lobby. Room codes do not contain I, O, 0 or 1.");return 0;}
        canonical[i]=(char)c;
    }
    if(code[6]){snprintf(error,sizeof(error),"Enter a six-character room code.");return 0;}canonical[6]=0;
    if(Port_TagDataFingerprint(&content)!=1){snprintf(error,sizeof(error),"This is an old or incompatible version. Apply the complete BT4 patch.");return 0;}
    Port_TagCPUOptions(0,2);
    if(!Port_TagConnect(Port_TagEndpoint()))return 0;
    Port_TagJoin(canonical,Port_NetNameGet(),content);
    return !error[0];
}

static SDL_AtomicInt sTagRenderActive;
static int sTagOwnCamera;
void Port_TagJointRecordMark(int tick){
    extern unsigned gPortVBlanks;
    if(getenv("BT4_RENDER_TEST")&&getenv("BT4_TAG_VIDEO_PIPE"))
        fprintf(stderr,"tag joint demo clock: tick=%d ms=%llu blank=%u\n",tick,
            (unsigned long long)SDL_GetTicks(),gPortVBlanks);
}
void Port_TagBattleRenderSet(int active){
    extern int Port_NetOwnCamera(void);
    if(active&&!SDL_GetAtomicInt(&sTagRenderActive))sTagOwnCamera=Port_NetOwnCamera();
    SDL_SetAtomicInt(&sTagRenderActive,active!=0);
}
int Port_TagBattleRenderActive(void){return SDL_GetAtomicInt(&sTagRenderActive);}

/* Cached verification of the compatible base data, independent of release labels. */
int Port_TagDataFingerprint(unsigned long long *out){
    extern int Port_BuildIdentity(unsigned long long *);
    const int status=Port_BuildIdentity(out);
#ifdef BT4_TAG_TEAM_EXPANDED
    /* Target switching is synchronized gameplay. Keep older clients out of these rooms. */
    if(status==1&&out)*out^=0x54414743414D3034ull;
#endif
    return status;
}

int Port_TagChatCount(void){return chat_count;}

const char *Port_TagChatLine(int i){return i>=0&&i<chat_count?chat_lines[i]:"";}

void Port_TagChatSend(const char *text){
    unsigned char p[512];
    const int seat=Port_TagSeat();
    if(!text||!text[0]||local_room||seat<0)return;
    const char *reason=PortChat_ReportReason(text);
    if(reason){
        Bt4MatchChat_Report(state.players[seat].name,NULL,room_code,NULL,"chat",reason);
        return;
    }
    /* Only the room's broadcast is displayed, including for the sender. */
    Ttw_Request(p,TTW_CHAT,state.epoch);
    snprintf((char*)p+16,160,"%s",text);
    request(p);
}



void Port_TagCPUOptions(int fill,int difficulty){cpu_fill=fill==1;cpu_difficulty=difficulty>=0&&difficulty<=4?difficulty:2;}

/* Keep a local transport incident even when a tester restarts the game and
 * bt3_log.txt is rotated. No room codes, names, voice tickets or credentials. */
static void tag_transport_report(const char *why){
    char path[2048],folder[1800];const char *base=SDL_GetBasePath();FILE *f;
    unsigned rx=0,tx=0;
    TagWs_QueueCounts(&rx,&tx);
    snprintf(folder,sizeof(folder),"%stbo/logs",base?base:"");SDL_CreateDirectory(folder);
    #ifdef _WIN32
    snprintf(path,sizeof(path),"%s/tag-transport-%lld-%u.txt",folder,(long long)time(NULL),(unsigned)GetCurrentProcessId());
#else
    snprintf(path,sizeof(path),"%s/tag-transport-%lld-%u.txt",folder,(long long)time(NULL),(unsigned)getpid());
#endif
    f=fopen(path,"a");if(!f)return;
    fprintf(f,"reason=%s\nphase=%d epoch=%u paced=%d ping_ms=%d relay_ping_ms=%d direct_route=%d next=%u latest=%u backlog=%d rx_queue=%u tx_queue=%u seconds_since_reply=%lld\n",
        why,state.phase,state.epoch,tag_paced,Port_TagPing(),tag_ping,tag_direct_route,received.next,tag_received_latest,tag_backlog(),rx,tx,(long long)(time(NULL)-last_heard));
    fclose(f);
}
static void fail(const char *why){tag_transport_report(why);SDL_SetAtomicInt(&tag_catchup,0);if(peer_mode)TagPeer_Close();TagDirect_Close();tag_direct_route=0;PortVoice_Leave(2);if(ws_mode)TagWs_Close();channel_close(&client);state.phase=TT_ABORTED;snprintf(error,sizeof(error),"%s",why);}

int Port_TagConnect(const char *server){

    char ip[64];const char *colon;int port;struct sockaddr_in a;

    Port_TagClose();

    /* CPU practice uses the same validated room model entirely in-process. */

    if ((!server || !server[0])) {

        local_room=1; member=1; return 1;

    }

#ifdef __ANDROID__
    /* Android (Dragon Rage prototype): Dragon Net's rooms only (TagSignal_Project); the TCP and WebSocket room servers
       are not built. Refused before any socket or thread opens. */
    if(strcmp(server,TagSignal_Project())){snprintf(error,sizeof(error),"This TAG TEAM server is not supported on Android.");return 0;}
#endif

    sock_init();
    if(!strcmp(server,TagSignal_Project())){
        if(!TagPeer_Open()){snprintf(error,sizeof(error),"Cannot initialize the direct connection.");return 0;}
        peer_mode=ws_mode=ws_started=1;tag_paced=1;tag_caps_sent=1;
        snprintf(ws_endpoint,sizeof(ws_endpoint),"%s",server);last_ping=last_heard=time(NULL);return 1;
    }
    if(!strncmp(server,"https://",8) || (getenv("BT4_RENDER_TEST")&&!strncmp(server,"http://127.0.0.1:",17))){

        if(strlen(server)>=sizeof(ws_endpoint)){snprintf(error,sizeof(error),"TAG TEAM endpoint is too long.");return 0;}

        ws_mode=1;snprintf(ws_endpoint,sizeof(ws_endpoint),"%s",server);return 1;

    }

    if(!server||!(colon=strrchr(server,':'))||colon-server>63){snprintf(error,sizeof(error),"Set a TAG TEAM server (IPv4:port) first.");return 0;}

    memcpy(ip,server,colon-server);ip[colon-server]=0;port=atoi(colon+1);

    memset(&a,0,sizeof(a));a.sin_family=AF_INET;a.sin_port=htons((unsigned short)port);

    if(port<1||port>65535||inet_pton(AF_INET,ip,&a.sin_addr)!=1){snprintf(error,sizeof(error),"Invalid TAG TEAM server address.");return 0;}

    client.sock=socket(AF_INET,SOCK_STREAM,IPPROTO_TCP);if(client.sock==TT_INVALID){fail("Cannot open TAG TEAM connection.");return 0;}

    nonblock(client.sock);no_delay(client.sock);connecting=1;last_ping=last_heard=time(NULL);

    if(connect(client.sock,(struct sockaddr*)&a,sizeof(a))<0&&!would_block()){fail("TAG TEAM server is unavailable.");return 0;}

    return 1;

}

static int offline_mode, offline_training;
void Port_TagClose(void){tag_stats_epoch=tag_stats_seed=0;tag_stats_finished=0;tag_stats_descriptor[0]=0;memset(shared_options_packet,0,sizeof(shared_options_packet));shared_options_pending=0;offline_mode=offline_training=0;if(peer_mode)TagPeer_Close();peer_mode=0;Port_TagWaitResumed();TagDirect_Close();tag_direct_supported=tag_direct_ticket=tag_direct_route=0;tag_direct_ticket_at=0;PortVoice_Leave(2);voice_ticket=0;voice_ticket_at=0;Port_TagMenuSet(0,0);Port_TagWaitClear();TagWs_Close();ws_mode=ws_started=0;ws_endpoint[0]=0;channel_close(&client);memset(&state,0,sizeof(state));memset(&received,0,sizeof(received));member=0;configure_pending=chat_count=cancel_pending=0;room_code[0]=error[0]=0;connecting=0;local_room=0;tag_caps_sent=tag_paced=tag_input_sent=tag_sync_count=0;tag_ping=-1;tag_ping_ack=0;tag_ping_at=0;tag_delay_margin=1;tag_delay_clean_frames=0;tag_delay_feedback_seen=0;tag_delay_adjusted=0;tag_pending_coop=0;tag_pending_buttons=tag_pending_l3=tag_pending_skip=0;tag_ping_count=tag_ping_cursor=0;tag_received_valid=0;SDL_SetAtomicInt(&tag_catchup,0);}

int Port_TagReselect(void){

    if(!local_room)return state.phase==TT_SELECT;

    if(state.host!=member || state.phase!=TT_SELECT)return 0;

    if(Tt_CancelSelect(&state,member,state.epoch)!=TT_OK)return 0;

    error[0]=0;

    return Tt_BeginSelect(&state,member,state.epoch)==TT_OK;

}

/* Private settings for the in-process draft. Never serialized into an online room. */
static int offline_custom, offline_beans;
int Port_TagOfflineMode(void){return local_room?offline_mode:0;}
int Port_TagOfflineTraining(void){return local_room&&offline_training;}
int Port_TagOfflineCustom(void){return Port_TagNetwork()?Port_TagOption("tag_off_custom",0):!Port_TagOfflineMode()||offline_custom;}
int Port_TagOfflineBeans(void){return Port_TagNetwork()?Port_TagOption("tag_off_senzu",0):Port_TagOfflineMode()?offline_beans:0;}

int Port_TagStartOffline(int mode,int left,int right,int time_limit,int difficulty,
                         int custom,int beans){
    int seat;
    if(mode<1||mode>4||(mode==4&&left<2)||left<1||left>5||right<1||right>5||
       time_limit<0||time_limit>4||difficulty<0||difficulty>4||beans<0||beans>5)
        return 0;
    if(!Port_TagConnect(NULL))return 0;
    offline_mode=offline_training=0;
    offline_custom=custom!=0;
    offline_beans=beans;
    Tt_Open(&state,member,"Player 1",2,0);
    state.time=time_limit;
    state.delay=0;
    if(Tt_SetTeams(&state,member,state.epoch,left,right)!=TT_OK)goto failed;
    for(seat=1;seat<left+right;++seat)
        if(Tt_SetSlot(&state,member,state.epoch,seat,1,difficulty)!=TT_OK)goto failed;
    state.players[0].difficulty=difficulty;
    if(Tt_BeginSelect(&state,member,state.epoch)!=TT_OK)goto failed;
    if(mode==4){
        /* P1/P2 retain native viewport/controller indices 0/1. Only the local
         * draft's team assignment changes; no online room layout is changed. */
        for(seat=0;seat<left+right;++seat)
            state.players[seat].team=seat<2||seat>=right+2?0:1;
    }
    offline_mode=mode==4?2:mode;
    memcpy(room_code,"LOCAL0",7);
    return 1;
failed:
    Port_TagClose();
    return 0;
}

static unsigned request_serial;
static struct {unsigned serial,command,epoch;Uint64 at;} request_history[128];
static void request(unsigned char *p){
    if(ws_mode&&tag_direct_route&&Ttw_Read(p+4)==TTW_INPUT){if(!TagDirect_Send(p))fail("The TAG TEAM coordinator connection was lost.");return;}
    unsigned serial=++request_serial,slot=serial%128;
    request_history[slot].serial=serial;request_history[slot].command=Ttw_Read(p+4);request_history[slot].epoch=Ttw_Read(p+8);
    request_history[slot].at=SDL_GetTicks();
    Ttw_Write(p+508,serial);
    if(getenv("BT4_RENDER_TEST")&&getenv("BT4_TAG_ONLINE_TEST")&&Ttw_Read(p+4)!=11&&Ttw_Read(p+4)!=17&&Ttw_Read(p+4)!=10)
        fprintf(stderr,"tag request: serial=%u cmd=%u epoch=%u phase=%d\n",serial,Ttw_Read(p+4),Ttw_Read(p+8),state.phase);

    if(peer_mode){if(!TagPeer_Send(p))fail("The direct connection to the room was lost.");}
    else if(ws_mode){if(!ws_started||!TagWs_Send(p))fail("TAG TEAM WebSocket send failed.");}

    else if(client.sock!=TT_INVALID&&!channel_queue(&client,p))fail("TAG TEAM send queue overflow.");

}

static int ws_start(const char *code){

    if(peer_mode)return 1;
    if(!ws_mode)return 1;

    if(ws_started||!TagWs_Open(ws_endpoint,code)){fail("Cannot open secure TAG TEAM room.");return 0;}

    ws_started=1;last_ping=last_heard=time(NULL);return 1;

}

int Port_TagStartTraining(void){
    if(!Port_TagStartOffline(1,2,2,4,1,0,0))return 0;
    offline_training=1;
    return 1;
}

void Port_TagOpenListedWithRules(int size,int limit,int delay,const char *name,uint64_t content,unsigned rules,int listed){
    if(configured_quick || delay<0 || delay>12)delay=0;
    if(configured_ffa&&configured_quick)size=3;

    if(local_room){

        Tt_Open(&state,member,name,size,content);state.time=limit;state.delay=delay;state.battle_rules=rules;
        Tt_SetMode(&state,member,state.epoch,configured_ffa);local_squad_size=1; /* (teams of a Free for All: Port_TagLocalSquads) */

        if(cpu_fill)Tt_FillCPU(&state,member,state.epoch,cpu_difficulty);

        memcpy(room_code,"LOCAL0",7);return;

    }

    if(ws_mode&&!peer_mode){static const char alphabet[]="ABCDEFGHJKLMNPQRSTUVWXYZ23456789";

        unsigned char random[6];int i;

        if(!tag_random(random,sizeof(random))){fail("Cannot create a secure room code.");return;}

        for(i=0;i<6;++i)room_code[i]=alphabet[random[i]&31];room_code[6]=0;

        if(!ws_start(room_code))return;

    }

    unsigned char b[TT_WIRE_BYTES];Ttw_Request(b,TTW_OPEN,0);Ttw_Write(b+12,size);Ttw_Write(b+16,limit);Ttw_Write(b+20,delay);

    write64(b+24,content);if(name)snprintf((char*)b+32,20,"%s",name);

    Ttw_Write(b+52,cpu_fill);Ttw_Write(b+56,cpu_difficulty);
    Ttw_Write(b+60,configured_ffa);Ttw_Write(b+64,configured_quick);
    Ttw_Write(b+TTW_OPEN_BATTLE_RULES,rules);
    Ttw_Write(b+TTW_OPEN_LISTED,listed!=0);
#ifdef BT4_TAG_TEAM_EXPANDED
    {TtOptions options;extern int Port_Setting(const char*,int);Tt_OptionsDefault(&options);
        static const char *const keys[]={"tag_off_custom","tag_off_senzu","tag_off_joint","tag_off_fusion","tag_fusion_seconds",
        "tag_revive_team1","tag_revive_team2","tag_revive_seconds","tag_revive_charge","tag_revive_health","tag_revive_radius","tag_revive_cpu","tag_revive_opacity"};
        for(int i=0;i<TT_OPTION_SCALARS;++i)options.value[i]=Port_Setting(keys[i],options.value[i]);
        static const char *const fields[]={"scale","max","start","percent","freeze"};
        int teamIndex[2]={0};for(int i=0;i<10;++i){int team=i<configured_left+configured_right?(i==0?0:i==1?1:i<configured_left+1?0:1):i&1;
            int slot=teamIndex[team]++;if(slot>=5)slot=4;
            if(!configured_quick){
                char key[24];
                options.version=TT_OPTION_COMBAT_VERSION;
                snprintf(key,sizeof(key),"tag_combat%d%d",team+1,slot+1);
                options.value[TT_OPTION_LEGACY_WORDS+i]=Port_Setting(key,TT_COMBAT_DEFAULT);
            }
            for(int f=0;f<5;++f){char key[24];snprintf(key,sizeof(key),"tag_hp%d%d_%s",team+1,slot+1,fields[f]);
                options.value[TT_OPTION_SCALARS+i*5+f]=Port_Setting(key,options.value[TT_OPTION_SCALARS+i*5+f]);}}
        if(configured_quick){Tt_OptionsDefault(&options);options.value[TT_OPT_PRESETS]=0;}
        if(!Tt_OptionsValid(&options)){fail("Invalid shared TAG TEAM settings.");return;}
        Ttw_PutOptions(b+TTW_OPEN_OPTIONS,&options);
    }
#endif
    request(b);

}

void Port_TagOpenWithRules(int size,int limit,int delay,const char *name,uint64_t content,unsigned rules){
    Port_TagOpenListedWithRules(size,limit,delay,name,content,rules,0);
}

void Port_TagOpen(int size,int limit,int delay,const char *name,uint64_t content){
    Port_TagOpenWithRules(size,limit,delay,name,content,0);
}

void Port_TagJoin(const char *code,const char *name,uint64_t content){
    configured_quick=0;

    unsigned char b[TT_WIRE_BYTES];Ttw_Request(b,TTW_JOIN,0);if(!code||strlen(code)!=6)return;

    if(!ws_start(code))return;

    memcpy(b+12,code,6);write64(b+24,content);if(name)snprintf((char*)b+32,20,"%s",name);
#ifdef BT4_TAG_TEAM_EXPANDED
    Ttw_Write(b+TTW_JOIN_BATTLE_RULES,3);
#endif
    request(b);

}

void Port_TagCommand(int command,int a,int b){

    if(local_room){

        int rc=TT_BAD_PHASE;

        if(command==TTW_RESULT && a==1){
            int i;state.result_choice=1;++state.epoch;++state.revision;state.phase=TT_SELECT;
            for(i=0;i<Tt_Count(&state);++i){state.players[i].confirmed=0;state.players[i].chara=-1;state.players[i].ended=state.players[i].loaded=state.players[i].armed=0;}
            rc=TT_OK;
        }
        if(command==TTW_SELECT)rc=Tt_BeginSelect(&state,member,state.epoch);

        if(command==TTW_CANCEL_SELECT)rc=Tt_CancelSelect(&state,member,state.epoch);

        if(command==TTW_CHOOSE)rc=Tt_ChooseSeat(&state,member,state.epoch,Port_TagDraftSeat(),a,b);

        if(rc)snprintf(error,sizeof(error),"Cannot apply room action (%d).",rc);else error[0]=0;

        return;

    }

    unsigned char packet[TT_WIRE_BYTES];Ttw_Request(packet,command,state.epoch);

    if(command==TTW_CANCEL_SELECT)cancel_pending=1;

    Ttw_Write(packet+12,a);Ttw_Write(packet+16,b);
    /* Each client recomputes this from the shared, complete roster. The host
     * establishes it at LOAD; every LOADED acknowledgement must match it. */
    write64(packet+24,(command==TTW_LOAD||command==TTW_LOADED)?Tt_LoadDigest(&state):state.load_digest);

    if(command==TTW_CHOOSE){Ttw_Write(packet+20,(uint32_t)Port_TagDraftSeat());memset(packet+24,0,16);}

    request(packet);

}

static int tag_read_packet(unsigned char *packet,Uint64 *at,int *direct){
    int n;*direct=0;if(peer_mode){n=TagPeer_Read(packet,(uint64_t*)at);if(n>0)*direct=Ttw_Read(packet+4)==TTW_FRAME;return n;}if(!ws_mode)return channel_read(&client);
    n=TagWs_Read(packet,at);if(n)return n;
    if(tag_direct_route&&state.phase==TT_FIGHT&&TagDirect_Read(packet,(uint64_t*)at)){*direct=1;return 1;}
    return 0;
}
static void tag_character_report(void){
    extern int Port_BattleOutcome(int *bits);
    extern void Port_OnlineTagObserve(const TtRoom *,const char *,int,int);
    if(!peer_mode||state.phase!=TT_FIGHT||!Port_TagBattleRenderActive())return;
    if(tag_stats_epoch!=state.epoch||tag_stats_seed!=state.seed){
        if(!TagPeer_Descriptor(tag_stats_descriptor,sizeof(tag_stats_descriptor)))return;
        tag_stats_epoch=state.epoch;tag_stats_seed=state.seed;tag_stats_finished=0;
        Port_OnlineTagObserve(&state,tag_stats_descriptor,3,0);
    }
    if(!tag_stats_finished){int bits=0,battle=Port_BattleOutcome(&bits);if(battle>=4&&battle<=6&&(bits&15)){
        Port_OnlineTagObserve(&state,tag_stats_descriptor,battle,bits);tag_stats_finished=1;
    }}
}
void Port_TagPoll(void){
    tag_character_report();

    int n=0,work=0,direct=0;Uint64 arrived=0;if(ws_mode?!ws_started:client.sock==TT_INVALID)return;
    if(peer_mode&&TagPeer_Status()<0){const char *why=TagPeer_Error();fail(why?why:"Could not establish or maintain a direct connection to the room.");return;}
    if(tag_direct_route&&TagDirect_Active()<0){fail("This client fell too far behind the TAG TEAM coordinator.");return;}

    if(connecting){fd_set wr,er;struct timeval tv={0,0};int e=0;int len=sizeof(e);

        FD_ZERO(&wr);FD_ZERO(&er);FD_SET(client.sock,&wr);FD_SET(client.sock,&er);

        select((int)client.sock+1,NULL,&wr,&er,&tv);

        if(FD_ISSET(client.sock,&er)){fail("TAG TEAM server is unavailable.");return;}

        if(!FD_ISSET(client.sock,&wr)){if(time(NULL)-last_ping>8)fail("TAG TEAM connection timed out.");return;}

        getsockopt(client.sock,SOL_SOCKET,SO_ERROR,(char*)&e,&len);

        if(e){fail("TAG TEAM server is unavailable.");return;}connecting=0;

    }

    if(!ws_mode&&!channel_flush(&client)){fail("TAG TEAM connection was lost.");return;}

    while(work++<256&&(n=tag_read_packet(client.in,&arrived,&direct))>0){int result;

        /* Refresh liveness on BOTH control/relay packets AND valid direct TTW_FRAME traffic so
           heavy 5v5 loading screens or direct P2P fights never trigger a false server timeout. */
        if(!direct || Ttw_Read(client.in)==TT_PROTOCOL)last_heard=time(NULL);

        if(Ttw_Read(client.in)==TT_PROTOCOL&&Ttw_Read(client.in+4)==TT_SYNC_NOTICE){tag_sync_notice(client.in);continue;}
        if(Ttw_Read(client.in)==TT_PROTOCOL&&Ttw_Read(client.in+4)==TT_CAPS_NOTICE){
            tag_paced=(Ttw_Read(client.in+12)&TT_CAP_PACED_INPUT)&&Ttw_Read(client.in+16)==TT_TAG_SPEED_PERCENT;
            tag_direct_supported=(Ttw_Read(client.in+44)&TT_CAP_DIRECT_INPUT)!=0;
            tag_direct_route=tag_direct_supported&&Ttw_Read(client.in+24)==1&&Ttw_Read(client.in+40)==state.epoch;
            fprintf(stderr,"tag transport: paced-input=%d speed=%u relay-ping-ms=%d direct=%d\n",tag_paced,Ttw_Read(client.in+16),tag_ping,tag_direct_route);continue;
        }
        if(Ttw_Read(client.in)==TT_PROTOCOL&&Ttw_Read(client.in+4)==TTW_FRAME){
            if(tag_direct_route&&!direct)continue;

            uint32_t epoch=Ttw_Read(client.in+8),frame=Ttw_Read(client.in+12);int seat;

            /* Input already in flight when a round ends belongs to that old
             * round. Discard it; it cannot mutate the next round's ring. A
             * future epoch is still a protocol error and is reported. */
            if(epoch!=state.epoch){if((int32_t)(epoch-state.epoch)<0)continue;fail("Unexpected TAG TEAM input epoch.");return;}
            if(state.phase!=TT_FIGHT)continue;

            if(received.epoch!=epoch)Tt_InputsReset(&received,epoch,Tt_Count(&state));

            /* A consumed authoritative frame is idempotent, including the
             * server echo used by one-human CPU rooms. */
            if((int32_t)(frame-received.next)<0)continue;

            if(tag_paced&&Ttw_Read(client.in+492)==0x32535442u)tag_delay_feedback(frame,Ttw_Read(client.in+496));

            if(tag_paced&&(int32_t)(frame-received.next)>=TT_INPUT_HISTORY){
                fprintf(stderr,"tag local backlog exceeded: next=%u incoming=%u capacity=%d\n",received.next,frame,TT_INPUT_HISTORY);
                fail("This client fell too far behind the battle. The other players can continue.");return;
            }

            for(seat=0;seat<Tt_Count(&state);++seat)

                if(Tt_InputPut(&received,epoch,seat,frame,client.in+16+seat*TT_PAD_BYTES)!=TT_OK){fail("Invalid TAG TEAM input frame.");return;}

            if(!tag_received_valid||tag_received_epoch!=epoch||(int32_t)(frame-tag_received_latest)>0)tag_received_latest=frame;
            tag_received_epoch=epoch;tag_received_valid=1;tag_update_catchup();

            continue;

        }

        if(Ttw_Read(client.in)==TT_PROTOCOL&&Ttw_Read(client.in+4)==105){
            char cap[65];unsigned char raw[32];memcpy(cap,client.in+16,64);cap[64]=0;
            if(tag_direct_supported&&Upd_HexBytes(cap,raw,32)&&Port_TagSeat()>=0){tag_direct_ticket=1;TagDirect_Session(ws_endpoint,room_code,cap,member);TagDirect_RelayPing(tag_ping);}
            continue;
        }
        if(Ttw_Read(client.in)==TT_PROTOCOL&&Ttw_Read(client.in+4)==102){
            char cap[65];int i,ok=1;memcpy(cap,client.in+16,64);cap[64]=0;
            for(i=0;i<64;++i)if(!((cap[i]>='0'&&cap[i]<='9')||(cap[i]>='a'&&cap[i]<='f')))ok=0;
            if(ok&&Port_TagSeat()>=0){voice_ticket=1;PortVoice_Session(2,ws_endpoint,room_code,cap,Port_TagSeat(),state.players[Port_TagSeat()].name);}
            continue;
        }
        if(Ttw_Read(client.in)==TT_PROTOCOL&&Ttw_Read(client.in+4)==TTW_CHAT){

            int seat=Tt_Seat(&state,Ttw_Read(client.in+12));char text[CHAT_TEXT+1];
            PortChat_Clean((const char *)client.in+16,(int)strnlen((const char *)client.in+16,159),text);

            if(seat>=0){if(chat_count==6){memmove(chat_lines,chat_lines+1,5*sizeof(chat_lines[0]));--chat_count;}

                snprintf(chat_lines[chat_count++],192,"%s: %s",state.players[seat].name,text);}

            continue;

        }

        if(Ttw_Read(client.in)==TT_PROTOCOL&&Ttw_Read(client.in+4)==TTW_OPTIONS_STATE){memcpy(shared_options_packet,client.in,TT_WIRE_BYTES);continue;}
        if(!Ttw_Decode(client.in,&state,&member,&result,room_code)){fail("Incompatible TAG TEAM server.");return;}
#ifdef BT4_TAG_TEAM_EXPANDED
        if(state.phase!=TT_CLOSED&&!state.options_hash){fail("This TAG TEAM room needs the same updated test build on every client.");return;}
#endif
        if(state.options_hash&&!Ttw_ApplyOptions(shared_options_packet,&state)){fail("Shared TAG TEAM settings are missing or incompatible.");return;}
        shared_options_pending=0;
        /* (voice's negotiation goes through Supabase only: none for a Dragon Net room, tag_signal.h) */
        if(peer_mode&&!result&&!TagSignal_DragonNet()){
            char descriptor[8192];PortVoiceRoomMember people[TT_MAX_PLAYERS];int i,count=0;
            if(TagPeer_Descriptor(descriptor,sizeof(descriptor))){
                for(i=0;i<Tt_Count(&state);++i)if(!state.players[i].cpu&&state.players[i].member){
                    people[count].id=state.players[i].member;people[count].seat=i;people[count].team=state.players[i].team;
                    snprintf(people[count].name,sizeof(people[count].name),"%s",state.players[i].name);++count;
                }
                PortVoice_P2PSession(2,descriptor,people,count);
            }
        }
        if(received.epoch!=state.epoch || (state.phase!=TT_FIGHT&&received.seats!=Tt_Count(&state))){
            /* A result choice starts a new epoch before its first input arrives.
             * Buffered inputs from the preceding fight must not advance the
             * new simulation while the direct route is reconnecting. Lobby
             * admission can grow the roster without changing its epoch; bind
             * the ring to that final roster before any fight frames arrive. */
            Tt_InputsReset(&received,state.epoch,Tt_Count(&state));
            tag_received_valid=0;SDL_SetAtomicInt(&tag_catchup,0);
        }
        TagDirect_State(client.in);
        if(state.phase!=TT_FIGHT&&state.phase!=TT_ARMED)tag_direct_route=0;
        tag_update_catchup();
        {unsigned ack=Ttw_Read(client.in+508),slot=ack%128;
            if(ack&&ack!=tag_ping_ack&&request_history[slot].serial==ack&&request_history[slot].command==TTW_PING){
                Uint64 at=ws_mode?arrived:SDL_GetTicks();tag_ping_ack=ack;
                if(at>=request_history[slot].at){tag_ping_sample((unsigned)(at-request_history[slot].at));TagDirect_RelayPing(tag_ping);}
            }
        }

        if(state.phase==TT_LOBBY || result)cancel_pending=0;

        if(result){static const char *messages[]={"","Wrong room phase.","Room or player not found.","This room is full.","Only the host can do that.","Wait for your team's turn.","Invalid fighter or room settings.","Waiting for all players.","The room changed. Try again.","The room setup or base game data does not match.","The battle states remained different. A synchronization report was saved in tbo/logs."};
            unsigned ack=Ttw_Read(client.in+508),slot=ack%128;
            fprintf(stderr,"tag request rejected: result=%d epoch=%u phase=%d ack=%u command=%u sent-epoch=%u\n",result,state.epoch,state.phase,ack,request_history[slot].serial==ack?request_history[slot].command:0,request_history[slot].serial==ack?request_history[slot].epoch:0);

            snprintf(error,sizeof(error),"%s",result>0&&result<=TT_DESYNC?messages[result]:"TAG TEAM request rejected.");}

        else error[0]=0;

        if(!result&&getenv("BT4_RENDER_TEST")&&getenv("BT4_TAG_ONLINE_TEST")&&state.phase==TT_LOBBY){fprintf(stderr,"tag online code=%s humans=%d\n",room_code,Tt_Humans(&state));fflush(stderr);}

        if(!result && state.phase==TT_LOBBY && member==state.host && configure_pending==1){

            configure_pending=2;Port_TagTeams(configured_left,configured_right);

        }else if(!result && state.phase==TT_LOBBY && state.epoch>1 && configure_pending==2)configure_pending=0;

    }

    if(ws_mode&&!peer_mode&&Port_TagSeat()>=0&&!tag_caps_sent){
        unsigned char b[512];Ttw_Request(b,TT_CAPS_COMMAND,state.epoch);Ttw_Write(b+12,TT_CAP_PACED_INPUT|TT_CAP_DETAILED_SYNC|(TagDirect_Available()?TT_CAP_DIRECT_INPUT:0));request(b);tag_caps_sent=1;
    }
    if(ws_mode&&!peer_mode&&tag_direct_supported&&!tag_direct_ticket&&Port_TagSeat()>=0&&TagDirect_Available()&&SDL_GetTicks()-tag_direct_ticket_at>=1000){
        unsigned char b[512];Ttw_Request(b,23,state.epoch);request(b);tag_direct_ticket_at=SDL_GetTicks();
    }
    if(ws_mode&&!peer_mode&&!voice_ticket&&Port_TagSeat()>=0&&SDL_GetTicks()-voice_ticket_at>=1500){
        unsigned char b[512];Ttw_Request(b,TTW_VOICE_TICKET,state.epoch);request(b);voice_ticket_at=SDL_GetTicks();
    }
    if(n<0){fail("TAG TEAM connection was lost.");return;}

    if((!peer_mode||member)&&time(NULL)-last_heard>10){fail("TAG TEAM server stopped responding.");return;}

    if(SDL_GetTicks()-tag_ping_at>=(state.phase==TT_FIGHT?500:1000)){unsigned char b[TT_WIRE_BYTES];Ttw_Request(b,TTW_PING,state.epoch);request(b);last_ping=time(NULL);tag_ping_at=SDL_GetTicks();}

}

void Port_TagYield(void){
    if(peer_mode){TagPeer_Wait(4);return;}
    if(!ws_mode){SDL_Delay(4);return;}
#ifdef _WIN32
    if(!(tag_direct_route&&state.phase==TT_FIGHT&&TagDirect_Pending()))TagWs_Wait(4);
#else
    if(!sTagWs.lock){SDL_Delay(4);return;}
    SDL_LockMutex(sTagWs.lock);
    if(sTagWs.inRead==sTagWs.inWrite&&!(tag_direct_route&&state.phase==TT_FIGHT&&TagDirect_Pending())&&SDL_GetAtomicInt(&sTagWs.status)>=0)
        SDL_WaitConditionTimeout(sTagWs.receiveReady,sTagWs.lock,4);
    SDL_UnlockMutex(sTagWs.lock);
#endif
}

static int tag_wait_banner;
static uint64_t tag_wait_started;

void Port_TagWaitResumed(void){
    extern void Gs_NetworkWait(int);
    Gs_NetworkWait(0);
    if(tag_wait_started){
        extern void Port_PaceNetworkResume(unsigned long long);
        extern uint64_t gPortNetWaitNs;
        uint64_t elapsed=SDL_GetTicksNS()-tag_wait_started;
        tag_wait_started=0;
        gPortNetWaitNs+=elapsed;
        Port_PaceNetworkResume(elapsed);
    }
}

void Port_TagWaitClear(void){extern void Port_UiBanner(const char *,int);if(tag_wait_banner){Port_UiBanner(NULL,0);tag_wait_banner=0;}}

void Port_TagWait(int phase,int menu,int cursor,int show){

    extern void Gs_NetworkWait(int),Port_UiBanner(const char *,int);

    const char *text=NULL;
    if(!tag_wait_started)tag_wait_started=SDL_GetTicksNS();

    Port_TagMenuSet(menu,cursor);

    if(!menu&&show)text=phase<5?"TAG TEAM ONLINE\nConnecting players...":"TAG TEAM ONLINE\nWaiting for players...";

    if(text){Port_UiBanner(text,0);tag_wait_banner=1;}else Port_TagWaitClear();

    Gs_NetworkWait(1);Port_TagYield();

}

volatile int gPortTagCaptureRequest;

void Port_TagCapture(void){if(getenv("BT4_RENDER_TEST")&&getenv("BT4_TAG_ONLINE_CAPTURE")){gPortTagCaptureRequest=1;fprintf(stderr,"tag online capture requested\n");}}

int Port_TagMovePlayer(int from,int to){if(local_room)return Tt_MovePlayer(&state,member,state.epoch,from,to)==TT_OK;Port_TagCommand(19,from,to);return !error[0];}

int Port_TagResultChoice(void){return state.result_choice;}

void Port_TagHash(unsigned frame,unsigned hash){
    unsigned char p[512];
    /* A round changes epoch before both clients finish their result fade.
     * Diagnostics from that transition are not fight commands. */
    if(state.phase!=TT_FIGHT){
        if(getenv("BT4_RENDER_TEST")&&getenv("BT4_TAG_ONLINE_TEST"))fprintf(stderr,"tag hash deferred: frame=%u epoch=%u phase=%d\n",frame,state.epoch,state.phase);
        return;
    }
    Ttw_Request(p,TTW_HASH,state.epoch);Ttw_Write(p+12,frame);Ttw_Write(p+16,hash);
    if(tag_sync_count==Tt_Count(&state)){
        int i,k;Ttw_Write(p+20,tag_sync_count);Ttw_Write(p+24,TT_SYNC_MAGIC);
        for(i=0;i<tag_sync_count;++i)for(k=0;k<TT_SYNC_WORDS;++k)Ttw_Write(p+TT_SYNC_OFFSET+(i*TT_SYNC_WORDS+k)*4,tag_sync_words[i][k]);
    }
    tag_sync_last_frame=frame;request(p);
}

int Port_TagPhase(void){return state.phase;}

int Port_TagCount(void){return Tt_Count(&state);}

int Port_TagCapacity(void){return state.phase>=TT_SELECT&&state.phase<=TT_FIGHT?Tt_Count(&state):Tt_Capacity(&state);}

int Port_TagSlots(void){return Tt_Capacity(&state);}

int Port_TagTeam(int seat){return seat>=0&&seat<Tt_Capacity(&state)?state.players[seat].team:seat&1;}

int Port_TagTeamIndex(int seat){int i,n=0;for(i=0;i<seat;++i)if(Port_TagTeam(i)==Port_TagTeam(seat))++n;return n;}

int Port_TagTeamCount(int team){return Tt_TeamCount(&state,team,1);}

int Port_TagTeamSlots(int team){return Tt_TeamCount(&state,team,0);}

int Port_TagTeams(int left,int right){

    /* (two plain columns again: a Free for All laid out by Port_TagLocalSquads goes back to every fighter alone) */
    if(local_room){int ok=Tt_SetTeams(&state,member,state.epoch,left,right)==TT_OK;if(ok)local_squad_size=1;return ok;}

    Port_TagCommand(TTW_TEAMS,left,right);return !error[0];

}

/* Lays a Local Room's Free for All out as `teams` teams of `size` fighters, up to TT_MAX_PLAYERS in all (size 1:
 * every fighter alone; six of them is the room Tt_SetTeams(3,3) makes for the classic Free for All). The two columns
 * take the teams in turn (1, 3, 5 on the left; 2, 4 on the right), a team's fighters one after the other: the lobby
 * lists each team together, and its fighters start the fight side by side. 0: not done (an online room, no Free for
 * All, or a layout out of range). */
int Port_TagLocalSquads(int teams,int size){
    int i,total=teams*size,left=0,rc;
    if(!local_room||!state.free_for_all||size<1||size>TT_TEAM_MAX||teams<(size>1?2:3)||total>TT_MAX_PLAYERS)return 0;
    if(size>1)for(i=0;i<total;++i)left+=!((i/size)&1);else left=(total+1)/2;
    /* (Tt_SetTeams admits a Free for All of six only, as the online rooms have it) */
    state.free_for_all=0;rc=Tt_SetTeams(&state,member,state.epoch,left,total-left);state.free_for_all=1;
    if(rc!=TT_OK)return 0;
    if(size>1)for(i=0;i<total;++i)state.players[i].team=(i/size)&1;
    local_squad_size=size;
    return 1;
}

int Port_TagSlot(int seat,int cpu,int difficulty){

    if(local_room)return Tt_SetSlot(&state,member,state.epoch,seat,cpu,difficulty)==TT_OK;

    unsigned char p[512];Ttw_Request(p,TTW_SLOT,state.epoch);Ttw_Write(p+12,seat);Ttw_Write(p+16,cpu);Ttw_Write(p+20,difficulty);request(p);return !error[0];

}

int Port_TagNetwork(void){return !local_room&&(ws_mode||client.sock!=TT_INVALID);}

int Port_TagStage(void){return state.stage;}

int Port_TagBgm(void){return state.bgm;}

int Port_TagAttacks(void){return 1;}

unsigned Port_TagSeed(void){return state.seed;}

int Port_TagRoomDelay(void){return state.delay;}

int Port_TagDelay(void){
    int lead=1,full=1,margin=0,total,ping=Port_TagPing();
    if(local_room||solo_cpu_fight()||!tag_paced)return state.delay;
    if((tag_direct_route||peer_mode)&&member==state.host){
        total=state.delay+tag_backlog();
        return total>120?120:total;
    }
    /* Use estimated one-way relay time, not the full RTT. The Worker reports
     * late seats in each authoritative frame; that feedback raises this margin
     * only when this player's input actually misses a deadline. */
    if(tag_paced&&ping>0){
        lead=(ping*342+19999)/20000;
        full=(ping*342+9999)/10000;
        if(lead<1)lead=1;
        margin=tag_delay_margin;
        if(margin>full-lead)margin=full-lead;
    }
    /* New input belongs to the live server timeline even while this client
     * consumes old authoritative history after a local stall. */
    total=lead+margin;
    if(total<state.delay)total=state.delay;
    total+=tag_backlog();
    return total>120?120:total;
}

int Port_TagAllLoaded(void){int i;for(i=0;i<Tt_Count(&state);++i)if(!state.players[i].loaded)return 0;return Tt_Count(&state)>0;}

int Port_TagAllArmed(void){int i;for(i=0;i<Tt_Count(&state);++i)if(!state.players[i].armed)return 0;return Tt_Count(&state)>0;}

int Port_TagAllEnded(void){int i;for(i=0;i<Tt_Count(&state);++i)if(!state.players[i].ended)return 0;return Tt_Count(&state)>0;}

void Port_TagArena(int stage,int bgm,int attacks){unsigned char p[512];Ttw_Request(p,TTW_ARENA,state.epoch);Ttw_Write(p+12,stage);Ttw_Write(p+16,bgm);Ttw_Write(p+20,1);request(p);}



int Port_TagCanStart(void){return !shared_options_pending && !configure_pending && state.phase==TT_LOBBY && (!configured_quick||Tt_Humans(&state)==Tt_Capacity(&state)) && Tt_TeamCount(&state,0,1)>0 && Tt_TeamCount(&state,1,1)>0;}




static int shared_options_save(const TtOptions *options);
int Port_TagRulesV2(void){return state.options.version==TT_OPTION_COMBAT_VERSION;}
int Port_TagSharedReady(void){return state.options.version&&!shared_options_pending;}
unsigned Port_TagSharedCombat(int team,int slot,unsigned value,int save){
    int i,n=0;
    if(!Port_TagRulesV2()||team<0||team>1||slot<0||slot>=5)return TT_COMBAT_DEFAULT;
    for(i=0;i<state.slot_count;++i)if(state.players[i].team==team&&n++==slot){
        int index=TT_OPTION_LEGACY_WORDS+state.players[i].lobby_slot;
        if(save){
            TtOptions next=state.options;
            next.value[index]=value;
            return shared_options_save(&next)?value:(unsigned)state.options.value[index];
        }
        return (unsigned)state.options.value[index];
    }
    return TT_COMBAT_DEFAULT;
}
unsigned Port_TagActorCombat(int actor){
    if(!Port_TagRulesV2()||actor<0||actor>=Tt_Count(&state))return TT_COMBAT_DEFAULT;
    return (unsigned)state.options.value[TT_OPTION_LEGACY_WORDS+state.players[actor].lobby_slot];
}
/* Team changes use one authoritative transaction, including the last slot. */
int Port_TagSharedCombatTeam(int team,unsigned value){
    TtOptions next=state.options;
    if(!Port_TagRulesV2()||team<0||team>1)return 0;
    for(int i=0;i<state.slot_count;++i)if(state.players[i].team==team)
        next.value[TT_OPTION_LEGACY_WORDS+state.players[i].lobby_slot]=(int32_t)value;
    return shared_options_save(&next);
}
int Port_TagWithdrawSeat(int seat){
    unsigned char packet[TT_WIRE_BYTES];
    int rc;
    if(state.phase!=TT_SELECT||seat<0||seat>=Tt_Count(&state)||!state.players[seat].confirmed)return 0;
    if(state.players[seat].cpu ? !Port_TagHost() : seat!=Port_TagSeat())return 0;
    if(local_room){
        rc=Tt_ChooseSeat(&state,member,state.epoch,seat,-1,0);
        if(rc)return 0;error[0]=0;return 1;
    }
    if(!Port_TagRulesV2())return 0;
    Ttw_Request(packet,TTW_CHOOSE,state.epoch);
    Ttw_Write(packet+12,UINT32_MAX);
    Ttw_Write(packet+20,(uint32_t)seat);
    request(packet);
    return 1;
}
int Port_TagWithdrawChoice(void){return Port_TagWithdrawSeat(Port_TagSeat());}
int Port_TagOption(const char *key,int fallback){
    extern int Port_Setting(const char *,int);int index=Tt_OptionIndex(key);
    if(Port_TagNetwork())return state.options.version&&index>=0?state.options.value[index]:0;
    return Port_Setting(key,fallback);
}
int Port_TagSharedOption(const char *key,int fallback){
    extern int Port_Setting(const char *,int);
    return Port_TagNetwork()&&state.phase?Port_TagOption(key,fallback):Port_Setting(key,fallback);
}
static int shared_options_save(const TtOptions *options){
    unsigned char p[512];
    if(configured_quick||state.phase!=TT_LOBBY||member!=state.host||!Port_TagSharedReady()||!Tt_OptionsValid(options))return 0;
    Ttw_Request(p,TTW_OPTIONS,state.epoch);Ttw_PutOptions(p+24,options);shared_options_pending=1;request(p);return 1;
}
int Port_TagSharedSave(const char *key,int value){
    extern void Port_SettingSave(const char*,int);int index=Tt_OptionIndex(key);
    if(Port_TagNetwork()&&state.phase){TtOptions next=state.options;if(index<0)return 0;next.value[index]=value;return shared_options_save(&next);}
    Port_SettingSave(key,value);return 1;
}
int Port_TagSharedHealth(int team,int slot,int32_t values[5],int save){
    int i,n=0,found=-1;if(team<0||team>1||slot<0||slot>=5||!state.options.version)return 0;
    for(i=0;i<state.slot_count;++i)if(state.players[i].team==team&&n++==slot){found=state.players[i].lobby_slot;break;}
    if(found<0)return 0;
    if(save){TtOptions next=state.options;memcpy(next.value+TT_OPTION_SCALARS+found*5,values,20);return shared_options_save(&next);}
    memcpy(values,state.options.value+TT_OPTION_SCALARS+found*5,20);return 1;
}
int Port_TagSharedHealthAll(int32_t values[2][5][5]){
    TtOptions next=state.options;int index[2]={0};
    for(int i=0;i<state.slot_count;++i){int team=state.players[i].team,slot=index[team]++;
        if(slot>=5)return 0;memcpy(next.value+TT_OPTION_SCALARS+state.players[i].lobby_slot*5,values[team][slot],20);}
    return shared_options_save(&next);
}
int Port_TagActorHealth(int actor,int32_t values[5]){
    if(actor<0||actor>=Tt_Count(&state)||!state.options.version)return 0;
    memcpy(values,state.options.value+TT_OPTION_SCALARS+state.players[actor].lobby_slot*5,20);return 1;
}
const uint16_t *Port_TagPlayerItems(int actor){return actor>=0&&actor<Tt_Count(&state)&&state.options.version?state.players[actor].items:NULL;}
void Port_TagChoiceItems(int chara,int costume,const uint16_t items[8]){
    if(local_room){Port_TagCommand(TTW_CHOOSE,chara,costume);return;}
    unsigned char p[512];Ttw_Request(p,TTW_CHOOSE,state.epoch);Ttw_Write(p+12,chara);Ttw_Write(p+16,costume);Ttw_Write(p+20,Port_TagDraftSeat());
    for(int i=0;i<8;++i){unsigned v=Port_TagOfflineCustom()&&items?items[i]:0;if(v>350)return;p[24+i*2]=(unsigned char)v;p[25+i*2]=(unsigned char)(v>>8);}
    request(p);
}

int Port_TagTime(void){return state.time;}
unsigned Port_TagBattleRules(void){return state.battle_rules;}
int Port_TagSetBattleRules(unsigned rules){
    if(configured_quick||rules>TT_RULE_MASK||state.phase!=TT_LOBBY||member!=state.host)return 0;
    if(local_room)return Tt_SetBattleRules(&state,member,state.epoch,rules)==TT_OK;
    Port_TagCommand(TTW_BATTLE_RULES,(int)rules,0);
    return !error[0];
}

int Port_TagSeat(void){return Tt_Seat(&state,member);}

int Port_TagHumans(void){return Tt_Humans(&state);}

int Port_TagCPU(int seat){return seat>=0&&seat<TT_MAX_PLAYERS?state.players[seat].cpu:0;}

int Port_TagDifficulty(int seat){return seat>=0&&seat<TT_MAX_PLAYERS?state.players[seat].difficulty:0;}

int Port_TagDraftSeat(void){

    int team,seat=Port_TagSeat();

    if(seat<0)return -1;

    if(state.phase!=TT_SELECT)return -1;
    if(Port_TagRulesV2()){
        int i;
        if(!state.players[seat].confirmed)return seat;
        if(member==state.host)for(i=0;i<Tt_Count(&state);++i)
            if(state.players[i].cpu&&!state.players[i].confirmed)return i;
        return -1;
    }
    if(Tt_Turn(&state,Port_TagTeam(seat))==seat)return seat;

    if(member==state.host)for(team=0;team<2;++team){int turn=Tt_Turn(&state,team);if(turn>=0&&state.players[turn].cpu)return turn;}

    return -1;

}

int Port_TagTurn(void){int s=Port_TagSeat();return s>=0?Tt_Turn(&state,Port_TagTeam(s)):-1;}

int Port_TagHost(void){return member&&member==state.host;}

int Port_TagPlayerChara(int seat){return seat>=0&&seat<TT_MAX_PLAYERS?state.players[seat].chara:-1;}

int Port_TagPlayerCostume(int seat){return seat>=0&&seat<TT_MAX_PLAYERS?state.players[seat].costume:0;}

int Port_TagConfirmed(int seat){return seat>=0&&seat<TT_MAX_PLAYERS?state.players[seat].confirmed:0;}

const char *Port_TagPlayerName(int seat){return seat>=0&&seat<TT_MAX_PLAYERS?state.players[seat].name:"";}

const char *Port_TagCode(void){return room_code;}

const char *Port_TagError(void){return error;}

/* A direction is an enum. Preserve the newest direction across a delay
 * change, and keep a left-stick click pending independently of that choice. */
static unsigned tag_merge_target_input(unsigned previous, unsigned current){
    unsigned direction=current&0x0e;
    if(direction==0||direction>8)direction=previous&0x0e;
    return (current&0x30)|direction|((previous|current)&1u);
}

/* Keep the authoritative cursor and local input outside the rewindable simulation. */
#define TAG_ROLL_MAX 4
typedef struct TagRollbackState {
    int limit, hasLast;
    uint32_t resendBefore, replayUntil;
    unsigned replayAudioFrom;
    TtInputFrame history[TT_INPUT_HISTORY];
    struct LocalFrame { uint32_t frame; int valid; unsigned char pad[TT_PAD_BYTES]; } local[TT_INPUT_HISTORY];
    unsigned char last[TT_MAX_PLAYERS][TT_PAD_BYTES];
} TagRollbackState;
static TagRollbackState tagRoll;

void Port_TagRollbackReset(void) {
    extern int Port_Setting(const char *,int), Port_RollCan(void);
    memset(&tagRoll,0,sizeof(tagRoll));
    int limit=Port_Setting("tag_net_rollback",0);
    if(limit>0 && limit<=TAG_ROLL_MAX && Port_TagSeat()>=0 && !solo_cpu_fight() && Port_RollCan())
        tagRoll.limit=limit;
}

static void tag_roll_local(uint32_t frame,const unsigned char *pad) {
    if(!tagRoll.limit)return;
    struct LocalFrame *slot=&tagRoll.local[frame%TT_INPUT_HISTORY];
    slot->frame=frame;slot->valid=1;memcpy(slot->pad,pad,TT_PAD_BYTES);
}

int Port_TagRollbackEnabled(void) {return tagRoll.limit!=0;}
int Port_TagRollbackReplay(void) {return tagRoll.replayUntil!=0;}
void Port_TagRollbackStop(void) {
    extern int gPortResim;
    if(tagRoll.replayUntil) gPortResim=0;
    tagRoll.limit=0;
    tagRoll.replayUntil=0;
}
int Port_TagRollbackSkipSend(uint32_t frame) {return tagRoll.limit && frame<tagRoll.resendBefore;}
int Port_TagRollbackUnconfirmed(uint32_t executed) {return tagRoll.limit && executed>received.next;}

static void tag_roll_rewind(uint32_t first,uint32_t frame) {
    extern int gPortResim;extern unsigned gPortVBlanks;
    extern void Port_RollBack(int depth);
    tagRoll.replayUntil=frame;
    tagRoll.replayAudioFrom=gPortVBlanks-2u*(frame-first);
    gPortResim=1;
    if(getenv("BT4_RENDER_TEST")&&getenv("BT4_TAG_ROLL_AUDIT"))
        fprintf(stderr,"tag rollback: rewound %u frame(s) at %u\n",frame-first,first);
    Port_RollBack(frame-first);
    abort();
}

void Port_TagRollbackFence(uint32_t frame) {
    if (Port_TagRollbackUnconfirmed(frame)) tag_roll_rewind(received.next,frame);
}
int Port_TagSendInput(uint32_t frame,const unsigned char pad[TT_PAD_BYTES]){
    /* The original camera distance affects native targeting angles. Carry the
     * owner's choice with the shared input, never read a local preference on
     * the receiving simulation. Byte 10 was reserved; the packet stays 18 bytes. */
    unsigned char withCamera[TT_PAD_BYTES];
    memcpy(withCamera,pad,TT_PAD_BYTES);withCamera[10]=(unsigned char)(0x80|sTagOwnCamera);pad=withCamera;

    unsigned char packet[TT_WIRE_BYTES];

    if(state.phase!=TT_FIGHT||!pad||(ws_mode?!ws_started:client.sock==TT_INVALID))return 0;
    if(solo_cpu_fight()){
        unsigned f;int i,seat=Tt_Seat(&state,member);
        const unsigned char neutral[TT_PAD_BYTES]={0,0,0,0,127,127};
        if(received.epoch!=state.epoch)Tt_InputsReset(&received,state.epoch,Tt_Count(&state));
        if(frame==(unsigned)state.delay&&received.next==0){
            /* Match the Worker's startup padding exactly. */
            for(f=0;f<(unsigned)state.delay;++f)for(i=0;i<Tt_Count(&state);++i)
                if(Tt_InputPut(&received,state.epoch,i,f,neutral)!=TT_OK){fail("Invalid CPU practice startup frame.");return 0;}
            fprintf(stderr,"tag CPU battle: local input scheduling, humans=1 delay=%d\n",state.delay);
        }
        for(i=0;i<Tt_Count(&state);++i)
            if(Tt_InputPut(&received,state.epoch,i,frame,i==seat?pad:neutral)!=TT_OK){fail("Invalid CPU practice input frame.");return 0;}
    }
    if(solo_cpu_fight())return 1;
    if(tag_paced){
        uint32_t next;
        if(tag_input_epoch!=state.epoch){
            tag_input_sent=0;tag_input_epoch=state.epoch;
            tag_pending_coop=0;tag_pending_buttons=tag_pending_l3=tag_pending_skip=0;tag_delay_adjusted=0;
            tag_delay_margin=1;tag_delay_clean_frames=0;tag_delay_feedback_seen=0;
        }
        if(tag_input_sent&&frame<=tag_input_latest){
            /* A shrinking lead cannot replace an immutable submitted frame.
             * Retain short taps for the next writable frame instead. */
            tag_pending_buttons|=Ttw_Read(pad);
            tag_pending_l3=tag_merge_target_input(tag_pending_l3,pad[6]);
            tag_pending_skip|=pad[8];tag_pending_coop|=pad[17]&13;return 1;
        }
        next=tag_input_sent?tag_input_latest+1:frame;
        if(!tag_input_sent)tag_input_first=frame;
        /* A larger lead must not leave holes for the server to replace with
         * neutral input. Preserve held controls but never repeat one-shot commands. */
        for(;next<=frame;++next){
            Ttw_Request(packet,TTW_INPUT,state.epoch);Ttw_Write(packet+12,next);
            if(next<frame){memcpy(packet+16,tag_input_pad,TT_PAD_BYTES);packet[22]&=0x30;packet[24]=0;}
            else{
                memcpy(packet+16,pad,TT_PAD_BYTES);Ttw_Write(packet+16,Ttw_Read(pad)|tag_pending_buttons);
                packet[22]=tag_merge_target_input(tag_pending_l3,pad[6]);
                packet[24]|=tag_pending_skip;packet[33]|=tag_pending_coop;
            }
            request(packet);if(state.phase!=TT_FIGHT)return 0;
            tag_roll_local(next,packet+16);
        }
        memcpy(tag_input_pad,pad,TT_PAD_BYTES);
        tag_pending_coop=0;tag_pending_buttons=tag_pending_l3=tag_pending_skip=0;
        tag_input_latest=frame;tag_input_sent=1;return 1;
    }
    Ttw_Request(packet,TTW_INPUT,state.epoch);Ttw_Write(packet+12,frame);memcpy(packet+16,pad,TT_PAD_BYTES);
    request(packet);
    if(state.phase==TT_FIGHT)tag_roll_local(frame,packet+16);
    return state.phase==TT_FIGHT;

}

/* Loopback regression fixture. Keep replay controls outside the game snapshot. */
enum { TAG_REPLAY_FIRST = 800, TAG_REPLAY_DEPTH = 3 };
static struct {
    unsigned char pad[TAG_REPLAY_DEPTH][TT_MAX_PLAYERS][TT_PAD_BYTES];
    unsigned checksum;
    int phase;
} tag_replay_audit;

void Port_TagReplayAuditReset(void) {
    tag_replay_audit.phase = 0;
}

int Port_TagReplayAuditAtCheck(unsigned frame) {
    return frame == TAG_REPLAY_FIRST + TAG_REPLAY_DEPTH - 1 && tag_replay_audit.phase < 2;
}

int Port_TagReplayAuditActive(void) {
    return tag_replay_audit.phase == 1;
}

int Port_TagReplayAuditInput(unsigned frame, unsigned char out[TT_MAX_PLAYERS][TT_PAD_BYTES]) {
    if (!Port_TagReplayAuditActive() || frame <= TAG_REPLAY_FIRST || frame >= TAG_REPLAY_FIRST + TAG_REPLAY_DEPTH) return 0;
    memcpy(out, tag_replay_audit.pad[frame - TAG_REPLAY_FIRST], sizeof(tag_replay_audit.pad[0]));
    return 1;
}

void Port_TagReplayAuditRecord(unsigned frame, const unsigned char pad[TT_MAX_PLAYERS][TT_PAD_BYTES]) {
    extern int Port_RollCan(void), Port_RollSave(void), gPortResim;
    if (tag_replay_audit.phase || frame < TAG_REPLAY_FIRST || frame >= TAG_REPLAY_FIRST + TAG_REPLAY_DEPTH) return;
    if (!Port_RollCan()) {
        fprintf(stderr, "tag replay test failed: missing executable snapshots\n");
        exit(3);
    }
    memcpy(tag_replay_audit.pad[frame - TAG_REPLAY_FIRST], pad, sizeof(tag_replay_audit.pad[0]));
    if (Port_RollSave()) gPortResim = 1;
}

void Port_TagReplayAuditCheck(unsigned frame, unsigned checksum) {
    extern void Port_RollBack(int depth);
    extern int gPortResim;
    if (!Port_TagReplayAuditAtCheck(frame)) return;
    if (!tag_replay_audit.phase) {
        tag_replay_audit.phase = 1;
        tag_replay_audit.checksum = checksum;
        gPortResim = 1;
        Port_RollBack(TAG_REPLAY_DEPTH);
        abort();
    }
    tag_replay_audit.phase = 2;
    gPortResim = 0;
    fprintf(stderr, "tag replay test: frames=%d original=%08x replay=%08x\n",
        TAG_REPLAY_DEPTH, tag_replay_audit.checksum, checksum);
    if (tag_replay_audit.checksum != checksum) exit(3);
}

int Port_TagTakeFrame(unsigned char out[TT_MAX_PLAYERS][TT_PAD_BYTES]);

static void tag_roll_confirm(uint32_t frame,const unsigned char pad[TT_MAX_PLAYERS][TT_PAD_BYTES]) {
    TtInputFrame *slot=&tagRoll.history[frame%TT_INPUT_HISTORY];
    slot->frame=frame;slot->mask=2;
    memcpy(slot->pad,pad,sizeof(slot->pad));memcpy(tagRoll.last,pad,sizeof(tagRoll.last));
    tagRoll.hasLast=1;
}

void Port_TagRollbackReconcile(uint32_t frame) {
    extern int gPortResim;extern unsigned gPortVBlanks;
    extern void PortSe_RunAgainEnds(unsigned first,unsigned live);
    unsigned char truth[TT_MAX_PLAYERS][TT_PAD_BYTES];
    uint32_t first=frame;
    if(!tagRoll.limit)return;
    if(tagRoll.replayUntil){
        if(frame<tagRoll.replayUntil)return;
        PortSe_RunAgainEnds(tagRoll.replayAudioFrom,gPortVBlanks);
        tagRoll.replayUntil=0;gPortResim=0;
    }
    while(received.next<frame){
        uint32_t index=received.next;
        TtInputFrame *slot=&tagRoll.history[index%TT_INPUT_HISTORY];
        if(!Port_TagTakeFrame(truth))break;
        if(first==frame && (slot->frame!=index || slot->mask!=1 ||
                memcmp(slot->pad,truth,received.seats*TT_PAD_BYTES))) first=index;
        tag_roll_confirm(index,truth);
    }
    if(first<frame)tag_roll_rewind(first,frame);
}

int Port_TagRollbackGet(uint32_t frame,int allow,unsigned char pad[TT_MAX_PLAYERS][TT_PAD_BYTES]) {
    extern int Port_RollSave(void),gPortResim;extern unsigned gPortVBlanks;
    extern void PortSe_BlankBegins(unsigned);
    if(!tagRoll.limit)return Port_TagTakeFrame(pad);
    TtInputFrame *slot=&tagRoll.history[frame%TT_INPUT_HISTORY];
    if(slot->frame==frame&&slot->mask==2){
        memcpy(pad,slot->pad,sizeof(slot->pad));gPortResim=Port_TagRollbackReplay();
        return 1;
    }
    if(frame==received.next&&Port_TagTakeFrame(pad)){
        tag_roll_confirm(frame,pad);
        gPortResim=Port_TagRollbackReplay();
        if(!gPortResim)PortSe_BlankBegins(gPortVBlanks);
        return 1;
    }
    if(tagRoll.replayUntil || !allow || !tagRoll.hasLast || frame-received.next>=(unsigned)tagRoll.limit){
        gPortResim=0;
        return 0;
    }
    /* Save before applying the guessed controls. The transport continues monotonically. */
    if(Port_RollSave())return Port_TagRollbackGet(frame,0,pad);
    memcpy(pad,tagRoll.last,sizeof(tagRoll.last));
    for(int seat=0;seat<received.seats;++seat){
        pad[seat][6]&=0x30;pad[seat][8]=0; /* no predicted targeting or sequence presses */
    }
    const int local=Port_TagSeat();
    const struct LocalFrame *submitted=&tagRoll.local[frame%TT_INPUT_HISTORY];
    if(local>=0&&submitted->valid&&submitted->frame==frame)memcpy(pad[local],submitted->pad,TT_PAD_BYTES);
    slot=&tagRoll.history[frame%TT_INPUT_HISTORY];
    slot->frame=frame;slot->mask=1;memcpy(slot->pad,pad,sizeof(slot->pad));
    PortSe_BlankBegins(gPortVBlanks);
    if(getenv("BT4_RENDER_TEST")&&getenv("BT4_TAG_ROLL_AUDIT")&&frame%60==0)
        fprintf(stderr,"tag rollback: predicted frame %u\n",frame);
    return 1;
}

void Port_TagRollbackSent(uint32_t frame){
    if(tagRoll.limit && frame>=tagRoll.resendBefore)tagRoll.resendBefore=frame+1;
}

int Port_TagTakeFrame(unsigned char out[TT_MAX_PLAYERS][TT_PAD_BYTES]){
    int ok=state.phase==TT_FIGHT&&received.epoch==state.epoch&&Tt_InputTake(&received,out)==TT_OK;
    tag_update_catchup();return ok;

}

#include <SDL3/SDL.h>

static uint32_t menu_test_offset;

unsigned Port_TagMenuMillis(void){

    if(getenv("BT4_RENDER_TEST") && getenv("BT4_TAG_CLOCK_TEST"))return menu_test_offset;

    return (uint32_t)SDL_GetTicks()+menu_test_offset;

}

void Port_TagMenuTestAdvance(unsigned ms){if(getenv("BT4_RENDER_TEST"))menu_test_offset+=ms;}

int Port_TagCancelSelect(void){

    if(state.phase!=TT_SELECT || Port_TagSeat()<0)return 0;

    if(!Port_TagHost())return 1;
    Port_TagCommand(TTW_CANCEL_SELECT,0,0);

    return !error[0];

}

#endif

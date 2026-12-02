/* Native Tag Team rooms. Up to ten input producers, up to ten read-only observers.
 * Reliable framed messages carry inputs, never another machine's raw memory.
 * Players predict up to eight blanks; observers consume confirmed inputs only.
 * Socket queues and camera choices are never restored by game rollback. */
#include "tag_net.h"
#include <SDL3/SDL.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#ifdef _WIN32
#include <winsock2.h>
#include <ws2tcpip.h>
#include <windows.h>
typedef SOCKET tn_socket;
#define TN_BAD INVALID_SOCKET
#else
#include <sys/socket.h>
#include <arpa/inet.h>
#include <netinet/tcp.h>
#include <fcntl.h>
#include <unistd.h>
#include <errno.h>
#ifdef __ANDROID__
#include <dlfcn.h>
#endif
typedef int tn_socket;
#define TN_BAD (-1)
#define closesocket close
#endif
#include "../../include/plat_game.h"
#include "../../include/env_cache.h"
#include "tag_link.h"
#include "../../include/tag_text.h"

extern void Gs_HoldFrame(void);
extern void Port_UiBanner(const char *text,int ms); /* ui.cpp: a line in the middle while the game waits */
extern int Port_RollCan(void),Port_RollSave(void),Port_PadRead(int,unsigned char *);
extern void Port_RollBack(int),Port_UiNotice(const char *);
extern int Port_TagOption(int);
extern unsigned long long Port_NetDigest(void);
extern int gPortResim;
/* (TEST BUILD of the input-arbitration prototype: the PC harness's measuring points, empty here) */
static void sim_rb_cause(int a){(void)a;}
static void sim_wait_cause(int a,unsigned long long b){(void)a;(void)b;}
static void sim_tn_sent(int a,unsigned b){(void)a;(void)b;}
static void sim_tn_recv(int a,unsigned b){(void)a;(void)b;}
static void sim_local_input(int a,unsigned b){(void)a;(void)b;}
static void sim_remote_input(int a,unsigned b,unsigned c){(void)a;(void)b;(void)c;}
static void sim_produced(int a,unsigned b,unsigned c,const unsigned char *d){(void)a;(void)b;(void)c;(void)d;}
int TagNet_CatchUp(void);
static int arb_dbg(void){static int d=-1;if(d<0)d=getenv("BT3_ARB_DEBUG")!=NULL;return d;}

enum { PROTOCOL=8, MAGIC=0x544e4554, PAD=18, RING=8192, MAX_PACKET=4096, QUEUE=262144,
       TN_HELLO=1, TN_CONFIG, TN_READY, TN_START, TN_LOADED, TN_GO, TN_INPUT, TN_DIGEST, TN_LEAVE, TN_REJECT, TN_EDIT, TN_FINISHED, TN_ROOM, TN_PING, TN_PEERS, TN_ROLE, TN_NOTICE, TN_PRACTICE_END,
       TN_HISTORY,TN_REPLAY_PROGRESS,TN_MEMBER,TN_PRACTICE_EDIT,TN_PRACTICE_LOADOUT,TN_BRACKET,TN_PONG,TN_ROSTER,TN_SCORES,TN_AUDIT,TN_AUDIT_DATA,TN_RANDSUM,TN_RANDSUM_DATA,TN_RANDCALLS,TN_RANDCALLS_DATA,TN_CLOCK,TN_ABORT,TN_CAP,TN_PACE,TN_PROPOSE,TN_FAST,TN_INPUTS,
       PEERS=TN_PLAYERS+TN_SPECTATORS-1, DELAY=2, ROLLBACK=8 };
typedef struct Peer {
    tn_socket fd;
    int role,hello,loaded,connecting,finished;
    unsigned char rx[MAX_PACKET+8],tx[QUEUE];
    unsigned rn,tn,off;
    Uint64 last;
    uint64_t hash[RING];
    unsigned hashStamp[RING];
    unsigned replayCursor,replayAck;
    unsigned encRound,encNext[TN_PLAYERS],decRound,decNext[TN_PLAYERS],fastHi[TN_PLAYERS]; /* (TN_INPUTS on this connection: round+1, next frame+1; 0: none yet) */
    unsigned char encLast[TN_PLAYERS][PAD],decLast[TN_PLAYERS][PAD];
    int catching,ping;
    int adv16; /* how many blanks this copy is ahead of that player, smoothed, in 1/16 blank (TN_CLOCK) */
    unsigned pingToken;Uint64 pingSent;
} Peer;
static Peer peers[PEERS];
static tn_socket listener=TN_BAD;
static SDL_SpinLock uiLock;
static TagNetStatus status;
static TagNetConfig config,pendingConfig;
static int role=-1,host,phase,ready[TN_PLAYERS],pendingStart,pendingRole,pendingPort,pendingEdit,pendingReady=-1,pendingLeave,pendingSwitch=-1,pendingFighter=-1;
static char pendingAddress[128];
static int watchActor,freeCam,resim,loaded,go,roomInitialized,returned;
static unsigned baseBlank,frame,live,checked,have[TN_PLAYERS],usedStamp[RING],inputStamp[TN_PLAYERS][RING],sentDigest;
static int begun;
static unsigned nextSend;
static unsigned char inputs[TN_PLAYERS][RING][PAD],used[TN_PLAYERS][RING][PAD];
static uint64_t digest[RING];
static unsigned digestStamp[RING];
static uint64_t identity,dataIdentity;
static unsigned roundId;
static int roomSpectators,roomMask,lastPeerState=-1;
static Uint64 lastPing;
static char message[192];
static int partyEnabled=-1,pendingMode=-1,chosenMode=-1,pendingPractice;
static int hostMenu,chosenPreset,pendingPreset;
static Uint64 coordinatorClock,coordinatorLoadStart,lastRoster;
static unsigned coordinatorLogged;
static int rosterMask,rosterPing[TN_PLAYERS],rosterHeld[TN_PLAYERS];
/* Who held the room (the player whose inputs were furthest behind while this copy waited for them): holdMs all match long,
   shown in the lobby's roster after it (rosterHeld, seconds; a guest gets the host's through TN_ROSTER). holdBucket counts
   only the stalls, waits of HOLD_STALL_MS or more, with 200 ms a second taken away: a player whose game or connection keeps
   stopping fills it (a 2026-11-15 tournament: one guest held a 4-player match for waits of 0.6 to 7.6 s, 18% speed for
   nearly a minute, without ever being 10 s silent, drop_stalled's rule), a player who is only far never does. Counting
   every wait, a guest 210 ms away in a room of fast phones (PC harness: 275 ms a second of short waits at the host, the
   longest 344 ms) was let go after a minute or two, for living far away. */
enum { HOLD_LEAK_DIV=5, HOLD_DROP_MS=6000, HOLD_STALL_MS=500 };
static unsigned holdMs[TN_PLAYERS],holdBucket[TN_PLAYERS];static Uint64 holdLeakAt;
static void finish_room(void);
static void coordinator(void);
static void send_packet(Peer *,int,const void *,unsigned);
static void peer_lost(Peer *p,const char *why);
static unsigned practiceEnd;
static TlRoom partyRoom;
static int practiceMenu,practiceChoice;
static unsigned practiceButtons;
typedef struct PracticeInput {unsigned char pads[TN_PLAYERS][PAD];} PracticeInput;
typedef TagPracticeEvent PracticeEvent;
static PracticeInput *practiceHistory;
static unsigned historyCount,historyCapacity,inputStart[TN_PLAYERS],inputEnd[TN_PLAYERS];
static unsigned disconnectedMask;
static PracticeEvent *practiceEvents;
static unsigned eventCount,eventCapacity;
static int lateJoining;
/* A party match stopped by the host (stop_match): the battle is left through the normal teardown, the room stays. */
static int aborted,abortFinish;
/* (host) a player's "ready" said before this revision no longer counts: the rules changed since (apply_edit) */
static int readyFloor;
static Uint64 practiceLoadWait; /* since when a practice's end waits for a guest still loading (0: not waiting) */
static unsigned replayTarget,replayReported,localJoinAt,localGeneration;
static int pendingPracticeEdit,pendingLoadout;
static int pendingKick=-1;
static TlTournament tournament;
static int pendingSkip,battleWinner=-1,pendingPostMatch=-1;
static TlLoadout editedLoadout;
static void failed(const char *s);
static unsigned player_mask(void);
static int practice_state(TlRoom *out,unsigned at);
static void pace_reset(void);
static void pace_update(int me,int cap);
/* ==== PROTOTYPE (harness only): the host decides every player's input, with a deadline ====
   A guest's input is a proposal (TN_PROPOSE, datagrams outside the ordered stream, each one carrying every proposal the
   host has not acknowledged). The host commits one input per player per blank, in the order the proposals were made:
   the proposal stamped for that blank, or, when it has not come by the deadline (the host's blank - arbK), the player's
   last input again, which is what every other copy predicted. A proposal that comes after its blank was decided is
   committed at the next blank still open, in order; a late repeat of the last input is left out (it changes nothing).
   Every copy, the proposing guest's too, plays the committed stream (TN_INPUT, reliable, and TN_FAST, the last ones
   again as a datagram). The host never waits for a guest and never slows its clock for one. */
enum { ARB_WIN=44, ARB_FAST=5 };
static int arb_on(void);
static int arb_guest(void);
static void arb_recv_propose(Peer *q,const unsigned char *d,unsigned n);
static void arb_recv_fast(const unsigned char *d,unsigned n);
static void arb_guest_send(int force);
static void arb_reset(void);
static unsigned pendN;static void inputs_flush(void);
static int arb_first_delay(void);static void arb_wait_commit(void);
static unsigned arbRaiseAt; /* (v3) the blank the input delay last went up */
enum { ARB_SLOW_LIMIT=20 };
static int arbSlowMe,arbSlowOf[TN_PLAYERS];static unsigned arbSlowed,arbSlowTold;
enum { PEND=2048, RUNMAX=160 }; /* (a run fits one message: 8+PAD+RUNMAX*23 < MAX_PACKET-8) */
static int pad_get(const unsigned char *b,unsigned n,const unsigned char *prev,unsigned char *out);
static int run_get(const unsigned char *b,unsigned n,unsigned char (*pads)[PAD],unsigned cnt);
static const unsigned char idle[PAD]={255,255,128,128,128,128};

static int enabled=-1,nativeMenu;
/* This player's input delay in a match, in blanks (DELAY: practice and unknown ping). An input is stamped with the
   blank it is for, so each player may use their own: the others only see it arrive earlier. With the fixed 2 blanks
   (33 ms) a guest 150 ms away had nearly every remote input arrive late: up to 8 blanks undone and run again, each
   rollback 100-180 ms of game time on a phone (a 2026-11-02 log: 933 rewinds in 9000 blanks, the fight at 55-79%
   speed, the "MS" players felt). Chosen at the match's start from the measured ping: the input waits a little in
   its own player's copy instead of making every other copy run blanks again. */
static int localDelay=DELAY;
/* Keeping the copies together in time (as gs/net.c does for two players): every 10 blanks each player says which
   blank it is at; the other side adds half the round trip and sees how far ahead it is. The one ahead lets its
   blanks come a millisecond later (plat_stub.c's pacing grid) until they agree. Without it the copy that started
   first (the host: the guests get the start half a round trip later) or whose clock runs faster stayed at the
   edge of the rollback window, guessing and going back every blank and waiting for inputs: stutter that looked
   like a high ping. */
extern unsigned gPortPaceShiftNs;
static unsigned clockSlowed; /* (for the log; per match) */
static int choose_delay(void) {
    int i,rtt=-1,d;const char *e=getenv("BT3_TAG_DELAY");
    if(e)return SDL_clamp(atoi(e),DELAY,ROLLBACK-1);
    if(config.practice || role<0 || role>=TN_PLAYERS)return DELAY;
    if(host) {
        /* (the host's input reaches a guest in half a round trip.) With two guests or more, the slowest one no longer
           sets it: the host's controls were late for all because of one bad connection, when only that guest's copy
           has to go back for the host's input. The second slowest counts. With one guest, that guest. */
        int worst=-1,next=-1;
        for(i=0;i<PEERS;i++)if(peers[i].hello && peers[i].role<TN_PLAYERS && peers[i].ping>=0) {
            if(peers[i].ping>worst){next=worst;worst=peers[i].ping;}else if(peers[i].ping>next)next=peers[i].ping;
        }
        rtt=next>=0?next:worst;
        if(rtt>=0)rtt/=2;
    }
    else if(peers[0].hello && peers[0].ping>=0)rtt=peers[0].ping*3/4; /* (another guest's comes through the host) */
    if(rtt<0)return DELAY;
    d=(rtt+8)*60/1000;                           /* one-way time in blanks, rounded */
    return SDL_clamp(d,DELAY,6);
}
/* The same during a real match, every 2 s: a ping that rises after the start made this player's inputs arrive late at
   everyone (each of them going back and running blanks again, or waiting), for the rest of the match. This player's own
   input waits a blank more instead, and only this player feels it. Up at once by one, down by one when two under what
   it needs (a ping that comes and goes does not change it back and forth). Only this player's own stream changes: an
   input is stamped with the blank it is for, so the other copies only see it arrive earlier. */
static void input_take(int who,unsigned at,const unsigned char *pad);
static int produces(int member,unsigned at);
static void adapt_delay(void) {
    int want;
    if(arb_guest() || !frame || frame%120 || config.practice || role<0 || role>=TN_PLAYERS || !produces(role,frame) || getenv("BT3_TAG_DELAY"))return;
    want=choose_delay();
    if(want>localDelay) {
        unsigned char pad[PAD];
        localDelay++;
        /* (the blank the wait skips repeats the last input: the stream has no holes) */
        while(have[role]<frame+localDelay && have[role]>0){memcpy(pad,inputs[role][(have[role]-1)%RING],PAD);input_take(role,have[role],pad);}
        fprintf(stderr,"tagnet: input delay %d blanks at frame %u\n",localDelay,frame);
    } else if(want<=localDelay-2 && localDelay>DELAY) {
        localDelay--; /* (the next input is for a blank already covered: it is left out once) */
        fprintf(stderr,"tagnet: input delay %d blanks at frame %u\n",localDelay,frame);
    }
}
int TagNet_Enabled(void) { if(enabled<0)enabled=getenv("BT3_TAG_ONLINE")!=NULL;return enabled; }
void TagNet_Enable(int on) { enabled=on!=0; }
void TagNet_Party(int on) {partyEnabled=on!=0;}
int TagNet_IsParty(void) {if(partyEnabled<0)partyEnabled=getenv("BT3_TAG_PARTY")!=NULL;return partyEnabled;}
int TagNet_IsPractice(void) {return TagNet_IsParty() && config.practice && phase>=3 && phase<=4;}
/* Whether the lobby's guests play on the practice map while the host chooses a mode. Off: they wait on the room's own
   screen (tag_online_menu.c) and load nothing; the host's side is the same (its mode menu, the round it coordinates
   without a world). The map made every guest run a battle while waiting, load it again after each match, and anyone
   entering load it and replay its whole history first. BT3_TAG_PRACTICE_MAP=1 brings it back (and the party tests). */
static int practice_world(void) {static int on=-1;if(on<0)on=getenv("BT3_TAG_PRACTICE_MAP")!=NULL || getenv("BT3_TAG_PARTY_FLOW")!=NULL;return on;}
/* A guest that does not enter the practice map: nothing to load, wait for or replay; it is done with this round. */
static void skip_practice(Peer *p,const char *why) {
    p->catching=0;p->loaded=p->finished=1;
    if(why)send_packet(p,TN_NOTICE,why,(unsigned)strlen(why)+1);
}
int TagNet_Observer(void) {
    int r, party, practice, total, i, isObs = 0;
    SDL_LockSpinlock(&uiLock);
    r = status.role;
    party = status.config.party;
    practice = status.config.practice;
    if (r == TN_OBSERVER) {
        isObs = 1;
    } else if (party && !practice) {
        isObs = 1;
        total = status.config.size[0] + status.config.size[1];
        for (i = 0; i < total; i++) {
            if (status.config.owner[i] == r) {
                isObs = 0;
                break;
            }
        }
    }
    SDL_UnlockSpinlock(&uiLock);
    return isObs;
}
void TagNet_ChooseMode(int mode) {TagNet_ChoosePreset(mode,0);}
void TagNet_ChoosePreset(int mode,int preset) {
    if(mode<0 || mode>TL_TOURNAMENT || preset<0 || preset>127)return;
    SDL_LockSpinlock(&uiLock);pendingMode=mode;pendingPreset=preset;SDL_UnlockSpinlock(&uiLock);
}
int TagNet_HostMenu(void) {return hostMenu;}
int TagNet_HostChoosing(void) {return hostMenu && practiceEnd!=0;}
void TagNet_Roster(unsigned address) {
    TagLobbyRoster r;int i;memset(&r,0,sizeof(r));r.role=role;r.host=host;r.waiting=practiceEnd!=0;
    for(i=0;i<TN_PLAYERS;i++)if((host?partyRoom.members[i].present:rosterMask&(1<<i))) {
        r.member[r.count]=i;r.ping[r.count]=rosterPing[i];r.held[r.count]=host?(int)(holdMs[i]/1000):rosterHeld[i];r.count++;
    }
    memcpy((void *)(uintptr_t)address,&r,sizeof(r));
}
void TagNet_ReturnPractice(void) {SDL_LockSpinlock(&uiLock);pendingPractice=1;SDL_UnlockSpinlock(&uiLock);}
int TagNet_PracticeEnding(void) {return TagNet_IsPractice() && practiceEnd && frame>=practiceEnd;}
void TagNet_PracticeUi(unsigned address) {
    TagPracticeUi ui;memset(&ui,0,sizeof(ui));
    ui.visible=TagNet_IsPractice() && !host && practiceMenu;ui.host=host;ui.choice=practiceChoice;ui.role=role;
    practice_state(&ui.lobby,frame);
    {int i;for(i=0;i<TL_MEMBERS;i++){ui.lobby.members[i].wins=partyRoom.members[i].wins;ui.lobby.members[i].losses=partyRoom.members[i].losses;ui.lobby.members[i].draws=partyRoom.members[i].draws;}}
    memcpy((void *)(uintptr_t)address,&ui,sizeof(ui));
}
static int practice_state(TlRoom *out,unsigned at) {
    unsigned i;*out=config.lobby;
    for(i=0;i<eventCount && practiceEvents[i].at<=at;i++) {
        PracticeEvent *e=&practiceEvents[i];TlMember *m=&out->members[e->member];
        if(e->kind==0){if(e->generation!=m->generation)m->wins=m->losses=m->draws=0;m->present=e->present;m->generation=e->generation;m->loadout=e->fighter;}
        else if(e->kind==2)m->loadout=e->fighter;
    }
    return 1;
}
void TagNet_PracticeState(unsigned address) {
    TlRoom value;practice_state(&value,frame);memcpy((void *)(uintptr_t)address,&value,sizeof(value));
}
void TagNet_PracticeScores(unsigned address) {
    const TlPractice *w=(const TlPractice *)(uintptr_t)address;int i;
    if(!TagNet_IsPractice())return;
    for(i=0;i<TL_MEMBERS;i++){partyRoom.members[i].wins=w->wins[i];partyRoom.members[i].losses=w->losses[i];partyRoom.members[i].draws=w->draws[i];}
    /* The host has no practice world. Its scoreboard is supplied by the
       earliest present guest, while all guests still simulate and compare it. */
    if(!host && !resim && frame%60==0) {
        int authority=1;unsigned b[2+3*TL_MEMBERS];
        for(i=1;i<role;i++)if(TagNet_MemberPresent(i))authority=0;
        if(authority){b[0]=htonl(roundId);b[1]=htonl(frame);
            for(i=0;i<TL_MEMBERS;i++){b[2+i*3]=htonl(w->wins[i]);b[3+i*3]=htonl(w->losses[i]);b[4+i*3]=htonl(w->draws[i]);}
            send_packet(&peers[0],TN_SCORES,b,sizeof(b));}
    }
}
int TagNet_PracticeEvent(unsigned index,unsigned address) {
    if(index>=eventCount || practiceEvents[index].at>frame)return 0;
    memcpy((void *)(uintptr_t)address,&practiceEvents[index],sizeof(PracticeEvent));return 1;
}
int TagNet_MemberPresent(int member) {
    TlRoom r;if(!config.party || member<0 || member>=TL_MEMBERS)return 1;
    practice_state(&r,frame);return r.members[member].present;
}
void TagNet_Kick(int member) {if(member>0 && member<TL_MEMBERS){SDL_LockSpinlock(&uiLock);pendingKick=member;SDL_UnlockSpinlock(&uiLock);}}
void TagNet_Tournament(unsigned address) {memcpy((void *)(uintptr_t)address,&tournament,sizeof(tournament));}
void TagNet_SkipTournament(void) {pendingSkip=1;}
void TagNet_PostMatch(int choice) {SDL_LockSpinlock(&uiLock);if(choice==0 || choice==1)pendingPostMatch=choice;SDL_UnlockSpinlock(&uiLock);}
void TagNet_BattleResult(int side) {battleWinner=side;}
void TagNet_PracticeLoadout(int member,unsigned address) {
    if(member!=role || !TagNet_IsPractice())return;
    memcpy(&editedLoadout,(void *)(uintptr_t)address,sizeof(editedLoadout));pendingLoadout=1;
}
/* A persistent room keeps its ten input streams, including guests watching a
   CPU match. This also supplies a clock when no human has claimed a fighter. */
static unsigned matchMask=1; /* a real match: the seats taken when it began (set at its start from the shared config) */
static unsigned input_mask(void) {return !config.party?player_mask():config.practice?(1u<<TN_PLAYERS)-1:matchMask;}
static int produces(int member,unsigned at) {
    if(member<0 || member>=TN_PLAYERS)return 0;
    return !config.party || (at>=inputStart[member] && at<inputEnd[member]);
}
static int local_produces(unsigned at) {
    return produces(role,at) && (!lateJoining || at>=localJoinAt);
}
static int event_add(const PracticeEvent *e) {
    unsigned n=eventCount;PracticeEvent *next;
    if(e->member<1 || e->member>=TL_MEMBERS || e->kind<0 || e->kind>2 || e->present<0 || e->present>1 ||
       !PortGame_IsCharacter(e->fighter.chara) || e->fighter.costume<0 || e->fighter.costume>=PortGame_Costumes(e->fighter.chara) ||
       (n && e->at<practiceEvents[n-1].at))return 0;
    {int k;for(k=0;k<8;k++)if(e->fighter.items[k]<0 || e->fighter.items[k]>350)return 0;}
    if(n==eventCapacity) {
        unsigned size=eventCapacity?eventCapacity*2:64;
        if(size>65536 || !(next=realloc(practiceEvents,size*sizeof(*next)))){failed("The lobby event history is full. Reopen the lobby.");return 0;}
        practiceEvents=next;eventCapacity=size;
    }
    practiceEvents[eventCount++]=*e;
    if(e->kind==0){if(e->present){inputStart[e->member]=e->at;inputEnd[e->member]=~0u;}else inputEnd[e->member]=e->at;}
    if(e->kind==0 && e->present && e->member==role && (unsigned)e->generation==localGeneration)localJoinAt=e->at;
    return 1;
}
static void practice_ui_input(void) {
    unsigned char pad[PAD];unsigned buttons,pressed;int rows=host?6:3;
    if(!TagNet_IsPractice())return;
    memcpy(pad,idle,PAD);Port_PadRead(0,pad);buttons=(~(pad[0]|pad[1]<<8))&65535;
    if(pad[4]<64)buttons|=0x80;if(pad[4]>192)buttons|=0x20;
    if(pad[5]<64)buttons|=0x10;if(pad[5]>192)buttons|=0x40;
    pressed=buttons&~practiceButtons;practiceButtons=buttons;
    {extern int TagLobby_IsSelecting(int);if(TagLobby_IsSelecting(role)){practiceMenu=0;return;}}
    if(!host && (pressed&8)){practiceMenu=!practiceMenu;practiceChoice=0;}
    if(!host && (pressed&0x1000))practiceMenu=0;
    if(host || practiceMenu) {
        if(host && (pressed&0xA0)) {
            int i;if(practiceChoice>=100)practiceChoice=0;
            else for(i=1;i<TL_MEMBERS;i++)if(partyRoom.members[i].present){practiceChoice=100+i;break;}
        }
        if(host && practiceChoice>=100) {
            int id=practiceChoice-100,k;
            if(pressed&0x50)for(k=0;k<TL_MEMBERS;k++) {id=(id+(pressed&0x10?TL_MEMBERS-1:1))%TL_MEMBERS;if(id && partyRoom.members[id].present){practiceChoice=100+id;break;}}
            if(pressed&0x4000){TagNet_Kick(practiceChoice-100);practiceChoice=0;}
            return;
        }
        if(pressed&0x10)practiceChoice=(practiceChoice+rows-1)%rows;
        if(pressed&0x40)practiceChoice=(practiceChoice+1)%rows;
        if(pressed&0x4000) {
            if(host && practiceChoice<5)TagNet_ChooseMode(practiceChoice);
            else if(practiceChoice==rows-1)TagNet_Leave();
            else if(!host && practiceChoice==0)practiceMenu=0;
            else if(!host && practiceChoice==1){pendingPracticeEdit=1;practiceMenu=0;}
        }
    }
}
/* Both the room and the host's mode picker use native game input. */
int TagNet_NativeMenu(void) { return nativeMenu || hostMenu; }
int TagNet_Active(void) {
    int active;SDL_LockSpinlock(&uiLock);active=status.phase>=3 && status.phase<=4;SDL_UnlockSpinlock(&uiLock);
    return TagNet_Enabled() && !nativeMenu && !hostMenu && active;
}
/* A match (or the practice) is running on this game: what it simulates must come out the same on every phone, blank for
   blank (tagteam_trace.c Port_FastFileQueue). Read on the game thread, where `phase` changes. */
int TagNet_InMatch(void) {
    return TagNet_Enabled() && !nativeMenu && !hostMenu && phase==4;
}
int TagNet_Role(void) {
    int value;SDL_LockSpinlock(&uiLock);value=status.role;SDL_UnlockSpinlock(&uiLock);return value;
}
int TagNet_MenuInput(void) {
    int value;SDL_LockSpinlock(&uiLock);value=status.phase!=4 || hostMenu;SDL_UnlockSpinlock(&uiLock);
    return TagNet_Enabled() && value;
}
int TagNet_TestCase(void) {const char *s=getenv("BT3_TAG_NET_CASE");return s?atoi(s):0;}
static int test_practice_round(void) {
    const char *s=getenv("BT3_TAG_TEST_ROUNDS");int rounds=s?atoi(s):1;
    return rounds>0 && rounds<=20 && (roundId&1) && roundId/2<(unsigned)rounds;
}
int TagNet_TestInputs(void) {return getenv("BT3_TAG_TEST_INPUT")!=NULL;}
void TagNet_TestCheck(int passed,int id) {
    fprintf(stderr,"tagnet test: %s %d\n",passed?"PASS":"FAIL",id);
    if(!passed){phase=5;go=0;resim=0;gPortResim=0;}
}
/* A joining GPU client must replay faster than real time. Rendering/pacing
   archived practice would leave it permanently behind an active host. */
int TagNet_Resim(void) { return resim || (lateJoining && TagNet_IsPractice() && !local_produces(frame) && frame+60<replayTarget) || TagNet_CatchUp(); }
int TagNet_Stopped(void) { return TagNet_Enabled() && (phase==5 || aborted); }
static void say(const char *s) { snprintf(message,sizeof(message),"%s",s);fprintf(stderr,"tagnet: %s\n",s); }
/* A peer's socket is a TCP one (a room on the same network) or, with TN_LINK set, a connection of an online room
   (tag_link.c: its slot in the low bits). */
#define TN_LINK 0x40000000
#define IS_LINK(fd) ((fd)!=TN_BAD && ((int)(fd)&TN_LINK))
#define LINK_SLOT(fd) ((int)(fd)&0xFFFF)
static void close_peer(Peer *p) { if(IS_LINK(p->fd))TagLink_Close(LINK_SLOT(p->fd));else if(p->fd!=TN_BAD)closesocket(p->fd);memset(p,0,sizeof(*p));p->fd=TN_BAD;p->ping=-1; }
static int blocked(void) {
#ifdef _WIN32
    return WSAGetLastError()==WSAEWOULDBLOCK || WSAGetLastError()==WSAEINPROGRESS;
#else
    return errno==EAGAIN || errno==EWOULDBLOCK || errno==EINPROGRESS;
#endif
}
static void nonblock(tn_socket fd) {
    int on=1;
#ifdef _WIN32
    u_long one=1;ioctlsocket(fd,FIONBIO,&one);
#else
    fcntl(fd,F_SETFL,fcntl(fd,F_GETFL,0)|O_NONBLOCK);
#endif
    setsockopt(fd,IPPROTO_TCP,TCP_NODELAY,(const char *)&on,sizeof(on));
}
static uint32_t get32(const void *p) { uint32_t v;memcpy(&v,p,4);return ntohl(v); }
static void put32(void *p,uint32_t v) { v=htonl(v);memcpy(p,&v,4); }
static unsigned player_mask(void) {
    unsigned mask=0;int i;
    if(config.party && config.practice){for(i=0;i<TN_PLAYERS;i++)if(config.lobby.members[i].present)mask|=1u<<i;return mask;}
    for(i=0;i<config.size[0]+config.size[1];i++)if(config.owner[i]>=0 && config.owner[i]<TN_PLAYERS)mask|=1u<<config.owner[i];
    return mask;
}
static int popcount(unsigned mask) {int n=0;for(;mask;mask>>=1)n+=mask&1;return n;}
static int spectators(void) {
    int i,n=role==TN_OBSERVER;
    if(!host)return roomSpectators;
    if(config.party) {
        unsigned mask=player_mask();n=0;
        for(i=0;i<TL_MEMBERS;i++)if(partyRoom.members[i].present && !(mask&(1u<<i)))n++;
        return n;
    }
    for(i=0;i<PEERS;i++)if(peers[i].hello && peers[i].role==TN_OBSERVER)n++;
    return n;
}
static void publish(void) {
    unsigned mask=host?player_mask():(unsigned)roomMask;
    SDL_LockSpinlock(&uiLock);
    status.phase=phase;status.role=role;status.host=host;status.connected=popcount(mask);status.playerMask=mask;
    memcpy(status.ready,ready,sizeof(ready));status.spectators=spectators();
    status.config=config;status.frame=frame;status.view=watchActor;status.freeCam=freeCam;
    snprintf(status.message,sizeof(status.message),"%s",message);
    SDL_UnlockSpinlock(&uiLock);
}
void TagNet_Status(TagNetStatus *out) { SDL_LockSpinlock(&uiLock);*out=status;SDL_UnlockSpinlock(&uiLock); }
/* The quick 2 vs 2 (the service's queue, tag_link.c TagQuick_*): the room it made is taken as it is (TagLink_Adopt), made 2 against 2, and
   each player takes the place the draw gave: fighter `slot` (0, 1 one team, 2, 3 the other; the owner's is 0). */
int TagNet_Protocol(void) {return PROTOCOL;} /* (the version the service's rooms and the quick 2 vs 2 are told) */
static int quickOn,quickSlot=-1;
void TagNet_Start(int r,const char *address,int port);
void TagNet_QuickRoom(int role,const char *code,const char *roomKey,int id,int slot,int port) {
    extern void TagLink_Adopt(const char *,const char *,int);
    TagLink_Adopt(code,roomKey,id);
    SDL_LockSpinlock(&uiLock);
    quickOn=1;quickSlot=role==0?-1:slot;
    pendingRole=role==0?0:1;pendingPort=port;
    snprintf(pendingAddress,sizeof(pendingAddress),"%s",role==0?"":code);
    pendingStart=1;
    SDL_UnlockSpinlock(&uiLock);
}
void TagNet_Start(int r,const char *address,int port) {
    SDL_LockSpinlock(&uiLock);quickOn=0;quickSlot=-1;pendingRole=r;pendingPort=port;
    snprintf(pendingAddress,sizeof(pendingAddress),"%s",address);pendingStart=1;SDL_UnlockSpinlock(&uiLock);
}
void TagNet_Edit(const TagNetConfig *c) { SDL_LockSpinlock(&uiLock);pendingConfig=*c;pendingEdit=1;SDL_UnlockSpinlock(&uiLock); }
void TagNet_Ready(int r) { SDL_LockSpinlock(&uiLock);pendingReady=r!=0;SDL_UnlockSpinlock(&uiLock); }
void TagNet_SwitchRole(int playing,int fighter) {
    SDL_LockSpinlock(&uiLock);pendingSwitch=playing!=0;pendingFighter=fighter;SDL_UnlockSpinlock(&uiLock);
}
void TagNet_Leave(void) { SDL_LockSpinlock(&uiLock);pendingLeave=1;SDL_UnlockSpinlock(&uiLock); }
void TagNet_Watch(int a,int f) { SDL_LockSpinlock(&uiLock);watchActor=a<0?0:a>9?9:a;freeCam=f!=0;SDL_UnlockSpinlock(&uiLock); }
int TagNet_View(void) {
    int a;static unsigned previous;unsigned buttons;unsigned char pad[PAD];
    if(TagNet_Observer()) {
        memcpy(pad,idle,PAD);Port_PadRead(0,pad);buttons=(~(pad[0]|pad[1]<<8))&0xffff;
        SDL_LockSpinlock(&uiLock);
        if((buttons&~previous)&0x100)watchActor=(watchActor+config.size[0]+config.size[1]-1)%(config.size[0]+config.size[1]);
        if((buttons&~previous)&0x200)watchActor=(watchActor+1)%(config.size[0]+config.size[1]);
        if((buttons&~previous)&1)freeCam=!freeCam;
        previous=buttons;SDL_UnlockSpinlock(&uiLock);
    }
    SDL_LockSpinlock(&uiLock);a=watchActor;SDL_UnlockSpinlock(&uiLock);
    if(TagNet_Observer() && getenv("BT3_TAG_NET_WATCH_TEST"))a=(frame/60)%(config.size[0]+config.size[1]);
    return a;
}
/* The room's game speed, per mille (gs/net.c Port_NetSpeedMilli paces the blanks with it): the host's setting from the
   lobby on, so every copy of a room runs at the same pace (from the Tag Team mod's 9b02e8c); outside a room the
   player's own. */
/* The room's pace in a match (percent; 0 = its setting): the host lowers it to what the slowest player's phone can run
   and raises it again, never above the setting (pace_update). Only the clock between blanks changes, never what a
   blank computes, so every copy stays the same game; a phone that could not keep up held everyone instead, unevenly
   (2026-11-08 logs: rooms of five and six at 35 to 86% of a 114% room, waits of seconds). */
static volatile int roomPace;
int TagNet_SpeedMilli(void) {
    int speed,ph,pace=roomPace;extern int Port_GameSpeed(void);
    SDL_LockSpinlock(&uiLock);ph=status.phase;speed=ph>=2 && ph<=4?status.config.speed:0;SDL_UnlockSpinlock(&uiLock);
    speed=speed>=50 && speed<=200?speed:Port_GameSpeed();
    if(pace>=50 && pace<speed && ph==4)speed=pace;
    return speed*10;
}
int TagNet_Option(int id,int fallback) {
    int value=fallback;
    /* Presentation-only options are purely local; skip the spinlock entirely. */
    if(id<0 || id>=TN_OPTIONS || TagOption_IsPresentation(id))return fallback;
    /* Renderer and game thread both read these. Publish one immutable rules
       snapshot rather than let the renderer race a room edit or teardown. */
    SDL_LockSpinlock(&uiLock);
    if(!hostMenu && status.phase>=3 && status.phase<=4)value=status.config.options[id];
    SDL_UnlockSpinlock(&uiLock);return value;
}
int TagNet_DrawAudit(void) {
    static int on = -1;
    if (on < 0) on = getenv("BT3_TAG_DRAW_AUDIT") != NULL;
    return on;
}
void TagNet_CopyConfig(unsigned addr) { memcpy((void *)(uintptr_t)addr,&config,sizeof(config)); }
/* What the checked values of the battle were at the last checked blanks (every 30th: the ones whose digests are
   compared), kept to say WHAT differs when two games go out of sync: each copy writes its own values in the log, and
   the host asks the other side for theirs and names the first field that differs (TN_AUDIT). */
enum { AUDIT_SLOTS=24, AUDIT_ACTOR=128, AUDIT_ACTORS=16 };
typedef struct AuditSample { unsigned frame,used;unsigned char head[16],rnd[8],mt[8],actor[AUDIT_ACTORS][AUDIT_ACTOR];unsigned size[AUDIT_ACTORS];int count; } AuditSample;
static AuditSample auditRing[AUDIT_SLOTS];
static int auditing;
int TagNet_IsAuditing(void) { return auditing; }
static AuditSample *audit_find(unsigned at) {
    AuditSample *a=&auditRing[(at/30)%AUDIT_SLOTS];
    return a->used && a->frame==at?a:NULL;
}
static const char *const auditField[]={"fighter","costume","health","max health","ki","blast","action","target","player","locked off",
    "clash","fused","controller","next controller","fusion seconds","swap seconds","revive","revive helper","assist","assist power",
    "pos.x","pos.y","pos.z","pos.w","rot.x","rot.y","rot.z","rot.w"};
static void audit_log(const char *who,const AuditSample *a) {
    int i,k;
    fprintf(stderr,"tagnet: audit (%s) frame %u: clock %08x state %08x, rand %016llx\n",who,a->frame,
        ((const unsigned *)a->head)[2],((const unsigned *)a->head)[1],(unsigned long long)((const uint64_t *)a->rnd)[0]);
    for(i=0;i<a->count && i<AUDIT_ACTORS;i++) {
        const unsigned *w=(const unsigned *)a->actor[i];
        fprintf(stderr,"tagnet:   actor %d:",i);
        for(k=0;k<(int)(a->size[i]/4);k++)fprintf(stderr," %x",w[k]);
        fputc('\n',stderr);
    }
}
/* The first difference between our values and the other side's, in words. */
static void audit_compare(const AuditSample *mine,const AuditSample *theirs,int who) {
    int i,k,found=0;
    if(memcmp(mine->head,theirs->head,16))fprintf(stderr,"tagnet: OUT OF SYNC at %u with player %d: the battle clock/state differ (%08x/%08x here, %08x/%08x there)\n",
        mine->frame,who,((const unsigned *)mine->head)[2],((const unsigned *)mine->head)[1],((const unsigned *)theirs->head)[2],((const unsigned *)theirs->head)[1]);
    for(i=0;i<mine->count && i<AUDIT_ACTORS;i++) {
        const unsigned *a=(const unsigned *)mine->actor[i],*b=(const unsigned *)theirs->actor[i];
        for(k=0;k<(int)(mine->size[i]/4);k++)if(a[k]!=b[k]) {
            float fa,fb;memcpy(&fa,&a[k],4);memcpy(&fb,&b[k],4);
            fprintf(stderr,"tagnet: OUT OF SYNC at %u with player %d: actor %d %s: here %d (%g), there %d (%g)\n",mine->frame,who,i,
                k<(int)(sizeof(auditField)/sizeof(*auditField))?auditField[k]:"?",(int)a[k],fa,(int)b[k],fb);
            found++;
        }
    }
    if(memcmp(mine->rnd,theirs->rnd,8))fprintf(stderr,"tagnet: OUT OF SYNC at %u with player %d: the random number state differs (the C library's, rand)\n",mine->frame,who);
    if(memcmp(mine->mt,theirs->mt,8))fprintf(stderr,"tagnet: OUT OF SYNC at %u with player %d: the random number state differs (the game's Mersenne twister, Rand_*)\n",mine->frame,who);
    if(!found)fprintf(stderr,"tagnet: OUT OF SYNC at %u with player %d: no fighter value differs (lobby/practice part of the digest)\n",mine->frame,who);
}
void TagNet_Audit(int actor,unsigned addr,unsigned size) {
    unsigned i,*p=(unsigned *)(uintptr_t)addr;
    if(auditing) {
        AuditSample *a=&auditRing[(frame/30)%AUDIT_SLOTS];
        if(actor==-1){memset(a,0,sizeof(*a));a->frame=frame;a->used=1;memcpy(a->head,p,size<16?size:16);}
        else if(actor==-2)memcpy(a->rnd,p,size<8?size:8);
        else if(actor==-3)memcpy(a->mt,p,size<8?size:8);
        else if(actor>=0 && actor<AUDIT_ACTORS){memcpy(a->actor[actor],p,size<AUDIT_ACTOR?size:AUDIT_ACTOR);a->size[actor]=size<AUDIT_ACTOR?size:AUDIT_ACTOR;if(actor+1>a->count)a->count=actor+1;}
    }
    if(!getenv("BT3_TAG_NET_AUDIT"))return;
    fprintf(stderr,"audit frame=%u actor=%d:",frame,actor);
    for(i=0;i<size/4;i++)fprintf(stderr," %08x",p[i]);fputc('\n',stderr);
}

static uint64_t build_identity(void) {
    char path[1200];unsigned char buf[65536];FILE *f;size_t n,i;uint64_t h=14695981039346656037ull;
#ifdef _WIN32
    GetModuleFileNameA(NULL,path,sizeof(path));
#elif defined(__ANDROID__)
    /* Android: /proc/self/exe is the system's app_process (it differs between phones), the game is libbt3.so. */
    Dl_info info;
    if(!dladdr((void *)build_identity,&info) || !info.dli_fname)return 0;
    snprintf(path,sizeof(path),"%s",info.dli_fname);
#else
    int len=(int)readlink("/proc/self/exe",path,sizeof(path)-1);if(len<0)return 0;path[len]=0;
#endif
    f=fopen(path,"rb");if(!f)return 0;
    while((n=fread(buf,1,sizeof(buf),f)))for(i=0;i<n;i++)h=(h^buf[i])*1099511628211ull;
    fclose(f);return h;
}
static int valid(const TagNetConfig *c) {
    int i,n,owners[TN_PLAYERS]={0};
    if(c->disc!=PortGame_IsBT4() || c->revision<=0 || c->size[0]<1 || c->size[0]>5 || c->size[1]<1 || c->size[1]>5 ||
       c->stage<0 || c->stage>=PortGame_StageCount() || c->stage==35 || c->music<0 || c->music>24 || c->time<0 || c->time>5 || c->cpu<0 || c->cpu>4)return 0;
    if(c->speed<50 || c->speed>200)return 0;
    if(c->party<0 || c->party>1 || c->practice<0 || c->practice>1 || c->mode<0 || c->mode>TL_TOURNAMENT || c->preset<0 || c->preset>127 || c->heal<0 || c->heal>4)return 0;
    if(c->party)for(i=0;i<TL_MEMBERS;i++) {
        const TlMember *m=&c->lobby.members[i];int k;
        if(m->present<0 || m->present>1 || !PortGame_IsCharacter(m->loadout.chara) ||
           m->loadout.costume<0 || m->loadout.costume>=PortGame_Costumes(m->loadout.chara))return 0;
        for(k=0;k<8;k++)if(m->loadout.items[k]<0 || m->loadout.items[k]>350)return 0;
    }
    n=c->size[0]+c->size[1];
    if(c->party && c->mode==TL_TOURNAMENT && !c->practice) {
        int counts[4]={0};for(i=0;i<n;i++){int t=c->lobby.draft.team[i];if(t<0 || t>3 || ++counts[t]>5)return 0;}
    }
    for(i=0;i<n;i++) {
        int k;
        if(!PortGame_IsCharacter(c->chara[i]) || c->costume[i]<0 || c->costume[i]>=PortGame_Costumes(c->chara[i]) || c->owner[i]<-1 || c->owner[i]>=TN_PLAYERS)return 0;
        if(c->cpuLevel[i]<-1 || c->cpuLevel[i]>4)return 0;
        for(k=0;k<8;k++)if(c->items[i][k]<0 || c->items[i][k]>350)return 0;
        if(c->owner[i]>=0)owners[c->owner[i]]++;
    }
    for(i=0;i<TN_OPTIONS;i++)if(c->options[i]<tagOptionInfo[i].min || c->options[i]>tagOptionInfo[i].max)return 0;
    for(i=0;i<TN_PLAYERS;i++)if(owners[i]>1)return 0;
    return 1;
}
/* Why valid() refuses (for the log): the first check that fails, "" none. */
static const char *invalid_why(const TagNetConfig *c) {
    static char why[96];int i,n;
    if(c->disc!=PortGame_IsBT4())return "disc";
    if(c->revision<=0)return "revision";
    if(c->size[0]<1 || c->size[0]>5 || c->size[1]<1 || c->size[1]>5)return "team sizes";
    if(c->stage<0 || c->stage>=PortGame_StageCount() || c->stage==35)return "stage";
    if(c->music<0 || c->music>24 || c->time<0 || c->time>5 || c->cpu<0 || c->cpu>4)return "music, time or cpu";
    if(c->speed<50 || c->speed>200)return "speed";
    if(c->party<0 || c->party>1 || c->practice<0 || c->practice>1 || c->mode<0 || c->mode>TL_TOURNAMENT || c->preset<0 || c->preset>127 || c->heal<0 || c->heal>4)return "mode";
    if(c->party)for(i=0;i<TL_MEMBERS;i++) {
        const TlMember *m=&c->lobby.members[i];
        if(m->present<0 || m->present>1 || !PortGame_IsCharacter(m->loadout.chara) || m->loadout.costume<0 || m->loadout.costume>=PortGame_Costumes(m->loadout.chara)){
            snprintf(why,sizeof(why),"lobby member %d's fighter %d costume %d",i,m->loadout.chara,m->loadout.costume);return why;}
    }
    n=c->size[0]+c->size[1];
    for(i=0;i<n;i++)if(!PortGame_IsCharacter(c->chara[i]) || c->costume[i]<0 || c->costume[i]>=PortGame_Costumes(c->chara[i])){
        snprintf(why,sizeof(why),"fighter %d: %d costume %d",i,c->chara[i],c->costume[i]);return why;}
    for(i=0;i<TN_OPTIONS;i++)if(c->options[i]<tagOptionInfo[i].min || c->options[i]>tagOptionInfo[i].max){
        snprintf(why,sizeof(why),"option %s = %d (%d..%d)",tagOptionInfo[i].key,c->options[i],tagOptionInfo[i].min,tagOptionInfo[i].max);return why;}
    return valid(c)?"":"owners or items";
}
/* A wait for the other players holds the picture still (30 pictures a second, the game's speed at 0%): without a word
   it looked like a dead game, a black screen before a match. After two seconds the screen says what it waits for. */
static int waitTold;
static void wait_say(Uint64 since,const char *line) {
    if(!waitTold && SDL_GetTicks()-since>=2000){waitTold=1;Port_UiBanner(Port_TagText(line),0);}
}
static void wait_over(void) {
    if(waitTold){waitTold=0;Port_UiBanner(NULL,0);}
}
static void failed(const char *s) { if(phase==5)return;wait_over();say(s);phase=5;go=0;resim=0;gPortResim=0;Port_UiNotice(Port_TagText(s)); }
static void broadcast(int type,const void *data,unsigned size,Peer *except);
/* A match that cannot go on. In a party room the host brings everyone back to the lobby: same connections, same code.
   Before, every such stop closed the room, and each player had to be given a new code to play again. May run in the
   middle of pump(): nothing here reads the network, and the room is put back in order by TagNet_Room (abortFinish). */
static void stop_match(const char *s) {
    unsigned char b[196];unsigned k=(unsigned)strlen(s);
    if(aborted || phase==5)return;
    if(!host || !config.party || config.practice || hostMenu || phase<3 || phase>4){failed(s);return;}
    if(k>191)k=191;
    put32(b,roundId);memcpy(b+4,s,k);broadcast(TN_ABORT,b,4+k,NULL);
    fprintf(stderr,"tagnet: the match was stopped, everyone back to the lobby\n");
    wait_over();say(s);Port_UiNotice(Port_TagText(s));
    phase=2;aborted=1;abortFinish=1;go=0;resim=0;gPortResim=0;publish();
}
/* Who drew the battle's random numbers (Port_Rand, plat_sys.c), blank by blank, kept for the last 64 blanks: a
   2026-11-02 desync had every fighter the same and only the random state different, so some code drew numbers on
   one phone and not on the other. At a desync the two games compare these and the log names the code (an offset
   in libbt3.so: port/build/android/libbt3.so.map). Calls while the online camera is drawn are left out (that
   drawing puts the state back, btl_cam.c). */
enum { RL_FRAMES=64, RL_CALLS=4096, RL_CHUNK=900 }; /* (a fight blank draws 1500 and more) */
typedef struct RandFrame { unsigned frame,count;uint64_t hash;unsigned addr[RL_CALLS]; } RandFrame;
static RandFrame randLog[RL_FRAMES];
static int randDrawing;
static uintptr_t randBase=1;
void TagNet_RandDrawing(int on) { randDrawing=on; }
void Port_RandNote(void *caller) {
    RandFrame *r;unsigned off;
    if(enabled<=0 || phase!=4 || randDrawing)return;
    if(randBase==1) {
#ifdef __ANDROID__
        Dl_info info;randBase=dladdr((void *)Port_RandNote,&info)?(uintptr_t)info.dli_fbase:0;
#else
        randBase=0;
#endif
    }
    r=&randLog[frame%RL_FRAMES];
    if(r->frame!=frame){r->frame=frame;r->count=0;r->hash=14695981039346656037ull;}
    off=(unsigned)((uintptr_t)caller-randBase);
    r->hash=(r->hash^off)*1099511628211ull;
    if(r->count<RL_CALLS)r->addr[r->count]=off;
    r->count++;
}
static RandFrame *rand_find(unsigned at) {RandFrame *r=&randLog[at%RL_FRAMES];return r->frame==at?r:NULL;}
static int randAnswered,randCallsAnswered;
static unsigned randAskFrom;
static int auditAnswered;
static void pump(void);
static void desync(unsigned at,Peer *p) {
    AuditSample *mine=audit_find(at),*before=at>=30?audit_find(at-30):NULL;
    fprintf(stderr,"tagnet: divergence at %u with player %d: local %016llx, remote %016llx\n",at,p->role+1,(unsigned long long)digest[at%RING],(unsigned long long)p->hash[at%RING]);
    if(before)audit_log("here, the checked blank before",before);
    if(mine) {
        /* Ask the other game for its values of that blank and wait a moment for them (the match is over anyway):
           the log then names the field that went its own way. */
        unsigned char b[8];Uint64 since=SDL_GetTicks();
        audit_log("here",mine);
        put32(b,at);put32(b+4,roundId);auditAnswered=0;send_packet(p,TN_AUDIT,b,8);
        while(!auditAnswered && p->fd!=TN_BAD && SDL_GetTicks()-since<1500){pump();Gs_HoldFrame();SDL_Delay(2);}
        if(!auditAnswered)fprintf(stderr,"tagnet: the other game did not send its values for %u\n",at);
    }
    { /* which blank's random draws differ first, and by whom */
        unsigned char b[8];Uint64 since=SDL_GetTicks();
        randAskFrom=at>=40?at-40:0;put32(b,randAskFrom);put32(b+4,at);randAnswered=0;randCallsAnswered=0;send_packet(p,TN_RANDSUM,b,8);
        while((!randAnswered || randCallsAnswered==1) && p->fd!=TN_BAD && SDL_GetTicks()-since<6000){pump();wait_say(since,"The games went out of sync. Stopping the match...");Gs_HoldFrame();SDL_Delay(2);}
        if(!randAnswered)fprintf(stderr,"tagnet: the other game did not send its random draws\n");
    }
    stop_match("The games went out of sync. Match stopped.");
    wait_over();
}
static void send_packet(Peer *p,int type,const void *data,unsigned size) {
    if(pendN && type!=TN_INPUTS)inputs_flush();
    if(p->fd==TN_BAD)return;sim_tn_sent(type,size);
    if(size>MAX_PACKET-8 || p->tn-p->off+size+8>QUEUE) {
        /* (the queue of one guest whose connection stands still is that guest's problem: it closed the room for everyone,
           a 2026-11-04 match of three. In a party room that guest alone is let go, as peer_lost does for one who leaves) */
        if(host && config.party && p->hello) {
            fprintf(stderr,"tagnet: player %d's connection could not keep up: let go\n",p->role+1);
            peer_lost(p,"The connection could not keep up. Match stopped.");return;
        }
        if(p->hello && (!host || p->role<TN_PLAYERS))failed("The connection could not keep up. Match stopped.");
        close_peer(p);return;
    }
    if(p->off){memmove(p->tx,p->tx+p->off,p->tn-p->off);p->tn-=p->off;p->off=0;}
    put32(p->tx+p->tn,size+8);put32(p->tx+p->tn+4,type);
    if(size)memcpy(p->tx+p->tn+8,data,size);p->tn+=size+8;
}
static void broadcast(int type,const void *data,unsigned size,Peer *except) {
    int i;for(i=0;i<PEERS;i++)if(peers[i].hello && &peers[i]!=except && !(type==TN_INPUT && peers[i].catching))send_packet(&peers[i],type,data,size);
}
static void send_event(Peer *p,const PracticeEvent *e) {
    unsigned char b[4+sizeof(*e)];unsigned i;put32(b,roundId);
    for(i=0;i<sizeof(*e)/4;i++)put32(b+4+i*4,((const unsigned *)e)[i]);
    send_packet(p,TN_MEMBER,b,sizeof(b));
}
static void practice_event(int id,int present,int kind) {
    PracticeEvent e;int i;memset(&e,0,sizeof(e));e.at=frame+120;
    if(eventCount && e.at<practiceEvents[eventCount-1].at)e.at=practiceEvents[eventCount-1].at;
    e.member=id;e.present=present;e.kind=kind;e.generation=partyRoom.members[id].generation;e.fighter=partyRoom.members[id].loadout;
    if(!event_add(&e)){failed("Could not synchronize the lobby membership.");return;}
    for(i=0;i<PEERS;i++)if(peers[i].hello && peers[i].loaded)send_event(&peers[i],&e);
}
static void member_event(int id,int present) {if(present)disconnectedMask&=~(1u<<id);practice_event(id,present,0);}
static void record_history(unsigned end) {
    unsigned t,p;PracticeInput *next;
    if(!host || !TagNet_IsPractice() || end<=historyCount)return;
    if(end>historyCapacity) {
        unsigned size=historyCapacity?historyCapacity:8192;while(size<end)size*=2;
        if(size>8388608 || !(next=realloc(practiceHistory,(size_t)size*sizeof(*next)))){failed("The practice history is full. Reopen the lobby to continue.");return;}
        practiceHistory=next;historyCapacity=size;
    }
    for(t=historyCount;t<end;t++)for(p=0;p<TN_PLAYERS;p++) {
        if(inputStamp[p][t%RING]!=t){failed("The lobby input history is incomplete.");return;}
        memcpy(practiceHistory[t].pads[p],inputs[p][t%RING],PAD);
    }
    historyCount=end;
}
static void stream_history(Peer *p) {
    unsigned char b[16+16*sizeof(PracticeInput)];unsigned n,end;
    if(!host || !p->catching || !p->loaded || !TagNet_IsPractice())return;
    end=historyCount;if(end>p->replayAck+RING/2)end=p->replayAck+RING/2;
    while(p->replayCursor<end && p->tn-p->off<32768) {
        n=end-p->replayCursor;if(n>16)n=16;
        put32(b,roundId);put32(b+4,p->replayCursor);put32(b+8,n);put32(b+12,historyCount);
        memcpy(b+16,practiceHistory+p->replayCursor,n*sizeof(PracticeInput));
        send_packet(p,TN_HISTORY,b,16+n*sizeof(PracticeInput));p->replayCursor+=n;
    }
    if(p->replayCursor==historyCount && p->replayAck+120>=historyCount) {
        unsigned t;int who;p->catching=0;
        /* Bridge the last archived blank to the live stream before allowing
           this guest to produce inputs. No raw process state crosses the wire. */
        for(who=0;who<TN_PLAYERS;who++)for(t=historyCount;t<have[who];t++) {
            unsigned char data[12+PAD];put32(data,who);put32(data+4,t);put32(data+8,roundId);memcpy(data+12,inputs[who][t%RING],PAD);send_packet(p,TN_INPUT,data,sizeof(data));
        }
        member_event(p->role,1);
        fprintf(stderr,"tagnet: guest %d caught up to practice frame %u\n",p->role+1,historyCount);
    }
}
static void send_config(Peer *p) {
    unsigned char data[sizeof(config)];unsigned i;
    for(i=0;i<sizeof(config)/4;i++)put32(data+i*4,((unsigned *)&config)[i]);
    send_packet(p,TN_CONFIG,data,sizeof(data));
}
static void send_tournament(Peer *p) {
    unsigned char b[sizeof(tournament)];unsigned i;
    for(i=0;i<sizeof(tournament)/4;i++)put32(b+i*4,((unsigned *)&tournament)[i]);
    if(p)send_packet(p,TN_BRACKET,b,sizeof(b));else broadcast(TN_BRACKET,b,sizeof(b),NULL);
}
static void ready_packet(void) {
    unsigned char data[4+4*TN_PLAYERS];int i;put32(data,config.revision);
    for(i=0;i<TN_PLAYERS;i++)put32(data+4+i*4,ready[i]);
    broadcast(TN_READY,data,sizeof(data),NULL);
}
/* Whether a room edit changes more than who plays which fighter (and who is in the lobby): the rules everyone agreed to. */
static int rules_differ(const TagNetConfig *a,const TagNetConfig *b) {
    TagNetConfig x=*a,y=*b;TagNetConfig *both[2];int k;both[0]=&x;both[1]=&y;
    for(k=0;k<2;k++) {
        TagNetConfig *t=both[k];t->revision=0;
        memset(t->chara,0,sizeof(t->chara));memset(t->costume,0,sizeof(t->costume));memset(t->owner,0,sizeof(t->owner));
        memset(t->cpuLevel,0,sizeof(t->cpuLevel));memset(t->items,0,sizeof(t->items));memset(&t->lobby,0,sizeof(t->lobby));
    }
    return memcmp(&x,&y,sizeof(x))!=0;
}
/* Who has to say "ready" again: everyone when the rules or a CPU fighter changed; otherwise only the players whose own
   fighter changed. Clearing everyone at every edit (and every guest arriving) made three players start over each time
   any of them chose a fighter. */
static void edit_ready(const TagNetConfig *old) {
    int i,n=config.size[0]+config.size[1],all=rules_differ(old,&config);
    for(i=0;!all && i<n;i++) {
        int a=old->owner[i],b=config.owner[i];
        if(a==b && old->chara[i]==config.chara[i] && old->costume[i]==config.costume[i] && old->cpuLevel[i]==config.cpuLevel[i] &&
           old->lobby.draft.team[i]==config.lobby.draft.team[i] && !memcmp(old->items[i],config.items[i],sizeof(old->items[i])))continue;
        if(a<0 && b<0){all=1;break;}
        if(a>=0 && a<TN_PLAYERS)ready[a]=0;
        if(b>=0 && b<TN_PLAYERS)ready[b]=0;
    }
    if(all){memset(ready,0,sizeof(ready));readyFloor=config.revision;}
}
static void apply_edit(const TagNetConfig *c) {
    int i;TagNetConfig old=config;config=*c;config.revision++;edit_ready(&old);lastPeerState=-1;
    if(config.party && !config.practice && !tournament.active)for(i=0;i<config.size[0]+config.size[1];i++)if(config.owner[i]>=0) {
        int p=config.owner[i];TlLoadout *f=&partyRoom.members[p].loadout;
        f->chara=config.chara[i];f->costume=config.costume[i];memcpy(f->items,config.items[i],sizeof(f->items));config.lobby.members[p].loadout=*f;
    }
    for(i=0;i<PEERS;i++)if(peers[i].hello)send_config(&peers[i]);ready_packet();
    if(config.party)send_tournament(NULL);
}
static void tournament_match(void) {
    TagNetConfig c=config;int team,k,n=0;c.lobby=partyRoom;
    if(tournament.active==1)for(team=0;team<2;team++) {
        int id=team?tournament.right[tournament.match]:tournament.left[tournament.match];
        c.size[team]=tournament.count[id];
        for(k=0;k<c.size[team];k++,n++) {
            TlLoadout *f=&tournament.fighters[id][k];int p=tournament.owner[id][k];
            c.chara[n]=f->chara;c.costume[n]=f->costume;memcpy(c.items[n],f->items,sizeof(f->items));
            c.owner[n]=p>=0 && partyRoom.members[p].present?p:-1;c.cpuLevel[n]=tournament.cpu[id][k];
        }
    }
    /* The room draft is not the current match's roster, including after the
       final. Describe the two actual opponents for the shared config check. */
    for(k=0;k<c.size[0]+c.size[1];k++)c.lobby.draft.team[k]=k<c.size[0]?0:1;
    c.time=0;
    if(c.preset==0)c.stage=tournament.match==6?27:4;
    if(c.preset==2)c.stage=tournament.match==6?6:28;
    apply_edit(&c);
}
static int begin_tournament(void) {
    TlDraft d;int i,k;unsigned seed=(unsigned)config.seed;
    memset(&d,0,sizeof(d));d.count=config.size[0]+config.size[1];d.difficulty=config.cpu;
    for(i=0;i<d.count;i++) {
        d.team[i]=config.lobby.draft.team[i];d.owner[i]=config.owner[i];d.cpu[i]=config.cpuLevel[i]<0?config.cpu:config.cpuLevel[i];
        d.fighters[i].chara=config.chara[i];d.fighters[i].costume=config.costume[i];memcpy(d.fighters[i].items,config.items[i],sizeof(d.fighters[i].items));
    }
    if(TlTournament_Build(&tournament,&d)!=TL_OK){say("Each tournament team needs between one and five fighters.");return 0;}
    for(i=tournament.entered;i<8;i++)for(k=0;k<tournament.count[i];k++) {
        int id;do{seed=seed*1664525u+1013904223u;id=(int)(seed%(unsigned)PortGame_CharacterCount());}while(!PortGame_IsCharacter(id));
        tournament.fighters[i][k].chara=id;tournament.fighters[i][k].costume=0;memset(tournament.fighters[i][k].items,0,sizeof(tournament.fighters[i][k].items));
    }
    tournament_match();say("Tournament drawn. Ready for the next match, or skip a CPU match.");return 1;
}
static void end_practice(int mode) {
    unsigned char b[12];
    if(!host || !TagNet_IsPractice())return;
    if(!practiceEnd) {
        int i;practiceEnd=frame+60;
        /* Guests still entering (loading the practice map, or replaying its history to catch up) leave it now and wait
           in the room for the team setup: before, everyone waited until each of them had loaded the map, replayed the
           whole practice and played to its end (a black screen at 0% for them, the host's menu held meanwhile). */
        for(i=0;i<PEERS;i++) {
            Peer *q=&peers[i];
            if(q->hello && q->catching) {
                const char *s="The host chose a mode. Joining the team setup...";unsigned char a[64];unsigned k=(unsigned)strlen(s);
                put32(a,roundId);memcpy(a+4,s,k);send_packet(q,TN_ABORT,a,4+k);
                q->catching=0;q->loaded=q->finished=1;
                fprintf(stderr,"tagnet: guest %d was still entering practice: sent to the team setup\n",q->role+1);
            }
        }
    }
    if(mode>=0)chosenMode=mode;
    put32(b,roundId);put32(b+4,practiceEnd);put32(b+8,chosenMode);
    broadcast(TN_PRACTICE_END,b,sizeof(b),NULL);
}
static void peer_lost(Peer *p,const char *why) {
    if(host && config.party && p->hello) {
        int old=p->role,t,k;
        close_peer(p);
        if(old>=1 && old<TL_MEMBERS)partyRoom.members[old].present=0;
        for(t=0;t<8;t++)for(k=0;k<5;k++)if(tournament.owner[t][k]==old)tournament.owner[t][k]=-1;
        if(phase==2) {
            TagNetConfig c=config;int i;memcpy(c.lobby.members,partyRoom.members,sizeof(c.lobby.members));
            for(i=0;i<TN_FIGHTERS;i++)if(c.owner[i]==old)c.owner[i]=-1;
            apply_edit(&c);say("A guest left the lobby.");return;
        }
        if(old>0 && old<TL_MEMBERS && phase>=3){disconnectedMask|=1u<<old;member_event(old,0);say(config.practice?"A guest left the practice map.":"A guest left. Their fighter is now a CPU.");return;}
        failed(why);return;
    }
    if(p->hello && (!host || p->role<TN_PLAYERS)) {
        if(host && phase==2) {
            TagNetConfig c=config;int i,old=p->role;
            close_peer(p);
            for(i=0;i<TN_FIGHTERS;i++)if(c.owner[i]==old)c.owner[i]=-1;
            apply_edit(&c);say("A player left. Their fighter is now a CPU.");return;
        }
        failed(why);
    }
    close_peer(p);
}
/* Only the host allocates input slots. Hosting remains independent of playing:
   the host may watch while other players fight. No occupied slot is stolen. */
static int switch_role(Peer *p,int playing,int fighter) {
    TagNetConfig c=config;int old=p?p->role:role,chosen=TN_OBSERVER,i,n=c.size[0]+c.size[1];
    const char *error=NULL;
    if(c.party) {
        if(tournament.active)return 0;
        chosen=old;
        if(old<0 || old>=TL_MEMBERS || !c.lobby.members[old].present || c.practice)return 0;
        if(playing) {
            if(fighter<0)for(i=0;i<n;i++)if(c.owner[i]==old){fighter=i;break;}
            if(fighter<0)for(i=0;i<n;i++)if(c.owner[i]<0){fighter=i;break;}
            if(fighter<0 || fighter>=n || (c.owner[fighter]>=0 && c.owner[fighter]!=old))return 0;
            if(c.mode==TL_GAUNTLET && fighter>=c.size[0])return 0;
        }
        for(i=0;i<n;i++)if(c.owner[i]==old)c.owner[i]=-1;
        if(playing) {
            TlLoadout *f=&c.lobby.members[old].loadout;
            c.owner[fighter]=old;c.chara[fighter]=f->chara;c.costume[fighter]=f->costume;memcpy(c.items[fighter],f->items,sizeof(f->items));
        }
        apply_edit(&c);return 1;
    }
    if(playing) {
        unsigned mask=player_mask();
        if(old<TN_PLAYERS)chosen=old;
        else for(chosen=0;chosen<TN_PLAYERS && (mask&(1u<<chosen));chosen++){}
        if(chosen==TN_PLAYERS)error="All ten player slots are occupied.";
        else {
            if(fighter<0) {
                /* Keep the two team leaders as the first defaults. */
                fighter=TagNet_TestCase()==2 && c.owner[1]<0?1:c.owner[c.size[0]]<0?c.size[0]:-1;
                for(i=0;fighter<0 && i<n;i++)if(c.owner[i]<0 || c.owner[i]==chosen)fighter=i;
            }
            if(fighter<0 && n<TN_FIGHTERS) {
                int team=c.size[1]<5?1:0,at=team?n:c.size[0];
                for(i=n;i>at;i--)TagNet_CopyFighter(&c,i,i-1);
                c.size[team]++;fighter=at;c.chara[at]=3;c.costume[at]=0;c.owner[at]=-1;c.cpuLevel[at]=-1;memset(c.items[at],0,sizeof(c.items[at]));n++;
            }
            if(fighter<0 || fighter>=n || (c.owner[fighter]>=0 && c.owner[fighter]!=chosen))error="Choose an available CPU fighter.";
        }
    } else if(old!=TN_OBSERVER && spectators()>=TN_SPECTATORS)error="All ten spectator seats are occupied.";
    if(error){if(p)send_packet(p,TN_NOTICE,error,(unsigned)strlen(error)+1);else say(error);return 0;}
    for(i=0;i<n;i++)if(c.owner[i]==old)c.owner[i]=-1;
    if(playing)c.owner[fighter]=chosen;
    if(p){unsigned char b[4];p->role=chosen;put32(b,chosen);send_packet(p,TN_ROLE,b,4);}
    else role=chosen;
    apply_edit(&c);
    fprintf(stderr,"tagnet: role %d -> %d, roster mask %03x\n",old,chosen,player_mask());
    return 1;
}
static void input_take(int who,unsigned at,const unsigned char *pad) {
    if(who<0 || who>=TN_PLAYERS || at>=have[who]+RING-64)return;
    if(at<have[who]) { if(inputStamp[who][at%RING]==at && memcmp(inputs[who][at%RING],pad,PAD))stop_match("A player sent conflicting inputs. Match stopped.");return; }
    memcpy(inputs[who][at%RING],pad,PAD);inputStamp[who][at%RING]=at;
    while(inputStamp[who][have[who]%RING]==have[who])have[who]++;
}
static void handle(Peer *p,int type,const unsigned char *data,unsigned n) {sim_tn_recv(type,n);
    unsigned i;
    if(!p->hello && type!=TN_HELLO && !(!host && type==TN_REJECT))return;
    if(type==TN_HELLO) {
        if(p->hello)return;
        if(n!=36 || get32(data)!=MAGIC || get32(data+4)!=PROTOCOL || get32(data+8)!=(unsigned)config.disc || get32(data+32)!=(unsigned)TagNet_IsParty()) {
            const char *s="The game build or disc does not match the host.";
            if(n==36)fprintf(stderr,"tagnet: refused a game: protocol %u/%u, disc %u/%u, party %u/%d, build %08x%08x/%016llx, data %08x%08x/%016llx\n",
                get32(data+4),PROTOCOL,get32(data+8),(unsigned)config.disc,get32(data+32),TagNet_IsParty(),get32(data+12),get32(data+16),
                (unsigned long long)identity,get32(data+24),get32(data+28),(unsigned long long)dataIdentity);
            else fprintf(stderr,"tagnet: refused a game: hello of %u bytes\n",n);
            send_packet(p,TN_REJECT,s,(unsigned)strlen(s)+1);return;
        }
        /* Another build of the engine (libbt3.so's fingerprint) is refused: its game code can differ, and a match with it
           went out of sync every time (a 2026-11-03 log: a stranger with an older APK in a public room). Builds were let in
           while the fingerprint was app_process's, which differs between phones (18dad4b); it is libbt3.so's now. The
           game data (the ISO) is still only logged: its fingerprint includes file dates. */
        if(identity!=0 && (get32(data+12)!=(uint32_t)(identity>>32) || get32(data+16)!=(uint32_t)identity)) {
            const char *s="This room uses another version of the game. Install the same version as the host.";
            fprintf(stderr,"tagnet: refused a game of another build (%08x%08x, this one %016llx)\n",get32(data+12),get32(data+16),(unsigned long long)identity);
            send_packet(p,TN_REJECT,s,(unsigned)strlen(s)+1);return;
        }
        /* Other game data is refused too: BT3's identity is the gameplay fingerprint (plat_fprint.c: only what a fight is
           computed from, never pictures, music or file dates), BT4's the contents of its volumes; two that differ compute
           two different fights, a desync from the first moments (the PC port refuses them the same way, net.c). */
        if(dataIdentity!=0 && (get32(data+24)!=(uint32_t)(dataIdentity>>32) || get32(data+28)!=(uint32_t)dataIdentity)) {
            const char *s="Your game data differ from the host's (another disc image or modified files). Use the same game data as the host.";
            fprintf(stderr,"tagnet: refused a game with other game data (%08x%08x, this one %016llx)\n",get32(data+24),get32(data+28),(unsigned long long)dataIdentity);
            send_packet(p,TN_REJECT,s,(unsigned)strlen(s)+1);return;
        }
        if(host) {
            int r=(int)get32(data+20);
            if(config.party && (phase==2 || phase==4)) {
                unsigned char b[8];int id;
                for(id=1;id<TL_MEMBERS && partyRoom.members[id].present;id++){}
                if(id==TL_MEMBERS){const char *s="All ten lobby seats are occupied.";send_packet(p,TN_REJECT,s,(unsigned)strlen(s)+1);return;}
                partyRoom.members[id].present=1;partyRoom.members[id].generation=++partyRoom.generation;
                memset(&partyRoom.members[id].loadout,0,sizeof(TlLoadout));
                partyRoom.members[id].wins=partyRoom.members[id].losses=partyRoom.members[id].draws=0;
                partyRoom.members[id].slot=partyRoom.members[id].team=-1;
                p->role=id;p->hello=1;send_packet(p,TN_HELLO,data,n);put32(b,id);put32(b+4,partyRoom.members[id].generation);send_packet(p,TN_ROLE,b,8);
                send_config(p);
                if(phase==2){TagNetConfig c=config;c.lobby=partyRoom;apply_edit(&c);}
                else if(config.practice && (practiceEnd || !practice_world())) {
                    /* The host has chosen a mode already (the practice map is closing), or the lobby has no map: loading
                       it and replaying its whole history only to leave it again held this guest on a black screen at 0%
                       and everyone else on the way to the team setup; it waits in the room for that setup instead
                       (finish_room sends it). */
                    skip_practice(p,practiceEnd?"The host chose a mode. Joining the team setup...":"Connected. The host is choosing a mode.");
                }
                else if(config.practice) {unsigned char start[12];p->catching=1;p->loaded=0;put32(start,config.revision);put32(start+4,roundId);put32(start+8,historyCount);send_packet(p,TN_START,start,sizeof(start));}
                else {const char *s="A match is in progress. You will join the lobby when it ends.";send_packet(p,TN_NOTICE,s,(unsigned)strlen(s)+1);send_tournament(p);}
                say("A guest joined the lobby.");return;
            }
            if(phase!=2 || (r!=1 && r!=2) || (r==1 && popcount(player_mask())>=TN_PLAYERS) || (r==2 && spectators()>=TN_SPECTATORS)) {
                const char *s="This room is full or the match has already started.";send_packet(p,TN_REJECT,s,(unsigned)strlen(s)+1);return;
            }
            p->role=TN_OBSERVER;p->hello=1;send_packet(p,TN_HELLO,data,n);
            if(r==1)switch_role(p,1,-1);
            else {unsigned char b[4];put32(b,TN_OBSERVER);send_packet(p,TN_ROLE,b,4);send_config(p);ready_packet();}
            say("Connected. Choose the teams and ready up.");
        } else {p->role=TN_OBSERVER;p->hello=1;}
    } else if((type==TN_REJECT || type==TN_NOTICE) && !host) {
        char s[192];if(n>191)n=191;memcpy(s,data,n);s[n]=0;if(type==TN_REJECT)failed(s);else say(s);
    } else if(type==TN_ROLE && phase==2) {
        if(host && n==12 && get32(data+4)<=1)switch_role(p,(int)get32(data+4),(int)get32(data+8));
        else if(!host && (n==4 || n==8) && get32(data)<=TN_OBSERVER){role=(int)get32(data);localGeneration=n==8?get32(data+4):0;TagNet_Watch(0,0);}
    } else if(type==TN_CONFIG && !host && phase==2 && n==sizeof(config)) {
        TagNetConfig c;for(i=0;i<n/4;i++)((unsigned *)&c)[i]=get32(data+i*4);
        if(!valid(&c)){failed("The room contains unsupported fighters, outfits or rules.");return;}
        config=c;memset(ready,0,sizeof(ready));say("Choose your fighter, then ready up.");
    } else if(type==TN_BRACKET && !host && config.party && phase==2 && n==sizeof(tournament)) {
        TlTournament t;int k;for(i=0;i<n/4;i++)((unsigned *)&t)[i]=get32(data+i*4);
        if(t.active<0 || t.active>2 || t.match<0 || t.match>7 || t.entered<0 || t.entered>4)return;
        if(t.active) {
            for(i=0;i<8;i++){if(t.count[i]<1 || t.count[i]>5)return;for(k=0;k<t.count[i];k++) {
                TlLoadout *f=&t.fighters[i][k];int j;if(!PortGame_IsCharacter(f->chara) || f->costume<0 || f->costume>=PortGame_Costumes(f->chara) || t.owner[i][k]<-1 || t.owner[i][k]>=TN_PLAYERS || t.cpu[i][k]<0 || t.cpu[i][k]>4)return;
                for(j=0;j<8;j++)if(f->items[j]<0 || f->items[j]>350)return;
            }}
            for(i=0;i<7;i++)if(t.left[i]<-1 || t.left[i]>7 || t.right[i]<-1 || t.right[i]>7 || t.winner[i]<-1 || t.winner[i]>7)return;
        }
        tournament=t;
    } else if(type==TN_READY && phase==2 && n==4+4*TN_PLAYERS) {
        /* (a word on its way while someone else edited the room still counts, unless the rules changed since) */
        if(host && p->role<TN_PLAYERS){if((int)get32(data)>=readyFloor)ready[p->role]=get32(data+4+4*p->role)!=0;ready_packet();}
        else if(!host && get32(data)==(unsigned)config.revision)for(i=0;i<TN_PLAYERS;i++)ready[i]=get32(data+4+4*i)!=0;
    } else if(type==TN_EDIT && host && phase==2 && !tournament.active && p->role<TN_PLAYERS && n==sizeof(config)) {
        TagNetConfig request,c=config;int selected=-1,previous=-1;
        for(i=0;i<n/4;i++)((unsigned *)&request)[i]=get32(data+i*4);
        /* Only this player's own slot is taken from the request (below), so one made before another player's edit
           still applies. Only a changed line-up makes its slot numbers mean other fighters: then the player is told. */
        if(request.size[0]!=config.size[0] || request.size[1]!=config.size[1]) {
            const char *s="The room changed. Choose your fighter again.";send_packet(p,TN_NOTICE,s,(unsigned)strlen(s)+1);return;
        }
        for(i=0;i<(unsigned)(config.size[0]+config.size[1]);i++) {
            if(config.owner[i]==p->role)previous=(int)i;
            if(request.owner[i]==p->role){if(selected>=0)return;selected=(int)i;}
        }
        if(selected<0 || previous<0 || (config.owner[selected]>=0 && config.owner[selected]!=p->role))return;
        c.owner[previous]=-1;c.owner[selected]=p->role;
        c.chara[selected]=request.chara[selected];c.costume[selected]=request.costume[selected];
        if(c.party && c.mode==TL_TOURNAMENT && !tournament.active)c.lobby.draft.team[selected]=request.lobby.draft.team[selected];
        memcpy(c.items[selected],request.items[selected],sizeof(c.items[selected]));
        if(valid(&c))apply_edit(&c);
    } else if(type==TN_PRACTICE_END && !host && TagNet_IsPractice() && n==12 && get32(data)==roundId) {
        unsigned end=get32(data+4);int mode=(int)get32(data+8);
        if(end<frame || end>8388608 || mode< -1 || mode>TL_TOURNAMENT){failed("Invalid lobby transition.");return;}
        practiceEnd=end;chosenMode=mode;
    } else if(type==TN_START && !host && phase==2 && (n==8 || n==12) && get32(data)==(unsigned)config.revision) {
        roundId=get32(data+4);lateJoining=n==12;localJoinAt=lateJoining?~0u:0;replayTarget=n==12?get32(data+8):0;phase=3;say("Loading the match...");
    } else if(type==TN_LOADED && host && phase>=3 && n==4 && get32(data)==roundId) {p->loaded=1;
        if(phase==3){unsigned k;for(k=0;k<eventCount;k++)send_event(p,&practiceEvents[k]);}
        if(TagNet_IsPractice() && phase==4 && p->catching) {
            unsigned k;send_packet(p,TN_GO,data,4);for(k=0;k<eventCount;k++)send_event(p,&practiceEvents[k]);
            if(practiceEnd){unsigned char b[12];put32(b,roundId);put32(b+4,practiceEnd);put32(b+8,chosenMode);send_packet(p,TN_PRACTICE_END,b,sizeof(b));}
        }
    } else if(type==TN_HISTORY && !host && TagNet_IsPractice() && n>=16 && get32(data)==roundId) {
        unsigned start=get32(data+4),count=get32(data+8),t,j;
        if(!count || count>16 || n!=16+count*sizeof(PracticeInput) || start>frame+RING/2+16 || start+count<start){failed("Invalid practice replay packet.");return;}
        replayTarget=get32(data+12);
        for(t=0;t<count;t++)for(j=0;j<TN_PLAYERS;j++)input_take(j,start+t,data+16+t*sizeof(PracticeInput)+j*PAD);
    } else if(type==TN_REPLAY_PROGRESS && host && p->catching && n==8 && get32(data)==roundId) {
        unsigned at=get32(data+4);if(at>=p->replayAck && at<=historyCount)p->replayAck=at;
    } else if(type==TN_MEMBER && !host && config.party && phase>=3 && phase<=4 && n==4+sizeof(PracticeEvent) && get32(data)==roundId) {
        PracticeEvent e;for(i=0;i<sizeof(e)/4;i++)((unsigned *)&e)[i]=get32(data+4+i*4);
        if(!event_add(&e)){failed("Invalid practice membership event.");return;}
    } else if(type==TN_PRACTICE_EDIT && host && TagNet_IsPractice() && n==4 && get32(data)==roundId && p->role>0 && p->role<TL_MEMBERS && produces(p->role,frame)) {
        practice_event(p->role,1,1);
    } else if(type==TN_PRACTICE_LOADOUT && host && TagNet_IsPractice() && n==4+sizeof(TlLoadout) && get32(data)==roundId && p->role>0 && p->role<TL_MEMBERS && produces(p->role,frame)) {
        TlLoadout f;int k;for(k=0;k<sizeof(f)/4;k++)((unsigned *)&f)[k]=get32(data+4+k*4);
        if(!PortGame_IsCharacter(f.chara) || f.costume<0 || f.costume>=PortGame_Costumes(f.chara))return;
        for(k=0;k<8;k++)if(f.items[k]<0 || f.items[k]>350)return;
        partyRoom.members[p->role].loadout=f;practice_event(p->role,1,2);
    } else if(type==TN_GO && !host && phase==3 && n==4 && get32(data)==roundId) {go=1;
    } else if(type==TN_FINISHED && host && phase==4 && n==4 && get32(data)==roundId) {p->finished=1;
    } else if(type==TN_ROOM && !host && phase==4 && n==4 && get32(data)==roundId) {returned=1;if(config.party)phase=2;
    } else if(type==TN_INPUTS && !host && phase>=3 && phase<=4 && n>=4 && get32(data)==roundId) {
        static unsigned char seq[RUNMAX+1][PAD];unsigned char (*pads)[PAD]=seq+1;unsigned k=4;
        if(p->decRound!=roundId+1){p->decRound=roundId+1;memset(p->decNext,0,sizeof(p->decNext));}
        while(k<n) {
            unsigned who,from,cnt,t;int u;
            unsigned full;
            if(k+2>n){stop_match("Invalid input stream. Match stopped.");return;}
            who=data[k]&127;full=data[k]>>7;k++;
            if(full){if(k+4>n){stop_match("Invalid input stream. Match stopped.");return;}from=get32(data+k);k+=4;}
            else {
                if(who>=TN_PLAYERS || !p->decNext[who]){stop_match("Input stream out of step. Match stopped.");return;}
                from=p->decNext[who]-1;
            }
            if(k>=n){stop_match("Invalid input stream. Match stopped.");return;}
            cnt=data[k];if(cnt&128){if(k+1>=n){stop_match("Invalid input stream. Match stopped.");return;}cnt=(cnt&127)|(unsigned)data[k+1]<<7;k+=2;}else k++;
            if(who>=TN_PLAYERS || !cnt || cnt>RUNMAX){stop_match("Invalid input stream. Match stopped.");return;}
            if(full) {
                if(k+PAD>n){stop_match("Invalid input stream. Match stopped.");return;}
                memcpy(pads[0],data+k,PAD);k+=PAD;
                if((u=run_get(data+k,n-k,pads,cnt))<0){stop_match("Invalid input stream. Match stopped.");return;}
            } else {
                memcpy(seq[0],p->decLast[who],PAD);
                if((u=run_get(data+k,n-k,seq,cnt+1))<0){stop_match("Invalid input stream. Match stopped.");return;}
            }
            k+=(unsigned)u;
            memcpy(p->decLast[who],pads[cnt-1],PAD);p->decNext[who]=from+cnt+1;
            for(t=0;t<cnt && phase!=5;t++) {
                unsigned char one[12+PAD];put32(one,who);put32(one+4,from+t);put32(one+8,roundId);memcpy(one+12,pads[t],PAD);
                handle(p,TN_INPUT,one,sizeof(one));
            }
        }
    } else if(type==TN_INPUT && phase>=3 && phase<=4 && n==12+PAD && get32(data+8)==roundId) {
        int who=(int)get32(data);unsigned at=get32(data+4);
        if(who<0 || who>=TN_PLAYERS || !(input_mask()&(1u<<who)))return;
        if(host && (arb_on() || p->role>=TN_PLAYERS || who!=p->role || !produces(who,at)))return;
        if(!host && who==role && produces(who,at) && !arb_on())return;
        if(who!=role && inputStamp[who][at%RING]!=at)sim_remote_input(who,at,frame);
        input_take(who,at,data+12);
        if(host)broadcast(TN_INPUT,data,n,p);
    } else if(type==TN_PROPOSE) {arb_recv_propose(p,data,n);
    } else if(type==TN_FAST) {arb_recv_fast(data,n);
    } else if(type==TN_DIGEST && phase==4 && n==16 && get32(data+12)==roundId) {
        unsigned at=get32(data);uint64_t h=(uint64_t)get32(data+4)<<32|get32(data+8);
        if(host && p->role>=TN_PLAYERS)return;
        if(at+RING>frame && at<frame+RING){
            p->hashStamp[at%RING]=at;p->hash[at%RING]=h;
            if(hostMenu && config.practice) {
                if(digestStamp[at%RING]==at && digest[at%RING]!=h){
                    /* (practice: the host has no game of its own and takes the first guest's word for each blank; one
                       who disagrees leaves the map, the room goes on, instead of everyone's practice ending) */
                    fprintf(stderr,"tagnet: practice divergence at %u with player %d (room %016llx, theirs %016llx): that guest leaves the map\n",
                        at,p->role+1,(unsigned long long)digest[at%RING],(unsigned long long)h);
                    peer_lost(p,"The games went out of sync. Match stopped.");return;}
                if(digestStamp[at%RING]!=at){digestStamp[at%RING]=at;digest[at%RING]=h;broadcast(TN_DIGEST,data,n,NULL);}
            }
        }
    } else if(type==TN_AUDIT && n==8) { /* (the other side's values for a blank: see desync) */
        AuditSample *a=audit_find(get32(data));
        if(a) {
            static unsigned char out[8+sizeof(AuditSample)];
            put32(out,get32(data));memcpy(out+4,a,sizeof(*a));
            send_packet(p,TN_AUDIT_DATA,out,4+(unsigned)sizeof(*a));
            fprintf(stderr,"tagnet: the other game asked for the values of %u: sent\n",get32(data));
            audit_log("here, asked by the other game",a);
        }
    } else if(type==TN_AUDIT_DATA && n==4+sizeof(AuditSample)) {
        AuditSample theirs,*mine=audit_find(get32(data));
        memcpy(&theirs,data+4,sizeof(theirs));
        if(mine){audit_log("the other game's",&theirs);audit_compare(mine,&theirs,p->role+1);}
        auditAnswered=1;
    } else if(type==TN_RANDSUM && n==8) { /* blanks from..to: frame, count, hash each */
        unsigned from=get32(data),to=get32(data+4),f;static unsigned char out[8+64*16];unsigned k=0;
        if(to<from || to-from>=64)return;
        for(f=from;f<=to;f++){RandFrame *r=rand_find(f);put32(out+8+k*16,f);put32(out+12+k*16,r?r->count:0xFFFFFFFFu);
            put32(out+16+k*16,r?(unsigned)(r->hash>>32):0);put32(out+20+k*16,r?(unsigned)r->hash:0);k++;}
        put32(out,from);put32(out+4,k);send_packet(p,TN_RANDSUM_DATA,out,8+k*16);
    } else if(type==TN_RANDSUM_DATA && n>=8) {
        unsigned k=get32(data+4),i;int asked=0;
        if(k>64 || n!=8+k*16)return; /* (k*16 wrapped around for a k from a broken packet: the loop read past it) */
        for(i=0;i<k;i++) {
            unsigned f=get32(data+8+i*16),cnt=get32(data+12+i*16);uint64_t h=(uint64_t)get32(data+16+i*16)<<32|get32(data+20+i*16);
            RandFrame *r=rand_find(f);
            if(!r || cnt==0xFFFFFFFFu)continue;
            if(r->count!=cnt || r->hash!=h) {
                unsigned char b[4];
                fprintf(stderr,"tagnet: RANDOM DRAWS DIFFER first at blank %u: %u draws here, %u there\n",f,r->count,cnt);
                unsigned char q[8];(void)b;put32(q,f);put32(q+4,0);send_packet(p,TN_RANDCALLS,q,8);randCallsAnswered=1;asked=1;break;
            }
        }
        if(!asked)fprintf(stderr,"tagnet: the random draws of blanks %u..%u are the same on both games (the difference is older or not in draws)\n",get32(data),get32(data)+k-1);
        randAnswered=1;
    } else if(type==TN_RANDCALLS && n==8) { /* (blank, first draw): up to RL_CHUNK of its draws from there */
        RandFrame *r=rand_find(get32(data));static unsigned char out[16+RL_CHUNK*4];unsigned i,c,start=get32(data+4),kept;
        if(!r)return;
        kept=r->count<RL_CALLS?r->count:RL_CALLS;c=start<kept?kept-start:0;if(c>RL_CHUNK)c=RL_CHUNK;
        put32(out,r->frame);put32(out+4,r->count);put32(out+8,start);put32(out+12,c);
        for(i=0;i<c;i++)put32(out+16+i*4,r->addr[start+i]);
        send_packet(p,TN_RANDCALLS_DATA,out,16+c*4);
    } else if(type==TN_RANDCALLS_DATA && n>=16) {
        unsigned f=get32(data),cnt=get32(data+4),start=get32(data+8),c=get32(data+12),i,first=~0u;RandFrame *r=rand_find(f);
        if(c>RL_CHUNK || n!=16+c*4)return; /* (c*4 wrapped around for a c from a broken packet) */
        if(r) {
            unsigned mine=r->count<RL_CALLS?r->count:RL_CALLS;
            for(i=start;i<start+c;i++)if(i>=mine || r->addr[i]!=get32(data+16+(i-start)*4)){first=i;break;}
            if(first==~0u && c==RL_CHUNK && start+c<mine) { /* (the same so far: the next piece) */
                unsigned char q[8];put32(q,f);put32(q+4,start+c);send_packet(p,TN_RANDCALLS,q,8);return;
            }
            if(first==~0u && start+c<mine)first=start+c; /* (they have fewer: ours go on) */
            fprintf(stderr,"tagnet: blank %u: the first different draw is number %u (libbt3.so offsets; here %u draws, there %u)\n",f,first,r->count,cnt);
            if(first!=~0u)for(i=first>4?first-4:0;i<first+12 && (i<mine || i<start+c);i++) {
                int there=i>=start && i<start+c;
                fprintf(stderr,"tagnet:   draw %u: here %s0x%x, there %s0x%x\n",i,i<mine?"":"-",i<mine?r->addr[i]:0,there?"":"-",there?get32(data+16+(i-start)*4):0);
            }
        }
        randCallsAnswered=2;
    } else if(type==TN_CLOCK && n==8 && phase==4 && begun && get32(data+4)==roundId && p->role<TN_PLAYERS) {
        int oneWay=p->ping>0?p->ping*60/2000:0,adv=(int)frame-(int)(get32(data)+(unsigned)oneWay);
        if(adv>60)adv=60;if(adv<-60)adv=-60;
        p->adv16+=(adv*16-p->adv16)/8;
    } else if(type==TN_CAP && host && phase==4 && n==8 && get32(data)==roundId && p->role<TN_PLAYERS) {
        int cap=(int)get32(data+4);if(cap>=10 && cap<=400)pace_update(p->role,cap);
    } else if(type==TN_PACE && !host && phase==4 && n==8 && get32(data)==roundId) {
        int pace=(int)get32(data+4),setting=config.speed>=50 && config.speed<=200?config.speed:100;
        if(pace>=50 && pace<=200){roomPace=pace>=setting?0:pace;fprintf(stderr,"tagnet: room pace %d%% (set by the host)\n",pace);}
    } else if(type==TN_ABORT && !host && phase>=3 && n>=4 && get32(data)==roundId) {
        /* The host stopped the match: the battle ends here too, the room goes on (also after this copy gave up by itself). */
        char s[192];unsigned k=n-4;if(k>191)k=191;memcpy(s,data+4,k);s[k]=0;
        wait_over();phase=2;aborted=1;go=0;resim=0;gPortResim=0;
        if(s[0]){say(s);Port_UiNotice(Port_TagText(s));}
        publish();
    } else if(type==TN_PING && n==4) {
        send_packet(p,TN_PONG,data,n);
    } else if(type==TN_PONG && n==4 && get32(data)==p->pingToken && p->pingSent) {
        unsigned elapsed=(unsigned)(SDL_GetTicks()-p->pingSent);
        if(elapsed<15000)p->ping=p->ping<0?(int)elapsed:(p->ping*3+(int)elapsed)/4;
        p->pingSent=0;
    } else if(type==TN_ROSTER && !host && n==4+8*TN_PLAYERS) {
        rosterMask=get32(data)&1023;for(i=0;i<TN_PLAYERS;i++){rosterPing[i]=(int)get32(data+4+4*i);rosterHeld[i]=(int)SDL_min(get32(data+4+4*TN_PLAYERS+4*i),99999u);}
    } else if(type==TN_SCORES && host && hostMenu && n==8+12*TL_MEMBERS && get32(data)==roundId) {
        int authority=1,k;for(k=1;k<p->role;k++)if(partyRoom.members[k].present)authority=0;
        if(authority && get32(data+4)<=frame+ROLLBACK)for(k=0;k<TL_MEMBERS;k++) {
            partyRoom.members[k].wins=get32(data+8+k*12);partyRoom.members[k].losses=get32(data+12+k*12);partyRoom.members[k].draws=get32(data+16+k*12);
        }
    } else if(type==TN_PEERS && !host && n==8) {
        roomSpectators=(int)get32(data);roomMask=(int)get32(data+4);
    } else if(type==TN_LEAVE && !host && config.party && n==4 && get32(data)==1)peer_lost(p,"The host removed you from the lobby.");
    else if(type==TN_LEAVE && !host && config.party && n==4 && get32(data)==2)peer_lost(p,"Your game kept the others waiting too long. A CPU took your fighter.");
    else if(type==TN_LEAVE && n==0)peer_lost(p,"A player left. The match has stopped.");
}
static void pump(void) {
    int i;
    inputs_flush();arb_guest_send(0);
    if(SDL_GetTicks()-lastPing>1000){
        unsigned char b[4];lastPing=SDL_GetTicks();
        for(i=0;i<PEERS;i++)if(peers[i].hello){peers[i].pingToken++;peers[i].pingSent=lastPing;put32(b,peers[i].pingToken);send_packet(&peers[i],TN_PING,b,4);}
    }
    if(host && config.party && SDL_GetTicks()-lastRoster>1000) {
        unsigned char b[4+8*TN_PLAYERS];int mask=0;
        lastRoster=SDL_GetTicks();for(i=0;i<TN_PLAYERS;i++){if(partyRoom.members[i].present)mask|=1<<i;rosterPing[i]=i? -1:0;rosterHeld[i]=(int)(holdMs[i]/1000);}
        for(i=0;i<PEERS;i++)if(peers[i].hello && peers[i].role<TN_PLAYERS)rosterPing[peers[i].role]=peers[i].ping;
        put32(b,mask);for(i=0;i<TN_PLAYERS;i++){put32(b+4+4*i,rosterPing[i]);put32(b+4+4*TN_PLAYERS+4*i,(unsigned)rosterHeld[i]);}broadcast(TN_ROSTER,b,sizeof(b),NULL);
    }
    TagLink_Pump();
    if(listener!=TN_BAD) {
        tn_socket fd=accept(listener,NULL,NULL);
        if(fd!=TN_BAD){for(i=0;i<PEERS;i++)if(peers[i].fd==TN_BAD)break;
            if(i==PEERS)closesocket(fd);else {nonblock(fd);peers[i].fd=fd;peers[i].last=SDL_GetTicks();}}
    }
    if(host && TagLink_Active()) { /* a player of the online room */
        int slot=TagLink_Accept();
        if(slot>=0){for(i=0;i<PEERS;i++)if(peers[i].fd==TN_BAD)break;
            if(i==PEERS)TagLink_Close(slot);else {memset(&peers[i],0,sizeof(peers[i]));peers[i].ping=-1;peers[i].fd=(tn_socket)(TN_LINK|slot);peers[i].last=SDL_GetTicks();}}
    }
    for(i=0;i<PEERS;i++) {
        Peer *p=&peers[i];int n;
        if(p->fd==TN_BAD)continue;
        stream_history(p);
        if(IS_LINK(p->fd)) { /* an online room's connection: as the socket below, through tag_link.c */
            int slot=LINK_SLOT(p->fd),state=TagLink_State(slot);
            if(p->connecting) {
                if(state==TK_LINK_CLOSED || SDL_GetTicks()-p->last>30000){
                    char why[160],code[16];TagLink_Status(why,sizeof(why),code,sizeof(code));
                    failed(state==TK_LINK_CLOSED && why[0]?why:"Could not reach the room's owner. Ask them to try again, or play on the same network.");close_peer(p);continue;}
                if(state!=TK_LINK_OPEN)continue;
                p->connecting=0;p->last=SDL_GetTicks();
            }
            if(p->off<p->tn) {
                n=TagLink_Send(slot,p->tx+p->off,(int)(p->tn-p->off));
                if(n>0)p->off+=(unsigned)n;else if(n<0){peer_lost(p,"Connection lost. The match has stopped.");continue;}
                if(p->off==p->tn)p->off=p->tn=0;
            }
            n=TagLink_Recv(slot,p->rx+p->rn,(int)(sizeof(p->rx)-p->rn));
            if(n<0){peer_lost(p,"Connection lost. The match has stopped.");continue;}
            if(n>0){p->rn+=(unsigned)n;p->last=SDL_GetTicks();}
            {unsigned char d_[1200];int m_;
             while(p->fd!=TN_BAD && (m_=TagLink_RecvDatagram(slot,d_,(int)sizeof(d_)))>=8)
                if(get32(d_)==(unsigned)m_){p->last=SDL_GetTicks();handle(p,(int)get32(d_+4),d_+8,(unsigned)m_-8);}}
        } else {
        if(p->connecting) {
            fd_set writeSet,errorSet;struct timeval wait={0,0};int error=0;
#ifdef _WIN32
            int size=sizeof(error);
#else
            socklen_t size=sizeof(error);
#endif
            FD_ZERO(&writeSet);FD_ZERO(&errorSet);FD_SET(p->fd,&writeSet);FD_SET(p->fd,&errorSet);
            n=select((int)p->fd+1,NULL,&writeSet,&errorSet,&wait);
            if(n<0 || SDL_GetTicks()-p->last>10000){failed("Could not reach the host. Check its address and port.");close_peer(p);continue;}
            if(!n)continue;
            getsockopt(p->fd,SOL_SOCKET,SO_ERROR,(char *)&error,&size);
            if(error || FD_ISSET(p->fd,&errorSet)){failed("Could not connect to the host.");close_peer(p);continue;}
            p->connecting=0;
        }
        if(p->off<p->tn) {
#ifdef _WIN32
            n=send(p->fd,(const char *)p->tx+p->off,(int)(p->tn-p->off),0);
#else
            n=send(p->fd,p->tx+p->off,p->tn-p->off,MSG_NOSIGNAL);
#endif
            if(n>0)p->off+=(unsigned)n;else if(n<0 && !blocked()){peer_lost(p,"Connection lost. The match has stopped.");continue;}
            if(p->off==p->tn)p->off=p->tn=0;
        }
        n=recv(p->fd,(char *)p->rx+p->rn,(int)(sizeof(p->rx)-p->rn),0);
        if(n==0 || (n<0 && !blocked())) {
            peer_lost(p,"Connection lost. The match has stopped.");continue;
        }
        if(n>0){p->rn+=(unsigned)n;p->last=SDL_GetTicks();}
        }
        while(p->rn>=8 && p->fd!=TN_BAD) {
            unsigned size=get32(p->rx);if(size<8 || size>MAX_PACKET){
                if(p->hello && (!host||p->role<TN_PLAYERS))failed("Invalid network message. Match stopped.");
                close_peer(p);break;
            }
            if(p->rn<size)break;
            handle(p,(int)get32(p->rx+4),p->rx+8,size-8);
            if(p->fd==TN_BAD)break;
            memmove(p->rx,p->rx+size,p->rn-size);p->rn-=size;
        }
        if(p->fd!=TN_BAD && !p->hello && SDL_GetTicks()-p->last>10000)close_peer(p);
        if(p->fd!=TN_BAD && p->hello && SDL_GetTicks()-p->last>((phase==3 || (p->catching && !p->loaded))?120000:15000)) { /* (a guest still loading practice cannot answer) */
            peer_lost(p,"Connection timed out. The match has stopped.");
        }
    }
    if(host) {
        int mask=(int)player_mask(),n=spectators(),state=(mask<<5)|n;unsigned char data[8];
        if(state!=lastPeerState){lastPeerState=state;put32(data,n);put32(data+4,mask);broadcast(TN_PEERS,data,8,NULL);}
    }
    /* What the loop above queued for a peer it had already passed (the host passing one guest's inputs on to the
       others, a pong) goes now, not at the next pump a frame later: one frame less on every relayed input. */
    for(i=0;i<PEERS;i++) {
        Peer *p=&peers[i];int n;
        if(p->fd==TN_BAD || p->connecting || p->off>=p->tn)continue;
        if(IS_LINK(p->fd))n=TagLink_Send(LINK_SLOT(p->fd),p->tx+p->off,(int)(p->tn-p->off));
        else {
#ifdef _WIN32
            n=send(p->fd,(const char *)p->tx+p->off,(int)(p->tn-p->off),0);
#else
            n=send(p->fd,p->tx+p->off,p->tn-p->off,MSG_NOSIGNAL);
#endif
            if(n<0 && blocked())n=0;
        }
        if(n>0)p->off+=(unsigned)n;
        if(p->off==p->tn)p->off=p->tn=0;
    }
    TagLink_FlushAcks(); /* (tag_link.c: what came in and went back with nothing above gets its bare ACK now) */
}
/* A room's code (six digits) rather than an address. */
static int online_code(const char *a) {
    int i;for(i=0;a[i];i++)if(a[i]<'0'||a[i]>'9')return 0;
    return i==6;
}
static void begin_socket(int r,const char *address,int port) {
    struct sockaddr_in addr;tn_socket fd;int i,on=1;
    if(r<0 || r>2 || port<1024 || port>65535)return;
    for(i=0;i<PEERS;i++)close_peer(&peers[i]);
    if(listener!=TN_BAD){closesocket(listener);listener=TN_BAD;}
    TagLink_Stop();
    memset(&addr,0,sizeof(addr));addr.sin_family=AF_INET;addr.sin_port=htons((unsigned short)port);
    fd=socket(AF_INET,SOCK_STREAM,IPPROTO_TCP);if(fd==TN_BAD){say("Could not create the room connection.");return;}
    host=r==0;role=host?0:TN_OBSERVER;memset(ready,0,sizeof(ready));phase=2;lastPeerState=-1;roomSpectators=roomMask=0;
    /* (a new room owes nothing to the last one: this game may have late-joined that one as a guest, and only a guest's
       TN_START set these. Kept, an owner's local_produces was false for ever: it sent no input in its next real match,
       everyone waited for it from the first blanks, 10 s of black picture at 0%, "Input from a player stopped arriving") */
    lateJoining=0;localJoinAt=0;replayTarget=0;
    config.party=TagNet_IsParty();config.practice=config.party;config.mode=TL_TEAM;config.preset=0;config.heal=2;
    memset(&tournament,0,sizeof(tournament));pendingSkip=0;
    if(host){for(i=0;i<TN_FIGHTERS;i++)config.owner[i]=-1;config.owner[0]=0;if(quickOn)config.size[0]=config.size[1]=2;config.revision++;
        readyFloor=config.revision;
        if(config.party){
            memset(&partyRoom,0,sizeof(partyRoom));partyRoom.revision=partyRoom.generation=1;partyRoom.members[0].present=1;
            for(i=0;i<TL_MEMBERS;i++){partyRoom.members[i].loadout.chara=0;partyRoom.members[i].generation=1;}
            config.lobby=partyRoom;
        }
    }
    if(r==0) {
        addr.sin_addr.s_addr=htonl(INADDR_ANY);
        setsockopt(fd,SOL_SOCKET,SO_REUSEADDR,(const char *)&on,sizeof(on));
        if(bind(fd,(struct sockaddr *)&addr,sizeof(addr)) || listen(fd,32)){closesocket(fd);phase=1;say("Could not open that port. Try a different port.");return;}
        listener=fd;nonblock(fd);say("Room open. Invite players or spectators.");
        { extern const char *Port_NetNameGet(void); TagLink_Host(Port_NetNameGet(),PROTOCOL); } /* (and over the internet: a code) */
        if(getenv("BT3_TAG_TEST_HOST_SPECTATOR"))TagNet_SwitchRole(0,-1);
    } else {
        /* Numeric addresses keep connection setup bounded; DNS/UI can be
           added separately without blocking the simulation thread. */
        if(online_code(address)) { /* a room's code: the online room (tag_link.c) */
            extern const char *Port_NetNameGet(void);
            int slot;closesocket(fd);
            slot=TagLink_Join(address,Port_NetNameGet(),PROTOCOL,r==2);
            if(slot<0){phase=1;say("Could not start the online connection.");return;}
            peers[0].fd=(tn_socket)(TN_LINK|slot);peers[0].last=SDL_GetTicks();peers[0].connecting=1;
            {unsigned char h[36];put32(h,MAGIC);put32(h+4,PROTOCOL);put32(h+8,config.disc);put32(h+12,(unsigned)(identity>>32));put32(h+16,(unsigned)identity);put32(h+20,r);put32(h+24,(unsigned)(dataIdentity>>32));put32(h+28,(unsigned)dataIdentity);put32(h+32,TagNet_IsParty());send_packet(&peers[0],TN_HELLO,h,36);}
            say("Joining the online room...");return;
        }
        if(inet_pton(AF_INET,address,&addr.sin_addr)!=1){closesocket(fd);phase=1;say("Enter the host's IPv4 address.");return;}
        nonblock(fd);
        i=connect(fd,(struct sockaddr *)&addr,sizeof(addr));
        if(i && !blocked()){closesocket(fd);phase=1;say("Could not connect to the host.");return;}
        peers[0].fd=fd;peers[0].last=SDL_GetTicks();peers[0].connecting=i!=0;
        {unsigned char h[36];put32(h,MAGIC);put32(h+4,PROTOCOL);put32(h+8,config.disc);put32(h+12,(unsigned)(identity>>32));put32(h+16,(unsigned)identity);put32(h+20,r);put32(h+24,(unsigned)(dataIdentity>>32));put32(h+28,(unsigned)dataIdentity);put32(h+32,TagNet_IsParty());send_packet(&peers[0],TN_HELLO,h,36);}
        say("Connecting to the host...");
    }
}
static void commands(void) {
    int start,edit,r,port,rd,leave,sw,fighter,mode,practice,post,kick;char address[128];TagNetConfig c;
    SDL_LockSpinlock(&uiLock);start=pendingStart;pendingStart=0;r=pendingRole;port=pendingPort;
    memcpy(address,pendingAddress,sizeof(address));edit=pendingEdit;pendingEdit=0;c=pendingConfig;
    rd=pendingReady;pendingReady=-1;leave=pendingLeave;pendingLeave=0;
    sw=pendingSwitch;pendingSwitch=-1;fighter=pendingFighter;mode=pendingMode;if(mode>=0)chosenPreset=pendingPreset;pendingMode=-1;practice=pendingPractice;pendingPractice=0;
    post=pendingPostMatch;pendingPostMatch=-1;kick=pendingKick;pendingKick=-1;SDL_UnlockSpinlock(&uiLock);
    if(mode>=0 && host && TagNet_IsPractice())end_practice(mode);
    if(kick>0) {
        int k,id=kick;
        if(host && config.party)for(k=0;k<PEERS;k++)if(peers[k].hello && peers[k].role==id){unsigned char reason[4];put32(reason,1);send_packet(&peers[k],TN_LEAVE,reason,4);pump();if(peers[k].hello && peers[k].role==id)peer_lost(&peers[k],"Removed from the lobby.");break;}
    }
    if(pendingPracticeEdit) {unsigned char b[4];put32(b,roundId);if(!host && TagNet_IsPractice())send_packet(&peers[0],TN_PRACTICE_EDIT,b,4);pendingPracticeEdit=0;}
    if(pendingLoadout) {
        unsigned char b[4+sizeof(TlLoadout)];unsigned k;put32(b,roundId);for(k=0;k<sizeof(TlLoadout)/4;k++)put32(b+4+k*4,((unsigned *)&editedLoadout)[k]);
        if(!host && TagNet_IsPractice())send_packet(&peers[0],TN_PRACTICE_LOADOUT,b,sizeof(b));pendingLoadout=0;
    }
    if(practice && host && config.party && phase==2) {TagNetConfig next=config;next.practice=1;partyRoom.phase=TL_WAITING;next.lobby=partyRoom;memset(&tournament,0,sizeof(tournament));apply_edit(&next);}
    /* The screen after a lobby match: the room stays as it was (teams, fighters, stage, rules), only the host chooses.
       Character select opens the team setup for everyone; a rematch does the same and readies every player in the
       line-up, so the room starts the same match at once (TagNet_Room). */
    if(post>=0 && host && config.party && !config.practice && phase==2 && config.lobby.phase==TL_RETURNING) {
        TagNetConfig next=config;int k;
        partyRoom.phase=TL_READY_CHECK;next.lobby=partyRoom;
        for(k=0;k<10;k++)next.lobby.draft.team[k]=k<next.size[0]?0:1;
        apply_edit(&next);
        if(post==0) {
            unsigned mask=player_mask();
            ready[0]=1; /* (the host's word starts a lobby match: all_ready) */
            for(k=0;k<TN_PLAYERS;k++)if(mask&(1u<<k))ready[k]=1;
            ready_packet();say("Rematch! Loading the same battle.");
        } else say("Choose teams. Press Start to take a place.");
    }
    if(pendingSkip) {pendingSkip=0;if(host && phase==2 && config.party && TlTournament_CpuMatch(&tournament)){TlTournament_Advance(&tournament,(config.seed+tournament.match)&1);tournament_match();}}
    if(leave) {
        if(phase==5 || (nativeMenu && phase==2)) {
            if(phase==2){broadcast(TN_LEAVE,NULL,0,NULL);pump();}
            int i;for(i=0;i<PEERS;i++)close_peer(&peers[i]);
            if(listener!=TN_BAD){closesocket(listener);listener=TN_BAD;}
            TagLink_Stop();
            phase=1;role=-1;host=0;say("");
        } else {broadcast(TN_LEAVE,NULL,0,NULL);pump();failed("You left the room.");}
    }
    if(start && phase<=2)begin_socket(r,address,port);
    if(edit && phase==2 && !tournament.active && c.revision==config.revision && host && valid(&c)) {
        /* UI may move a claimed fighter, but must not create/remove a client. */
        unsigned old=player_mask(),next=0;int i;
        for(i=0;i<c.size[0]+c.size[1];i++)if(c.owner[i]>=0)next|=1u<<c.owner[i];
        if(next==old){c.seed=config.seed;c.disc=config.disc;apply_edit(&c);}
    } else if(edit && phase==2 && !host && role<TN_PLAYERS) {
        unsigned char data[sizeof(c)];unsigned i;
        for(i=0;i<sizeof(c)/4;i++)put32(data+i*4,((unsigned *)&c)[i]);send_packet(&peers[0],TN_EDIT,data,sizeof(data));
    }
    if(quickOn && quickSlot>=0 && sw<0 && phase==2 && !host && role>=0 && role<TN_PLAYERS && config.revision>0 && config.size[0]==2 && config.size[1]==2) {
        static unsigned lastClaim;
        if(config.owner[quickSlot]==role)quickSlot=-1; /* (taken: the draw's place is this player's) */
        else if(SDL_GetTicks()-lastClaim>1000){lastClaim=SDL_GetTicks();sw=1;fighter=quickSlot;}
    }
    if(sw>=0 && phase==2) {
        if(host)switch_role(NULL,sw,fighter);
        else {unsigned char p[12];put32(p,config.revision);put32(p+4,sw);put32(p+8,fighter);send_packet(&peers[0],TN_ROLE,p,12);}
    }
    if(rd>=0 && phase==2 && role<TN_PLAYERS && role>=0 && sw<0 && !edit) {
        ready[role]=rd;if(host)ready_packet();else {
            unsigned char p[4+4*TN_PLAYERS]={0};put32(p,config.revision);put32(p+4+4*role,rd);send_packet(&peers[0],TN_READY,p,sizeof(p));
        }
    }
}
static int all_ready(void) {
    int i;unsigned mask=player_mask();
    if(tournament.active==2)return 0;
    if(config.party && !config.practice){if(!ready[0])return 0;}
    else if(!mask)return 0;
    /* Opt-in room regression: exchange the host and first observer's seats
       before the first match, then exchange them back before the rematch. */
    if(getenv("BT3_TAG_TEST_ROLE_SWAP") && role!=(roundId==0?TN_OBSERVER:0))return 0;
    if(getenv("BT3_TAG_TEST_PLAYERS") && (!config.party || config.practice) && popcount(mask)<atoi(getenv("BT3_TAG_TEST_PLAYERS")))return 0;
    if(config.party && !config.practice && !tournament.active && getenv("BT3_TAG_PARTY_FLOW") && getenv("BT3_TAG_TEST_PLAYERS")) {
        int wanted=atoi(getenv("BT3_TAG_TEST_PLAYERS"));if(config.mode==TL_GAUNTLET && wanted>5)wanted=5;
        if(popcount(mask)<wanted)return 0;
    }
    for(i=0;i<TN_PLAYERS;i++)if((mask&(1u<<i)) && !ready[i])return 0;
    return 1;
}
void TagNet_MenuPoll(void) {commands();pump();publish();}
int TagNet_HostPoll(void) {
    if(!hostMenu)return 0;
    commands();pump();coordinator();publish();
    return phase==5 || phase<2 || (phase==2 && !config.practice);
}
int TagNet_Room(void) {
    extern void TagOnlineMenu_Open(void),TagOnlineMenu_Close(void);
    extern void TagOnline_SaveScope(int);
    extern unsigned long long TagOnline_SaveFingerprint(void);
    extern int TagOnlineMenu_Frame(void);
    static unsigned long long offlineSaveHash;
    static int checkingSave;
    int i,leaveMenu=0;
    if(getenv("BT3_TAG_SAVE_CHECK") && !checkingSave){offlineSaveHash=TagOnline_SaveFingerprint();checkingSave=1;}
    TagOnline_SaveScope(1);
    hostMenu=0;nativeMenu=1;TagOnlineMenu_Open();
    aborted=0;
    if(abortFinish){abortFinish=0;battleWinner=-1;if(host && phase==2)finish_room();}
    if(!roomInitialized) {
#ifdef _WIN32
        WSADATA w;WSAStartup(MAKEWORD(2,2),&w);
#endif
        for(i=0;i<PEERS;i++){peers[i].fd=TN_BAD;peers[i].ping=-1;}
        identity=build_identity();roomInitialized=1;phase=1;fprintf(stderr,"tagnet: this build %016llx\n",(unsigned long long)identity);
        { extern unsigned long long TagNet_DataIdentity(void);
          say("Checking game compatibility...");publish();TagOnlineMenu_Frame();
          dataIdentity=TagNet_DataIdentity();
          if(!identity || !dataIdentity){failed("Could not check the native build or game files. Restore the complete game data.");} }
        config.revision=1;config.disc=PortGame_IsBT4();config.seed=0x127391;
        {extern int Port_GameSpeed(void);config.speed=Port_GameSpeed();}
        config.stage=2;config.music=0;config.time=3;config.cpu=2;config.size[0]=config.size[1]=3;
        for(i=0;i<10;i++){config.chara[i]=i%2?31:3;config.owner[i]=-1;config.cpuLevel[i]=-1;}
        config.owner[0]=0;
        for(i=0;i<TN_OPTIONS;i++)config.options[i]=SDL_clamp(Port_TagOption(i),tagOptionInfo[i].min,tagOptionInfo[i].max);
        if(getenv("BT3_TAG_TEST_SIZE")) {
            int a=3,b=3;sscanf(getenv("BT3_TAG_TEST_SIZE"),"%d,%d",&a,&b);
            if(a>=1&&a<=5&&b>=1&&b<=5){config.size[0]=a;config.size[1]=b;for(i=0;i<10;i++)config.owner[i]=-1;config.owner[0]=0;}
        }
        if(TagNet_TestCase()) {
            for(i=0;i<10;i++)config.owner[i]=-1;
            config.owner[0]=0;/* Player seats are assigned when peers join. */
            config.options[TAG_OPT_CINEMATIC_PAUSE]=1;
            config.options[TAG_OPT_EXTRA_INTROS]=0;
            if(TagNet_TestCase()==2) {

                config.chara[0]=3;config.chara[1]=PortGame_IsBT4()?31:34;
                config.options[TAG_OPT_FUSION_SECONDS]=10;config.options[TAG_OPT_FUSION_SWAP_SECONDS]=5;
            }
            if(TagNet_TestCase()==3 || TagNet_TestCase()==4) {
                for(i=0;i<10;i++)config.chara[i]=10;
                config.options[TAG_OPT_SHARED_CLASH]=0;
                config.options[TAG_OPT_BEAM_ASSIST_CPU]=0;
            }
            if(TagNet_TestCase()==6 || TagNet_TestCase()==7) {
                config.chara[0]=0;config.chara[1]=3;
                config.options[TAG_OPT_LOCAL_CINEMATICS]=1;
                config.options[TAG_OPT_SHARED_TRANSFORM]=0;
                config.options[TAG_OPT_SHARED_ULTIMATE]=0;
            }
        }
        if(phase!=5)say("");
        if(phase!=5){const char *h=getenv("BT3_TAG_HOST"),*j=getenv("BT3_TAG_JOIN"),*w=getenv("BT3_TAG_WATCH");
         if(h)TagNet_Start(0,"",atoi(h));
         else if(j||w){char a[128];int p=7001;if(sscanf(j?j:w,"%127[^:]:%d",a,&p)>=1)TagNet_Start(w?2:1,a,p);}}
    }
    if(!Port_RollCan())failed("Rollback state files are missing. Rebuild or restore the complete native build.");
    while(phase!=3) {
        commands();pump();
        aborted=0; /* (no battle runs here: a stop that arrives now, this copy having given up by itself, has nothing to end) */
        if(host && phase==2) { /* (the host's speed setting changed in the lobby: the room follows) */
            extern int Port_GameSpeed(void);int speed=Port_GameSpeed();
            if(config.speed!=speed){TagNetConfig c=config;c.speed=speed;apply_edit(&c);}
        }
        if((!identity || !dataIdentity) && phase!=5)failed("Could not check the native build or game files. Restore the complete game data.");
        if(phase==2 && getenv("BT3_TAG_TEST_ROLE_SWAP")) {
            if(host) {
                if(roundId==0 && role==0 && player_mask()==3 && spectators()>0)TagNet_SwitchRole(0,-1);
                if(roundId==1 && role==TN_OBSERVER && player_mask()==2)TagNet_SwitchRole(1,0);
            } else if(getenv("BT3_TAG_WATCH")) {
                if(roundId==0 && role==TN_OBSERVER && roomMask==2)TagNet_SwitchRole(1,0);
                if(roundId==1 && role==0)TagNet_SwitchRole(0,-1);
            }
        }
        if((getenv("BT3_TAG_AUTO_READY") || (config.party && config.practice)) && phase==2 && role>=0 && role<TN_PLAYERS && (host || peers[0].hello) && !ready[role])TagNet_Ready(1);
        if(config.party && !config.practice && !tournament.active && getenv("BT3_TAG_PARTY_FLOW") && phase==2 && role>0 && role<TN_PLAYERS && !(player_mask()&(1u<<role)))TagNet_SwitchRole(1,-1);
        if(host && config.party && tournament.active==2 && getenv("BT3_TAG_PARTY_FLOW"))TagNet_ReturnPractice();
        if(host && phase==2 && config.party && config.practice && !all_ready()) { /* (the lobby waits for everyone ready: who is not, in the log, every 5 s) */
            static Uint64 told;
            if(SDL_GetTicks()-told>5000){int k;told=SDL_GetTicks();fprintf(stderr,"tagnet: lobby not ready: players %x, ready",player_mask());
                for(k=0;k<TN_PLAYERS;k++)if(player_mask()&(1u<<k))fprintf(stderr," %d:%d",k,ready[k]);fprintf(stderr,", role %d\n",role);}
        }
        if(host && phase==2 && all_ready() && !valid(&config)) {
            static char said[96];const char *why=invalid_why(&config);
            if(strcmp(why,said)){snprintf(said,sizeof(said),"%s",why);fprintf(stderr,"tagnet: everyone is ready, but the room is not valid: %s\n",why);}
        }
        if(host && phase==2 && all_ready() && valid(&config)) {
            if(config.party && !config.practice && config.mode==TL_TOURNAMENT && !tournament.active){begin_tournament();continue;}
            if(getenv("BT3_TAG_TEST_HIGH_FUSION") && popcount(player_mask())==10 && config.owner[0]==0) {
                TagNetConfig c=config;
                for(i=0;i<TN_FIGHTERS;i++) {
                    int p=c.owner[i];
                    c.owner[i]=p==0?8:p==8?0:p==1?9:p==9?1:p;
                }
                apply_edit(&c);continue;
            }
            unsigned char p[8];put32(p,config.revision);put32(p+4,++roundId);
            if(config.party && config.practice && !practice_world()) {
                /* (the lobby round without the map: only the host goes on, to its mode menu; the guests stay on the room
                   screen until the team setup comes) */
                for(i=0;i<PEERS;i++)if(peers[i].hello)skip_practice(&peers[i],NULL);
                phase=3;say("Choose a mode for the lobby.");
            } else {broadcast(TN_START,p,8,NULL);phase=3;say("Loading the match...");}
        }
        publish();
        if(TagOnlineMenu_Frame()){leaveMenu=1;break;}
        if(phase==5 && getenv("BT3_TAG_AUTO_READY")){leaveMenu=1;break;}
    }
    TagOnlineMenu_Close();nativeMenu=0;
    if(leaveMenu || phase==5) {
        broadcast(TN_LEAVE,NULL,0,NULL);pump();
        for(i=0;i<PEERS;i++)close_peer(&peers[i]);
        if(listener!=TN_BAD){closesocket(listener);listener=TN_BAD;}
        TagLink_Stop();
        {extern void Port_RollRelease(void);Port_RollRelease();}
        free(practiceHistory);practiceHistory=NULL;historyCount=historyCapacity=0;
        free(practiceEvents);practiceEvents=NULL;eventCount=eventCapacity=0;
        phase=1;role=-1;host=0;roomMask=roomSpectators=0;
        memset(ready,0,sizeof(ready));pendingLeave=pendingStart=pendingEdit=0;
        pendingReady=pendingSwitch=-1;publish();TagNet_Enable(0);TagOnline_SaveScope(0);
        if(checkingSave){TagNet_TestCheck(offlineSaveHash==TagOnline_SaveFingerprint(),2600);checkingSave=0;}
        return 0;
    }
    frame=live=checked=sentDigest=0;memset(have,0,sizeof(have));TagNet_Watch(0,0);
    nextSend=DELAY+1;
    begun=resim=loaded=go=returned=aborted=0;
    pace_reset(); /* (each match starts at the room's setting) */
    practiceEnd=0;chosenMode=-1;practiceLoadWait=0;
    battleWinner=-1;
    practiceMenu=practiceChoice=0;practiceButtons=0;
    historyCount=eventCount=replayReported=0;
    disconnectedMask=0;
    for(i=0;i<TN_PLAYERS;i++){inputStart[i]=config.lobby.members[i].present?0:~0u;inputEnd[i]=~0u;}
    for(i=0;i<PEERS;i++){peers[i].loaded=peers[i].finished=peers[i].catching=0;peers[i].adv16=0;peers[i].replayCursor=peers[i].replayAck=0;memset(peers[i].hashStamp,255,sizeof(peers[i].hashStamp));}
    memset(inputStamp,255,sizeof(inputStamp));memset(usedStamp,255,sizeof(usedStamp));memset(digestStamp,255,sizeof(digestStamp));
    /* Only the seats taken in this room's config have a stream in a real match. All ten did: the host sent a neutral pad
       for every empty seat, every blank, to every guest (38 bytes x 8 seats x 68 blanks a second: a guest of a room of two
       or three received 20 kB/s of nothing). The whole copy computes this from the same config (TN_START's revision), and
       an empty seat reads as the same neutral pad without its stream (TagNet_Input). */
    {int p;matchMask=1u;for(p=1;p<TN_PLAYERS;p++)if(config.lobby.members[p].present)matchMask|=1u<<p;}
    for(i=0;i<=DELAY;i++) {int p;for(p=0;p<TN_PLAYERS;p++)if(input_mask()&(1u<<p))input_take(p,i,idle);}
    localDelay=choose_delay();clockSlowed=0;
    if(arb_guest()){int d0=arb_first_delay();if(d0>localDelay)localDelay=d0;} /* (v3: from the measured round trip) */memset(holdMs,0,sizeof(holdMs));memset(holdBucket,0,sizeof(holdBucket));holdLeakAt=0;
    if(localDelay>DELAY && (input_mask()&(1u<<role))) {
        /* (the blanks up to the new delay: neutral, sent with the first inputs) */
        if(!arb_guest())for(i=DELAY+1;i<=localDelay;i++)input_take(role,(unsigned)i,idle); /* (a guest's: the host decides them) */
        fprintf(stderr,"tagnet: input delay %d blanks (ping %d ms)\n",localDelay,host?-1:peers[0].ping);
    } else localDelay=DELAY;
    arb_reset();
    if(host && config.party && config.practice) {
        hostMenu=1;loaded=1;coordinatorClock=coordinatorLoadStart=SDL_GetTicks();coordinatorLogged=0;
        fprintf(stderr,"tagnet: host remains on native mode menu; no practice battle loaded\n");
        return 2;
    }
    return 1;
}
#define LOAD_WAIT_MS 60000 /* how long a loading guest may hold the others */
/* The host's party match: a guest still not loaded after everyone else waited LOAD_WAIT_MS. Returns how many were let go. */
static int drop_unloaded(void) {
    int i,n=0;
    if(!config.party)return 0;
    for(i=0;i<PEERS;i++) {
        Peer *q=&peers[i];
        if(!q->hello || q->role>=TN_PLAYERS || q->loaded)continue;
        fprintf(stderr,"tagnet: player %d did not finish loading in %d s: let go\n",q->role+1,LOAD_WAIT_MS/1000);
        peer_lost(q,"A player could not finish loading. The match has stopped.");n++;
    }
    return n;
}
static void wait_net_idle(int maxMs);
void TagNet_Loaded(void) {
    Uint64 since=SDL_GetTicks();int i;
    if(!TagNet_Active())return;
    if(getenv("BT3_TAG_TEST_LOAD_DELAY_MS")) {
        unsigned delay=(unsigned)atoi(getenv("BT3_TAG_TEST_LOAD_DELAY_MS"));
        while(phase!=5 && !aborted && SDL_GetTicks()-since<delay){commands();pump();Gs_HoldFrame();SDL_Delay(2);}
        if(phase==5 || aborted)return;
        since=SDL_GetTicks();
    }
    unsigned char packet[4];put32(packet,roundId);
    loaded=1;if(!host)send_packet(&peers[0],TN_LOADED,packet,4);
    while(!go && phase!=5 && !aborted) {
        commands();pump();
        if(host) {
            int complete=1;for(i=0;i<PEERS;i++)if(peers[i].hello && peers[i].role<TN_PLAYERS && !peers[i].loaded)complete=0;
            if(complete){go=1;broadcast(TN_GO,packet,4,NULL);}
        }
        /* (the host of a party room lets go of a guest who does not finish, whose fighter becomes a CPU, instead of
           stopping the match for everyone; a guest keeps waiting longer, the host may be waiting for that other guest) */
        if(host && SDL_GetTicks()-since>LOAD_WAIT_MS && drop_unloaded()){since=SDL_GetTicks();continue;}
        if(SDL_GetTicks()-since>120000)stop_match("A player could not finish loading. The match has stopped.");
        wait_say(since,"Waiting for the other players to load...");
        publish();Gs_HoldFrame();wait_net_idle(6);
    }
    wait_over();
    if(go){
        /* Loading can reuse cached resources on existing clients while a
           newcomer loads them for the first time. Start the simulation from
           the agreed RNG seed after both paths have completed. */
        extern void TagOnline_Seed(void);TagOnline_Seed();
        phase=4;say("Match started.");publish();
    }
}
/* (compact encoding) a pad as the bytes that differ from prev: 3 bytes of mask (bit i: byte i), then those bytes */
static unsigned pad_put(unsigned char *b,const unsigned char *prev,const unsigned char *cur) {
    unsigned m=0,k=3,i;
    for(i=0;i<PAD;i++)if(prev[i]!=cur[i]){m|=1u<<i;b[k++]=cur[i];}
    b[0]=(unsigned char)m;b[1]=(unsigned char)(m>>8);b[2]=(unsigned char)(m>>16);return k;
}
static int pad_get(const unsigned char *b,unsigned n,const unsigned char *prev,unsigned char *out) {
    unsigned m,k=3,i;
    if(n<3)return -1;
    m=b[0]|(unsigned)b[1]<<8|(unsigned)b[2]<<16;if(m>>PAD)return -1;
    memcpy(out,prev,PAD);
    for(i=0;i<PAD;i++)if(m&(1u<<i)){if(k>=n)return -1;out[i]=b[k++];}
    return (int)k;
}
/* frames 1..cnt-1 of a run (frame 0 is written already, pads[] in order): a byte of repeats (255: 255 and go on), then
   the next frame that differs */
static unsigned run_put(unsigned char *b,const unsigned char (*pads)[PAD],unsigned cnt) {
    unsigned k=0,t=1;
    while(t<cnt) {
        unsigned r=0;
        while(t+r<cnt && r<255 && !memcmp(pads[t+r],pads[t+r-1],PAD))r++;
        b[k++]=(unsigned char)r;t+=r;
        if(r==255)continue;
        if(t<cnt){k+=pad_put(b+k,pads[t-1],pads[t]);t++;}
    }
    return k;
}
static int run_get(const unsigned char *b,unsigned n,unsigned char (*pads)[PAD],unsigned cnt) {
    unsigned k=0,t=1;
    while(t<cnt) {
        unsigned r;int u;
        if(k>=n)return -1;
        r=b[k++];if(t+r>cnt)return -1;
        while(r--){memcpy(pads[t],pads[t-1],PAD);t++;}
        if(b[k-1]==255)continue;
        if(t<cnt){if((u=pad_get(b+k,n-k,pads[t-1],pads[t]))<0)return -1;k+=(unsigned)u;t++;}
    }
    return (int)k;
}
/* (host, the arbitrated match) the committed inputs not yet written to the streams: one TN_INPUTS per peer, written
   before any other message to those peers (send_packet) and at the end of every pass */
static unsigned pendMask,pendWho[PEND],pendAt[PEND];static unsigned char pendPad[PEND][PAD];
static unsigned inputs_targets(void) {
    unsigned m=0;int i;for(i=0;i<PEERS;i++)if(peers[i].hello && !peers[i].catching)m|=1u<<i;return m;
}
static void inputs_flush(void) {
    static unsigned char b[MAX_PACKET];static unsigned char pads[RUNMAX+1][PAD];
    unsigned n=pendN,i;int who;
    if(!n)return;
    pendN=0; /* (first: send_packet below must not flush again) */
    for(i=0;i<PEERS;i++) {
        Peer *p=&peers[i];unsigned k=4;
        if(!(pendMask&(1u<<i)) || p->fd==TN_BAD)continue;
        if(p->encRound!=roundId+1){p->encRound=roundId+1;memset(p->encNext,0,sizeof(p->encNext));}
        put32(b,roundId);
        for(who=0;who<TN_PLAYERS;who++) {
            unsigned j=0;
            while(j<n) {
                unsigned from,cnt=0,need,full;
                while(j<n && (int)pendWho[j]!=who)j++;
                if(j>=n)break;
                from=pendAt[j];
                /* (a run: this player's next frames in order) */
                while(j<n && cnt<RUNMAX) {
                    if((int)pendWho[j]!=who){j++;continue;}
                    if(pendAt[j]!=from+cnt)break;
                    memcpy(pads[1+cnt++],pendPad[j],PAD);j++;
                }
                full=p->encNext[who]!=from+1;
                need=7+PAD+cnt*(3+PAD+2);
                if(k+need>MAX_PACKET-8){send_packet(p,TN_INPUTS,b,k);k=4;}
                /* (an entry: a byte, bits 0-3 the player, 7: written whole; whole: from, 4 bytes; how many, 1 byte below 128,
                   else 2; the frames as runs, relative to the frame before on this connection unless whole) */
                b[k++]=(unsigned char)(who|full<<7);
                if(full){put32(b+k,from);k+=4;}
                if(cnt<128)b[k++]=(unsigned char)cnt;else{b[k]=(unsigned char)(128|(cnt&127));b[k+1]=(unsigned char)(cnt>>7);k+=2;}
                if(full){memcpy(b+k,pads[1],PAD);k+=PAD;k+=run_put(b+k,(const unsigned char (*)[PAD])(pads+1),cnt);}
                else{memcpy(pads[0],p->encLast[who],PAD);k+=run_put(b+k,(const unsigned char (*)[PAD])pads,cnt+1);}
                memcpy(p->encLast[who],pads[cnt],PAD);p->encNext[who]=from+cnt+1;
            }
        }
        if(k>4)send_packet(p,TN_INPUTS,b,k);
    }
}
static void send_input(int who,unsigned at,const unsigned char *pad) {
    if(host && arb_on()) {
        unsigned m=inputs_targets();
        if(pendN && (m!=pendMask || pendN==PEND))inputs_flush();
        if(!pendN)pendMask=m;
        pendWho[pendN]=(unsigned)who;pendAt[pendN]=at;memcpy(pendPad[pendN],pad,PAD);pendN++;
        return;
    }
    unsigned char p[12+PAD];put32(p,who);put32(p+4,at);put32(p+8,roundId);memcpy(p+12,pad,PAD);
    if(host)broadcast(TN_INPUT,p,sizeof(p),NULL);else send_packet(&peers[0],TN_INPUT,p,sizeof(p));
}
/* The slowest active input producer bounds prediction. Empty player slots
   and spectators never hold the battle in the input barrier. */
static unsigned confirmed(void) {
    unsigned limit=~0u,mask=input_mask();int p;
    for(p=0;p<TN_PLAYERS;p++)if((mask&(1u<<p)) && have[p]<limit)limit=have[p];
    return limit==~0u?0:limit;
}
/* The host coordinates practice without loading Battle_Main, stage assets,
   voices or fighter state. Only guests own a practice simulation. */
static void coordinator(void) {
    Uint64 now=SDL_GetTicks(),rate;int i,complete=1,guests=0;unsigned target,limit;
    if(!hostMenu || !config.practice || phase<3 || phase>4)return;
    for(i=0;i<PEERS;i++)if(peers[i].hello){guests++;if(!peers[i].loaded)complete=0;}
    if(!practice_world())guests=0; /* (nobody plays the map: its clock does not run, no inputs go out) */
    if(phase==3) {
        if(!complete){if(now-coordinatorLoadStart>120000)failed("A guest could not finish loading practice.");return;}
        {unsigned char b[4];put32(b,roundId);broadcast(TN_GO,b,4,NULL);}
        go=1;phase=4;coordinatorClock=now;say("Practice is ready. Choose a mode from the native menu.");
    }
    /* No guests means no practice world needs time. Resuming still uses the
       same archive and generation-tagged membership events. */
    if(!guests){coordinatorClock=now;if(practiceEnd)frame=practiceEnd;}
    /* (at the room's speed, as the guests run: at a fixed 60 blanks a second a room at 114% had its guests at the edge
       of what they may run ahead, 7 of 8 blanks, waiting for this clock at every blank, the map at 100%) */
    rate=(Uint64)TagNet_SpeedMilli()*60;
    target=frame+(unsigned)((now-coordinatorClock)*rate/1000000);
    if(target>frame+16)target=frame+16;
    /* Keep supplying inputs through the native exit fade and pending jobs.
       Guests acknowledge FINISHED only after that transition has completed. */
    if(target>frame)coordinatorClock+=((Uint64)(target-frame)*1000000+rate-1)/rate;
    for(i=0;i<TN_PLAYERS;i++) {
        unsigned end=target+DELAY+1;
        while(have[i]<end && (!i || !produces(i,have[i]) || (disconnectedMask&(1u<<i)))) {
            unsigned at=have[i];input_take(i,at,idle);send_input(i,at,idle);
        }
    }
    limit=confirmed();if(target>limit)target=limit;
    if(target>frame)frame=target;
    record_history(frame);
    /* A paced host can cross 600 between two updates. Trigger the opt-in
       editor fixture once at that boundary, before advancing its log marker. */
    if(frame>=600 && coordinatorLogged<600 && (TagNet_TestCase()==10 || TagNet_TestCase()==12))practice_event(1,1,1);
    if(frame/600>coordinatorLogged/600){coordinatorLogged=frame;fprintf(stderr,"tagnet: frame %u, confirmed %u, players %d, host menu only\n",frame/600*600,confirmed(),popcount(player_mask()));}
    if(!practiceEnd && frame>=600 && test_practice_round() && getenv("BT3_TAG_PARTY_FLOW"))end_practice(atoi(getenv("BT3_TAG_PARTY_FLOW")));
    if(frame>=600 && getenv("BT3_TAG_TEST_KICK") && partyRoom.members[1].present)TagNet_Kick(1);
    if(practiceEnd && frame>=practiceEnd) {
        /* A guest who joined a moment ago and is still loading the practice map is waited for too. Leaving without it
           (the host choosing a mode right after it came) left it behind for good: its game takes neither the room's
           new state nor the next match while it loads, it stood on a black screen at 0% waiting for a word that was
           never sent, and the host could never start, that guest never being ready. Once loaded it has the end of the
           practice (TN_LOADED above), plays up to it and says it finished, like the others. */
        complete=1;
        {int loading=0;for(i=0;i<PEERS;i++)if(peers[i].hello && !peers[i].loaded)loading=1;if(!loading)practiceLoadWait=0;}
        for(i=0;i<PEERS;i++)if(peers[i].hello && !peers[i].finished) {
            if(!peers[i].loaded) {
                if(!practiceLoadWait)practiceLoadWait=now;
                if(now-practiceLoadWait>LOAD_WAIT_MS) {
                    fprintf(stderr,"tagnet: guest %d did not finish loading practice in %d s: let go\n",peers[i].role+1,LOAD_WAIT_MS/1000);
                    peer_lost(&peers[i],"A guest could not finish loading practice.");
                    continue;
                }
            }
            complete=0;
        }
        if(complete){unsigned char b[4];put32(b,roundId);broadcast(TN_ROOM,b,4,NULL);returned=1;finish_room();}
    }
}
static int inputs_match(unsigned at) {
    int p;unsigned mask=input_mask();
    if(usedStamp[at%RING]!=at)return 0;
    for(p=0;p<TN_PLAYERS;p++)if((mask&(1u<<p)) && (p!=role || arb_guest()) &&
        memcmp(used[p][at%RING],inputs[p][at%RING],PAD))return 0;
    return 1;
}
/* The host's party match: a guest whose game went its own way is let go (their fighter becomes a CPU, as when a
   guest leaves) when another player's game agrees with the host's on that frame; the others play on. Only when
   nobody else can tell who is right (a match of two, or everyone disagrees with the host) the match stops. */
static int drop_diverged(unsigned t,Peer *bad) {
    int j,others=0,reported=0,agree=0;
    if(!host || !config.party || config.practice || phase!=4)return 0;
    for(j=0;j<PEERS;j++) {
        Peer *q=&peers[j];
        if(q==bad || !q->hello || q->role>=TN_PLAYERS)continue;
        others++;
        if(q->hashStamp[t%RING]!=t)continue;
        reported++;if(q->hash[t%RING]==digest[t%RING])agree++;
    }
    if(agree) {
        fprintf(stderr,"tagnet: divergence at %u with player %d (local %016llx, remote %016llx): %d other game(s) agree with this one, that player is let go\n",
            t,bad->role+1,(unsigned long long)digest[t%RING],(unsigned long long)bad->hash[t%RING],agree);
        peer_lost(bad,"Your game went out of sync with the room. You left the match.");
        return 1;
    }
    return others && !reported?2:0; /* 2: the others have said nothing about this frame yet */
}
/* Blocks briefly on open TCP/UDP sockets instead of spinning at 500-1000 Hz during waits. */
static void wait_net_idle(int maxMs) {
    extern int TagLink_Sockets(int *s4, int *s6);
    fd_set rd;
    struct timeval tv;
    int maxfd = -1, i, s4 = -1, s6 = -1;
    FD_ZERO(&rd);
    if (listener != TN_BAD && !IS_LINK(listener)) {
#ifndef _WIN32
        if ((int)listener < FD_SETSIZE)
#endif
        {
            FD_SET(listener, &rd);
            if ((int)listener > maxfd) maxfd = (int)listener;
        }
    }
    for (i = 0; i < PEERS; i++) {
        if (peers[i].fd != TN_BAD && !IS_LINK(peers[i].fd)) {
#ifndef _WIN32
            if ((int)peers[i].fd < FD_SETSIZE)
#endif
            {
                FD_SET(peers[i].fd, &rd);
                if ((int)peers[i].fd > maxfd) maxfd = (int)peers[i].fd;
            }
        }
    }
    if (TagLink_Sockets(&s4, &s6)) {
        if (s4 >= 0
#ifndef _WIN32
            && s4 < FD_SETSIZE
#endif
        ) {
            FD_SET((tn_socket)s4, &rd);
            if (s4 > maxfd) maxfd = s4;
        }
        if (s6 >= 0
#ifndef _WIN32
            && s6 < FD_SETSIZE
#endif
        ) {
            FD_SET((tn_socket)s6, &rd);
            if (s6 > maxfd) maxfd = s6;
        }
    }
    if (maxfd >= 0) {
        tv.tv_sec = 0;
        tv.tv_usec = maxMs * 1000;
        select(maxfd + 1, &rd, NULL, NULL, &tv);
    } else {
        SDL_Delay((Uint32)maxMs);
    }
}

static void check_digests(unsigned limit) {
    unsigned t, start;int i,r;
    start = limit > 120 ? limit - 120 : 0;
    start = ((start + 29u) / 30u) * 30u;
    for(t=start;t<limit;t+=30)if(digestStamp[t%RING]==t)
        for(i=0;i<PEERS;i++)if(peers[i].hello && (!host || peers[i].role<TN_PLAYERS) &&
            peers[i].hashStamp[t%RING]==t && peers[i].hash[t%RING]!=digest[t%RING]){
            r=drop_diverged(t,&peers[i]);
            if(r)continue;
            desync(t,&peers[i]);return;
        }
}
/* The host's party match: departed guests' input streams continue as neutral pads (inline as well, so the wait
   below does not hold the match for a guest who is gone). */
static void fill_departed(void) {
    int p;
    if(!host || !config.party)return;
    for(p=1;p<TL_MEMBERS;p++)
        while((input_mask()&(1u<<p)) && have[p]<=frame+DELAY && (!produces(p,have[p]) || (disconnectedMask&(1u<<p)))){unsigned at=have[p];input_take(p,at,idle);send_input(p,at,idle);}
}
/* The host's party match, everyone waiting for a guest whose input stopped arriving for 10 s: that guest is let go
   (their fighter becomes a CPU) instead of stopping the match for all. Returns how many were let go. */
static int drop_stalled(void) {
    int i,n=0;
    if(!host || !config.party || config.practice || phase!=4)return 0;
    for(i=0;i<PEERS;i++) {
        Peer *q=&peers[i];int r=q->role;
        if(!q->hello || r<=0 || r>=TN_PLAYERS || (disconnectedMask&(1u<<r)) || !(input_mask()&(1u<<r)) || !produces(r,have[r]))continue;
        if(have[r]+ROLLBACK>frame)continue; /* (not the one holding the match) */
        fprintf(stderr,"tagnet: player %d sent no input for 10 s (has %u, frame %u, silent %u ms): let go\n",r+1,have[r],frame,(unsigned)(SDL_GetTicks()-q->last));
        peer_lost(q,"Input from a player stopped arriving. Match stopped.");n++;
    }
    if(n)fill_departed();
    return n;
}
/* A wait of this copy for `who`'s inputs, `ms` long (see holdMs). The host's party match: a guest whose bucket is full
   is let go as drop_stalled does (their fighter becomes a CPU, the same blank on every copy: member_event), and told why. */
static void hold_add(int who,unsigned ms) {
    Uint64 now=SDL_GetTicks();int q;
    if(holdLeakAt){unsigned leak=(unsigned)((now-holdLeakAt)/HOLD_LEAK_DIV);for(q=0;q<TN_PLAYERS;q++)holdBucket[q]=holdBucket[q]>leak?holdBucket[q]-leak:0;}
    holdLeakAt=now;
    if(who<0 || who>=TN_PLAYERS)return;
    holdMs[who]+=ms;if(ms>=HOLD_STALL_MS)holdBucket[who]+=ms;
    if(!host || !config.party || config.practice || phase!=4 || who<=0 || holdBucket[who]<HOLD_DROP_MS || (disconnectedMask&(1u<<who)) || getenv("BT3_TAG_KEEP_SLOW"))return;
    for(q=0;q<PEERS;q++)if(peers[q].hello && peers[q].role==who) {
        unsigned char reason[4];
        fprintf(stderr,"tagnet: player %d held the match %u ms in all (%u ms lately, last wait %u ms): let go, a CPU takes their fighter\n",who+1,holdMs[who],holdBucket[who],ms);
        put32(reason,2);send_packet(&peers[q],TN_LEAVE,reason,4);pump();
        if(peers[q].hello && peers[q].role==who)peer_lost(&peers[q],"Input from a player stopped arriving. Match stopped.");
        holdBucket[who]=0;fill_departed();say("A player kept the others waiting too long. A CPU took their fighter.");
        break;
    }
}
/* ---- the room's pace (roomPace) ----
   Each player's phone measures what it can run: its working time per blank over about two seconds, without the
   time it slept on the clock or waited for the others' inputs (rollbacks are work, they count), as a percent of the
   game's own 59.94 blanks a second. A guest sends it to the host (TN_CAP); the host takes the slowest of the players
   heard from in the last six seconds, keeps 8% in hand so that nobody has to leave pictures out, and sets the room's
   pace (TN_PACE): down at once, up by 4% a step while everyone has room, never above the room's setting. */
static Uint64 tagWaitNs;                     /* this copy's waits for the others' inputs, all match long */
static int capOf[TN_PLAYERS];                /* (host) each player's last measure, percent */
static Uint64 capWhen[TN_PLAYERS];
static unsigned capBlanks,capFrame;static Uint64 capWall,capSlept,capWait;
static Uint64 paceRaised;                    /* (host) when the pace last went up: one step every two seconds at most */
static void pace_reset(void) {roomPace=0;memset(capOf,0,sizeof(capOf));memset(capWhen,0,sizeof(capWhen));capBlanks=0;capWall=0;paceRaised=0;}
static void pace_update(int me,int cap) {
    Uint64 now=SDL_GetTicks();unsigned mask=player_mask();int p,low=1000,who=-1,setting=config.speed>=50 && config.speed<=200?config.speed:100,want,pace;
    if(me>=0 && me<TN_PLAYERS){capOf[me]=cap;capWhen[me]=now;}
    for(p=0;p<TN_PLAYERS;p++)if((mask&(1u<<p)) && capWhen[p] && now-capWhen[p]<6000 && capOf[p]<low){low=capOf[p];who=p;}
    if(who<0)return;
    /* The room no longer slows down to its slowest player (BT3_TAG_ROOM_PACE=1: it does, as 2026-11-09's build): it keeps
       the host's speed, as before 2026-11-09. The measure is not trusted: a 2026-11-10 log had the host's own phone (2-3 ms
       of drawing a picture, 114% off line) measured at just above whatever the room's pace was, every time (53% at 50%,
       61% at 54%, 69% at 58%), and the room went down step by step to 50%. Who held a match is in the "waited" lines. */
    if(!getenv("BT3_TAG_ROOM_PACE")) {
        if(roomPace){roomPace=0;{unsigned char b[8];put32(b,roundId);put32(b+4,(unsigned)setting);broadcast(TN_PACE,b,8,NULL);}}
        return;
    }
    want=low*92/100;if(want>setting)want=setting;if(want<50)want=50;
    pace=roomPace?roomPace:setting;
    if(want<pace)pace=want/2*2;
    else if(want>=pace+4 && now-paceRaised>=2000){pace=pace+4>want?want:pace+4;paceRaised=now;}
    else return;
    if(pace>setting)pace=setting;if(pace<50)pace=50;
    if(pace==(roomPace?roomPace:setting))return;
    roomPace=pace==setting?0:pace;
    {unsigned char b[8];put32(b,roundId);put32(b+4,(unsigned)pace);broadcast(TN_PACE,b,8,NULL);}
    fprintf(stderr,"tagnet: room pace %d%% (setting %d%%; slowest: player %d can run %d%%)\n",pace,setting,who+1,low);
}
static void pace_measure(void) {
    extern unsigned long long gPortSleptTotalNs;
    Uint64 now=SDL_GetTicksNS(),busy;int cap;
    static int on=-1;
    /* (the room pace is off unless BT3_TAG_ROOM_PACE=1 on every phone, pace_update: without it nobody measures, and a guest
       no longer sends the host a TN_CAP every 120 blanks that the host then ignored; roomPace stays 0, pace_reset) */
    if(on<0)on=getenv("BT3_TAG_ROOM_PACE")!=NULL;
    if(!on || config.practice || role<0 || role>=TN_PLAYERS)return;
    /* (blanks by the frame number, not by calls: the blank a rollback was found at is taken a second time) */
    if(!capWall || frame<capFrame){capWall=now;capSlept=gPortSleptTotalNs;capWait=tagWaitNs;capFrame=frame;capBlanks=0;return;}
    capBlanks=frame-capFrame;
    if(capBlanks<120)return;
    busy=now-capWall;
    if(busy>gPortSleptTotalNs-capSlept)busy-=gPortSleptTotalNs-capSlept;
    if(busy>tagWaitNs-capWait)busy-=tagWaitNs-capWait;
    if(busy<1000000ull)busy=1000000ull;
    cap=(int)((Uint64)capBlanks*16683000ull*100ull/busy);if(cap>400)cap=400;if(cap<10)cap=10;
    capWall=now;capSlept=gPortSleptTotalNs;capWait=tagWaitNs;capFrame=frame;capBlanks=0;
    if(host)pace_update(role,cap);
    else if(peers[0].hello){unsigned char b[8];put32(b,roundId);put32(b+4,(unsigned)cap);send_packet(&peers[0],TN_CAP,b,8);}
}
static int arbK=3,arbMaxDelay=30,arbEnv=-1,arbDecided=-1; /* arbDecided: the last blank the deadline has decided */
/* guest: its proposals (by sequence number) and what it predicts for its own input (by blank) */
static unsigned propSeq,propAcked,propLastStamp,propStampOf[RING],ownPredStamp[RING],arbLastProdFrame=~0u,arbAbsorbLocal;
static unsigned char propPadOf[RING][PAD],ownPred[RING][PAD],propLastPad[PAD];
static int arbSlackSeen=99999,arbHighChecks;static unsigned arbCool;static Uint64 arbLastSend;
/* host: each guest's proposals not yet committed, and what was committed last */
static unsigned qNext[TN_PLAYERS],qHave[TN_PLAYERS],qTag[TN_PLAYERS][RING],qStamp[TN_PLAYERS][RING];
static unsigned char qPad[TN_PLAYERS][RING][PAD],lastC[TN_PLAYERS][PAD];
static int slackCur[TN_PLAYERS],slackPrev[TN_PLAYERS];static unsigned slackWindow;
static unsigned fastAck[PEERS][TN_PLAYERS];
static Uint64 arbLastIn[TN_PLAYERS];
static unsigned arbStat[TN_PLAYERS][8],arbMute[TN_PLAYERS]; /* on time, shifted, frames shifted, late repeats left out, gap fills, deadline fills, largest shift */
static int arb_on(void) {
    if(arbEnv<0) {
        arbEnv=getenv("BT3_TAG_NOARB")==NULL;
        if(getenv("BT3_TAG_ARB_K"))arbK=SDL_clamp(atoi(getenv("BT3_TAG_ARB_K")),0,6);
        if(getenv("BT3_TAG_ARB_MAXDELAY"))arbMaxDelay=SDL_clamp(atoi(getenv("BT3_TAG_ARB_MAXDELAY")),DELAY,60);
    }
    return arbEnv && !config.practice; /* (practice keeps the stream of today: its late joining replays it) */
}
static int arb_guest(void) {return !host && role<TN_PLAYERS && arb_on();}
static void dgram_send(Peer *p,int type,const unsigned char *data,unsigned n) {
    unsigned char b[1200];
    if(p->fd==TN_BAD || n+8>sizeof(b))return;
    if(!IS_LINK(p->fd)){send_packet(p,type,data,n);return;} /* (a room on the same network: TCP) */
    put32(b,n+8);put32(b+4,(unsigned)type);memcpy(b+8,data,n);sim_tn_sent(type,n);
    TagLink_SendDatagram(LINK_SLOT(p->fd),b,(int)n+8);
}
static void arb_reset(void) {
    int p;
    arbDecided=-1;propSeq=propAcked=0;propLastStamp=DELAY;memcpy(propLastPad,idle,PAD);arbLastProdFrame=~0u;arbAbsorbLocal=0;
    memset(ownPredStamp,255,sizeof(ownPredStamp));arbSlackSeen=99999;arbHighChecks=0;arbCool=0;arbLastSend=0;
    memset(qNext,0,sizeof(qNext));memset(qHave,0,sizeof(qHave));memset(qTag,0,sizeof(qTag));
    for(p=0;p<TN_PLAYERS;p++){memcpy(lastC[p],idle,PAD);slackCur[p]=slackPrev[p]=99999;arbLastIn[p]=SDL_GetTicks();}
    slackWindow=0;arbSlowMe=0;arbRaiseAt=0;memset(arbSlowOf,0,sizeof(arbSlowOf));arbSlowed=arbSlowTold=0;{int z;for(z=0;z<PEERS;z++)memset(peers[z].fastHi,0,sizeof(peers[z].fastHi));}memset(arbMute,0,sizeof(arbMute));memset(fastAck,0,sizeof(fastAck));memset(arbStat,0,sizeof(arbStat));
}
/* (guest) this blank's pad, for the blank frame+localDelay. A smaller delay drops a repeat of the last pad, never a change. */
static void arb_produce(const unsigned char *pad) {
    unsigned stamp,s,from=frame,c=confirmed();
    if(c>from)from=c; /* (catching up: the blanks up to c are decided already) */
    stamp=from+(unsigned)localDelay;
    if(propSeq-propAcked>=RING-64){stop_match("The host stopped taking this player's inputs. Match stopped.");return;}
    if(stamp<=propLastStamp) {
        if(!memcmp(pad,propLastPad,PAD)){arbAbsorbLocal++;return;}
        stamp=propLastStamp+1;
    }
    for(s=propLastStamp+1;s<stamp;s++){memcpy(ownPred[s%RING],propLastPad,PAD);ownPredStamp[s%RING]=s;}
    memcpy(ownPred[stamp%RING],pad,PAD);ownPredStamp[stamp%RING]=stamp;
    memcpy(propPadOf[propSeq%RING],pad,PAD);propStampOf[propSeq%RING]=stamp;propSeq++;
    propLastStamp=stamp;memcpy(propLastPad,pad,PAD);
    sim_local_input(role,stamp);sim_produced(role,frame,stamp,pad);
}
static void arb_guest_send(int force) {
    unsigned char b[64+ARB_WIN*(4+PAD)];unsigned first,n,i,k;Uint64 now=SDL_GetTicks();int p;
    if(!arb_guest() || phase!=4 || !begun || peers[0].fd==TN_BAD || !peers[0].hello)return;
    /* (v3: with nothing new, still a word every 50 ms: the host hears this guest even while it waits for the host) */
    if(!force && (now-arbLastSend<16 || (propAcked>=propSeq && now-arbLastSend<50)))return;
    first=propAcked;n=propSeq-first;if(n>ARB_WIN)n=ARB_WIN;
    put32(b,roundId);k=4;
    /* (what this copy has of the committed streams, the host's TN_FAST skips it: the least, then each one's distance from
       it; a larger distance is written smaller, an older acknowledgement, which only makes the host send more) */
    {unsigned lo=~0u;for(p=0;p<TN_PLAYERS;p++)if(have[p]<lo)lo=have[p];put32(b+k,lo);k+=4;
     for(p=0;p<TN_PLAYERS;p++){unsigned dd=have[p]-lo;b[k++]=(unsigned char)(dd>255?255:dd);}}
    b[k++]=(unsigned char)arbSlowMe; /* (0, or how far behind this phone that cannot keep up is) */
    put32(b+k,first);b[k+4]=(unsigned char)n;b[k+5]=(unsigned char)(first>0);k+=6;
    /* (each proposal: a byte, bit 7 the pad changed, bits 0-6 the stamp's distance from the previous one, 127: the stamp
       follows; then what differs. The previous one of the first: proposal first-1, which the host has (first is what it
       acknowledged); the very first proposal: its stamp and its pad whole) */
    for(i=0;i<n;i++) {
        unsigned st=propStampOf[(first+i)%RING];const unsigned char *pd=propPadOf[(first+i)%RING];
        if(!i && !first){put32(b+k,st);memcpy(b+k+4,pd,PAD);k+=4+PAD;continue;}
        {unsigned ps=propStampOf[(first+i-1)%RING],dd=st-ps;const unsigned char *pp=propPadOf[(first+i-1)%RING];int ch=memcmp(pd,pp,PAD)!=0;
         b[k++]=(unsigned char)((ch?128:0)|(dd>=1 && dd<127?dd:127));if(!(dd>=1 && dd<127)){put32(b+k,st);k+=4;}
         if(ch)k+=pad_put(b+k,pp,pd);}
    }
    dgram_send(&peers[0],TN_PROPOSE,b,k);arbLastSend=now;
}
/* (guest) every 30 blanks: the host's measure of how early this player's proposals come (slack, blanks before the
   deadline; < 0: late). Late: the delay goes up at once by what was missing (4 at most); early by 2+ for 2 s: down by one. */
static void arb_adapt(void) {
    static unsigned last=~0u;int s=arbSlackSeen;
    if(!arb_guest() || frame<90 || frame%30 || frame==last || frame<arbCool || s>=99999)return; /* (not the start's: the clocks are still being matched) */
    last=frame;
    if(s<0) {
        localDelay=SDL_min(localDelay+SDL_min(-s,4),arbMaxDelay);arbHighChecks=0;arbCool=frame+130;arbRaiseAt=frame;
        fprintf(stderr,"tagnet: input delay %d blanks at frame %u (slack %d)\n",localDelay,frame,s);
    } else if(s>=2 && localDelay>DELAY && frame>=arbRaiseAt+180) {
        if(++arbHighChecks>=2){arbHighChecks=0;localDelay--;arbCool=frame+60;fprintf(stderr,"tagnet: input delay %d blanks at frame %u (slack %d)\n",localDelay,frame,s);}
    } else arbHighChecks=0;
}
/* (guest) once a second: behind by more than the limit, no less than a second before, the committed inputs having
   come on (at least half a second's worth): this phone cannot keep up; else not */
static void arb_slow_guest(void) {
    static Uint64 at;static int prevB=-1;static unsigned prevC;
    Uint64 now=SDL_GetTicks();unsigned c=confirmed();int b=(int)c-(int)frame;
    if(!arb_guest() || phase!=4 || !begun)return;
    if(!at){at=now;prevB=b;prevC=c;return;}
    if(arbSlowMe && b>ARB_SLOW_LIMIT/2)arbSlowMe=b>255?255:b;
    if(now-at<1000)return;
    /* (once it has said so, it says so until it is back within half the limit: the host's slower blanks are what bring
       it back, and stopping them as soon as it gains would let it fall behind again) */
    if(arbSlowMe)arbSlowMe=b>ARB_SLOW_LIMIT/2?(b>255?255:b):0;
    /* (the inputs came at about the room's pace, 30 to 75 blanks in the second: more is a connection that came back and
       brought what it had missed at once, and this copy is catching up with it, not slow) */
    else arbSlowMe=(b>ARB_SLOW_LIMIT && prevB>ARB_SLOW_LIMIT && b>=prevB-2 && c>=prevC+30 && c<=prevC+75)?(b>255?255:b):0;
    if(arbSlowMe && arbSlowTold<20){arbSlowTold++;fprintf(stderr,"tagnet: this phone cannot keep up: %d blanks behind (a second ago %d)\n",b,prevB);}
    at=now;prevB=b;prevC=c;
}
/* (host) the furthest behind of the guests that say they cannot keep up, heard in the last 200 ms */
static void arb_slow_host(void) {
    int r,need=0,who=-1;Uint64 now=SDL_GetTicks();
    for(r=0;r<TN_PLAYERS;r++)if(r!=role && (input_mask()&(1u<<r)) && arbSlowOf[r] && now-arbLastIn[r]<200 && arbSlowOf[r]>need){need=arbSlowOf[r];who=r;}
    if(!need)return;
    need=SDL_clamp(2*(need-ARB_SLOW_LIMIT/2),2,33);
    gPortPaceShiftNs+=(unsigned)need*1000000u;arbSlowed++;
    if(arbSlowTold<20 && (arbSlowed==1 || frame%600==0)){arbSlowTold++;fprintf(stderr,"tagnet: player %d's phone cannot keep up: this blank %d ms later (%u blanks slowed)\n",who+1,need,arbSlowed);}
}
/* (v3, guest) the first input delay of a match from the round trip the connection measured: what the host's deadline
   (arbK) needs, the round trip in blanks less 2; 3 (DELAY) to 12. -1 round trip (not measured): DELAY, as before. */
static int arb_first_delay(void) {
    int rtt=-1,d;
    if(peers[0].fd!=TN_BAD && IS_LINK(peers[0].fd))rtt=TagLink_RttMs(LINK_SLOT(peers[0].fd));
    if(rtt<0 && peers[0].ping>0)rtt=peers[0].ping;
    if(rtt<0)return DELAY;
    d=(rtt*60+999)/1000-2;
    d=SDL_clamp(d,DELAY,SDL_min(arbMaxDelay,12));
    fprintf(stderr,"tagnet: first input delay %d blanks (round trip %d ms)\n",d,rtt);
    return d;
}
static void arb_commit(int r,unsigned at,const unsigned char *pad) {
    unsigned char c[PAD];memcpy(c,pad,PAD);
    input_take(r,at,c);memcpy(lastC[r],c,PAD);send_input(r,at,c);
}
/* (host) whether any guest's proposals came in the last 250 ms. All of them silent at once: the likely fault is this
   copy's own network, and deciding everyone's input from here would hand the host's stall to all the others. */
static int arb_heard_any(void) {
    int i;Uint64 now=SDL_GetTicks();
    for(i=0;i<PEERS;i++){Peer *q=&peers[i];int r=q->role;
        if(q->hello && r>=0 && r<TN_PLAYERS && r!=role && (input_mask()&(1u<<r)) && now-arbLastIn[r]<100)return 1;}
    return 0;
}
static void arb_commit_player(int r) {
    int deadline=(int)frame-arbK;unsigned guard=0;
    if(!host || !arb_on() || phase!=4 || !begun || r==role || r<0 || r>=TN_PLAYERS || !(input_mask()&(1u<<r)))return;
    while(guard++<4096) {
        unsigned F=have[r];
        if(!produces(r,F) || (disconnectedMask&(1u<<r)))return; /* (fill_departed's) */
        while(qNext[r]<qHave[r] && qStamp[r][qNext[r]%RING]<F && !memcmp(qPad[r][qNext[r]%RING],lastC[r],PAD)){qNext[r]++;arbStat[r][3]++;}
        if(qNext[r]<qHave[r]) {
            unsigned s=qStamp[r][qNext[r]%RING];
            if(s<=F) {
                arb_commit(r,F,qPad[r][qNext[r]%RING]);qNext[r]++;
                if(s<F){arbStat[r][1]++;arbStat[r][2]+=F-s;if(F-s>arbStat[r][6])arbStat[r][6]=F-s;}else arbStat[r][0]++;
                continue;
            }
            if(F>frame+(unsigned)arbMaxDelay+8)return; /* (never decided far ahead of this copy) */
            arb_commit(r,F,lastC[r]);arbStat[r][4]++;continue; /* (no proposal is for F: the next one is for a later blank) */
        }
        if((int)F<=deadline && arb_heard_any()){arb_commit(r,F,lastC[r]);arbStat[r][5]++;continue;}
        return;
    }
}
static void arb_recv_propose(Peer *q,const unsigned char *d,unsigned n) {
    int r=q->role,k;unsigned first,cnt,i,slot=(unsigned)(q-peers);
    if(!host || !arb_on() || phase!=4 || r<0 || r>=TN_PLAYERS || !(input_mask()&(1u<<r)) || n<8 || get32(d)!=roundId)return;
    unsigned at_,rel_;static unsigned st0_[ARB_WIN+1];static unsigned char pd0_[ARB_WIN+1][PAD];unsigned *st_=st0_+1;unsigned char (*pd_)[PAD]=pd0_+1;
    if(n<4+4+TN_PLAYERS+1+6)return;
    {unsigned lo=get32(d+4);for(k=0;k<TN_PLAYERS;k++){unsigned h=lo+d[8+k];if(h>fastAck[slot][k])fastAck[slot][k]=h;}}
    arbSlowOf[r]=d[8+TN_PLAYERS];
    at_=8+TN_PLAYERS+1;first=get32(d+at_);cnt=d[at_+4];rel_=d[at_+5];at_+=6;if(cnt>ARB_WIN)return;
    if(cnt && rel_) { /* (the proposal before the first: this host has it, or the datagram is of no use) */
        if(!first || qTag[r][(first-1)%RING]!=first)return;
        st0_[0]=qStamp[r][(first-1)%RING];memcpy(pd0_[0],qPad[r][(first-1)%RING],PAD);
    }
    for(i=0;i<cnt;i++) {
        if(!i && !rel_){if(at_+4+PAD>n)return;st_[0]=get32(d+at_);memcpy(pd_[0],d+at_+4,PAD);at_+=4+PAD;continue;}
        {unsigned h,dd;int u;if(at_>=n)return;h=d[at_++];dd=h&127;
         if(dd==127){if(at_+4>n)return;st_[i]=get32(d+at_);at_+=4;}else st_[i]=st_[(int)i-1]+dd;
         if(h&128){if((u=pad_get(d+at_,n-at_,pd_[(int)i-1],pd_[i]))<0)return;at_+=(unsigned)u;}else memcpy(pd_[i],pd_[(int)i-1],PAD);}
    }
    if(at_!=n)return;
    {int q2;if(!arb_heard_any())for(q2=0;q2<TN_PLAYERS;q2++)arbMute[q2]=frame+30;
     if(SDL_GetTicks()-arbLastIn[r]>=100)arbMute[r]=frame+30;}
    arbLastIn[r]=SDL_GetTicks();
    for(i=0;i<cnt;i++) {
        unsigned seq=first+i,stamp=st_[i];
        if(seq<qHave[r] || seq>=qNext[r]+RING-64 || qTag[r][seq%RING]==seq+1)continue;
        qTag[r][seq%RING]=seq+1;qStamp[r][seq%RING]=stamp;memcpy(qPad[r][seq%RING],pd_[i],PAD);
        {int slack=(int)stamp-arbDecided-1;if(slack<slackCur[r] && frame>=arbMute[r])slackCur[r]=slack;
         if(arb_dbg()){static unsigned h[TN_PLAYERS][12],c[TN_PLAYERS];h[r][SDL_clamp(slack+4,0,11)]++;if(++c[r]%600==0){int z;fprintf(stderr,"arbdbg host: player %d slack -4..7:",r+1);for(z=0;z<12;z++)fprintf(stderr," %u",h[r][z]);fprintf(stderr,"\n");memset(h[r],0,sizeof(h[r]));}}} /* (blanks to spare before the deadline; < 0: late) */
        sim_remote_input(r,stamp,frame);
    }
    while(qTag[r][qHave[r]%RING]==qHave[r]+1)qHave[r]++;
    arb_commit_player(r);
}
static void arb_commit_all(void);
static void arb_send_fast(void);
/* (v3, host) in the wait for inputs: what the blank decides (the deadline, a silent player let go after 10 s), and what
   was decided sent on at once; the datagram at most every 16 ms (the wait turns every 1 ms) */
static void arb_wait_commit(void) {
    static Uint64 lastFast;unsigned before=0,after=0;int r;
    for(r=0;r<TN_PLAYERS;r++)before+=have[r];
    arb_commit_all();
    if(phase!=4 || aborted)return;
    for(r=0;r<TN_PLAYERS;r++)after+=have[r];
    if(after!=before || SDL_GetTicks()-lastFast>=16){inputs_flush();arb_send_fast();lastFast=SDL_GetTicks();}
}
static void arb_commit_all(void) {
    int i,r;
    if(!host || !arb_on() || phase!=4 || !begun)return;
    arbDecided=(int)frame-arbK;
    if(frame/60!=slackWindow){slackWindow=frame/60;for(r=0;r<TN_PLAYERS;r++){slackPrev[r]=slackCur[r];slackCur[r]=99999;}}
    for(i=0;i<PEERS;i++) {
        Peer *q=&peers[i];r=q->role;
        if(!q->hello || r<0 || r>=TN_PLAYERS || r==role || !(input_mask()&(1u<<r)))continue;
        arb_commit_player(r);
        if(SDL_GetTicks()-arbLastIn[r]>10000 && produces(r,have[r]) && !(disconnectedMask&(1u<<r))) {
            fprintf(stderr,"tagnet: player %d sent no input for 10 s: let go\n",r+1);
            if(config.party)peer_lost(q,"Input from a player stopped arriving. Match stopped.");
            else stop_match("Input from a player stopped arriving. Match stopped.");
            return;
        }
    }
}
/* A TN_FAST carries at most FAST_MAX bytes (with dgram_send's 8, one TagLink datagram: TL_PIECE, 1100), and one player's
   entry at most FAST_ENTRY: a byte, the frame (2, or 6 far away), and ARB_FAST+1 pads as runs (a whole pad, then per
   frame a repeat byte and a pad's mask and changed bytes). Ten players whose every pad byte changed every frame needed
   1,150 bytes: written into a 1,100-byte buffer on the stack, and too long for the connection anyway (TagLink refuses
   more than TL_PIECE: the datagram was lost, every guest waiting for the ordered stream). The entries now go into as
   many datagrams as they need, each a whole TN_FAST with its own header: the guest takes each one by itself. */
enum { FAST_MAX=1100-8, FAST_ENTRY=1+6+PAD+ARB_FAST*(1+3+PAD) };
typedef char fast_entry_fits[20+FAST_ENTRY<=FAST_MAX?1:-1]; /* (one entry always fits an empty TN_FAST) */
static void arb_send_fast(void) {
    unsigned char b[FAST_MAX],entry[FAST_ENTRY];int i,p;
    if(!host || !arb_on() || phase!=4 || !begun)return;
    for(i=0;i<PEERS;i++) {
        Peer *q=&peers[i];int r=q->role,sent=0;unsigned k,from,t,np=0;
        if(!q->hello || r<0 || r>=TN_PLAYERS || q->catching)continue;
        put32(b,roundId);put32(b+4,frame);put32(b+8,qHave[r]);put32(b+12,(unsigned)SDL_min(slackCur[r],slackPrev[r]));
        k=20;
        for(p=0;p<TN_PLAYERS;p++)if(input_mask()&(1u<<p)) {
            unsigned e=0;
            from=have[p]>ARB_FAST?have[p]-ARB_FAST:0;if(fastAck[i][p]>from)from=fastAck[i][p];
            if(from>=have[p])continue;
            {unsigned char seq[ARB_FAST+1][PAD];unsigned cnt=have[p]-from,rel=from>0 && (fastAck[i][p]>=from || (fastAck[i][p]>0 && q->fastHi[p]>=from)); /* (sent before counts once this guest has acknowledged anything: at the start its first datagrams can come before it plays) */int dd=(int)(from-frame);
             for(t=0;t<cnt;t++)memcpy(seq[1+t],inputs[p][(from+t)%RING],PAD);
             entry[e++]=(unsigned char)(p|cnt<<4|rel<<7);
             if(dd>-32768 && dd<32768){entry[e]=(unsigned char)(dd&255);entry[e+1]=(unsigned char)((dd>>8)&255);e+=2;}
             else{entry[e]=0;entry[e+1]=0x80;put32(entry+e+2,from);e+=6;}
             if(rel){memcpy(seq[0],inputs[p][(from-1)%RING],PAD);e+=run_put(entry+e,(const unsigned char (*)[PAD])seq,cnt+1);}
             else{memcpy(entry+e,seq[1],PAD);e+=PAD;e+=run_put(entry+e,(const unsigned char (*)[PAD])(seq+1),cnt);}
             if(have[p]>q->fastHi[p])q->fastHi[p]=have[p];}
            if(k+e>FAST_MAX){put32(b+16,np);dgram_send(q,TN_FAST,b,k);sent=1;k=20;np=0;} /* (full: this one goes, the next begins) */
            memcpy(b+k,entry,e);k+=e;
            np++;
        }
        if(np || !sent){put32(b+16,np);dgram_send(q,TN_FAST,b,k);}
    }
}
static void arb_recv_fast(const unsigned char *d,unsigned n) {
    unsigned k=20,np,j;
    if(host || !arb_on() || phase!=4 || n<20 || get32(d)!=roundId)return;
    {unsigned a=get32(d+8);if(a>propAcked && a<=propSeq)propAcked=a;}
    arbSlackSeen=(int)get32(d+12);
    if(arb_dbg()){static long sum,cnt;static int mx=-999,mn=999;int df=(int)get32(d+4)-(int)frame;sum+=df;cnt++;if(df>mx)mx=df;if(df<mn)mn=df;
        if(cnt%300==0){fprintf(stderr,"arbdbg guest: host frame - mine at TN_FAST: avg %.2f min %d max %d (adv16 %d, ping %d)\n",(double)sum/cnt,mn,mx,peers[0].adv16,peers[0].ping);sum=cnt=0;mx=-999;mn=999;}}
    np=get32(d+16);
    for(j=0;j<np;j++) {
        unsigned p,from,cnt,t,rel,hf=get32(d+4),raw;int u,has=1;unsigned char seq[ARB_FAST+1][PAD];
        if(k+3>n)return;
        p=d[k]&15;cnt=(d[k]>>4)&7;rel=d[k]>>7;raw=d[k+1]|(unsigned)d[k+2]<<8;k+=3;
        if(raw==0x8000){if(k+4>n)return;from=get32(d+k);k+=4;}else from=hf+(unsigned)(int)(short)raw;
        if(p>=TN_PLAYERS || !(input_mask()&(1u<<p)) || !cnt || cnt>ARB_FAST)return;
        if(rel) {
            has=from>0 && inputStamp[p][(from-1)%RING]==from-1;
            memcpy(seq[0],has?inputs[p][(from-1)%RING]:idle,PAD);
            if((u=run_get(d+k,n-k,seq,cnt+1))<0)return; /* (decoded even when this copy lacks frame from-1: the next block starts after it) */
        } else {
            if(k+PAD>n)return;
            memcpy(seq[1],d+k,PAD);k+=PAD;
            if((u=run_get(d+k,n-k,seq+1,cnt))<0)return;
        }
        k+=(unsigned)u;
        if(!has)continue; /* (this copy lacks the frame before: as if lost, the stream brings these) */
        for(t=0;t<cnt;t++) {
            if((int)p!=role && inputStamp[p][(from+t)%RING]!=from+t)sim_remote_input((int)p,from+t,frame);
            input_take((int)p,from+t,seq[1+t]);
        }
    }
}
/* (guest) what this copy plays for its own input at `frame`: the committed one, else its own proposal for that blank */
static void arb_fill_used(void) {
    const unsigned char *p;
    if(!arb_guest())return;
    if(frame<have[role] && inputStamp[role][frame%RING]==frame)p=inputs[role][frame%RING];
    else if(ownPredStamp[frame%RING]==frame)p=ownPred[frame%RING];
    else p=inputs[role][(have[role]-1)%RING];
    memcpy(used[role][frame%RING],p,PAD);
}
/* (host, the match's end) a guest whose last proposals never came: its last input, after 300 ms */
static void arb_finish_fill(Uint64 since) {
    int r;
    if(!host || !arb_on())return;
    arb_commit_all();
    if(SDL_GetTicks()-since<300)return;
    for(r=0;r<TN_PLAYERS;r++)if(r!=role && (input_mask()&(1u<<r)))
        while(have[r]<frame && produces(r,have[r]) && !(disconnectedMask&(1u<<r))){arb_commit(r,have[r],lastC[r]);arbStat[r][5]++;}
}
static void sim_final_range(unsigned a,unsigned b) {(void)a;(void)b;}
void TagNet_Tick(unsigned blank) {
    /* Native room pages render game frames too. They must never advance the
       previous match's input stream while the next roster is being loaded. */
    if(nativeMenu)return;
    unsigned t,limit;int p;Uint64 since;
    if(phase==5 || aborted){gPortResim=0;return;}
    if(!TagNet_Active())return;
    if(!loaded || !go){commands();pump();publish();Gs_HoldFrame();return;}
    if(!begun){begun=1;baseBlank=blank;checked=0;
        /* (the rollback saves of the match before are of no use now: gs/state.c Port_RollForget) */
        {extern void Port_RollForget(void);Port_RollForget();}}
    frame=blank-baseBlank;
    if(resim && frame>=live)resim=0;
    if(frame%30==0){auditing=1;digest[frame%RING]=Port_NetDigest();digestStamp[frame%RING]=frame;auditing=0;}
    randLog[frame%RL_FRAMES].frame=~0u; /* (this blank is run now, again after a rollback: its draws start over) */
    if(!resim) {
        unsigned char pad[PAD];practice_ui_input();pace_measure();commands();pump();
        if(host && TagNet_IsPractice() && getenv("BT3_TAG_PARTY_FLOW") && frame==600 && test_practice_round())end_practice(atoi(getenv("BT3_TAG_PARTY_FLOW")));
        if(host && TagNet_IsPractice() && (TagNet_TestCase()==10 || TagNet_TestCase()==12) && frame==600)practice_event(1,1,1);
        if(host && TagNet_IsPractice() && getenv("BT3_TAG_TEST_KICK") && frame==600)TagNet_Kick(1);
        /* Keep a departed guest's immutable input stream neutral until the
           agreed practice transition. Changing masks mid-frame would desync. */
        if(host && config.party)for(p=1;p<TL_MEMBERS;p++) {
            while((input_mask()&(1u<<p)) && have[p]<=frame+DELAY && (!produces(p,have[p]) || (disconnectedMask&(1u<<p)))){unsigned at=have[p];input_take(p,at,idle);send_input(p,at,idle);}
        }
        adapt_delay();arb_adapt();arb_slow_guest();
        if(role<TN_PLAYERS && local_produces(frame+localDelay) && (arb_guest()?frame!=arbLastProdFrame:frame+localDelay>=have[role])) {
            memcpy(pad,idle,PAD);Port_PadRead(0,pad);
            if(config.party && !config.practice && !(player_mask()&(1u<<role)))memcpy(pad,idle,PAD);
            if(TagNet_IsPractice()) {
                if(host || practiceMenu)memcpy(pad,idle,PAD);
                /* Start belongs to the local practice overlay, never the
                   shared battle pause state or another guest's controller. */
                pad[0]|=8;
            }
            if(getenv("BT3_TAG_TEST_INPUT")) {
                /* A changing input stream for the local socket/rollback harness. */
                pad[6]=(unsigned char)((role+1)*10+(frame/17)%2);
                if(!TagNet_TestCase()) {
                    if((frame/45)%2)pad[4]=(unsigned char)(role?200:55);
                    if(frame%90<10)pad[1]&=~128;
                }
            }
            if(TagNet_TestCase()==8 && role==popcount(player_mask())-1) {
                /* Actual remote pad inputs exercise open/cancel, then the
                   pause menu's Return to room confirmation. */
                static const unsigned at[]={2000,2060,2120,2180,2220,2260,2300,2340};
                static const unsigned key[]={8,0x1000,8,0x40,0x40,0x4000,0x10,0x4000};
                unsigned k;for(k=0;k<sizeof(at)/sizeof(*at);k++)if(frame>=at[k] && frame<at[k]+4) {
                    pad[0]&=~key[k];pad[1]&=~(key[k]>>8);
                }
            }
            if(TagNet_TestCase()==10 && role==1 && frame>=850 && frame<1700 && frame%150<4)pad[1]&=~0x40;
            if(TagNet_TestCase()==10 && role==1 && frame>=800 && frame<804)pad[0]&=~0x20;
            if(TagNet_TestCase()==12 && role==1 && frame>=800 && frame<804)pad[1]&=~0x10;
            if(arb_guest()){arbLastProdFrame=frame;arb_produce(pad);arb_guest_send(1);}
            else {sim_local_input(role,frame+localDelay);sim_produced(role,frame,frame+localDelay,pad);
            input_take(role,frame+localDelay,pad);}
        }
        if(role<TN_PLAYERS && local_produces(frame+localDelay) && !arb_guest()) {
            unsigned lag=getenv("BT3_TAG_TEST_LAG")?6:0;
            if(config.party && config.practice && nextSend<inputStart[role])nextSend=inputStart[role];
            while(nextSend<have[role] && frame+localDelay>=nextSend+lag) {
                send_input(role,nextSend,inputs[role][nextSend%RING]);nextSend++;
            }
        }
        if(host && arb_on()){arb_commit_all();inputs_flush();arb_send_fast();}
        since=SDL_GetTicks();
        {
            /* (the time spent here is the other players', not this game's: counted where gs_core.c's "slow: frame" line
               reads "waiting for the other player", which counted only the 1v1's waits and showed Tag Team's as 0) */
            extern uint64_t gPortNetWaitNs;
            Uint64 waitFrom=SDL_GetTicksNS();
            int blocker=-1;unsigned blockerHad=0; /* (v3: who held the match: the one furthest behind when the wait began) */
            {unsigned m0=input_mask(),lo0=~0u;int q0;for(q0=0;q0<TN_PLAYERS;q0++)if((m0&(1u<<q0)) && have[q0]<lo0){lo0=have[q0];blocker=q0;}blockerHad=lo0;}
            while(phase!=5 && !aborted && frame>=confirmed()+((role==TN_OBSERVER || (lateJoining && !local_produces(frame)))?0:ROLLBACK)) {
                pump();commands();fill_departed();
                if(host && arb_on())arb_wait_commit(); /* (v3: the deadline goes on during this wait too) */
                if(SDL_GetTicks()-since>10000){if(drop_stalled()){since=SDL_GetTicks();continue;}stop_match("Input from a player stopped arriving. Match stopped.");}
                wait_say(since,"Waiting for the other player...");
                Gs_HoldFrame();wait_net_idle(3);
            }
            {
                Uint64 took=SDL_GetTicksNS()-waitFrom;
                {unsigned m_=input_mask(),lo_=~0u;int w_=-1,q_;for(q_=0;q_<TN_PLAYERS;q_++)if((m_&(1u<<q_)) && have[q_]<lo_){lo_=have[q_];w_=q_;}if(took>0)sim_wait_cause(w_,took);}
                static unsigned told;
                gPortNetWaitNs+=took;tagWaitNs+=took;
                if(took>=2000000ull) { /* (who held the match: the player whose inputs are furthest behind) */
                    int still=blocker>=0 && (input_mask()&(1u<<blocker)) && !(disconnectedMask&(1u<<blocker));
                    if(took>=100000000ull && told<300){told++;fprintf(stderr,"tagnet: waited %u ms at frame %u for player %d's inputs (they had %u)%s\n",(unsigned)(took/1000000ull),frame,blocker+1,blockerHad,still?"":" (let go during the wait: not charged)");}
                    if(role!=TN_OBSERVER && still && !(host && arb_on()))hold_add(blocker,(unsigned)(took/1000000ull));
                }
            }
        }
        wait_over();
        if(phase==5 || aborted)return;
        /* The blank a rollback was found at is taken again once the re-run reaches it (resim ends at `live`): its clock
           step, its TN_CLOCK and its log line were counted twice (a 2026-11-09 log: "kept in step ... 662" and "663" at
           the same frame). Once a blank now. */
        static unsigned clockFrame=~0u;
        if(role<TN_PLAYERS && !config.practice && frame!=clockFrame) {
            int i2,most=-1000;clockFrame=frame;
            if(frame%10==0) {
                unsigned char b[8];put32(b,frame);put32(b+4,roundId);
                if(host)broadcast(TN_CLOCK,b,8,NULL);else if(peers[0].hello)send_packet(&peers[0],TN_CLOCK,b,8);
            }
            /* (ahead of the furthest-behind player by a blank and a half or more: this blank comes 1 ms later) */
            for(i2=0;i2<PEERS;i2++)if(peers[i2].hello && peers[i2].role<TN_PLAYERS && peers[i2].adv16>most)most=peers[i2].adv16;
            if(most>=24 && !getenv("BT3_TAG_NOBALANCE") && !(host && arb_on() && frame>=600)){gPortPaceShiftNs+=1000000u;clockSlowed++;}
            else if(host && arb_on() && frame>=600)arb_slow_host();
        }
        {static unsigned toldFrame=~0u;
         if(frame%600==0 && clockSlowed && frame && frame!=toldFrame){toldFrame=frame;fprintf(stderr,"tagnet: kept in step with the others: %u blanks slowed by 1 ms\n",clockSlowed);}}
        limit=confirmed();if(limit>frame)limit=frame;
        record_history(limit);
        if(lateJoining && frame>=replayReported+64) {
            unsigned char b[8];put32(b,roundId);put32(b+4,frame);send_packet(&peers[0],TN_REPLAY_PROGRESS,b,8);replayReported=frame;
        }
        if(role<TN_PLAYERS) {
            for(t=checked;t<limit && inputs_match(t);t++){}
            sim_final_range(checked,t);checked=t;
            if(t<limit){live=frame;resim=1;gPortResim=1;SDL_LockSpinlock(&uiLock);status.rollbacks++;SDL_UnlockSpinlock(&uiLock);{int q_;for(q_=0;q_<TN_PLAYERS;q_++)if((input_mask()&(1u<<q_)) && usedStamp[t%RING]==t && memcmp(used[q_][t%RING],inputs[q_][t%RING],PAD))sim_rb_cause(q_);}Port_RollBack((int)(frame-t));}
        } else {sim_final_range(checked,limit);checked=limit;}
        for(t=sentDigest;t<checked;t++)if(t%30==0 && digestStamp[t%RING]==t && (host || role<TN_PLAYERS)) {
            unsigned char b[16];uint64_t h=digest[t%RING];
            put32(b,t);put32(b+4,(unsigned)(h>>32));put32(b+8,(unsigned)h);put32(b+12,roundId);
            if(host)broadcast(TN_DIGEST,b,16,NULL);else send_packet(&peers[0],TN_DIGEST,b,16);
        }
        check_digests(checked);sentDigest=checked;
        if(phase==5 || aborted)return;
        if(frame%600==0)fprintf(stderr,"tagnet: frame %u, confirmed %u, players %d, rewinds %u, speed %d%%\n",frame,confirmed(),popcount(player_mask()),status.rollbacks,TagNet_SpeedMilli()/10);
        pump();publish();
    }
    if(role<TN_PLAYERS) {
        if(Port_RollSave()!=0)frame=blank-baseBlank;
        for(p=0;p<TN_PLAYERS;p++)if((input_mask()&(1u<<p)) && p!=role) {
            t=frame<have[p]?frame:have[p]-1;
            memcpy(used[p][frame%RING],inputs[p][t%RING],PAD);
        }
        arb_fill_used();
        usedStamp[frame%RING]=frame;
    }
    gPortResim=TagNet_Resim();
}
/* Do not free battle resources until every producer confirms the result. */
void TagNet_Finished(void) {
    Uint64 since=SDL_GetTicks();unsigned t;int i;
    unsigned char packet[4];put32(packet,roundId);
    if(!TagNet_Active() || aborted)return;
    if(arb_guest())arb_guest_send(1);
    else if(role<TN_PLAYERS && local_produces(frame))while(nextSend<have[role]){send_input(role,nextSend,inputs[role][nextSend%RING]);nextSend++;}
    while(phase!=5 && !aborted && confirmed()<frame) {
        commands();pump();arb_finish_fill(since);wait_say(since,"Waiting for the other player...");Gs_HoldFrame();wait_net_idle(3);
        if(SDL_GetTicks()-since>10000)stop_match("A player disconnected before the result was confirmed.");
    }
    wait_over();
    if(phase==5 || aborted)return;
    record_history(confirmed());
    if(role<TN_PLAYERS)for(t=checked;t<frame;t++)if(!inputs_match(t)) {
        live=frame;resim=1;gPortResim=1;Port_RollBack((int)(frame-t+1));
    }
    if(!host)send_packet(&peers[0],TN_FINISHED,packet,4);
    since=SDL_GetTicks();
    while(phase!=5 && !aborted && !returned) {
        commands();pump();
        if(host) {
            int complete=1;
            for(i=0;i<PEERS;i++)if(peers[i].hello && (!config.party || peers[i].loaded) && !peers[i].finished) {
                if(peers[i].role==TN_OBSERVER && SDL_GetTicks()-since>10000)close_peer(&peers[i]);
                else complete=0;
            }
            if(complete){returned=1;broadcast(TN_ROOM,packet,4,NULL);}
        }
        if(SDL_GetTicks()-since>120000)stop_match("A player did not return from the match.");
        wait_say(since,"Waiting for the other player...");
        Gs_HoldFrame();wait_net_idle(6);
    }
    wait_over();
    if(aborted)return;
    finish_room();
}
static void finish_room(void) {
    int i;
    if(phase!=5){phase=2;memset(ready,0,sizeof(ready));
        if(host && config.party) {
            TagNetConfig c=config;
            if(!c.practice && c.mode==TL_TOURNAMENT && tournament.active==1 && battleWinner>=0) {
                TlTournament_Advance(&tournament,battleWinner);tournament_match();
                say(tournament.active==2?"Tournament complete!":"Round complete. The next match is ready.");pump();publish();return;
            }
            if(c.practice && chosenMode>=0) {
                c.practice=0;c.mode=chosenMode;c.size[0]=c.size[1]=5;
                c.preset=chosenPreset;memset(&tournament,0,sizeof(tournament));
                c.stage=2;c.music=24;c.time=c.mode==TL_TRAINING || c.mode==TL_GAUNTLET || c.mode==TL_TOURNAMENT?0:3;
                for(i=0;i<10;i++){c.owner[i]=-1;c.chara[i]=0;c.costume[i]=0;memset(c.items[i],0,sizeof(c.items[i]));}
                c.owner[0]=0;partyRoom.phase=TL_READY_CHECK;
                if(c.mode==TL_GAUNTLET) {
                    extern void TagChallenge_Choose(int);
                    extern int TagChallenge_Capacity(void),TagChallenge_FirstCount(void),TagChallenge_FirstFighter(int,int);
                    TagChallenge_Choose(c.preset);c.size[1]=TagChallenge_Capacity();
                    for(i=0;i<c.size[1];i++){int k=c.size[0]+i,j=i%TagChallenge_FirstCount();c.chara[k]=TagChallenge_FirstFighter(j,0);c.costume[k]=TagChallenge_FirstFighter(j,1);}
                }
            } else if(!c.practice && !tournament.active) {
                partyRoom.phase=TL_RETURNING; /* the screen after the match: the host chooses rematch, team setup or game modes */
            } else {c.practice=1;partyRoom.phase=TL_WAITING;memset(&tournament,0,sizeof(tournament));}
            c.lobby=partyRoom;for(i=0;i<10;i++)c.lobby.draft.team[i]=i<c.size[0]?0:1;
            if(!TagNet_TestCase())for(i=0;i<TN_OPTIONS;i++)c.options[i]=Port_TagOption(i);
            apply_edit(&c);
        }
        say(config.party?(config.practice?"Back in the lobby. Returning to practice.":config.lobby.phase==TL_RETURNING?"Match over. The host chooses what comes next.":"Choose teams. Press Start to take a place."):"Back in the room. Change fighters or ready up for another match.");pump();publish();}
}
void TagNet_Input(int player,unsigned char *data) {
    const unsigned char *p=idle;
    if(phase==4 && begun && player>=0 && player<TN_PLAYERS && (input_mask()&(1u<<player))) {
        if(role<TN_PLAYERS && (player!=role || arb_guest())) { if(usedStamp[frame%RING]==frame)p=used[player][frame%RING]; }
        else if(inputStamp[player][frame%RING]==frame)p=inputs[player][frame%RING];
    }
    memcpy(data,p,PAD);
}

/* Camera state is local presentation, never sent as an input or saved by rollback. */
int TagNet_FreeCamera(float *p,float *r) {
    static float pos[4],rot[4];static int initialized;unsigned char pad[PAD];int on;
    on=TagNet_Observer();SDL_LockSpinlock(&uiLock);on=on&&freeCam;SDL_UnlockSpinlock(&uiLock);
    if(TagNet_Observer() && getenv("BT3_TAG_NET_WATCH_TEST"))on=(frame/120)%2;
    if(!on){initialized=0;return 0;}
    if(!initialized){memcpy(pos,p,16);memcpy(rot,r,16);initialized=1;}
    memcpy(pad,idle,PAD);Port_PadRead(0,pad);
    if(getenv("BT3_TAG_NET_WATCH_TEST")){pad[4]=180;pad[2]=145;}
    {float x=(pad[4]-128)/128.0f,z=(pad[5]-128)/128.0f;extern float sinf(float),cosf(float);
     rot[1]+=(pad[2]-128)*0.0003f;rot[0]+=(pad[3]-128)*0.0003f;
     pos[0]+=(x*cosf(rot[1])+z*sinf(rot[1]))*2;pos[2]+=(z*cosf(rot[1])-x*sinf(rot[1]))*2;
     if(!(pad[1]&4))pos[1]-=2;if(!(pad[1]&8))pos[1]+=2;}
    memcpy(p,pos,16);memcpy(r,rot,16);return 1;
}

/* In the log when it changes (btl_cam.c TagOnline_BeginDraw): whose fighter this copy's camera shows. Guests once saw
   the host's fighter instead of their own; this says which seat, owner and shared scene decided it. */
void TagNet_CameraNote(int r,int own,int shown,int shared,int seat,int single,int priority) {
    static int last[5]={-99,-99,-99,-99,-99},lines;
    int observer=TagNet_Observer();
    if(r==last[0] && own==last[1] && shown==last[2] && shared==last[3] && observer==last[4])return;
    if(++lines>300)return; /* (shared scenes come and go with every special: enough to see the pattern) */
    last[0]=r;last[1]=own;last[2]=shown;last[3]=shared;last[4]=observer;
    fprintf(stderr,"tagnet: camera at frame %u: role %d, own fighter %d, shown %d%s%s (view seat %d, single view %d, priority view %d)\n",
        frame,r,own,shown,shared?", a shared scene":"",observer?", watching":"",seat,single,priority);
}

/* btl_cam.c: drawing this blank changed the battle's checked state (it must not: each copy draws its own camera).
   Said with the fighters' checked values (TagOnline_Digest's audit lines), the first times only. */
void TagNet_DrawChanged(unsigned long long before,unsigned long long after) {
    static int told;
    if(told>=5)return;
    told++;
    fprintf(stderr,"tagnet: DRAWING CHANGED THE BATTLE at frame %u (resim %d): %016llx -> %016llx\n",frame,resim,before,after);
}

/* The online room for the screens: its code ("" none yet) and what it is doing. */
void TagNet_OnlineInfo(unsigned codeOut,unsigned lineOut,int size) {
    char *code=(char *)(uintptr_t)codeOut,*line=(char *)(uintptr_t)lineOut;
    TagLink_Status(line,size,code,size);
    if(!TagLink_Active())code[0]=0;
    { static char shown[200]; char now[200]; /* (in the log when it changes: what the screens were given) */
      snprintf(now,sizeof(now),"code \"%s\", line \"%s\"",code,line);
      if(strcmp(now,shown)){snprintf(shown,sizeof(shown),"%s",now);fprintf(stderr,"tagnet: online info for the screens: %s\n",now);} }
}

/* (guest, the arbitrated match) committed inputs for more than the rollback window beyond this copy (after a stall
   of its own, or a phone a little slower than the host's): its blanks run without picture, sound or waiting for the
   screen (TagNet_Resim: as a re-run) until it is back */
int TagNet_CatchUp(void) {
    if(!arb_guest() || phase!=4 || !begun || resim)return 0;
    if(frame+ROLLBACK<confirmed())return 1;
    return 0;
}

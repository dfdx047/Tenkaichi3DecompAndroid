#ifndef BT4_MATCH_SUPABASE_H
#define BT4_MATCH_SUPABASE_H
#include <stdint.h>
#include "net_match.h"
#ifdef __cplusplus
extern "C" {
#endif
typedef struct Bt4DiscoveryStatus {
    int state,role,lobby,peerCount,watchCount,watchGen;
    char code[8],error[256],peerName[20],peerAddr[MATCH_ADDRS][64],watchAddr[MATCH_WATCH_ADDRS][64];
} Bt4DiscoveryStatus;
typedef struct Bt4RoomTurn {
    char server[272], username[129], password[129];
} Bt4RoomTurn;
#define BT4_PUBLIC_ROOM_LIMIT 40
typedef struct Bt4PublicRoom {
    char code[7], name[20];
    int kind, occupancy, capacity;
} Bt4PublicRoom;
typedef struct Bt4PublicDirectory {
    int state, count;
    Bt4PublicRoom rooms[BT4_PUBLIC_ROOM_LIMIT];
} Bt4PublicDirectory;
void Bt4Discovery_CreatePrivacy(int listed,int tournament);
void Bt4Discovery_Directory(int protocol,uint64_t content,uint64_t tagContent,Bt4PublicDirectory *out);
void Port_LobbyDirectory(Bt4PublicDirectory *out);
int Bt4Discovery_Begin(unsigned generation,int role,int protocol,uint64_t content,const char *name,const char *code,const char *addresses_json,const char *queue);
int Bt4Discovery_Poll(unsigned generation,Bt4DiscoveryStatus *out);
int Bt4Discovery_TakeTurn(unsigned generation,Bt4RoomTurn *out);
void Bt4Discovery_TurnReady(unsigned generation,const char *address);
void Bt4Discovery_End(unsigned generation);
int Bt4Discovery_Counts(int protocol,uint64_t content,int counts[5]);
int Port_OnlinePresence(int active); /* -1 until an authenticated aggregate is received */
int Bt4Discovery_TagCounts(uint64_t content,int counts[3]);
typedef struct Bt4RankedEntry {char name[64];int rating,wins,losses,dragonBalls;} Bt4RankedEntry;
typedef struct Bt4RankedView {
    int state,rating,wins,losses,count,page,pages; /* 0 loading, 1 prepared, -1 unavailable */
    int topState;
    char season[40],updated[40];
    Bt4RankedEntry top[5];
    int streakScoring,streakWins,streakPoints,rankedV2;
    int monthlyReset,dragonBalls,collectionPosition;
    char nextReset[40];
    int forfeitPenalty; /* server-advertised policy; zero for older/default routes */
} Bt4RankedView;
void Port_RankedRefresh(int refreshStatus);
void Port_RankedView(Bt4RankedView *out);
int Port_RankedTopTen(Bt4RankedEntry out[10]);
void Port_RankedPage(int direction);
void Port_RankedTopFighter(int fighter);
int Port_RankedMasteryAvailable(void);
int Port_RankedMasteryRating(int fighter);
void Port_RankedSetFighter(int fighter);
int Port_RankedQueuedPicks(int picks[2]);
void Port_RankedSearch(int selected);
int Port_RankedTakePerformanceCancel(void);
void Port_RankedSearchFilter(int points,int localRegion);
int Port_RankedActive(void);
int Port_RankedRivalPoints(const char *name);
unsigned Port_RankedRockSeed(void);
void Port_RankedObserveRock(int state,unsigned event,unsigned tick,unsigned confirmed);
void Port_OnlineDuelObserve(int state,int bits,unsigned tick,unsigned confirmed,int resim,unsigned seed,const char *nameA,const char *nameB);
struct TtRoom;
void Port_OnlineTagObserve(const struct TtRoom *room,const char *descriptor,int state,int bits);
void Port_RankedObserve(int battleState,int outcomeBits,unsigned tick,unsigned confirmed,int resimulating,int localConcession);
int Port_RankedResult(int *rating,int *delta); /* 2 applied, 3 held for review */
void Port_RankedDisconnected(int peerGone);
int Port_RankedTakeSettlement(int *rating,int *delta); /* 0 none, 1 applied, 2 held */
enum {
    BT4_NICKNAME_BANNED = 100,
    BT4_NICKNAME_LOADING = 0, BT4_NICKNAME_READY, BT4_NICKNAME_REQUIRED, BT4_NICKNAME_DISABLED,
    BT4_NICKNAME_SAVING, BT4_NICKNAME_TAKEN, BT4_NICKNAME_INVALID, BT4_NICKNAME_UNAVAILABLE,
    BT4_NICKNAME_OPTIONAL, BT4_NICKNAME_WRONG_CODE /* (Android: a recovery that the service refused, bt4_profile.c) */
};
void Port_OnlineNicknameBegin(void);
void Port_OnlineBanReason(char *out,unsigned size);
int Port_OnlineNicknameView(char name[20]);
int Port_OnlineNicknameSubmit(const char *name);
#ifdef __cplusplus
}
#endif
#endif

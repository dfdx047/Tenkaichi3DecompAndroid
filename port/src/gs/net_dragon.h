/* Dragon Net: online play between Dragon Rage (Android) and DBT-NX (Switch) on a service of their own (port/dragonnet),
 * apart from the PC port's. Ranked uses the signed Amistoso service; Dragon Net still provides presence. Online against
 * the PC goes on through the PC port's own service (mode 1). See net_dragon.c. */
#ifndef NET_DRAGON_H
#define NET_DRAGON_H
#include <stddef.h>
#ifdef __cplusplus
extern "C" {
#endif

/* The simulation version: raised only when something that decides a fight changes (not with every release of the PC
   port). Games meet only with the same netcode version AND the same simulation: the service is told
   NET_VERSION * 1000 + DRNET_SIM (5001 with the PC port's netcode 5). DBT-NX uses the same number. */
#define DRNET_SIM 1
#ifdef DRAGONRAGE_BTBR
/* Isolated protocol version for DBS: Budokai Tenkaichi BR (Beta 5): never meets BT3 (6 / 6001) or BT4 (140001). */
#define BTBR_NET_VERSION 6055
#endif
/* The service, the official one for Android and Switch (the Tenkaichi3DecompAndroidOnline fork's Worker, running
   port/dragonnet: it takes several versions and keeps them apart). Another one: dragonnet_url.txt in the game folder,
   one line "https://...". */
#define MATCH_LIMIT_TEXT "Server busy (daily limit), try again later." /* the lobby's error then (ui_dragonnet.inc words it) */
/* A room code the service does not know: rooms of Dragon Net and of the PC port's service are apart, so a code made in
   the other mode is never found (net_match.c says it; ui_dragonnet.inc and menu/port_tbo.c translate it). */
#define MATCH_NOROOM_DN "There is no room with that code on Dragon Net. Check the code (it lasts ten minutes). A room made in PC mode does not show here: both players need the same service."
#define MATCH_NOROOM_PC "There is no room with that code on the PC service. Check the code (it lasts ten minutes). A room made on Dragon Net does not show here: both players need the same service."
int Match_ServiceLimited(void); /* a service answered HTTP 429 a moment ago: nothing is asked for now (net_match.c) */
#define DRNET_URL_DEFAULT "https://mitigo-rooms.minetivacraft.workers.dev"

int DrNet_Mode(void);          /* 0 Dragon Net (Android + Switch), 1 against PC (the PC port's service); setting "net_mode" */
void DrNet_SetMode(int mode);
void DrNet_UseMode(int mode);  /* the same for a page's length (CrossPlay), not saved */
int DrNet_WireVersion(int netVersion); /* what the service is told as `v` in this mode */
int DrNet_ServiceVersion(void);         /* the `v` of Dragon Net's own requests (Ranked, its capabilities, chat, presence) */
#define DRNET_CHAT 0 /* chat geral desligado */
const char *DrNet_UrlB(void);       /* dragonnet_url_b.txt ("" se nao existe) */
const char *DrNet_ActiveUrl(void);  /* A, ou B se o A falhou hoje */
void DrNet_NoteResult(const char *base, int ok);
int DrRanked_Active(void);
const char *DrNet_Url(void);   /* Dragon Net's service */

/* Players online (Dragon Net only): on while the online screen is open. -1 not known yet, -2 the service did not answer. */
void DrNet_PresenceActive(int on);
int DrNet_Online(void);

/* Messages for the window (it words them in the player's language). */
enum {
    DRMSG_NONE, DRMSG_SEARCHING, DRMSG_SEARCHING_LEVEL, DRMSG_FOUND, DRMSG_CONFIRMED, DRMSG_ENDED_NO_POINTS, DRMSG_WAIT_RIVAL,
    DRMSG_DISPUTED, DRMSG_VOID, DRMSG_NO_ANSWER, DRMSG_REGISTER_FAILED, DRMSG_PROFILE_FAILED, DRMSG_ROOM_FAILED,
    DRMSG_FINISH_FIRST, DRMSG_VERSION, DRMSG_UPDATED, DRMSG_BUSY, DRMSG_LIMIT, DRMSG_BACKGROUND_TIMEOUT,
    DRMSG_NO_CONNECTION, DRMSG_NO_RIVAL, DRMSG_CANCELLED, DRMSG_HOST_NO_ROOM
};

typedef struct DrRanked {
    int state;          /* 0 idle, 1 asking, 2 waiting for a rival, 3 rival found (paired), -1 a problem (msg) */
    int flow;            /* 2: the service negotiated the lifecycle (flow:2) with the rival */
    int searching, role, mode; /* role 1 host, 2 the one who joins; mode 0 single, 1 team */
    int code_poll_count;
    int code_change_count;
    int server_code_burned;
    int room_kept_old;
    int cancel_pending;
    int cancel_unconfirmed;
    int profile;        /* 0 not loaded, 1 loaded */
    int rating, wins, losses, draws, position;
    char rank[20], peer[20], code[8], server_code[8], match[33];
    char room_published_code[8], room_published_match[33], room_response_code[8];
    char queue_match[5]; /* short match ID last returned by ranked/queue */
    int queue_same_previous;
    int msg;            /* DRMSG_* */
    int http_status;
    char error_field[48];
    int route_http[4]; /* queue, match, room, lifecycle */
    char route_error[4][48];
    int board;          /* 0 not asked, 1 asking, 2 there, -1 failed */
    int boardCount;
    char boardName[10][20];
    int boardRating[10];
} DrRanked;

enum { DR_SERIES_PENDING, DR_SERIES_CONTINUE, DR_SERIES_TEAM, DR_SERIES_OVER };
typedef struct DrRankedPlayerResult {
    char name[20], flag[4], rank[20];
    int elo, wins, losses, delta, before, after;
} DrRankedPlayerResult;
typedef struct DrRankedFightResult { unsigned round; int score; char digest[9]; } DrRankedFightResult;
typedef struct DrRankedSeries {
    unsigned gap, round;
    int my_wins, their_wins, played, my_choice, their_choice, remaining, decision, answered;
    DrRankedPlayerResult me, rival;
    DrRankedFightResult fights[3];
} DrRankedSeries;
void DrRanked_SeriesChoice(unsigned gap, int choice); /* 1 continue, 2 team, 3 forfeit */
void DrRanked_SeriesPoll(DrRankedSeries *out);
/* Between two fights of a series: holds the game's thread (the picture stands, the overlay shows the choice:
   gPortSeriesRequest) until the service's decision, and returns what the result menu applies: 0x8000 the same
   fight again, 0x10 the character select, 8 the end. DrRanked_SeriesApplied: that answer again for a blank the
   rollback runs a second time (0: not decided yet for this match and gap). */
int DrRanked_SeriesHold(unsigned gap);
void DrRanked_SessionBegins(void); /* net.c, as a session begins: forgets a ranked file no hand-over led to */
int DrRanked_SeriesApplied(unsigned gap);
extern volatile int gPortSeriesRequest, gPortSeriesPick, gPortSeriesLeave;
void DrRanked_PostFightState(int phase, unsigned elapsed_ms); /* 1 menu, 2 waiting, 3 native fallback, 4 server decision */
unsigned DrRanked_SessionRound(void);
unsigned DrRanked_Ticks(void); /* monotonic milliseconds for source/battle UI code */

/* flow:2 rematch, after the result (the Revanche screen): 1 asks the state, 2 accepts, 3 leaves. */
void DrRanked_FlowAct(int act);
/* 0 none, 1 confirming, 2 choice, 3 waiting, 4 declined, 5 new match saved, 6 series decided. */
int DrRanked_FlowState(void);
void DrRanked_FlowScore(int *host, int *guest);
/* The saved new match (match needs 33 bytes): 1 if there is one. */
int DrRanked_FlowNext(char *match, int *role, int *mode);
void DrRanked_FlowClear(void);
/* flow:2 rematch: the saved new match becomes a paired search again (1 = resumed). */
int DrRanked_Resume(void);
/* flow:2: should the Revanche screen come before the session ends (1 = yes). */
int DrRanked_RematchOffer(void);
void DrRanked_Open(const char *name);              /* starts the client and loads the profile */
void DrRanked_Search(const char *name, int mode);  /* 0 single, 1 team */
void DrRanked_Cancel(void);
void DrRanked_ResetForNewSearch(void);
void DrRanked_AbortBeforeStart(void); /* cancel an unstarted assignment without reporting a forfeit */
void DrRanked_Board(void);
void DrRanked_Poll(DrRanked *out);
void DrRanked_SetRoom(const char *code);           /* the host's room code, once the lobby has it */
void DrRanked_SetRoomForMatch(const char *match, const char *code);
void DrRanked_RecordLobbyCode(const char *match, const char *code, int host);
void DrRanked_BurnLobbyCode(const char *match, const char *code);
int DrRanked_CodeIsBurned(const char *code);
void DrRanked_DebugLog(const char *event);
void DrRanked_Connection(int ready);   /* the lobby is connected (flow:2): tells the service */
void DrRanked_FightStarted(void);      /* the fight begins (flow:2): tells the service */
int DrRanked_Handover(void);                       /* the match starts: remembered for its result (1 = it was a ranked one) */
int DrRanked_InSession(void);

/* The battle's end (battle_load.c, BattleResult_Finish) and the end of an online session (net.c, Port_NetLeave). */
void DrNet_BattleFinished(int flags, int reason, int clock);
void DrRanked_BattleStart(void);
void DrNet_SessionEnding(int mine);
void DrNet_FinishDiagCopy(char *out, size_t size);
void DrRanked_DiagnosticCopy(char *out, size_t size);

/* The general chat. */
typedef struct DrChat {
    int state;          /* 0 off, 1 connecting, 2 there, -1 no answer */
    int count;
    char name[24][24];
    char text[24][168];
    int mine[24];
    int sending;
} DrChat;
void DrChat_Open(const char *name);
void DrChat_Close(void);
void DrChat_Send(const char *text);
void DrChat_Poll(DrChat *out);

#ifdef __cplusplus
}
#endif
#endif

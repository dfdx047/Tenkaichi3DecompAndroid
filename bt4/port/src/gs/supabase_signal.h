/* Discovery and ICE only. All functions return without network I/O on callers. */
#ifndef BT4_SUPABASE_SIGNAL_H
#define BT4_SUPABASE_SIGNAL_H
#include <stddef.h>
#ifdef __cplusplus
extern "C" {
#endif
void Bt4DuelRequest(const char *,unsigned);
int Bt4DuelPending(void);
long Bt4DuelRead(int,long,void *,size_t);
int Bt4Signal_Open(void);
int Bt4Signal_Ban(char *reason, size_t capacity);
int Bt4Signal_Status(void); /* 0 connecting, 1 subscribed, -1 failed */
void Bt4Signal_Listen(int consumer,int enabled);
/* consumer 0 room/duel, 1 Tag, 2 voice, 3 HTTP-only presence, 4 HTTP-only ranked reads, 5 fight liveness/forfeits.
 * Presence does not subscribe to Realtime. Serial correlates an RPC reply. */
int Bt4Signal_Command(int consumer,unsigned serial,const char *operation,const char *args_json);
int Bt4Signal_Read(int consumer,char *json,size_t capacity);
void Bt4Signal_Close(void);
const char *Bt4Signal_Project(void);
void Bt4Signal_ReleaseRoom(const char *generation);
enum {
    BT4_ONLINE_LOGIN_LOCAL = -6,
    BT4_ONLINE_LOGIN_REAUTH = -7,
    BT4_ONLINE_LOGIN_DENIED = -8,
    BT4_ONLINE_LOGIN_WAIT = -9,
    BT4_ONLINE_LOGIN_OFFLINE = -10,
    BT4_ONLINE_LOGIN_SERVER = -11,
    BT4_ONLINE_LOGIN_UNAVAILABLE = -5,
    BT4_ONLINE_LOGIN_NAME_TAKEN = -4,
    BT4_ONLINE_LOGIN_NAME_MISMATCH = -3,
    BT4_ONLINE_LOGIN_REGISTERED = -2,
    BT4_ONLINE_LOGIN_FAILED = -1,
    BT4_ONLINE_LOGIN_IDLE = 0,
    BT4_ONLINE_LOGIN_PENDING,
    BT4_ONLINE_LOGIN_CHECKING,
    BT4_ONLINE_LOGIN_DONE
};
enum { BT4_ACCOUNT_RESUME = 1, BT4_ACCOUNT_SIGN_IN, BT4_ACCOUNT_REGISTER, BT4_ACCOUNT_GUEST };
int Bt4OnlineLogin_Start(int action, const char *name, const char *password);
void Bt4OnlineLogin_Cancel(void);
int Bt4OnlineLogin_Status(void);
unsigned Bt4Signal_AccountGeneration(void);

#ifdef __cplusplus
}
#endif
#endif

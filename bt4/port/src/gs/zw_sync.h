#ifndef ZW_SYNC_H
#define ZW_SYNC_H
#include <stdint.h>
#include "zw_transfer.h"
enum { ZWS_BEGIN=86, ZWS_READY, ZWS_COMMIT, ZWS_COMMITTED, ZWS_ERROR, ZWS_BUILD_PROGRESS, ZWS_LAST=ZWS_BUILD_PROGRESS };
typedef struct ZwSync ZwSync;
typedef void (*ZwsSend)(void *context,int peer,const uint8_t *bytes,int size);
/* Owner is peer 0; p1/p2 identify the two contributors. Other peers receive
   the same catalog for spectating, without uploading their unused library. */
ZwSync *Zws_Owner(int peers,int p1,int p2,uint32_t epoch,ZwsSend send,void *context);
ZwSync *Zws_Member(ZwsSend send,void *context);
ZwSync *Zws_StockOwner(int peers,int p1,int p2,uint32_t epoch,uint32_t replacing,ZwsSend send,void *context);
uint32_t Zws_StockRestart(const uint8_t *packet,int size);
uint32_t Zws_Epoch(const ZwSync *sync);
/* Send the already committed catalog to one late spectator. Never rebuilds
   or changes the sender's in-progress match. */
ZwSync *Zws_SpectatorOwner(uint32_t epoch,ZwsSend send,void *context);
void Zws_SetBalance(ZwSync *s,int enabled);
void Zws_ConfigureQuickTransfer(ZwSync *s,int compressed);
void Zws_SetTimeouts(ZwSync *s,uint64_t idleNs,uint64_t totalNs);
void Zws_Free(ZwSync *s);
void Zws_Receive(ZwSync *s,int peer,const uint8_t *bytes,int size,uint64_t now);
void Zws_Tick(ZwSync *s,uint64_t now);
/* 0 preparing, 1 consensus committed, -1 error. */
int Zws_State(const ZwSync *s);
const char *Zws_Error(const ZwSync *s);
unsigned Zws_Progress(const ZwSync *s);
#endif

#ifndef ZW_TRANSFER_H
#define ZW_TRANSFER_H
#include <stddef.h>
#include <stdint.h>
#include "zw_recipe.h"
enum { ZWT_FIRST=80, ZWT_LAST=85, ZWT_CHUNK=1024, ZWT_WINDOW=128 };
typedef void (*ZwtSend)(void *context,const uint8_t *bytes,int size);
typedef struct ZwTransfer ZwTransfer;
/* All transfer timestamps are monotonic milliseconds. */
ZwTransfer *Zwt_New(ZwtSend send,void *context);
void Zwt_ConfigureQuickTransfer(ZwTransfer *t,int compressed);
void Zwt_Free(ZwTransfer *t);
/* A transfer owns a copy, so the caller can discard its export buffer. */
int Zwt_Start(ZwTransfer *t,const uint8_t *bytes,uint32_t size,uint64_t nonce,uint64_t now);
/* For broadcasting one immutable lobby bundle without a copy per spectator.
   The caller keeps bytes alive until the transfer is freed. */
int Zwt_StartBorrowed(ZwTransfer *t,const uint8_t *bytes,uint32_t size,uint64_t nonce,uint64_t now);
int Zwt_Receive(ZwTransfer *t,const uint8_t *bytes,int size,uint64_t now);
void Zwt_Tick(ZwTransfer *t,uint64_t now);
const uint8_t *Zwt_Incoming(const ZwTransfer *t,uint32_t *size);
int Zwt_Sent(const ZwTransfer *t);
int Zwt_Failed(const ZwTransfer *t);
unsigned Zwt_Progress(const ZwTransfer *t);
#endif

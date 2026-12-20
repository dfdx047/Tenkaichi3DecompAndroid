/* Catalog consensus on an existing lobby/session transport. No HTTP service,
   new sockets, or original game assets are involved. Reconstruction runs on
   one worker; publication of the complete runtime registry stays on the game
   thread. The UDP lobby only establishes peer addresses, not cryptographic identity. */
#include "zw_sync.h"
#include "zw_modnet.h"
#include "zw_language.h"
#include <SDL3/SDL.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#define MAGIC 0x4E335442u
#define CATALOG 0x3143575Au
#define CATALOG_COMPLETE 3u
#define CATALOG_USE_LOCAL_GUEST 4u
#define STOCK_RESTART 0x5A575354u
#define NS_MS 1000000ull
enum { ZWS_FAILURE_BUILD, ZWS_FAILURE_TIMEOUT, ZWS_FAILURE_TRANSFER, ZWS_FAILURE_MISMATCH };
static const char sharingTimeout[]="Sharing characters timed out. No match was started.";
static const char transferFailure[]="The character transfer failed. No match was started.";
static const char rosterMismatch[]="The reconstructed characters differ between the two games.";
extern unsigned long long Port_ModsCommitFingerprint(void);
typedef struct ZwSyncLink {struct ZwSync *s;int id;ZwTransfer *t;} ZwSyncLink;
struct ZwSync {
    ZwsSend send;void *context;
    int owner,peers,p1,p2,phase,state,exportDone,buildDone,committed,balance,stock;
    int quick,fast;
    uint32_t epoch,replacing;uint64_t since,last,lastProgress,manifest;
    uint64_t idleTimeout,totalTimeout;
    unsigned progress;
    unsigned builtSeen, peerBuild[8];
    unsigned readyMask,commitMask;
    unsigned failure;
    uint8_t *own,*combined;uint32_t ownSize,combinedSize;
    const uint8_t *part[2];uint32_t size[2];
    ZwSyncLink link[8];
    SDL_Thread *worker;SDL_AtomicInt done,cancelled,built;int job,result;
    char error[160],jobError[160];
};
static void drop_payload(ZwSync *s){
    int i;for(i=0;i<8;i++){Zwt_Free(s->link[i].t);s->link[i].t=NULL;}
    free(s->own);s->own=NULL;free(s->combined);s->combined=NULL;
}
static void tx(void *ctx,const uint8_t *b,int n){ZwSyncLink *l=ctx;l->s->send(l->s->context,l->id,b,n);}
static int link_new(ZwSync *s,int id){
    Zwt_Free(s->link[id].t);s->link[id].s=s;s->link[id].id=id;
    s->link[id].t=Zwt_New(tx,&s->link[id]);
    if(s->quick)Zwt_ConfigureQuickTransfer(s->link[id].t,s->fast);
    return s->link[id].t!=NULL;
}
static void control(ZwSync *s,int peer,uint32_t type,uint32_t a,uint32_t b){
    uint8_t p[24];ZwRecipe_Put(p,MAGIC);ZwRecipe_Put(p+4,type);ZwRecipe_Put(p+8,s->epoch);
    ZwRecipe_Put(p+12,(uint32_t)s->phase);ZwRecipe_Put(p+16,a);ZwRecipe_Put(p+20,b);
    s->send(s->context,peer,p,sizeof(p));
}
static void fail(ZwSync *s,const char *why){
    int i;
    if(s->state<0)return;
    if(why!=s->error)SDL_snprintf(s->error,sizeof(s->error),"%s",why);
    s->failure=!strcmp(s->error,sharingTimeout)?ZWS_FAILURE_TIMEOUT:
               !strcmp(s->error,transferFailure)?ZWS_FAILURE_TRANSFER:
               !strcmp(s->error,rosterMismatch)?ZWS_FAILURE_MISMATCH:ZWS_FAILURE_BUILD;
    s->state=-1;
    SDL_SetAtomicInt(&s->cancelled,1);
    fprintf(stderr,"bt3: warriors net: %s\n",s->error);
    /* Lobby and session callers dispose of a failed exchange in this tick. */
    if(s->owner)for(i=1;i<s->peers;i++)control(s,i,ZWS_ERROR,s->failure,0);
    else if(s->epoch)control(s,0,ZWS_ERROR,s->failure,0);
}
static int job(void *ctx){
    ZwSync *s=ctx;
    if(s->job==1)s->result=PortZw_NetExport(&s->own,&s->ownSize,s->jobError,sizeof(s->jobError));
    else {
        PortZw_NetPolicy(s->balance);
        s->result=PortZw_NetPrepare(s->part,s->size,2,s->jobError,sizeof(s->jobError));
        while(s->result && !SDL_GetAtomicInt(&s->cancelled) && PortZw_NetRemaining()>0) {
            if(PortZw_NetBuildStep(s->jobError,sizeof(s->jobError))<0)s->result=0;
            else SDL_AddAtomicInt(&s->built,1);
        }
    }
    SDL_SetAtomicInt(&s->done,1);return 0;
}
static void start_job(ZwSync *s,int kind){
    s->job=kind;s->jobError[0]=0;SDL_SetAtomicInt(&s->done,0);
    s->worker=SDL_CreateThread(job,"ZW recipes",s);
    if(!s->worker)fail(s,"Could not start character reconstruction.");
}
static int catalog(ZwSync *s,const uint8_t *b,uint32_t n){
    uint32_t a,c;
    if(n<20 || ZwRecipe_Get(b)!=CATALOG || ZwRecipe_Get(b+16)>1)return 0;
    s->balance=(int)ZwRecipe_Get(b+16);
    a=ZwRecipe_Get(b+8);c=ZwRecipe_Get(b+12);
    if(a>n-20)return 0;
    const uint32_t version=ZwRecipe_Get(b+4);
    const uint8_t *guest=b+20+a;
    if(version==CATALOG_USE_LOCAL_GUEST && s->fast && !s->owner && s->own && c==s->ownSize && a==n-20){
        guest=s->own;
    }else if(version!=CATALOG_COMPLETE || c!=n-20-a)return 0;
    if(!ZwRecipe_Read(b+20,a,NULL,NULL,s->error,sizeof(s->error)) ||
       !ZwRecipe_Read(guest,c,NULL,NULL,s->error,sizeof(s->error)))return 0;
    s->part[0]=b+20;s->size[0]=a;s->part[1]=guest;s->size[1]=c;
    return 1;
}
static ZwSync *make(ZwsSend send,void *ctx){
    ZwSync *s=calloc(1,sizeof(*s));
    if(s){
        s->send=send;s->context=ctx;s->balance=1;
        Zws_SetTimeouts(s,90000000000ull,600000000000ull);
    }
    return s;
}
static ZwSync *owner(int peers,int p1,int p2,uint32_t epoch,ZwsSend send,void *ctx,int stock){
    ZwSync *s;int i;
    if(peers<2 || peers>8 || p1<0 || p1>=peers || p2<0 || p2>=peers || p1==p2 || !epoch)return NULL;
    s=make(send,ctx);if(!s)return NULL;
    s->owner=1;s->peers=peers;s->p1=p1;s->p2=p2;s->epoch=epoch;s->phase=1;s->stock=stock;
    for(i=1;i<peers;i++)if(!link_new(s,i))fail(s,"Not enough memory to share characters.");
    PortZw_NetRestore();
    if(!stock && (p1==0 || p2==0))start_job(s,1);else s->exportDone=1;
    return s;
}
ZwSync *Zws_Owner(int peers,int p1,int p2,uint32_t epoch,ZwsSend send,void *ctx){
    return owner(peers,p1,p2,epoch,send,ctx,0);
}
ZwSync *Zws_StockOwner(int peers,int p1,int p2,uint32_t epoch,uint32_t replacing,ZwsSend send,void *ctx){
    ZwSync *s=owner(peers,p1,p2,epoch,send,ctx,1);
    if(s)s->replacing=replacing;
    return s;
}
uint32_t Zws_StockRestart(const uint8_t *p,int n){
    return n>=24 && ZwRecipe_Get(p)==MAGIC && ZwRecipe_Get(p+4)==ZWS_BEGIN &&
           ZwRecipe_Get(p+12)==2 && ZwRecipe_Get(p+20)==STOCK_RESTART ? ZwRecipe_Get(p+8) : 0;
}
uint32_t Zws_Epoch(const ZwSync *s){return s?s->epoch:0;}
ZwSync *Zws_Member(ZwsSend send,void *ctx){return make(send,ctx);}
ZwSync *Zws_SpectatorOwner(uint32_t epoch,ZwsSend send,void *ctx){
    ZwSync *s=make(send,ctx);if(!s)return NULL;
    s->owner=1;s->peers=2;s->epoch=epoch|1u;s->phase=2;s->buildDone=1;
    s->manifest=Port_ModsCommitFingerprint();s->readyMask=s->commitMask=1;
    if(!PortZw_NetCatalog(&s->combined,&s->combinedSize) || !link_new(s,1) ||
       !Zwt_StartBorrowed(s->link[1].t,s->combined,s->combinedSize,(uint64_t)s->epoch+0x100000000ull,SDL_GetTicksNS()/NS_MS))
        fail(s,"Could not share the match's characters with the spectator.");
    return s;
}
void Zws_SetBalance(ZwSync *s,int enabled){if(s && s->owner && s->phase==1)s->balance=!!enabled;}
void Zws_ConfigureQuickTransfer(ZwSync *s,int compressed){
    if(!s)return;
    s->quick=1;
    s->fast=compressed;
    for(int i=0;i<8;i++)Zwt_ConfigureQuickTransfer(s->link[i].t,compressed);
}
void Zws_SetTimeouts(ZwSync *s,uint64_t idleNs,uint64_t totalNs){
    s->idleTimeout=idleNs;
    s->totalTimeout=totalNs;
}
void Zws_Free(ZwSync *s){
    int i;if(!s)return;
    SDL_SetAtomicInt(&s->cancelled,1);
    if(s->worker)SDL_WaitThread(s->worker,NULL);
    for(i=0;i<8;i++)Zwt_Free(s->link[i].t);
    free(s->own);free(s->combined);free(s);
}
void Zws_Receive(ZwSync *s,int peer,const uint8_t *b,int n,uint64_t now){
    uint32_t type,epoch,phase;if(!s || n<8 || ZwRecipe_Get(b)!=MAGIC)return;
    type=ZwRecipe_Get(b+4);
    if(type>=ZWT_FIRST && type<=ZWT_LAST){
        if(n>=16 && peer>=0 && peer<8 && s->link[peer].t &&
           ZwRecipe_Get(b+8)==s->epoch && ZwRecipe_Get(b+12)==(uint32_t)(s->phase==2))
            Zwt_Receive(s->link[peer].t,b,n,now/NS_MS);
        return;
    }
    if(n<24 || type<ZWS_BEGIN || type>ZWS_LAST)return;
    epoch=ZwRecipe_Get(b+8);phase=ZwRecipe_Get(b+12);
    if(!s->owner && peer==0 && type==ZWS_BEGIN && epoch){
        if(!s->epoch){
            s->epoch=epoch;s->phase=1;s->since=now;PortZw_NetRestore();
            if(!link_new(s,0)){fail(s,"Not enough memory to share characters.");return;}
            if(phase==1 && ZwRecipe_Get(b+16))start_job(s,1);else s->exportDone=1;
        }
        if(epoch!=s->epoch)return;
        if(phase==2 && s->phase==1 && !s->worker){
            if(!link_new(s,0)){fail(s,"Not enough memory to share characters.");return;}
            s->phase=2;
        }
        return;
    }
    if(epoch!=s->epoch || peer<0 || peer>=8)return;
    if(type==ZWS_BUILD_PROGRESS){
        unsigned built=ZwRecipe_Get(b+16);
        if(phase==2 && s->phase==2 && !s->state &&
           (s->owner ? peer>0 && peer<s->peers : peer==0) &&
           built>s->peerBuild[peer] && built<=2u*ZWR_MAX_WARRIORS){
            s->peerBuild[peer]=built;
            s->lastProgress=now;
        }
        return;
    }
    if(type==ZWS_ERROR){
        switch(ZwRecipe_Get(b+16)){
        case ZWS_FAILURE_TIMEOUT: fail(s,sharingTimeout);break;
        case ZWS_FAILURE_TRANSFER: fail(s,transferFailure);break;
        case ZWS_FAILURE_MISMATCH: fail(s,rosterMismatch);break;
        default: fail(s,"The other game could not prepare its characters.");break;
        }
        return;
    }
    if(s->owner && peer>0 && peer<s->peers){
        uint64_t h=(uint64_t)ZwRecipe_Get(b+16)|(uint64_t)ZwRecipe_Get(b+20)<<32;
        if(type==ZWS_READY && phase==2 && s->buildDone){
            if(h!=s->manifest){
                fprintf(stderr,"bt3: warriors net: roster fingerprint mismatch local=%016llx peer=%016llx\n",(unsigned long long)s->manifest,(unsigned long long)h);
                fail(s,rosterMismatch);
            }
            else s->readyMask|=1u<<peer;
        }
        if(type==ZWS_COMMITTED && phase==2 && s->buildDone && (s->readyMask&(1u<<peer)))s->commitMask|=1u<<peer;
    }else if(!s->owner && peer==0 && type==ZWS_COMMIT && s->buildDone){
        uint64_t h=(uint64_t)ZwRecipe_Get(b+16)|(uint64_t)ZwRecipe_Get(b+20)<<32;
        if(h!=s->manifest){
                fprintf(stderr,"bt3: warriors net: roster fingerprint mismatch local=%016llx peer=%016llx\n",(unsigned long long)s->manifest,(unsigned long long)h);
                fail(s,rosterMismatch);
            }
        else {s->state=1;s->committed=1;control(s,0,ZWS_COMMITTED,0,0);}
    }
}
void Zws_Tick(ZwSync *s,uint64_t now){
    int i;
    if(!s)return;
    if(!s->since)s->since=now;
    if(!s->state){
        unsigned progress=Zws_Progress(s);
        unsigned built=(unsigned)SDL_GetAtomicInt(&s->built);
        if(!s->lastProgress || progress!=s->progress || built!=s->builtSeen){
            s->lastProgress=now;
            s->progress=progress;
            s->builtSeen=built;
        }
        if(now-s->lastProgress>s->idleTimeout || now-s->since>s->totalTimeout)
            fail(s,sharingTimeout);
    }
    if(s->worker && SDL_GetAtomicInt(&s->done)){
        SDL_WaitThread(s->worker,NULL);s->worker=NULL;
        if(!s->result)fail(s,s->jobError[0]?s->jobError:"Could not reconstruct the shared characters.");
        else if(s->job==1){
            s->exportDone=1;
            if(!s->owner && s->phase==1 && !Zwt_StartBorrowed(s->link[0].t,s->own,s->ownSize,s->epoch,now/NS_MS))fail(s,"Could not send character recipes.");
        }else if(s->state>=0){
            if(PortZw_NetBuildStep(s->error,sizeof(s->error))!=1)fail(s,s->error);
            else {s->buildDone=1;s->manifest=Port_ModsCommitFingerprint();s->readyMask|=1;s->commitMask|=1;}
        }
    }
    for(i=0;i<8;i++)if(s->link[i].t && !s->state){
        Zwt_Tick(s->link[i].t,now/NS_MS);
        if(Zwt_Failed(s->link[i].t))fail(s,transferFailure);
    }
    if(s->state<0)goto controls;
    if(s->owner && s->phase==1 && s->exportDone){
        int id[2]={s->p1,s->p2},complete=1;
        uint8_t empty[12];
        if(s->stock){
            ZwRecipe_Put(empty,ZWR_MAGIC);
            ZwRecipe_Put(empty+4,ZWR_VERSION);
            ZwRecipe_Put(empty+8,0);
        }
        for(i=0;i<2;i++){
            if(s->stock){s->part[i]=empty;s->size[i]=sizeof(empty);}
            else if(id[i]==0){s->part[i]=s->own;s->size[i]=s->ownSize;}
            else s->part[i]=Zwt_Incoming(s->link[id[i]].t,&s->size[i]);
            if(!s->part[i])complete=0;
        }
        if(complete){
            if(s->size[0]>ZWR_MAX_BYTES-20 || s->size[1]>ZWR_MAX_BYTES-20-s->size[0]){fail(s,"The shared character library exceeds the transfer budget.");goto controls;}
            s->combinedSize=20+s->size[0]+s->size[1];s->combined=malloc(s->combinedSize);
            if(!s->combined){fail(s,"Not enough memory to share characters.");goto controls;}
            ZwRecipe_Put(s->combined,CATALOG);ZwRecipe_Put(s->combined+4,CATALOG_COMPLETE);ZwRecipe_Put(s->combined+16,(uint32_t)s->balance);
            ZwRecipe_Put(s->combined+8,s->size[0]);ZwRecipe_Put(s->combined+12,s->size[1]);
            memcpy(s->combined+20,s->part[0],s->size[0]);memcpy(s->combined+20+s->size[0],s->part[1],s->size[1]);
            if(!catalog(s,s->combined,s->combinedSize)){fail(s,"Invalid shared character catalog.");goto controls;}
            uint32_t sendSize=s->combinedSize;
            /* Only the Quick Match guest already has the second bundle. */
            if(s->fast && !s->stock && s->peers==2 && s->p1==0 && s->p2==1){
                ZwRecipe_Put(s->combined+4,CATALOG_USE_LOCAL_GUEST);
                sendSize=20+s->size[0];
            }
            s->phase=2;s->last=0;
            for(i=1;i<s->peers;i++){
                if(!link_new(s,i)){fail(s,"Not enough memory to share characters.");break;}
                control(s,i,ZWS_BEGIN,s->replacing,s->stock?STOCK_RESTART:0);
                if(!Zwt_StartBorrowed(s->link[i].t,s->combined,sendSize,(uint64_t)s->epoch+0x100000000ull,now/NS_MS))fail(s,"Could not send character recipes.");
            }
            if(s->state>=0)start_job(s,2);
        }
    }else if(!s->owner && s->phase==2 && !s->worker && !s->buildDone){
        uint32_t n;const uint8_t *b=Zwt_Incoming(s->link[0].t,&n);
        if(b){if(!catalog(s,b,n))fail(s,"Invalid shared character catalog.");else start_job(s,2);}
    }
    if(s->owner && s->phase==2 && s->buildDone && s->commitMask==((1u<<s->peers)-1))s->state=1;
    if(s->state==1)drop_payload(s); /* only the small idempotent commit handshake remains */
controls:
    if(now-s->last>=(s->quick?75:200)*NS_MS){
        s->last=now;
        if(!s->state && s->phase==2 && s->builtSeen){
            if(s->owner){
                for(i=1;i<s->peers;i++)control(s,i,ZWS_BUILD_PROGRESS,s->builtSeen,0);
            }else control(s,0,ZWS_BUILD_PROGRESS,s->builtSeen,0);
        }
        if(s->state<0){
            if(s->owner)for(i=1;i<s->peers;i++)control(s,i,ZWS_ERROR,s->failure,0);
            else if(s->epoch)control(s,0,ZWS_ERROR,s->failure,0);
        }else if(s->owner){
            for(i=1;i<s->peers;i++){
                control(s,i,ZWS_BEGIN,s->stock?s->replacing:(uint32_t)(s->phase==1 && (i==s->p1 || i==s->p2)),s->stock?STOCK_RESTART:0);
                if(s->buildDone && s->readyMask==((1u<<s->peers)-1))control(s,i,ZWS_COMMIT,(uint32_t)s->manifest,(uint32_t)(s->manifest>>32));
            }
        }else if(s->buildDone){
            control(s,0,ZWS_READY,(uint32_t)s->manifest,(uint32_t)(s->manifest>>32));
            if(s->committed)control(s,0,ZWS_COMMITTED,0,0);
        }
    }
}
int Zws_State(const ZwSync *s){return s?s->state:-1;}
const char *Zws_Error(const ZwSync *s){return PortZw_Localize(s?s->error:"Not enough memory to share characters.");}
unsigned Zws_Progress(const ZwSync *s){
    unsigned i,n=0,count=0;if(!s)return 0;if(s->state>0)return 100;
    for(i=0;i<8;i++)if(s->link[i].t){n+=Zwt_Progress(s->link[i].t);count++;}
    return (s->phase==2?50:0)+(count?n/count/2:0);
}

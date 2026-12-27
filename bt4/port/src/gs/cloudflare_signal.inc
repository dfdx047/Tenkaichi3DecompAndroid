/* Cloudflare authority, shared by native duel, lobbies, Tag Team and voice.
 * HTTP is used for identity exchange; signaling uses one hibernating WebSocket.
 * Native combat packets continue directly between players or through TURN.
 */
#include <map>
#ifdef __ANDROID__
extern "C" const char *Port_NetNameGet(void);
#endif
#ifndef BT4_CLOUDFLARE_HOST
#define BT4_CLOUDFLARE_HOST "bt4-online-v5.mellamannau22.workers.dev"
#endif
static bool cloudPreview(){
#ifdef BT4_DEVELOPMENT_BUILD
    const char *v=SDL_getenv("BT4_DIOS_TUBE_STAGING");
    return v&&strcmp(v,"1")==0;
#else
    return false;
#endif
}
#define BT4_DIOS_PREVIEW_HOST "bt4-online-diostube-preview.mellamannau22.workers.dev"
static const char *const cloudHost=cloudPreview()?BT4_DIOS_PREVIEW_HOST:BT4_CLOUDFLARE_HOST;
static const char *const cloudUrl=cloudPreview()?"https://" BT4_DIOS_PREVIEW_HOST:"https://" BT4_CLOUDFLARE_HOST;
static bool cloudBackend(){const char *v=SDL_getenv("BT4_ONLINE_BACKEND");return !v||strcmp(v,"supabase");}
static bool cloudStoreSession(const Sj &reply,Identity &i=identities[2]){
    auto u=reply.find("user");
    auto access=str(reply,"access_token"),refresh=str(reply,"refresh_token");
    if(u==reply.end()||!u->is_object()||str(*u,"id").size()!=36||access.empty()||access.size()>8192||refresh.empty()||refresh.size()>1024)return false;
    i.access=std::move(access);i.refresh=std::move(refresh);i.user=str(*u,"id");i.renewAt=SDL_GetTicks()+840000;saveIdentityFor(i);return true;
}
static bool cloudAuthenticate(long *status=nullptr,bool allowNew=true,Sj *failure=nullptr){
    long httpStatus=0;
    long *requestStatus=status?status:&httpStatus;
    *requestStatus=0;
    auto &i=identities[2];if(!i.access.empty()&&SDL_GetTicks()<i.renewAt)return true;
    if(!identitySlotFor(i,cloudPreview()?"cloudflare-v5-diostube-preview":"cloudflare-v5"))return false;
    Sj scratch;
    Sj &answer=failure?*failure:scratch;
    answer=Sj();
    const bool recovering=!i.user.empty()||!i.refresh.empty();
    if(!i.refresh.empty()){
        // Only retry renewal. Never repeat creation, migration, or password submission.
        for(int attempt=0;attempt<2;++attempt){
            answer=Sj();
            if(http("/v5/auth/refresh",{{"refresh_token",i.refresh}},false,answer,false,cloudHost,nullptr,false,requestStatus))return cloudStoreSession(answer);
            const long code=*requestStatus;
            if(!failure||attempt||state.quit||(code!=0&&code!=502&&code!=503&&code!=504))break;
            SDL_Delay(400);
            if(state.quit)return false;
        }
        // A rejected local token must not permanently block every menu. Recover
        // using an existing, authenticated legacy identity, never a nickname or
        // a fresh anonymous account. Temporary transport failures keep the token.
        if(*requestStatus!=401||!answer.is_object()||str(answer,"error")!="AUTH_REQUIRED")return false;
        i.access.clear();i.renewAt=0;
    }
    if(cloudPreview())return allowNew&&http("/v5/auth/start",Sj::object(),false,answer,false,cloudHost,nullptr,false,requestStatus)&&cloudStoreSession(answer);
    const int previous=activeProject;
    bool found=false,success=false;
    for(int project:{1,0}){
        activeProject=project;
        if(!identitySlot()||currentIdentity().refresh.empty())continue;
        found=true;
        // Refresh only a pre-existing identity, never sign up on the old host.
        Sj old;
        if(!http("/auth/v1/token?grant_type=refresh_token",{{"refresh_token",currentIdentity().refresh}},false,old,false,nullptr,nullptr,false,requestStatus)){
            const auto error=old.is_object()?str(old,"error_code"):std::string();
            // A stale secondary cache must not hide a valid primary session.
            if(error=="refresh_token_not_found"||error=="refresh_token_already_used"||error=="session_not_found")continue;
            break;
        }
        if(str(old,"access_token").empty()||str(old,"refresh_token").empty())break;
        currentIdentity().access=str(old,"access_token");currentIdentity().refresh=str(old,"refresh_token");
        auto user=old.find("user");
        const auto subject=user!=old.end()&&user->is_object()?str(*user,"id"):std::string();
        saveIdentity();
        // New caches record the established account ID. Recovery is forbidden
        // from replacing it with another account held by this installation.
        if(!i.user.empty()&&subject!=i.user)continue;
        if(http("/v5/auth/exchange",{{"source",project==1?"secondary":"primary"},{"access_token",currentIdentity().access}},false,answer,false,cloudHost,nullptr,false,requestStatus)){
            auto account=answer.find("user");
            if(account!=answer.end()&&account->is_object()&&
               (!recovering||i.user.empty()||str(*account,"id")==i.user))success=cloudStoreSession(answer);
        }
        break;
    }
    activeProject=previous;
    if(found||recovering||!allowNew){
        if(!success&&failure&&str(answer,"error").empty()&&(*requestStatus==401||(*requestStatus==0&&recovering&&!found)))
            answer=Sj{{"error","AUTH_REQUIRED"}};
        return success;
    }
    if (http("/v5/auth/start", Sj::object(), false, answer, false, cloudHost, nullptr, false, requestStatus) && cloudStoreSession(answer)) {
#ifdef __ANDROID__
        /* Auto-sync player nickname after /v5/auth/start so CrossPlay rooms never fail with NICKNAME_REQUIRED. */
        const char *nick = Port_NetNameGet();
        std::string safeNick = (nick && nick[0]) ? std::string(nick) : std::string("DragonPlayer");
        if (safeNick.size() < 3) safeNick += "001";
        Sj nickAns;
        long nickStatus = 0;
        http("/v5/op/nickname_set", Sj{{"name", safeNick}}, true, nickAns, true, cloudHost, nullptr, false, &nickStatus);
#endif
        return true;
    }
    return false;
}
static void cloudRecordBan(const Sj &body);
#include "online_password_client.inc"
static void cloudRecordBan(const Sj &body){
    const auto error=str(body,"error");
    const auto flag=body.find("banned");
    if(error!="ACCOUNT_BANNED"&&str(body,"state")!="banned"&&
       (error!="ACCOUNT_UNAVAILABLE"||flag==body.end()||*flag!=true))return;
    std::lock_guard<std::mutex> guard(state.lock);
    state.banned=true;
    auto reason=str(body,"reason");
    if(reason.find_first_not_of(" \t\r\n")!=std::string::npos)state.banReason=reason;
}

// Only the signaling thread supplies an authenticated session. The file
// reader sees one complete generation or nothing, never partial downloads.
struct DuelStore {
    std::mutex mutex;
    std::string generation;
    unsigned mask=0, epoch=0;
    Uint64 deadline=0;
    bool started=false, done=false, ready=false;
    std::array<std::string,6> bytes;
} duelStore;
extern "C" void Bt4DuelRequest(const char *generation,unsigned mask){
    auto &s=duelStore;
    std::lock_guard<std::mutex> g(s.mutex);
    if(s.generation==generation && s.mask==mask)return;
    ++s.epoch;s.mask=mask;s.generation=generation;s.bytes={};
    s.started=s.done=s.ready=false;s.deadline=SDL_GetTicks()+12000;
}
extern "C" int Bt4DuelPending(void){
    auto &s=duelStore;
    std::lock_guard<std::mutex> g(s.mutex);
    if(!s.mask||s.done)return 0;
    if(SDL_GetTicks()<s.deadline)return 1;
    ++s.epoch;s.done=true;return 0;
}
extern "C" long Bt4DuelRead(int index,long offset,void *dst,size_t count){
    auto &s=duelStore;
    std::lock_guard<std::mutex> g(s.mutex);
    if(!s.ready)return -1;
    if(index==-1)return 1;
    if(index<0||index>=6||offset<0||s.bytes[index].empty())return -1;
    const auto &b=s.bytes[index];
    if(!dst)return (long)b.size();
    if((size_t)offset>=b.size())return 0;
    count=std::min(count,b.size()-(size_t)offset);
    memcpy(dst,b.data()+offset,count);
    return (long)count;
}
struct DuelTransfer {
    std::string generation,access;
    unsigned epoch,mask;
    std::atomic<bool> finished{false};
    SDL_Thread *thread=nullptr;
    static int run(void *arg){
        auto &job=*static_cast<DuelTransfer*>(arg);
        static const struct {size_t size;const char *hash;} manifest[]={
            {534528,"042533c50a8de5d37c12547370534a40326fe81d740d8c0e05ae072b8314883a"},
            {567296,"abbcf4a0ac5b6482d37b0c014887268644cb70caf1cea9e7262986b25810c3bc"},
            {573440,"d087d8cc13ded1655a4d39d626a2e9267cdcd50becd173dc9afebf9463c8bb45"},
            {647168,"d883e9d8c68cfb25b24e3ca0658ee3ae6b85cb2c88cec9eac7d47ab12094e1c6"},
            {714752,"ba636826ff230e4d393ebaedcdc33e7922ae18af2579c26b401c890f61b5e5ba"},
            {976896,"b800bd6f64304f3da4ed3669fc6a1dae41359679f648285f9364595a59518406"},
        };
        auto &s=duelStore;
        std::array<std::string,6> data;
        bool ok=true;
        for(int i=0;i<6 && ok;i++){
            if(!(job.mask&(i==5?2u:1u)))continue;
            {
                std::lock_guard<std::mutex> g(s.mutex);
                if(s.epoch!=job.epoch || SDL_GetTicks()>=s.deadline){ok=false;break;}
            }
            Sj unused;
            ok=http("/v5/duel-model",{{"index",i},{"generation",job.generation}},true,unused,
                    false,cloudHost,&job.access,false,nullptr,&data[i]);
            if(!ok||data[i].size()!=manifest[i].size){ok=false;break;}
            char hash[65];UpdSha256_Hex(data[i].data(),data[i].size(),hash);
            ok=!strcmp(hash,manifest[i].hash);
        }
        {
            std::lock_guard<std::mutex> g(s.mutex);
            if(s.epoch==job.epoch){
                s.done=true;
                if(ok && SDL_GetTicks()<s.deadline){s.bytes=std::move(data);s.ready=true;}
            }
        }
        job.access.clear();job.finished=true;return 0;
    }
    void poll(bool authenticated){
        if(thread && finished){SDL_WaitThread(thread,nullptr);thread=nullptr;}
        if(thread||!authenticated||cloudPreview()||identities[2].access.empty())return;
        auto &s=duelStore;
        std::lock_guard<std::mutex> g(s.mutex);
        if(!s.mask||s.started||s.done)return;
        epoch=s.epoch;generation=s.generation;mask=s.mask;access=identities[2].access;
        s.started=true;finished=false;
        thread=SDL_CreateThread(run,"BT4 duel models",this);
        if(!thread){s.done=true;access.clear();}
    }
    ~DuelTransfer(){
        Bt4DuelRequest("",0);
        if(thread)SDL_WaitThread(thread,nullptr);
    }
};

static int cloudEntry(void*){
    DuelTransfer transfer;
    const bool diagnostics=SDL_getenv("BT4_SIGNAL_DIAGNOSTICS")!=nullptr;
    const bool forceHttp=SDL_getenv("BT4_SIGNAL_HTTPS_ONLY")!=nullptr;
    std::unique_ptr<VoiceWs> socket;bool ready=false,onlineMenu=false,authSent=false,identityReady=false;
    Uint64 retry=0,heartbeat=0,authAt=0,httpOnlyUntil=0;unsigned failures=0,authFailures=0,cleanupSerial=0xf0000000u;
    Uint64 pollAt=0;std::array<bool,2> searching={false,false};
    std::map<uint64_t,std::pair<Job,Uint64>> pending;
    auto key=[](int c,unsigned s){return (uint64_t)(unsigned)c<<32|s;};
    auto current=[](const Job &j){std::lock_guard<std::mutex> guard(state.lock);return j.session==state.sessions[j.consumer];};
    auto pin=[](const std::string &g){std::lock_guard<std::mutex> guard(state.lock);state.roomGeneration=g;};
    auto complete=[&](const Job &job,const Sj &body){
        cloudRecordBan(body);
        if(str(body,"error")=="UPDATE_REQUIRED")Update_SetOnlineRequired(1);
        const bool admission=bt4route::admission(job.op);
        const auto generation=str(body,"generation");
        if(!current(job)){
            if(admission&&(!generation.empty()||str(body,"state")=="waiting")){
                Job cleanup;cleanup.consumer=job.consumer;cleanup.serial=++cleanupSerial;cleanup.op=generation.empty()?"cancel":"leave";
                cleanup.args=generation.empty()?Sj::object():Sj{{"generation",generation}};
                std::lock_guard<std::mutex> guard(state.lock);cleanup.session=state.sessions[job.consumer];state.jobs.push_front(std::move(cleanup));
            }return;
        }
        if(!generation.empty()&&!body.contains("error"))pin(generation);
        if(job.consumer<2){
            if(job.op=="queue"||job.op=="ranked_queue")searching[job.consumer]=str(body,"state")=="waiting";
            if(job.op=="cancel"||job.op=="leave"||!generation.empty())searching[job.consumer]=false;
        }
        if(job.op=="presence"&&!body.contains("error"))onlineMenu=job.args.value("active",false);
        if(job.op=="leave"&&!body.contains("error")){
            std::lock_guard<std::mutex> guard(state.lock);
            if(str(job.args,"generation").empty()||str(job.args,"generation")==state.roomGeneration)state.roomGeneration.clear();
        }
        emit(job.consumer,{{"event","reply"},{"serial",job.serial},{"project",cloudUrl},{"body",body}});
    };
    auto disconnect=[&](){
        if(diagnostics)fprintf(stderr,"bt4: Cloudflare reconnect ready=%d pending=%u\n",(int)ready,(unsigned)pending.size());
        if(!ready)httpOnlyUntil=SDL_GetTicks()+60000;
        // The server can reject a cached access token before the local renewal
        // deadline. Refresh it after a failed socket authentication instead of
        // presenting the same rejected token on every reconnect.
        if(authSent&&!ready){identities[2].access.clear();identities[2].renewAt=0;identityReady=false;}
        socket.reset();ready=false;authSent=false;state.status=0;
        for(auto &item:pending){Job j=std::move(item.second.first);j.notBefore=SDL_GetTicks()+1000;
            if(j.expires){complete(j,Sj{{"error","TIMEOUT"}});continue;}
            std::lock_guard<std::mutex> guard(state.lock);if(state.jobs.size()<64)state.jobs.push_front(std::move(j));}
        pending.clear();retry=SDL_GetTicks()+std::min(10000u,500u<<std::min(4u,failures++));
    };
    while(!state.quit){
        auto now=SDL_GetTicks();bool wanted;
        const int login = cloudAccountTick();
        if (login == 2) {
            Bt4DuelRequest("",0);
            pending.clear();
            disconnect();
            searching = {false,false};
            onlineMenu = false;
            retry = 0;
            std::lock_guard<std::mutex> guard(state.lock);
            state.jobs.clear();
            for (auto &events : state.events) events.clear();
            for (auto &session : state.sessions) ++session;
            state.roomGeneration.clear();
            state.banned = false;
            state.banReason.clear();
            ++state.accountGeneration;
        }

        if (login) state.accountStatus = BT4_ONLINE_LOGIN_DONE;
        {std::lock_guard<std::mutex> guard(state.lock);
            wanted=onlineMenu||state.realtime||!state.jobs.empty()||!pending.empty();
            for(const auto &g:state.releasedGenerations)if(g==state.roomGeneration)state.roomGeneration.clear();state.releasedGenerations.clear();}
        if(wanted&&!socket&&now>=retry){
            long lastHttpStatus=0;
            if(cloudAuthenticate(&lastHttpStatus)){
                identityReady=true;
                authFailures=0;
                if(forceHttp||now<httpOnlyUntil){retry=now+60000;state.status=1;}
                else{
                // VoiceWs normalizes HTTPS for curl; WinHTTP's URL parser
                // accepts https://, not the wss:// scheme used by browsers.
                socket=std::make_unique<VoiceWs>(std::string(cloudUrl)+"/v5/socket","",0,"",false,wake,nullptr);
                if(diagnostics)fprintf(stderr,"bt4: Cloudflare opening websocket\n");
                authAt=now;heartbeat=now+20000;
                }
            }else{identityReady=false;fprintf(stderr,"bt4: Cloudflare identity unavailable HTTP=%ld; retrying without replacing the account\n",lastHttpStatus);state.status=-1;retry=now+(lastHttpStatus==429?60000:std::min(30000u,2000u<<std::min(4u,authFailures++)));}
        }
        if(socket&&socket->status<0){disconnect();continue;}
        if(socket&&socket->status==1&&!authSent){socket->text(Sj{{"op","authenticate"},{"access_token",identities[2].access}}.dump());authSent=true;authAt=now;if(diagnostics)fprintf(stderr,"bt4: Cloudflare socket authentication queued\n");}
        if(socket&&authSent){
            VoiceWsMessage packet;
            while(socket->read(packet)){
                if(packet.binary)continue;std::string raw(packet.bytes.begin(),packet.bytes.end());if(raw=="pong")continue;
                auto e=Sj::parse(raw,nullptr,false);if(!e.is_object())continue;auto event=str(e,"event");auto body=e.find("body");if(body==e.end()||!body->is_object())continue;
                cloudRecordBan(*body);
                if(diagnostics)fprintf(stderr,"bt4: Cloudflare event=%s consumer=%d serial=%u error=%s\n",event.c_str(),e.value("consumer",-1),e.value("serial",0u),str(*body,"error").c_str());
                if(event=="bt4.ready"){
                    ready=true;state.status=1;failures=0;
                    for(int c=0;c<3;c++)emit(c,{{"event",event},{"body",*body}});
                }else if(event=="reply"){
                    auto c=e.find("consumer"),s=e.find("serial");if(c==e.end()||s==e.end()||!c->is_number_integer()||!s->is_number_unsigned())continue;
                    auto it=pending.find(key(c->get<int>(),s->get<unsigned>()));if(it==pending.end())continue;
                    Job j=std::move(it->second.first);pending.erase(it);complete(j,*body);
                }else if(event=="bt4.signal"){
                    auto channel=str(*body,"channel");int c=channel=="duel"?0:channel=="tag"?1:channel=="voice"?2:-1;
                    if(c>=0)emit(c,{{"event",event},{"body",*body}});
                }else if(event=="bt4.room"||event=="bt4.closed"){
                    for(int c=0;c<3;c++)emit(c,{{"event",event},{"body",*body}});
                }
            }
        }
        if(socket&&authSent&&!ready&&now>authAt+12000){disconnect();continue;}
        if(ready&&now>=heartbeat){socket->text("ping");heartbeat=now+20000;}
        if(ready&&now>=identities[2].renewAt){
            if(cloudAuthenticate()){socket->text(Sj{{"op","authenticate"},{"access_token",identities[2].access}}.dump());heartbeat=now+20000;}
            else{identityReady=false;disconnect();continue;}
        }
        bool expired=false;for(const auto &p:pending)if(now>p.second.second+12000){expired=true;break;}
        if(expired){disconnect();continue;}
        transfer.poll(identityReady);
        Job job;bool have=false;
        // A proxy may permit HTTPS but reject WebSocket upgrades. Retained
        // descriptors/signals make that fallback usable without lost offers.
        bool httpFallback=!ready&&identityReady&&!identities[2].access.empty()&&(forceHttp||now<httpOnlyUntil||now>=authAt+3000);
        if(pending.size()<24){std::lock_guard<std::mutex> guard(state.lock);
            auto it=std::find_if(state.jobs.begin(),state.jobs.end(),[&](const Job &j){return j.notBefore<=now&&(ready||httpFallback);});
            if(it!=state.jobs.end()){job=std::move(*it);state.jobs.erase(it);have=true;}}
        if(have){
            if(!current(job)&&job.op!="leave"&&job.op!="cancel"&&job.op!="ranked_report"&&job.op!="match_report"&&
               job.op!="dios_tube_submit"&&job.op!="dios_tube_preview_save")continue;
            if(job.expires&&now>=job.expires){complete(job,Sj{{"error","TIMEOUT"}});continue;}
            if(bt4route::admission(job.op)&&Update_OnlineRequired()){complete(job,Sj{{"error","UPDATE_REQUIRED"}});continue;}
            if(bt4route::admission(job.op))job.args["_client"]={{"version",BT4_CANONICAL_VERSION},{"capability",2}};
            const bool profileTransfer=job.op=="profile_card_save"||job.op=="profile_media_save"||job.op=="profile_media_get";
            const bool replayTransfer=job.op=="dios_tube_submit"||job.op=="dios_tube_fetch";
            const bool clipTransfer=job.op=="dios_tube_preview_save"||job.op=="dios_tube_preview_get";
            if(httpFallback||profileTransfer||replayTransfer||clipTransfer){
                const char *path=clipTransfer?"/v5/dios-tube/preview":replayTransfer?"/v5/dios-tube/replay":
                    job.op=="profile_media_save"&&(job.args.contains("animation")||job.args.contains("detail"))?"/v5/profile/media":"/v5/api";
                Sj body;
                long lastHttpStatus=0;
                identityReady=cloudAuthenticate(&lastHttpStatus);
                bool ok=identityReady&&http(path,{{"op",job.op},{"args",job.args}},true,body,false,cloudHost,&identities[2].access,false,&lastHttpStatus);
                if(!ok&&lastHttpStatus==401&&body.is_object()&&str(body,"error")=="AUTH_REQUIRED"){
                    identities[2].access.clear();identities[2].renewAt=0;
                    identityReady=cloudAuthenticate(&lastHttpStatus);
                    ok=identityReady&&http(path,{{"op",job.op},{"args",job.args}},true,body,false,cloudHost,&identities[2].access,false,&lastHttpStatus);
                }
                if(!ok&&!body.is_object())body={{"error","SIGNALING_UNAVAILABLE"}};
                if(diagnostics&&job.op.rfind("dios_tube_",0)==0)
                    fprintf(stderr,"bt4: replay HTTPS operation=%s status=%ld success=%d\n",job.op.c_str(),lastHttpStatus,ok);
                complete(job,body);
                if(!profileTransfer&&!replayTransfer&&!clipTransfer)state.status=ok?1:-1;
            }else{
            socket->text(Sj{{"op",job.op},{"args",job.args},{"serial",job.serial},{"consumer",job.consumer}}.dump());
            if(diagnostics)fprintf(stderr,"bt4: Cloudflare command=%s consumer=%d serial=%u\n",job.op.c_str(),job.consumer,job.serial);
            pending[key(job.consumer,job.serial)]={std::move(job),now};
            }
        }
        if(httpFallback&&now>=pollAt){
            pollAt=now+2000;
            for(int c=0;c<2;c++)if(searching[c]){
                Sj body;const bool ok=http("/v5/api",{{"op","get"},{"args",Sj::object()}},true,body,false,cloudHost,&identities[2].access);
                cloudRecordBan(body);
                if(ok&&!str(body,"generation").empty()){
                    searching[c]=false;pin(str(body,"generation"));emit(c,{{"event","bt4.room"},{"body",body}});
                }
            }
        }
        SDL_WaitSemaphoreTimeout(state.wake,have?0:20);
    }
    socket.reset();state.status=0;return 0;
}

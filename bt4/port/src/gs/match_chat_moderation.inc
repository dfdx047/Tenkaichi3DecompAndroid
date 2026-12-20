// The P2P chat and the signaling connection never wait on moderation HTTP.
struct MatchChatRequest {
    std::string path,player;
    Sj body;
};
struct {
    std::mutex lock;
    std::deque<MatchChatRequest> queue;
    SDL_Semaphore *wake=nullptr;
    SDL_Thread *thread=nullptr;
    bool stopping=false;
    std::string player;
    int64_t mute=0;
    Uint64 nextCheck=0;
} moderation;

static std::string matchChatEscape(const char *value){
    std::string encoded;
    constexpr char hex[]="0123456789ABCDEF";
    for(const unsigned char *p=reinterpret_cast<const unsigned char *>(value);*p;++p){
        unsigned char c=*p;
        if((c>='a'&&c<='z')||(c>='A'&&c<='Z')||(c>='0'&&c<='9')||c=='-'||c=='.'||c=='_'||c=='~')
            encoded+=char(c);
        else {encoded+='%';encoded+=hex[c>>4];encoded+=hex[c&15];}
    }
    return encoded;
}

static int matchChatEntry(void*){
    for(;;){
        SDL_WaitSemaphore(moderation.wake);
        MatchChatRequest job;
        {
            std::lock_guard<std::mutex> guard(moderation.lock);
            if(moderation.stopping)return 0;
            job=std::move(moderation.queue.front());
            moderation.queue.pop_front();
        }
        const bool status=job.body.is_null();
        Sj reply;
        long lastHttpStatus=0;
        const bool ok=http(job.path,job.body,false,reply,true,"bt4-match-chat-log.mellamannau22.workers.dev",nullptr,status,&lastHttpStatus);
        if(job.path=="/v5/report")continue;
        if(!reply.is_object())continue;
        const auto muted=reply.find("muted");
        const bool accepted=status&&ok&&muted!=reply.end()&&muted->is_boolean();
        const bool denied=!status&&lastHttpStatus==403&&str(reply,"error")=="MUTED";
        if(!accepted&&!denied)continue;
        int64_t until=0;
        if(denied||*muted==true){
            const auto expires=reply.find("until");
            if(expires==reply.end()||(!expires->is_null()&&!expires->is_number_integer()))continue;
            until=expires->is_null()?-1:expires->get<int64_t>();
            if(until!=-1&&until<=0)continue;
        }
        std::lock_guard<std::mutex> guard(moderation.lock);
        if(moderation.player==job.player)moderation.mute=until;
    }
}
static void stopMatchChat(){
    {
        std::lock_guard<std::mutex> guard(moderation.lock);
        moderation.stopping=true;
        SDL_SignalSemaphore(moderation.wake);
    }
    SDL_WaitThread(moderation.thread,nullptr);
    SDL_DestroySemaphore(moderation.wake);
}

static void queueMatchChatLocked(MatchChatRequest job){
    if(moderation.stopping||moderation.queue.size()>=16)return;
    if(!moderation.thread){
        moderation.wake=SDL_CreateSemaphore(0);
        if(!moderation.wake)return;
        moderation.thread=SDL_CreateThread(matchChatEntry,"BT4 chat moderation",nullptr);
        if(!moderation.thread){
            SDL_DestroySemaphore(moderation.wake);
            moderation.wake=nullptr;
            return;
        }
        atexit(stopMatchChat);
    }
    moderation.queue.push_back(std::move(job));
    SDL_SignalSemaphore(moderation.wake);
}

static void queueMatchChat(MatchChatRequest job){
    std::lock_guard<std::mutex> guard(moderation.lock);
    queueMatchChatLocked(std::move(job));
}

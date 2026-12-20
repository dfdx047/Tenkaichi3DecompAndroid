// Keeping the game thread fast on a phone (Android only; elsewhere these do nothing).
//
// PerformanceHint: Android's performance hints (ADPF, Android 13 and later). Each field the game thread
// reports how long its work took against the field's length, so the system keeps it on fast cores at a
// fitting clock instead of guessing from load. Looked up at run time: the app also runs on Android 10,
// where there is no such API and nothing is reported.
//
// The target loosens while the phone is warm and asks for power efficiency while it is hot (the phone's thermal
// forecast, read every 2 s on a thread of its own, as BT3's and BT4's gs_adpf.c do): a target held tight kept the
// clocks up and heated phones over long sessions (1.1.0). The forecast is read without a session too (Android 11 and
// 12, or the system gave none): the log then still says when the phone got warm or hot.
//
// pinToFastCores: the calling thread is kept off the slowest cluster (the efficiency cores), where a field's
// work cannot finish in time; the scheduler still chooses among the others.
#pragma once
#include <atomic>
#include <cstdint>
#ifdef __ANDROID__
#include <dlfcn.h>
#include <sched.h>
#include <unistd.h>
#include <cmath>
#include <cstdio>
#include <fstream>
#include <thread>
#include <chrono>
#include <string>
#include <vector>
#endif

// The thread that takes the renderer's GIF packets ("render_thread", gs/hw/hw_gs_mirror.cpp), once it runs: its work
// is on the frame's critical path (the game thread waits for it at every flip), so it joins the game thread's hint
// session. 0: none (or "render_boost = 0" in user/android).
inline std::atomic<int> bt2_render_tid{0};

// The phone's heat as PerformanceHint's thermal thread last read it: 0 cool, 1 warm, 2 hot (global, so the thread,
// detached, never points into a PerformanceHint that is gone).
inline std::atomic<int> bt2_heat{0};

class PerformanceHint {
public:
    PerformanceHint()=default;
    PerformanceHint(const PerformanceHint&)=delete;
    PerformanceHint& operator=(const PerformanceHint&)=delete;
#ifdef __ANDROID__
    ~PerformanceHint() {if(session_ && close_)close_(session_);}
    // A session for the calling thread, `target_ns` per field (once; nothing when the system has no hints).
    void start(std::int64_t target_ns) {
        if(tried_)return;
        tried_=true;
        void* android=dlopen("libandroid.so",RTLD_NOW|RTLD_NOLOAD);
        if(!android)android=dlopen("libandroid.so",RTLD_NOW);
        if(!android)return;
        const auto manager=reinterpret_cast<void*(*)()>(dlsym(android,"APerformanceHint_getManager"));
        const auto create=reinterpret_cast<void*(*)(void*,const std::int32_t*,std::size_t,std::int64_t)>(dlsym(android,"APerformanceHint_createSession"));
        report_=reinterpret_cast<int(*)(void*,std::int64_t)>(dlsym(android,"APerformanceHint_reportActualWorkDuration"));
        close_=reinterpret_cast<void(*)(void*)>(dlsym(android,"APerformanceHint_closeSession"));
        set_threads_=reinterpret_cast<int(*)(void*,const std::int32_t*,std::size_t)>(dlsym(android,"APerformanceHint_setThreads")); // (Android 14)
        if(!manager || !create || !report_ || !close_) {watchHeat(android,false);return;} // Android before 13.
        void* hints=manager();
        threads_[0]=std::int32_t(gettid());
        added_=bt2_render_tid.load();
        if(added_)threads_[1]=added_;
        session_=hints?create(hints,threads_,added_?2:1,target_ns):nullptr;
        if(!session_ && added_ && hints) { // (the second thread refused: the game's alone, as before)
            session_=create(hints,threads_,1,target_ns);
            added_=-1;
        }
        std::fprintf(stderr,"Performance hints: %s\n",session_?(added_>0?"on (game thread and render thread)":"on (game thread)"):"not available");
        if(session_) {
            target_=target_ns;
            update_=reinterpret_cast<int(*)(void*,std::int64_t)>(dlsym(android,"APerformanceHint_updateTargetWorkDuration"));
            efficient_=reinterpret_cast<int(*)(void*,bool)>(dlsym(android,"APerformanceHint_setPreferPowerEfficiency")); // (Android 15)
        }
        watchHeat(android,session_ && update_);
    }
    void report(std::int64_t actual_ns) {
        if(!session_)return;
        // The render thread started after the session was made: added where the system allows it (Android 14 and later).
        if(!added_ && set_threads_) {
            if(const int tid=bt2_render_tid.load()) {
                threads_[1]=tid;
                added_=set_threads_(session_,threads_,2)==0?tid:-1;
                std::fprintf(stderr,"Performance hints: render thread %s\n",added_>0?"added":"not added");
            }
        }
        const int heat=bt2_heat.load();
        if(heat!=applied_) { // (thermal: the target looser while warm or hot, power efficiency while hot)
            if(update_)update_(session_,heat==2?target_*3/2:heat==1?target_*5/4:target_);
            if(efficient_ && (heat==2)!=(applied_==2))efficient_(session_,heat==2);
            applied_=heat;
        }
        if(actual_ns>0)report_(session_,actual_ns);
    }
private:
    // The thermal thread (AThermal: Android 11 and later), once, with or without a session; `told`: a session takes
    // the heat (report), else it is only written to the log.
    static void watchHeat(void* android,bool told) {
        const auto acquire=reinterpret_cast<void*(*)()>(dlsym(android,"AThermal_acquireManager"));
        const auto status=reinterpret_cast<int(*)(void*)>(dlsym(android,"AThermal_getCurrentThermalStatus"));
        const auto headroom=reinterpret_cast<float(*)(void*,int)>(dlsym(android,"AThermal_getThermalHeadroom"));
        if(!acquire || (!status && !headroom))return;
        std::thread([acquire,status,headroom,told] {
            void* m=acquire();
            if(!m)return;
            for(;;) {
                const float h=headroom?headroom(m,10):-1.0f;
                const int st=status?status(m):-1;
                int level=bt2_heat.load();
                if(!std::isnan(h) && h>=0.0f)
                    level=h>=0.95f?2:h>=0.80f?(level==2 && h>=0.88f?2:1):level>=1 && h>=0.70f?1:0;
                else if(st>=0)level=0;
                if(st>=3)level=2;else if(st==2 && level<1)level=1;
                if(level!=bt2_heat.load()) {
                    std::fprintf(stderr,"Performance hints: the phone is %s (thermal headroom %.2f, status %d)\n",
                                 !told?(level==2?"hot: no session to tell":level==1?"warm: no session to tell":"cool again: no session to tell"):
                                 level==2?"hot: power efficiency, target x1.5":level==1?"warm: target x1.25":"cool again: target as set",double(h),st);
                    bt2_heat.store(level);
                }
                std::this_thread::sleep_for(std::chrono::seconds(2));
            }
        }).detach();
    }
    void* session_=nullptr;bool tried_=false;
    std::int32_t threads_[2]={};int added_=0; // the render thread's id once in the session; -1 refused
    int (*report_)(void*,std::int64_t)=nullptr;void (*close_)(void*)=nullptr;
    int (*set_threads_)(void*,const std::int32_t*,std::size_t)=nullptr;
    int (*update_)(void*,std::int64_t)=nullptr;int (*efficient_)(void*,bool)=nullptr;
    std::int64_t target_=0;int applied_=0; // applied_: the bt2_heat the session was last set for
#else
    void start(std::int64_t) {}
    void report(std::int64_t) {}
#endif
};

inline void pinToFastCores(const char* who="Game thread") {
#ifdef __ANDROID__
    // Each CPU's top clock (cpufreq); the slowest distinct one is the efficiency cluster.
    std::vector<long> top;
    for(int cpu=0;cpu<CPU_SETSIZE;++cpu) {
        std::ifstream in("/sys/devices/system/cpu/cpu"+std::to_string(cpu)+"/cpufreq/cpuinfo_max_freq");
        long khz=0;
        if(!(in>>khz))break;
        top.push_back(khz);
    }
    if(top.empty())return;
    long slowest=top[0],fastest=top[0];
    for(const long khz:top) {slowest=khz<slowest?khz:slowest;fastest=khz>fastest?khz:fastest;}
    if(slowest==fastest)return; // One cluster: nothing to avoid.
    cpu_set_t set;CPU_ZERO(&set);
    std::string chosen;
    for(std::size_t cpu=0;cpu<top.size();++cpu)
        if(top[cpu]>slowest) {CPU_SET(int(cpu),&set);chosen+=(chosen.empty()?"":",")+std::to_string(cpu);}
    const int result=sched_setaffinity(0,sizeof set,&set);
    std::fprintf(stderr,"%s on CPUs %s (efficiency cores at %ld MHz left out)%s\n",who,chosen.c_str(),slowest/1000,result?": refused":"");
#endif
}

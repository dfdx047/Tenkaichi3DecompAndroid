// Holds the run at the game's field rate by the host's clock. Every field has a deadline one period
// after the previous one; the run waits for it once per field, at the moment the field's picture is
// shown (or at the field's end when it shows none), so pictures appear at even intervals whatever
// the work before them took. A field that finishes late is not waited for, and after a long stall
// the deadlines start again from now instead of being caught up in a burst.
// The period can be nudged by a small factor, which is how the sound device's queue is kept level:
// the two clocks differ by a tiny amount, and running the fields a fraction of a percent faster or
// slower follows the device without touching the sound.
#pragma once
#ifdef _WIN32
#ifndef NOMINMAX
#define NOMINMAX
#endif
#ifndef WIN32_LEAN_AND_MEAN
#define WIN32_LEAN_AND_MEAN
#endif
#include <cstdlib>
#include <windows.h>
#include <mmsystem.h>
#include <algorithm>
#include <array>
#include <chrono>
#include <thread>

class FramePacer {
public:
    using Clock=std::chrono::steady_clock;
    static constexpr double field_seconds=1001.0/60000.0; // 59.94 fields per second.
    double waited_seconds=0; // Time spent waiting, for statistics: a field's work is its length minus this.
    unsigned late_fields=0;  // Fields whose deadline had passed when they asked.
    bool free_run=false;     // Fast forward: nothing is waited for; pacing starts afresh when it ends.
    bool loading_run=false;  // Fast loading (host/loading_skip.h): the same, while the game loads in silence.
    bool starting_run=false; // Quick start (probe/quick_start.h): the same, from the start to the main menu.
    bool freeRun() const {return free_run || loading_run || starting_run;}

    FramePacer() {
        timeBeginPeriod(1);
        // A timer that wakes within a fraction of a millisecond where the system has one (Windows 10 1803 on).
        timer_=CreateWaitableTimerExW(nullptr,nullptr,0x00000002 /* high resolution */,TIMER_ALL_ACCESS);
    }
    FramePacer(const FramePacer&)=delete;
    FramePacer& operator=(const FramePacer&)=delete;
    ~FramePacer() {if(timer_)CloseHandle(timer_);timeEndPeriod(1);}

    // The field just waited for something outside the game (an online battle's other player): the deadlines from the
    // next field on move later by `shift`, so the fields keep their pace instead of hurrying to make up the wait (which
    // would only bring the next wait sooner). A shift of the wait and a little more puts the next arrivals ahead of
    // their need, so their spread no longer reaches the pictures.
    void delayBy(Clock::duration shift) {if(started_)deadline_+=shift;}
    // A new field begins: its deadline is one period after the last one. `factor` scales the period
    // (within 1%).
    void fieldStarted(double factor=1.0) {
        const auto period=std::chrono::duration_cast<Clock::duration>(std::chrono::duration<double>(field_seconds*std::clamp(factor,0.99,1.01)));
        const auto now=Clock::now();
        if(!started_ || now-deadline_>4*period) {deadline_=now;started_=true;} // First field, or a stall: start over.
        deadline_+=period;period_=period;waited_=false;
    }
    // Before a picture is shown ahead of its deadline (the deadline is still waited for after it): waits to
    // the same moment in every field, so pictures stay evenly spaced, as early as they are usually ready.
    // The game read its input at the field's start, so this takes the time a picture sat waiting for its
    // deadline out of the delay between a button and the screen. The moment is when 99% of the last 120
    // pictures were ready, plus a millisecond; a later picture is shown when it is ready.
    // `ready`: when the picture was ready (60 fps: when its in-between picture was). Returns when it is shown.
    Clock::time_point waitToShow(Clock::time_point ready_at=Clock::now()) {
        if(freeRun() || !started_ || waited_)return Clock::now();
        const auto field_start=deadline_-period_;
        const auto ready=std::clamp(ready_at-field_start,Clock::duration::zero(),period_);
        ready_[ready_next_++%ready_.size()]=ready;ready_count_=std::min<std::size_t>(ready_count_+1,ready_.size());
        auto recent=ready_;std::sort(recent.begin(),recent.begin()+ready_count_);
        const auto usual=recent[std::min(ready_count_-1,ready_count_*99/100)]+std::chrono::milliseconds(1);
        waitUntil(field_start+std::min(usual,period_));
        return Clock::now();
    }
    Clock::duration period() const {return period_;}
    Clock::time_point deadline() const {return deadline_;}
    // How far ahead of their deadline pictures are shown now (statistics).
    double showAheadSeconds() const {
        if(!ready_count_)return 0;
        auto recent=ready_;std::sort(recent.begin(),recent.begin()+ready_count_);
        return std::chrono::duration<double>(period_-std::min(recent[std::min(ready_count_-1,ready_count_*99/100)]+std::chrono::milliseconds(1),period_)).count();
    }
    // Waits for the current field's deadline, once per field (a second call in the same field returns at once).
    // How far past the current field's deadline the run is now (0 when it is not due yet): BT3's renderer leaves
    // a picture out when this is over a field (gs/hw/hw_gs_mirror.h).
    double lateSeconds() const {
        if(!started_)return 0;
        const auto now=Clock::now();
        return now>deadline_?std::chrono::duration<double>(now-deadline_).count():0;
    }
    void wait() {
        if(freeRun()) {started_=false;return;}
        if(!started_ || waited_)return;
        waited_=true;
        if(Clock::now()>=deadline_) {++late_fields;return;}
        waitUntil(deadline_);
    }
    // Whether this field's picture is shown: always at the game's speed; in fast forward only when a
    // field period has passed since the last one shown, so the run does not spend its time reading
    // back and drawing pictures nobody can see.
    bool pictureDue() {
        if(!freeRun())return true;
        const auto now=Clock::now();
        if(now-last_picture_<std::chrono::duration<double>(field_seconds))return false;
        last_picture_=now;return true;
    }

private:
    void waitUntil(Clock::time_point target) {
        const auto begin=Clock::now();
        for(auto now=begin;now<target;now=Clock::now()) {
            const auto left=target-now;
            // With 8 logical processors or more the wait's last 6 ms keep the game's core awake, spinning instead of
            // sleeping. A core that sleeps between the game's bursts (Windows' Balanced plan) starts the next one slowly:
            // in a 60 fps fight 12% of the flips came late in their field, the same VIF1 work taking 13 ms instead of 3,
            // and every picture was held for them (docs/plans/graphics/HIGH_FRAME_RATE_PLAN.md, 2026-11-03). Spinning
            // only the last 6 ms keeps them on time as a whole wait's spin did (late by over 4 ms: 0.1% against 9.5%
            // sleeping, 3 ms 0.9%), for 0.67 of a core on the game's thread instead of 0.98. It does not yield the core
            // (a yield can lose it for a whole time slice, past the deadline); fewer processors keep the sleeping wait,
            // which leaves the core to the port's other threads. BT2_PACER_SLEEP=1: the sleeping wait everywhere;
            // BT2_PACER_SPIN_US=<n>: another spin window.
            static const bool spins=!std::getenv("BT2_PACER_SLEEP") && std::thread::hardware_concurrency()>=8;
            static const auto spin_window=std::chrono::microseconds(std::getenv("BT2_PACER_SPIN_US")?std::stol(std::getenv("BT2_PACER_SPIN_US")):6000);
            if(spins && left<=spin_window) {YieldProcessor();continue;}
            const auto sleep=spins?left-spin_window:left-std::chrono::microseconds(200); // Up to the spin, or near the target.
            if(timer_ && sleep>std::chrono::microseconds(100)) {
                LARGE_INTEGER due;due.QuadPart=-std::chrono::duration_cast<std::chrono::nanoseconds>(sleep).count()/100;
                if(SetWaitableTimer(timer_,&due,0,nullptr,nullptr,FALSE))WaitForSingleObject(timer_,INFINITE);
            } else if(!timer_ && left>std::chrono::milliseconds(2))Sleep(1);
            else YieldProcessor(); // The last fraction of a millisecond.
        }
        waited_seconds+=std::chrono::duration<double>(Clock::now()-begin).count();
    }
    HANDLE timer_=nullptr;Clock::time_point deadline_{},last_picture_{};bool started_=false,waited_=false;
    Clock::duration period_{};
    std::array<Clock::duration,120> ready_{};std::size_t ready_next_=0,ready_count_=0; // When recent pictures were ready in their fields.
};
#else
#include "host/sdl/android_performance.h"
#include <algorithm>
#include <chrono>
#include <cstdlib>
#include <thread>
#include <atomic>
#include <array>

// The same clock elsewhere (Android, Linux): the system's sleep is already fine-grained, so the wait
// sleeps to within a millisecond of the deadline and yields for the rest. On Android each field's work
// (its length less the wait) is reported to the system's performance hints (host/sdl/android_performance.h).
// Fast forward asked from outside the pacer: the online library runs a session's start-up without waiting for the clock.
inline std::atomic<bool> bt2_fast_forward{false};

class FramePacer {
public:
    using Clock=std::chrono::steady_clock;
    static constexpr double field_seconds=1001.0/60000.0; // 59.94 fields per second.
    double waited_seconds=0;
    unsigned late_fields=0;
    bool free_run=false;
    bool loading_run=false;  // Fast loading (host/loading_skip.h): nothing waited for while the game loads in silence.
    bool starting_run=false; // Quick start (probe/quick_start.h): the same, from the start to the main menu.
    bool fast() const {return free_run || bt2_fast_forward.load(std::memory_order_relaxed);}
    bool freeRun() const {return fast() || loading_run || starting_run;}
    void delayBy(Clock::duration shift) {if(started_)deadline_+=shift;}
    Clock::duration period() const {return period_;}
    Clock::time_point deadline() const {return deadline_;}
    // As the Windows pacer's (above): before a picture shown ahead of its deadline, waits to the moment 99% of the last
    // 120 pictures were ready in their fields, plus a millisecond. Returns when it is shown.
    Clock::time_point waitToShow(Clock::time_point ready_at=Clock::now()) {
        if(freeRun() || !started_ || waited_)return Clock::now();
        const auto field_start=deadline_-period_;
        const auto ready=std::clamp(ready_at-field_start,Clock::duration::zero(),period_);
        ready_[ready_next_++%ready_.size()]=ready;ready_count_=std::min<std::size_t>(ready_count_+1,ready_.size());
        auto recent=ready_;std::sort(recent.begin(),recent.begin()+ready_count_);
        const auto usual=recent[std::min(ready_count_-1,ready_count_*99/100)]+std::chrono::milliseconds(1);
        const auto target=field_start+std::min(usual,period_);
        if(Clock::now()<target)std::this_thread::sleep_until(target);
        return Clock::now();
    }
    double showAheadSeconds() const {
        if(!ready_count_)return 0;
        auto recent=ready_;std::sort(recent.begin(),recent.begin()+ready_count_);
        return std::chrono::duration<double>(period_-std::min(recent[std::min(ready_count_-1,ready_count_*99/100)]+std::chrono::milliseconds(1),period_)).count();
    }

    void fieldStarted(double factor=1.0) {
        const auto period=std::chrono::duration_cast<Clock::duration>(std::chrono::duration<double>(field_seconds*std::clamp(factor,0.99,1.01)));
        const auto now=Clock::now();
        // The work is reported for two fields together, against four fifths of their time. Field by field, the game's
        // computing (30 a second) fell in one field and the next had almost none: half the reports said 1 to 8 ms of
        // 16.7, and the system kept the game thread near 780 MHz while the other half ran 35 to 130 ms (Poco X6 Pro,
        // Dimensity 8300: 26 pictures a second and 43% speed in the demo's fight; without the hints 60 and 100%, the
        // thread at 3 GHz). Against the whole time the clocks were lowered until the work filled it (BT3's engine,
        // port/src/gs/gs_core.c), with nothing left for a heavier field.
        hint_.start(std::chrono::duration_cast<std::chrono::nanoseconds>(std::chrono::duration<double>(field_seconds*2*4/5)).count());
        if(field_start_!=Clock::time_point{}) {
            pair_work_+=now-field_start_-field_waited_;
            if(++pair_fields_==2) {
                hint_.report(std::chrono::duration_cast<std::chrono::nanoseconds>(pair_work_).count());
                pair_work_={};pair_fields_=0;
            }
        }
        field_start_=now;field_waited_={};
        // More than four fields behind: the debt is held at four fields (no longer burst than that to catch up
        // after a load), not dropped. Dropped, the fields after a slow one were paced as if the run were on time:
        // in a fight's slow stretches the game thread slept 1 to 4 ms a frame while the game ran at 70 to 90% of
        // its speed (measured), and the time dropped was never made up. Held, a slow field is followed by fields
        // that do not wait until the run is back on the grid. The game's own timing is untouched: it still counts
        // fields; only when the host waits changes. (BT2_PERF_BASELINE: the earlier rule, the debt dropped and the
        // field due a whole field from now, to measure against.)
        static const bool baseline=std::getenv("BT2_PERF_BASELINE")!=nullptr;
        if(!started_) {deadline_=now-period;started_=true;}
        else if(now-deadline_>4*period) deadline_=baseline?now:now-4*period;
        deadline_+=period;period_=period;waited_=false;
    }
    // How far past the current field's deadline the run is now (0 when it is not due yet): BT3's renderer leaves
    // a picture out when this is over a field (gs/hw/hw_gs_mirror.h).
    double lateSeconds() const {
        if(!started_)return 0;
        const auto now=Clock::now();
        return now>deadline_?std::chrono::duration<double>(now-deadline_).count():0;
    }
    void wait() {
        if(freeRun()) {started_=false;return;}
        if(!started_ || waited_)return;
        waited_=true;
        const auto begin=Clock::now();
        if(begin>=deadline_) {++late_fields;return;}
        // Sleeps to within 200 us of the deadline and yields only for that rest. The kernel's sleep on a phone wakes
        // within about 50 us (the timer slack of a foreground app); the earlier margin of a whole millisecond left
        // the game thread spinning on yield for up to 1 ms of every 16.7 ms field, about 6% of a big core turned
        // into heat for nothing (BT3's pacing sleeps the whole wait, port/src/plat_stub.c).
        if(deadline_-begin>std::chrono::microseconds(200))std::this_thread::sleep_until(deadline_-std::chrono::microseconds(200));
        while(Clock::now()<deadline_)std::this_thread::yield();
        const auto end=Clock::now();
        field_waited_+=end-begin;
        waited_seconds+=std::chrono::duration<double>(end-begin).count();
    }
    bool pictureDue() {
        if(!freeRun())return true;
        const auto now=Clock::now();
        if(now-last_picture_<std::chrono::duration<double>(field_seconds))return false;
        last_picture_=now;return true;
    }

private:
    Clock::time_point deadline_{},last_picture_{};bool started_=false,waited_=false;
    Clock::duration period_{};
    std::array<Clock::duration,120> ready_{};std::size_t ready_next_=0,ready_count_=0;
    PerformanceHint hint_;Clock::time_point field_start_{};Clock::duration field_waited_{},pair_work_{};int pair_fields_=0;
};
#endif

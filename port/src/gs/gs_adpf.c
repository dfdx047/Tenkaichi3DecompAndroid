/*
 * Android's performance hints (ADPF, APerformanceHint: Android 13 and newer), as the ARMSX2 emulator uses them
 * (pcsx2/PerformanceMetrics.cpp): the engine tells the system how long each frame's work took and how long it may
 * take. Without them the CPU governor sees a thread that works for a few milliseconds and then sleeps, and lowers the
 * clocks; the next heavy frame (a special attack, a transformation) then runs slow until the clocks come back. With
 * them the system keeps the clocks where the frames need them, and lowers them where the frames are light.
 *
 * Loaded from libandroid.so by name, so the engine still starts on Android 10 to 12 (there it does nothing). Setting
 * "adpf" (bt3_settings.txt): 1 on (default), 0 off; BT3_ADPF=0 turns it off for a test.
 *
 * The targets are tighter than the frame (gs_core.c: two thirds with smooth motion), which keeps the clocks up; over a
 * long session that heated phones (players' reports, 1.1.0). So the phone's own thermal forecast (AThermal, Android
 * 11+: the headroom, 1.0 = about to throttle; Android 11: the status) is read every 2 seconds on a thread of its own,
 * and the targets loosen while the phone is warm, and ask for power efficiency (Android 15+) while it is hot: the
 * governor then lowers the clocks before the system throttles them. BT3_ADPF_THERMAL=0 turns that off for a test.
 * The watch runs without a session too (hints off, Android 11 and 12, or the system gave none, as on a TECNO KI5k and
 * a moto g31): the log then still says when the phone got warm or hot, which a report of a slow fight needs.
 */
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>

#ifdef __ANDROID__
#include <dlfcn.h>
#include <pthread.h>
#include <sys/resource.h>
#include <sys/syscall.h>
#include <unistd.h>

extern int Port_Setting(const char *name, int def); /* plat_settings.c */

typedef struct APerformanceHintManager APerformanceHintManager;
typedef struct APerformanceHintSession APerformanceHintSession;

static APerformanceHintManager *(*pGetManager)(void);
static APerformanceHintSession *(*pCreateSession)(APerformanceHintManager *, const int32_t *, size_t, int64_t);
static int (*pReportActual)(APerformanceHintSession *, int64_t);
static int (*pUpdateTarget)(APerformanceHintSession *, int64_t);
static int (*pPreferEfficiency)(APerformanceHintSession *, int); /* (Android 15+, NULL before) */
static APerformanceHintSession *sSession;
static int sState; /* 0 not tried yet, 1 running, -1 not available or off */
static int64_t sTarget;
static int32_t sTid;
static int32_t sRenderTid; /* the render thread's (GsAdpf_AddThread), 0 without it */
static volatile int sHeat;  /* thermal_watch: 0 cool, 1 warm (targets x5/4), 2 hot (x3/2 and power efficiency) */
static int sHeatApplied;    /* the level the session was last told of (the frame's thread) */

/* The phone's thermal forecast every 2 seconds, on its own thread at a low priority (each read is a call into the
   system: not on the frame's thread). With hysteresis: warm from a headroom of 0.80 until it is under 0.70 again, hot
   from 0.95 until under 0.88; the status (SEVERE and above: hot, MODERATE: at least warm) where there is no headroom
   or it says more. */
static void *thermal_watch(void *arg) {
    void *lib = arg;
    void *(*acquire)(void) = (void *(*)(void))dlsym(lib, "AThermal_acquireManager");
    int (*status)(void *) = (int (*)(void *))dlsym(lib, "AThermal_getCurrentThermalStatus");
    float (*headroom)(void *, int) = (float (*)(void *, int))dlsym(lib, "AThermal_getThermalHeadroom");
    void *m = acquire != NULL ? acquire() : NULL;

    setpriority(PRIO_PROCESS, 0, 10);
    if (m == NULL || (status == NULL && headroom == NULL)) {
        return NULL;
    }
    for (;;) {
        float h = headroom != NULL ? headroom(m, 10) : -1.0f;
        int st = status != NULL ? status(m) : -1, level = sHeat;
        if (h == h && h >= 0.0f) { /* (NaN: no forecast this time) */
            level = h >= 0.95f ? 2 : h >= 0.80f ? (level == 2 && h >= 0.88f ? 2 : 1) : level >= 1 && h >= 0.70f ? 1 : 0;
        } else if (st >= 0) {
            level = 0;
        }
        if (st >= 3) {
            level = 2;
        } else if (st == 2 && level < 1) {
            level = 1;
        }
        if (level != sHeat) {
            fprintf(stderr, "bt3: performance hints: the phone is %s (thermal headroom %.2f, status %d): %s\n",
                    level == 2 ? "hot" : level == 1 ? "warm" : "cool again", (double)h, st,
                    sState != 1 ? "no session to tell" :
                    level == 2 ? "asking for power efficiency, targets x1.5" : level == 1 ? "targets x1.25" : "targets as set");
            sHeat = level;
        }
        sleep(2);
    }
    return NULL;
}

/* (once, from adpf_start, with or without a session: AThermal is Android 11's, the hints Android 13's) */
static void thermal_start(void *lib) {
    const char *t = getenv("BT3_ADPF_THERMAL");
    pthread_t th;
    pthread_attr_t at;
    if (t != NULL && atoi(t) == 0) {
        return;
    }
    pthread_attr_init(&at);
    pthread_attr_setdetachstate(&at, PTHREAD_CREATE_DETACHED);
    if (pthread_create(&th, &at, thermal_watch, lib) != 0) {
        fprintf(stderr, "bt3: performance hints: no thermal watch\n");
    }
    pthread_attr_destroy(&at);
}

/* The render thread (gs_core.c), from itself as it starts: it does half of each frame's work beside the game's
   thread, so the session covers it too, or the governor keeps that thread's core slow. Called before the first
   frame (the game's thread waits for the render thread to start). */
void GsAdpf_AddThread(void) {
    sRenderTid = (int32_t)syscall(SYS_gettid);
}

static void adpf_start(int64_t target) {
    void *lib;
    APerformanceHintManager *m;
    const char *e = getenv("BT3_ADPF");
    sState = -1;
    lib = dlopen("libandroid.so", RTLD_NOW | RTLD_LOCAL);
    if (lib == NULL) {
        return;
    }
    if ((e != NULL && atoi(e) == 0) || (e == NULL && Port_Setting("adpf", 1) == 0)) {
        fprintf(stderr, "bt3: performance hints: off\n");
        thermal_start(lib);
        return;
    }
    pGetManager = (APerformanceHintManager * (*)(void)) dlsym(lib, "APerformanceHint_getManager");
    pCreateSession = (APerformanceHintSession * (*)(APerformanceHintManager *, const int32_t *, size_t, int64_t))
        dlsym(lib, "APerformanceHint_createSession");
    pReportActual = (int (*)(APerformanceHintSession *, int64_t))dlsym(lib, "APerformanceHint_reportActualWorkDuration");
    pUpdateTarget = (int (*)(APerformanceHintSession *, int64_t))dlsym(lib, "APerformanceHint_updateTargetWorkDuration");
    pPreferEfficiency = (int (*)(APerformanceHintSession *, int))dlsym(lib, "APerformanceHint_setPreferPowerEfficiency");
    if (pGetManager == NULL || pCreateSession == NULL || pReportActual == NULL || pUpdateTarget == NULL) {
        fprintf(stderr, "bt3: performance hints: not on this Android version\n");
        thermal_start(lib);
        return;
    }
    m = pGetManager();
    sTid = (int32_t)syscall(SYS_gettid);
    {
        int32_t tids[2] = {sTid, sRenderTid};
        size_t count = sRenderTid != 0 && sRenderTid != sTid ? 2 : 1;
        sSession = m != NULL ? pCreateSession(m, tids, count, target) : NULL;
        if (sSession == NULL && count == 2) { /* (refused with two: the game's thread alone, as before) */
            sSession = pCreateSession(m, tids, 1, target);
            sRenderTid = 0;
        }
    }
    if (sSession == NULL) {
        fprintf(stderr, "bt3: performance hints: the system gave no session\n");
        thermal_start(lib);
        return;
    }
    sTarget = target;
    sState = 1;
    thermal_start(lib);
    if (sRenderTid != 0) {
        fprintf(stderr, "bt3: performance hints: on (threads %d and render %d, %.1f ms a frame)\n", (int)sTid, (int)sRenderTid, (double)target / 1e6);
    } else {
        fprintf(stderr, "bt3: performance hints: on (thread %d, %.1f ms a frame)\n", (int)sTid, (double)target / 1e6);
    }
}

int GsAdpf_ThermalLevel(void) {
    return sHeat;
}

/* One frame's work (without the waiting for the next frame) and the time a frame may take, in nanoseconds. From
   the thread that does the frame's work (always the same one). */
void GsAdpf_Frame(uint64_t workNs, uint64_t targetNs) {
    if (sState == 0) {
        adpf_start((int64_t)targetNs);
    }
    if (sState != 1 || workNs == 0) {
        return;
    }
    {   /* (warm: the targets a quarter looser, hot: half looser and power efficiency; thermal_watch) */
        int heat = sHeat;
        if (heat == 1) {
            targetNs = targetNs * 5 / 4;
        } else if (heat == 2) {
            targetNs = targetNs * 3 / 2;
        }
        if ((heat == 2) != (sHeatApplied == 2) && pPreferEfficiency != NULL) {
            pPreferEfficiency(sSession, heat == 2);
        }
        sHeatApplied = heat;
    }
    /* (a new target only when it really changed: a fight's 2 blanks against a menu's 1, a new pace; not each step of
       a room's pace, every one of which is a call into the system) */
    if (targetNs > 0 && ((int64_t)targetNs > sTarget + sTarget / 16 || (int64_t)targetNs < sTarget - sTarget / 16)) {
        sTarget = (int64_t)targetNs;
        pUpdateTarget(sSession, sTarget);
    }
    if (workNs > 1000000000ull) {
        workNs = 1000000000ull; /* (a load or a pause: not a frame) */
    }
    pReportActual(sSession, (int64_t)workNs);
}
#else
int GsAdpf_ThermalLevel(void) {
    return 0;
}
void GsAdpf_AddThread(void) {
}
void GsAdpf_Frame(uint64_t workNs, uint64_t targetNs) {
    (void)workNs;
    (void)targetNs;
}
#endif

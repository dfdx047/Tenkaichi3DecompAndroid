/*
 * Matchmaking with room codes: the client side of port/matchmaking/worker.js.
 *
 * The lobby (net.c) opens the UDP socket the match will use and hands it over. A thread then:
 *   1. asks a STUN server, from that socket, which address and port the rest of the internet sees it under;
 *   2. tells the Worker (host: "make a room", and then asks every two seconds whether someone has joined; the one who
 *      joins: "join room <code>");
 *   3. ends with the other player's addresses, which the lobby sends its greetings to (both sides at once: that is
 *      what lets the two routers pass each other's packets).
 * The Worker is spoken to over HTTPS with what the system has: WinHTTP on Windows, the curl library on Linux, and
 * failing those the `curl` program (BT3_MATCH_CURL=1 asks for the program). No game data goes that way.
 *
 * BT3_MATCH_URL=<address> names another Worker (one's own; see port/matchmaking/README.md).
 *
 * A program built with a build key (net_sign.c) signs every request to the Worker: three headers, X-BT3-Release,
 * X-BT3-Time and X-BT3-Sign. One built without sends none of them. The request to GitHub (the update check,
 * gs/net_update.c) is never signed.
 */
#include <SDL3/SDL.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <time.h>
#ifdef _WIN32
#include <winsock2.h>
#include <ws2tcpip.h>
#else
#include <arpa/inet.h>
#include <netdb.h>
#include <netinet/in.h>
#include <sys/socket.h>
#include <unistd.h>
#endif

#define MATCH_URL_DEFAULT "" /* legacy HTTP adapter requires an explicit test/operator override */
#include "net_match.h"
#include "match_supabase.h"
#include "../port_release.h"
#include "net_relay.h"
#include "net_sign.h"
#ifdef __ANDROID__
#include "bt4_profile.h"
/* Dragon Rage (Android): BT4's online 1 vs 1 rooms, quick match and Ranked all go through BT4's own Worker
   (port/bt4online-worker: https://bt4-online.rankedmatch.workers.dev), never through the PC's Supabase signaling, which
   admits only NauTaro's published builds. Its own `v` keeps BT4 apart from BT3's versions: the service pairs only equal
   versions, and lists the ones it takes in ALLOWED_VERSIONS. dragonnet_url.txt or BT3_MATCH_URL still overrides it. */
#define DRNET_BT4_VERSION 140001
#define DRNET_URL_DEFAULT "https://bt4-casual.bt4casual-worker.workers.dev"
#define BT4_CROSSPLAY_URL_DEFAULT "https://bt4-crossplay.mellamannau22.workers.dev"
/* CrossPlay with the PC on Android goes through the dedicated BT4 CrossPlay Worker (bt4-crossplay.mellamannau22.workers.dev)
   via search_url() -> crossplay_url(), never through the PC's private Supabase admission gate (which rejects non-PC builds). */
int Match_CrossPlay(void);
static int supabase_discovery(void){return 0;}
#else
#define BT4_CROSSPLAY_URL_DEFAULT "https://bt4-crossplay.mellamannau22.workers.dev"
static int supabase_discovery(void){const char *override=SDL_getenv("BT3_MATCH_URL");return !override||!override[0];}
#endif

static SDL_AtomicInt sCrossPlay;
void Match_SetCrossPlay(int on) { SDL_SetAtomicInt(&sCrossPlay, on != 0 ? 1 : 0); }
int Match_CrossPlay(void) { return SDL_GetAtomicInt(&sCrossPlay) != 0; }
static const char *crossplay_url(void) {
    const char *e = SDL_getenv("BT4_CROSSPLAY_URL");
    return (e != NULL && e[0] != '\0') ? e : BT4_CROSSPLAY_URL_DEFAULT;
}
static const char *crossplay_plat_field(void) {
    if (!Match_CrossPlay()) return "";
#ifdef __ANDROID__
    return ",\"platform\":\"android\"";
#else
    return ",\"platform\":\"pc\"";
#endif
}

extern volatile int gPortInBackground; /* gs_gpu.c */

static struct {
    SDL_Mutex *lock;
    SDL_Thread *thread;
    SDL_AtomicInt cancel, gen; /* gen: which search is the current one (a thread of an earlier one writes nothing) */
    SDL_AtomicInt sockBusy;    /* the thread is talking to the relay on the match's socket: the lobby keeps off it */
    MatchStatus st;
    int role, sock, localPort, version;
    char code[8], name[20]; /* (role 3, a quick match: `code` is the queue's name until the service gives a room) */
    char queue[8];
    char area[8];           /* a quick match: what the player chose to look for ("auto", "any", a region) */
    char url[256];          /* the friendly service fixed at Match_Begin: kept until the next search (failover then) */
    int watch;              /* a host that lets spectators in: they are asked for with every poll, and once the other
                               player has come the room is kept for as long as the match is on (Match_Keep) */
    char watchAddr[MATCH_WATCH_ADDRS][64]; /* the spectators' addresses, all together ("seen=" ones too) */
    int watchCount, watchGen;
    SDL_AtomicInt relayAsk, relayGen;      /* a lobby's owner: a relay address is wanted; how many it has got */
} sM;

/* When the app went to the background (0: in the foreground). Kept across the waits, each at most 15 s in the
   background, so the 3-minute cancel can be reached: a local one restarted with every wait never got there. */
static Uint64 sBgSince;

static int bt4_match_wait(Uint32 activeMs, int cancelAfterThreeMinutes, int gen, int breakOnRelayAsk) {
    Uint64 start = SDL_GetTicks();
    Uint32 targetMs = gPortInBackground ? 15000u : activeMs;
    while (SDL_GetTicks() - start < targetMs) {
        if (SDL_GetAtomicInt(&sM.cancel) || SDL_GetAtomicInt(&sM.gen) != gen) {
            return 0;
        }
        if (breakOnRelayAsk && SDL_GetAtomicInt(&sM.relayAsk) == 1) {
            return 1;
        }
        if (gPortInBackground) {
            targetMs = 15000u;
            if (sBgSince == 0) {
                sBgSince = SDL_GetTicks();
            }
            if (cancelAfterThreeMinutes && SDL_GetTicks() - sBgSince >= 180000u) {
                return -1;
            }
        } else {
            sBgSince = 0;
            targetMs = activeMs;
        }
        SDL_Delay(100);
    }
    return 1;
}

/* The spectators/members of a poll's answer:
   - Dragon Net: "watchers":[["a:p","seen=a"],["b:q"]]
   - BT4 CrossPlay lobby: "members":[{"name":...,"addrs":["a:p","seen=a"]},...]
   Kept when they changed. */
static void json_watchers(const char *json) {
    const char *p = SDL_strstr(json, "\"watchers\":[");
    char addr[MATCH_WATCH_ADDRS][64];
    int n = 0;

    if (p != NULL) {
        for (p += 12; *p != '\0' && *p != ']' && n < MATCH_WATCH_ADDRS; p++) {
            if (*p == '[') { /* one spectator's list */
                for (p++; *p == '"' && n < MATCH_WATCH_ADDRS;) {
                    const char *e = SDL_strchr(p + 1, '"');
                    if (e == NULL || (size_t)(e - p - 1) >= sizeof(addr[0])) {
                        return;
                    }
                    SDL_memcpy(addr[n], p + 1, (size_t)(e - p - 1));
                    addr[n][e - p - 1] = '\0';
                    n++;
                    p = e + 1;
                    if (*p == ',') {
                        p++;
                    }
                }
            }
        }
    } else if ((p = SDL_strstr(json, "\"members\":[")) != NULL) {
        p += 11;
        while ((p = SDL_strstr(p, "\"addrs\":[")) != NULL && n < MATCH_WATCH_ADDRS) {
            for (p += 9; *p == '"' && n < MATCH_WATCH_ADDRS;) {
                const char *e = SDL_strchr(p + 1, '"');
                if (e == NULL || (size_t)(e - p - 1) >= sizeof(addr[0])) {
                    return;
                }
                SDL_memcpy(addr[n], p + 1, (size_t)(e - p - 1));
                addr[n][e - p - 1] = '\0';
                n++;
                p = e + 1;
                if (*p == ',') {
                    p++;
                }
            }
        }
    } else {
        return;
    }
    SDL_LockMutex(sM.lock);
    if (n != sM.watchCount || SDL_memcmp(addr, sM.watchAddr, sizeof(addr[0]) * (size_t)n) != 0) {
        SDL_memcpy(sM.watchAddr, addr, sizeof(addr[0]) * (size_t)n);
        sM.watchCount = n;
        sM.watchGen++;
    }
    SDL_UnlockMutex(sM.lock);
}

/* Quick match: what this game calls itself to the service (so that a room it left behind is not given back to
   it): sixteen letters made up once per run. */
static const char *match_who(void) {
    static char who[20];
    if (who[0] == '\0') {
        int i;
        SDL_srand(SDL_GetTicksNS() ^ (Uint64)(uintptr_t)&who);
        for (i = 0; i < 16; i++) {
            who[i] = (char)('a' + SDL_rand(26));
        }
        who[16] = '\0';
    }
    return who;
}

static SDL_TLSID sMine; /* the thread's own search number */
#define STOPPED() (SDL_GetAtomicInt(&sM.cancel) || (int)(intptr_t)SDL_GetTLS(&sMine) != SDL_GetAtomicInt(&sM.gen))

static const char *match_url(void) {
    const char *e = SDL_getenv("BT3_MATCH_URL");
#ifdef __ANDROID__
    /* (another service: dragonnet_url.txt in the game folder, one line https://..., as Dragon Rage's BT3) */
    static char fromFile[256];
    if (e != NULL && e[0] != '\0') return e;
    if (fromFile[0] == '\0') {
        FILE *f = fopen("dragonnet_url.txt", "r");
        size_t n = f != NULL ? fread(fromFile, 1, sizeof(fromFile) - 1, f) : 0;
        if (f != NULL) fclose(f);
        fromFile[n] = '\0';
        fromFile[strcspn(fromFile, "\r\n \t")] = '\0';
        while (n > 0 && fromFile[0] != '\0' && fromFile[SDL_strlen(fromFile) - 1] == '/') fromFile[SDL_strlen(fromFile) - 1] = '\0';
        if (SDL_strncmp(fromFile, "http://", 7) != 0 && SDL_strncmp(fromFile, "https://", 8) != 0) SDL_strlcpy(fromFile, DRNET_URL_DEFAULT, sizeof(fromFile));
    }
    return fromFile;
#else
    return e != NULL && e[0] != '\0' ? e : MATCH_URL_DEFAULT;
#endif
}

static void set_state(int state, const char *error) {
    if ((int)(intptr_t)SDL_GetTLS(&sMine) != SDL_GetAtomicInt(&sM.gen)) {
        return;
    }
    SDL_LockMutex(sM.lock);
    sM.st.state = state;
    if (error != NULL) {
        SDL_strlcpy(sM.st.error, error, sizeof(sM.st.error));
    }
    SDL_UnlockMutex(sM.lock);
}

/* ---- the Worker, through curl ---- */
/* (http_post_native: `json` NULL makes it a GET of `url`. `headers`: lines
   "Name: value" to send as well, ended by a NULL, or NULL for none.) */

#ifdef _WIN32
/* Windows: its own HTTPS (WinHTTP), so nothing has to be installed and no other program is started. */
#include <winhttp.h>

static int http_post_native(const char *url, const char *json, const char *const *headers, char *out, size_t size) {
    wchar_t wurl[512], host[256], path[256], whead[512];
    char head[512];
    URL_COMPONENTS uc;
    HINTERNET ses = NULL, con = NULL, req = NULL;
    DWORD got = 0, used = 0, status = 0, len = sizeof(status);
    int ok = 0;

    if (MultiByteToWideChar(CP_UTF8, 0, url, -1, wurl, 512) == 0) {
        return 0;
    }
    SDL_strlcpy(head, "Content-Type: application/json\r\n", sizeof(head));
    for (; headers != NULL && *headers != NULL; headers++) {
        SDL_strlcat(head, *headers, sizeof(head));
        SDL_strlcat(head, "\r\n", sizeof(head));
    }
    if (MultiByteToWideChar(CP_UTF8, 0, head, -1, whead, 512) == 0) {
        return 0;
    }
    memset(&uc, 0, sizeof(uc));
    uc.dwStructSize = sizeof(uc);
    uc.lpszHostName = host;
    uc.dwHostNameLength = 256;
    uc.lpszUrlPath = path;
    uc.dwUrlPathLength = 256;
    if (!WinHttpCrackUrl(wurl, 0, 0, &uc)) {
        return 0;
    }
    ses = WinHttpOpen(L"BT4decomp", WINHTTP_ACCESS_TYPE_DEFAULT_PROXY, WINHTTP_NO_PROXY_NAME, WINHTTP_NO_PROXY_BYPASS, 0);
    if (ses != NULL) {
        WinHttpSetTimeouts(ses, 8000, 8000, 8000, 12000);
        con = WinHttpConnect(ses, host, uc.nPort, 0);
    }
    if (con != NULL) {
        req = WinHttpOpenRequest(con, json != NULL ? L"POST" : L"GET", path, NULL, WINHTTP_NO_REFERER, WINHTTP_DEFAULT_ACCEPT_TYPES, uc.nScheme == INTERNET_SCHEME_HTTPS ? WINHTTP_FLAG_SECURE : 0);
    }
    if (req != NULL &&
        (json != NULL ? WinHttpSendRequest(req, whead, (DWORD)-1, (LPVOID)json, (DWORD)strlen(json), (DWORD)strlen(json), 0)
                      : WinHttpSendRequest(req, WINHTTP_NO_ADDITIONAL_HEADERS, 0, WINHTTP_NO_REQUEST_DATA, 0, 0, 0)) &&
        WinHttpReceiveResponse(req, NULL)) {
        WinHttpQueryHeaders(req, WINHTTP_QUERY_STATUS_CODE | WINHTTP_QUERY_FLAG_NUMBER, WINHTTP_HEADER_NAME_BY_INDEX, &status, &len, WINHTTP_NO_HEADER_INDEX);
        while (used + 1 < size && WinHttpReadData(req, out + used, (DWORD)(size - 1 - used), &got) && got != 0) {
            used += got;
        }
        out[used] = '\0';
        ok = used > 0;
    }
    if (req != NULL) { WinHttpCloseHandle(req); }
    if (con != NULL) { WinHttpCloseHandle(con); }
    if (ses != NULL) { WinHttpCloseHandle(ses); }
    return ok;
}
#elif defined(__ANDROID__)
/* Android: no curl. The app's Java side does the request (GameActivity.netPost, HttpsURLConnection), called here
   through JNI on this thread (SDL attaches it). */
#include <jni.h>

static int http_post_native(const char *url, const char *json, const char *const *headers, char *out, size_t size) {
    JNIEnv *env = (JNIEnv *)SDL_GetAndroidJNIEnv();
    jobject act;
    jclass cls;
    jmethodID m;
    jstring ju, jb, jh, jr;
    char head[512];
    int ok = 0, i;

    if (env == NULL || (act = (jobject)SDL_GetAndroidActivity()) == NULL) {
        return 0;
    }
    head[0] = '\0'; /* the extra header lines, one per line ("Name: value") */
    for (i = 0; headers != NULL && headers[i] != NULL; i++) {
        SDL_strlcat(head, headers[i], sizeof(head));
        SDL_strlcat(head, "\n", sizeof(head));
    }
    cls = (*env)->GetObjectClass(env, act);
    m = cls != NULL ? (*env)->GetMethodID(env, cls, "netRequest", "(Ljava/lang/String;Ljava/lang/String;Ljava/lang/String;)Ljava/lang/String;") : NULL;
    if (m == NULL) {
        (*env)->ExceptionClear(env);
    } else {
        ju = (*env)->NewStringUTF(env, url);
        jb = json != NULL ? (*env)->NewStringUTF(env, json) : NULL; /* NULL: a GET */
        jh = (*env)->NewStringUTF(env, head);
        jr = (jstring)(*env)->CallObjectMethod(env, act, m, ju, jb, jh);
        if ((*env)->ExceptionCheck(env)) {
            (*env)->ExceptionClear(env);
            jr = NULL;
        }
        if (jr != NULL) {
            const char *r = (*env)->GetStringUTFChars(env, jr, NULL);
            if (r != NULL) {
                SDL_strlcpy(out, r, size);
                ok = out[0] != '\0';
                (*env)->ReleaseStringUTFChars(env, jr, r);
            }
            (*env)->DeleteLocalRef(env, jr);
        }
        (*env)->DeleteLocalRef(env, ju);
        if (jb != NULL) {
            (*env)->DeleteLocalRef(env, jb);
        }
        (*env)->DeleteLocalRef(env, jh);
    }
    if (cls != NULL) {
        (*env)->DeleteLocalRef(env, cls);
    }
    (*env)->DeleteLocalRef(env, act);
    return ok;
}
#else
/* Linux: the system's curl library, if it is there (it nearly always is), loaded when first needed. */
static int http_post_native(const char *url, const char *json, const char *const *headers, char *out, size_t size) {
    typedef void *(*init_fn)(void);
    typedef void *(*append_fn)(void *, const char *);
    typedef void (*freeall_fn)(void *);
    typedef int (*setopt_fn)(void *, int, ...);
    typedef int (*perform_fn)(void *);
    typedef void (*cleanup_fn)(void *);
    static SDL_SharedObject *lib;
    static int tried;
    static init_fn init;
    static setopt_fn setopt;
    static perform_fn perform;
    static cleanup_fn cleanup;
    static append_fn append;
    static freeall_fn freeall;
    void *h, *list = NULL;
    SDL_IOStream *mem;
    FILE *fp;
    int rc;
    long n;

    if (!tried) {
        static const char *const names[] = {"libcurl.so.4", "libcurl-gnutls.so.4", "libcurl.so"};
        size_t i;
        tried = 1;
        for (i = 0; lib == NULL && i < sizeof(names) / sizeof(names[0]); i++) {
            lib = SDL_LoadObject(names[i]);
        }
        if (lib != NULL) {
            init = (init_fn)SDL_LoadFunction(lib, "curl_easy_init");
            setopt = (setopt_fn)SDL_LoadFunction(lib, "curl_easy_setopt");
            perform = (perform_fn)SDL_LoadFunction(lib, "curl_easy_perform");
            cleanup = (cleanup_fn)SDL_LoadFunction(lib, "curl_easy_cleanup");
            append = (append_fn)SDL_LoadFunction(lib, "curl_slist_append");
            freeall = (freeall_fn)SDL_LoadFunction(lib, "curl_slist_free_all");
        }
    }
    (void)mem;
    if (init == NULL || setopt == NULL || perform == NULL || cleanup == NULL || (headers != NULL && (append == NULL || freeall == NULL)) || (h = init()) == NULL) {
        return 0;
    }
    fp = tmpfile(); /* (the library writes the answer with fwrite by default: into a file that is never on disk by name) */
    if (fp == NULL) {
        cleanup(h);
        return 0;
    }
    setopt(h, 10002 /* CURLOPT_URL */, url);
    if (json != NULL) {
        setopt(h, 10015 /* CURLOPT_POSTFIELDS */, json);
    } else { /* a GET (the update check): GitHub answers nothing without a name, and sends on to another address */
        setopt(h, 10018 /* CURLOPT_USERAGENT */, "BT4decomp");
        setopt(h, 52 /* CURLOPT_FOLLOWLOCATION */, 1L);
    }
    for (; headers != NULL && *headers != NULL; headers++) {
        list = append(list, *headers);
    }
    if (list != NULL) {
        setopt(h, 10023 /* CURLOPT_HTTPHEADER */, list);
    }
    setopt(h, 10001 /* CURLOPT_WRITEDATA */, fp);
    setopt(h, 13 /* CURLOPT_TIMEOUT */, 12L);
    setopt(h, 99 /* CURLOPT_NOSIGNAL */, 1L);
    rc = perform(h);
    cleanup(h);
    if (list != NULL) {
        freeall(list);
    }
    n = 0;
    if (rc == 0) {
        rewind(fp);
        n = (long)fread(out, 1, size - 1, fp);
        out[n > 0 ? n : 0] = '\0';
    }
    fclose(fp);
    return rc == 0 && n > 0;
}
#endif

/* The build key (net_sign.c). The service checks the time a request is signed for against its own clock (five
   minutes either way), and a player's clock can be wrong by more: so the game keeps how far the service's clock is
   ahead of this computer's. It learns that from the answer to "hello" (asked when the online screen opens), and
   from a request refused for its time, which is then sent once more. */
static SDL_AtomicInt sClockAhead;

static void clock_learn(const char *answer) {
    const char *p = SDL_strstr(answer, "\"now\":");
    long long now = p != NULL ? SDL_strtoll(p + 6, NULL, 10) : 0;
    if (now > 1000000000LL) {
        SDL_SetAtomicInt(&sClockAhead, (int)(now - (long long)time(NULL)));
    }
}

/* POSTs `json` to <url>/v1/<what>; the answer's text in out. 0 = no answer. The system's own HTTPS first (above); if
   that is not to be had, the `curl` program. */
/* Android: BT4's Ranked has a service of its own (port/bt4online-worker, gs/bt4_profile.c Bt4Online_Url): every request of
   a search in the Ranked queue ("D20", kMatchQueues[4]) goes there; Quick Match and the rooms stay on Dragon Net. */
#ifdef __ANDROID__
extern const char *Bt4Online_Url(void);
static int ranked_search(void) { return sM.role == 3 && SDL_strcmp(sM.queue, "D20") == 0; }
#endif

/* Friendly matches (never Ranked, Tag or the profile service) use the active BT4 Cloudflare Worker first,
   falling back to the VPS mirror only if the primary service fails. */
#define MATCH_VPS_URL "https://dragonnetandroid.duckdns.org"
#define MATCH_FAILS 1
static SDL_Mutex *sMatchServerLock;
static int sMatchServerIndex, sMatchServerFails, sMatchServerDay;

static int utc_day(void) {
    return (int)(time(NULL) / 86400);
}

static int match_server_selector_active(void) {
    if (SDL_getenv("BT3_MATCH_URL") != NULL || supabase_discovery() || Match_CrossPlay()) return 0;
    if (sM.role < 1 || sM.role > 5) return 0;
#ifdef __ANDROID__
    if (ranked_search()) return 0;
#endif
    return 1;
}

static void match_server_urls(const char *urls[2]) {
    urls[0] = match_url(); /* primary BT4 Cloudflare Worker (active) */
    urls[1] = MATCH_VPS_URL; /* fallback mirror */
}

static SDL_Mutex *match_server_mutex(void) {
    if (sMatchServerLock == NULL) sMatchServerLock = SDL_CreateMutex();
    return sMatchServerLock;
}

static const char *match_server_active_url(void) {
    const char *urls[2], *url;
    SDL_Mutex *lock = match_server_mutex();
    int day = utc_day();
    match_server_urls(urls);
    if (lock != NULL) SDL_LockMutex(lock);
    if (sMatchServerDay != day) {
        sMatchServerIndex = 0;
        sMatchServerFails = 0;
        sMatchServerDay = day;
    }
    url = urls[sMatchServerIndex];
    if (lock != NULL) SDL_UnlockMutex(lock);
    return url;
}

/* Only a friendly request that really went to the VPS counts: hello, Ranked, Tag and profiles never do. */
static void match_server_result(const char *base, const char *what, int failed) {
    SDL_Mutex *lock;
    int day;

    if (SDL_strcmp(what, "hello") == 0) return;
    if (SDL_getenv("BT3_MATCH_URL") != NULL || supabase_discovery() || Match_CrossPlay()) return;
    if (SDL_strcmp(base, match_url()) != 0) return;
    lock = match_server_mutex();
    day = utc_day();
    if (lock != NULL) SDL_LockMutex(lock);
    if (sMatchServerDay != day) {
        sMatchServerIndex = 0;
        sMatchServerFails = 0;
        sMatchServerDay = day;
    }
    if (!failed) {
        sMatchServerFails = 0;
    } else if (sMatchServerIndex == 0 && ++sMatchServerFails >= MATCH_FAILS) {
        sMatchServerIndex = 1; /* the next search uses the old service; this match keeps its fixed URL */
        sMatchServerFails = 0;
    }
    if (lock != NULL) SDL_UnlockMutex(lock);
}

static const char *friendly_url(void) {
    if (sM.url[0] != '\0') return sM.url; /* fixed for this match, even after a failover */
    if (SDL_getenv("BT3_MATCH_URL") == NULL && !supabase_discovery()) return match_server_active_url();
    return match_url();
}

const char *Match_ServerUrl(void) { return friendly_url(); }

static const char *search_url(void) {
    if (Match_CrossPlay()) return crossplay_url();
#ifdef __ANDROID__
    if (ranked_search()) return Bt4Online_Url();
#endif
    return friendly_url();
}
static int http_post_at(const char *base, const char *what, const char *json, char *out, size_t size);
/* A "hello" keeps the old service: it asks for the release gate, which the VPS does not answer. */
static int http_post_base(const char *base, const char *what, const char *json, char *out, size_t size) {
    int ok = http_post_at(base, what, json, out, size);
    /* refused for the time it was signed for: the answer says the service's time; once more by that */
    if (ok && Sign_HasKey() && SDL_strstr(out, "\"build key\"") != NULL && SDL_strstr(out, "\"why\":\"time\"") != NULL && SDL_strstr(out, "\"now\":") != NULL) {
        clock_learn(out);
        ok = http_post_at(base, what, json, out, size);
    }
    return ok;
}
static int http_post_at(const char *base, const char *what, const char *json, char *out, size_t size) {
    char url[256], path[64], sig[65], head[3][96];
    const char *args[20], *headers[4] = {NULL, NULL, NULL, NULL};
    SDL_Process *p;
    size_t got = 0;
    int code = 0, n = 0, i, ok = 0;
    void *data;
    long long when = (long long)time(NULL) + SDL_GetAtomicInt(&sClockAhead);

    SDL_snprintf(url, sizeof(url), "%s/v1/%s", base, what);
    SDL_snprintf(path, sizeof(path), "/v1/%s", what);
    if (Sign_Request("POST", path, PORT_RELEASE, when, json, sig)) { /* (a program without a key: no headers) */
        SDL_snprintf(head[0], sizeof(head[0]), "X-BT3-Release: %d", PORT_RELEASE);
        SDL_snprintf(head[1], sizeof(head[1]), "X-BT3-Time: %lld", when);
        SDL_snprintf(head[2], sizeof(head[2]), "X-BT3-Sign: %s", sig);
        for (i = 0; i < 3; i++) {
            headers[i] = head[i];
        }
    }
    if (SDL_getenv("BT3_MATCH_CURL") == NULL && http_post_native(url, json, headers[0] != NULL ? headers : NULL, out, size)) {
        ok = 1;
        goto done;
    }
#ifdef __ANDROID__
    (void)args; (void)p; (void)got; (void)code; (void)n; (void)data;
    goto done; /* (no curl program to fall back on) */
#else
#ifdef _WIN32
    args[n++] = "curl.exe";
#else
    args[n++] = "curl";
#endif
    args[n++] = "-s";
    args[n++] = "-m";
    args[n++] = "12";
    args[n++] = "-X";
    args[n++] = "POST";
    args[n++] = url;
    args[n++] = "-d";
    args[n++] = json;
    for (i = 0; headers[i] != NULL; i++) {
        args[n++] = "-H";
        args[n++] = headers[i];
    }
    args[n] = NULL;
    p = SDL_CreateProcess(args, true);
    if (p == NULL) {
        goto done;
    }
    data = SDL_ReadProcess(p, &got, &code);
    SDL_DestroyProcess(p);
    if (data == NULL) {
        goto done;
    }
    SDL_strlcpy(out, (const char *)data, size);
    SDL_free(data);
    ok = got > 0;
#endif
done:
    {
        int serverFailed = !ok || out[0] != '{' ||
                           SDL_strstr(out, "\"error\":\"limit\"") != NULL ||
                           SDL_strstr(out, "\"error\":\"busy\"") != NULL ||
                           SDL_strstr(out, "\"error\":\"internal") != NULL ||
                           SDL_strstr(out, "\"http\":429") != NULL ||
                           SDL_strstr(out, "error code: 1027") != NULL;
        match_server_result(base, what, serverFailed);
        if (serverFailed) ok = 0;
    }
    return ok;
}

static int http_post(const char *what, const char *json, char *out, size_t size) {
    return http_post_base(search_url(), what, json, out, size);
}

/* For TAG TEAM's rooms through Dragon Net (dragonnet_tag.cpp): this file's HTTPS (WinHTTP, the curl library, Android's
   Java side), a POST of `json` to `url`, the answer's text in out (1), or nothing came (0); and this service's address. */
int Match_HttpPost(const char *url, const char *json, char *out, size_t size) {
    if (url == NULL || json == NULL || out == NULL || size < 2) return 0;
    out[0] = '\0';
    return http_post_native(url, json, NULL, out, size);
}
const char *Match_ServiceUrl(void) { return friendly_url(); }

/* What the window says when the service lets only official releases in (its REQUIRE_KEY) and refused this program:
   `plain` for a program without a key, or with one the service does not know. */
static const char *key_refused(const char *answer, const char *plain) {
    return Sign_HasKey() && SDL_strstr(answer, "\"why\":\"time\"") != NULL ? "This computer's clock is wrong: set its date and time, then try again." : plain;
}
#define KEY_REFUSED(answer) (SDL_strstr(answer, "\"build key\"") != NULL)

/* The text of "key":"..." in a flat JSON answer. 0 = not there. */
static int json_str(const char *json, const char *key, char *out, size_t size);

/* The number of "key":n in a flat JSON answer, `def` if not there. */
static int json_int(const char *json, const char *key, int def) {
    char pat[40];
    const char *p;

    SDL_snprintf(pat, sizeof(pat), "\"%s\":", key);
    p = SDL_strstr(json, pat);
    return p != NULL ? SDL_atoi(p + SDL_strlen(pat)) : def;
}

static int json_str(const char *json, const char *key, char *out, size_t size) {
    char pat[40];
    const char *p, *e;

    SDL_snprintf(pat, sizeof(pat), "\"%s\":\"", key);
    p = SDL_strstr(json, pat);
    if (p == NULL) {
        return 0;
    }
    p += SDL_strlen(pat);
    e = SDL_strchr(p, '"');
    if (e == NULL || (size_t)(e - p) >= size) {
        return 0;
    }
    SDL_memcpy(out, p, (size_t)(e - p));
    out[e - p] = '\0';
    return 1;
}

/* The peer of an answer: "peer":{"name":"..","addrs":["..",".."]}. 0 = none ("peer":null, or no such part). */
static int json_peer(const char *json, MatchStatus *st) {
    const char *p = SDL_strstr(json, "\"peer\":{"), *a;
    int n = 0;

    if (p == NULL) {
        return 0;
    }
    json_str(p, "name", st->peerName, sizeof(st->peerName));
    a = SDL_strstr(p, "\"addrs\":[");
    if (a == NULL) {
        return 0;
    }
    a += 9;
    while (*a == '"' && n < MATCH_ADDRS) {
        const char *e = SDL_strchr(a + 1, '"');
        if (e == NULL || (size_t)(e - a - 1) >= sizeof(st->peerAddr[0])) {
            break;
        }
        SDL_memcpy(st->peerAddr[n], a + 1, (size_t)(e - a - 1));
        st->peerAddr[n][e - a - 1] = '\0';
        n++;
        a = e + 1;
        if (*a == ',') {
            a++;
        }
    }
    st->peerCount = n;
    return n > 0;
}

/* ---- STUN (RFC 5389): one question, "which address do you see me under?" ---- */

static struct sockaddr_in sStunKeep[2];
static int sStunKeepCount;
static void stun_keepalive(int sock){
    static const unsigned char indication[20]={0,0x11,0,0,0x21,0x12,0xa4,0x42};
    int i;for(i=0;i<sStunKeepCount;i++)sendto(sock,(const char*)indication,sizeof(indication),0,(struct sockaddr*)&sStunKeep[i],sizeof(sStunKeep[i]));
}
static int stun_ask(int sock, const char *host, int port, char *out, size_t size) {
    struct addrinfo hints, *res = NULL;
    uint8_t req[20], pkt[512];
    char portText[8];
    int tries, i;

    SDL_memset(&hints, 0, sizeof(hints));
    hints.ai_family = AF_INET;
    hints.ai_socktype = SOCK_DGRAM;
    SDL_snprintf(portText, sizeof(portText), "%d", port);
    if (getaddrinfo(host, portText, &hints, &res) != 0 || res == NULL) {
        return 0;
    }
    SDL_memset(req, 0, sizeof(req));
    req[1] = 0x01; /* binding request, no attributes */
    req[4] = 0x21; req[5] = 0x12; req[6] = 0xA4; req[7] = 0x42; /* the magic cookie */
    for (i = 8; i < 20; i++) {
        req[i] = (uint8_t)SDL_rand(256);
    }
    for (tries = 0; tries < 3 && !STOPPED(); tries++) {
        int waited;
        sendto(sock, (const char *)req, sizeof(req), 0, res->ai_addr, (int)res->ai_addrlen);
        for (waited = 0; waited < 500; waited += 10) {
            struct sockaddr_in from;
            socklen_t fromLen = sizeof(from);
            int n = (int)recvfrom(sock, (char *)pkt, sizeof(pkt), 0, (struct sockaddr *)&from, &fromLen), at;
            if (n < 20 || pkt[0] != 0x01 || pkt[1] != 0x01 || SDL_memcmp(pkt + 4, req + 4, 16) != 0) {
                SDL_Delay(10);
                continue;
            }
            for (at = 20; at + 4 <= n;) {
                int type = pkt[at] << 8 | pkt[at + 1], len = pkt[at + 2] << 8 | pkt[at + 3];
                if (at + 4 + len > n) {
                    break;
                }
                if ((type == 0x0020 || type == 0x0001) && len >= 8 && pkt[at + 5] == 0x01) {
                    const uint8_t *v = &pkt[at + 4];
                    unsigned p = (unsigned)(v[2] << 8 | v[3]);
                    uint8_t ip[4] = {v[4], v[5], v[6], v[7]};
                    if (type == 0x0020) { /* XOR-MAPPED-ADDRESS: with the cookie */
                        p ^= 0x2112;
                        ip[0] ^= 0x21; ip[1] ^= 0x12; ip[2] ^= 0xA4; ip[3] ^= 0x42;
                    }
                    SDL_snprintf(out, size, "%u.%u.%u.%u:%u", ip[0], ip[1], ip[2], ip[3], p);
                    if(sStunKeepCount<2)memcpy(&sStunKeep[sStunKeepCount++],res->ai_addr,sizeof(struct sockaddr_in));
                    freeaddrinfo(res);
                    return 1;
                }
                at += 4 + ((len + 3) & ~3);
            }
        }
    }
    freeaddrinfo(res);
    return 0;
}

/* This machine's address on its own network (for two players behind the same router): the address a socket would
   send from, found without sending anything. */
static int lan_address(int localPort, char *out, size_t size) {
    struct sockaddr_in to, me;
    socklen_t len = sizeof(me);
    int s, ok = 0;
    char text[32];

    if (getenv("BT4_RENDER_TEST") && getenv("BT4_NET_TEST_LOOPBACK")) {
        SDL_snprintf(out, size, "127.0.0.1:%d", localPort);
        return 1;
    }
    s = (int)socket(AF_INET, SOCK_DGRAM, 0);

    if (s < 0) {
        return 0;
    }
    SDL_memset(&to, 0, sizeof(to));
    to.sin_family = AF_INET;
    to.sin_port = htons(9);
    inet_pton(AF_INET, "192.0.2.1", &to.sin_addr); /* (a documentation address: nothing is sent) */
    if (connect(s, (struct sockaddr *)&to, sizeof(to)) == 0 && getsockname(s, (struct sockaddr *)&me, &len) == 0 &&
        inet_ntop(AF_INET, &me.sin_addr, text, sizeof(text)) != NULL && SDL_strcmp(text, "0.0.0.0") != 0) {
        SDL_snprintf(out, size, "%s:%d", text, localPort);
        ok = 1;
    }
#ifdef _WIN32
    closesocket(s);
#else
    close(s);
#endif
    return ok;
}

/* ---- the thread ---- */

static int room_turn_cancelled(void) { return STOPPED(); }

static void prepare_room_turn(unsigned generation, Bt4RoomTurn *turn) {
    char address[64], candidate[64], *colon;
    int sock, installed = 0;
    void *pending;
    SDL_LockMutex(sM.lock);
    if (STOPPED()) {
        SDL_UnlockMutex(sM.lock);
        return;
    }
    sock = sM.sock;
    SDL_SetAtomicInt(&sM.sockBusy, 1);
    SDL_UnlockMutex(sM.lock);
    /* The open lobby has stopped reading the socket before allocation. */
    SDL_Delay(40);
    pending = STOPPED() ? NULL : Relay_PrepareRoom(sock, turn->server, turn->username,
                                                  turn->password, address, sizeof(address), room_turn_cancelled);
    SDL_memset(turn, 0, sizeof(*turn));
    SDL_LockMutex(sM.lock);
    if (pending && !STOPPED() && (colon = strrchr(address, ':')) != NULL) {
        *colon++ = '\0';
        SDL_snprintf(candidate, sizeof(candidate), "[%s]:%s", address, colon);
        installed = 1;
    }
    Relay_FinishRoom(pending, installed);
    if (generation == (unsigned)SDL_GetAtomicInt(&sM.gen))
        SDL_SetAtomicInt(&sM.sockBusy, 0);
    SDL_UnlockMutex(sM.lock);
    if (!STOPPED()) {
        fprintf(stderr, "bt4: room TURN allocation=%s\n", installed ? "ready" : "unavailable");
        Bt4Discovery_TurnReady(generation, installed ? candidate : NULL);
    }
}

static int supabase_match_loop(const char *name,const char *addrs){
    unsigned generation=(unsigned)(uintptr_t)SDL_GetTLS(&sMine);
    Uint64 nextKeep=SDL_GetTicks()+15000;
    unsigned long long content=0;char addresses[260],identityError[256];Bt4DiscoveryStatus status;
    extern int Port_BuildIdentity(unsigned long long *);
    extern const char *Port_BuildIdentitySummary(void);
    if(Port_BuildIdentity(&content)!=1){
        SDL_snprintf(identityError,sizeof(identityError),"The installed battle data is incompatible with this build: %.180s",Port_BuildIdentitySummary());
        set_state(-1,identityError);return 0;
    }
    SDL_snprintf(addresses,sizeof(addresses),"[%s]",addrs);
    if(!Bt4Discovery_Begin(generation,sM.role,sM.version,content,name,sM.code,addresses,sM.queue)){
        set_state(-1,"The matchmaking could not be started.");return 0;
    }
    while(!STOPPED()){
        Bt4RoomTurn turn;
        if(SDL_GetTicks()>=nextKeep){stun_keepalive(sM.sock);nextKeep=SDL_GetTicks()+15000;}
        if(!Bt4Discovery_Poll(generation,&status))break;
        if(Bt4Discovery_TakeTurn(generation,&turn)){
            prepare_room_turn(generation,&turn);
            continue;
        }
        SDL_LockMutex(sM.lock);
        if(!STOPPED()){
            sM.st.state=status.state;sM.st.role=status.role;sM.st.lobby=status.lobby;
            SDL_strlcpy(sM.st.code,status.code,sizeof(sM.st.code));SDL_strlcpy(sM.st.error,status.error,sizeof(sM.st.error));
            SDL_strlcpy(sM.st.peerName,status.peerName,sizeof(sM.st.peerName));
            if(sM.st.peerCount!=status.peerCount||SDL_memcmp(sM.st.peerAddr,status.peerAddr,sizeof(sM.st.peerAddr)))++sM.st.addrGen;
            sM.st.peerCount=status.peerCount;SDL_memcpy(sM.st.peerAddr,status.peerAddr,sizeof(sM.st.peerAddr));
            if(sM.watchCount!=status.watchCount||SDL_memcmp(sM.watchAddr,status.watchAddr,sizeof(sM.watchAddr))){
                sM.watchCount=status.watchCount;SDL_memcpy(sM.watchAddr,status.watchAddr,sizeof(sM.watchAddr));++sM.watchGen;
            }
        }
        SDL_UnlockMutex(sM.lock);
        if(STOPPED())break;
        if(status.state<0)break;
        SDL_Delay(10);
    }
    Bt4Discovery_End(generation);return 0;
}

#if defined(BT4_TAG_TURN_PILOT)
extern int Bt4Pilot_NativeTurn(char server[272], char user[129], char password[129], int *forced);

static int pilot_cancelled(void) { return STOPPED(); }

static int pilot_relay(char *addresses, size_t size) {
    char server[272], user[129], password[129], address[64], *colon;
    int forced = 0, installed = 0, sock;
    void *pending;
    if (!Bt4Pilot_NativeTurn(server, user, password, &forced)) return 1;
    SDL_LockMutex(sM.lock);
    if (STOPPED()) {
        SDL_UnlockMutex(sM.lock);
        return 0;
    }
    sock = sM.sock;
    SDL_SetAtomicInt(&sM.sockBusy, 1);
    SDL_UnlockMutex(sM.lock);
    pending = Relay_PreparePilot(sock, server, user, password, address, sizeof(address), pilot_cancelled);
    SDL_LockMutex(sM.lock);
    if (pending && !STOPPED() && (colon = strrchr(address, ':')) != NULL) {
        size_t used = forced ? 0 : SDL_strlen(addresses);
        *colon++ = '\0';
        SDL_snprintf(addresses + used, size - used, "%s\"[%s]:%s\"", used ? "," : "", address, colon);
        installed = 1;
    }
    Relay_FinishPilot(pending, installed);
    if ((int)(intptr_t)SDL_GetTLS(&sMine) == SDL_GetAtomicInt(&sM.gen))
        SDL_SetAtomicInt(&sM.sockBusy, 0);
    SDL_UnlockMutex(sM.lock);
    if (!STOPPED()) fprintf(stderr, "bt4: native TURN pilot allocation=%s forced=%d\n", installed ? "ready" : "unavailable", forced);
    return !forced || installed;
}
#endif

typedef struct Bt4MatchJob {
    int gen;
    int role, sock, localPort, version, watch;
    char code[8], name[20], queue[8], area[8], url[256];
} Bt4MatchJob;

static int SDLCALL match_thread(void *arg) {
    Bt4MatchJob job = *(Bt4MatchJob *)arg;
    SDL_free(arg);
    char roomCode[8];
    SDL_strlcpy(roomCode, job.code, sizeof(roomCode));
    char pub[64] = "", alternate[64] = "", lan[64] = "", addrs[256], body[1024], answer[4096], key[40] = "", you[64] = "", name[20], relayAddr[64] = "";
    char acctPart[160] = "";
    int i, n = 0, hosting, searches = 0, again = 0, gen = job.gen;
    Uint64 began = SDL_GetTicks(); /* (a quick match: when the search began, for `waited`) */
#ifdef __ANDROID__
    if (job.role == 3 && SDL_strcmp(job.queue, "D20") == 0) {
        char acctId[40] = "", acctSec[72] = "";
        if (Bt4Profile_Account(acctId, sizeof(acctId), acctSec, sizeof(acctSec))) {
            SDL_snprintf(acctPart, sizeof(acctPart), ",\"acct\":{\"id\":\"%s\",\"secret\":\"%s\"}", acctId, acctSec);
        }
    }
#endif

    SDL_SetTLS(&sMine, (void *)(intptr_t)job.gen, NULL);
    for (i = 0; job.name[i] != '\0' && n < (int)sizeof(name) - 1; i++) { /* (a name that needs no escaping) */
        char c = job.name[i];
        if ((c >= 'a' && c <= 'z') || (c >= 'A' && c <= 'Z') || (c >= '0' && c <= '9') || c == ' ' || c == '_' || c == '-' || c == '.') {
            name[n++] = c;
        }
    }
    name[n] = '\0';
    if (!name[0]) SDL_strlcpy(name, "Player", sizeof(name));
    sStunKeepCount=0;
    if (!stun_ask(job.sock, "stun.l.google.com", 19302, pub, sizeof(pub)))
        stun_ask(job.sock, "stun1.l.google.com", 19302, pub, sizeof(pub));
    stun_ask(job.sock,"global.stun.twilio.com",3478,alternate,sizeof(alternate));
    if(!pub[0]&&alternate[0]){SDL_strlcpy(pub,alternate,sizeof(pub));alternate[0]=0;}
    if(!strcmp(pub,alternate))alternate[0]=0;
    fprintf(stderr,"bt4: connect: STUN public=%d alternate=%d mapping-varies=%d\n",pub[0]!=0,alternate[0]!=0,pub[0]&&alternate[0]);
    lan_address(job.localPort, lan, sizeof(lan));
    if (STOPPED()) {
        return 0;
    }
    SDL_LockMutex(sM.lock);
    SDL_strlcpy(sM.st.self, pub, sizeof(sM.st.self));
    SDL_UnlockMutex(sM.lock);
    /* (no public address found: the Worker's view of this machine's address with the local port is tried in its
       place, below, once the Worker has said what it sees) */
    SDL_snprintf(addrs, sizeof(addrs), "%s%s%s%s%s%s%s", pub[0] ? "\"" : "", pub, pub[0] ? "\"" : "", pub[0] && lan[0] ? "," : "", lan[0] ? "\"" : "", lan,
                 lan[0] ? "\"" : "");
    if(alternate[0]){size_t used=SDL_strlen(addrs);SDL_snprintf(addrs+used,sizeof(addrs)-used,"%s\"%s\"",used?",":"",alternate);}
#if defined(BT4_TAG_TURN_PILOT)
    if (supabase_discovery() && !pilot_relay(addrs, sizeof(addrs))) {
        if (!STOPPED()) set_state(-1, "The TURN pilot could not allocate a relay address.");
        return 0;
    }
    if (STOPPED()) return 0;
#endif
    if (addrs[0] == '\0') {
        set_state(-1, "This computer's address could not be found (no network?).");
        return 0;
    }
    if(supabase_discovery())return supabase_match_loop(name,addrs);
again:
    hosting = job.role == 1 || job.role == 5;
    if (job.role == 3) {
        /* A quick match: the service puts this player with whoever waits longest in the queue (then this is the
           one who joins), or gives it a room of its own in the queue to wait in (then it is the host). A room
           lasts ten minutes; when it runs out the search simply starts again. */
        MatchStatus st;
        /* (`waited` and `area`: this game knows nearby matching, and searches again from its room when the service
           says `again`; see port/matchmaking/worker.js) */
        SDL_snprintf(body, sizeof(body), "{\"v\":%d,\"rel\":%d,\"name\":\"%s\",\"addrs\":[%s],\"queue\":\"%s\",\"who\":\"%s\",\"waited\":%d,\"area\":\"%s\"%s%s%s}", job.version, PORT_RELEASE, name, addrs,
                     job.queue, match_who(), (int)((SDL_GetTicks() - began) / 1000), job.area, relayAddr[0] != '\0' ? ",\"relay\":false" : "", acctPart, crossplay_plat_field());
        if (!http_post("quick", body, answer, sizeof(answer))) {
            set_state(-1, "The matchmaking service could not be reached (is the network up?).");
            return 0;
        }
        if (STOPPED()) {
            return 0;
        }
        searches++;
        SDL_memset(&st, 0, sizeof(st));
        if (SDL_strstr(answer, "\"role\":\"join\"") != NULL && json_peer(answer, &st)) {
            SDL_LockMutex(sM.lock);
            SDL_strlcpy(sM.st.peerName, st.peerName, sizeof(sM.st.peerName));
            SDL_memcpy(sM.st.peerAddr, st.peerAddr, sizeof(st.peerAddr));
            sM.st.peerCount = st.peerCount;
            sM.st.role = 2;
            json_str(answer, "code", roomCode, sizeof(roomCode));
            SDL_strlcpy(sM.st.code, roomCode, sizeof(sM.st.code)); /* (the joiner's too: the profile's reports name the room, bt4_profile.c) */
            sM.st.state = 3;
            json_str(answer, "region", sM.st.region, sizeof(sM.st.region));
            SDL_UnlockMutex(sM.lock);
            json_str(answer, "code", roomCode, sizeof(roomCode));
            json_str(answer, "key", key, sizeof(key));
            goto joined;
        }
        if (SDL_strstr(answer, "\"role\":\"host\"") == NULL) {
            set_state(-1, SDL_strstr(answer, "\"old\"") != NULL ? "Update available. Online servers are unreachable until you update." :
                          KEY_REFUSED(answer) ? key_refused(answer, "Quick match needs an official release of the game.") :
                          SDL_strstr(answer, "busy") != NULL ? "Too many searches from this address; try again in a few minutes." :
                          SDL_strstr(answer, "bad request") != NULL || SDL_strstr(answer, "error") != NULL ? "The matchmaking service does not know quick match yet." :
                          "The matchmaking service gave no answer.");
            return 0;
        }
        hosting = 1;
        again = json_int(answer, "again", 0);
        SDL_LockMutex(sM.lock);
        sM.st.widen = json_int(answer, "widen", 0);
        SDL_UnlockMutex(sM.lock);
    }
    if (hosting) {
        if (job.role == 1 || job.role == 5) {
            SDL_snprintf(body, sizeof(body), "{\"v\":%d,\"rel\":%d,\"name\":\"%s\",\"addrs\":[%s]%s%s}", job.version, PORT_RELEASE, name, addrs,
                         job.role == 5 ? ",\"lobby\":true" : "", crossplay_plat_field());
            if (!http_post("host", body, answer, sizeof(answer))) {
                set_state(-1, "The matchmaking service could not be reached (is the network up?).");
                return 0;
            }
            if (STOPPED()) {
                return 0;
            }
        }
        if (!json_str(answer, "code", roomCode, sizeof(roomCode)) || !json_str(answer, "key", key, sizeof(key))) {
            set_state(-1, SDL_strstr(answer, "no lobbies") != NULL ? "The matchmaking service does not take lobbies yet. A lobby by address (a port) still works." :
                          SDL_strstr(answer, "\"old\"") != NULL ? "Update available. Online servers are unreachable until you update." :
                          KEY_REFUSED(answer) ? key_refused(answer, "Room codes need an official release of the game. Playing by address still works.") :
                          SDL_strstr(answer, "busy") != NULL ? "Too many rooms from this address; try again in a few minutes." : "The matchmaking service gave no room.");
            return 0;
        }
        if (relayAddr[0] != '\0') { /* (a search begun again: the relay address it holds already goes with the new room) */
            SDL_snprintf(body, sizeof(body), "{\"code\":\"%s\",\"key\":\"%s\",\"addrs\":[%s,\"relay=%s\"]}", roomCode, key, addrs, relayAddr);
            http_post("addrs", body, answer, sizeof(answer));
        } else {
            /* A relay address, if the service gives access to one: published with the others, for a player who
               cannot reach this one directly. The code is shown only after this, so nobody joins before. */
            char server[128], user[160], pass[160], relay[64];
            if (SDL_getenv("BT3_RELAY_LOG") != NULL && (SDL_strstr(answer, "\"turn\"") != NULL || SDL_strstr(answer, "noRelay") != NULL)) {
                char why[160] = ""; /* (a service that hands a login out with the room: one that is asked later says nothing here) */
                json_str(answer, "noRelay", why, sizeof(why));
                fprintf(stderr, "relay: the service %s%s\n", SDL_strstr(answer, "\"turn\"") != NULL ? "gave access" : "gave no access: ", why);
            }
            if (SDL_getenv("BT3_NO_RELAY") == NULL && json_str(answer, "server", server, sizeof(server)) && json_str(answer, "username", user, sizeof(user)) &&
                json_str(answer, "credential", pass, sizeof(pass)) && Relay_Allocate(job.sock, server, user, pass, relay, sizeof(relay)) && !STOPPED()) {
                SDL_snprintf(body, sizeof(body), "{\"code\":\"%s\",\"key\":\"%s\",\"addrs\":[%s,\"relay=%s\"]}", roomCode, key, addrs, relay);
                http_post("addrs", body, answer, sizeof(answer));
                SDL_strlcpy(relayAddr, relay, sizeof(relayAddr));
            }
        }
        if (STOPPED()) {
            SDL_snprintf(body, sizeof(body), "{\"code\":\"%s\",\"key\":\"%s\"}", roomCode, key);
            http_post("leave", body, answer, sizeof(answer));
            return 0;
        }
        SDL_LockMutex(sM.lock);
        SDL_strlcpy(sM.st.code, roomCode, sizeof(sM.st.code)); /* (shown from here on) */
        sM.st.role = 1;
        sM.st.searches = searches;
        sM.st.state = 2;
        SDL_UnlockMutex(sM.lock);
        if (job.role == 5) {
            goto lobby;
        }
        SDL_snprintf(body, sizeof(body), "{\"code\":\"%s\",\"key\":\"%s\"%s}", roomCode, key, job.watch ? ",\"watch\":true" : "");
        Uint64 searched = SDL_GetTicks();
        for (i = 0; i < 165 && !STOPPED(); i++) { /* a room lasts ten minutes */
            int waitRes = bt4_match_wait(i < 20 ? 3000u : 5000u, 1, gen, 0);
            if (waitRes < 0) {
                /* (the room is given up and the search ends here: a quick match would otherwise search again below) */
                http_post("leave", body, answer, sizeof(answer));
                set_state(-1, "The search was cancelled while the app was in the background.");
                return 0;
            }
            if (waitRes == 0 || STOPPED()) {
                break;
            }
            if (job.role == 3 && again > 0 && SDL_GetTicks() - searched >= (Uint64)again * 1000) {
                /* A quick match that waits searches again from its room (every `again` seconds, as the service
                   says): someone nearer may have come, or (Auto) it now looks everywhere, and two who both wait
                   meet this way. The service holds the room meanwhile: someone who has joined it is not lost
                   ("joined": the poll below has them). */
                char ask[1024];
                MatchStatus st;
                searched = SDL_GetTicks();
                SDL_snprintf(ask, sizeof(ask), "{\"v\":%d,\"rel\":%d,\"name\":\"%s\",\"addrs\":[%s],\"queue\":\"%s\",\"who\":\"%s\",\"waited\":%d,\"area\":\"%s\",\"code\":\"%s\",\"key\":\"%s\"%s%s}",
                             job.version, PORT_RELEASE, name, addrs, job.queue, match_who(), (int)((searched - began) / 1000), job.area, roomCode, key, acctPart, crossplay_plat_field());
                if (http_post("quick", ask, answer, sizeof(answer)) && !STOPPED()) {
                    SDL_memset(&st, 0, sizeof(st));
                    if (SDL_strstr(answer, "\"role\":\"join\"") != NULL && json_peer(answer, &st)) { /* (its own room is gone) */
                        SDL_LockMutex(sM.lock);
                        SDL_strlcpy(sM.st.peerName, st.peerName, sizeof(sM.st.peerName));
                        SDL_memcpy(sM.st.peerAddr, st.peerAddr, sizeof(st.peerAddr));
                        sM.st.peerCount = st.peerCount;
                        sM.st.role = 2;
                        json_str(answer, "code", roomCode, sizeof(roomCode));
                        SDL_strlcpy(sM.st.code, roomCode, sizeof(sM.st.code)); /* (the joiner's too: the profile's reports name the room, bt4_profile.c) */
                        sM.st.state = 3;
                        json_str(answer, "region", sM.st.region, sizeof(sM.st.region));
                        SDL_UnlockMutex(sM.lock);
                        json_str(answer, "code", roomCode, sizeof(roomCode));
                        json_str(answer, "key", key, sizeof(key));
                        goto joined;
                    }
                    if (SDL_strstr(answer, "\"error\":\"no room\"") != NULL) {
                        break; /* (the room has run out: searched for anew) */
                    }
                }
                if (STOPPED()) {
                    break;
                }
            }
            if (http_post("poll", body, answer, sizeof(answer))) {
                MatchStatus st;
                SDL_memset(&st, 0, sizeof(st));
                json_watchers(answer);
                if (json_peer(answer, &st)) {
                    if (STOPPED()) {
                        break;
                    }
                    SDL_LockMutex(sM.lock);
                    SDL_strlcpy(sM.st.peerName, st.peerName, sizeof(sM.st.peerName));
                    SDL_memcpy(sM.st.peerAddr, st.peerAddr, sizeof(st.peerAddr));
                    sM.st.peerCount = st.peerCount;
                    sM.st.state = 3;
                    json_str(answer, "region", sM.st.region, sizeof(sM.st.region));
                    SDL_UnlockMutex(sM.lock);
                    if (relayAddr[0] != '\0' || SDL_getenv("BT3_NO_RELAY") != NULL) {
                        if (job.watch) {
                            goto keep;
                        }
                        http_post("leave", body, answer, sizeof(answer)); /* the room has done its work: it is given up at once */
                        return 0;
                    }
                    /* No relay address yet (it is asked for only when it is needed). The lobby now tries the direct
                       ways; it ends this search when the two are connected. If that has not happened in a few
                       seconds, a login is asked for, the address is added to the room (the one who joined learns it
                       by its poll), and the lobby is told to let the other player through. The room is kept until
                       the lobby is done, so that the other side can still ask. */
                    {
                        int w, wait = SDL_getenv("BT3_RELAY_ONLY") != NULL ? 2 : 40;
                        char server[128], user[160], pass[160], relay[64];
                        for (w = 0; w < wait && !STOPPED(); w++) {
                            SDL_Delay(100);
                        }
                        if (!STOPPED() && http_post("relay", body, answer, sizeof(answer))) {
                            if (SDL_getenv("BT3_RELAY_LOG") != NULL) {
                                char why[160] = "";
                                json_str(answer, "noRelay", why, sizeof(why));
                                fprintf(stderr, "relay: asked for when the direct ways stayed silent: the service %s%s\n",
                                        SDL_strstr(answer, "\"turn\"") != NULL ? "gave access" : "gave no access: ", why);
                            }
                            if (json_str(answer, "server", server, sizeof(server)) && json_str(answer, "username", user, sizeof(user)) &&
                                json_str(answer, "credential", pass, sizeof(pass)) && !STOPPED()) {
                                int got;
                                SDL_SetAtomicInt(&sM.sockBusy, 1);
                                SDL_Delay(80); /* (the lobby is between two looks at the socket by then) */
                                got = !STOPPED() && Relay_Allocate(job.sock, server, user, pass, relay, sizeof(relay));
                                SDL_SetAtomicInt(&sM.sockBusy, 0);
                                if (got && !STOPPED()) {
                                    char more[512];
                                    SDL_snprintf(more, sizeof(more), "{\"code\":\"%s\",\"key\":\"%s\",\"addrs\":[%s,\"relay=%s\"]}", roomCode, key, addrs, relay);
                                    http_post("addrs", more, answer, sizeof(answer));
                                    SDL_LockMutex(sM.lock);
                                    sM.st.relayGen++;
                                    SDL_UnlockMutex(sM.lock);
                                }
                            }
                        }
                        for (w = 0; w < 250 && !STOPPED() && !job.watch; w++) { /* (the lobby gives up after 25 seconds at the latest) */
                            SDL_Delay(100);
                        }
                    }
                    if (job.watch) {
                        goto keep;
                    }
                    http_post("leave", body, answer, sizeof(answer));
                    return 0;
                }
                if (SDL_strstr(answer, "no room") != NULL) {
                    break;
                }
            }
        }
        if (STOPPED()) {
            http_post("leave", body, answer, sizeof(answer));
            return 0;
        }
        if (job.role == 3) { /* (a quick match waits for as long as the player does) */
            http_post("leave", body, answer, sizeof(answer));
            goto again;
        }
        set_state(-1, "Nobody joined: the room code has run out. Host again for a new one.");
    } else if (job.role == 4) { /* a spectator: the host's addresses (and the host learns this one's by its poll) */
        MatchStatus st;
        SDL_snprintf(body, sizeof(body), "{\"v\":%d,\"rel\":%d,\"lobby\":1,\"code\":\"%s\",\"name\":\"%s\",\"addrs\":[%s]%s}", job.version, PORT_RELEASE, roomCode, name, addrs, crossplay_plat_field());
        if (!http_post("watch", body, answer, sizeof(answer))) {
            set_state(-1, "The matchmaking service could not be reached (is the network up?).");
            return 0;
        }
        SDL_memset(&st, 0, sizeof(st));
        if (!json_peer(answer, &st)) {
            set_state(-1, SDL_strstr(answer, "\"old\"") != NULL ? "Update available. Online servers are unreachable until you update." :
                          KEY_REFUSED(answer) ? key_refused(answer, "Room codes need an official release of the game. Watching by address still works.") :
                          SDL_strstr(answer, "version") != NULL ? "The host's game is a different version: watching needs the same release as the host's." :
                          SDL_strstr(answer, "full") != NULL ? "Too many have asked to watch that room in the last two minutes; try again soon." :
                          SDL_strstr(answer, "no room") != NULL ? "No room with that code, or the matchmaking service does not take spectators yet. (Codes last ten minutes; a host on 0.1.38.7 or older gives its room up when the match begins.)" :
                          SDL_strstr(answer, "busy") != NULL ? "Too many wrong codes from this address; try again in an hour." :
                          SDL_strstr(answer, "error") != NULL ? "The matchmaking service does not take spectators yet. Watching by address still works." :
                          "The matchmaking service gave no answer.");
            return 0;
        }
        if (STOPPED()) {
            return 0;
        }
        SDL_LockMutex(sM.lock);
        SDL_strlcpy(sM.st.peerName, st.peerName, sizeof(sM.st.peerName));
        SDL_memcpy(sM.st.peerAddr, st.peerAddr, sizeof(st.peerAddr));
        sM.st.peerCount = st.peerCount;
        sM.st.lobby = SDL_strstr(answer, "\"lobby\":true") != NULL;
        sM.st.state = 3;
        SDL_UnlockMutex(sM.lock);
        if (sM.st.lobby) { /* a lobby's code: a member, who asks for the owner's relay address as the one who joins does */
            json_str(answer, "key", key, sizeof(key));
            goto joined;
        }
        return 0;
    } else {
        MatchStatus st;
        /* (`lobby`: this game can be a lobby's member; a code of a lobby is then answered as one) */
        SDL_snprintf(body, sizeof(body), "{\"v\":%d,\"rel\":%d,\"lobby\":1,\"code\":\"%s\",\"name\":\"%s\",\"addrs\":[%s]%s}", job.version, PORT_RELEASE, roomCode, name, addrs, crossplay_plat_field());
        if (!http_post("join", body, answer, sizeof(answer))) {
            set_state(-1, "The matchmaking service could not be reached (is the network up?).");
            return 0;
        }
        (void)you;
        SDL_memset(&st, 0, sizeof(st));
        if (!json_peer(answer, &st)) {
            set_state(-1, SDL_strstr(answer, "\"old\"") != NULL ? "Update available. Online servers are unreachable until you update." :
                          KEY_REFUSED(answer) ? key_refused(answer, "Room codes need an official release of the game. Playing by address still works.") :
                          SDL_strstr(answer, "version") != NULL ? "The host's game is a different version: both players need the same release." :
                          SDL_strstr(answer, "full") != NULL ? "Someone has already joined that room." :
                          SDL_strstr(answer, "no room") != NULL ? "No room with that code (codes last ten minutes)." :
                          SDL_strstr(answer, "busy") != NULL ? "Too many wrong codes from this address, or too many joining that lobby at once; try again soon." : "The matchmaking service gave no answer.");
            return 0;
        }
        if (STOPPED()) {
            return 0;
        }
        SDL_LockMutex(sM.lock);
        SDL_strlcpy(sM.st.peerName, st.peerName, sizeof(sM.st.peerName));
        SDL_memcpy(sM.st.peerAddr, st.peerAddr, sizeof(st.peerAddr));
        sM.st.peerCount = st.peerCount;
        sM.st.lobby = SDL_strstr(answer, "\"lobby\":true") != NULL; /* (a lobby's code: this game is a member) */
        sM.st.state = 3;
        SDL_UnlockMutex(sM.lock);
        json_str(answer, "key", key, sizeof(key));
        goto joined;
    }
    return 0;
lobby:
    /* A lobby's owner. The room lives as long as the lobby: asked every four seconds (900 requests an hour of lobby)
       for the members who have joined with the code (their addresses, as spectators', Match_Watchers); the lobby
       knocks at each and lets it through its relay. A relay address is asked for when the lobby says a member
       cannot reach it directly (Match_RelayAsk), once a member has come. */
    SDL_snprintf(body, sizeof(body), "{\"code\":\"%s\",\"key\":\"%s\",\"watch\":true,\"keep\":true}", roomCode, key);
    {
        int first = 1;
        while (!STOPPED()) {
            if (bt4_match_wait(first ? 100u : 8000u, 0, gen, 1) <= 0) {
                break;
            }
            first = 0;
            if (STOPPED()) {
                break;
            }
            if (SDL_GetAtomicInt(&sM.relayAsk) == 1) {
                char server[128], user[160], pass[160], relay[64], ask[160];
                SDL_SetAtomicInt(&sM.relayAsk, 2); /* (once) */
                if (relayAddr[0] != '\0' || SDL_getenv("BT3_NO_RELAY") != NULL) {
                    continue;
                }
                SDL_snprintf(ask, sizeof(ask), "{\"code\":\"%s\",\"key\":\"%s\"}", roomCode, key);
                if (http_post("relay", ask, answer, sizeof(answer))) {
                    if (SDL_getenv("BT3_RELAY_LOG") != NULL) {
                        char why[160] = "";
                        json_str(answer, "noRelay", why, sizeof(why));
                        fprintf(stderr, "relay: the lobby asked for one: the service %s%s\n", SDL_strstr(answer, "\"turn\"") != NULL ? "gave access" : "gave no access: ", why);
                    }
                    if (json_str(answer, "server", server, sizeof(server)) && json_str(answer, "username", user, sizeof(user)) &&
                        json_str(answer, "credential", pass, sizeof(pass)) && !STOPPED()) {
                        int got;
                        SDL_SetAtomicInt(&sM.sockBusy, 1);
                        SDL_Delay(80); /* (the lobby is between two looks at the socket by then) */
                        got = !STOPPED() && Relay_Allocate(job.sock, server, user, pass, relay, sizeof(relay));
                        SDL_SetAtomicInt(&sM.sockBusy, 0);
                        if (got && !STOPPED()) {
                            char more[512];
                            SDL_snprintf(more, sizeof(more), "{\"code\":\"%s\",\"key\":\"%s\",\"addrs\":[%s,\"relay=%s\"]}", roomCode, key, addrs, relay);
                            http_post("addrs", more, answer, sizeof(answer));
                            SDL_strlcpy(relayAddr, relay, sizeof(relayAddr));
                            SDL_AddAtomicInt(&sM.relayGen, 1);
                        }
                    }
                }
                continue;
            }
            if (http_post("poll", body, answer, sizeof(answer))) {
                if (SDL_strstr(answer, "no room") != NULL) {
                    set_state(-1, "The lobby's room code has run out (the matchmaking service no longer knows it). Members by address can still come.");
                    return 0;
                }
                json_watchers(answer);
            }
        }
    }
    SDL_snprintf(body, sizeof(body), "{\"code\":\"%s\",\"key\":\"%s\"}", roomCode, key);
    http_post("leave", body, answer, sizeof(answer));
    return 0;
keep:
    /* A host that lets spectators in, once the other player has come: the room is kept while the match is on (the
       session ends this search, Match_Cancel), and asked every five seconds for spectators who have come (the
       service's requests a day: 720 an hour of match). */
    SDL_snprintf(body, sizeof(body), "{\"code\":\"%s\",\"key\":\"%s\",\"watch\":true,\"keep\":true}", roomCode, key);
    while (!STOPPED()) {
        if (bt4_match_wait(10000u, 0, gen, 0) <= 0) {
            break;
        }
        if (STOPPED()) {
            break;
        }
        if (http_post("poll", body, answer, sizeof(answer))) {
            if (SDL_strstr(answer, "no room") != NULL) {
                return 0;
            }
            json_watchers(answer);
        }
    }
    SDL_snprintf(body, sizeof(body), "{\"code\":\"%s\",\"key\":\"%s\"}", roomCode, key);
    http_post("leave", body, answer, sizeof(answer));
    return 0;
joined:
    /* The one who joined. If the host's direct addresses stay silent, the host asks for a relay address and adds it
       to the room: asked for here every two seconds, from the third second on, until the lobby ends this search
       (connected, or given up) or the address has come. */
    if (key[0] != '\0' && roomCode[0] != '\0') {
        MatchStatus st;
        int round, w, known;
        char knownAddr[MATCH_ADDRS][64];
        SDL_LockMutex(sM.lock);
        known = sM.st.peerCount;
        SDL_memcpy(knownAddr,sM.st.peerAddr,sizeof(knownAddr));
        SDL_UnlockMutex(sM.lock);
        SDL_snprintf(body, sizeof(body), "{\"code\":\"%s\",\"key\":\"%s\"}", roomCode, key);
        for (round = 0; round < 11 && !STOPPED(); round++) {
            if (bt4_match_wait(round == 0 ? 4000u : 3000u, 0, gen, 0) <= 0) {
                break;
            }
            if (STOPPED() || !http_post("poll", body, answer, sizeof(answer))) {
                continue;
            }
            if (SDL_strstr(answer, "no room") != NULL) {
                break; /* (the host has given the room up: it is connected, or gone) */
            }
            SDL_memset(&st, 0, sizeof(st));
            if (json_peer(answer, &st) && SDL_strstr(answer, "relay=") != NULL && (st.peerCount != known || SDL_memcmp(st.peerAddr,knownAddr,sizeof(knownAddr))!=0) && !STOPPED()) {
                SDL_LockMutex(sM.lock);
                SDL_memcpy(sM.st.peerAddr, st.peerAddr, sizeof(st.peerAddr));
                sM.st.peerCount = st.peerCount;
                sM.st.addrGen++;
                SDL_UnlockMutex(sM.lock);
                break;
            }
        }
    }
    return 0;
}

/* ---- for the lobby (net.c) ---- */

/* Starts looking: role 1 makes a room, role 2 joins room `code`. `sock` is the match's own UDP socket (not blocking),
   bound to `localPort`. */
void Match_Begin(int role, int sock, int localPort, const char *code, const char *name, int version) {
    extern int Port_StudioAntiCheatStatus(char *reasonOut, int reasonSize);
    extern int DrRanked_Active(void);
    if (role == 3 || DrRanked_Active()) {
        char acReason[256];
        if (Port_StudioAntiCheatStatus(acReason, (int)sizeof(acReason)) != 0) {
            fprintf(stderr, "bt4: anticheat: protocol-level block in Match_Begin (role=%d): %s\n", role, acReason);
            if (sM.lock == NULL) sM.lock = SDL_CreateMutex();
            set_state(-1, acReason);
            return;
        }
    }
    int i, n = 0;

    if (sM.lock == NULL) {
        sM.lock = SDL_CreateMutex();
    }
    if (sM.thread != NULL) {
        SDL_DetachThread(sM.thread); /* (it stops by itself: its search number is no longer the current one) */
        sM.thread = NULL;
    }
    SDL_LockMutex(sM.lock); /* (BT4decomp R5.6: a thread of the earlier search reads these under the lock) */
    SDL_AddAtomicInt(&sM.gen, 1);
    SDL_SetAtomicInt(&sM.sockBusy, 0);
    SDL_SetAtomicInt(&sM.cancel, 0);
    SDL_memset(&sM.st, 0, sizeof(sM.st));
    sM.st.state = 1;
    sM.role = role;
    sM.sock = sock;
    sM.localPort = localPort;
    sM.version = version;
#ifdef __ANDROID__
    if (!supabase_discovery()) sM.version = DRNET_BT4_VERSION; /* (Dragon Net & bt4-crossplay both expect ALLOWED_VERSIONS=140001) */
#else
    if (SDL_getenv("BT3_MATCH_V") != NULL) sM.version = SDL_atoi(SDL_getenv("BT3_MATCH_V")); /* (tests against Dragon Net: the Android build's number) */
#endif
    sM.code[0] = '\0';
    for (i = 0; code != NULL && code[i] != '\0' && n < 6; i++) { /* letters and digits, capitals */
        char c = code[i];
        if (c >= 'a' && c <= 'z') {
            c = (char)(c - 'a' + 'A');
        }
        if ((c >= 'A' && c <= 'Z') || (c >= '0' && c <= '9')) {
            sM.code[n++] = c;
        }
    }
    sM.code[n] = '\0';
    SDL_strlcpy(sM.queue, role == 3 ? sM.code : "", sizeof(sM.queue));
    SDL_strlcpy(sM.name, name != NULL ? name : "Player", sizeof(sM.name));
    if (sM.area[0] == '\0') SDL_strlcpy(sM.area, "auto", sizeof(sM.area));
    /* Fix this match's service now: host/join/poll/relay/leave keep it to the end; a failover only changes the next one. */
#ifdef __ANDROID__
    if (ranked_search()) {
        sM.url[0] = '\0'; /* Ranked uses Bt4Online_Url() through search_url() */
    } else
#endif
    if (match_server_selector_active()) {
        SDL_strlcpy(sM.url, match_server_active_url(), sizeof(sM.url));
    } else {
        SDL_strlcpy(sM.url, match_url(), sizeof(sM.url));
    }
    sM.watchCount = 0;
    sM.watchGen++;
    SDL_SetAtomicInt(&sM.relayAsk, 0);
    Bt4MatchJob *job = (Bt4MatchJob *)SDL_calloc(1, sizeof(Bt4MatchJob));
    if (job != NULL) {
        job->gen = SDL_GetAtomicInt(&sM.gen);
        job->role = sM.role;
        job->sock = sM.sock;
        job->localPort = sM.localPort;
        job->version = sM.version;
        job->watch = sM.watch;
        SDL_strlcpy(job->code, sM.code, sizeof(job->code));
        SDL_strlcpy(job->name, sM.name, sizeof(job->name));
        SDL_strlcpy(job->queue, sM.queue, sizeof(job->queue));
        SDL_strlcpy(job->area, sM.area, sizeof(job->area));
        SDL_strlcpy(job->url, sM.url, sizeof(job->url));
    }
    SDL_UnlockMutex(sM.lock);
    sM.thread = job != NULL ? SDL_CreateThread(match_thread, "bt4-match", job) : NULL;
    if (sM.thread == NULL) {
        SDL_free(job);
        set_state(-1, "The matchmaking could not be started.");
    }
}

/* ---- how many wait in each quick-match queue (for the window): asked in a thread of its own, now and then ---- */
static SDL_AtomicInt sQueueCount[MATCH_QUEUES], sQueueBusy, sQueueNext;
static int sQueueVersion;
const char *const kMatchQueues[MATCH_QUEUES] = {"S", "T", "D10", "D15", "D20"};

static int SDLCALL queues_thread(void *arg) {
    char body[64], answer[512];
    int i;

    (void)arg;
    if(supabase_discovery()){
        unsigned long long content=0;int counts[MATCH_QUEUES];extern int Port_BuildIdentity(unsigned long long *);
        const int known=Port_BuildIdentity(&content)==1&&Bt4Discovery_Counts(sQueueVersion,content,counts);
        for(i=0;i<MATCH_QUEUES;++i)SDL_SetAtomicInt(&sQueueCount[i],known?counts[i]+1:0);
        SDL_SetAtomicInt(&sQueueNext,(int)(SDL_GetTicks()/250)+2);
        SDL_SetAtomicInt(&sQueueBusy,0);return 0;
    }
    SDL_snprintf(body, sizeof(body), "{\"v\":%d}", sQueueVersion);
    if (http_post_at(Match_CrossPlay() ? crossplay_url() : friendly_url(), "queues", body, answer, sizeof(answer)) && SDL_strstr(answer, "\"waiting\"") != NULL) {
        for (i = 0; i < MATCH_QUEUES; i++) {
            char key[16];
            const char *p;
            int count = 0;
            SDL_snprintf(key, sizeof(key), "\"%s\":", kMatchQueues[i]);
            p = SDL_strstr(answer, key);
            if (p != NULL) {
                const char *v = p + SDL_strlen(key);
                if (*v == '{') {
#ifdef __ANDROID__
                    const char *opp = SDL_strstr(v, "\"pc\":");
#else
                    const char *opp = SDL_strstr(v, "\"android\":");
#endif
                    const char *end = SDL_strchr(v, '}');
                    if (opp != NULL && (end == NULL || opp < end)) {
#ifdef __ANDROID__
                        count = SDL_atoi(opp + 5);
#else
                        count = SDL_atoi(opp + 10);
#endif
                    }
                } else {
                    count = SDL_atoi(v);
                }
            }
            SDL_SetAtomicInt(&sQueueCount[i], count >= 0 && count <= 1000000 ? count + 1 : 0);
        }
    } else for (i=0;i<MATCH_QUEUES;++i)SDL_SetAtomicInt(&sQueueCount[i],0);
    SDL_SetAtomicInt(&sQueueNext,(int)(SDL_GetTicks()/250)+24);
#ifdef __ANDROID__
    /* (the Ranked queue's: its own service's count when separate from match_url) */
    if (SDL_strcmp(match_url(), Bt4Online_Url()) != 0 &&
        http_post_at(Bt4Online_Url(), "queues", body, answer, sizeof(answer)) && SDL_strstr(answer, "\"waiting\"") != NULL) {
        const char *p = SDL_strstr(answer, "\"D20\":");
        SDL_SetAtomicInt(&sQueueCount[4], p != NULL ? SDL_atoi(p + 6) + 1 : 0);
    }
#endif
    SDL_SetAtomicInt(&sQueueBusy, 0);
    return 0;
}

/* (Is there a newer release? That is gs/net_update.c's, the automatic update.) */

/* ---- is this release new enough? asked when the online screen opens ---- */
static SDL_AtomicInt sRelMin, sRelLatest, sRelBusy;

static int SDLCALL hello_thread(void *arg) {
    char body[64], answer[256];
    const char *p;

    (void)arg;
    SDL_snprintf(body, sizeof(body), "{\"rel\":%d}", PORT_RELEASE);
    if (http_post_base(match_url(), "hello", body, answer, sizeof(answer)) && (p = SDL_strstr(answer, "\"min\":")) != NULL) {
        SDL_SetAtomicInt(&sRelMin, SDL_atoi(p + 6));
        p = SDL_strstr(answer, "\"latest\":");
        SDL_SetAtomicInt(&sRelLatest, p != NULL ? SDL_atoi(p + 9) : 0);
        clock_learn(answer); /* (a service that knows the build key says its time) */
    }
    SDL_SetAtomicInt(&sRelBusy, 0);
    return 0;
}

void Match_HelloAsk(void) {
    SDL_Thread *t;
    if(supabase_discovery())return; /* signed GitHub updater owns release discovery */
    if (SDL_GetAtomicInt(&sRelBusy)) {
        return;
    }
    SDL_SetAtomicInt(&sRelBusy, 1);
    t = SDL_CreateThread(hello_thread, "bt3-hello", NULL);
    if (t == NULL) {
        SDL_SetAtomicInt(&sRelBusy, 0);
    } else {
        SDL_DetachThread(t);
    }
}

/* This release's number, and what the service last said: the oldest it lets in and the newest there is (0: not
   said, or not asked yet). */
int Match_Release(int *min, int *latest) {
    *min = SDL_GetAtomicInt(&sRelMin);
    *latest = SDL_GetAtomicInt(&sRelLatest);
    return PORT_RELEASE;
}

/* Asks the service (nothing happens if an answer is still on its way). */
void Match_QueuesAsk(int version) {
    SDL_Thread *t;
    if ((int)(SDL_GetTicks()/250)<SDL_GetAtomicInt(&sQueueNext) ||
        !SDL_CompareAndSwapAtomicInt(&sQueueBusy,0,1)) {
        return;
    }
    if ((int)(SDL_GetTicks()/250)<SDL_GetAtomicInt(&sQueueNext)) {
        SDL_SetAtomicInt(&sQueueBusy,0);
        return;
    }
    sQueueVersion = version;
#ifdef __ANDROID__
    if (!supabase_discovery()) sQueueVersion = DRNET_BT4_VERSION;
#else
    if (SDL_getenv("BT3_MATCH_V") != NULL) sQueueVersion = SDL_atoi(SDL_getenv("BT3_MATCH_V"));
#endif
    t = SDL_CreateThread(queues_thread, "bt3-queues", NULL);
    if (t == NULL) {
        SDL_SetAtomicInt(&sQueueBusy, 0);
    } else {
        SDL_DetachThread(t);
    }
}

/* Players waiting in queue i as last heard, -1 if not known. */
int Match_QueueWaiting(int i) {
    return i >= 0 && i < MATCH_QUEUES ? SDL_GetAtomicInt(&sQueueCount[i]) - 1 : -1;
}

/* A quick match: where to look (set before Match_Begin): "auto", "any" or a region ("EU"). */
void Match_Area(const char *area) {
    SDL_strlcpy(sM.area, area != NULL && area[0] != '\0' ? area : "auto", sizeof(sM.area));
}

/* A host: whether it lets spectators in (set before Match_Begin). */
void Match_Watch(int on) {
    sM.watch = on != 0;
}

/* The spectators' addresses as last heard (up to `max`); *gen changes whenever they do. */
int Match_Watchers(char out[][64], int max, int *gen) {
    int n;
    if (sM.lock == NULL) {
        *gen = 0;
        return 0;
    }
    SDL_LockMutex(sM.lock);
    n = sM.watchCount < max ? sM.watchCount : max;
    SDL_memcpy(out, sM.watchAddr, sizeof(sM.watchAddr[0]) * (size_t)n);
    *gen = sM.watchGen;
    SDL_UnlockMutex(sM.lock);
    return n;
}

int Match_SocketBusy(void) {
    return SDL_GetAtomicInt(&sM.sockBusy);
}

void Match_RelayAsk(void) {
    if(supabase_discovery())return; /* No hosted relay is configured for this provider. */
    SDL_CompareAndSwapAtomicInt(&sM.relayAsk, 0, 1);
}

int Match_RelayGen(void) {
    return SDL_GetAtomicInt(&sM.relayGen);
}

/* Where it stands. */
void Match_Poll(MatchStatus *out) {
    if (sM.lock == NULL) {
        SDL_memset(out, 0, sizeof(*out));
        return;
    }
    SDL_LockMutex(sM.lock);
    *out = sM.st;
    SDL_UnlockMutex(sM.lock);
}

/* Stops looking (and, for a host, gives the room up). Does not wait for the thread: a request to the Worker that is
   under way ends by itself. */
void Match_Cancel(void) {
    if (sM.thread != NULL) {
        SDL_SetAtomicInt(&sM.cancel, 1);
        SDL_DetachThread(sM.thread);
        sM.thread = NULL;
    }
    if (sM.lock != NULL) {
        SDL_LockMutex(sM.lock);
        sM.st.state = 0;
        SDL_UnlockMutex(sM.lock);
    }
}

int Match_KeepSession(void) { return supabase_discovery(); }

/* BT3_SIGN_TEST (called before the game starts, plat_mem.c; the program ends after it): the build key's signature
   for a fixed request, for port/matchmaking/test_sign.py. BT3_SIGN_TEST=post also sends one "hello" the way every
   request to the service goes (so the headers can be looked at), and only to this computer: BT3_MATCH_URL has to
   name http://127.0.0.1 or http://localhost. */
int Match_SignTest(void) {
    const char *mode = SDL_getenv("BT3_SIGN_TEST"), *url = match_url();
    char body[64], answer[512] = "";

    Sign_SelfTest();
    if (mode != NULL && SDL_strcmp(mode, "post") == 0) {
        if (SDL_strncmp(url, "http://127.0.0.1", 16) != 0 && SDL_strncmp(url, "http://localhost", 16) != 0) {
            printf("sign: post: BT3_MATCH_URL does not name this computer, nothing sent\n");
            return 1;
        }
        SDL_snprintf(body, sizeof(body), "{\"rel\":%d}", PORT_RELEASE);
        printf("sign: post %s\n", http_post_base(url, "hello", body, answer, sizeof(answer)) ? answer : "no answer");
    }
    fflush(stdout);
    return 0;
}

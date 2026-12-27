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

#define MATCH_URL_DEFAULT "https://odd-surf-0af7.bt3decomp.workers.dev"
#define DRNET_FRIENDLY_URL "https://jeowmebvwxcqfbmcjqlf.supabase.co/functions/v1/bt3"
#include "net_match.h"
#include "../port_release.h"
#include "net_relay.h"
#include "net_sign.h"
#include "net_dragon.h"

static struct {
    SDL_Mutex *lock;
    SDL_Thread *thread;
    SDL_AtomicInt cancel, gen; /* gen: which search is the current one (a thread of an earlier one writes nothing) */
    SDL_AtomicInt sockBusy;    /* the thread is talking to the relay on the match's socket: the lobby keeps off it */
    MatchStatus st;
    int role, sock, localPort, version;
    char code[8], name[20], country[3]; /* user-supplied display metadata; VPS must not use it as identity or authority */
    char queue[8];
    char url[256]; /* o servidor desta busca */
    char area[8];           /* a quick match: what the player chose to look for ("auto", "any", a region) */
    int watch;              /* a host that lets spectators in: they are asked for with every poll, and once the other
                               player has come the room is kept for as long as the match is on (Match_Keep) */
    char watchAddr[MATCH_WATCH_ADDRS][64]; /* the spectators' addresses, all together ("seen=" ones too) */
    int watchCount, watchGen;
    SDL_AtomicInt relayAsk, relayGen;      /* a lobby's owner: a relay address is wanted; how many it has got */
} sM;

/* The spectators of a poll's answer: "watchers":[["a:p","seen=a"],["b:q"]]. Kept when they changed. */
extern int Port_NetSession(void); /* net.c */

static void json_watchers(const char *json) {
    const char *p = SDL_strstr(json, "\"watchers\":[");
    char addr[MATCH_WATCH_ADDRS][64];
    int n = 0;

    if (p == NULL) {
        return;
    }
    SDL_memset(addr, 0, sizeof(addr)); /* (the whole entries are compared below) */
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
    if (Match_CrossPlay()) {
        /* CrossPlay: one name for every Android. The service never puts a player in a room of the same name, so none
           is put in the room another was given for a moment (match_thread gives it up at once). */
        return "crossplayandroid";
    }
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

/* A one-line file in the game folder naming another service ("https://...", without the trailing slash): "" if none. */
static void url_file(const char *file, char *out, size_t size) {
    out[0] = '\0';
#ifdef __ANDROID__
    {
        extern const char *Port_FileRoot(void); /* plat_file.c */
        char path[600];
        FILE *f;
        SDL_snprintf(path, sizeof(path), "%s/%s", Port_FileRoot(), file);
        if ((f = fopen(path, "r")) != NULL) {
            if (fgets(out, (int)size, f) != NULL) {
                out[strcspn(out, " \r\n")] = '\0';
                while (out[0] != '\0' && out[strlen(out) - 1] == '/') {
                    out[strlen(out) - 1] = '\0';
                }
                if (SDL_strncmp(out, "https://", 8) != 0) {
                    out[0] = '\0';
                }
            }
            fclose(f);
        }
    }
#else
    (void)file;
    (void)size;
#endif
}

/* Dragon Net's service (net_dragon.h): dragonnet_url.txt, else DBT-NX's. */
const char *DrNet_Url(void) {
    static char fromFile[256];
    static int read;
    if (!read) {
        read = 1;
        url_file("dragonnet_url.txt", fromFile, sizeof(fromFile));
    }
    return fromFile[0] != '\0' ? fromFile : DRNET_URL_DEFAULT;
}

#ifndef DRNET_URL_B
#define DRNET_URL_B "https://dbt-nx-matchmaking.alexyt2021es.workers.dev"
#endif
const char *DrNet_UrlB(void) {
    static char f[256];
    static int read;
    if (!read) {
        read = 1;
        url_file("dragonnet_url_b.txt", f, sizeof(f));
        if (f[0] == '\0') SDL_strlcpy(f, DRNET_URL_B, sizeof(f));
    }
    return f;
}

#define DRNET_FAILS 3
static SDL_AtomicInt sUseB, sUseBDay, sFails;

#define MATCH_VPS_URL "https://dragonnetandroid.duckdns.org"
static SDL_Mutex *sMatchServerLock;
static int sMatchServerIndex, sMatchServerFails, sMatchServerDay;

static int utc_day(void) {
    return (int)(time(NULL) / 86400);
}

static int match_role_uses_matchmaking(int role) {
    return role >= 1 && role <= 5;
}

static int match_server_selector_active(void) {
    return DrNet_Mode() == 0 && !DrRanked_Active() && SDL_getenv("BT3_MATCH_URL") == NULL &&
           match_role_uses_matchmaking(sM.role);
}

static void match_server_urls(const char *urls[4]) {
#ifdef DRAGONRAGE_BTBR
    static char btbrUrl[256];
    static int btbrRead;
    if (!btbrRead) {
        btbrRead = 1;
        url_file("btbr_online_url.txt", btbrUrl, sizeof(btbrUrl));
    }
    urls[0] = btbrUrl[0] != '\0' ? btbrUrl : MATCH_URL_DEFAULT;
    urls[1] = "";
    urls[2] = "";
    urls[3] = "";
#else
    urls[0] = DrNet_Url();
    urls[1] = DRNET_FRIENDLY_URL;
    /* Only include custom dragonnet_url_b.txt if user explicitly configured a compatible mirror;
       skip dead VPS (dragonnetandroid.duckdns.org) & legacy dbt-nx worker (HTTP 409 version for v=6001). */
    urls[2] = "";
    urls[3] = "";
    {
        static char customB[256];
        static int readB;
        if (!readB) {
            readB = 1;
            url_file("dragonnet_url_b.txt", customB, sizeof(customB));
        }
        if (customB[0] != '\0') urls[2] = customB;
    }
#endif
}

static const char *match_server_active_url(void) {
    const char *urls[4], *url;
    int day = utc_day();
    match_server_urls(urls);
    SDL_LockMutex(sMatchServerLock);
    if (sMatchServerDay != day) {
        sMatchServerIndex = 0;
        sMatchServerFails = 0;
        sMatchServerDay = day;
    }
    if (sMatchServerIndex < 0 || sMatchServerIndex >= 4 || urls[sMatchServerIndex][0] == '\0') {
        sMatchServerIndex = 0;
    }
    url = urls[sMatchServerIndex];
    SDL_UnlockMutex(sMatchServerLock);
    return url;
}

static void match_server_result(const char *base, int failed) {
    const char *urls[4];
    int i, day = utc_day();
    match_server_urls(urls);
    for (i = 0; i < 4 && SDL_strcmp(base, urls[i]) != 0; i++) {}
    if (i == 4) return;
    SDL_LockMutex(sMatchServerLock);
    if (sMatchServerDay != day) {
        sMatchServerIndex = 0;
        sMatchServerFails = 0;
        sMatchServerDay = day;
    }
    if (!failed) {
        sMatchServerIndex = i;
        sMatchServerFails = 0;
    } else if (i == sMatchServerIndex && ++sMatchServerFails >= DRNET_FAILS) {
        sMatchServerIndex = (sMatchServerIndex + 1) % 4;
        if (urls[sMatchServerIndex][0] == '\0') sMatchServerIndex = (sMatchServerIndex + 1) % 4;
        sMatchServerFails = 0;
    }
    SDL_UnlockMutex(sMatchServerLock);
}

const char *DrNet_ActiveUrl(void) {
    if (SDL_GetAtomicInt(&sUseB)) {
        if (SDL_GetAtomicInt(&sUseBDay) != utc_day() || DrNet_UrlB()[0] == '\0') {
            SDL_SetAtomicInt(&sUseB, 0); /* novo dia UTC: volta ao A */
            SDL_SetAtomicInt(&sFails, 0);
        } else {
            return DrNet_UrlB();
        }
    }
    return DrNet_Url();
}

void DrNet_NoteResult(const char *base, int ok) {
    if (base == NULL || SDL_strcmp(base, DrNet_Url()) != 0) {
        return; /* so o A conta */
    }
    if (ok) {
        SDL_SetAtomicInt(&sFails, 0);
        return;
    }
    if (DrNet_UrlB()[0] == '\0' || SDL_GetAtomicInt(&sUseB)) {
        return;
    }
    if (SDL_AddAtomicInt(&sFails, 1) + 1 >= DRNET_FAILS) {
        SDL_SetAtomicInt(&sUseBDay, utc_day());
        SDL_SetAtomicInt(&sUseB, 1);
        SDL_SetAtomicInt(&sFails, 0);
        fprintf(stderr, "dragonnet: server A failed, using B until 00:00 UTC\n");
    }
}

/* The service rooms and quick matches go through: Dragon Net's (mode 0), or the PC port's (mode 1; Android:
   <game folder>/match_url.txt, one line "https://...", names another Worker of that kind). BT3_MATCH_URL wins. */
static const char *match_url(void) {
    const char *e = SDL_getenv("BT3_MATCH_URL");
    static char fromFile[256];
    static int read;
    if (e != NULL && e[0] != '\0') {
        return e;
    }
    if (DrNet_Mode() == 0) {
        return DRNET_FRIENDLY_URL;
    }
    if (!read) {
        read = 1;
        url_file("match_url.txt", fromFile, sizeof(fromFile));
        fprintf(stderr, "net: matchmaking service against PC %s\n", fromFile[0] != '\0' ? fromFile : MATCH_URL_DEFAULT);
    }
    return fromFile[0] != '\0' ? fromFile : MATCH_URL_DEFAULT;
}

/* CrossPlay (the online screen's CrossPlay page): Android against the PC, on the PC port's own service. While it is
   on (Match_SetCrossPlay, with DrNet_Mode 1 for the length of the page), a quick match there:
   - is signed with the PC port's key (pc_sign.c), and only requests to that service are (cross_base);
   - never opens a room of its own: it asks how many PC players wait (/v1/queues) and takes a place in a room only
     when one is open, and a room the service would make for it is given up at once. Every Android in CrossPlay does
     the same, so two of them never meet: the rooms there are the PC players' (the service lets only signed releases
     search, net.c refuses a rival who says it is an Android besides: T_PLAT). */
static SDL_AtomicInt sCross;
void Match_SetCrossPlay(int on) {
    SDL_SetAtomicInt(&sCross, on != 0);
}
int Match_CrossPlay(void) {
    return SDL_GetAtomicInt(&sCross) != 0 && DrNet_Mode() != 0;
}
/* 1: `base` is the PC port's service and CrossPlay is on (its key signs; nothing else is signed with it) */
static int cross_base(const char *base) {
    return Match_CrossPlay() && base != NULL && SDL_strcmp(base, match_url()) == 0;
}
int Match_CrossPlayKey(void) {
    return PcSign_HasKey();
}

static void set_state(int state, const char *error) {
    if ((int)(intptr_t)SDL_GetTLS(&sMine) != SDL_GetAtomicInt(&sM.gen)) {
        return;
    }
    if (error != NULL && state < 0 && Match_ServiceLimited()) {
        error = MATCH_LIMIT_TEXT; /* (whatever went wrong after it: the limit is why) */
    }
    if (error != NULL && state < 0) {
        fprintf(stderr, "net: %s\n", error); /* (in the log, for a report about online play) */
    }
    SDL_LockMutex(sM.lock);
    sM.st.state = state;
    if (error != NULL) {
        SDL_strlcpy(sM.st.error, error, sizeof(sM.st.error));
    }
    SDL_UnlockMutex(sM.lock);
}

static int http_post_native(const char *url, const char *json, const char *const *headers, char *out, size_t size, int *httpStatus);
/* The system's HTTPS for another service of the game (gs/zw_net.c). */
int Match_HttpPost(const char *url, const char *json, const char *const *headers, char *out, size_t size) {
    return http_post_native(url, json, headers, out, size, NULL);
}

/* ---- the Worker, through curl ---- */
/* (http_post_native: `json` NULL makes it a GET of `url`. `headers`: lines
   "Name: value" to send as well, ended by a NULL, or NULL for none.) */

#ifdef _WIN32
/* Windows: its own HTTPS (WinHTTP), so nothing has to be installed and no other program is started. */
#include <wchar.h>
#include <winhttp.h>

static int http_post_native(const char *url, const char *json, const char *const *headers, char *out, size_t size, int *httpStatus) {
    wchar_t wurl[512], host[256], path[256], extra[256], requestPath[512], whead[512];
    char head[512];
    URL_COMPONENTS uc;
    HINTERNET ses = NULL, con = NULL, req = NULL;
    DWORD got = 0, used = 0, status = 0, len = sizeof(status);
    int ok = 0;

    if (httpStatus) *httpStatus = 0;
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
    uc.lpszExtraInfo = extra;
    uc.dwExtraInfoLength = 256;
    if (!WinHttpCrackUrl(wurl, 0, 0, &uc)) {
        return 0;
    }
    wcsncpy(requestPath, path, 511);
    requestPath[511] = L'\0';
    if (uc.dwExtraInfoLength != 0) {
        size_t used = wcslen(requestPath);
        wcsncat(requestPath, extra, 511 - used);
    }
    ses = WinHttpOpen(L"Tenkaichi3Decomp", WINHTTP_ACCESS_TYPE_DEFAULT_PROXY, WINHTTP_NO_PROXY_NAME, WINHTTP_NO_PROXY_BYPASS, 0);
    if (ses != NULL) {
        WinHttpSetTimeouts(ses, 8000, 8000, 8000, 12000);
        con = WinHttpConnect(ses, host, uc.nPort, 0);
    }
    if (con != NULL) {
        req = WinHttpOpenRequest(con, json != NULL ? L"POST" : L"GET", requestPath, NULL, WINHTTP_NO_REFERER, WINHTTP_DEFAULT_ACCEPT_TYPES, uc.nScheme == INTERNET_SCHEME_HTTPS ? WINHTTP_FLAG_SECURE : 0);
    }
    if (req != NULL &&
        (json != NULL ? WinHttpSendRequest(req, whead, (DWORD)-1, (LPVOID)json, (DWORD)strlen(json), (DWORD)strlen(json), 0)
                      : WinHttpSendRequest(req, WINHTTP_NO_ADDITIONAL_HEADERS, 0, WINHTTP_NO_REQUEST_DATA, 0, 0, 0)) &&
        WinHttpReceiveResponse(req, NULL)) {
        WinHttpQueryHeaders(req, WINHTTP_QUERY_STATUS_CODE | WINHTTP_QUERY_FLAG_NUMBER, WINHTTP_HEADER_NAME_BY_INDEX, &status, &len, WINHTTP_NO_HEADER_INDEX);
        if (httpStatus) *httpStatus = (int)status;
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

static int http_post_native(const char *url, const char *json, const char *const *headers, char *out, size_t size, int *httpStatus) {
    JNIEnv *env = (JNIEnv *)SDL_GetAndroidJNIEnv();
    jobject act;
    jclass cls;
    jmethodID m;
    jstring ju, jb, jh, jr;
    char head[512];
    int ok = 0, i, code = 0;
    char *end;

    if (env == NULL || (act = (jobject)SDL_GetAndroidActivity()) == NULL) {
        return 0;
    }
    head[0] = '\0'; /* the extra header lines, one per line ("Name: value") */
    for (i = 0; headers != NULL && headers[i] != NULL; i++) {
        SDL_strlcat(head, headers[i], sizeof(head));
        SDL_strlcat(head, "\n", sizeof(head));
    }
    if (httpStatus) *httpStatus = 0;
    cls = (*env)->GetObjectClass(env, act);
    m = cls != NULL ? (*env)->GetMethodID(env, cls, httpStatus ? "netRequestStatus" : "netRequest", "(Ljava/lang/String;Ljava/lang/String;Ljava/lang/String;)Ljava/lang/String;") : NULL;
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
                if (httpStatus) {
                    code = (int)SDL_strtol(r, &end, 10);
                    if (end != r && *end == '\n') { *httpStatus = code; SDL_strlcpy(out, end + 1, size); }
                } else SDL_strlcpy(out, r, size);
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
static int http_post_native(const char *url, const char *json, const char *const *headers, char *out, size_t size, int *httpStatus) {
    typedef void *(*init_fn)(void);
    typedef void *(*append_fn)(void *, const char *);
    typedef void (*freeall_fn)(void *);
    typedef int (*setopt_fn)(void *, int, ...);
    typedef int (*perform_fn)(void *);
    typedef int (*getinfo_fn)(void *, int, ...);
    typedef void (*cleanup_fn)(void *);
    static SDL_SharedObject *lib;
    static int tried;
    static init_fn init;
    static setopt_fn setopt;
    static perform_fn perform;
    static getinfo_fn getinfo;
    static cleanup_fn cleanup;
    static append_fn append;
    static freeall_fn freeall;
    void *h, *list = NULL;
    SDL_IOStream *mem;
    FILE *fp;
    int rc;
    long n;

    if (httpStatus) *httpStatus = 0;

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
            getinfo = (getinfo_fn)SDL_LoadFunction(lib, "curl_easy_getinfo");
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
        setopt(h, 10018 /* CURLOPT_USERAGENT */, "Tenkaichi3Decomp");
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
    if (httpStatus && getinfo != NULL && rc == 0) {
        long response = 0;
        if (getinfo(h, 0x200002 /* CURLINFO_RESPONSE_CODE */, &response) == 0) *httpStatus = (int)response;
    }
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

/* General HTTPS transport for the online worker (including Supabase Auth/REST). */
int Match_HttpRequest(const char *url, const char *json, const char *const *headers, char *out, size_t size) {
    if (out == NULL || size == 0 || url == NULL) return 0;
    out[0] = '\0';
    return http_post_native(url, json, headers, out, size, NULL);
}

/* The build key (net_sign.c). The service checks the time a request is signed for against its own clock (five
   minutes either way), and a player's clock can be wrong by more: so the game keeps how far the service's clock is
   ahead of this computer's. It learns that from the answer to "hello" (asked when the online screen opens), and
   from a request refused for its time, which is then sent once more. */
static SDL_AtomicInt sClockAhead;
static void log_version_conflict(const char *what, const char *answer);

static void clock_learn(const char *answer) {
    const char *p = SDL_strstr(answer, "\"now\":");
    long long now = p != NULL ? SDL_strtoll(p + 6, NULL, 10) : 0;
    if (now > 1000000000LL) {
        SDL_SetAtomicInt(&sClockAhead, (int)(now - (long long)time(NULL)));
    }
}

/* POSTs `json` to <url>/v1/<what>; the answer's text in out. 0 = no answer. The system's own HTTPS first (above); if
   that is not to be had, the `curl` program. */
static int http_post_once(const char *base, const char *what, const char *json, char *out, size_t size, int *httpStatus) {
    char url[256], path[64], sig[65], head[3][96];
    const char *args[24], *headers[4] = {NULL, NULL, NULL, NULL};
    SDL_Process *p;
    size_t got = 0;
    char *statusEnd;
    int code = 0, n = 0, i;
    void *data;
    long long when = (long long)time(NULL) + SDL_GetAtomicInt(&sClockAhead);

    if (httpStatus) *httpStatus = 0;

    SDL_snprintf(url, sizeof(url), "%s/v1/%s", base, what);
    SDL_snprintf(path, sizeof(path), "/v1/%s", what);
    if (cross_base(base) ? PcSign_Request("POST", path, PORT_RELEASE, when, json, sig) : Sign_Request("POST", path, PORT_RELEASE, when, json, sig)) { /* (a program without a key: no headers) */
        SDL_snprintf(head[0], sizeof(head[0]), "X-BT3-Release: %d", PORT_RELEASE);
        SDL_snprintf(head[1], sizeof(head[1]), "X-BT3-Time: %lld", when);
        SDL_snprintf(head[2], sizeof(head[2]), "X-BT3-Sign: %s", sig);
        for (i = 0; i < 3; i++) {
            headers[i] = head[i];
        }
    }
    if (SDL_getenv("BT3_MATCH_CURL") == NULL && http_post_native(url, json, headers[0] != NULL ? headers : NULL, out, size, httpStatus)) {
        return 1;
    }
#ifdef __ANDROID__
    (void)args; (void)p; (void)got; (void)code; (void)n; (void)data;
    return 0; /* (no curl program to fall back on) */
#endif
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
    args[n++] = "-w";
    args[n++] = "\n%{http_code}";
    args[n] = NULL;
    p = SDL_CreateProcess(args, true);
    if (p == NULL) {
        return 0;
    }
    data = SDL_ReadProcess(p, &got, &code);
    SDL_DestroyProcess(p);
    if (data == NULL) {
        return 0;
    }
    SDL_strlcpy(out, (const char *)data, size);
    if (httpStatus && got > 0) {
        size_t end = SDL_strlen(out);
        while (end > 0 && (out[end - 1] == '\n' || out[end - 1] == '\r')) end--;
        statusEnd = out + end;
        while (statusEnd > out && statusEnd[-1] >= '0' && statusEnd[-1] <= '9') statusEnd--;
        if (statusEnd < out + end && statusEnd > out && statusEnd[-1] == '\n') {
            *httpStatus = SDL_atoi(statusEnd);
            statusEnd[-1] = '\0';
        }
    }
    SDL_free(data);
    return got > 0;
}

/* The services' limits (HTTP 429: Cloudflare's daily requests of a free Worker, its error 1027, or a Worker's own
   "busy"): after one, nothing more is asked of that service for a while, 30 s doubling to 10 minutes, and the
   windows say why ({"error":"limit"} or {"error":"busy"} in place of an answer). Everything that asks a service
   goes through here, so polling that keeps going (a room, the Ranked queue) stops asking with it; another service
   (Dragon Net's server B, Ranked's) goes on. A good answer ends the pause. Also counted for the log: the requests
   of each minute with any. */
typedef struct { SDL_AtomicInt hash, until, wait, daily; } Limit; /* until: SDL_GetTicks() / 1000; wait: the last pause, s */
static Limit sLimits[4];
static SDL_AtomicInt sLimitNext, sAsked, sAskedAt;

static int url_hash(const char *base) {
    unsigned h = 2166136261u;
    for (; *base != '\0'; base++) {
        h = (h ^ (unsigned char)*base) * 16777619u;
    }
    return (int)(h | 1u); /* (never 0: an unused slot) */
}

static Limit *limit_of(const char *base, int make) {
    int h = url_hash(base), i;
    for (i = 0; i < 4; i++) {
        if (SDL_GetAtomicInt(&sLimits[i].hash) == h) {
            return &sLimits[i];
        }
    }
    if (!make) {
        return NULL;
    }
    i = SDL_AddAtomicInt(&sLimitNext, 1) & 3;
    SDL_SetAtomicInt(&sLimits[i].wait, 0);
    SDL_SetAtomicInt(&sLimits[i].until, 0);
    SDL_SetAtomicInt(&sLimits[i].hash, h);
    return &sLimits[i];
}

static int match_server_daily_limit(const char *base, const char *answer) {
    Limit *l;
    if (SDL_strstr(answer, "error code: 1027") != NULL ||
        (SDL_strstr(answer, "\"http\":429") != NULL && SDL_strstr(answer, "\"busy\"") == NULL)) return 1;
    if (SDL_strstr(answer, "\"error\":\"limit\"") != NULL) return 1;
    l = limit_of(base, 0);
    return l != NULL && SDL_strstr(answer, "\"held\":1") != NULL && SDL_GetAtomicInt(&l->daily);
}

/* a service is in a daily-limit pause now (the lobby's words for its error) */
int Match_ServiceLimited(void) {
    int now = (int)(SDL_GetTicks() / 1000), i;
    for (i = 0; i < 4; i++) {
        if (SDL_GetAtomicInt(&sLimits[i].hash) != 0 && now < SDL_GetAtomicInt(&sLimits[i].until) && SDL_GetAtomicInt(&sLimits[i].daily)) {
            return 1;
        }
    }
    return 0;
}

static int limit_before(const char *base, char *out, size_t size) {
    int now = (int)(SDL_GetTicks() / 1000);
    Limit *l = limit_of(base, 0);
    if (l != NULL && now < SDL_GetAtomicInt(&l->until)) {
        SDL_strlcpy(out, SDL_GetAtomicInt(&l->daily) ? "{\"error\":\"limit\",\"held\":1}" : "{\"error\":\"busy\",\"held\":1}", size);
        return 1;
    }
    if (now - SDL_GetAtomicInt(&sAskedAt) >= 60) {
        int n = SDL_SetAtomicInt(&sAsked, 0);
        if (n > 0) {
            fprintf(stderr, "net: %d requests to the online services in %d s\n", n, now - SDL_GetAtomicInt(&sAskedAt));
        }
        SDL_SetAtomicInt(&sAskedAt, now);
    }
    SDL_AddAtomicInt(&sAsked, 1);
    return 0;
}

/* BT3_NET_TEST_429=1: every request answered as Cloudflare's 1027 would be, without asking (testing the pause) */
static int limit_test(char *out, size_t size) {
    if (getenv("BT3_NET_TEST_429") == NULL) { /* (the C library's: on Android SDL's copy predates bt3_env.txt) */
        return 0;
    }
    SDL_strlcpy(out, "{\"error\":\"limit\",\"http\":429}", size);
    return 1;
}

/* 1: the answer was a 429 (a failure for Dragon Net's switch to server B, as Cloudflare's own page always was) */
static int limit_after(const char *base, const char *what, int ok, const char *out) {
    if (ok && (SDL_strstr(out, "\"http\":429") != NULL || SDL_strstr(out, "error code: 1027") != NULL)) {
        Limit *l = limit_of(base, 1);
        int wait = SDL_GetAtomicInt(&l->wait);
        wait = wait == 0 ? 30 : wait * 2 > 600 ? 600 : wait * 2;
        SDL_SetAtomicInt(&l->wait, wait);
        SDL_SetAtomicInt(&l->daily, SDL_strstr(out, "\"busy\"") == NULL);
        SDL_SetAtomicInt(&l->until, (int)(SDL_GetTicks() / 1000) + wait);
        fprintf(stderr, "net: %s: the service is over its limit (HTTP 429, %s): nothing asked of it for %d s\n", what,
                SDL_strstr(out, "\"busy\"") != NULL ? "the Worker's own" : "its daily requests: Cloudflare 1027", wait);
        if (SDL_GetAtomicInt(&l->daily) && !match_server_selector_active()) { /* Dragon Net's server A out of its day: server B at once, not after three tries */
            int k;
            for (k = 0; k < DRNET_FAILS; k++) {
                DrNet_NoteResult(base, 0);
            }
        }
        return 1;
    }
    if (ok && out[0] == '{' && SDL_strstr(out, "\"error\"") == NULL) {
        Limit *l = limit_of(base, 0);
        if (l != NULL) {
            SDL_SetAtomicInt(&l->wait, 0);
        }
    }
    return 0;
}

/* The app is not on the screen (gs_gpu.c): the free Workers' daily requests are not spent on it. The request waits for
   the player's return; a room that ran out meanwhile says so then. */
volatile int gPortInBackground;
static SDL_AtomicInt sBackgroundSince;

/* GameActivity.onPause / onResume (its nativeSetOnlineBackground, which lives in libmain.so's loader.c: the engine is
   loaded by that loader, not by System.loadLibrary, so Java never sees a JNI name defined here). */
void Port_SetOnlineBackground(int paused) {
    gPortInBackground = paused != 0;
    if (!gPortInBackground) SDL_SetAtomicInt(&sBackgroundSince, 0);
}

int Match_BackgroundWait(Uint32 activeMs, int cancelAfterThreeMinutes) {
    Uint64 start = SDL_GetTicks();
    Uint32 origActiveMs = activeMs;
    if (gPortInBackground) {
        Uint32 since = (Uint32)SDL_GetAtomicInt(&sBackgroundSince);
        if (since == 0) { since = (Uint32)start; SDL_SetAtomicInt(&sBackgroundSince, (int)since); }
        if (cancelAfterThreeMinutes && (Uint32)SDL_GetTicks() - since >= MATCH_BACKGROUND_CANCEL_MS) return 0;
        activeMs = MATCH_BACKGROUND_POLL_MS;
    } else {
        SDL_SetAtomicInt(&sBackgroundSince, 0);
    }
    for (;;) {
        Uint64 elapsed = SDL_GetTicks() - start;
        Uint32 limit = gPortInBackground ? MATCH_BACKGROUND_POLL_MS : origActiveMs;
        if (elapsed >= (Uint64)limit) break;
        if (!gPortInBackground) {
            Uint64 rem = (Uint64)limit - elapsed;
            SDL_SetAtomicInt(&sBackgroundSince, 0);
            SDL_Delay((Uint32)(rem > 100 ? 100 : rem));
            continue;
        }
        {
            Uint32 since = (Uint32)SDL_GetAtomicInt(&sBackgroundSince);
            if (since == 0) { since = (Uint32)SDL_GetTicks(); SDL_SetAtomicInt(&sBackgroundSince, (int)since); }
            if (cancelAfterThreeMinutes && (Uint32)SDL_GetTicks() - since >= MATCH_BACKGROUND_CANCEL_MS) return 0;
        }
        SDL_Delay(100);
    }
    return 1;
}

static int http_post_to_ex(const char *base, const char *what, const char *json, char *out, size_t size, int countResult) {
    int ok, limited, httpStatus = 0;
    if (base == NULL) {
        base = match_url();
    }
    if (limit_before(base, out, size)) {
        if (countResult && match_server_selector_active() && match_server_daily_limit(base, out)) {
            match_server_result(base, 1);
        }
        return 1;
    }
    ok = limit_test(out, size) || http_post_once(base, what, json, out, size, &httpStatus);
    limited = limit_after(base, what, ok, out) || httpStatus == 429;
    /* refused for the time it was signed for: the answer says the service's time; once more by that */
    if (ok && (cross_base(base) ? PcSign_HasKey() : Sign_HasKey()) && SDL_strstr(out, "\"build key\"") != NULL && SDL_strstr(out, "\"why\":\"time\"") != NULL && SDL_strstr(out, "\"now\":") != NULL) {
        clock_learn(out);
        ok = http_post_once(base, what, json, out, size, &httpStatus);
    }
    if (httpStatus == 429 || httpStatus >= 500) {
        if (out[0] == '\0') {
            SDL_snprintf(out, size, httpStatus == 429 ? "{\"error\":\"limit\",\"http\":429}" : "{\"error\":\"internal\",\"http\":%d}", httpStatus);
        }
        limited = 1;
    }
    if (countResult && match_server_selector_active()) {
        int serverErr = !ok || out[0] != '{' || limited || httpStatus >= 500 ||
                        match_server_daily_limit(base, out) ||
                        SDL_strstr(out, "\"error\":\"busy\"") != NULL ||
                        SDL_strstr(out, "\"error\":\"version\"") != NULL ||
                        SDL_strstr(out, "\"error\":\"internal") != NULL;
        match_server_result(base, serverErr);
    } else if (countResult && !match_server_selector_active()) {
        DrNet_NoteResult(base, ok && out[0] == '{' && !limited && httpStatus < 500);
    }
    return ok && httpStatus < 500;
}

static int http_post_to(const char *base, const char *what, const char *json, char *out, size_t size) {
    return http_post_to_ex(base, what, json, out, size, 1);
}

static int http_post_with_failover(char *base, size_t baseSz, const char *what, const char *json, char *out, size_t size) {
    int ok = http_post_to_ex(base, what, json, out, size, 1);
    int bad = !ok || out[0] != '{' || match_server_daily_limit(base, out) ||
              SDL_strstr(out, "\"error\":\"busy\"") != NULL ||
              SDL_strstr(out, "\"error\":\"version\"") != NULL ||
              SDL_strstr(out, "\"error\":\"internal") != NULL;
    if (!bad || !match_server_selector_active()) {
        return ok;
    }
    /* Immediate failover across remaining Dragon Net servers so a dead/429 Worker never blocks room creation */
    const char *urls[4];
    int i;
    match_server_urls(urls);
    for (i = 0; i < 4; i++) {
        if (urls[i][0] == '\0' || SDL_strcmp(base, urls[i]) == 0) continue;
        fprintf(stderr, "dragonnet: failover %s -> trying %s\n", what, urls[i]);
        ok = http_post_to_ex(urls[i], what, json, out, size, 1);
        bad = !ok || out[0] != '{' || match_server_daily_limit(urls[i], out) ||
              SDL_strstr(out, "\"error\":\"busy\"") != NULL ||
              SDL_strstr(out, "\"error\":\"version\"") != NULL ||
              SDL_strstr(out, "\"error\":\"internal") != NULL;
        if (!bad) {
            SDL_strlcpy(base, urls[i], baseSz);
            SDL_LockMutex(sM.lock);
            SDL_strlcpy(sM.url, urls[i], sizeof(sM.url));
            SDL_UnlockMutex(sM.lock);
            return 1;
        }
    }
    return 0;
}

static int http_post(const char *what, const char *json, char *out, size_t size) {
    return http_post_to(NULL, what, json, out, size);
}
#define POSTB(w, j, o, s) http_post_with_failover(base, sizeof(base), (w), (j), (o), (s))

/* A code entered on Dragon Net may belong to the other region-independent Worker. Retry only code joins and
   spectator requests; keep the selected service in sM.url once the room is found so its later polls follow it. */
static int retry_code_on_other_dragon_server(char *base, const char *what, const char *body, char *answer, size_t size) {
    const char *urls[4];
    char originalStack[2048], *original;
    int i;
    if (DrNet_Mode() != 0 || DrRanked_Active() ||
        (sM.role != 2 && sM.role != 4)) {
        return 0;
    }
    if (SDL_strstr(answer, "no room") == NULL) {
        return 0;
    }
    original = size > sizeof(originalStack) ? (char *)SDL_malloc(size) : originalStack;
    if (original == NULL) return 0;
    SDL_memcpy(original, answer, size);
    match_server_urls(urls);
    for (i = 0; i < 4; i++) {
        char probe[2048];
        if (SDL_strcmp(base, urls[i]) == 0 || urls[i][0] == '\0') continue;
        probe[0] = '\0';
        if (!http_post_to_ex(urls[i], what, body, probe, sizeof(probe), 0)) continue;
        /* NEVER overwrite the primary server's "no room" answer with an error (version/limit/busy/5xx)
           from a mirror! Only replace `answer` when the mirror genuinely found the room ("peer": without "error"). */
        if (SDL_strstr(probe, "\"peer\":") != NULL && SDL_strstr(probe, "\"error\"") == NULL) {
            SDL_strlcpy(answer, probe, size);
            SDL_strlcpy(base, urls[i], 256);
            SDL_LockMutex(sM.lock);
            SDL_strlcpy(sM.url, urls[i], sizeof(sM.url));
            SDL_UnlockMutex(sM.lock);
            fprintf(stderr, "dragonnet: room code found on mirror %s\n", urls[i]);
            if (original != originalStack) SDL_free(original);
            return 1;
        }
    }
    SDL_memcpy(answer, original, size);
    if (original != originalStack) SDL_free(original);
    return 0;
}

static const char *Match_ServerUrl(void) {
    static char url[256];
    SDL_LockMutex(sM.lock);
    SDL_strlcpy(url, sM.url[0] != '\0' ? sM.url : match_url(), sizeof(url));
    SDL_UnlockMutex(sM.lock);
    return url;
}

static void log_version_conflict(const char *what, const char *answer) {
    if (SDL_strstr(answer, "\"error\":\"version\"") != NULL || SDL_strstr(answer, "\"error\": \"version\"") != NULL) {
        fprintf(stderr, "net: %s rejected by %s: HTTP 409 version (requested v=%d)\n", what, DRNET_FRIENDLY_URL, sM.version);
    }
}

const char *Match_ServerLabel(void) {
    const char *url = Match_ServerUrl();
    if (DrNet_Mode() == 0) {
        if (SDL_strcmp(url, MATCH_VPS_URL) == 0) return "VPS";
        if (SDL_strcmp(url, DrNet_Url()) == 0) return "A";
        if (SDL_strcmp(url, DrNet_UrlB()) == 0) return "B";
        return "Custom";
    }
    return "PC";
}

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

static int sStunFree; /* (asked by the Tag Team mod's rooms, TagLink_Stun: not a search of this file's to stop with) */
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
    for (tries = 0; tries < 3 && (sStunFree || !STOPPED()); tries++) {
        int waited;
        sendto(sock, (const char *)req, sizeof(req), 0, res->ai_addr, (int)res->ai_addrlen);
        for (waited = 0; waited < 500; waited += 10) {
            struct sockaddr_in from;
            socklen_t fromLen = sizeof(from);
            int n = (int)recvfrom(sock, (char *)pkt, sizeof(pkt), 0, (struct sockaddr *)&from, &fromLen), at;
            if (n < 20 || pkt[0] != 0x01 || pkt[1] != 0x01 || SDL_memcmp(pkt + 8, req + 8, 12) != 0) {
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
    int s = (int)socket(AF_INET, SOCK_DGRAM, 0), ok = 0;
    char text[32];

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

static int match_relay_cancelled(void) {
    return STOPPED() != 0;
}

/* This phone's class for the service's quick match (net.c Port_NetPerfClass: 0 weak, 1 middle, 2 strong): the service puts
   a weak phone with a weak one first, so that its slowness does not hold a strong one's game back. A field of its own, and
   only when it is known: a service that does not know it ignores it, one that does takes its absence as "anyone". */
extern int Port_NetPerfClass(void);
static void match_perf_field(char *out, size_t size) {
    int c = Port_NetPerfClass();

    if (c >= 0 && c <= 2) {
        SDL_snprintf(out, size, ",\"perf\":%d", c);
    } else if (size > 0) {
        out[0] = '\0';
    }
}

typedef struct MatchJob {
    int gen;
    int role, sock, localPort, version, watch;
    char code[8], name[20], country[3], queue[8], area[8], base[256];
} MatchJob;

static int SDLCALL match_thread(void *arg) {
    MatchJob job = *(MatchJob *)arg;
    SDL_free(arg);
    char pub[64] = "", lan[64] = "", addrs[160], body[512], answer[4096], key[40] = "", you[64] = "", name[20], relayAddr[64] = "", perfField[24] = "";
    char base[256];
    char roomCode[8];
    int i, n = 0, hosting, searches = 0, again = 0;
    Uint64 began = SDL_GetTicks(); /* (a quick match: when the search began, for `waited`) */

    SDL_SetTLS(&sMine, (void *)(intptr_t)job.gen, NULL);
    SDL_strlcpy(base, job.base[0] != '\0' ? job.base : match_url(), sizeof(base));
    SDL_strlcpy(roomCode, job.code, sizeof(roomCode));
    for (i = 0; job.name[i] != '\0' && n < (int)sizeof(name) - 1; i++) { /* (a name that needs no escaping) */
        char c = job.name[i];
        if ((c >= 'a' && c <= 'z') || (c >= 'A' && c <= 'Z') || (c >= '0' && c <= '9') || c == ' ' || c == '_' || c == '-' || c == '.') {
            name[n++] = c;
        }
    }
    name[n] = '\0';
    if (!stun_ask(job.sock, "stun.cloudflare.com", 3478, pub, sizeof(pub))) {
        stun_ask(job.sock, "stun.l.google.com", 19302, pub, sizeof(pub));
    }
    lan_address(job.localPort, lan, sizeof(lan));
    if (STOPPED()) {
        return 0;
    }
    SDL_LockMutex(sM.lock);
    if (!STOPPED()) SDL_strlcpy(sM.st.self, pub, sizeof(sM.st.self));
    SDL_UnlockMutex(sM.lock);
    /* (no public address found: the Worker's view of this machine's address with the local port is tried in its
       place, below, once the Worker has said what it sees) */
    SDL_snprintf(addrs, sizeof(addrs), "%s%s%s%s%s%s%s", pub[0] ? "\"" : "", pub, pub[0] ? "\"" : "", pub[0] && lan[0] ? "," : "", lan[0] ? "\"" : "", lan,
                 lan[0] ? "\"" : "");
    if (addrs[0] == '\0') {
        set_state(-1, "This computer's address could not be found (no network?).");
        return 0;
    }
again:
    hosting = job.role == 1 || job.role == 5;
    if (job.role == 3) {
        /* A quick match: the service puts this player with whoever waits longest in the queue (then this is the
           one who joins), or gives it a room of its own in the queue to wait in (then it is the host). A room
           lasts ten minutes; when it runs out the search simply starts again. */
        MatchStatus st;
        if (Match_CrossPlay()) {
            /* CrossPlay: a place only in a room a PC player has opened (Match_SetCrossPlay): how many wait in this
               queue is asked every few seconds (not counted as searches by the service) until one does */
            char qb[48], qa[512];
            int silent = 0; /* questions in a row the service did not answer */
            SDL_snprintf(qb, sizeof(qb), "{\"v\":%d}", job.version);
            for (;;) {
                const char *w = NULL;
                qa[0] = '\0';
                if (POSTB("queues", qb, qa, sizeof(qa)) && (w = SDL_strstr(qa, "\"waiting\"")) != NULL && json_int(w, job.queue, 0) > 0) {
                    break;
                }
                if (STOPPED()) {
                    return 0;
                }
                if (w != NULL) {
                    silent = 0; /* (it answered: nobody waits in this queue yet) */
                } else if (KEY_REFUSED(qa)) {
                    set_state(-1, "The PC service refused this build's key: CrossPlay needs the newest official release.");
                    return 0;
                } else if (++silent >= 4 || Match_ServiceLimited()) {
                    set_state(-1, "The matchmaking service could not be reached (is the network up?).");
                    return 0;
                }
                if (!Match_BackgroundWait(3000, 1)) {
                    set_state(-1, "The online connection was canceled after 3 minutes in the background.");
                    return 0;
                }
                if (STOPPED()) {
                    return 0;
                }
            }
        }
        /* (`waited` and `area`: this game knows nearby matching, and searches again from its room when the service
           says `again`; see port/matchmaking/worker.js) */
        match_perf_field(perfField, sizeof(perfField));
        SDL_snprintf(body, sizeof(body), "{\"v\":%d,\"rel\":%d,\"name\":\"%s\",\"country\":\"%s\",\"addrs\":[%s],\"queue\":\"%s\",\"who\":\"%s\",\"waited\":%d,\"area\":\"%s\"%s%s}", job.version, PORT_RELEASE, name, job.country, addrs,
                     job.queue, match_who(), (int)((SDL_GetTicks() - began) / 1000), job.area, relayAddr[0] != '\0' ? ",\"relay\":false" : "", perfField);
        if (!POSTB("quick", body, answer, sizeof(answer))) {
            set_state(-1, "Could not reach the Android + Switch production matchmaking server. No alternate server was tried.");
            return 0;
        }
        log_version_conflict("quick match", answer);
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
            sM.st.state = 3;
            json_str(answer, "region", sM.st.region, sizeof(sM.st.region));
            SDL_UnlockMutex(sM.lock);
            json_str(answer, "code", roomCode, sizeof(roomCode));
            json_str(answer, "key", key, sizeof(key));
            goto joined;
        }
        if (Match_CrossPlay() && SDL_strstr(answer, "\"role\":\"host\"") != NULL) {
            /* CrossPlay: the PC player's room was taken a moment before and the service made one for this game. An
               Android never waits in a room there (another Android could be put in it): it is given up at once. */
            char code[16] = "", hk[40] = "", lk[96];
            json_str(answer, "code", code, sizeof(code));
            json_str(answer, "key", hk, sizeof(hk));
            SDL_snprintf(lk, sizeof(lk), "{\"code\":\"%s\",\"key\":\"%s\"}", code, hk);
            POSTB("leave", lk, answer, sizeof(answer));
            if (STOPPED()) {
                return 0;
            }
            if (!Match_BackgroundWait(2000, 1)) {
                set_state(-1, "The online connection was canceled after 3 minutes in the background.");
                return 0;
            }
            if (STOPPED()) {
                return 0;
            }
            goto again;
        }
        if (SDL_strstr(answer, "\"role\":\"host\"") == NULL) {
            set_state(-1, SDL_strstr(answer, "\"old\"") != NULL ? "Update available. Online servers are unreachable until you update." :
                          KEY_REFUSED(answer) && Match_CrossPlay() ? "The PC service refused this build's key: CrossPlay needs the newest official release." :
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
            SDL_snprintf(body, sizeof(body), "{\"v\":%d,\"rel\":%d,\"name\":\"%s\",\"country\":\"%s\",\"addrs\":[%s]%s}", job.version, PORT_RELEASE, name, job.country, addrs,
                         job.role == 5 ? ",\"lobby\":true" : "");
            if (!POSTB("host", body, answer, sizeof(answer))) {
                set_state(-1, "Could not reach the Android + Switch production matchmaking server. No alternate server was tried.");
                return 0;
            }
            log_version_conflict("room creation", answer);
            if (STOPPED()) {
                return 0;
            }
        }
        if (!json_str(answer, "code", roomCode, sizeof(roomCode)) || !json_str(answer, "key", key, sizeof(key))) {
            fprintf(stderr, "net: the service answered: %.200s\n", answer);
            set_state(-1, SDL_strstr(answer, "no lobbies") != NULL ? "This server does not support lobbies yet. Its Worker and database need the lobby update." :
                          SDL_strstr(answer, "\"old\"") != NULL ? "Update available. Online servers are unreachable until you update." :
                          KEY_REFUSED(answer) ? key_refused(answer, "Room codes need an official release of the game. Playing by address still works.") :
                          SDL_strstr(answer, "busy") != NULL ? "Too many rooms from this address; try again in a few minutes." : "The matchmaking service gave no room.");
            return 0;
        }
        if (relayAddr[0] != '\0') { /* (a search begun again: the relay address it holds already goes with the new room) */
            SDL_snprintf(body, sizeof(body), "{\"code\":\"%s\",\"key\":\"%s\",\"addrs\":[%s,\"relay=%s\"]}", roomCode, key, addrs, relayAddr);
            POSTB("addrs", body, answer, sizeof(answer));
        } else {
            /* A relay address, if the service gives access to one: published with the others, for a player who
               cannot reach this one directly. The code is shown only after this, so nobody joins before. */
            char server[128], user[160], pass[160], relay[64];
#ifdef __ANDROID__
            if (SDL_strstr(answer, "\"turn\"") != NULL || SDL_strstr(answer, "noRelay") != NULL) { /* (Android: always in the log) */
#else
            if (SDL_getenv("BT3_RELAY_LOG") != NULL && (SDL_strstr(answer, "\"turn\"") != NULL || SDL_strstr(answer, "noRelay") != NULL)) {
#endif
                char why[160] = ""; /* (a service that hands a login out with the room: one that is asked later says nothing here) */
                json_str(answer, "noRelay", why, sizeof(why));
                fprintf(stderr, "relay: the service %s%s\n", SDL_strstr(answer, "\"turn\"") != NULL ? "gave access" : "gave no access: ", why);
            }
            if (SDL_getenv("BT3_NO_RELAY") == NULL && json_str(answer, "server", server, sizeof(server)) && json_str(answer, "username", user, sizeof(user)) &&
                json_str(answer, "credential", pass, sizeof(pass)) && Relay_AllocateCancelable(job.sock, server, user, pass, relay, sizeof(relay), match_relay_cancelled) && !STOPPED()) {
                SDL_snprintf(body, sizeof(body), "{\"code\":\"%s\",\"key\":\"%s\",\"addrs\":[%s,\"relay=%s\"]}", roomCode, key, addrs, relay);
                POSTB("addrs", body, answer, sizeof(answer));
                SDL_strlcpy(relayAddr, relay, sizeof(relayAddr));
            }
        }
        if (STOPPED()) {
            SDL_snprintf(body, sizeof(body), "{\"code\":\"%s\",\"key\":\"%s\"}", roomCode, key);
            POSTB("leave", body, answer, sizeof(answer));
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
        Uint64 searched = SDL_GetTicks(), roomMade = searched;
        int quickSearch = job.role == 3;
        int expired = 0;
        for (;;) {
            Uint64 elapsed = SDL_GetTicks() - roomMade;
            Uint32 pollMs = elapsed < MATCH_HOST_FIRST_UNTIL_MS ? MATCH_HOST_FIRST_MS : elapsed < MATCH_HOST_MIDDLE_UNTIL_MS ? MATCH_HOST_MIDDLE_MS : MATCH_HOST_LATE_MS;
            if (!Match_BackgroundWait(pollMs, 1)) {
                expired = 1;
                break;
            }
            if (STOPPED()) {
                break;
            }
            if (!quickSearch && (job.role == 1 || job.role == 5) && SDL_GetTicks() - roomMade >= MATCH_ROOM_TTL_MS) {
                expired = 1;
                break;
            }
            if (job.role == 3 && again > 0 && SDL_GetTicks() - searched >= (Uint64)again * 1000) {
                /* A quick match that waits searches again from its room (every `again` seconds, as the service
                   says): someone nearer may have come, or (Auto) it now looks everywhere, and two who both wait
                   meet this way. The service holds the room meanwhile: someone who has joined it is not lost
                   ("joined": the poll below has them). */
                char ask[768];
                MatchStatus st;
                searched = SDL_GetTicks();
                match_perf_field(perfField, sizeof(perfField));
                SDL_snprintf(ask, sizeof(ask), "{\"v\":%d,\"rel\":%d,\"name\":\"%s\",\"country\":\"%s\",\"addrs\":[%s],\"queue\":\"%s\",\"who\":\"%s\",\"waited\":%d,\"area\":\"%s\",\"code\":\"%s\",\"key\":\"%s\"%s}",
                             job.version, PORT_RELEASE, name, job.country, addrs, job.queue, match_who(), (int)((searched - began) / 1000), job.area, roomCode, key, perfField);
                if (POSTB("quick", ask, answer, sizeof(answer)) && !STOPPED()) {
                    SDL_memset(&st, 0, sizeof(st));
                    if (SDL_strstr(answer, "\"role\":\"join\"") != NULL && json_peer(answer, &st)) { /* (its own room is gone) */
                        SDL_LockMutex(sM.lock);
                        SDL_strlcpy(sM.st.peerName, st.peerName, sizeof(sM.st.peerName));
                        SDL_memcpy(sM.st.peerAddr, st.peerAddr, sizeof(st.peerAddr));
                        sM.st.peerCount = st.peerCount;
                        sM.st.role = 2;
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
            if (POSTB("poll", body, answer, sizeof(answer))) {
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
                        POSTB("leave", body, answer, sizeof(answer)); /* the room has done its work: it is given up at once */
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
                        /* (a host that keeps its room for spectators: its match may have started meanwhile, on this socket) */
                        if (!STOPPED() && !Port_NetSession() && POSTB("relay", body, answer, sizeof(answer))) {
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
                                got = !STOPPED() && Relay_AllocateCancelable(job.sock, server, user, pass, relay, sizeof(relay), match_relay_cancelled);
                                SDL_SetAtomicInt(&sM.sockBusy, 0);
                                if (got && !STOPPED()) {
                                    char more[512];
                                    SDL_snprintf(more, sizeof(more), "{\"code\":\"%s\",\"key\":\"%s\",\"addrs\":[%s,\"relay=%s\"]}", roomCode, key, addrs, relay);
                                    POSTB("addrs", more, answer, sizeof(answer));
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
                    POSTB("leave", body, answer, sizeof(answer));
                    return 0;
                }
                if (SDL_strstr(answer, "no room") != NULL) {
                    if (!quickSearch) expired = 1;
                    break;
                }
            }
        }
        if (STOPPED()) {
            POSTB("leave", body, answer, sizeof(answer));
            return 0;
        }
        if (expired) {
            POSTB("leave", body, answer, sizeof(answer));
            set_state(-1, "The room expired after 10 minutes with nobody joining. Host another room to keep searching.");
            return 0;
        }
        if (job.role == 3) { /* (a quick match waits for as long as the player does) */
            POSTB("leave", body, answer, sizeof(answer));
            goto again;
        }
        set_state(-1, "Nobody joined: the room code has run out. Host again for a new one.");
    } else if (job.role == 4) { /* a spectator: the host's addresses (and the host learns this one's by its poll) */
        MatchStatus st;
        SDL_snprintf(body, sizeof(body), "{\"v\":%d,\"rel\":%d,\"lobby\":1,\"code\":\"%s\",\"name\":\"%s\",\"country\":\"%s\",\"addrs\":[%s]}", job.version, PORT_RELEASE, roomCode, name, job.country, addrs);
        if (!POSTB("watch", body, answer, sizeof(answer))) {
            set_state(-1, "The matchmaking service could not be reached (is the network up?).");
            return 0;
        }
        (void)retry_code_on_other_dragon_server(base, "watch", body, answer, sizeof(answer));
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
        SDL_snprintf(body, sizeof(body), "{\"v\":%d,\"rel\":%d,\"lobby\":1,\"code\":\"%s\",\"name\":\"%s\",\"country\":\"%s\",\"addrs\":[%s]}", job.version, PORT_RELEASE, roomCode, name, job.country, addrs);
        if (!POSTB("join", body, answer, sizeof(answer))) {
            set_state(-1, "Could not reach the Android + Switch production matchmaking server. No alternate server was tried.");
            return 0;
        }
        log_version_conflict("join by code", answer);
        (void)retry_code_on_other_dragon_server(base, "join", body, answer, sizeof(answer));
        (void)you;
        SDL_memset(&st, 0, sizeof(st));
        if (!json_peer(answer, &st)) {
            fprintf(stderr, "net: the service answered: %.200s\n", answer);
            set_state(-1, SDL_strstr(answer, "\"old\"") != NULL ? "Update available. Online servers are unreachable until you update." :
                          KEY_REFUSED(answer) ? key_refused(answer, "Room codes need an official release of the game. Playing by address still works.") :
                          SDL_strstr(answer, "version") != NULL ? "The host's game is a different version: both players need the same release." :
                          SDL_strstr(answer, "full") != NULL ? "Someone has already joined that room." :
                          SDL_strstr(answer, "no room") != NULL ? (DrNet_Mode() == 0 ? MATCH_NOROOM_DN : MATCH_NOROOM_PC) :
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
    /* A lobby's owner. The room lives as long as the lobby: asked every eight seconds
       for the members who have joined with the code (their addresses, as spectators', Match_Watchers); the lobby
       knocks at each and lets it through its relay. A relay address is asked for when the lobby says a member
       cannot reach it directly (Match_RelayAsk), once a member has come. */
    SDL_snprintf(body, sizeof(body), "{\"code\":\"%s\",\"key\":\"%s\",\"watch\":true,\"keep\":true}", roomCode, key);
    {
        int first = 1;
        while (!STOPPED()) {
            if (!first && SDL_GetAtomicInt(&sM.relayAsk) != 1 && !Match_BackgroundWait(MATCH_LOBBY_POLL_MS, 0)) break;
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
                if (POSTB("relay", ask, answer, sizeof(answer))) {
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
                        got = !STOPPED() && Relay_AllocateCancelable(job.sock, server, user, pass, relay, sizeof(relay), match_relay_cancelled);
                        SDL_SetAtomicInt(&sM.sockBusy, 0);
                        if (got && !STOPPED()) {
                            char more[512];
                            SDL_snprintf(more, sizeof(more), "{\"code\":\"%s\",\"key\":\"%s\",\"addrs\":[%s,\"relay=%s\"]}", roomCode, key, addrs, relay);
                            POSTB("addrs", more, answer, sizeof(answer));
                            SDL_strlcpy(relayAddr, relay, sizeof(relayAddr));
                            SDL_AddAtomicInt(&sM.relayGen, 1);
                        }
                    }
                }
                continue;
            }
            if (POSTB("poll", body, answer, sizeof(answer))) {
                if (SDL_strstr(answer, "no room") != NULL) {
                    set_state(-1, "The lobby's room code has run out (the matchmaking service no longer knows it). Members by address can still come.");
                    return 0;
                }
                json_watchers(answer);
            }
        }
    }
    SDL_snprintf(body, sizeof(body), "{\"code\":\"%s\",\"key\":\"%s\"}", roomCode, key);
    POSTB("leave", body, answer, sizeof(answer));
    return 0;
keep:
    /* A host that lets spectators in, once the other player has come: the room is kept while the match is on (the
       session ends this search, Match_Cancel), and asked every ten seconds for spectators who have come. */
    SDL_snprintf(body, sizeof(body), "{\"code\":\"%s\",\"key\":\"%s\",\"watch\":true,\"keep\":true}", roomCode, key);
    while (!STOPPED()) {
        if (!Match_BackgroundWait(MATCH_KEEP_POLL_MS, 0) || STOPPED()) {
            break;
        }
        if (POSTB("poll", body, answer, sizeof(answer))) {
            if (SDL_strstr(answer, "no room") != NULL) {
                return 0;
            }
            json_watchers(answer);
        }
    }
    SDL_snprintf(body, sizeof(body), "{\"code\":\"%s\",\"key\":\"%s\"}", roomCode, key);
    POSTB("leave", body, answer, sizeof(answer));
    return 0;
joined:
    /* The one who joined. If the host's direct addresses stay silent, the host asks for a relay address and adds it
       to the room: asked for here every two seconds, from the third second on, until the lobby ends this search
       (connected, or given up) or the address has come. */
    if (key[0] != '\0' && roomCode[0] != '\0') {
        MatchStatus st;
        int round, w, known, backgroundExpired = 0;
        SDL_LockMutex(sM.lock);
        known = sM.st.peerCount;
        SDL_UnlockMutex(sM.lock);
        SDL_snprintf(body, sizeof(body), "{\"code\":\"%s\",\"key\":\"%s\"}", roomCode, key);
        for (round = 0; round < 11 && !STOPPED(); round++) {
            if (!Match_BackgroundWait(round == 0 ? MATCH_JOIN_FIRST_POLL_MS : MATCH_JOIN_POLL_MS,
                                      job.role == 2 && job.queue[0] != '\0')) {
                backgroundExpired = 1;
                break;
            }
            if (STOPPED() || !POSTB("poll", body, answer, sizeof(answer))) {
                continue;
            }
            if (SDL_strstr(answer, "no room") != NULL) {
                break; /* (the host has given the room up: it is connected, or gone) */
            }
            SDL_memset(&st, 0, sizeof(st));
            if (json_peer(answer, &st) && SDL_strstr(answer, "relay=") != NULL && st.peerCount != known && !STOPPED()) {
                SDL_LockMutex(sM.lock);
                SDL_memcpy(sM.st.peerAddr, st.peerAddr, sizeof(st.peerAddr));
                sM.st.peerCount = st.peerCount;
                sM.st.addrGen++;
                SDL_UnlockMutex(sM.lock);
                break;
            }
        }
        if (backgroundExpired) {
            POSTB("leave", body, answer, sizeof(answer));
            set_state(-1, "The online connection was canceled after 3 minutes in the background.");
        }
    }
    return 0;
}

/* ---- for the lobby (net.c) ---- */

/* Starts looking: role 1 makes a room, role 2 joins room `code`. `sock` is the match's own UDP socket (not blocking),
   bound to `localPort`. */
void Match_Begin(int role, int sock, int localPort, const char *code, const char *name, int version) {
    extern int Port_StudioAntiCheatStatus(char *reasonOut, int reasonSize);
    int rankedSearch = DrNet_Mode() == 0 && DrRanked_Active();
    if (rankedSearch || role == 3) {
        char acReason[256];
        if (Port_StudioAntiCheatStatus(acReason, (int)sizeof(acReason)) != 0) {
            fprintf(stderr, "bt3: anticheat: protocol-level block in Match_Begin (role=%d ranked=%d): %s\n", role, rankedSearch, acReason);
            if (sM.lock == NULL) sM.lock = SDL_CreateMutex();
            set_state(-1, acReason);
            return;
        }
    }
    version = DrNet_WireVersion(version); /* (Dragon Net: the netcode and the simulation, net_dragon.h) */
#ifndef DRAGONRAGE_BTBR
    if (rankedSearch) version = 6001; /* the production BT3 service's adapted version for this ranked session */
#endif
    int i, n = 0;

    if (sM.lock == NULL) {
        sM.lock = SDL_CreateMutex();
    }
    if (sMatchServerLock == NULL) {
        sMatchServerLock = SDL_CreateMutex();
    }
    if (sM.thread != NULL) {
        SDL_DetachThread(sM.thread); /* (it stops by itself: its search number is no longer the current one) */
        sM.thread = NULL;
    }
    int nextGen = SDL_AddAtomicInt(&sM.gen, 1) + 1;
    SDL_SetAtomicInt(&sM.cancel, 0);
    SDL_SetAtomicInt(&sM.sockBusy, 0);
    SDL_LockMutex(sM.lock);
    SDL_memset(&sM.st, 0, sizeof(sM.st));
    sM.st.state = 1;
    sM.role = role;
    sM.sock = sock;
    sM.localPort = localPort;
    sM.version = version;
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
    SDL_strlcpy(sM.country, "UN", sizeof(sM.country)); /* public matchmaking metadata has no community profile dependency */
    if (sM.area[0] == '\0') SDL_strlcpy(sM.area, "auto", sizeof(sM.area));
    sM.url[0] = '\0';
    if (Match_CrossPlay()) {
        /* leave sM.url empty so match_thread uses match_url() (PC CrossPlay service) */
    } else if (DrRanked_Active()) {
        SDL_strlcpy(sM.url, DRNET_FRIENDLY_URL, sizeof(sM.url));
    } else if (match_server_selector_active()) {
        SDL_strlcpy(sM.url, match_server_active_url(), sizeof(sM.url));
    } else if (DrNet_Mode() == 0 && SDL_getenv("BT3_MATCH_URL") == NULL) {
#ifdef DRAGONRAGE_BTBR
        SDL_strlcpy(sM.url, match_server_active_url(), sizeof(sM.url));
#else
        SDL_strlcpy(sM.url, DRNET_FRIENDLY_URL, sizeof(sM.url));
#endif
    }
    sM.watchCount = 0;
    sM.watchGen++;
    MatchJob *job = (MatchJob *)SDL_calloc(1, sizeof(MatchJob));
    if (job != NULL) {
        job->gen = nextGen;
        job->role = sM.role;
        job->sock = sM.sock;
        job->localPort = sM.localPort;
        job->version = sM.version;
        job->watch = sM.watch;
        SDL_strlcpy(job->code, sM.code, sizeof(job->code));
        SDL_strlcpy(job->name, sM.name, sizeof(job->name));
        SDL_strlcpy(job->country, sM.country, sizeof(job->country));
        SDL_strlcpy(job->queue, sM.queue, sizeof(job->queue));
        SDL_strlcpy(job->area, sM.area, sizeof(job->area));
        SDL_strlcpy(job->base, sM.url, sizeof(job->base));
    }
    SDL_UnlockMutex(sM.lock);
    SDL_SetAtomicInt(&sM.relayAsk, 0);
    sM.thread = job != NULL ? SDL_CreateThread(match_thread, "bt3-match", job) : NULL;
    if (sM.thread == NULL) {
        SDL_free(job);
        set_state(-1, "The matchmaking could not be started.");
    }
}

/* ---- how many wait in each quick-match queue (for the window): asked in a thread of its own, now and then ---- */
static SDL_AtomicInt sQueueCount[MATCH_QUEUES], sQueueBusy;
static int sQueueVersion;
const char *const kMatchQueues[MATCH_QUEUES] = {"S", "T", "D10", "D15", "D20"};

static int SDLCALL queues_thread(void *arg) {
    char body[64], answer[512];
    const char *base;
    int i;

    (void)arg;
    SDL_snprintf(body, sizeof(body), "{\"v\":%d}", sQueueVersion);
    base = (DrNet_Mode() == 0 && SDL_getenv("BT3_MATCH_URL") == NULL) ? match_server_active_url() : NULL;
    if (http_post_to(base, "queues", body, answer, sizeof(answer)) && SDL_strstr(answer, "\"waiting\"") != NULL) {
        for (i = 0; i < MATCH_QUEUES; i++) {
            char key[16];
            const char *p;
            SDL_snprintf(key, sizeof(key), "\"%s\":", kMatchQueues[i]);
            p = SDL_strstr(answer, key);
            SDL_SetAtomicInt(&sQueueCount[i], p != NULL ? SDL_atoi(p + SDL_strlen(key)) + 1 : 0);
        }
    }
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
    if (http_post("hello", body, answer, sizeof(answer)) && (p = SDL_strstr(answer, "\"min\":")) != NULL) {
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
    if (SDL_GetAtomicInt(&sQueueBusy)) {
        return;
    }
    SDL_SetAtomicInt(&sQueueBusy, 1);
    sQueueVersion = DrNet_WireVersion(version);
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
    SDL_AddAtomicInt(&sM.gen, 1);
    SDL_SetAtomicInt(&sM.cancel, 1);
    if (sM.thread != NULL) {
        SDL_DetachThread(sM.thread);
        sM.thread = NULL;
    }
    if (sM.lock != NULL) {
        SDL_LockMutex(sM.lock);
        sM.st.state = 0;
        SDL_UnlockMutex(sM.lock);
    }
}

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
        printf("sign: post %s\n", http_post("hello", body, answer, sizeof(answer)) ? answer : "no answer");
    }
    fflush(stdout);
    return 0;
}

/* Ranked C/D Workers disabled: all ranked routes use Match_PostFriendlyRanked. */

/* Dragon Net presence only. Ranked routes must use Match_PostFriendlyRanked. */
/* Dragon Net (net_dragon.c): a POST to its service whatever the mode, <service>/v1/<what>; the answer's text in out
   (also an error's: {"error":...}). 0 = no answer. Never signed (the build key is the PC port's). */
int Match_PostDragon(const char *what, const char *json, char *out, size_t size) {
    char url[320];
    const char *base;
    int ok, presence = SDL_strcmp(what, "presence") == 0;
    out[0] = '\0';
    if (presence) {
        base = DrNet_ActiveUrl();
    } else {
        return 0; /* chat e o resto: desligado */
    }
    SDL_snprintf(url, sizeof(url), "%s/v1/%s", base, what);
    if (limit_before(base, out, size)) {
        return 1;
    }
    ok = limit_test(out, size) || http_post_native(url, json, NULL, out, size, NULL);
    if (limit_after(base, what, ok, out)) {
        ok = presence ? 0 : ok; /* (server A out of its requests: a failure for the switch to B) */
    }
    if (presence) {
        DrNet_NoteResult(base, ok && out[0] == '{');
    }
    return ok;
}

/* Ranked queue and connection lifecycle share the production service and signed headers used by Amistoso. */
int Match_PostFriendlyRanked(const char *what, const char *json, char *out, size_t size, int *httpStatus) {
    if (what == NULL || json == NULL || out == NULL || size == 0 ||
        (SDL_strcmp(what, "ranked/register") != 0 && SDL_strcmp(what, "ranked/profile") != 0 &&
         SDL_strcmp(what, "ranked/leaderboard") != 0 && SDL_strcmp(what, "ranked/queue") != 0 &&
         SDL_strcmp(what, "ranked/room") != 0 && SDL_strcmp(what, "ranked/lifecycle") != 0 &&
         SDL_strcmp(what, "ranked/result") != 0 && SDL_strcmp(what, "ranked/forfeit") != 0 &&
         SDL_strcmp(what, "ranked/match") != 0 && SDL_strcmp(what, "ranked/cancel") != 0 &&
         SDL_strcmp(what, "ranked/series") != 0)) {
        if (out != NULL && size > 0) out[0] = '\0';
        if (httpStatus) *httpStatus = 0;
        return 0;
    }
    out[0] = '\0';
    return http_post_once(DRNET_FRIENDLY_URL, what, json, out, size, httpStatus);
}

/* ---- for the Tag Team mod's rooms over the internet (tag_link.c): the same questions, on its own socket ---- */

/* This socket's address as the internet sees it ("ip:port"): STUN, Cloudflare's server then Google's. */
int TagLink_Stun(int sock, char *out, int size) {
    int ok;
    sStunFree = 1;
    ok = stun_ask(sock, "stun.cloudflare.com", 3478, out, (size_t)size) || stun_ask(sock, "stun.l.google.com", 19302, out, (size_t)size);
    sStunFree = 0;
    return ok;
}
/* This machine's address on its own network, with `port`. */
int TagLink_Lan(int port, char *out, int size) {
    return lan_address(port, out, (size_t)size);
}
/* A POST of `json` to `url` (the answer in out, error answers too). 0: nothing came back. Signed with the build key
   (net_sign.c), as Dragon Net's requests are: the Tag service only makes and joins rooms for the official game. A
   request refused for its time (this device's clock off) sets the clock by the service's and is sent once more. */
int TagLink_Http(const char *url, const char *json, char *out, int size) {
    const char *at = SDL_strstr(url, "://"), *path = at != NULL ? SDL_strchr(at + 3, '/') : NULL;
    int tries, ok = 0;
    for (tries = 0; tries < 2; tries++) {
        char sig[65], head[3][96];
        const char *headers[4] = {NULL, NULL, NULL, NULL};
        long long when = (long long)time(NULL) + SDL_GetAtomicInt(&sClockAhead);
        if (path != NULL && Sign_Request("POST", path, PORT_RELEASE, when, json, sig)) { /* (a program without a key: no headers) */
            SDL_snprintf(head[0], sizeof(head[0]), "X-BT3-Release: %d", PORT_RELEASE);
            SDL_snprintf(head[1], sizeof(head[1]), "X-BT3-Time: %lld", when);
            SDL_snprintf(head[2], sizeof(head[2]), "X-BT3-Sign: %s", sig);
            headers[0] = head[0];
            headers[1] = head[1];
            headers[2] = head[2];
        }
        ok = http_post_native(url, json, headers[0] != NULL ? headers : NULL, out, (size_t)size, NULL);
        if (!ok || headers[0] == NULL || SDL_strstr(out, "\"error\":\"time\"") == NULL) {
            break;
        }
        clock_learn(out);
    }
    return ok;
}

/*
 * The host's open files behind the game's file handles (plat_file.c).
 *
 * A handle the game holds says only which file it is and where its read position is: things that can be saved and
 * restored with the game's state. The operating system's file objects are kept here, outside that state, found by
 * the file's relative path and opened when first needed; a read always says where in the file it reads. So a frame
 * that is run again after a restore (online play rewinds and replays frames) opens and reads the same files and
 * gets the same data, and nothing is opened or closed twice. A few dozen files stay open; the one unused longest
 * is closed when another is needed.
 * (Its variables must NOT be part of the saved state: port/tools/make_state.py leaves this file out.)
 */
#if defined(__linux__) && !defined(__ANDROID__) && !defined(_GNU_SOURCE)
#define _GNU_SOURCE
#endif
#include <ctype.h>
#include <errno.h>
#include <stdint.h>
#include <limits.h>
#include "bt4_goku_costumes.h"
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <stdlib.h>
#include <SDL3/SDL.h>
#include "port_asset_bank.h"
#ifdef DR_HAVE_CHD
#include "dr_chd.h"
#endif
extern void Port_StateTouch(void *p, unsigned long n); /* gs/state.c */

extern const char *Port_FileRoot(void); /* plat_file.c: BT3_DATA or "gamedata" */

enum { SLOTS = 32 };
/* base: where the file starts in the host file (0, or its place inside an AFS archive) */
static struct { char rel[128]; FILE *fp; uint8_t *packed; int from_chd; uint64_t chd_base; long base, size, next; unsigned long used; } sSlot[SLOTS];
static unsigned long sClock;
static volatile int sLock;

#ifdef DR_HAVE_CHD
static DrChd *sDiscChd;
static int sDiscChdTried;

static DrChd *chd_mount(void) {
    if (!sDiscChdTried) {
        sDiscChdTried = 1;
        const char *env = getenv("BT3_DISC_CHD");
        char candidate[512];
        if (env != NULL && env[0] != '\0') {
            if (strncmp(env, "/proc/self/fd/", 14) == 0) {
                sDiscChd = dr_chd_open_fd(atoi(env + 14));
            } else {
                sDiscChd = dr_chd_open_path(env);
            }
        }
        if (sDiscChd == NULL) {
            snprintf(candidate, sizeof(candidate), "%s/disc.chd", Port_FileRoot());
            sDiscChd = dr_chd_open_path(candidate);
        }
        if (sDiscChd != NULL) {
            fprintf(stderr, "bt4: mounted CHD disc directly (%llu MB logical)\n",
                    (unsigned long long)(dr_chd_logical_size(sDiscChd) >> 20));
        }
    }
    return sDiscChd;
}
#endif

/* The archives themselves. An install may keep DATA/<NAME>.AFS whole under disc/ instead of a folder of loose files
   (the Android app does: writing ~20 000 small files is what made its install slow). A file "<name>/<index>.bin" that
   is not there as a loose file is then read from the archive, through its table: offset and size per entry. */
static struct { char part[64]; char path[512]; int from_chd; uint64_t chd_off; uint32_t count; uint32_t *toc; int tried; } sAfs[8];

#ifdef DR_HAVE_CHD
typedef struct {
    uint64_t base;
    int64_t size;
    int64_t pos;
} ChdFileStream;

static int chd_stream_read(void *cookie, char *buf, int n) {
    ChdFileStream *s = (ChdFileStream *)cookie;
    if (!s || !sDiscChd || n <= 0 || s->pos >= s->size) return 0;
    int64_t rem = s->size - s->pos;
    size_t want = (int64_t)n > rem ? (size_t)rem : (size_t)n;
    int64_t got = dr_chd_read(sDiscChd, s->base + (uint64_t)s->pos, buf, want);
    if (got <= 0) return 0;
    s->pos += got;
    return (int)got;
}

static fpos_t chd_stream_seek(void *cookie, fpos_t off, int whence) {
    ChdFileStream *s = (ChdFileStream *)cookie;
    int64_t next = s->pos;
    if (whence == SEEK_SET) next = (int64_t)off;
    else if (whence == SEEK_CUR) next = s->pos + (int64_t)off;
    else if (whence == SEEK_END) next = s->size + (int64_t)off;
    if (next < 0) next = 0;
    if (next > s->size) next = s->size;
    s->pos = next;
    return (fpos_t)s->pos;
}

static int chd_stream_close(void *cookie) {
    free(cookie);
    return 0;
}

#if defined(__GLIBC__) && !defined(__ANDROID__)
static ssize_t chd_cookie_read(void *cookie, char *buf, size_t n) {
    ChdFileStream *s = (ChdFileStream *)cookie;
    if (!s || !sDiscChd || n == 0 || s->pos >= s->size) return 0;
    int64_t rem = s->size - s->pos;
    size_t want = (int64_t)n > rem ? (size_t)rem : n;
    int64_t got = dr_chd_read(sDiscChd, s->base + (uint64_t)s->pos, buf, want);
    if (got <= 0) return 0;
    s->pos += got;
    return (ssize_t)got;
}

static int chd_cookie_seek(void *cookie, off64_t *off, int whence) {
    ChdFileStream *s = (ChdFileStream *)cookie;
    int64_t next = s->pos;
    if (whence == SEEK_SET) next = (int64_t)*off;
    else if (whence == SEEK_CUR) next = s->pos + (int64_t)*off;
    else if (whence == SEEK_END) next = s->size + (int64_t)*off;
    else return -1;
    if (next < 0) next = 0;
    if (next > s->size) next = s->size;
    s->pos = next;
    *off = (off64_t)next;
    return 0;
}
#endif

#ifdef __ANDROID__
extern FILE *funopen(const void *, int (*)(void *, char *, int),
                     int (*)(void *, const char *, int),
                     fpos_t (*)(void *, fpos_t, int),
                     int (*)(void *));
#endif
FILE *Port_ChdOpenSpan(uint64_t chd_off, long span) {
    if (span <= 0 || chd_mount() == NULL) return NULL;
#ifdef __ANDROID__
    ChdFileStream *s = (ChdFileStream *)calloc(1, sizeof(*s));
    if (!s) return NULL;
    s->base = chd_off;
    s->size = (int64_t)span;
    FILE *fp = funopen(s, chd_stream_read, NULL, chd_stream_seek, chd_stream_close);
    if (!fp) free(s);
    return fp;
#elif defined(__GLIBC__)
    ChdFileStream *s = (ChdFileStream *)calloc(1, sizeof(*s));
    if (!s) return NULL;
    s->base = chd_off;
    s->size = (int64_t)span;
    cookie_io_functions_t funcs = { chd_cookie_read, NULL, chd_cookie_seek, chd_stream_close };
    FILE *fp = fopencookie(s, "rb", funcs);
    if (!fp) free(s);
    return fp;
#else
    FILE *fp = tmpfile();
    if (!fp) return NULL;
    uint8_t *buf = (uint8_t *)malloc((size_t)span);
    if (!buf) { fclose(fp); return NULL; }
    int64_t got = dr_chd_read(sDiscChd, chd_off, buf, (size_t)span);
    if (got > 0) fwrite(buf, 1, (size_t)got, fp);
    free(buf);
    rewind(fp);
    return fp;
#endif
}

int Port_ChdFindIso(const char *iso_rel, uint64_t *off_out, uint64_t *size_out) {
    if (iso_rel == NULL || chd_mount() == NULL) return 0;
    return dr_chd_iso_find(sDiscChd, iso_rel, off_out, size_out);
}

uint8_t *Port_ChdReadFile(const char *iso_rel, size_t *size_out) {
    uint64_t off = 0, sz = 0;
    uint8_t *buf;
    if (iso_rel == NULL || chd_mount() == NULL || !dr_chd_iso_find(sDiscChd, iso_rel, &off, &sz) || sz == 0 || sz > (64u << 20)) {
        return NULL;
    }
    buf = (uint8_t *)malloc((size_t)sz);
    if (buf == NULL) return NULL;
    if (dr_chd_read(sDiscChd, off, buf, (size_t)sz) != (int64_t)sz) {
        free(buf);
        return NULL;
    }
    if (size_out != NULL) *size_out = (size_t)sz;
    return buf;
}
#else
#ifdef __ANDROID__
extern FILE *funopen(const void *, int (*)(void *, char *, int),
                     int (*)(void *, const char *, int),
                     fpos_t (*)(void *, fpos_t, int),
                     int (*)(void *));
#endif
FILE *Port_ChdOpenSpan(uint64_t chd_off, long span) { (void)chd_off; (void)span; return NULL; }
int Port_ChdFindIso(const char *iso_rel, uint64_t *off_out, uint64_t *size_out) {
    (void)iso_rel; (void)off_out; (void)size_out; return 0;
}
uint8_t *Port_ChdReadFile(const char *iso_rel, size_t *size_out) {
    (void)iso_rel; (void)size_out; return NULL;
}
#endif

int Port_AfsSpan(const char *rel, char *path, unsigned n, long *base, long *size) {
    char part[64];
    const char *slash = strchr(rel, '/');
    int index, i, k;
    size_t pl;

    if (slash == NULL || (pl = (size_t)(slash - rel)) == 0 || pl >= sizeof(part) || strchr(slash + 1, '/') != NULL ||
        sscanf(slash + 1, "%d.bin", &index) != 1 || index < 0) {
        return 0;
    }
    memcpy(part, rel, pl);
    part[pl] = '\0';
    for (i = 0; i < 8 && sAfs[i].tried && strcmp(sAfs[i].part, part) != 0; i++) {
    }
    if (i == 8) {
        return 0;
    }
    if (!sAfs[i].tried) {
        FILE *fp;
        uint8_t head[8];
        sAfs[i].tried = 1;
        snprintf(sAfs[i].part, sizeof(sAfs[i].part), "%s", part);
        k = snprintf(sAfs[i].path, sizeof(sAfs[i].path), "%s/disc/DATA/", Port_FileRoot());
        for (pl = 0; part[pl] != '\0' && k < (int)sizeof(sAfs[i].path) - 5; pl++) {
            sAfs[i].path[k++] = (char)toupper((unsigned char)part[pl]);
        }
        snprintf(sAfs[i].path + k, sizeof(sAfs[i].path) - (size_t)k, ".AFS");
        fp = fopen(sAfs[i].path, "rb");
        if (fp != NULL) {
            if (fread(head, 1, 8, fp) == 8 && memcmp(head, "AFS", 4) == 0) {
                uint32_t count = (uint32_t)head[4] | (uint32_t)head[5] << 8 | (uint32_t)head[6] << 16 | (uint32_t)head[7] << 24;
                uint8_t *raw = count < 0x100000 ? malloc((size_t)count * 8) : NULL;
                if (raw != NULL && fread(raw, 8, count, fp) == count) {
                    sAfs[i].toc = malloc((size_t)count * 8);
                    for (k = 0; sAfs[i].toc != NULL && k < (int)count * 2; k++) {
                        sAfs[i].toc[k] = (uint32_t)raw[k * 4] | (uint32_t)raw[k * 4 + 1] << 8 | (uint32_t)raw[k * 4 + 2] << 16 |
                                         (uint32_t)raw[k * 4 + 3] << 24;
                    }
                    sAfs[i].count = sAfs[i].toc != NULL ? count : 0;
                    fprintf(stderr, "bt3: archive %s: %u files\n", sAfs[i].path, sAfs[i].count);
                }
                free(raw);
            }
            fclose(fp);
        }
#ifdef DR_HAVE_CHD
        else if (chd_mount() != NULL) {
            char isoRel[128];
            uint64_t afsOff = 0, afsSz = 0;
            int m = snprintf(isoRel, sizeof(isoRel), "DATA/");
            for (pl = 0; part[pl] != '\0' && m < (int)sizeof(isoRel) - 5; pl++) {
                isoRel[m++] = (char)toupper((unsigned char)part[pl]);
            }
            snprintf(isoRel + m, sizeof(isoRel) - (size_t)m, ".AFS");
            if (dr_chd_iso_find(sDiscChd, isoRel, &afsOff, &afsSz) &&
                dr_chd_read(sDiscChd, afsOff, head, 8) == 8 && memcmp(head, "AFS", 4) == 0) {
                uint32_t count = (uint32_t)head[4] | (uint32_t)head[5] << 8 | (uint32_t)head[6] << 16 | (uint32_t)head[7] << 24;
                uint8_t *raw = count < 0x100000 ? malloc((size_t)count * 8) : NULL;
                if (raw != NULL && dr_chd_read(sDiscChd, afsOff + 8, raw, (size_t)count * 8) == (int64_t)((size_t)count * 8)) {
                    sAfs[i].toc = malloc((size_t)count * 8);
                    for (k = 0; sAfs[i].toc != NULL && k < (int)count * 2; k++) {
                        sAfs[i].toc[k] = (uint32_t)raw[k * 4] | (uint32_t)raw[k * 4 + 1] << 8 | (uint32_t)raw[k * 4 + 2] << 16 |
                                         (uint32_t)raw[k * 4 + 3] << 24;
                    }
                    sAfs[i].count = sAfs[i].toc != NULL ? count : 0;
                    sAfs[i].from_chd = 1;
                    sAfs[i].chd_off = afsOff;
                    fprintf(stderr, "bt4: CHD archive %s: %u files\n", isoRel, sAfs[i].count);
                }
                free(raw);
            }
        }
#endif
    }
    if (sAfs[i].toc == NULL || (uint32_t)index >= sAfs[i].count) {
        return 0;
    }
    if (sAfs[i].from_chd) {
        snprintf(path, n, "chd:%llu", (unsigned long long)(sAfs[i].chd_off + (uint64_t)sAfs[i].toc[index * 2]));
        *base = 0;
        *size = (long)sAfs[i].toc[index * 2 + 1];
        return 2;
    }
    snprintf(path, n, "%s", sAfs[i].path);
    *base = (long)sAfs[i].toc[index * 2];
    *size = (long)sAfs[i].toc[index * 2 + 1];
    return 1;
}

/* The same from another thread (the labels' thread, menu_labels.c): the first look at an archive reads its table. */
int Port_AfsSpanShared(const char *rel, char *path, unsigned n, long *base, long *size) {
    int r;
    while (__sync_lock_test_and_set(&sLock, 1)) {
    }
    r = Port_AfsSpan(rel, path, n, base, size);
    __sync_lock_release(&sLock);
    return r;
}

/* Opens the host file the game gets for `rel` (its path under the data root) and says which it is: a stage or a
   song added from outside the disc (the stage / song list names the file), else the file under mods/, else the
   original. NULL if there is none; `path` then holds the last place looked at. This is the ONE place that
   decides which file is loaded: the gameplay fingerprint (plat_fprint.c) hashes what this opens. */
static FILE *open_loose(const char *rel, char *path, size_t n) {
    extern int PortStages_Alias(const char *rel, char *out, unsigned n); /* plat_stages.c */
    extern int PortSongs_Alias(const char *rel, char *out, unsigned n);  /* plat_songs.c: the same for a song */
    char target[256];
    FILE *fp = NULL;
    extern int R5_ModernPath(const char *,char *,int);
    if(R5_ModernPath(rel,path,(int)n))return fopen(path,"rb");

    if (strncmp(rel, BT4_GOKU_COSTUME_PATH, sizeof(BT4_GOKU_COSTUME_PATH) - 1) == 0 ||
        strncmp(rel, BT4_EXCLUSIVE_MODEL_PATH, sizeof(BT4_EXCLUSIVE_MODEL_PATH) - 1) == 0) {
        Port_GokuCostumePath(rel, path, n);
        return fopen(path, "rb");
    }

    /* a stage added from outside the disc: the game asks for a file id past the disc's own, and the file is
       the one the stage list names (plat_stages.c), under the data folder */
    if (PortStages_Alias(rel, target, (unsigned)sizeof(target)) || PortSongs_Alias(rel, target, (unsigned)sizeof(target))) {
        snprintf(path, n, "%s", target); /* as it is (the stages / songs folder), or in the data */
        fp = fopen(path, "rb");
        if (fp == NULL) {
            snprintf(path, n, "%s/%s", Port_FileRoot(), target);
            fp = fopen(path, "rb");
        }
    }
    if (fp == NULL && !getenv("BT4_SAFE_MODE")) {
        extern const char *Port_ModRedirect(const char *rel);
        const char *modp = Port_ModRedirect(rel);
        if (modp != NULL) {
            snprintf(path, n, "%s", modp);
            fp = fopen(path, "rb");
        }
    }
    if(fp==NULL&&getenv("BT4_PTBR_ROOT")){
        snprintf(path,n,"%s/gamedata/mods/%s",getenv("BT4_PTBR_ROOT"),rel);fp=fopen(path,"rb");
    }
    if (fp == NULL) { /* a file under mods/ wins over the original */
        snprintf(path, n, "%s/mods/%s", Port_FileRoot(), rel);
        fp = fopen(path, "rb");
    }
    if (fp == NULL) {
        snprintf(path, n, "%s/%s", Port_FileRoot(), rel);
        fp = fopen(path, "rb");
    }
    return fp;
}

FILE *Port_FileOpenHost(const char *rel, char *path, size_t n) {
    FILE *fp = open_loose(rel, path, n);
    return fp ? fp : Port_BankFopen(path, "rb");
}

static int slot_of(const char *rel) {
    char path[512];
    char redir[128];
    const char *cacheKey = rel;
    int i, old = 0;
    long base = 0, span = -1;
    FILE *fp;
    uint8_t *packed = NULL;
    int studioStageId = -1;
    int from_chd = 0;
    uint64_t chd_base = 0;
    long size = -1;
    static int last;
    if ((sSlot[last].fp || sSlot[last].packed || sSlot[last].from_chd) && strcmp(sSlot[last].rel, cacheKey) == 0) {
        sSlot[last].used = ++sClock;
        return last;
    }

    for (i = 0; i < SLOTS; i++) {
        if ((sSlot[i].fp || sSlot[i].packed || sSlot[i].from_chd) && strcmp(sSlot[i].rel, cacheKey) == 0) {
            sSlot[i].used = ++sClock;
            last = i;
            return i;
        }
    }
    {
        extern int PortStages_StudioIdForRel(const char *rel);
        studioStageId = PortStages_StudioIdForRel(rel);
    }
    {
        extern int PortStages_Alias(const char *rel, char *out, unsigned n);
        if (PortStages_Alias(rel, redir, (unsigned)sizeof(redir)) && strncmp(redir, "@disc:", 6) == 0) {
            rel = redir + 6;
        }
    }
    fp = open_loose(rel, path, sizeof(path));
    if (!fp) packed = Port_BankLoad(path, &size);
    if (fp == NULL && packed == NULL) {
        int afs_r = Port_AfsSpan(rel, path, (unsigned)sizeof(path), &base, &span);
        if (afs_r == 1) { /* inside loose AFS archive */
            fp = fopen(path, "rb");
        }
#ifdef DR_HAVE_CHD
        else if (afs_r == 2 && strncmp(path, "chd:", 4) == 0 && chd_mount() != NULL) {
            from_chd = 1;
            chd_base = strtoull(path + 4, NULL, 10);
            size = span;
        } else if (chd_mount() != NULL && strncmp(rel, "disc/", 5) == 0) {
            uint64_t foff = 0, fsz = 0;
            if (dr_chd_iso_find(sDiscChd, rel + 5, &foff, &fsz)) {
                from_chd = 1;
                chd_base = foff;
                size = (long)fsz;
            }
        }
#endif
    }
    if (fp == NULL && packed == NULL && !from_chd) {
        /* the game asks again and again for a file it cannot do without (a modified disc of another layout: a
           phone's log grew to 120 MB of this one line): said the first times, then at every power of two */
        static char lastMissing[256];
        static unsigned repeats;
        if (strcmp(lastMissing, path) != 0) {
            snprintf(lastMissing, sizeof(lastMissing), "%s", path);
            repeats = 0;
        }
        repeats++;
        if (repeats <= 3 || (repeats & (repeats - 1)) == 0) {
            fprintf(stderr, "bt3: file not found: %s (%s)%s\n", path, strerror(errno),
                    repeats > 3 ? " (asked for again and again: the game data does not have it)" : "");
        }
        return -1;
    }
    for (i = 0; i < SLOTS; i++) {
        if (!sSlot[i].fp && !sSlot[i].packed && !sSlot[i].from_chd) {
            old = i;
            break;
        }
        if (sSlot[i].used < sSlot[old].used) {
            old = i;
        }
    }
    if (sSlot[old].fp != NULL) {
        fclose(sSlot[old].fp);
    }
    snprintf(sSlot[old].rel, sizeof(sSlot[old].rel), "%s", cacheKey);
    free(sSlot[old].packed);
    sSlot[old].fp = fp;
    sSlot[old].packed = packed;
    sSlot[old].from_chd = from_chd;
    sSlot[old].chd_base = chd_base;
    sSlot[old].base = base;
    if (fp && span >= 0) {
        size = span;
    } else if (fp) {
        fseek(fp, 0, SEEK_END);
        size = ftell(fp);
    }
    sSlot[old].size = size;
    if (studioStageId >= 0 && size > 256 && size <= 16L * 1024L * 1024L) {
        extern void PortStages_ApplyStudioLook(int stageId, void *file, int capacity);
        uint8_t *buf = sSlot[old].packed;
        if (!buf) {
            buf = (uint8_t *)malloc((size_t)size);
            if (buf) {
                size_t got = 0;
#ifdef DR_HAVE_CHD
                if (from_chd && sDiscChd != NULL) {
                    int64_t r = dr_chd_read(sDiscChd, chd_base, buf, (size_t)size);
                    got = r > 0 ? (size_t)r : 0;
                } else
#endif
                if (fp && fseek(fp, base, SEEK_SET) == 0) {
                    got = fread(buf, 1, (size_t)size, fp);
                }
                if ((long)got == size) {
                    if (fp) { fclose(fp); }
                    sSlot[old].fp = NULL;
                    sSlot[old].from_chd = 0;
                    sSlot[old].packed = buf;
                } else {
                    free(buf);
                    buf = NULL;
                }
            }
        }
        if (buf) {
            PortStages_ApplyStudioLook(studioStageId, buf, (int)size);
        }
    }
    {
        extern int Port_StageFits(const char *rel, long size); /* plat_stages.c */
        extern int Port_StageBufSize(void);
        if (!Port_StageFits(cacheKey, sSlot[old].size)) {
            fprintf(stderr, "bt3: the stage file %s is %ld bytes; the game has room for %d. It cannot be loaded.\n", path, sSlot[old].size,
                    Port_StageBufSize());
            fflush(NULL);
#ifdef __ANDROID__
            _Exit(2);
#else
            exit(2);
#endif
        }
    }
    sSlot[old].used = ++sClock;
    last = old;
    sSlot[old].next = -1;
    return old;
}

/* A file that a mod which is on answers (plat_mods.c), opened; NULL = not one. These are not kept open and nothing
   about them is remembered: the Mod Manager and Create a Character switch them, write them again
   and delete them while the game runs. */
extern const char *Port_ModRedirect(const char *rel);

static FILE *mod_open(const char *rel) {
    const char *path = Port_ModRedirect(rel);

    return path != NULL ? fopen(path, "rb") : NULL;
}

/* The file's size in bytes, or -1 if there is no such file. */
extern long Bt4DuelRead(int,long,void *,size_t);
static int duelIndex(const char *rel){
    const char *p=rel+sizeof(BT4_EXCLUSIVE_MODEL_PATH)-1;
    if(p[0]<'0'||p[0]>'1'||p[1]<'0'||p[1]>'9'||strcmp(p+2,".bin"))return 6;
    return (10*(p[0]-'0')+p[1]-'0')/2;
}
long Port_FileSize(const char *rel) {
    if(!strncmp(rel,BT4_EXCLUSIVE_MODEL_PATH,sizeof(BT4_EXCLUSIVE_MODEL_PATH)-1))
        return Bt4DuelRead(duelIndex(rel),0,NULL,0);
    long size;
    int i;
    FILE *fp;
    while (__sync_lock_test_and_set(&sLock, 1)) {
    }
    fp = mod_open(rel);
    if (fp != NULL) {
        fseek(fp, 0, SEEK_END);
        size = ftell(fp);
        fclose(fp);
        __sync_lock_release(&sLock);
        return size;
    }
    i = slot_of(rel);
    size = i < 0 ? -1 : sSlot[i].size;
    __sync_lock_release(&sLock);
    return size;
}

/* Reads `bytes` bytes at `offset`; returns how many there were. */
size_t Port_FileReadAt(const char *rel, long offset, void *buf, size_t bytes) {
    if(!strncmp(rel,BT4_EXCLUSIVE_MODEL_PATH,sizeof(BT4_EXCLUSIVE_MODEL_PATH)-1)){
        Port_StateTouch(buf,bytes);
        long n=Bt4DuelRead(duelIndex(rel),offset,buf,bytes);
        return n>0?(size_t)n:0;
    }
    size_t got = 0;
    int i;
    FILE *fp;
    while (__sync_lock_test_and_set(&sLock, 1)) {
    }
    fp = mod_open(rel);
    if (fp != NULL) {
        if (fseek(fp, offset, SEEK_SET) == 0) {
            Port_StateTouch(buf, bytes);
            got = fread(buf, 1, bytes, fp);
        }
        fclose(fp);
        __sync_lock_release(&sLock);
        return got;
    }
    i = slot_of(rel);
    if (i >= 0 && offset >= 0 && offset < sSlot[i].size) {
        if ((long)bytes > sSlot[i].size - offset) { /* (in an archive the next file follows) */
            bytes = (size_t)(sSlot[i].size - offset);
        }
        if (sSlot[i].packed) {
            got = bytes;
            Port_StateTouch(buf, got);
            memcpy(buf, sSlot[i].packed + offset, got);
        }
#ifdef DR_HAVE_CHD
        else if (sSlot[i].from_chd && sDiscChd != NULL) {
            Port_StateTouch(buf, bytes);
            int64_t r = dr_chd_read(sDiscChd, sSlot[i].chd_base + (uint64_t)offset, buf, bytes);
            got = r > 0 ? (size_t)r : 0;
        }
#endif
        else if (sSlot[i].fp) {
            /* Only reuse the cursor after a complete read. A rewind, failed seek,
               short read or slot replacement always forces a real seek. */
            int sequential;
            fp = sSlot[i].fp;
            sequential = sSlot[i].next == offset;
            sSlot[i].next = -1;
            if (sequential || fseek(fp, sSlot[i].base + offset, SEEK_SET) == 0) {
                Port_StateTouch(buf, bytes); /* (gs/state.c: file data straight into watched memory) */
                got = fread(buf, 1, bytes, fp);
#ifdef __ANDROID__
                {   /* BT3_TEST_READ_FAIL=<n>: the n-th read gives nothing (testing what follows) */
                    static int failAt = -1, reads;
                    if (failAt < 0) {
                        failAt = getenv("BT3_TEST_READ_FAIL") != NULL ? atoi(getenv("BT3_TEST_READ_FAIL")) : 0;
                    }
                    if (failAt > 0 && ++reads == failAt) {
                        got = 0;
                        errno = EIO;
                    }
                }
#endif
                if (got < bytes) {
                    /* The game's file functions give zeros for what was not read, and on a phone the file object can stop
                       working (the shared storage's service went away and came back): a model then seemed empty and the
                       battle crashed binding it (BtlObjMdl_BindFiles+0x30). Said, and read again through a new file object. */
                    static int told;
                    int why = errno, k;
                    char rel2[128];
                    size_t first = got;
                    snprintf(rel2, sizeof(rel2), "%s", rel);
                    for (k = 0; k < 3 && got < bytes; k++) {
                        fclose(sSlot[i].fp);
                        sSlot[i].fp = NULL;
                        i = slot_of(rel2);
                        if (i < 0 || sSlot[i].fp == NULL || fseek(sSlot[i].fp, sSlot[i].base + offset + (long)got, SEEK_SET) != 0) {
                            break;
                        }
                        got += fread((char *)buf + got, 1, bytes - got, sSlot[i].fp);
                    }
                    if (told < 16) {
                        told++;
                        fprintf(stderr, "bt3: reading %s: %zu of %zu bytes (%s); after opening it again %zu\n", rel2, first, bytes,
                                strerror(why), got);
                    }
                } else if (got <= (size_t)(LONG_MAX - offset) && !ferror(fp)) {
                    sSlot[i].next = offset + (long)got;
                }
            }
        }
    }
    __sync_lock_release(&sLock);
    return got;
}

/* ---- Whole files read on a thread of their own (plat_file.c Port_FileReadRawStart, src/sys/file.c, for
   src/battle/view_a_d.c). Here, not in plat_file.c: these variables are the host's, never saved or put back with the game's. ----
   The character select's fighter read its model and motions (up to 2.2 MB, more on a first read from the phone's
   storage) on the game's thread, in the frame the cursor came to rest: that frame took tens of milliseconds more on
   the machine showing the 3D select, and only there. Online, the other machine (the game's own select) went on and
   then waited for it, or ran ahead on a guess and went back: frames dropped on both sides, at every fighter the cursor
   stopped on. (Both on the 3D select, the two machines stopped at the same blank, the cursors being the same on both,
   and neither waited for the other.) Here the file is read in pieces (the file layer's lock is held for one piece at a
   time: the game's own reads are not kept waiting), and the frame only asks whether it is there. The buffer is the
   caller's (the viewer's own memory, outside the game's state): it is not touched once Port_FileReadRawCancel is back. */
enum { RAW_JOBS = 8, RAW_PIECE = 256 * 1024 };
enum { RAW_FREE, RAW_QUEUED, RAW_READING, RAW_DONE, RAW_DROPPED }; /* (dropped: cancelled while being read) */
typedef struct {
    char rel[128];
    void *buf;
    int cap, got, state;
    uint32_t seq;
} RawJob;
static RawJob sRaw[RAW_JOBS];
static SDL_Mutex *sRawLock;
static SDL_Condition *sRawWake, *sRawIdle;
static SDL_Thread *sRawThread;
static uint32_t sRawSeq;
static int sRawBroken; /* no thread: every read in the caller's frame */

static int SDLCALL raw_thread(void *arg) {
    (void)arg;
    SDL_LockMutex(sRawLock);
    for (;;) {
        RawJob *job = NULL;
        uint32_t oldest = 0;
        int i, got = 0;
        long size;
        char rel[128];
        void *buf;
        int cap;

        for (i = 0; i < RAW_JOBS; i++) { /* the oldest asked first */
            if (sRaw[i].state == RAW_QUEUED && (job == NULL || sRaw[i].seq - oldest > 0x80000000u)) {
                job = &sRaw[i];
                oldest = job->seq;
            }
        }
        if (job == NULL) {
            SDL_SignalCondition(sRawIdle);
            SDL_WaitCondition(sRawWake, sRawLock);
            continue;
        }
        job->state = RAW_READING;
        memcpy(rel, job->rel, sizeof(rel));
        buf = job->buf;
        cap = job->cap;
        SDL_UnlockMutex(sRawLock);
        size = Port_FileSize(rel);
        if (size >= 0) {
            while (got < cap) {
                size_t want = cap - got < RAW_PIECE ? (size_t)(cap - got) : RAW_PIECE;
                size_t n = Port_FileReadAt(rel, got, (char *)buf + got, want);
                int stop;

                got += (int)n;
                SDL_LockMutex(sRawLock);
                stop = job->state != RAW_READING; /* (cancelled meanwhile) */
                SDL_UnlockMutex(sRawLock);
                if (n < want || stop) {
                    break;
                }
            }
        }
        SDL_LockMutex(sRawLock);
        if (job->state == RAW_READING) {
            job->got = got;
            job->state = RAW_DONE;
        } else {
            job->state = RAW_FREE; /* (dropped: nobody waits for it, its buffer is not written any more) */
        }
        SDL_SignalCondition(sRawIdle);
    }
    return 0;
}

/* A read of file `rel` into buf, begun: its number (1..), or 0 (no thread: the caller reads it in its frame). */
int Port_FcacheReadStart(const char *rel, void *buf, int cap) {
    int i;

    if (sRawBroken || buf == NULL || cap <= 0) {
        return 0;
    }
    if (sRawThread == NULL) {
        sRawLock = SDL_CreateMutex();
        sRawWake = SDL_CreateCondition();
        sRawIdle = SDL_CreateCondition();
        if (sRawLock == NULL || sRawWake == NULL || sRawIdle == NULL ||
            (sRawThread = SDL_CreateThread(raw_thread, "file reads", NULL)) == NULL) {
            fprintf(stderr, "bt3: select: no thread for the fighters' files: read in the game's frame\n");
            sRawBroken = 1;
            return 0;
        }
    }
    SDL_LockMutex(sRawLock);
    for (i = 0; i < RAW_JOBS && sRaw[i].state != RAW_FREE; i++) {
    }
    if (i == RAW_JOBS) {
        SDL_UnlockMutex(sRawLock);
        return 0;
    }
    snprintf(sRaw[i].rel, sizeof(sRaw[i].rel), "%s", rel);
    sRaw[i].buf = buf;
    sRaw[i].cap = cap;
    sRaw[i].got = 0;
    sRaw[i].seq = ++sRawSeq;
    sRaw[i].state = RAW_QUEUED;
    SDL_SignalCondition(sRawWake);
    SDL_UnlockMutex(sRawLock);
    return i + 1;
}

/* The bytes read by read `job` (Port_FileReadRawStart), its number then free again; -1: not yet. */
int Port_FileReadRawPoll(int job) {
    int got = 0;

    if (job < 1 || job > RAW_JOBS || sRawLock == NULL) {
        return 0;
    }
    SDL_LockMutex(sRawLock);
    if (sRaw[job - 1].state == RAW_QUEUED || sRaw[job - 1].state == RAW_READING) {
        got = -1;
    } else if (sRaw[job - 1].state == RAW_DROPPED) {
        got = 0; /* (cancelled: the thread frees it as it lets go) */
    } else {
        got = sRaw[job - 1].state == RAW_DONE ? sRaw[job - 1].got : 0;
        sRaw[job - 1].state = RAW_FREE;
    }
    SDL_UnlockMutex(sRawLock);
    return got;
}

/* Every read begun is dropped; back once none of them writes into its buffer any more (the viewer's memory is let go). */
void Port_FileReadRawCancel(void) {
    int i, busy;

    if (sRawLock == NULL) {
        return;
    }
    SDL_LockMutex(sRawLock);
    for (i = 0; i < RAW_JOBS; i++) {
        sRaw[i].state = sRaw[i].state == RAW_READING ? RAW_DROPPED : RAW_FREE;
    }
    for (;;) { /* (the one being read stops at its next piece) */
        busy = 0;
        for (i = 0; i < RAW_JOBS; i++) {
            busy |= sRaw[i].state == RAW_DROPPED;
        }
        if (!busy) {
            break;
        }
        SDL_WaitCondition(sRawIdle, sRawLock);
    }
    SDL_UnlockMutex(sRawLock);
}

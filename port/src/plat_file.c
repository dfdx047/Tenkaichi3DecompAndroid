/*
 * The game's file access on PC.
 *
 * The game reads everything through CRI's ADXF library: three AFS archives ("partitions" 0..2), files addressed by
 * (partition, index), read in 2048-byte sectors, asynchronously. Here an archive is a FOLDER of loose files made by
 * port/tools/extract_disc.py (<root>/pzs3us1/00042.bin is partition 1, index 42) and a read finishes at once.
 * <root> is the environment variable BT3_DATA, or "gamedata". A file in <root>/mods/<same relative path> is used
 * instead of the original: that is the whole modding mechanism for now.
 */
#include <ctype.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include "plat_stages.h"
#include "plat_songs.h"
#include "plat_game.h"

#define SECTOR 2048
enum { STAT_STOP = 1, STAT_READING = 2, STAT_READEND = 3, STAT_ERROR = 4 };

/* What the game holds for an open file. Only what can be saved and restored with the game's state: which file, its
   size, the read position, the status. The host's own file objects are in plat_fcache.c. */
typedef struct PortFile {
    char rel[128];
    int32_t sizeSct;
    int32_t posSct;
    int32_t stat;
} PortFile;

extern long Port_FileSize(const char *rel); /* plat_fcache.c */
extern void Port_TestSlow(int what, int amount); /* gs/net.c: testing, a machine that is slow at this */
extern size_t Port_FileReadAt(const char *rel, long offset, void *buf, size_t bytes);

static char sPartDir[8][64];
static const char *partition_dir(int ptid) {
#ifdef DRAGONRAGE_BTBR
    static const char *btbr[] = {"pak3br0", "pak3br1", "pak3br2", "pak3br3", "pak3br4"};
    if (ptid >= 0 && ptid < 5) return btbr[ptid];
#endif
    static const char *bt4[] = {"pzs4us0", "pzs4us1", "pzs4us2", "pzs4us3"};
    if (PortGame_IsBT4() && ptid >= 0 && ptid < 4) return bt4[ptid];
    return sPartDir[ptid & 7];
}
char gPortMoviePath[512]; /* host path of the movie file opened last */
int Port_FilePath(int ptid, int flid, const char *fname, char *out, int size);
extern void *Port_LowAlloc(size_t size); /* plat_mem.c */
extern void Port_LowFree(void *addr);
extern const char *Port_ModRedirect(const char *rel); /* plat_mods.c */

static const char *root(void) {
    const char *r = getenv("BT3_DATA");
    return r != NULL ? r : "gamedata";
}
const char *Port_FileRoot(void) { return root(); }

/* BT3_FILE_ALIAS="rel=target;rel=target": a file the game asks for (its path under the data root) served from
   somewhere else. A missing archive entry (a new id) gets a host file this way. The manifest of added stages
   (port/plat_stages.c) is checked first. */
static const char *alias_target(const char *rel) {
    static char buf[512];
    const char *list = getenv("BT3_FILE_ALIAS");
    const char *p, *eq, *end;
    size_t rl = strlen(rel);

    if (PortStages_Alias(rel, buf, sizeof(buf))) {
        return buf;
    }
    if (PortSongs_Alias(rel, buf, sizeof(buf))) {
        return buf;
    }
    if (list == NULL) {
        return NULL;
    }
    for (p = list; *p != '\0'; p = end + 1) {
        eq = strchr(p, '=');
        end = strchr(p, ';');
        if (eq == NULL || (end != NULL && eq > end)) {
            if (end == NULL) break;
            continue;
        }
        if ((size_t)(eq - p) == rl && strncmp(p, rel, rl) == 0) {
            size_t n = end != NULL ? (size_t)(end - (eq + 1)) : strlen(eq + 1);
            if (n >= sizeof(buf)) n = sizeof(buf) - 1;
            memcpy(buf, eq + 1, n);
            buf[n] = '\0';
            return buf;
        }
        if (end == NULL) break;
    }
    return NULL;
}

static PortFile *open_rel(const char *rel) {
    PortFile *f;
    long size = Port_FileSize(rel); /* (says so itself when the file is missing) */

    if (size < 0) {
        return NULL;
    }
    f = Port_LowAlloc(sizeof(PortFile)); /* the game keeps the handle in a 4-byte pointer */
    snprintf(f->rel, sizeof(f->rel), "%s", rel);
    f->sizeSct = (int32_t)((size + SECTOR - 1) / SECTOR);
    f->stat = STAT_STOP;
    return f;
}

/* The host path of a game file, for code that reads files itself (the sound streams): file `flid` of partition
   `ptid`, or with `fname` a loose file of the disc's data directory. A file under mods/ wins. 0 = not found. */
int Port_FilePath(int ptid, int flid, const char *fname, char *out, int size) {
    char rel[256];
    FILE *fp;
    int n;

    if (fname != NULL) {
        n = snprintf(rel, sizeof(rel), "disc/DATA/");
        for (; *fname != '\0' && *fname != ';' && n < 255; fname++) {
            rel[n++] = *fname == '\\' ? '/' : (char)toupper((unsigned char)*fname);
        }
        rel[n] = '\0';
    } else {
        snprintf(rel, sizeof(rel), "%s/%05d.bin", partition_dir(ptid), flid);
    }
    {
        /* The streamed audio (a song added from outside the disc) reads through this path, so the manifest's
           aliases must apply here too, not only in open_rel. */
        const char *a = alias_target(rel);
        if (a != NULL) {
            fp = fopen(a, "rb"); /* as it is (the songs folder next to the game) */
            if (fp != NULL) {
                fclose(fp);
                snprintf(out, (size_t)size, "%s", a);
                return 1;
            }
            snprintf(rel, sizeof(rel), "%s", a);
        }
    }
    fp = NULL;
    if (Port_ModRedirect(rel) != NULL) { /* a mod that is on has this file (plat_mods.c) */
        snprintf(out, (size_t)size, "%s", Port_ModRedirect(rel));
        fp = fopen(out, "rb");
    }
    if (fp == NULL) {
        snprintf(out, (size_t)size, "%s/mods/%s", root(), rel);
        fp = fopen(out, "rb");
    }
    if (fp == NULL) {
        snprintf(out, (size_t)size, "%s/%s", root(), rel);
        fp = fopen(out, "rb");
    }
    if (fp == NULL) {
        /* inside the archive (plat_fcache.c): "<archive>#<offset>+<size>", which Port_OpenSpan opens */
        extern int Port_AfsSpan(const char *rel, char *path, unsigned n, long *base, long *size);
        extern int Port_ChdFindIso(const char *iso_rel, uint64_t *off_out, uint64_t *size_out);
        char afs[400];
        long base, span;
        uint64_t chdOff = 0, chdSz = 0;
        if (fname == NULL && Port_AfsSpan(rel, afs, (unsigned)sizeof(afs), &base, &span)) {
            snprintf(out, (size_t)size, "%s#%ld+%ld", afs, base, span);
            return 1;
        }
        if (fname != NULL && strncmp(rel, "disc/", 5) == 0 && Port_ChdFindIso(rel + 5, &chdOff, &chdSz) && chdSz > 0) {
            snprintf(out, (size_t)size, "chd:%llu#0+%llu", (unsigned long long)chdOff, (unsigned long long)chdSz);
            return 1;
        }
        return 0;
    }
    fclose(fp);
    return 1;
}

/* Opens a path from Port_FilePath at the start of the file: a plain path, or "<archive>#<offset>+<size>".
   *size gets the file's size. */
FILE *Port_OpenSpan(const char *path, long *size) {
    char host[512];
    const char *hash = strrchr(path, '#');
    long base = 0, span = -1;
    FILE *fp;

    if (hash != NULL && sscanf(hash + 1, "%ld+%ld", &base, &span) == 2 && (size_t)(hash - path) < sizeof(host)) {
        memcpy(host, path, (size_t)(hash - path));
        host[hash - path] = '\0';
    } else {
        snprintf(host, sizeof(host), "%s", path);
        base = 0;
        span = -1;
    }
    if (strncmp(host, "chd:", 4) == 0 && span > 0) {
        extern FILE *Port_ChdOpenSpan(uint64_t chd_off, long span);
        uint64_t chd_off = strtoull(host + 4, NULL, 10) + (uint64_t)(base > 0 ? base : 0);
        fp = Port_ChdOpenSpan(chd_off, span);
        if (fp != NULL && size != NULL) {
            *size = span;
        }
        return fp;
    }
    fp = fopen(host, "rb");
    if (fp == NULL) {
        return NULL;
    }
    if (span < 0) {
        fseek(fp, 0, SEEK_END);
        span = ftell(fp);
    }
    fseek(fp, base, SEEK_SET);
    if (size != NULL) {
        *size = span;
    }
    return fp;
}

/* "pzs3us1.afs" (any case, any directory, optional ";1") -> folder "pzs3us1". */
int ADXF_LoadPartitionNw(int ptid, char *fname, void *dir, void *ptinfo) {
    const char *base = fname;
    const char *p;
    int n = 0;

    (void)dir;
    (void)ptinfo;
    for (p = fname; *p != '\0'; p++) {
        if (*p == '/' || *p == '\\') {
            base = p + 1;
        }
    }
    for (p = base; *p != '\0' && *p != '.' && n < 63; p++) {
        sPartDir[ptid & 7][n++] = (char)tolower((unsigned char)*p);
    }
    sPartDir[ptid & 7][n] = '\0';
    /* BT3's three archives are PZS3US0 / 1 / 2. A modified disc whose data moved gives this table another string
       (a phone's log, 2026-11-27: "pzs3us", and the game asked for its files for ever, a black screen): the
       archive's own name then, as the disc is installed. */
#ifndef DRAGONRAGE_BTBR
    if (!PortGame_IsBT4() && (ptid & 7) < 3) {
        char want[16];
        int k;

        snprintf(want, sizeof(want), "pzs3us%d", ptid & 7);
        for (k = 0; sPartDir[ptid & 7][k] != '\0' && sPartDir[ptid & 7][k] == want[k]; k++) {
        }
        if (sPartDir[ptid & 7][k] != '\0' || want[k] != '\0') {
            fprintf(stderr, "bt3: archive %d is named \"%s\" in this disc's data (a modified disc): %s is used\n", ptid & 7,
                    sPartDir[ptid & 7], want);
            snprintf(sPartDir[ptid & 7], sizeof(sPartDir[0]), "%s", want);
        }
    }
#endif
    return 0;
}

int ADXF_GetPtStat(int ptid) {
    return sPartDir[ptid & 7][0] != '\0' ? STAT_READEND : STAT_STOP;
}

/* (src/sys/file.c File_PortReadRaw) */
int Port_FileReadRaw(int ptid, int flid, void *buf, int cap) {
    char rel[128];

    snprintf(rel, sizeof(rel), "%s/%05d.bin", partition_dir(ptid), flid);
    if (Port_FileSize(rel) < 0) {
        return 0;
    }
    return (int)Port_FileReadAt(rel, 0, buf, (size_t)cap);
}

/* The size of that file as the file layer has it (a mod's file under mods/ first, else the disc's): -1 if there is none.
   (src/sys/file.c File_PortSize: the character selects' viewer, for a mod's file larger than its buffer.) */
int Port_FileSizeRaw(int ptid, int flid) {
    char rel[128];
    long size;

    snprintf(rel, sizeof(rel), "%s/%05d.bin", partition_dir(ptid), flid);
    size = Port_FileSize(rel);
    return size < 0 ? -1 : size > 0x7FFFFFFF ? 0x7FFFFFFF : (int)size;
}

/* The same on a thread of their own (plat_fcache.c Port_FcacheReadStart: its table is the host's, not the game's state
   as this file's variables are). Its number (1..), or 0: read it in the frame. */
int Port_FileReadRawStart(int ptid, int flid, void *buf, int cap) {
    extern int Port_FcacheReadStart(const char *rel, void *buf, int cap);
    char rel[128];

    snprintf(rel, sizeof(rel), "%s/%05d.bin", partition_dir(ptid), flid);
    return Port_FcacheReadStart(rel, buf, cap);
}

void *ADXF_OpenAfs(int ptid, int flid) {
    char rel[128];

    snprintf(rel, sizeof(rel), "%s/%05d.bin", partition_dir(ptid), flid);
    return open_rel(rel);
}

/* A file outside the archives, named relative to the disc's data directory. */
void *ADXF_Open(char *fname, void *atr) {
    char rel[256];
    int n;

    (void)atr;
    n = snprintf(rel, sizeof(rel), "disc/DATA/");
    for (; *fname != '\0' && *fname != ';' && n < 255; fname++) {
        rel[n++] = *fname == '\\' ? '/' : (char)toupper((unsigned char)*fname);
    }
    rel[n] = '\0';
#ifdef DRAGONRAGE_BTBR
    /* Beta 5 renames opening/ending movies to ZS3BROP.* and ZS3BRED.* */
    if (strcmp(rel, "disc/DATA/ZS3OP.PSS") == 0 || strcmp(rel, "disc/DATA/ZS3USOP.PSS") == 0) {
        snprintf(rel, sizeof(rel), "disc/DATA/ZS3BROP.PSS");
    } else if (strcmp(rel, "disc/DATA/ZS3OP.ADX") == 0 || strcmp(rel, "disc/DATA/ZS3USOP.ADX") == 0) {
        snprintf(rel, sizeof(rel), "disc/DATA/ZS3BROP.ADX");
    } else if (strcmp(rel, "disc/DATA/ZS3ED.PSS") == 0 || strcmp(rel, "disc/DATA/ZS3USED.PSS") == 0) {
        snprintf(rel, sizeof(rel), "disc/DATA/ZS3BRED.PSS");
    } else if (strcmp(rel, "disc/DATA/ZS3ED.ADX") == 0 || strcmp(rel, "disc/DATA/ZS3USED.ADX") == 0) {
        snprintf(rel, sizeof(rel), "disc/DATA/ZS3BRED.ADX");
    }
    n = (int)strlen(rel);
#endif
    if (n > 4 && strcmp(&rel[n - 4], ".PSS") == 0) { /* a movie: its decoder (plat_movie.c) needs the path */
        Port_FilePath(0, 0, &rel[10], gPortMoviePath, sizeof(gPortMoviePath));
    }
    return open_rel(rel);
}

void ADXF_Close(void *h) {
    PortFile *f = h;

    if (f != NULL) {
        Port_LowFree(f); /* (the host's file stays open for a while: plat_fcache.c) */
    }
}

int ADXF_GetFsizeSct(void *h) {
    return ((PortFile *)h)->sizeSct;
}

/* Reads nsct sectors at the current position; the part of the last sector behind the end of the file is zero. */
int ADXF_ReadNw(void *h, int nsct, void *buf) {
    PortFile *f = h;
    size_t got;

    Port_TestSlow(0, nsct);
    if (nsct > f->sizeSct - f->posSct) {
        nsct = f->sizeSct - f->posSct;
    }
    got = Port_FileReadAt(f->rel, (long)f->posSct * SECTOR, buf, (size_t)nsct * SECTOR);
    memset((uint8_t *)buf + got, 0, (size_t)nsct * SECTOR - got);
    f->posSct += nsct;
    f->stat = STAT_READEND;
    return nsct;
}

int ADXF_Stop(void *h) {
    ((PortFile *)h)->stat = STAT_STOP;
    return 0;
}

int ADXF_GetStat(void *h) {
    return ((PortFile *)h)->stat;
}

int ADXF_Tell(void *h) {
    return ((PortFile *)h)->posSct;
}

/* CRI set-up and servicing: nothing to do without a drive or a second thread. */
void ADXPS2_ExecVint(int mode) { (void)mode; }
void ADXPS2_SetupDvdFs(void *param) { (void)param; }
void ADXPS2_LoadFcacheDvd(void *param) { (void)param; }
void ADXPS2_SetupThrd(void *param, int unk) { (void)param; (void)unk; }
void ADXM_ExecMain(void) {}
/* Waits for the next vertical blank. Headless: the blank happens now (no real-time pacing). */
extern void Port_VBlank(void);
void ADXM_WaitVsync(void) { Port_VBlank(); }
void ADXERR_EntryErrFunc(void (*func)(void *obj, char *msg), void *obj) { (void)func; (void)obj; }

/* The drive: a PS2 DVD is always present and idle (sceCdGetDiskTypeSafe 0x14 = PS2 DVD, sceCdStatus 10 = paused). */
int sceCdGetDiskTypeSafe(void) { return 0x14; }
int sceCdStatus(void) { return 10; }

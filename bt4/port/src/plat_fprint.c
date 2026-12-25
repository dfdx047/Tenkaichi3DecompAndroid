/* BT4's online data policy is shared by 1v1, lobbies, spectators and Tag Team.
 * Identify the supported base programs and simulation ABI, rather than comparing
 * BT4 archives with BT3's USA file list. Spanish/English and R labels do not
 * change this family. Unsupported/damaged base programs still fail validation.
 * Extracted presentation assets are deliberately not part of this identity;
 * this is the same compatibility policy used by Port_TagDataFingerprint.
 */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <stdint.h>
#include <dirent.h>
#include <sys/stat.h>
#include "bt4_online_compat.h"
extern int Port_BuildIdentity(unsigned long long *out);
extern const char *Port_BuildIdentitySummary(void);

static uint64_t bt4_fnv_file(uint64_t h, const char *path) {
    FILE *fp = fopen(path, "rb");
    uint8_t buf[1024];
    size_t r;
    if (!fp) return h;
    while ((r = fread(buf, 1, sizeof(buf), fp)) > 0) {
        size_t i;
        for (i = 0; i < r; i++) h = (h ^ buf[i]) * 0x100000001b3ULL;
    }
    fclose(fp);
    return h;
}

static int bt4_mod_enabled(const char *modDir) {
    char p[512], line[128];
    FILE *fp;
    snprintf(p, sizeof(p), "%s/mod.txt", modDir);
    fp = fopen(p, "rb");
    if (!fp) return 1;
    while (fgets(line, sizeof(line), fp) != NULL) {
        if (strncmp(line, "on=", 3) == 0) {
            int on = atoi(line + 3) != 0;
            fclose(fp);
            return on;
        }
    }
    fclose(fp);
    return 1;
}

unsigned long long Port_StudioPackageHash(void) {
    uint64_t h = 0xcbf29ce484222325ULL;
    int any = 0;
    const char *dataRoot = getenv("BT3_DATA");
    char modsDir[512];
    DIR *d;
    struct dirent *e;
    snprintf(modsDir, sizeof(modsDir), "%s/mods", (dataRoot && dataRoot[0]) ? dataRoot : "gamedata");
    d = opendir(modsDir);
    if (!d) {
        snprintf(modsDir, sizeof(modsDir), "mods");
        d = opendir(modsDir);
    }
    if (d) {
        while ((e = readdir(d)) != NULL) {
            char sub[640], wp[700], sp[700];
            struct stat st;
            if (e->d_name[0] == '.') continue;
            snprintf(sub, sizeof(sub), "%s/%s", modsDir, e->d_name);
            if (stat(sub, &st) != 0 || !S_ISDIR(st.st_mode)) continue;
            snprintf(wp, sizeof(wp), "%s/warrior.txt", sub);
            snprintf(sp, sizeof(sp), "%s/studio.json", sub);
            if ((stat(wp, &st) == 0 || stat(sp, &st) == 0) && bt4_mod_enabled(sub)) {
                any = 1;
                h = bt4_fnv_file(h, wp);
                h = bt4_fnv_file(h, sp);
            }
        }
        closedir(d);
    }
    d = opendir("stages");
    if (d) {
        while ((e = readdir(d)) != NULL) {
            size_t len = strlen(e->d_name);
            if (len > 11 && strcmp(e->d_name + len - 11, ".studio.txt") == 0) {
                char sp[512];
                snprintf(sp, sizeof(sp), "stages/%s", e->d_name);
                any = 1;
                h = bt4_fnv_file(h, sp);
            }
        }
        closedir(d);
    }
    return any ? (unsigned long long)h : 0ULL;
}

int Port_StudioAntiCheatStatus(char *reasonOut, int reasonSize) {
    unsigned long long h = Port_StudioPackageHash();
    if (h != 0ULL) {
        if (reasonOut && reasonSize > 0) {
            snprintf(reasonOut, (size_t)reasonSize,
                     "ANTI-CHEAT: Personagens/Mapas Addon do Estudio ativos (hash %08x) bloqueados no Online Ranked/Publico.",
                     (unsigned)(h >> 32));
        }
        return 1;
    }
    if (reasonOut && reasonSize > 0) reasonOut[0] = '\0';
    return 0;
}

static int test_claim(unsigned long long *out) {
    const char *t = getenv("BT3_TEST_FPRINT");
    if (!t || !*t || !strcmp(t,"off")) return 0;
    *out = strtoull(t,NULL,16); return 1;
}
int Port_DataFingerprint(unsigned long long *out) {
    unsigned long long value;
    int result = Port_BuildIdentity(&value);
    if (result == 1 && out) {
        unsigned long long sh = Port_StudioPackageHash();
        if (sh != 0ULL) value ^= sh * 0x9e3779b97f4a7c15ULL;
        *out=value;
        test_claim(out);
    }
    return result;
}
int Port_DataFingerprintNeed(void) { return Port_DataFingerprint(NULL); }
int Port_DataFingerprintOriginal(void) {
    unsigned long long value;
    return Port_DataFingerprint(&value)==1 && value==BT4_ONLINE_COMPAT_ID;
}
int Port_DataFingerprintPart(int part,unsigned long long *out) {
    /* There is one verified family identity, not seven BT3 archive components. */
    (void)part; (void)out; return -1;
}
const char *Port_DataFingerprintText(void) {
    return Port_BuildIdentity(NULL)==1 ? "BT4 B14 Rev2: compatible base programs and simulation ABI"
                                       : Port_BuildIdentitySummary();
}
void PortFp_Pending(int on) { (void)on; }
void PortFp_Run(int detail) { (void)detail; Port_BuildIdentity(NULL); }

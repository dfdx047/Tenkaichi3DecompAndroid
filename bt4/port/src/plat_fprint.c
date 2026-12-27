/* BT4's online data policy is shared by 1v1, lobbies, spectators and Tag Team.
 * Identify the supported base programs and simulation ABI, rather than comparing
 * BT4 archives with BT3's USA file list. Spanish/English and R labels do not
 * change this family. Unsupported/damaged base programs still fail validation.
 * Extracted presentation assets and natively synced warrior.txt recipes are
 * deliberately excluded from the base compatibility identity so CrossPlay PC
 * and Android<->Android LNO_DATA handshakes remain 100% compatible.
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

static int sBt4CustomSession = 0;
void Port_StudioSetCustomSession(int allowCustom) { sBt4CustomSession = allowCustom != 0; }
int Port_StudioCustomSession(void) { return sBt4CustomSession; }

static int bt4_cmp_cstr(const void *a, const void *b) {
    return strcmp(*(const char *const *)a, *(const char *const *)b);
}

static uint64_t bt4_fnv_str(uint64_t h, const char *s) {
    if (!s) return h;
    for (; *s != '\0'; s++) h = (h ^ (unsigned char)*s) * 0x100000001b3ULL;
    return (h ^ 0xFFu) * 0x100000001b3ULL;
}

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

static int bt4_stage_enabled(const char *spath) {
    char line[128];
    FILE *fp = fopen(spath, "rb");
    if (!fp) return 0;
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

/* Returns 1 ONLY if an active mod folder carries non-syncable binary overrides (.pak/.bin/.unk without pure
   warrior.txt recipe, or warrior.txt referencing an external body_pak=). Pure warrior.txt / studio.json recipes
   are natively synchronized by BT4 (Port_NetPrepareWarriors / zw_bt4_lobby.inc) and must NOT break CrossPlay PC. */
static int bt4_mod_has_binary_override(const char *modDir) {
    char wp[700], line[256];
    struct stat st;
    int hasWarrior;
    snprintf(wp, sizeof(wp), "%s/warrior.txt", modDir);
    hasWarrior = (stat(wp, &st) == 0);
    if (hasWarrior) {
        FILE *fp = fopen(wp, "rb");
        if (fp) {
            while (fgets(line, sizeof(line), fp) != NULL) {
                if (strncmp(line, "body_pak=", 9) == 0 && line[9] != '\0' && line[9] != '\r' && line[9] != '\n') {
                    fclose(fp);
                    return 1;
                }
            }
            fclose(fp);
        }
        return 0;
    }
    /* Non-warrior active mod folder: check if it contains binary disc/pak replacements */
    {
        DIR *d = opendir(modDir);
        struct dirent *e;
        int binFound = 0;
        if (d) {
            while ((e = readdir(d)) != NULL) {
                size_t l = strlen(e->d_name);
                if (e->d_name[0] == '.') continue;
                if ((l > 4 && (strcmp(e->d_name + l - 4, ".pak") == 0 ||
                               strcmp(e->d_name + l - 4, ".bin") == 0 ||
                               strcmp(e->d_name + l - 4, ".unk") == 0)) ||
                    strncmp(e->d_name, "pzs4", 4) == 0) {
                    binFound = 1;
                    break;
                }
            }
            closedir(d);
        }
        return binFound;
    }
}

static int bt4_collect_sorted(const char *dirPath, char ***outNames) {
    DIR *d = opendir(dirPath);
    struct dirent *e;
    char **arr = NULL;
    int count = 0, cap = 0;
    *outNames = NULL;
    if (!d) return 0;
    while ((e = readdir(d)) != NULL) {
        char *dup;
        if (e->d_name[0] == '.') continue;
        if (count >= cap) {
            int ncap = cap == 0 ? 32 : cap * 2;
            char **tmp = (char **)realloc(arr, (size_t)ncap * sizeof(char *));
            if (!tmp) break;
            arr = tmp;
            cap = ncap;
        }
        dup = strdup(e->d_name);
        if (!dup) break;
        arr[count++] = dup;
    }
    closedir(d);
    if (count > 1) qsort(arr, (size_t)count, sizeof(char *), bt4_cmp_cstr);
    *outNames = arr;
    return count;
}

static void bt4_free_sorted(char **names, int count) {
    int i;
    if (!names) return;
    for (i = 0; i < count; i++) free(names[i]);
    free(names);
}

unsigned long long Port_StudioPackageHash(void) {
    uint64_t h = 0xcbf29ce484222325ULL;
    int any = 0, i, n;
    const char *dataRoot = getenv("BT3_DATA");
    char modsDir[512];
    char **names = NULL;

    snprintf(modsDir, sizeof(modsDir), "%s/mods", (dataRoot && dataRoot[0]) ? dataRoot : "gamedata");
    n = bt4_collect_sorted(modsDir, &names);
    if (n == 0) {
        bt4_free_sorted(names, n);
        snprintf(modsDir, sizeof(modsDir), "mods");
        n = bt4_collect_sorted(modsDir, &names);
    }
    for (i = 0; i < n; i++) {
        char sub[640], wp[700], sp[700];
        struct stat st;
        snprintf(sub, sizeof(sub), "%s/%s", modsDir, names[i]);
        if (stat(sub, &st) != 0 || !S_ISDIR(st.st_mode)) continue;
        if (!bt4_mod_enabled(sub)) continue;
        /* Only include non-syncable binary overrides (pure warrior.txt recipes sync natively without breaking CrossPlay) */
        if (!bt4_mod_has_binary_override(sub)) continue;
        snprintf(wp, sizeof(wp), "%s/warrior.txt", sub);
        snprintf(sp, sizeof(sp), "%s/studio.json", sub);
        any = 1;
        h = bt4_fnv_str(h, names[i]);
        h = bt4_fnv_file(h, wp);
        h = bt4_fnv_file(h, sp);
    }
    bt4_free_sorted(names, n);
    names = NULL;

    /* Studio stage addons (*.studio.txt) ONLY enter the package hash during Private Custom sessions! */
    if (sBt4CustomSession) {
        n = bt4_collect_sorted("stages", &names);
        for (i = 0; i < n; i++) {
            size_t len = strlen(names[i]);
            if (len > 11 && strcmp(names[i] + len - 11, ".studio.txt") == 0) {
                char sp[512];
                snprintf(sp, sizeof(sp), "stages/%s", names[i]);
                if (!bt4_stage_enabled(sp)) continue;
                any = 1;
                h = bt4_fnv_str(h, names[i]);
                h = bt4_fnv_file(h, sp);
            }
        }
        bt4_free_sorted(names, n);
    }
    return any ? (unsigned long long)h : 0ULL;
}

int Port_StudioAntiCheatStatus(char *reasonOut, int reasonSize) {
    unsigned long long h = Port_StudioPackageHash();
    if (h != 0ULL) {
        if (reasonOut && reasonSize > 0) {
            snprintf(reasonOut, (size_t)reasonSize,
                     "ANTI-CHEAT: Mods binarios/Mapas Custom ativos (hash %08x) bloqueados no Online Ranked/Publico.",
                     (unsigned)(h >> 32));
        }
        return 1;
    }
    if (reasonOut && reasonSize > 0) reasonOut[0] = '\0';
    return 0;
}

static int test_claim(unsigned long long *out) {
    const char *t = getenv("BT3_TEST_FPRINT");
    if (!t || !*t || !strcmp(t, "off")) return 0;
    *out = strtoull(t, NULL, 16);
    return 1;
}
int Port_DataFingerprint(unsigned long long *out) {
    unsigned long long value;
    int result = Port_BuildIdentity(&value);
    if (result == 1 && out) {
        /* Keep BT4_ONLINE_COMPAT_ID intact for PC CrossPlay & native warrior sync unless a non-syncable
           binary mod or Private Custom session stage is active. */
        unsigned long long sh = Port_StudioPackageHash();
        if (sh != 0ULL) value ^= sh * 0x9e3779b97f4a7c15ULL;
        *out = value;
        test_claim(out);
    }
    return result;
}
int Port_DataFingerprintNeed(void) { return Port_DataFingerprint(NULL); }
int Port_DataFingerprintOriginal(void) {
    unsigned long long value;
    return Port_DataFingerprint(&value) == 1 && value == BT4_ONLINE_COMPAT_ID;
}
int Port_DataFingerprintPart(int part, unsigned long long *out) {
    /* There is one verified family identity, not seven BT3 archive components. */
    (void)part; (void)out; return -1;
}
const char *Port_DataFingerprintText(void) {
    return Port_BuildIdentity(NULL) == 1 ? "BT4 B14 Rev2: compatible base programs and simulation ABI"
                                         : Port_BuildIdentitySummary();
}
void PortFp_Pending(int on) { (void)on; }
void PortFp_Run(int detail) { (void)detail; Port_BuildIdentity(NULL); }

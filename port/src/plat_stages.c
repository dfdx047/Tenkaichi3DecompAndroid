/* The manifest of stages added from outside the disc (see plat_stages.h). Runs before the game's menus: the ids,
   the display names and the file aliases the game and the file layer use all come from here. */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include "plat_stages.h"
#include "plat_game.h"

/* The added stages' models: files 70000.. of the second archive, past its end (65,201 files); the same number
   as PORT_ADDED_STAGE_FILE in src/battle/battle_load.c. */
#define PORT_STAGE_FILE_INDEX 70000

char gPortStageNames[PORT_STAGE_MAX][64];
int gPortExtraStageCount;
int gPortExtraStages[PORT_STAGE_MAX];

typedef struct StageAlias {
    char rel[48];   /* the path the game asks for, under the data root */
    char target[192]; /* where it is served from */
} StageAlias;

static StageAlias sAliases[PORT_STAGE_MAX * 2];
static int sAliasCount;
static int sDone;
static long sLargest; /* the largest added stage file */

/* The game loads every stage of a battle into one buffer of 0x6CB800 bytes (BTL_STAGE_BUF_SIZE), sized for the
   disc's stages on a console with 32 MB. A stage made for the port can be larger: the buffer then is as large as
   the largest added stage, up to PORT_STAGE_BUF_MAX (it comes out of the game's own 28 MB heap, which a battle
   also needs for its fighters). With no larger stage installed, and in an online session (where added stages are
   not offered), it is the game's own size, so nothing about the game's memory changes. BT3_STAGE_BUF=<bytes>
   names a size (testing: a stage put in a disc stage's place through the mods folder). */
#define PORT_STAGE_BUF_GAME 0x6CB800
#define PORT_STAGE_BUF_MAX 0x4000000 /* 64 MB: a larger buffer than the game's is not in its heap (Port_GameBigAlloc) */
static char sDir[256]; /* the folder the stages are in (plat_extras.c) */
static char sFiles[PORT_STAGE_MAX][128];
typedef struct StudioStageMeta {
    char slug[64];
    int boundsPct;
    int spawnPct;
    unsigned int lightingRgb;
} StudioStageMeta;
static StudioStageMeta sStudioMeta[PORT_STAGE_MAX];

extern int PortExtras_Dir(const char *kind, const char *env, char *out, unsigned size);
extern int PortExtras_Scan(const char *dir, const char *ext, char names[][128], int max);
extern void PortExtras_NameFromFile(const char *file, char *name, unsigned size);

void PortStages_Init(void);

const char *PortStages_Dir(void) {
    PortStages_Init(); /* (the overlay may ask before the game has started) */
    return sDir;
}

static const char *data_root(void) {
    const char *r = getenv("BT3_DATA");
    return r != NULL ? r : "gamedata";
}

static char *trim(char *s) {
    char *e;
    while (*s == ' ' || *s == '\t') {
        s++;
    }
    e = s + strlen(s);
    while (e > s && (e[-1] == ' ' || e[-1] == '\t' || e[-1] == '\r' || e[-1] == '\n')) {
        *--e = '\0';
    }
    return s;
}

/* A stage file as the game reads it (stg_d_b.c, gfxm_e_d.c, eft_c.c; gs/stage_scale.cpp walks the same layout):
   word 0 is the number of entries n, then come n + 1 byte offsets from the start of the file, entry i running from
   offset i to offset i + 1 (an empty entry has two equal offsets). Entry 0 starts with the stage header (StgRelocHdr,
   0x60 bytes), whose own offsets count words from the entry's start: the octree's at +0x50 and the texture file's
   at +0x54 are followed as soon as it is relocated. The game checks none of it: a Wii stage (big-endian, so every
   word reads as garbage) made BtlStage_Relocate write far outside the game's memory as the fight began (a log of
   2026-11-29). The launcher makes the same test on import (Mods.kt, stageProblem). */
#define STAGE_MIN_ENTRIES 24 /* the game reads the sizes of entries up to 0x17 (eft_c.c, the boundary wall) */
#define STAGE_MAX_ENTRIES 64 /* (stage_scale.cpp takes the same range) */
#define STAGE_HEADER_SIZE 0x60

static unsigned long stage_word(const unsigned char *p, int swap) {
    if (swap) {
        return (unsigned long)p[0] << 24 | (unsigned long)p[1] << 16 | (unsigned long)p[2] << 8 | p[3];
    }
    return (unsigned long)p[3] << 24 | (unsigned long)p[2] << 16 | (unsigned long)p[1] << 8 | p[0];
}

/* What is wrong with the header of an open stage file of `size` bytes, NULL when the game can relocate it.
   `swap`: read its words as big-endian. */
static const char *stage_check(FILE *fp, long size, int swap) {
    unsigned char head[4 * (STAGE_MAX_ENTRIES + 2)];
    unsigned char hdr[STAGE_HEADER_SIZE];
    unsigned long n, i, ofs, prev, first = 0, second = 0, words;

    if (size < 8 || fseek(fp, 0, SEEK_SET) != 0 || fread(head, 1, 4, fp) != 4) {
        return "too short";
    }
    n = stage_word(head, swap);
    if (n < STAGE_MIN_ENTRIES || n > STAGE_MAX_ENTRIES) {
        return "entry count";
    }
    prev = 4 * (n + 2); /* the entries come after the table */
    if ((long)prev > size || fread(head + 4, 4, n + 1, fp) != n + 1) {
        return "too short";
    }
    for (i = 0; i <= n; i++) {
        ofs = stage_word(head + 4 + 4 * i, swap) & ~3UL; /* (the game drops the low bits too) */
        if (ofs < prev || ofs > (unsigned long)size) {
            return "entry offsets";
        }
        if (i == 0) {
            first = ofs;
        } else if (i == 1) {
            second = ofs;
        }
        prev = ofs;
    }
    if (second - first < STAGE_HEADER_SIZE || fseek(fp, (long)first, SEEK_SET) != 0 ||
        fread(hdr, 1, sizeof(hdr), fp) != sizeof(hdr)) {
        return "stage header";
    }
    words = ((unsigned long)size - first) / 4;
    if (stage_word(hdr + 0x50, swap) >= words || stage_word(hdr + 0x54, swap) >= words) {
        return "stage header offsets";
    }
    return NULL;
}

/* Adds one added stage: its next id, its display name, and the file aliases it needs. */
static void add_stage(const char *file, const char *name) {
    int id, i;

    if (gPortExtraStageCount >= PORT_STAGE_MAX) {
        fprintf(stderr, "bt3: stages: more than %d added maps, the rest are ignored\n", PORT_STAGE_MAX);
        return;
    }
    for (i = 0; i < gPortExtraStageCount; i++) {
        if (strcmp(sFiles[i], file) == 0) {
            return; /* (in the list and found in the folder: once) */
        }
    }
    {
        /* its size decides the buffer the game loads stages into (Port_StageBufSize); a file whose header the game
           cannot relocate is left out here, before it crashes the fight it is chosen for */
        char path[512];
        FILE *fp;
        long size;
        const char *why;
        int wii;
        snprintf(path, sizeof(path), "%s/%s", sDir, file);
        fp = fopen(path, "rb");
        if (fp == NULL) {
            fprintf(stderr, "bt3: stages: %s cannot be opened: left out\n", file);
            return;
        }
        fseek(fp, 0, SEEK_END);
        size = ftell(fp);
        why = stage_check(fp, size, 0);
        wii = why != NULL && stage_check(fp, size, 1) == NULL;
        fclose(fp);
        if (wii) {
            fprintf(stderr, "bt3: stages: %s is a Wii/big-endian stage, which the PS2 game cannot read: left out\n", file);
            return;
        }
        if (why != NULL) {
            fprintf(stderr, "bt3: stages: %s is not a stage file the game can read (%s): left out\n", file, why);
            return;
        }
        if (size > PORT_STAGE_BUF_MAX) {
            fprintf(stderr, "bt3: stages: %s is %ld bytes, more than the %d a stage can have here: left out\n", file, size, PORT_STAGE_BUF_MAX);
            return;
        }
        if (size > sLargest) {
            sLargest = size;
        }
    }
    i = gPortExtraStageCount;
    snprintf(sFiles[i], sizeof(sFiles[i]), "%s", file);
    id = PORT_STAGE_FIRST + i;
    snprintf(gPortStageNames[i], 64, "%s", name);
    gPortExtraStages[i] = id;

    /* Its model: the game asks for a file id of the stage's own, 70000 + n past the start of the second archive
       (battle_load.c, PORT_ADDED_STAGE_FILE), where the disc has nothing. (It used to be 0x171 + stage, which is
       also the split-screen model of a disc stage from the fourth added stage on; and a second redirection, for
       a sound bank at 0x14E + stage, took the place of the disc stages' own models, the first added stage that
       of stage 1: with a stage added, a one-player fight on that disc stage was given the wrong file.) */
    snprintf(sAliases[sAliasCount].rel, sizeof(sAliases[sAliasCount].rel), "pzs3us2/%05d.bin", PORT_STAGE_FILE_INDEX + i);
    snprintf(sAliases[sAliasCount].target, sizeof(sAliases[sAliasCount].target), "%s/%s", sDir, file);
    sAliasCount++;

    gPortExtraStageCount++;
}

/* No manifest: the old comma-separated BT3_EXTRA_STAGES=0x24,0x25 still names the ids (aliases then come from
   BT3_FILE_ALIAS, which plat_file.c reads). Kept so the tests and a manual run still work. */
static void from_env(void) {
    const char *p = getenv("BT3_EXTRA_STAGES");

    while (p != NULL && *p != '\0' && gPortExtraStageCount < PORT_STAGE_MAX) {
        char *end;
        long id = strtol(p, &end, 0);
        if (end == p) {
            break;
        }
        gPortExtraStages[gPortExtraStageCount] = (int)id;
        gPortStageNames[gPortExtraStageCount][0] = '\0';
        gPortExtraStageCount++;
        p = end;
        while (*p == ',' || *p == ' ') {
            p++;
        }
    }
}

void PortStages_Init(void) {
    char path[512];
    char line[256];
    FILE *fp;

    if (sDone) {
        return;
    }
    sDone = 1;
    /* BT4 already owns IDs 36..98. Its disc list is read by the native
       selection menu; BT3's external-stage aliases must not replace them. */
    if (PortGame_IsBT4()) return;
    if (!PortExtras_Dir("stages", "BT3_STAGES", sDir, sizeof(sDir))) {
        from_env();
        if (gPortExtraStageCount > 0) {
            fprintf(stderr, "bt3: stages: %d from BT3_EXTRA_STAGES (no stages folder)\n", gPortExtraStageCount);
        }
        return;
    }
    /* the list first (its names and its order), then whatever else is in the folder, by name */
    snprintf(path, sizeof(path), "%s/maps.txt", sDir);
    fp = fopen(path, "rb");
    while (fp != NULL && fgets(line, sizeof(line), fp) != NULL) {
        char *bar, *file;
        if (line[0] == '\0' || line[0] == '#' || line[0] == '\n' || line[0] == '\r') {
            continue;
        }
        bar = strchr(line, '|');
        if (bar == NULL) {
            continue;
        }
        *bar = '\0';
        file = trim(line);
        add_stage(file, trim(bar + 1));
    }
    if (fp != NULL) {
        fclose(fp);
    }
    {
        static char found[PORT_STAGE_MAX][128];
        int n = PortExtras_Scan(sDir, ".unk", found, PORT_STAGE_MAX), k;
        for (k = 0; k < n; k++) {
            char name[64];
            PortExtras_NameFromFile(found[k], name, sizeof(name));
            add_stage(found[k], name);
        }
    }
    /* Creation Studio Stage Addons (*.studio.txt): never overwrite original stages;
       inherit valid disc base geometry via @disc: alias if no external .unk was imported. */
    {
        static char sfound[PORT_STAGE_MAX][128];
        int sn = PortExtras_Scan(sDir, ".studio.txt", sfound, PORT_STAGE_MAX), k;
        for (k = 0; k < sn; k++) {
            char spath[512], sline[256], slug[64], sname[64];
            int baseIdx = 0, boundsPct = 100, spawnPct = 100, slot = -1, j;
            unsigned int lightRgb = 0xFFF3D6u;
            FILE *sf;
            snprintf(slug, sizeof(slug), "%s", sfound[k]);
            {
                char *dot = strstr(slug, ".studio.txt");
                if (dot != NULL) *dot = '\0';
            }
            snprintf(sname, sizeof(sname), "%s", slug);
            snprintf(spath, sizeof(spath), "%s/%s", sDir, sfound[k]);
            sf = fopen(spath, "rb");
            if (sf == NULL) continue;
            while (fgets(sline, sizeof(sline), sf) != NULL) {
                char *eq = strchr(sline, '=');
                char *key, *val;
                if (eq == NULL) continue;
                *eq = '\0';
                key = trim(sline);
                val = trim(eq + 1);
                if (strcmp(key, "name") == 0 && val[0] != '\0') snprintf(sname, sizeof(sname), "%s", val);
                else if (strcmp(key, "base_index") == 0) baseIdx = atoi(val);
                else if (strcmp(key, "bounds_pct") == 0) boundsPct = atoi(val);
                else if (strcmp(key, "spawn_pct") == 0) spawnPct = atoi(val);
                else if (strcmp(key, "lighting") == 0) lightRgb = (unsigned int)strtoul(val, NULL, 16);
            }
            fclose(sf);
            if (baseIdx < 0 || baseIdx > 34) baseIdx = 0;
            if (boundsPct < 70 || boundsPct > 180) boundsPct = 100;
            if (spawnPct < 60 || spawnPct > 160) spawnPct = 100;
            /* Check if <slug>.unk was already added */
            for (j = 0; j < gPortExtraStageCount; j++) {
                char unkName[80];
                snprintf(unkName, sizeof(unkName), "%s.unk", slug);
                if (strcmp(sFiles[j], unkName) == 0) {
                    slot = j;
                    snprintf(gPortStageNames[j], 64, "%s", sname);
                    break;
                }
            }
            if (slot < 0 && gPortExtraStageCount < PORT_STAGE_MAX) {
                slot = gPortExtraStageCount;
                snprintf(sFiles[slot], sizeof(sFiles[slot]), "%s.studio.txt", slug);
                snprintf(gPortStageNames[slot], 64, "%s", sname);
                gPortExtraStages[slot] = PORT_STAGE_FIRST + slot;
#ifdef DRAGONRAGE_BTBR
                snprintf(sAliases[sAliasCount].rel, sizeof(sAliases[sAliasCount].rel), "pak3br2/%05d.bin", PORT_STAGE_FILE_INDEX + slot);
                snprintf(sAliases[sAliasCount].target, sizeof(sAliases[sAliasCount].target), "@disc:pak3br1/%05d.bin", 368 + baseIdx);
#else
                snprintf(sAliases[sAliasCount].rel, sizeof(sAliases[sAliasCount].rel), "pzs3us2/%05d.bin", PORT_STAGE_FILE_INDEX + slot);
                snprintf(sAliases[sAliasCount].target, sizeof(sAliases[sAliasCount].target), "@disc:pzs3us1/%05d.bin", 368 + baseIdx);
#endif
                sAliasCount++;
                gPortExtraStageCount++;
            }
            if (slot >= 0 && slot < PORT_STAGE_MAX) {
                snprintf(sStudioMeta[slot].slug, sizeof(sStudioMeta[slot].slug), "%s", slug);
                sStudioMeta[slot].boundsPct = boundsPct;
                sStudioMeta[slot].spawnPct = spawnPct;
                sStudioMeta[slot].lightingRgb = lightRgb;
                fprintf(stderr, "bt3: studio stage addon[%d] id=0x%x '%s' base=%d bounds=%d%% light=#%06x\n",
                        slot, PORT_STAGE_FIRST + slot, sname, baseIdx, boundsPct, lightRgb);
            }
        }
    }
    if (gPortExtraStageCount > 0) {
        fprintf(stderr, "bt3: stages: %d added from %s\n", gPortExtraStageCount, sDir);
    }
}

int PortStages_StudioBoundsPct(int stageId) {
    int idx = stageId - PORT_STAGE_FIRST;
    if (idx < 0 || idx >= gPortExtraStageCount) return 100;
    return sStudioMeta[idx].boundsPct >= 70 ? sStudioMeta[idx].boundsPct : 100;
}

unsigned int PortStages_StudioLighting(int stageId) {
    int idx = stageId - PORT_STAGE_FIRST;
    if (idx < 0 || idx >= gPortExtraStageCount) return 0;
    return sStudioMeta[idx].lightingRgb;
}

int PortStages_FindBySlug(const char *slug) {
    int i;
    if (slug == NULL || slug[0] == '\0') return -1;
    if (strncmp(slug, "disc_", 5) == 0) {
        int id = atoi(slug + 5);
        if (id >= 0 && id < PORT_STAGE_FIRST) return id;
    }
    PortStages_Init();
    for (i = 0; i < gPortExtraStageCount; i++) {
        if (sStudioMeta[i].slug[0] != '\0' && strcmp(sStudioMeta[i].slug, slug) == 0) {
            return PORT_STAGE_FIRST + i;
        }
    }
    return -1;
}

int PortStages_Count(void) {
    return gPortExtraStageCount;
}

const char *PortStages_Name(int index) {
    if (index < 0 || index >= gPortExtraStageCount) {
        return "";
    }
    return gPortStageNames[index];
}

int PortStages_Alias(const char *rel, char *out, unsigned n) {
    int i;
    for (i = 0; i < sAliasCount; i++) {
        if (strcmp(sAliases[i].rel, rel) == 0) {
            snprintf(out, n, "%s", sAliases[i].target);
            return 1;
        }
    }
    return 0;
}

int Port_StageBufSize(void) {
    extern int Port_NetSession(void); /* gs/net.c */
    const char *e = getenv("BT3_STAGE_BUF");
    long size = PORT_STAGE_BUF_GAME;

    PortStages_Init();
    if (e != NULL) {
        size = strtol(e, NULL, 0);
    } else if (!Port_NetSession() && sLargest > size) {
        size = sLargest;
    }
    if (size < PORT_STAGE_BUF_GAME) {
        size = PORT_STAGE_BUF_GAME;
    }
#ifdef DRAGONRAGE_BTBR
    if (size < 0x1000000) {
        size = 0x1000000; /* 16 MB via Port_GameBigAlloc (largest Beta 5 map is 7.65 MB) */
    }
#endif
    if (size > PORT_STAGE_BUF_MAX) {
        size = PORT_STAGE_BUF_MAX;
    }
    return (int)((size + 0x7FF) & ~0x7FFL); /* whole sectors, as the reads are */
}

/* A stage file about to be read: 0 if it does not fit the buffer (the caller says so and stops; reading it
   would overrun the buffer and corrupt the game's heap, which showed as a crash seconds later). */
int Port_StageFits(const char *rel, long size) {
    extern void Remaster_SetStageId(int stageId);
    int index = -1;
#ifdef DRAGONRAGE_BTBR
    if (strncmp(rel, "pak3br1/", 8) == 0 && sscanf(rel + 8, "%d", &index) == 1) {
        if (index >= 368 && index <= 402) Remaster_SetStageId(index - 368);
        else if (index >= 407 && index <= 441) Remaster_SetStageId(index - 407);
        else if ((index >= 995 && index <= 1009) || (index >= 1422 && index <= 1483)) Remaster_SetStageId(100);
        if ((index >= 368 && index <= 442) || (index >= 995 && index <= 1009) || (index >= 1422 && index <= 1483)) {
            return size <= Port_StageBufSize();
        }
        return 1;
    }
#endif
    if (strncmp(rel, "pzs3us2/", 8) == 0 && sscanf(rel + 8, "%d", &index) == 1 && index >= PORT_STAGE_FILE_INDEX) {
        Remaster_SetStageId(100);
        return size <= Port_StageBufSize(); /* an added stage */
    }
    if (strncmp(rel, "pzs3us1/", 8) != 0 || sscanf(rel + 8, "%d", &index) != 1) {
        return 1;
    }
    /* the disc's stage models: 368..402 for one screen, 407..441 split (a file in mods/ may stand in for one) */
    if ((index >= 368 && index <= 402) || (index >= 407 && index <= 441)) {
        Remaster_SetStageId(index <= 402 ? (index - 368) : (index - 407));
        return size <= Port_StageBufSize();
    }
    return 1;
}

/* BT3_TEST_STAGE=<id>: every battle is set up on that stage, whatever the menus chose (testing: a recorded
   session can then be played on any stage, an added one too: 0x24 is the first). -1 without it. */
int Port_TestStage(void) {
    const char *e = getenv("BT3_TEST_STAGE");
    const char *st = getenv("BT3_STUDIO_STAGE");
    if (e != NULL && e[0] != '\0') {
        return (int)strtol(e, NULL, 0);
    }
    if (st != NULL && st[0] != '\0') {
        return PortStages_FindBySlug(st);
    }
    return -1;
}

/* BT3_TEST_SCREEN=<mode>: the same for the screen mode (0 one screen, 1 split): a two-player recording then
   loads the one-screen model of its stage. */
int Port_TestScreen(void) {
    const char *e = getenv("BT3_TEST_SCREEN");
    return e != NULL ? (int)strtol(e, NULL, 0) : -1;
}

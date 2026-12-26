/* The manifest of stages added from outside the disc (see plat_stages.h). Runs before the game's menus: the ids,
   the display names and the file aliases the game and the file layer use all come from here. */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include "plat_stages.h"

/* Added map models use global IDs 0x30000+n. BT4 resolves them to archive 3 entries
   65536+n, outside the disc data; see PORT_ADDED_STAGE_FILE in battle_load.c. */
#define PORT_STAGE_FILE_INDEX 65536 /* archive 3, global ID 0x30000; outside all disc data */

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
    int skyMode;
    int weatherMode;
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
        /* its size decides the buffer the game loads stages into (Port_StageBufSize) */
        char path[512];
        FILE *fp;
        long size = 0;
        snprintf(path, sizeof(path), "%s/%s", sDir, file);
        fp = fopen(path, "rb");
        if (fp != NULL) {
            fseek(fp, 0, SEEK_END);
            size = ftell(fp);
            fclose(fp);
        }
        if(size<=0){fprintf(stderr,"bt4: stages: missing or empty map ignored: %s\n",file);return;}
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
    snprintf(sAliases[sAliasCount].rel, sizeof(sAliases[sAliasCount].rel), "pzs4us3/%05d.bin", PORT_STAGE_FILE_INDEX + i);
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
    {int found=PortExtras_Dir("stages", "BT3_STAGES", sDir, sizeof(sDir));
     /* Accept the documented maps/ spelling even when an empty stages/ folder
      * was shipped in an older portable package. Explicit BT3_STAGES wins. */
     if(!getenv("BT3_STAGES")){
        char maps[256],one[1][128];
        if(PortExtras_Dir("maps","BT3_MAPS",maps,sizeof(maps))&&
           (!found||(!PortExtras_Scan(sDir,".unk",one,1)&&PortExtras_Scan(maps,".unk",one,1)))){
            snprintf(sDir,sizeof(sDir),"%s",maps);found=1;
        }
     }
     if (!found) {
        from_env();
        if (gPortExtraStageCount > 0) {
            fprintf(stderr, "bt3: stages: %d from BT3_EXTRA_STAGES (no stages folder)\n", gPortExtraStageCount);
        }
        return;
     }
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
    /* Creation Studio Stage Addons (*.studio.txt) for BT4: never overwrite original stages */
    {
        static char sfound[PORT_STAGE_MAX][128];
        int sn = PortExtras_Scan(sDir, ".studio.txt", sfound, PORT_STAGE_MAX), k;
        for (k = 0; k < sn; k++) {
            char spath[512], sline[256], slug[64], sname[64];
            int baseIdx = 0, boundsPct = 100, spawnPct = 100, skyMode = 0, weatherMode = 0, slot = -1, j;
            unsigned int lightRgb = 0xFFFFFFu;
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
                else if (strcmp(key, "sky") == 0) {
                    if (strstr(val, "Entardecer") != NULL || strstr(val, "Pôr") != NULL || strstr(val, "Por") != NULL) skyMode = 1;
                    else if (strstr(val, "Noite") != NULL) skyMode = 2;
                    else if (strstr(val, "Cósmico") != NULL || strstr(val, "Cosmico") != NULL || strstr(val, "Espaço") != NULL || strstr(val, "Espaco") != NULL) skyMode = 3;
                    else if (strstr(val, "Tempestade") != NULL || strstr(val, "Tormenta") != NULL) skyMode = 4;
                    else skyMode = 0;
                } else if (strcmp(key, "weather") == 0) {
                    if (strstr(val, "Chuva") != NULL) weatherMode = 1;
                    else if (strstr(val, "Neve") != NULL || strstr(val, "Neblina") != NULL) weatherMode = 2;
                    else if (strstr(val, "Poeira") != NULL || strstr(val, "Areia") != NULL) weatherMode = 3;
                    else if (strstr(val, "Raios") != NULL || strstr(val, "Brasas") != NULL) weatherMode = 4;
                    else weatherMode = 0;
                }
            }
            fclose(sf);
            if (baseIdx < 0 || baseIdx > 60) baseIdx = 0;
            if (boundsPct < 70 || boundsPct > 180) boundsPct = 100;
            if (spawnPct < 60 || spawnPct > 160) spawnPct = 100;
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
                snprintf(sAliases[sAliasCount].rel, sizeof(sAliases[sAliasCount].rel), "pzs4us3/%05d.bin", PORT_STAGE_FILE_INDEX + slot);
                snprintf(sAliases[sAliasCount].target, sizeof(sAliases[sAliasCount].target), "@disc:pzs4us1/%05d.bin", 1522 + baseIdx);
                sAliasCount++;
                gPortExtraStageCount++;
            }
            if (slot >= 0 && slot < PORT_STAGE_MAX) {
                snprintf(sStudioMeta[slot].slug, sizeof(sStudioMeta[slot].slug), "%s", slug);
                sStudioMeta[slot].boundsPct = boundsPct;
                sStudioMeta[slot].spawnPct = spawnPct;
                sStudioMeta[slot].lightingRgb = lightRgb;
                sStudioMeta[slot].skyMode = skyMode;
                sStudioMeta[slot].weatherMode = weatherMode;
                fprintf(stderr, "bt4: studio stage addon[%d] id=0x%x '%s' base=%d bounds=%d%% light=#%06x sky=%d weather=%d\n",
                        slot, PORT_STAGE_FIRST + slot, sname, baseIdx, boundsPct, lightRgb, skyMode, weatherMode);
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

int PortStages_StudioIdForRel(const char *rel) {
    int idx = -1;
    if (rel == NULL) return -1;
    PortStages_Init();
    if (strncmp(rel, "pzs4us3/", 8) == 0 && sscanf(rel + 8, "%d", &idx) == 1 && idx >= PORT_STAGE_FILE_INDEX) {
        int slot = idx - PORT_STAGE_FILE_INDEX;
        if (slot >= 0 && slot < gPortExtraStageCount) {
            unsigned int rgb = sStudioMeta[slot].lightingRgb;
            int hasLook = !((rgb == 0 || rgb == 0xFFFFFFu || rgb == 0xFFF3D6u) &&
                            sStudioMeta[slot].skyMode == 0 &&
                            sStudioMeta[slot].weatherMode == 0);
            if (hasLook) return PORT_STAGE_FIRST + slot;
        }
    }
    return -1;
}

unsigned int PortStages_StudioLighting(int stageId) {
    int idx = stageId - PORT_STAGE_FIRST;
    if (idx < 0 || idx >= gPortExtraStageCount) return 0;
    return sStudioMeta[idx].lightingRgb;
}

static unsigned int st_u32(const unsigned char *p) { unsigned int v; memcpy(&v, p, 4); return v; }
static unsigned short st_u16(const unsigned char *p) { unsigned short v; memcpy(&v, p, 2); return v; }
static float st_f32(const unsigned char *p) { float v; memcpy(&v, p, 4); return v; }
static void st_put_f32(unsigned char *p, float v) { memcpy(p, &v, 4); }

void PortStages_ApplyStudioLook(int stageId, void *file, int capacity) {
    int idx = stageId - PORT_STAGE_FIRST;
    unsigned char *pak = (unsigned char *)file;
    unsigned int count, o0, o1, grpCount, grpStart, gi;
    unsigned char *p0;
    unsigned int p0Sz;
    unsigned int rgb;
    int skyMode, weatherMode;
    float tr, tg, tb, sr, sg, sb;
    int tintedVerts = 0;

    if (idx < 0 || idx >= gPortExtraStageCount || pak == NULL || capacity < 256) return;
    rgb = sStudioMeta[idx].lightingRgb;
    skyMode = sStudioMeta[idx].skyMode;
    weatherMode = sStudioMeta[idx].weatherMode;
    if ((rgb == 0 || rgb == 0xFFFFFFu || rgb == 0xFFF3D6u) && skyMode == 0 && weatherMode == 0) return;

    if (rgb == 0) rgb = 0xFFFFFFu;
    tr = 0.28f + 0.72f * (((rgb >> 16) & 0xFFu) / 255.0f);
    tg = 0.28f + 0.72f * (((rgb >> 8) & 0xFFu) / 255.0f);
    tb = 0.28f + 0.72f * ((rgb & 0xFFu) / 255.0f);

    sr = tr; sg = tg; sb = tb;
    if (skyMode == 1) { tr *= 1.15f; tg *= 0.78f; tb *= 0.56f; sr = 1.25f; sg = 0.58f; sb = 0.34f; }
    else if (skyMode == 2) { tr *= 0.54f; tg *= 0.64f; tb *= 0.96f; sr = 0.16f; sg = 0.22f; sb = 0.52f; }
    else if (skyMode == 3) { tr *= 0.74f; tg *= 0.62f; tb *= 1.10f; sr = 0.34f; sg = 0.16f; sb = 0.62f; }
    else if (skyMode == 4) { tr *= 0.66f; tg *= 0.72f; tb *= 0.82f; sr = 0.38f; sg = 0.44f; sb = 0.54f; }
    if (weatherMode == 1) { tr *= 0.86f; tg *= 0.92f; tb *= 1.06f; }
    else if (weatherMode == 2) { tr *= 1.04f; tg *= 1.06f; tb *= 1.12f; }
    else if (weatherMode == 3) { tr *= 1.12f; tg *= 0.94f; tb *= 0.72f; }
    else if (weatherMode == 4) { tr *= 1.06f; tg *= 0.88f; tb *= 0.96f; }

    count = st_u32(pak);
    if (count == 0 || count > 128 || (int)((count + 2) * 4) > capacity) return;
    o0 = st_u32(pak + 4) & ~3u;
    o1 = st_u32(pak + 8) & ~3u;
    if (o0 >= o1 || (int)o1 > capacity || o1 - o0 < 0x60) return;
    p0 = pak + o0;
    p0Sz = o1 - o0;

    grpCount = st_u32(p0 + 24);
    grpStart = st_u32(p0 + 28) * 4u;
    if (grpCount == 0 || grpCount > 12 || grpStart + grpCount * 8u > p0Sz) return;

    for (gi = 0; gi < grpCount && gi < 6; gi++) {
        unsigned int gp = grpStart + gi * 8u;
        unsigned short matCount = st_u16(p0 + gp + 2);
        unsigned int matStart = st_u32(p0 + gp + 4) * 4u;
        unsigned short mi;
        float mr = (gi == 0) ? sr : tr;
        float mg = (gi == 0) ? sg : tg;
        float mb = (gi == 0) ? sb : tb;
        if (matStart + (unsigned int)matCount * 16u > p0Sz) continue;
        for (mi = 0; mi < matCount; mi++) {
            unsigned int mp = matStart + (unsigned int)mi * 16u;
            unsigned short meshCount = st_u16(p0 + mp + 2);
            unsigned int meshStart = st_u32(p0 + mp + 4) * 4u;
            unsigned short k;
            if (meshStart + (unsigned int)meshCount * 16u > p0Sz) continue;
            for (k = 0; k < meshCount; k++) {
                unsigned int chain = st_u32(p0 + meshStart + (unsigned int)k * 16u + 8u) * 4u;
                unsigned int tag, qwc, last, cur;
                if (chain == 0 || chain + 16u > p0Sz) continue;
                tag = st_u32(p0 + chain);
                qwc = tag & 0xFFFFu;
                last = chain + 16u + qwc * 16u;
                if (last > p0Sz) continue;
                cur = chain + 8u;
                while (cur + 4u <= last) {
                    unsigned int op = st_u32(p0 + cur);
                    unsigned int cmd = (op >> 24) & 0x7Fu;
                    unsigned int cnt = (op >> 16) & 0xFFu;
                    unsigned int imm = op & 0xFFFFu;
                    cur += 4u;
                    if (cmd == 0 || cmd == 0x17) continue;
                    if (cmd != 0x6Cu || cnt == 0 || cur + cnt * 16u > last) break;
                    if (imm == 0x8003u && cnt >= 9 && (cnt % 3u) == 0) {
                        unsigned int nv = cnt / 3u, vi;
                        for (vi = 0; vi < nv; vi++) {
                            unsigned char *v = p0 + cur + vi * 48u;
                            float r = st_f32(v + 16) * mr;
                            float g = st_f32(v + 20) * mg;
                            float b = st_f32(v + 24) * mb;
                            if (r > 255.0f) r = 255.0f; else if (r < 0.0f) r = 0.0f;
                            if (g > 255.0f) g = 255.0f; else if (g < 0.0f) g = 0.0f;
                            if (b > 255.0f) b = 255.0f; else if (b < 0.0f) b = 0.0f;
                            st_put_f32(v + 16, r);
                            st_put_f32(v + 20, g);
                            st_put_f32(v + 24, b);
                            tintedVerts++;
                        }
                    }
                    cur += cnt * 16u;
                }
            }
        }
    }
    fprintf(stderr, "bt4: studio stage look applied id=0x%x light=#%06x sky=%d weather=%d (%d verts)\n",
            stageId, rgb, skyMode, weatherMode, tintedVerts);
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

int PortStages_ImagePath(int index,char *out,unsigned size){
    char name[128],*dot;int n;
    if(index<0||index>=gPortExtraStageCount||!out||!size)return 0;
    snprintf(name,sizeof(name),"%s",sFiles[index]);
    dot=strrchr(name,'.');if(dot)*dot=0;
    n=snprintf(out,size,"%s/%s.png",sDir,name);
    return n>0&&(unsigned)n<size;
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
    if (strncmp(rel, "pzs4us3/", 8) == 0 && sscanf(rel + 8, "%d", &index) == 1 && index >= PORT_STAGE_FILE_INDEX) {
        Remaster_SetStageId(100);
        return size <= Port_StageBufSize(); /* an added stage */
    }
    if (strncmp(rel, "pzs4us1/", 8) == 0 && sscanf(rel + 8, "%d", &index) == 1) {
        /* BT4 stage models in PZS4US1.AFS: 1522..1556 (single) and 1561..1595 (split), plus extended BT4 stages */
        if (index >= 1522 && index <= 1556) {
            Remaster_SetStageId(index - 1522);
            return size <= Port_StageBufSize();
        }
        if (index >= 1561 && index <= 1595) {
            Remaster_SetStageId(index - 1561);
            return size <= Port_StageBufSize();
        }
        if (index >= 1522 && index <= 1650) {
            Remaster_SetStageId(100);
            return size <= Port_StageBufSize();
        }
        return 1;
    }
    if (strncmp(rel, "pzs3us1/", 8) != 0 || sscanf(rel + 8, "%d", &index) != 1) {
        return 1;
    }
    /* fallback for BT3-named stage overrides: 368..402 single, 407..441 split */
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

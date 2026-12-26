/*
 * CRI ADX streams (music, voices, the movies' sound) on PC: the part of CRI's ADXT library the game calls, with the
 * decoding done here and the output through SDL.
 *
 * The game owns a few "players" (ADXT_Create), starts a file on one (ADXT_StartAfs: a file of an archive;
 * ADXT_StartFname: a loose file next to the movies), and controls it with pause, volume and pan. Every ADX file of
 * the game is the plain kind: type 3, 4-bit ADPCM in 18-byte frames, version 3 or 4, not encrypted, mono or stereo at
 * 16 / 24 / 48 kHz. BT4 also contains version 3 music with an earlier loop block.
 *
 * Format (big-endian): 0x8000, u16 header size - 4, u8 type, u8 frame size, u8 bits, u8 channels, u32 sample rate,
 * u32 samples, u16 high-pass frequency, u8 version, u8 flags. Version 4 with a loop: flag at 0x24, loop start
 * sample at 0x28, loop end sample at 0x30. A frame is a u16 scale and 32 signed nibbles; frames of the channels
 * alternate. sample = nibble * (scale + 1) + ((c1 * previous + c2 * the one before) >> 12), clamped to 16 bits,
 * with c1, c2 from the high-pass frequency (the usual ADX formula, in adx_coefs).
 *
 * Each player has its own SDL audio stream (SDL converts the rate and mixes the streams); a stream asks for data
 * through a callback on SDL's audio thread, so the player's state is only touched under the stream's lock.
 * Without a window there is no sound and every player reports "stopped", as before this file existed: headless
 * runs (replay validation) must not depend on a sound device.
 */
#include <SDL3/SDL.h>
#include "bt4_replay_video.h"
#include "../../include/plat_songs.h"

int Port_RosterRoll(int count) {
    static Uint64 state;
    if (!state)
        state = SDL_GetPerformanceCounter();
    return SDL_rand_r(&state, count);
}

static int ShuffleTrack(const int *ids, int count, Uint64 *state, int *previous) {
    static const int battleTracks[] = {8, 9, 10, 11, 12, 13, 14, 15, 16};
    int previousIndex = -1;
    int index;

    if (count <= 0) {
        ids = battleTracks;
        count = SDL_arraysize(battleTracks);
    }
    if (!*state)
        *state = SDL_GetPerformanceCounter();
    for (int i = 0; i < count; ++i) {
        if (ids[i] == *previous) {
            previousIndex = i;
            break;
        }
    }
    if (count > 1 && previousIndex >= 0) {
        index = SDL_rand_r(state, count - 1);
        if (index >= previousIndex)
            ++index;
    } else {
        index = SDL_rand_r(state, count);
    }
    return *previous = ids[index];
}

/* Avoid repeating the previous soundtrack in consecutive selectors. */
int PortSongs_SelectorTrack(const int *ids, int count) {
    static Uint64 state;
    static int previous = -1;
    const int track = ShuffleTrack(ids, count, &state, &previous);
    if (SDL_getenv("BT3_BGM_DEBUG"))
        SDL_Log("Selector soundtrack: %d", track);
    return track;
}

#include <math.h>
#include <stdint.h>
#include <stdio.h>
#include "port_asset_bank.h"
#include <stdlib.h>
#include <string.h>
#include "gs_internal.h"
#include "music_cache.h"
#include "adx_loop.h"
#include "spatial_audio.h"
#include "game_profile.h"
#include "../../../include/menu/bt4_title_event.h"
#ifdef BT4_TAG_TEAM_EXPANDED
#include "../../include/bt4_jiren_voice.h"
#endif

enum { ADXT_STAT_STOP = 0, ADXT_STAT_PLAYING = 3, ADXT_STAT_PLAYEND = 5 };
#define MAX_PLAYERS 40
#define STANDARD_PLAYERS 16
#define ACTOR_FIRST 16
#define ACTOR_LAST 36
#include "../../include/plat_songs.h"
#define FRAME 18
#define PAN_AUTO (-128)
#define ST_CAP 12288   /* sample pairs a stretcher holds */
#define ST_OV_MAX 512  /* the longest overlap (8 ms at 48 kHz is 384) */

typedef struct Player {
    SDL_AudioStream *stream;
    void *ma;               /* the miniaudio stream of an mp3/wav/flac file (snd_ma.c), NULL on the ADX path */
    void *lossless;         /* FLAC decoder only; the existing SDL mixer still owns playback */
    uint32_t losslessPos;
    char path[512];         /* the file it plays */
    uint8_t *file;          /* the whole ADX file */
    uint32_t size, data;    /* file size; offset of the first frame */
    uint32_t channels, rate, total;
    int loop;
    int battleMusic, randomMusic;
    uint32_t loopStart, loopEnd; /* samples */
    uint32_t pos;           /* next sample */
    int c1, c2;
    int hist[2][2];
    int loopHist[2][2], loopHistSet;
    int stat, paused;
    float proximity;
    uint64_t testSamples;    /* non-silent samples submitted in the opt-in audio check */
    int testAudio;
    int vol;                /* 0.1 dB, 0 = full, -960 and below = silent */
    int pan[2];             /* per input channel: -15 left .. 15 right, PAN_AUTO */
    /* the game speed's time stretch (stretch_feed): decoded sound waiting to be laid out, and the end of the
       piece laid out last, which the next one is faded over */
    int16_t stIn[ST_CAP * 2], stTail[ST_OV_MAX * 2];
    int stN, stHasTail;
    double stSkip;
} Player;

static Player sPlayers[MAX_PLAYERS];
static int sEmotePausesMusic;
extern int gPortMusicFollows; /* (below, with the volumes) */

/* plat_sndstate.c: which players exist and, counted in vertical blanks, what they report: the part of this that is
   the game's state. The second is used when the state must not depend on the sound device (sByTicks). */
typedef struct PortAdxView { int stat, paused, left, vol, pan[2]; char path[256]; } PortAdxView;
extern int gPortAdxCount;
int gPortAdxMusicMode[MAX_PLAYERS]; /* (Dragon Rage keeps these in plat_sndstate.c, with its save state) */
unsigned gPortBattleMusicUnlocked;
extern PortAdxView gPortAdxView[MAX_PLAYERS];

extern int Port_NetActive(void); /* net.c */
static int by_ticks(void) {
    extern int Port_NetSession(void); /* net.c */
    extern int TagNet_Enabled(void);
    static int on = -1;
    if (on < 0) {
        on = getenv("BT3_SYNCTEST") != NULL || getenv("BT3_SOUND_TICKS") != NULL;
    }
    /* Tag Team also waits for character voices during introductions and
     * action scripts. Device playback advances while a client waits for
     * network input, so it cannot decide the shared simulation's timing. */
    extern int Port_TagNetwork(void);
    return on || Port_NetSession() || Port_TagNetwork();
}

extern FILE *Port_OpenSpan(const char *path, long *size); /* plat_file.c: also a file inside an AFS archive */
/* A sound file: on the disc (also inside an AFS archive, Dragon Rage) or in the asset bank (the PC's packed files). */
static FILE *adx_open(const char *path, long *size) {
    long n = 0;
    FILE *fp = Port_OpenSpan(path, &n);
    if (fp == NULL && (fp = Port_BankFopen(path, "rb")) != NULL) {
        n = fseek(fp, 0, SEEK_END) == 0 ? ftell(fp) : -1;
        if (n < 0 || fseek(fp, 0, SEEK_SET) != 0) { fclose(fp); return NULL; }
    }
    if (size != NULL) *size = n;
    return fp;
}
/* The length of an ADX file in vertical blanks (59.94 a second), -1 if it loops, 0 if it cannot be read. */
static int adx_blanks(const char *path) {
    uint8_t h[0x40];
    FILE *fp;
    size_t got;
    uint32_t rate, total, loopStart, loopEnd;

    {
        /* Not ADX at all: an mp3/wav/flac stream (snd_ma.c). An added song is played round and round, so it never
           ends (-1); another such file lasts as long as it lasts. */
        extern int PortMa_Format(const char *path);
        extern int PortMa_Blanks(const char *path);
        extern int PortSongs_IsFile(const char *path); /* plat_songs.c */
        if (PortMa_Format(path)) {
            return PortSongs_IsFile(path) ? -1 : PortMa_Blanks(path);
        }
    }
    fp = adx_open(path, NULL);
    if (fp == NULL) {
        return 0;
    }
    got = fread(h, 1, sizeof(h), fp);
    fclose(fp);
    if (got < sizeof(h) || ((uint32_t)h[0] << 8 | h[1]) != 0x8000) {
        return 0;
    }
    rate = (uint32_t)h[8] << 24 | (uint32_t)h[9] << 16 | (uint32_t)h[10] << 8 | h[11];
    total = (uint32_t)h[12] << 24 | (uint32_t)h[13] << 16 | (uint32_t)h[14] << 8 | h[15];
    if (bt4_adx_loop(h, got, total, &loopStart, &loopEnd)) {
        return -1;
    }
    {
        extern int PortSongs_IsFile(const char *path); /* plat_songs.c: an added song is played round and round (start()) */
        if (PortSongs_IsFile(path)) {
            return -1;
        }
    }
    return rate == 0 ? 0 : (int)(((uint64_t)total * 60000 + (uint64_t)rate * 1001 - 1) / ((uint64_t)rate * 1001)) + 1;
}

/* How long a stream of the ORIGINAL disc lasts, by its place in the data (plat_adxlen_tab.h); 0 when the table does
   not know the file. */
#include "../plat_adxlen_tab.h"
#include "bt4_adx_timing.h"
static int disc_blanks(const char *path) {
    const char *at = strstr(path, "pzs3us2/"), *name;
    int fid, i;

    {const char *bt4=strstr(path,"pzs4us");int part;
     if(bt4&&sscanf(bt4,"pzs4us%d/%d.bin",&part,&fid)==2&&part>=0&&part<4&&fid>=0&&(unsigned)fid<kBt4AdxCount[part])return kBt4AdxTime[part][fid];}

    if (at != NULL && sscanf(at + 8, "%d.bin", &fid) == 1 && strchr(at + 8, '/') == NULL) {
        return fid >= 0 && fid < ADXLEN_COUNT ? kAdxLen[fid] : 0;
    }
    name = strrchr(path, '/');
    name = name != NULL ? name + 1 : path;
    for (i = 0; i < (int)(sizeof(kAdxLenLoose) / sizeof(kAdxLenLoose[0])); i++) {
        if (strcmp(name, kAdxLenLoose[i].name) == 0 && strstr(path, "disc/DATA/") != NULL) {
            return kAdxLenLoose[i].blanks;
        }
    }
    return 0;
}

/* What the game is told about a stream it starts: playing, and for how many blanks. `found`: the file is there.
   In an online match the length is the original disc's file's, from the table, whatever file this copy has in
   that place: the game waits for voice lines to end (the fight's intro and win talk, src/battle/btl_seq.c; the
   menus' guides), and a player's own sound files (a voice mod under mods/, a replaced file, a missing one) must
   not make their copy wait longer or shorter than the other's. With "Skip logos" fixed this was the other way two
   copies came apart: one voice line of another length on one side and the fight began on another blank
   (2026-10-13). What is HEARD is the player's own file, as long as it lasts. Outside a match nothing changes. */
static int disc_blanks_id(int patid, int fid, const char *fname, const char *path) {
    if (patid >= 0 && patid < 4 && fid >= 0 && (unsigned)fid < kBt4AdxCount[patid]) {
        return kBt4AdxTime[patid][fid];
    }
    if (fname != NULL) {
        char clean[128];
        int n = 0, i;
        const char *p = fname;
        const char *sl = strrchr(p, '/');
        if (sl != NULL) p = sl + 1;
        sl = strrchr(p, '\\');
        if (sl != NULL) p = sl + 1;
        for (; *p != '\0' && *p != ';' && n < (int)sizeof(clean) - 1; p++) {
            clean[n++] = (char)(*p >= 'a' && *p <= 'z' ? *p - 'a' + 'A' : *p);
        }
        clean[n] = '\0';
        for (i = 0; i < (int)(sizeof(kAdxLenLoose) / sizeof(kAdxLenLoose[0])); i++) {
            if (strcmp(clean, kAdxLenLoose[i].name) == 0) {
                return kAdxLenLoose[i].blanks;
            }
        }
    }
    return disc_blanks(path);
}

static void view_start_id(Player *p, int patid, int fid, const char *fname, const char *path, int found) {
    PortAdxView *v = &gPortAdxView[p - sPlayers];
    int own = found ? adx_blanks(path) : 0, blanks = own;
    int orig = disc_blanks_id(patid, fid, fname, path);

    extern int Port_TagNetwork(void);
    if (by_ticks() && (Port_NetActive()||Port_TagNetwork()) && orig != 0) {
        blanks = orig;
        if (blanks != own) {
            static int said;
            if (!said++) {
                fprintf(stderr, "bt3: net: a sound stream here is not the original's length (%d blanks, the original %d): the match counts with the original's\n", own, blanks);
            }
        }
    }
    gPortAdxMusicMode[p-sPlayers]=0;
    v->stat = blanks != 0 ? ADXT_STAT_PLAYING : ADXT_STAT_STOP;
    v->left = blanks;
    snprintf(v->path, sizeof(v->path), "%s", path);
    if (getenv("BT3_SND_VERBOSE") != NULL && by_ticks()) {
        fprintf(stderr, "adx: player %d: %s counts as %d blanks (this copy's file: %d)\n", (int)(p - sPlayers), path, blanks, own);
    }
}

static void view_start(Player *p, const char *path, int found) {
    view_start_id(p, -1, -1, NULL, path, found);
}
static SDL_AudioDeviceID sDevice;
static int sMono, sTried;
static unsigned sFeedCalls; /* callbacks from SDL so far (BT3_SND_VERBOSE prints it at a stop) */

/* Optional game-only audio for local showcase captures. Each chunk records
   its game frame, so the recording tool can trim it with the GPU screenshots. */
static void SDLCALL capture_mix(void *user, const SDL_AudioSpec *spec, float *buffer, int bytes) {
    FILE *file=(FILE *)user;
    uint32_t header[4]={gGsFrame,(uint32_t)spec->freq,(uint32_t)spec->channels,(uint32_t)bytes};
    fwrite(header,sizeof(header),1,file);
    fwrite(buffer,1,bytes,file);
}

extern int Port_FilePath(int ptid, int flid, const char *fname, char *out, int size); /* plat_file.c */

/* gs/snd_ma.c: a song or sound mod from outside the disc in mp3/wav/flac, played as it is by miniaudio. */
extern int PortMa_Format(const char *path);
extern int PortMa_Blanks(const char *path);
extern void *PortMa_Start(const char *path, int loop);
extern void PortMa_Stop(void *handle);
extern void PortMa_SetPan(void *handle, int pan0, int pan1);
extern void PortMa_Pause(void *handle, int paused);
extern int PortMa_AtEnd(void *handle);
extern void PortMa_SetMono(int mono);
extern int PortSongs_IsFile(const char *path); /* plat_songs.c: whether the file is an added song */

static uint32_t be32(const uint8_t *p) { return (uint32_t)p[0] << 24 | (uint32_t)p[1] << 16 | (uint32_t)p[2] << 8 | p[3]; }
static uint32_t be16(const uint8_t *p) { return (uint32_t)p[0] << 8 | p[1]; }
extern void *PortPcm_Open(const char *,unsigned,unsigned,unsigned long long);
extern unsigned PortPcm_Read(void *,int16_t *,unsigned);
extern int PortPcm_Seek(void *,unsigned);
extern void PortPcm_Close(void *);

/* Internal recording fixture: only this game's SDL mixer, never desktop audio. */
#include "audio_focus.h"
static void SDLCALL bt4_record_audio(void *unused,const SDL_AudioSpec *spec,float *buffer,int bytes){
    Port_ReplayVideoAudio(buffer,bytes,spec->freq,spec->channels);
    Bt4AudioFilter(buffer,(size_t)bytes);
    if(!unused)return;
    static FILE *file;static int opened;extern unsigned gPortVBlanks;
    if(!opened){opened=1;file=fopen(getenv("BT4_TAG_AUDIO_FILE"),"wb");
        fprintf(stderr,"tag audio capture: first-ms=%llu blank=%u rate=%d channels=%d format=f32\n",(unsigned long long)SDL_GetTicks(),gPortVBlanks,spec->freq,spec->channels);}
    if(file){fwrite(buffer,1,bytes,file);fflush(file);}
}
SDL_AudioDeviceID Port_AudioPeekDevice(void){return sDevice;}
static int device(void) {
    /* not before the renderer has decided whether there is a window (its first frame) */
    if (!sTried && (GsGpu_Enabled() || getenv("BT3_SOUND") != NULL || gGsFrame > 2)) {
        sTried = 1;
        /* BT3_SOUND=1: sound without a window too (tests, with SDL_AUDIO_DRIVER=dummy for silence) */
        if ((GsGpu_Enabled() || getenv("BT3_SOUND") != NULL) && getenv("BT3_NOSOUND") == NULL && SDL_InitSubSystem(SDL_INIT_AUDIO)) {
            sDevice = SDL_OpenAudioDevice(SDL_AUDIO_DEVICE_DEFAULT_PLAYBACK, NULL);
            if (sDevice == 0) {
                fprintf(stderr, "bt3: no sound device: %s\n", SDL_GetError());
            }
            else {
                SDL_SetAudioPostmixCallback(sDevice,bt4_record_audio,
                    getenv("BT4_RENDER_TEST") ? getenv("BT4_TAG_AUDIO_FILE") : NULL);
                const char *capture=getenv("BT3_CAPTURE_AUDIO");
                if(capture && getenv("BT3_TAG_SHOWCASE")) {
                    FILE *file=fopen(capture,"wb");
                    if(file)SDL_SetAudioPostmixCallback(sDevice,capture_mix,file);
                }
                SDL_ResumeAudioDevice(sDevice);
                fprintf(stderr, "bt3: sound: %s\n", SDL_GetCurrentAudioDriver());
            }
        }
    }
    return sDevice != 0;
}

/* The game paused (the settings window): all sound stops where it is, and goes on after. */
void Port_AudioPause(int on) {
    extern void PortMa_EnginePause(int paused);
    if (sDevice != 0) {
        if (on) {
            SDL_PauseAudioDevice(sDevice);
        } else {
            SDL_ResumeAudioDevice(sDevice);
        }
    }
    PortMa_EnginePause(on);
}

/* What the port's other sound code mixes into: the opened device, or 0. */
SDL_AudioDeviceID Port_AudioDevice(void) {
    return device() ? sDevice : 0;
}

static void adx_coefs(uint32_t highpass, uint32_t rate, int *c1, int *c2) {
    double z = cos(2.0 * 3.14159265358979323846 * (double)highpass / (double)rate);
    double a = 1.41421356237309504880 - z, b = 1.41421356237309504880 - 1.0;
    double c = (a - sqrt((a + b) * (a - b))) / b;

    /* 12 fractional bits, truncated toward zero (as vgmstream does; ffmpeg rounds instead, which changes a
       coefficient by at most one unit: its output differed from the floor variant by up to 91 of 32768 over three
       seconds of music, and by nothing on a short clip). Which rounding CRI's own decoder uses was not checked. */
    *c1 = (int)(c * 8192.0);
    *c2 = (int)(c * c * -4096.0);
}

/* Decodes up to `frames` 32-sample frames at p->pos (a multiple of 32) into interleaved stereo; returns samples. */
static int decode(Player *p, int16_t *out, int frames) {
    int n = 0, f, ch, i;
    float gl[2], gr[2];

    for (ch = 0; ch < 2; ch++) { /* pan per input channel */
        int pan = p->pan[ch] != PAN_AUTO ? p->pan[ch] : p->channels == 1 ? 0 : ch == 0 ? -15 : 15;
        if (sMono) { pan = 0; }
        gl[ch] = pan <= 0 ? 1.0f : (float)(15 - pan) / 15.0f;
        gr[ch] = pan >= 0 ? 1.0f : (float)(15 + pan) / 15.0f;
    }
    if(p->channels==2){
        if(sMono){
            /* Downmix with headroom. L+R at unity clipped before the game's
             * volume control, even when the final playback volume was low. */
            gl[0]=gl[1]=gr[0]=gr[1]=0.5f;
        }else if(p->pan[0]==p->pan[1]){
            /* Adx_Play sends the same balance value to both channels. A
             * centered stereo song must retain L/R, not sum both into each
             * output. Preserve independent-channel routing when pans differ. */
            int balance=p->pan[0]==PAN_AUTO?0:p->pan[0];
            gl[0]=balance<=0?1.0f:(float)(15-balance)/15.0f;gr[0]=0;
            gl[1]=0;gr[1]=balance>=0?1.0f:(float)(15+balance)/15.0f;
        }
    }
    for (f = 0; f < frames; f++) {
        uint32_t end = p->loop ? p->loopEnd : p->total, index;
        int16_t pcm[2][32];
        const uint8_t *src;
        int count;

        if (p->pos >= end) {
            if (!p->loop) {
                break;
            }
            p->pos = p->loopStart & ~31u; /* loop starts are frame-aligned by the encoder */
            if (p->loopHistSet) memcpy(p->hist, p->loopHist, sizeof(p->hist));
        }
        index = p->pos / 32;
        src = p->file + p->data + (size_t)index * FRAME * p->channels;
        if (p->loop && !p->loopHistSet && p->pos == (p->loopStart & ~31u)) {
            memcpy(p->loopHist, p->hist, sizeof(p->hist));
            p->loopHistSet = 1;
        }
        if (p->lossless) {
            int16_t raw[64];
            count=(int)(end-p->pos<32?end-p->pos:32);
            if(p->losslessPos!=p->pos&&!PortPcm_Seek(p->lossless,p->pos))break;
            if(PortPcm_Read(p->lossless,raw,(unsigned)count)!=(unsigned)count)break;
            p->losslessPos=p->pos+(unsigned)count;
            for(i=0;i<count;i++)for(ch=0;ch<(int)p->channels;ch++)pcm[ch][i]=raw[i*p->channels+ch];
        } else {
        if (src + FRAME * p->channels > p->file + p->size) {
            p->loop = 0;
            p->total = p->pos;
            break;
        }
        for (ch = 0; ch < (int)p->channels; ch++, src += FRAME) {
            int scale = (int)be16(src) + 1, h1 = p->hist[ch][0], h2 = p->hist[ch][1];
            for (i = 0; i < 32; i++) {
                int nib = (src[2 + i / 2] >> ((i & 1) ? 0 : 4)) & 15, s;
                if (nib & 8) { nib -= 16; }
                s = nib * scale + ((p->c1 * h1 + p->c2 * h2) >> 12);
                if (s > 32767) { s = 32767; }
                if (s < -32768) { s = -32768; }
                pcm[ch][i] = (int16_t)s;
                h2 = h1;
                h1 = s;
            }
            p->hist[ch][0] = h1;
            p->hist[ch][1] = h2;
        }
        }
        count = (int)(end - p->pos < 32 ? end - p->pos : 32);
        for (i = (int)(p->pos & 31); i < count; i++) {
            float l, r;
            if (p->channels == 1) {
                l = (float)pcm[0][i] * gl[0];
                r = (float)pcm[0][i] * gr[0];
            } else {
                l = (float)pcm[0][i] * gl[0] + (float)pcm[1][i] * gl[1];
                r = (float)pcm[0][i] * gr[0] + (float)pcm[1][i] * gr[1];
            }
            out[n * 2] = (int16_t)(l > 32767.0f ? 32767.0f : l < -32768.0f ? -32768.0f : l);
            out[n * 2 + 1] = (int16_t)(r > 32767.0f ? 32767.0f : r < -32768.0f ? -32768.0f : r);
            n++;
        }
        p->pos = (p->pos & ~31u) + 32;
    }
    return n;
}

/* What a player hands to the sound device. BT3_SND_DUMP=<file> (testing): the music player's, as it is handed
   over (16 bits, stereo, the file's rate), to look at without listening. */
static void put_pcm(Player *p, SDL_AudioStream *stream, const int16_t *data, int bytes) {
    static FILE *dump;
    static FILE *voiceDump;
    static int tried;
    if (!tried) {
        tried = 1;
        dump = getenv("BT3_SND_DUMP") != NULL ? fopen(getenv("BT3_SND_DUMP"), "wb") : NULL;
        voiceDump = getenv("BT4_VOICE_DUMP") != NULL ? fopen(getenv("BT4_VOICE_DUMP"), "wb") : NULL;
    }
    if (dump != NULL && p == &sPlayers[0]) {
        fwrite(data, 1, (size_t)bytes, dump);
        fflush(dump);
    }
    if (p->testAudio) {
        for (int i = 0; i < bytes / 2; i++) if (data[i]) p->testSamples++;
    }
    if (voiceDump != NULL && p == &sPlayers[4]) {
        fwrite(data, 1, (size_t)bytes, voiceDump);
        fflush(voiceDump);
    }
    if(p>=sPlayers+ACTOR_FIRST && p<sPlayers+ACTOR_LAST){
        int index=(int)(p-sPlayers),actor=(index-ACTOR_FIRST)/2;
        float target=PortAudio_Gain(actor,index&1),step=1.0f/((float)p->rate*.08f);
        int16_t scaled[8192];int count=bytes/2;
        if(count>8192)count=8192;
        for(int i=0;i<count;i+=2){
            p->proximity+=(target-p->proximity)*step;
            if(fabsf(target-p->proximity)<.00005f)p->proximity=target;
            scaled[i]=(int16_t)(data[i]*p->proximity);scaled[i+1]=(int16_t)(data[i+1]*p->proximity);
        }
        SDL_PutAudioStreamData(stream,scaled,count*2);
    }else SDL_PutAudioStreamData(stream, data, bytes);
}

/* Reads the actual SDL decode path, not the game's reported playback state.
 * The fixture is opt-in and uses SDL's dummy device on automated runs. */
int Port_TagAudioProbe(int mask, int paused) {
    uint64_t before[MAX_PLAYERS] = {0};
    uint32_t positions[MAX_PLAYERS] = {0};
    int pass = 1;
    for (int i = 0; i < MAX_PLAYERS; i++) if ((uint32_t)mask & (UINT32_C(1) << i)) {
        Player *p = &sPlayers[i];
        if (!p->stream) return 0;
        SDL_LockAudioStream(p->stream);
        before[i] = p->testSamples;
        positions[i] = p->pos;
        pass &= p->paused == paused && SDL_GetAudioStreamGain(p->stream) > 0;
        SDL_UnlockAudioStream(p->stream);
    }
    SDL_Delay(200);
    for (int i = 0; i < MAX_PLAYERS; i++) if ((uint32_t)mask & (UINT32_C(1) << i)) {
        Player *p = &sPlayers[i];
        SDL_LockAudioStream(p->stream);
        uint64_t after = p->testSamples;
        pass &= paused ? after == before[i] && p->pos == positions[i] : after > 0 && p->pos != positions[i];
        fprintf(stderr,"tag audio channel=%d paused=%d nonzero=%llu delta=%llu gain=%.3f\n",
            i,p->paused,(unsigned long long)after,(unsigned long long)(after-before[i]),SDL_GetAudioStreamGain(p->stream));
        SDL_UnlockAudioStream(p->stream);
    }
    return pass;
}

/* The game at another speed than its own (an online match at 120%, the Cheats tab's speed): a stream has to end
   that much sooner or later, because the game counts its length in vertical blanks, but played faster it would
   also sound higher ("the audio is pitched at 120%", reported). So it is played at its own pitch and made shorter
   or longer in time, the way emulators do it at such speeds: pieces of 40 ms are laid one after the other with
   8 ms faded into the previous one, each taken (40 - 8) * speed ms after the last, and within 15 ms of that the
   place where it fits what was heard last (the largest correlation with the previous piece's end), which is what
   keeps a tone from stuttering. Returns the bytes handed to the stream; 0 = the file has ended. */
static int stretch_feed(Player *p, SDL_AudioStream *stream, int speedMilli) {
    int seq = (int)p->rate * 40 / 1000, ov = (int)p->rate * 8 / 1000, seek = (int)p->rate * 15 / 1000;
    int16_t out[4096 * 2];
    int best = 0, k, i, body, need, skip, ended = 0;
    double bestSum = -1e30;

    if (ov > ST_OV_MAX) { ov = ST_OV_MAX; }
    if (seq > 4096) { seq = 4096; }
    body = seq - ov;
    p->stSkip += (double)body * (double)speedMilli / 1000.0;
    skip = (int)p->stSkip;
    p->stSkip -= (double)skip;
    need = seek + seq > skip ? seek + seq : skip;
    while (p->stN < need && !ended) {
        int n = p->stN + 16 * 32 <= ST_CAP ? decode(p, &p->stIn[p->stN * 2], 16) : 0;
        ended = n == 0;
        p->stN += n;
    }
    if (p->stN < seek + seq) { /* the end of the file: what is left, as it is */
        int n = p->stN;
        if (n > 0) {
            put_pcm(p, stream, p->stIn, n * 4);
        }
        p->stN = 0;
        p->stHasTail = 0;
        return n * 4;
    }
    if (p->stHasTail) {
        for (k = 0; k < seek; k += 2) { /* (every other place: fine enough, half the work) */
            double sum = 0.0;
            for (i = 0; i < ov; i += 2) {
                sum += (double)((int)p->stTail[i * 2] + p->stTail[i * 2 + 1]) * (double)((int)p->stIn[(k + i) * 2] + p->stIn[(k + i) * 2 + 1]);
            }
            if (sum > bestSum) {
                bestSum = sum;
                best = k;
            }
        }
        for (i = 0; i < ov; i++) {
            float w = (float)i / (float)ov;
            out[i * 2] = (int16_t)((float)p->stTail[i * 2] * (1.0f - w) + (float)p->stIn[(best + i) * 2] * w);
            out[i * 2 + 1] = (int16_t)((float)p->stTail[i * 2 + 1] * (1.0f - w) + (float)p->stIn[(best + i) * 2 + 1] * w);
        }
    } else {
        memcpy(out, p->stIn, (size_t)ov * 4);
    }
    memcpy(&out[ov * 2], &p->stIn[(best + ov) * 2], (size_t)(body - ov) * 4);
    memcpy(p->stTail, &p->stIn[(best + body) * 2], (size_t)ov * 4);
    p->stHasTail = 1;
    if (skip > p->stN) { skip = p->stN; }
    memmove(p->stIn, &p->stIn[skip * 2], (size_t)(p->stN - skip) * 4);
    p->stN -= skip;
    put_pcm(p, stream, out, body * 4);
    return body * 4;
}

/* SDL's audio thread wants `additional` more bytes from this player (the stream is locked while this runs). */
static void SDLCALL feed(void *user, SDL_AudioStream *stream, int additional, int total) {
    extern int Port_SpeedMilli(void); /* plat_stub.c: the match's speed online, else the player's own; 1000 = the game's */
    Player *p = user;
    int16_t buf[32 * 2 * 16];

    sFeedCalls++;

    (void)total;
    while (additional > 0 && p->stat == ADXT_STAT_PLAYING && !p->paused) {
        int speed = Port_SpeedMilli();
        /* BT4 also restarts music from its scripts, without ADX loop points.
           The setting belongs to the music channel, not the file's loop bit. */
        if (p - sPlayers <= 1 && gPortMusicFollows <= 0) {
            speed = 1000;
        }
        if (speed != 1000) {
            int n = stretch_feed(p, stream, speed);
            if (n == 0) {
                p->stat = ADXT_STAT_PLAYEND;
                break;
            }
            additional -= n;
            continue;
        }
        if (p->stN > 0) { /* (the speed went back to the game's own: what the stretcher still held) */
            put_pcm(p, stream, p->stIn, p->stN * 4);
            additional -= p->stN * 4;
            p->stN = 0;
            p->stHasTail = 0;
            continue;
        }
        int n = decode(p, buf, 16);
        if (n == 0) {
            p->stat = ADXT_STAT_PLAYEND;
            break;
        }
        put_pcm(p, stream, buf, n * 4);
        additional -= n * 4;
    }
}

/* The settings overlay's volumes. The game keeps its sounds apart by itself, and the four follow that:
     music   the first stream player ("BGM")
     stage   the second ("MAP": a stage's background sound, the only thing stg_b.c plays there) and the stage's
             effect bank (slot 3)
     voices  the two voice players and the two fighters' effect banks (slots 4 and 5)
     effects the rest: the two effect players, the common banks */
int gPortMusicPercent = 100, gPortSePercent = 100, gPortVoicePercent = 100, gPortStagePercent = 100;
/* "Music follows game speed" (Audio tab, setting music_follows_speed, off by default). Off: both music channels
   retain their original tempo, including BT4 tracks restarted by a script instead of ADX loop metadata.
   Voices, streamed effects and movies retain their simulation timing. */
int gPortMusicFollows = -1; /* (-1: not read from the settings yet) */

extern float PortA11y_StreamGain(const void *player); /* a11y.c: the voices are lower in the menus */
extern void PortMa_SetVolume(void *handle, float gain); /* gs/snd_ma.c: the miniaudio streams' volume */

/* A player's linear gain: the game's own volume and the settings overlay's four percents (and a11y). */
/* SDL preview is independent of BGM and never enters a rollback snapshot. */
#define MUSIC_SAMPLE (MAX_PLAYERS-1)
static int samplingTrack;
static float player_gain(Player *p) {
    int ch = (int)(p - sPlayers); /* Standard channels keep their original ordering. */
    if(ch>=ACTOR_FIRST&&ch<ACTOR_LAST)ch=(ch&1)?4:2;
    if(ch==0 && samplingTrack)return 0;
    if(ch==MUSIC_SAMPLE)ch=0;
    int percent = ch == 0 ? gPortMusicPercent : ch == 1 ? gPortStagePercent : ch == 4 || ch == 5 ? gPortVoicePercent : gPortSePercent;

    return p->vol <= -960 ? 0.0f : (float)pow(10.0, (double)p->vol / 200.0) * (float)percent / 100.0f * PortA11y_StreamGain(p);
}

static void apply_volume(Player *p) {
    if (p->stream != NULL) {
        SDL_SetAudioStreamGain(p->stream, player_gain(p));
    }
    if (p->ma != NULL) {
        PortMa_SetVolume(p->ma, player_gain(p)); /* the same figure, on the miniaudio side */
    }
}

static void stop(Player *p) {
    if (getenv("BT3_SND_VERBOSE") != NULL && (p->stream != NULL || p->ma != NULL)) {
        if (p->stream != NULL) {
            fprintf(stderr, "adx: stop player %d at %.1f s, status %d, volume %d; %u callbacks so far\n", (int)(p - sPlayers), (double)p->pos / (double)p->rate, p->stat, p->vol, sFeedCalls);
        }
        else {
            fprintf(stderr, "adx: stop player %d (miniaudio), status %d, volume %d\n", (int)(p - sPlayers), p->stat, p->vol);
        }
    }
    if (p->ma != NULL) {
        PortMa_Stop(p->ma);
        p->ma = NULL;
    }
    if (p->stream != NULL) {
        SDL_DestroyAudioStream(p->stream); /* waits for a running callback */
        p->stream = NULL;
    }
    PortPcm_Close(p->lossless);p->lossless=NULL;
    free(p->file);
    p->file = NULL;
    p->stat = ADXT_STAT_STOP;
    p->battleMusic = p->randomMusic = 0;
}

/* An online match computes with the default voice set on both sides (net.c). A player who chose the other one hears
   it all the same: the stream that is PLAYED is the other set's file of the same line, while what the game is told
   about it (how long it lasts: view_start) stays the default file's, so the two copies agree. Ids of partition 2
   (file number + 0xD48), default set -> second set:
       menu guides      0x87D4..0x8D2F  - 0x55C     (VOICE_LANG2_OFFSET)
       fighters' lines  0xCC32..0x10B15 - 0x3EE4    (161 fighters, 100 lines each)
       announcer        0x10B6C..0x10BA3 - 0x38
   Checked against the disc: every id of these ranges and its partner are streams. The guides' two sets end in ten
   near-silent files each (0x87CA..0x87D3, 0x8D26..0x8D2F); 0x8D30 and on are the fight's streamed effects (the
   clash, a transformation's, the moves', a stage's), played the same for both voice sets: until 0.1.38 the range
   ran on to 0x8D4D, and online a player with the second set heard a guide's line in the place of those effects. */
#include "gs_voice_files.h"
static const char *voice_own_path_id(int patid, int fid_in, const char *path, char *buf, size_t size) {
    extern int Port_PlayJapanese(void), Port_NetVoiceAlt(void);
    const char *dir = NULL, *num = NULL;
    int bt4 = 1, base = 0, fid = -1, id, other = 0;
    const int first[] = {0x10CC0,1,0xD48,0x20000};
    if (patid >= 0 && patid < 4 && fid_in >= 0) {
        if (!Port_PlayJapanese()) return path;
        base = first[patid];
        id = fid_in + base;
        other = PortVoice_OtherStream(id, 1);
        if (!other) return path;
        if (!Port_FilePath(patid, other - base, NULL, buf, (int)size)) return path;
        if (getenv("BT3_SND_VERBOSE") != NULL) {
            fprintf(stderr, "adx: voice %#x played from the other voice set (%#x)\n", id, other);
        }
        return buf;
    }
    for (int i=0;i<4 && !dir;i++) {
        char prefix[]="pzs4us0/";
        prefix[6]+=(char)i;
        dir=strstr(path,prefix);
        if(!dir){prefix[7]=92;dir=strstr(path,prefix);}
        if(dir)base=first[i];
    }
    if(!dir){dir=strstr(path,"pzs3us2/");bt4=0;base=0xD48;}
    if (dir == NULL || !(bt4 ? Port_PlayJapanese() : Port_NetVoiceAlt())) {
        return path;
    }
    num = dir + 8;
    if (sscanf(num, "%d.bin", &fid) != 1) {
        return path;
    }
    id = fid + base;
    other=PortVoice_OtherStream(id,bt4);
    if(!other)return path;
    snprintf(buf, size, "%.*s%05d.bin", (int)(num - path), path, other - base);
    {
        FILE *fp = Port_BankFopen(buf, "rb");
        if (fp == NULL) {
            return path; /* (not there: the default one) */
        }
        fclose(fp);
    }
    if (getenv("BT3_SND_VERBOSE") != NULL) {
        fprintf(stderr, "adx: voice %#x played from the other voice set (%#x)\n", id, other);
    }
    return buf;
}

static int sOnlineMusicLoop;

int PortSongs_OnlineSelection(const char *setting) {
    if (!strncmp(setting,"disc:",5)) {
        char *end;
        const long offset = strtol(setting+5,&end,10);
        if (end != setting+5 && !*end && offset >= 0 && offset <= PORT_NATIVE_SONG_LAST && PortSongs_NativeAvailable((int)offset))
            return PORT_BGM_FILE((int)offset);
    } else if (!strncmp(setting,"local:",6) || !strncmp(setting,"song:",5)) {
        for (int i=0;i<PortSongs_Count();++i) {
            char key[24];
            snprintf(key,sizeof(key),"local:%08x",PortSongs_Key(i));
            if (!strcmp(setting,key) || (!strncmp(setting,"song:",5) && !strcmp(setting+5,PortSongs_Name(i))))
                return PORT_BGM_FILE(PortSongs_Offset(i));
        }
    }
    return PORT_BGM_FILE(2);
}

/* The game thread sets this only around the Online menu's Bgm_Play call. */
void Port_AdxOnlineMusicLoop(int enabled) {
    sOnlineMusicLoop = enabled;
}

static void start_id(Player *p, int patid, int fid, const char *path) {
    SDL_AudioSpec spec;
    FILE *fp;
    long size;
    uint32_t header, highpass;
    char own[512];

    path = voice_own_path_id(patid, fid, path, own, sizeof(own));

    if (gPortResim && (p->stream != NULL || p->ma != NULL) && strcmp(p->path, path) == 0) {
        return; /* a frame that is only being re-run starts the stream that is playing already: it plays on */
    }
    stop(p);
    p->testSamples = 0;
    p->testAudio = getenv("BT3_TAG_TEST_AUDIO") != NULL;
    snprintf(p->path, sizeof(p->path), "%s", path);
    if (!device()) {
        return;
    }
    fp = adx_open(path, &size);
    if (fp == NULL) {
        fprintf(stderr, "bt3: sound file not found: %s\n", path);
        return;
    }
    {
        /* Not the game's ADX (the 0x8000 mark): an mp3/wav/flac file, played here by miniaudio as it is. */
        uint8_t mark[2] = { 0, 0 };
        long at = ftell(fp); /* (the file's start: inside an AFS archive, not the archive's) */
        size_t got = fread(mark, 1, sizeof(mark), fp);
        fseek(fp, at, SEEK_SET);
        if (!(got == sizeof(mark) && ((uint32_t)mark[0] << 8 | mark[1]) == 0x8000) && PortMa_Format(path)) {
            /* Played round and round: an added song, or a mod that replaced a disc track of one of the two music
               players (0 BGM, 1 MAP), whose original looped in the file. A voice line or a streaming effect (players
               2..5) is one-shot and reports its end, as the game waits for those. */
            int loop = PortSongs_IsFile(path) || (p - sPlayers) <= 1;
            fclose(fp);
            p->ma = PortMa_Start(path, loop);
            if (p->ma == NULL) {
                return; /* (PortMa_Start said why) */
            }
            PortMa_SetPan(p->ma, p->pan[0], p->pan[1]);
            if (p == sPlayers && (p->paused || sEmotePausesMusic))
                PortMa_Pause(p->ma, 1);
            p->stat = ADXT_STAT_PLAYING;
            apply_volume(p);
            if (getenv("BT3_SND_VERBOSE") != NULL) {
                fprintf(stderr, "adx: player %d: start (miniaudio) %s, loop %d, volume %d, paused %d\n", (int)(p - sPlayers), path, loop, p->vol, p->paused);
            }
            return;
        }
    }
    p->file = malloc((size_t)size);
    p->size = (uint32_t)fread(p->file, 1, (size_t)size, fp);
    fclose(fp);
    if (p->size < 0x40 || be16(p->file) != 0x8000 || p->file[4] != 3 || p->file[5] != FRAME || p->file[6] != 4 ||
        p->file[7] < 1 || p->file[7] > 2 || (p->file[0x13] & 8)) {
        fprintf(stderr, "bt3: %s is not an ADX file of the kind the game uses\n", path);
        free(p->file);
        p->file = NULL;
        return;
    }
    header = be16(p->file + 2) + 4;
    p->data = header;
    p->channels = p->file[7];
    p->rate = be32(p->file + 8);
    p->total = be32(p->file + 12);
    highpass = be16(p->file + 16);
    p->loop = bt4_adx_loop(p->file, p->size, p->total, &p->loopStart, &p->loopEnd);
    if (!p->loop && p->total >= 64) {
        /* A song added from outside the disc: the disc's music has its loop in the file and goes on for as long as
           the fight does; a file made from an mp3 has none and stopped after one play, leaving the rest of the fight
           silent. It is played again from its start. (A file that has loop points keeps them.) */
        extern int PortSongs_IsFile(const char *path); /* plat_songs.c */
        if ((p == sPlayers && sOnlineMusicLoop) || PortSongs_IsFile(path)) {
            p->loopStart = 0;
            p->loopEnd = p->total & ~31u; /* (whole frames) */
            p->loop = 1;
        }
    }
    adx_coefs(highpass, p->rate, &p->c1, &p->c2);
    memset(p->hist, 0, sizeof(p->hist));
    memset(p->loopHist, 0, sizeof(p->loopHist));
    p->loopHistSet = 0;
    p->pos = 0;
    if(p==sPlayers && !getenv("BT4_MUSIC_NO_CACHE")){
        char cached[256];bt4_music_path(cached,sizeof(cached),bt4_music_key(p->file,p->size));
        p->lossless=PortPcm_Open(cached,p->channels,p->rate,p->total);
        p->losslessPos=0;
        if(p->lossless&&getenv("BT3_SND_VERBOSE"))fprintf(stderr,"bt4: lossless music %s (%u Hz, %u channels, unity gain)\n",cached,p->rate,p->channels);
    }
    spec.format = SDL_AUDIO_S16;
    spec.channels = 2;
    spec.freq = (int)p->rate;
    p->stream = SDL_CreateAudioStream(&spec, NULL);
    if (p->stream == NULL) {
        fprintf(stderr, "bt3: sound stream: %s\n", SDL_GetError());
        return;
    }
    p->stN = 0;
    p->stHasTail = 0;
    p->stSkip = 0.0;
    if (gPortMusicFollows < 0) {
        extern int Port_Setting(const char *name, int def); /* plat_settings.c */
        gPortMusicFollows = Port_Setting("music_follows_speed", 0) != 0;
    }
    if (getenv("BT3_SND_VERBOSE") != NULL) {
        fprintf(stderr, "adx: player %d: start %s: %u ch, %u Hz, %.1f s, loop %d, volume %d (0.1 dB), paused %d, pan %d/%d\n", (int)(p - sPlayers), path,
                p->channels, p->rate, (double)p->total / (double)p->rate, p->loop, p->vol, p->paused,p->pan[0],p->pan[1]);
    }
    if(p>=sPlayers+ACTOR_FIRST&&p<sPlayers+ACTOR_LAST){
        int index=(int)(p-sPlayers);p->proximity=PortAudio_Gain((index-ACTOR_FIRST)/2,index&1);
        if(getenv("BT3_SND_VERBOSE"))fprintf(stderr,"tag stream: actor=%d voice=%d path=%s gain=%.4f\n",(index-ACTOR_FIRST)/2,index&1,path,p->proximity);
    }
    p->stat = ADXT_STAT_PLAYING;
    apply_volume(p);
    SDL_SetAudioStreamGetCallback(p->stream, feed, p);
    if (!(p == sPlayers && sEmotePausesMusic) && !SDL_BindAudioStream(sDevice, p->stream)) {
        fprintf(stderr, "bt3: sound stream: %s\n", SDL_GetError());
    }
}

static void start(Player *p, const char *path) {
    start_id(p, -1, -1, path);
}

/* Native regression probe: decode the active game's stream through this decoder.
   Called only by the explicit story audit; no physical audio device is needed. */
int Port_AdxStoryProbe(int channel, int partition, int file) {
    Player *p;
    int peak=0, frames=0, n, i, savedHist[2][2];
    uint32_t savedPos;
    int16_t pcm[1024];
    char expected[512];
    if(channel<0 || channel>=MAX_PLAYERS)return -1;
    p=&sPlayers[channel];
    if(!Port_FilePath(partition,file,NULL,expected,sizeof(expected)) ||
       strcmp(expected,p->path) || !p->stream || !p->file)return -1;
    SDL_LockAudioStream(p->stream);
    savedPos=p->pos;memcpy(savedHist,p->hist,sizeof(savedHist));
    p->pos=0;memset(p->hist,0,sizeof(p->hist));
    while(frames<(int)p->rate*5 && (n=decode(p,pcm,16))>0){
        frames+=n;
        for(i=0;i<n*2;i++){int v=abs((int)pcm[i]);if(v>peak)peak=v;}
    }
    p->pos=savedPos;memcpy(p->hist,savedHist,sizeof(savedHist));
    fprintf(stderr,"story-audio ch=%d part=%d file=%d samples=%d peak=%d gain=%.4f paused=%d\n",
            channel,partition,file,frames,peak,player_gain(p),p->paused);
    if(player_gain(p)<=0 || p->paused)peak=-2;
    SDL_UnlockAudioStream(p->stream);
    return peak;
}

/* Battle music is presentation, not a source of rollback inputs. The game
   sees one continuing music channel; advancing this local playlist never
   touches its RNG, file queue, or recorded voice timings. */
static char battleSongs[24 + PORT_SONG_MAX][512];
static int battleSongCount;
static uint64_t musicRandom;

static void battle_music_policy(Player *p, int random) {
    if(p->stream) SDL_LockAudioStream(p->stream);
    p->battleMusic=1;p->randomMusic=random;
    if(random) {
        if(p->loop) p->total=p->loopEnd;
        p->loop=0;
    } else if(!p->loop && p->total>=32) {
        p->loopStart=0;p->loopEnd=p->total;p->loop=1;
    }
    /* Opt-in runtime test: exercise the actual decoder's end transition. */
    const char *test=getenv("BT3_TEST_MUSIC_SECONDS");
    if(test && atoi(test)>0 && p->rate) {
        uint64_t end=(uint64_t)p->rate*atoi(test);
        if(end<p->total) {p->total=(uint32_t)end;p->loopEnd=p->total;p->loopStart=0;}
    }
    if(p->stream) SDL_UnlockAudioStream(p->stream);
}

/* Ordinary menu songs also repeat. Jingles and spoken lines never opt in. */
void Port_MusicRepeat(void *adxt) {
    Player *p=adxt;
    if(!p)return;
    gPortAdxMusicMode[p-sPlayers]=1;
    if(gPortAdxView[p-sPlayers].stat==ADXT_STAT_PLAYING)gPortAdxView[p-sPlayers].left=-1;
    if(gPortResim)return;
    if(p->stream)SDL_LockAudioStream(p->stream);
    if(!p->loop && p->total>=32) {p->loopStart=0;p->loopEnd=p->total;p->loop=1;}
    if(p->stream)SDL_UnlockAudioStream(p->stream);
}

void Port_BattleMusicBegin(int random, unsigned unlocked) {
    Player *p=&sPlayers[0]; int i;
    gPortBattleMusicUnlocked=unlocked;
    gPortAdxMusicMode[0]=random?3:2;
    if(gPortAdxView[0].stat==ADXT_STAT_PLAYING)gPortAdxView[0].left=-1;
    if(gPortResim)return;
    battleSongCount=0;
    /* (Dragon Rage's random battle playlist is BT3's: the BT4 game picks its own songs (menu_e_b.c), and nothing in
       the BT4 build sets gPortAdxMusicMode to 2 or 3, so this stays a plain repeat) */
    battle_music_policy(p,random);
    if(getenv("BT3_SND_VERBOSE"))fprintf(stderr,"battle music: %s, %d playlist tracks\n",random?"random":"repeat",battleSongCount);
}

void Port_BattleMusicTick(void) {
    Player *p=&sPlayers[0]; int ended=0, random, index=-1,i,n=0;
    char path[512];
    if(gPortResim || !p->battleMusic)return;
    if (p->ma != NULL) {
        ended = PortMa_AtEnd(p->ma) && !p->paused;
        if (!ended) return;
    } else if (p->stream != NULL) {
        SDL_LockAudioStream(p->stream);
        ended=p->stat==ADXT_STAT_PLAYEND && !p->paused;
        SDL_UnlockAudioStream(p->stream);
        if(!ended || SDL_GetAudioStreamAvailable(p->stream)>0)return;
    } else {
        return;
    }
    random=p->randomMusic;snprintf(path,sizeof(path),"%s",p->path);
    if(random && battleSongCount>1) {
        /* Reservoir sampling excludes the song that just ended. */
        if(!musicRandom)musicRandom=SDL_GetTicksNS()|1;
        for(i=0;i<battleSongCount;i++)if(strcmp(battleSongs[i],path)) {
            musicRandom^=musicRandom<<13;musicRandom^=musicRandom>>7;musicRandom^=musicRandom<<17;
            if(musicRandom%(++n)==0)index=i;
        }
        if(index>=0)snprintf(path,sizeof(path),"%s",battleSongs[index]);
    }
    if(getenv("BT3_SND_VERBOSE"))fprintf(stderr,"battle music: next %s\n",path);
    start(p,path);
    battle_music_policy(p,random);
}

/* ------------------------------------------------------------------------------- the library's functions */

void ADXT_Init(void) {}

void *ADXT_Create(int maxnch, void *work, int worksize) {
    Player *p = &sPlayers[gPortAdxCount < STANDARD_PLAYERS ? gPortAdxCount++ : STANDARD_PLAYERS - 1];

    (void)maxnch; (void)work; (void)worksize;
    stop(p); /* (a frame run again after a restore creates its players again: whatever played there ends) */
    memset(p, 0, sizeof(*p));
    p->pan[0] = p->pan[1] = PAN_AUTO;
    memset(&gPortAdxView[p - sPlayers], 0, sizeof(PortAdxView));
    gPortAdxMusicMode[p-sPlayers]=0;
    gPortAdxView[p - sPlayers].pan[0] = gPortAdxView[p - sPlayers].pan[1] = PAN_AUTO;
    return p;
}

void ADXT_SetReloadSct(void *adxt, int nsct) { (void)adxt; (void)nsct; }
void ADXT_SetSvrFreq(void *adxt, int freq) { (void)adxt; (void)freq; }

#ifdef BT4_TAG_TEAM_EXPANDED
static int jiren_scream_path(int partition, int *file, char *path, size_t size) {
    /* BT4 archive 0 contains the two sets of 100 streamed lines per fighter. */
    enum { jirenDefault = 40102, jirenJapanese = 15102 };
    extern int Port_PlayJapanese(void);
    const int alt = Port_PlayJapanese();
    const char *base, *language;
    FILE *clip;

    if (partition != 0 || (*file != jirenDefault + BT4_JIREN_SCREAM_LINE &&
                           *file != jirenJapanese + BT4_JIREN_SCREAM_LINE)) return 0;
    language = alt || *file == jirenJapanese + BT4_JIREN_SCREAM_LINE ? "japanese" :
               Port_GameProfileEnglish() ? "english" : "spanish";
    *file += BT4_JIREN_NATIVE_LEAD_LINE - BT4_JIREN_SCREAM_LINE;
    base = SDL_GetBasePath();
    if (!base || SDL_snprintf(path, size, "%stbo/audio/jiren/%s.adx", base, language) >= (int)size) return 0;
    clip = Port_BankFopen(path, "rb");
    if (!clip) return 0;
    fclose(clip);
    return 1;
}
#endif

int Port_TitleEventPath(int asset, int japanese, char *path, int size) {
    const char *base = SDL_GetBasePath();
    const char *language = japanese ? "japanese" : Port_GameProfileEnglish() ? "english" : "spanish";
    char relative[96];
    FILE *fp;
    int location;

    switch (asset) {
    case BT4_TITLE_ART:
        SDL_strlcpy(relative, "tbo/ui/fukkatsu_title.png", sizeof(relative));
        break;
    case BT4_TITLE_BEERUS:
    case BT4_TITLE_VEGETA:
    case BT4_TITLE_FRIEZA:
    case BT4_TITLE_GOKU: {
        const char *const cast[] = {"beerus", "vegeta", "frieza", "goku"};
        SDL_snprintf(relative, sizeof(relative), "tbo/ui/fukkatsu_%s.png", cast[BT4_TITLE_BEERUS - asset]);
        break;
    }
    case BT4_TITLE_OST:
        SDL_strlcpy(relative, "tbo/audio/fukkatsu/ost.mp3", sizeof(relative));
        break;
    case BT4_TITLE_GREETING:
    case BT4_TITLE_CONFIRM:
        SDL_snprintf(relative, sizeof(relative), "tbo/audio/fukkatsu/%s-%s.wav", language,
                     asset == BT4_TITLE_GREETING ? "greeting" : "confirm");
        break;
    default:
        return 0;
    }
    for (location = 0; location < 3; ++location) {
        const char *prefix = location == 0 ? base : location == 1 ? "" : "port/";
        if (!prefix || SDL_snprintf(path, (size_t)size, "%s%s", prefix, relative) >= size) continue;
        fp = fopen(path, "rb");
        if (fp) {
            fclose(fp);
            return 1;
        }
    }
    return 0;
}

/* Start the title event's assets on the normal BGM and voice buses. */
int Port_TitleEventPlay(void *adxt, int asset, int japanese) {
    char path[512];
    if (!adxt || !Port_TitleEventPath(asset, japanese, path, sizeof(path))) return 0;
    start(adxt, path);
    view_start(adxt, path, 1);
    return 1;
}

void ADXT_StartAfs(void *adxt, int patid, int fid) {
    if (patid == -1 && fid == BT4_TITLE_OST) {
        Port_TitleEventPlay(adxt, fid, 0);
        return;
    }
    char path[512];

    if (adxt != NULL) {
        int found;
#ifdef BT4_TAG_TEAM_EXPANDED
        if (jiren_scream_path(patid, &fid, path, sizeof(path))) {
            start(adxt, path);
            view_start(adxt, path, 1);
            return;
        }
#endif
        found = Port_FilePath(patid, fid, NULL, path, sizeof(path));
        if (found) {
            extern void PortA11y_StreamStart(const char *path); /* a11y_game.c: a voice with its line shown as text */
            char soundtrack[1800];
            if (adxt==sPlayers && Port_GameProfileAnimeMusicPath(patid,fid,soundtrack,sizeof(soundtrack))) {
                start(adxt, soundtrack);
            } else {
                start_id(adxt, patid, fid, path);
            }
            PortA11y_StreamStart(path);
        }
        if (found || (by_ticks() && Port_NetActive() && disc_blanks_id(patid, fid, NULL, path) != 0)) { /* (a match: counted even when this copy lacks the file) */
            view_start_id(adxt, patid, fid, NULL, path, found);
        }
    }
}

void ADXT_StartFname(void *adxt, char *fname) {
    char path[512];

    if (adxt != NULL) {
        int found = Port_FilePath(0, 0, fname, path, sizeof(path));
        if (found) {
            start(adxt, path);
        }
        if (found || (by_ticks() && Port_NetActive() && disc_blanks_id(-1, -1, fname, path) != 0)) {
            view_start_id(adxt, -1, -1, fname, path, found);
        }
    }
}

void Port_Audition(const char *key){
    Player *sample=sPlayers+MUSIC_SAMPLE;
    char path[512],anime[1800];
    int found=0;
    if(samplingTrack)stop(sample);
    samplingTrack=0;
    if(key && *key){
        int id=PortSongs_OnlineSelection(key);
        if(!strcmp(key,"fukkatsu"))found=Port_TitleEventPath(BT4_TITLE_OST,0,path,sizeof path);
        else if(id>=0x20000)found=Port_FilePath(3,id-0x20000,NULL,path,sizeof path);
        else found=Port_FilePath(1,id-1,NULL,path,sizeof path);
        if(found){
            sample->paused=0;sample->vol=-129;
            start(sample,id<0x20000 && strcmp(key,"fukkatsu") && Port_GameProfileAnimeMusicPath(1,id-1,anime,sizeof anime)?anime:path);
            samplingTrack=sample->stream || sample->ma;
        }
    }
    apply_volume(sPlayers);
}
void Port_AdxLocalVoice(void *adxt, const char *path) {
    Player *player = adxt;
    if (player == NULL) return;
    start(player, path);
    if (!Port_NetActive()) {
        view_start(player, path, 1);
    }
}

void ADXT_Stop(void *adxt) {
    if (adxt != NULL) {
        stop(adxt);
        gPortAdxView[(Player *)adxt - sPlayers].stat = ADXT_STAT_STOP;
        gPortAdxMusicMode[(Player *)adxt-sPlayers]=0;
    }
}

void ADXT_Pause(void *adxt, int sw) {
    Player *p = adxt;

    if (p == NULL) {
        return;
    }
    gPortAdxView[p - sPlayers].paused = sw != 0;
    if (getenv("BT3_SND_VERBOSE") != NULL && p->paused != (sw != 0)) {
        fprintf(stderr, "adx: player %d pause %d\n", (int)(p - sPlayers), sw);
    }
    if (p->ma != NULL) {
        p->paused = sw != 0;
        PortMa_Pause(p->ma, p->paused || (p == sPlayers && sEmotePausesMusic));
    }
    else if (p->stream != NULL) {
        SDL_LockAudioStream(p->stream);
        p->paused = sw != 0;
        if (p->paused) {
            SDL_ClearAudioStream(p->stream); /* what is queued would still be heard */
        }
        SDL_UnlockAudioStream(p->stream);
    } else {
        p->paused = sw != 0;
    }
}

void Port_EmotePauseMusic(int paused) {
    if (sEmotePausesMusic == paused) return;
    sEmotePausesMusic = paused;
    Player *music = &sPlayers[0];
    if (music->ma) {
        PortMa_Pause(music->ma, music->paused || paused);
    } else if (music->stream) {
        /* Preserve queued samples, the decode cursor and native pause state. */
        if (paused)
            SDL_UnbindAudioStream(music->stream);
        else if (!SDL_BindAudioStream(sDevice, music->stream))
            fprintf(stderr, "bt4: restore battle music: %s\n", SDL_GetError());
    }
    if (getenv("BT3_SND_VERBOSE"))
        fprintf(stderr, "bt4: emote battle music paused=%d cursor=%u\n", paused, music->pos);
}

void ADXT_SetOutVol(void *adxt, int vol) {
    Player *p = adxt;

    if (p != NULL) {
        if (getenv("BT3_SND_VERBOSE") != NULL && p->vol != vol) {
            fprintf(stderr, "adx: player %d volume %d\n", (int)(p - sPlayers), vol);
        }
        p->vol = vol;
        gPortAdxView[p - sPlayers].vol = vol;
        apply_volume(p);
    }
}

int ADXT_GetOutVol(void *adxt) {
    /* From the game's state, not from the player: the game fades a stream by reading this and setting a little
       less, and a frame run again after a restore must read what the frame read the first time. */
    return adxt != NULL ? gPortAdxView[(Player *)adxt - sPlayers].vol : 0;
}

void ADXT_SetOutPan(void *adxt, int chan, int pan) {
    Player *p = adxt;

    if (p != NULL && chan >= 0 && chan < 2) {
        if (p->stream != NULL) { SDL_LockAudioStream(p->stream); }
        p->pan[chan] = pan;
        gPortAdxView[p - sPlayers].pan[chan] = pan;
        if (p->stream != NULL) { SDL_UnlockAudioStream(p->stream); }
        if (p->ma != NULL) { PortMa_SetPan(p->ma, p->pan[0], p->pan[1]); }
    }
}

void ADXT_SetOutputMono(int flag) {
    sMono = flag != 0;
    PortMa_SetMono(flag); /* taken over by a native stream the next time it starts */
}

int ADXT_GetStat(void *adxt) {
    if (adxt != NULL && by_ticks()) {
        return gPortAdxView[(Player *)adxt - sPlayers].stat; /* counted in vertical blanks, the same on every machine */
    }
    if (adxt != NULL) {
        Player *p = adxt;
        if (p->ma != NULL && p->stat == ADXT_STAT_PLAYING && PortMa_AtEnd(p->ma)) {
            p->stat = ADXT_STAT_PLAYEND; /* a native file that is not looped has reached its end */
        }
        return p->stat;
    }
    return ADXT_STAT_STOP;
}

/* A CRI call the movie player makes (0x277A70 in the PS2 executable, not named): asked with the movie's sound
   player before it starts a disc read ahead, which it only does on 0. Taken as "is the stream reading from the
   disc right now"; here a stream never is (the whole file is read when it starts). */
int func_00277A70(void *adxt) {
    (void)adxt;
    return 0;
}

/* The music volume setting changed: the streams playing now take it over. */
void Port_AudioRefresh(void) {
    int i;
    for (i = 0; i < MAX_PLAYERS; i++) {
        apply_volume(&sPlayers[i]);
    }
}

/* The game's state was exchanged for another (into an online session, or back from one): the streams that are
   sounding belong to the state that is gone. Everything stops, and what the state now in place says is playing
   starts again, from its beginning (where it was in the file is not kept). */
void Port_AdxResync(void) {
    int i;
    for (i = 0; i < MAX_PLAYERS; i++) {
        Player *p = &sPlayers[i];
        PortAdxView *v = &gPortAdxView[i];
        stop(p);
        if (i < gPortAdxCount || (i>=ACTOR_FIRST&&i<ACTOR_LAST)) {
            p->vol = v->vol;
            p->pan[0] = v->pan[0];
            p->pan[1] = v->pan[1];
            p->paused = v->paused;
            if (v->stat == ADXT_STAT_PLAYING && v->path[0] != '\0') {
                start(p, v->path);
                /* Room/match state transfers restart local audio too. Keep
                   its playlist policy instead of silently reverting to a
                   one-shot song after returning from an online match. */
                if(i==0 && gPortAdxMusicMode[i]>=2)
                    Port_BattleMusicBegin(gPortAdxMusicMode[i]==3,gPortBattleMusicUnlocked);
                else if(gPortAdxMusicMode[i]==1)Port_MusicRepeat(p);
            }
        }
    }
}

/* Actor handles occupy reserved presentation channels, not the six standard
 * game channels. Their timing views are still counted by simulation ticks. */
void *Port_ActorAdx(int actor,int voice){
    return actor>=0&&actor<10?&sPlayers[ACTOR_FIRST+actor*2+(voice!=0)]:NULL;
}
void Port_ActorAdxStop(int actor,int voice){ADXT_Stop(Port_ActorAdx(actor,voice));}
void Port_ActorAdxStopAll(void){for(int i=ACTOR_FIRST;i<ACTOR_LAST;i++)ADXT_Stop(&sPlayers[i]);}
void Port_ActorAdxPauseAll(int paused){for(int i=ACTOR_FIRST;i<ACTOR_LAST;i++)ADXT_Pause(&sPlayers[i],paused);}

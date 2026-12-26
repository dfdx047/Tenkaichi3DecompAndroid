/*
 * Sound effects on PC: the game's own sound driver for the PS2's second processor (SOUNDS.IRX), replaced.
 *
 * What the game does (src/sys/snd.c, the part that runs on the main processor and is compiled unchanged):
 *   - loads "bank" files and hands their three parts over: the sample data goes into the sound chip's memory
 *     (sceSdRemote, a transfer to an address it chose), the two tables go into the second processor's memory
 *     (sceSifSetDma), and command SET_BANK names the three places;
 *   - once per frame sends a queue of at most 32 commands: PLAY (bank, number, volume, pan, pitch in cents, a
 *     handle), STOP by number, STOP by handle; plus a few global commands (reset, pause, stop a bank, mono).
 * SOUNDS.IRX played these through Sony's sequencer (modsesq2) and synthesizer (modhsyn). Measured over all 361
 * bank files of the game (18,924 effects): every effect is a sequence of ONE note (two effects also stop it
 * again after two seconds), every note uses the timbre with its own number, every timbre uses the sample with
 * its own number, and all timbres have the same settings (volume 100, pan centre, base note 60, envelope
 * 0x80FF / 0x5FC0: full level at once, held). So an effect is "play sample N of the bank", and this file is a
 * sampler: it decodes the PS2 sound chip's ADPCM, changes the pitch, and mixes the voices into one SDL stream.
 * The tables are still read (sequence -> timbre -> sample), so a bank that breaks the pattern is honoured.
 *
 * Bank tables (Sony's formats, little-endian, chunk names stored reversed, e.g. "IECSigaV" = SCEI Vagi):
 *   header part  Vagi: +0x0C highest sample number, +0x10 offsets (from the chunk) of 8-byte records
 *                      { u32 offset in the sample data, u16 rate in Hz, u8 loop flag, u8 }
 *                Setb: +0x20 record size, +0x22 highest timbre number, +0x24 records; a record starts with the
 *                      u16 sample number
 *   sequence part  Sesq: +0x34 offsets (from the chunk) of the sequences; a sequence is 0x10 bytes of header
 *                      and then its commands: 00 90 00 <timbre> 64 ... (note on)
 * Sample data: 16-byte blocks: shift / filter, flags (1 = last block, 2 = and loop, 4 = loop start), 28 nibbles.
 *
 * Not reproduced: the envelope's release (a stopped voice fades over a few milliseconds here), the sound chip's
 * interpolation and its reverb (none is set up by these banks). The overall loudness against the music is by
 * ear (SE_GAIN) until it is compared with the console.
 */
#include <SDL3/SDL.h>
#include <math.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include "gs_internal.h"
#include "spatial_audio.h"
#include "port_asset_bank.h"
#include "../port_addr.h"

#define SPU_SIZE 0x200000
#define VOICES 48
#define OUT_RATE 48000
/* Loudness of the effects against the music. 0.55 (a guess) was too loud by the user's ear. 0.25 follows the
   chain the console had: sequence volume, note velocity and timbre volume are each 100 of 127 ((100/127)^3 = 0.49)
   and the sound chip's voice volume tops out at half scale. BT3_SE_GAIN=<percent> overrides it for tuning. */
#define SE_GAIN_DEFAULT 0.25f
static float se_gain(void) {
    static float g = -1.0f;
    if (g < 0.0f) {
        g = getenv("BT3_SE_GAIN") != NULL ? (float)atoi(getenv("BT3_SE_GAIN")) / 100.0f : SE_GAIN_DEFAULT;
    }
    return g;
}
/* The settings overlay's volumes (snd_adx.c), by bank slot; they take effect with the next sound. */
extern int gPortSePercent, gPortVoicePercent, gPortStagePercent;
#define SE_GAIN(slot) (se_gain() * (float)((slot) == 3 ? gPortStagePercent : (slot) == 4 || (slot) == 5 ? gPortVoicePercent : gPortSePercent) / 100.0f)

typedef struct Bank {
    int set;
    uint32_t spu;          /* where the sample data is in sSpu */
    const uint8_t *hd, *sq;
    int paused;
    float volume;
} Bank;

typedef struct Voice {
    int on, bank, id, handle;
    int owner,loopSound;float proximity;
    uint32_t pos, loopPos;     /* next block / loop start, addresses in sSpu */
    int h1, h2;                /* decoder history */
    int16_t buf[28];
    int have;                  /* samples of buf decoded; 0 = decode the next block first */
    double frac, step;         /* position in buf, input samples per output sample */
    int last, ended;           /* this block is the last one; nothing more to decode */
    int16_t prev;              /* the sample before buf[0], for interpolation */
    float gl, gr;
    float fade;                /* 1 = playing; goes down to 0 after a stop */
    int stopping;
    unsigned serial;           /* which start of an effect this voice plays (sHeard) */
} Voice;

/* Beside the sound chip's memory: room for the clip banks this copy plays in the place of the game's (voice_own_bank). */
#define OWN_SLOT 0x100000 /* a megabyte each; the largest voice bank file of the disc has 591,104 bytes */
#define SPU_TOTAL (SPU_SIZE + 18 * OWN_SLOT)
static uint8_t sSpu[SPU_TOTAL];
static uint8_t *sOwnTables[8]; /* the two tables of such a bank (one allocation) */
static Bank sBanks[8];
static Bank sActorBanks[10];
static uint8_t *sActorFiles[10];
static int sActorFileIds[10];
static uint32_t sActorHdSizes[10];
static signed char sHandleOwner[65536];
static int sOwnersReady;
void Port_SeBind(int handle,int actor){
    if(handle<0)return;if(!sOwnersReady){memset(sHandleOwner,-1,sizeof(sHandleOwner));sOwnersReady=1;}
    sHandleOwner[handle&65535]=(signed char)(actor>=0&&actor<10?actor:-1);
}

static Voice sVoices[VOICES];
static SDL_AudioStream *sStream;
static int sMono, sTried;
static int sSpuFast;
static SDL_AtomicInt sTagCueRequest;
static int stream_ready(void);

/* Two short radar pulses, synthesized into the normal sound-effects mix. */
void Port_SeTagCue(int direction){
    if(getenv("BT4_RENDER_TEST"))fprintf(stderr,"tag radar cue: direction=%d\n",direction);
    if(stream_ready())SDL_SetAtomicInt(&sTagCueRequest,direction<0?1:direction>0?3:2);
}

static void mix_tag_cue(float *acc,int frames){
    static int cursor=4320,pan;
    int request=SDL_SetAtomicInt(&sTagCueRequest,0),i;
    float gain;
    if(request){
        cursor=0;pan=request-2;
        if(getenv("BT4_RENDER_TEST"))fprintf(stderr,"tag radar cue: mixed at %d Hz, pan=%d\n",OUT_RATE,pan);
    }
    if(cursor>=4320)return;
    gain=22000.0f*SE_GAIN(1);
    for(i=0;i<frames&&cursor<4320;++i,++cursor){
        int part=cursor>=2112, sample=cursor-(part?2112:0);
        float t,env,s,frequency;
        if(sample>=1488)continue;
        t=(float)sample/1488.0f;
        env=t<0.10f?t*10.0f:(1.0f-t)*(1.0f-t);
        frequency=part?1620.0f:1040.0f;
        s=sinf(6.2831853f*sample*(frequency+220.0f*t)/OUT_RATE)*env*gain*(part?.70f:1.0f);
        acc[i*2]+=s*(1.0f-pan*.22f);
        acc[i*2+1]+=s*(1.0f+pan*.22f);
    }
}

extern SDL_AudioDeviceID Port_AudioDevice(void); /* snd_adx.c */

static uint32_t le32(const uint8_t *p) { return (uint32_t)p[0] | (uint32_t)p[1] << 8 | (uint32_t)p[2] << 16 | (uint32_t)p[3] << 24; }
static uint32_t le16(const uint8_t *p) { return (uint32_t)p[0] | (uint32_t)p[1] << 8; }

/* The chunk "SCEI<name>" inside a table (searched over at most `limit` bytes). */
static const uint8_t *chunk(const uint8_t *p, const char *name, uint32_t limit) {
    char tag[8] = {'I', 'E', 'C', 'S', name[3], name[2], name[1], name[0]};
    uint32_t o;

    for (o = 0; p != NULL && o + 16 <= limit; o += 4) {
        if (memcmp(p + o, tag, 8) == 0) {
            return p + o;
        }
    }
    return NULL;
}

/* Sequence number -> where its sample starts, its rate. 0 = no such effect. */
static int lookup(const Bank *b, int id, uint32_t *start, uint32_t *rate) {
    const uint8_t *sesq = chunk(b->sq, "Sesq", 0x4000), *setb = chunk(b->hd, "Setb", 0x8000), *vagi = chunk(b->hd, "Vagi", 0x8000);
    uint32_t timbre = (uint32_t)id, vag, o;

    if (id < 0 || vagi == NULL) {
        return 0;
    }
    if (sesq != NULL) {
        uint32_t sesqSz = le32(sesq + 8);
        if (sesqSz < 0x38 || sesqSz > 0x400000u) { sesqSz = 0x4000u; }
        if (0x34u + 4u * (uint32_t)id + 4u <= sesqSz) {
            uint32_t seqOff = le32(sesq + 0x34 + 4 * (uint32_t)id);
            if (seqOff + 0x14u <= sesqSz && sesq[seqOff + 0x11] == 0x90) { /* note on: 90, 00, timbre, velocity */
                timbre = sesq[seqOff + 0x13];
            }
        }
    }
    vag = timbre;
    if (setb != NULL && timbre <= setb[0x22]) {
        uint32_t setbSz = le32(setb + 8);
        if (setbSz < 0x26 || setbSz > 0x400000u) { setbSz = 0x8000u; }
        if (0x24u + timbre * (uint32_t)setb[0x20] + 2u <= setbSz) {
            vag = le16(setb + 0x24 + timbre * setb[0x20]);
        }
    }
    {
        uint32_t vagiSz = le32(vagi + 8);
        if (vagiSz < 0x14 || vagiSz > 0x400000u) { vagiSz = 0x8000u; }
        if (vag > le32(vagi + 0x0C) || 0x10u + 4u * vag + 4u > vagiSz) {
            return 0;
        }
        o = le32(vagi + 0x10 + 4 * vag);
        if (o + 6u > vagiSz) {
            return 0;
        }
    }
    *start = b->spu + le32(vagi + o);
    *rate = le16(vagi + o + 4);
    return *start + 16 <= SPU_TOTAL && *rate != 0;
}

/* Decodes the voice's next 16-byte block into v->buf. */
static void decode_block(Voice *v) {
    static const int f0[5] = {0, 60, 115, 98, 122}, f1[5] = {0, 0, -52, -55, -60};
    const uint8_t *p;
    int shift, filter, flags, i;

    if (v->last || v->pos + 16 > SPU_TOTAL) {
        v->ended = 1;
        v->have = 0;
        return;
    }
    p = &sSpu[v->pos];
    shift = p[0] & 15;
    filter = (p[0] >> 4) & 7;
    flags = p[1];
    if (filter > 4) { filter = 0; }
    if (shift > 12) { shift = 9; } /* what the chip does with the invalid values */
    if (flags & 4) {
        v->loopPos = v->pos;
    }
    v->prev = v->have ? v->buf[27] : 0;
    for (i = 0; i < 28; i++) {
        int nib = (p[2 + i / 2] >> ((i & 1) * 4)) & 15, s;
        if (nib & 8) { nib -= 16; }
        s = ((nib << 12) >> shift) + ((v->h1 * f0[filter] + v->h2 * f1[filter] + 32) >> 6);
        if (s > 32767) { s = 32767; }
        if (s < -32768) { s = -32768; }
        v->buf[i] = (int16_t)s;
        v->h2 = v->h1;
        v->h1 = s;
    }
    v->have = 28;
    v->pos += 16;
    if (flags & 1) {             /* the last block: loop or stop after it */
        if ((flags & 2) && v->loopPos != 0) {
            v->pos = v->loopPos;
        } else {
            v->last = 1;
        }
    }
}

/* SDL's audio thread wants more (the stream is locked while this runs). */
static void SDLCALL mix(void *user, SDL_AudioStream *stream, int additional, int total) {
    int16_t out[512 * 2];
    float acc[512 * 2];
    int frames = additional / 4, n, i, k;

    (void)user; (void)total;
    while (frames > 0) {
        n = frames > 512 ? 512 : frames;
        memset(acc, 0, sizeof(float) * (size_t)n * 2);
        mix_tag_cue(acc,n);
        for (k = 0; k < VOICES; k++) {
            Voice *v = &sVoices[k];
            if (!v->on || sBanks[v->bank].paused) {
                continue;
            }
            if (v->fade <= 0.0f) {
                v->on = 0;
                continue;
            }
            if(v->owner>=0){
                float target=PortAudio_Gain(v->owner,v->bank==4||v->bank==5);
                v->proximity+=(target-v->proximity)*0.12f;
                if(fabsf(target-v->proximity)<0.0005f)v->proximity=target;
                if(v->loopSound&&!PortAudio_Alive(v->owner))v->stopping=1;
            }
            if (sSpuFast && (v->proximity <= 0.0005f || (v->gl == 0.0f && v->gr == 0.0f))) {
                v->frac += v->step * (double)n;
                while (v->frac >= (double)v->have) {
                    v->frac -= (double)v->have;
                    decode_block(v);
                    if (v->ended) { v->on = 0; break; }
                }
                continue;
            }
            for (i = 0; i < n; i++) {
                float s, a, b;
                int ip;
                while (v->frac >= (double)v->have) {
                    v->frac -= (double)v->have;
                    decode_block(v);
                    if (v->ended) {
                        break;
                    }
                }
                if (v->ended) {
                    v->on = 0;
                    break;
                }
                ip = (int)v->frac;
                if (sSpuFast) {
                    s = (float)v->buf[ip] * v->fade * v->proximity;
                } else {
                    a = (float)(ip == 0 ? v->prev : v->buf[ip - 1]);
                    b = (float)v->buf[ip];
                    s = (a + (b - a) * (float)(v->frac - (double)ip)) * v->fade * v->proximity;
                }
                acc[i * 2] += s * v->gl;
                acc[i * 2 + 1] += s * v->gr;
                v->frac += v->step;
                if (v->stopping) {
                    v->fade -= 1.0f / (0.008f * OUT_RATE); /* 8 ms */
                    if (v->fade <= 0.0f) {
                        v->on = 0;
                        break;
                    }
                }
            }
        }
        for (i = 0; i < n * 2; i++) {
            float s = acc[i];
            out[i] = (int16_t)(s > 32767.0f ? 32767.0f : s < -32768.0f ? -32768.0f : s);
        }
        SDL_PutAudioStreamData(stream, out, n * 4);
        frames -= n;
    }
}

static int stream_ready(void) {
    if (sStream == NULL && !sTried) {
        SDL_AudioDeviceID dev = Port_AudioDevice();
        SDL_AudioSpec spec;

        if (dev == 0) {
            if (GsGpu_Enabled() || gGsFrame > 2) {
                sTried = 1; /* decided: no device */
            }
            return 0;
        }
        sTried = 1;
        {
            extern int Port_Setting(const char *name, int def);
            const char *ef = getenv("BT3_SPU_FAST");
            sSpuFast = ef != NULL ? atoi(ef) != 0 : Port_Setting("spu_fast", 0) != 0;
            if (sSpuFast) {
                fprintf(stderr, "bt3: spu2 low-end interpolation: on\n");
            }
        }
        spec.format = SDL_AUDIO_S16;
        spec.channels = 2;
        spec.freq = OUT_RATE;
        sStream = SDL_CreateAudioStream(&spec, NULL);
        if (sStream != NULL) {
            SDL_SetAudioStreamGetCallback(sStream, mix, NULL);
            SDL_BindAudioStream(dev, sStream);
        }
    }
    return sStream != NULL;
}

/* Creation Studio custom voice trigger (.wav) — Addon-only slot guard */
static SDL_AudioStream *sStudioVoiceStream;
int PortStudio_PlayCustomVoice(const char *wavPath, int isAddonSlot) {
    SDL_AudioSpec spec;
    Uint8 *buf = NULL;
    Uint32 len = 0;
    SDL_AudioDeviceID dev;
    if (!isAddonSlot || wavPath == NULL || wavPath[0] == '\0') {
        return 0;
    }
    dev = Port_AudioDevice();
    if (dev == 0 || !SDL_LoadWAV(wavPath, &spec, &buf, &len) || buf == NULL || len == 0) {
        return 0;
    }
    if (sStudioVoiceStream == NULL) {
        sStudioVoiceStream = SDL_CreateAudioStream(&spec, NULL);
        if (sStudioVoiceStream != NULL) {
            SDL_BindAudioStream(dev, sStudioVoiceStream);
        }
    } else {
        SDL_ClearAudioStream(sStudioVoiceStream);
        SDL_SetAudioStreamFormat(sStudioVoiceStream, &spec, NULL);
    }
    if (sStudioVoiceStream != NULL) {
        float gain = (float)gPortVoicePercent / 100.0f;
        SDL_SetAudioStreamGain(sStudioVoiceStream, gain < 0.0f ? 0.0f : gain > 2.0f ? 2.0f : gain);
        SDL_PutAudioStreamData(sStudioVoiceStream, buf, (int)len);
    }
    SDL_free(buf);
    return sStudioVoiceStream != NULL;
}

static int slot_of(int mask) {
    int i;

    for (i = 0; i < 8; i++) {
        if (mask & (1 << i)) {
            return i;
        }
    }
    return -1;
}

/* The effects started in each of the last blanks of an online match with rollback, and the voice each one plays.
   A blank run again after the other player's real input came:
     - an effect it starts that was heard when the blank was first run is not started a second time; the voice
       playing it takes the handle the game gave it now (the game's handles count the effects started, and the
       blanks before may have started others this time, so a later stop by handle names the new one);
     - an effect it starts that was not heard is started then, a few blanks late: an effect of what that input
       changed (their vanish, a counter) was never heard, as the first run had a guess;
     - when the run again is over, an effect heard the first time that it did not start again is stopped: it came
       from the wrong guess (a ki charge the other player had let go of: its sound loops until it is stopped). */
#define HEARD_BLANKS 32 /* (more than the most blanks run again: net.c's rollback goes back at most 8) */
#define HEARD_EACH 32   /* (the most effects the game starts in a blank: one queue) */
static struct {
    unsigned tick;
    int n;
    uint8_t slot[HEARD_EACH], id[HEARD_EACH], used[HEARD_EACH];
    uint8_t voice[HEARD_EACH];
    unsigned serial[HEARD_EACH];
} sHeard[HEARD_BLANKS];
static unsigned sSerial;

/* net.c: blank `tick` of an online match with rollback is about to be run for the first time. */
void PortSe_BlankBegins(unsigned tick) {
    sHeard[tick % HEARD_BLANKS].tick = tick;
    sHeard[tick % HEARD_BLANKS].n = 0;
}

/* net.c: blanks first..live - 1 have been run again; blank `live` is the present again. */
void PortSe_RunAgainEnds(unsigned first, unsigned live) {
    unsigned t;
    int k, kept;

    if (live - first > HEARD_BLANKS) {
        first = live - HEARD_BLANKS;
    }
    if (sStream != NULL) { SDL_LockAudioStream(sStream); }
    for (t = first; t != live; t++) {
#define H sHeard[t % HEARD_BLANKS]
        if (H.tick != t) {
            continue;
        }
        for (k = kept = 0; k < H.n; k++) {
            if (!H.used[k]) { /* heard the first time, not started this time */
                Voice *v = &sVoices[H.voice[k]];
                if (v->on && v->serial == H.serial[k]) {
                    v->stopping = 1;
                    if (getenv("BT3_SND_VERBOSE") != NULL) {
                        fprintf(stderr, "se: blank %u run again: bank %d effect %d not started this time, stopped\n", t, H.slot[k], H.id[k]);
                    }
                }
                continue;
            }
            H.slot[kept] = H.slot[k];
            H.id[kept] = H.id[k];
            H.voice[kept] = H.voice[k];
            H.serial[kept] = H.serial[k];
            H.used[kept] = 0; /* (what this run started: what a later run again is compared with) */
            kept++;
        }
        H.n = kept;
#undef H
    }
    if (sStream != NULL) { SDL_UnlockAudioStream(sStream); }
}

/* 1 when this start of an effect is not to be heard: the blank runs without sound, or it is only being run again
   and it started the same effect the first time (each one heard then is matched once). */
static int muted(int slot, int id, int handle) {
    extern int Port_NetResim(void);    /* net.c */
    extern unsigned Port_NetTick(void);
    unsigned tick;
    int k;

    if (!gPortResim) {
        return 0;
    }
    if (!Port_NetResim()) {
        return 1; /* (an online match's start-up, the sync test: run without sound) */
    }
    tick = Port_NetTick();
    if (sHeard[tick % HEARD_BLANKS].tick != tick) {
        return 1; /* (too far back) */
    }
#define H sHeard[tick % HEARD_BLANKS]
    for (k = 0; k < H.n; k++) {
        if (!H.used[k] && H.slot[k] == slot && H.id[k] == id) {
            Voice *v = &sVoices[H.voice[k]];
            H.used[k] = 1;
            if (v->on && v->serial == H.serial[k]) {
                v->handle = handle;
            }
            return 1;
        }
    }
#undef H
    if (getenv("BT3_SND_VERBOSE") != NULL) {
        fprintf(stderr, "se: blank %u run again: bank %d effect %d was not heard the first time, started now\n", tick, slot, id);
    }
    return 0;
}

/* Notes the effect a voice was started for in this blank of an online match with rollback. */
static void heard(int slot, int id, int voice) {
    extern unsigned Port_NetTick(void); /* net.c */
    unsigned tick = Port_NetTick();

#define H sHeard[tick % HEARD_BLANKS]
    if (H.tick == tick && H.n < HEARD_EACH) {
        H.slot[H.n] = (uint8_t)slot;
        H.id[H.n] = (uint8_t)id;
        H.voice[H.n] = (uint8_t)voice;
        H.serial[H.n] = sVoices[voice].serial;
        H.used[H.n] = (uint8_t)(gPortResim != 0); /* (started late: matched already when this run again ends) */
        H.n++;
    }
#undef H
}

static void play(int mask, int id, int volume, int pan, int pitch, int handle,int loop) {
    int slot = slot_of(mask), k, pick = -1;
    uint32_t start, rate;
    double theta;
    Voice *v;
    int actor=sOwnersReady?sHandleOwner[handle&65535]:-1;
    Bank *bank=slot>=0?&sBanks[slot]:NULL;
    if(actor>=0&&actor<10&&(slot==4||slot==5)&&sActorBanks[actor].set)bank=&sActorBanks[actor];

    if (slot < 0 || muted(slot, id, handle) || !bank->set || !lookup(bank, id, &start, &rate)) {
        return;
    }
    for (k = 0; k < VOICES; k++) {
        if (!sVoices[k].on) {
            pick = k;
            break;
        }
    }
    if (pick < 0) { /* all busy: take one that is being stopped, else the first */
        for (k = 0; k < VOICES && !sVoices[k].stopping; k++) {
        }
        pick = k < VOICES ? k : 0;
    }
    v = &sVoices[pick];
    memset(v, 0, sizeof(*v));
    v->bank = slot;v->owner=actor;v->proximity=actor>=0?PortAudio_Gain(actor,slot==4||slot==5):1;v->loopSound=loop!=0;
    v->id = id;
    v->handle = handle;
    v->pos = start;
    v->step = (double)rate * pow(2.0, (double)pitch / 1200.0) / (double)OUT_RATE;
    v->frac = 0.0;
    v->fade = 1.0f;
    theta = (sMono ? 0.5 : (double)pan / 127.0) * 1.5707963267948966;
    v->gl = (float)(cos(theta) * 1.41421356) * ((float)volume / 127.0f) * sBanks[slot].volume * SE_GAIN(slot);
    v->gr = (float)(sin(theta) * 1.41421356) * ((float)volume / 127.0f) * sBanks[slot].volume * SE_GAIN(slot);
    v->on = 1;
    v->serial = ++sSerial;
    heard(slot, id, pick);
    if (getenv("BT3_SND_VERBOSE") != NULL) {
        fprintf(stderr, "se: play bank %d effect %d: %u Hz, volume %d, pan %d, pitch %d, handle %d\n", slot, id, rate, volume, pan, pitch, handle);
    }
}

/* Stops voices: by bank mask (id < 0, handle < 0), by bank and number, or by handle. */
static void stop(int mask, int id, int handle) {
    int k;

    for (k = 0; k < VOICES; k++) {
        Voice *v = &sVoices[k];
        if (v->on && ((handle >= 0 && v->handle == handle) || (handle < 0 && (mask & (1 << v->bank)) && (id < 0 || v->id == id)))) {
            v->stopping = 1;
        }
    }
}

/* ------------------------------------------------------------ what the game calls (Sony's library functions) */

/* The fighters' voices in an online match, for a player who chose the second voice set (see snd_adx.c: the match
   itself computes with the default set). The game loads the default set's bank of a fighter (file 0xC7B + fighter
   of partition 1) and names clips by number; the game never asks whether a clip is still playing, and the two sets'
   banks have the same clips under the same numbers (checked for all 161 fighters: as many samples, as many
   sequences). So the bank the game sets is recognised by the start of its header table and this copy plays the
   same numbers from the other set's bank (file 0xBDA + fighter), read here from the disc's files. */
extern int Port_FilePath(int ptid, int flid, const char *fname, char *out, int size); /* plat_file.c */
#include "gs_voice_files.h"
extern int gPortVariant;
#define VOICE_BANKS (gPortVariant?250:161)
#define VOICE_BANK_DEFAULT PortVoice_Bank(0,0,gPortVariant!=0)
#define VOICE_BANK_OTHER PortVoice_Bank(0,1,gPortVariant!=0)

static uint8_t *bank_file(int flid, long *size) {
    extern FILE *Port_OpenSpan(const char *path, long *size);
    char path[512];
    uint8_t *b = NULL;
    FILE *fp;

    const int part=gPortVariant?0:1,index=flid-(gPortVariant?0x10CC0:1);
    if (!Port_FilePath(part, index, NULL, path, sizeof(path))) {
        return NULL;
    }
    fp = Port_OpenSpan(path, size);
    if (fp == NULL) {
        fp = Port_BankFopen(path, "rb");
        if (fp == NULL) return NULL;
        fseek(fp, 0, SEEK_END);
        *size = ftell(fp);
        fseek(fp, 0, SEEK_SET);
    }
    if (*size > 0x50 && (b = malloc((size_t)*size)) != NULL && fread(b, 1, (size_t)*size, fp) != (size_t)*size) {
        free(b);
        b = NULL;
    }
    fclose(fp);
    return b;
}

/* The three parts of a bank file: a count and the parts' offsets at its start. Which is which is told by the chunk
   names. 0 = not such a file. */
static int bank_parts(const uint8_t *b, long size, uint32_t *hd, uint32_t *hdSize, uint32_t *sq, uint32_t *sqSize, uint32_t *smp, uint32_t *smpSize) {
    uint32_t n = le32(b), i;
    int have = 0;

    if (n != 3) {
        return 0;
    }
    for (i = 0; i < 3; i++) {
        uint32_t o = le32(b + 4 + 4 * i), e = le32(b + 8 + 4 * i);
        if (o >= e || e > (uint32_t)size) {
            return 0;
        }
        if (chunk(b + o, "Vagi", e - o < 0x8000 ? e - o : 0x8000) != NULL) {
            *hd = o; *hdSize = e - o; have |= 1;
        } else if (chunk(b + o, "Sesq", e - o < 0x4000 ? e - o : 0x4000) != NULL) {
            *sq = o; *sqSize = e - o; have |= 2;
        } else {
            *smp = o; *smpSize = e - o; have |= 4;
        }
    }
    return have == 7;
}

/* Each Tag Team actor keeps its actual character bank, independent of the
 * original two hardware slots. Loading happens before combat / on form swaps. */
void Port_SeActorFile(int actor,int file){
    extern FILE *Port_OpenSpan(const char *path, long *size);
    uint8_t *data;FILE *fp;char path[512];long size;
    uint32_t hd=0,hs=0,sq=0,ss=0,smp=0,bs=0;int part,index;
    if(actor<0||actor>=10||file<=0||sActorFileIds[actor]==file)return;
    if(file>=0x20000){part=3;index=file-0x20000;}
    else if(file>=0x10CC0){part=0;index=file-0x10CC0;}
    else if(file>=0xD48){part=2;index=file-0xD48;}else{part=1;index=file-1;}
    if(!Port_FilePath(part,index,NULL,path,sizeof(path)))return;
    fp = Port_OpenSpan(path, &size);
    if (fp == NULL) {
        fp = Port_BankFopen(path, "rb");
        if (fp == NULL) return;
        fseek(fp,0,SEEK_END);size=ftell(fp);rewind(fp);
    }
    if(size<64||size>4*1024*1024){fclose(fp);return;}
    data=malloc((size_t)size);if(!data){fclose(fp);return;}
    if(fread(data,1,size,fp)!=(size_t)size){fclose(fp);free(data);return;}fclose(fp);
    if(!bank_parts(data,size,&hd,&hs,&sq,&ss,&smp,&bs)||bs>OWN_SLOT){free(data);return;}
    if(sStream)SDL_LockAudioStream(sStream);
    for(int k=0;k<VOICES;k++)if(sVoices[k].owner==actor&&(sVoices[k].bank==4||sVoices[k].bank==5))sVoices[k].on=0;
    free(sActorFiles[actor]);sActorFiles[actor]=data;sActorFileIds[actor]=file;
    sActorHdSizes[actor]=hs;
    Bank *b=&sActorBanks[actor];memset(b,0,sizeof(*b));b->set=1;b->volume=1;
    b->spu=SPU_SIZE+(8+actor)*OWN_SLOT;b->hd=data+hd;b->sq=data+sq;
    memcpy(sSpu+b->spu,data+smp,bs);
    if(sStream)SDL_UnlockAudioStream(sStream);
    if(getenv("BT3_SND_VERBOSE"))fprintf(stderr,"tag audio bank: actor=%d file=%x bytes=%ld\n",actor,file,size);
}
int Port_SeActorLoop(int actor,int id){
    if(actor<0||actor>=10||id<0||id>255||!sActorBanks[actor].set)return 0;
    const uint8_t *vagi=chunk(sActorBanks[actor].hd,"Vagi",sActorHdSizes[actor]);
    if(!vagi)return 0;
    uint32_t remaining=sActorHdSizes[actor]-(uint32_t)(vagi-sActorBanks[actor].hd);
    if((uint32_t)id>le32(vagi+12)||16+4*(uint32_t)id+4>remaining)return 0;
    uint32_t offset=le32(vagi+16+4*id);return remaining>=7&&offset<=remaining-7&&vagi[offset+6]!=0;
}

/* Bank slot `slot` was just set by the game: if it is a fighter's default voice bank and this player chose the other
   voice set, the slot plays that set's bank. */
static void voice_own_bank(int slot) {
    extern int Port_PlayJapanese(void), Port_NetVoiceAlt(void);
    /* each default bank's header table, whole: the first 64 bytes alone are the same for two fighters' banks (3 and
       122: Goku (End) and Turles Great Ape), and the first of them was taken for both until 0.1.38 */
    static struct { uint8_t *hd; uint32_t size; } *sig;
    static int tried;
    Bank *bk = &sBanks[slot];
    int c, found = -1;
    long size;
    uint8_t *b;
    uint32_t hd, hdSize, sq, sqSize, smp, smpSize;

    free(sOwnTables[slot]);
    sOwnTables[slot] = NULL;
    if (bk->hd == NULL || !(gPortVariant ? Port_PlayJapanese() : Port_NetVoiceAlt())) {
        return;
    }
    if (!tried) {
        tried = 1;
        sig = calloc(VOICE_BANKS, sizeof(*sig));
        for (c = 0; sig != NULL && c < VOICE_BANKS; c++) {
            if ((b = bank_file(VOICE_BANK_DEFAULT + c, &size)) != NULL) {
                if (bank_parts(b, size, &hd, &hdSize, &sq, &sqSize, &smp, &smpSize) && hdSize >= 64 &&
                    (sig[c].hd = malloc(hdSize)) != NULL) {
                    memcpy(sig[c].hd, b + hd, hdSize);
                    sig[c].size = hdSize;
                }
                free(b);
            }
        }
    }
    for (c = 0; sig != NULL && c < VOICE_BANKS && found < 0; c++) {
        /* (the first 64 bytes first: the game's table may be a shorter one, of another bank) */
        if (sig[c].hd != NULL && memcmp(sig[c].hd, bk->hd, 64) == 0 && memcmp(sig[c].hd, bk->hd, sig[c].size) == 0) {
            found = c;
        }
    }
    if (found < 0 || (b = bank_file(VOICE_BANK_OTHER + found, &size)) == NULL) {
        return; /* not a fighter's voice bank (the common effects, a stage's), or the other set has none */
    }
    if (bank_parts(b, size, &hd, &hdSize, &sq, &sqSize, &smp, &smpSize) && smpSize <= OWN_SLOT &&
        (sOwnTables[slot] = malloc(hdSize + sqSize)) != NULL) {
        memcpy(sOwnTables[slot], b + hd, hdSize);
        memcpy(sOwnTables[slot] + hdSize, b + sq, sqSize);
        memcpy(&sSpu[SPU_SIZE + (uint32_t)slot * OWN_SLOT], b + smp, smpSize);
        memset(&sSpu[SPU_SIZE + (uint32_t)slot * OWN_SLOT] + smpSize, 0, OWN_SLOT - smpSize);
        bk->spu = SPU_SIZE + (uint32_t)slot * OWN_SLOT;
        bk->hd = sOwnTables[slot];
        bk->sq = sOwnTables[slot] + hdSize;
        if (getenv("BT3_SND_VERBOSE") != NULL) {
            fprintf(stderr, "se: bank slot %d is fighter %d's voices: playing the other voice set's bank\n", slot, found);
        }
    }
    free(b);
}

/* the game's structure: its two pointers are 4 bytes wide in every build (PS2 layout) */
typedef struct SifDmaData { uint32_t data, addr; int32_t size, mode; } SifDmaData;

/* sceSifSetDma: main memory -> the second processor's memory. Here both are ordinary memory. */
uint32_t sceSifSetDma(SifDmaData *d, int count) {
    int i;

    for (i = 0; i < count; i++) {
        if (d[i].addr != 0 && d[i].data != 0 && d[i].size > 0) {
            memcpy(Port_Ptr(d[i].addr), Port_Ptr(d[i].data), (size_t)d[i].size);
        }
    }
    return 1;
}

/* sceSdRemote (0x2967C0 in the PS2 executable). Used for two things: 0x80D0 = transfer `size` bytes at `iopAddr`
   into the sound chip's memory at `spuAddr`; 0x80F0 = is the transfer over (always: it is done at once). */
#ifdef __APPLE__
/* The game declares this one with `...` (src/sys/snd.c: it is called with 4 and with 7 arguments), and on Apple's
   arm64 the arguments after the `...` travel on the stack, not in registers: read them as such. */
#include <stdarg.h>
static int sd_remote(int block, int cmd, int core, int mode, void *iopAddr, uint32_t spuAddr, uint32_t size);
int func_002967C0(int block, int cmd, ...) {
    va_list ap;
    int core, mode;
    void *iopAddr = NULL;
    uint32_t spuAddr = 0, size = 0;

    va_start(ap, cmd);
    core = va_arg(ap, int);
    mode = va_arg(ap, int);
    if (cmd == 0x80D0) {
        iopAddr = va_arg(ap, void *);
        spuAddr = va_arg(ap, uint32_t);
        size = va_arg(ap, uint32_t);
    }
    va_end(ap);
    return sd_remote(block, cmd, core, mode, iopAddr, spuAddr, size);
}
static int sd_remote(int block, int cmd, int core, int mode, void *iopAddr, uint32_t spuAddr, uint32_t size) {
#else
int func_002967C0(int block, int cmd, int core, int mode, void *iopAddr, uint32_t spuAddr, uint32_t size) {
#endif
    (void)block; (void)core; (void)mode;
    if (cmd == 0x80D0) {
        if (iopAddr != NULL && spuAddr < SPU_SIZE && size <= SPU_SIZE - spuAddr) {
            if (sStream != NULL) { SDL_LockAudioStream(sStream); }
            memcpy(&sSpu[spuAddr], iopAddr, size);
            if (sStream != NULL) { SDL_UnlockAudioStream(sStream); }
        }
        return 0;
    }
    return cmd == 0x80F0 ? 1 : 0;
}

/* sceSifCallRpc to SOUNDS.IRX (the only server the game calls this way): one command, answered at once. */
int sceSifCallRpc(void *client, int fno, int mode, void *send, int sendSize, void *recv, int recvSize, void *cb, void *arg) {
    const int32_t *w = send;
    int ready = stream_ready(), i;

    (void)client; (void)mode; (void)sendSize; (void)cb; (void)arg;
    if (recv != NULL && recvSize >= 4) {
        memset(recv, 0, 4); /* the result word */
    }
    if (sStream != NULL) { SDL_LockAudioStream(sStream); }
    switch (fno) {
    case 0x0: /* INIT */
    case 0x2: /* RESET */
        for (i = 0; i < VOICES; i++) { sVoices[i].on = 0; }
        break;
    case 0x3: { /* SET_BANK: mask, where the samples are, the header table, the sequence table */
        int slot = slot_of(w[0]);
        if (slot >= 0) {
            sBanks[slot].set = 1;
            sBanks[slot].spu = (uint32_t)w[1];
            sBanks[slot].hd = (const uint8_t *)Port_Ptr((uint32_t)w[2]);
            sBanks[slot].sq = (const uint8_t *)Port_Ptr((uint32_t)w[3]);
            sBanks[slot].paused = 0;
            if (sBanks[slot].volume == 0.0f) { sBanks[slot].volume = 1.0f; }
            voice_own_bank(slot);
        }
        break;
    }
    case 0x4: /* FREE_BANK */
        for (i = 0; i < 8; i++) {
            if (w[0] & (1 << i)) {
                sBanks[i].set = 0;
            }
        }
        for (i = 0; i < VOICES; i++) {
            if (w[0] & (1 << sVoices[i].bank)) { sVoices[i].on = 0; }
        }
        break;
    case 0x5: sMono = w[0] != 0; break;
    case 0x6: /* SET_PAUSE: mask, on */
        for (i = 0; i < 8; i++) {
            if (w[0] & (1 << i)) { sBanks[i].paused = w[1] != 0; }
        }
        break;
    case 0x7: /* SET_VOLUME: mask, 0..0x7F */
        for (i = 0; i < 8; i++) {
            if (w[0] & (1 << i)) { sBanks[i].volume = (float)w[1] / 127.0f; }
        }
        break;
    case 0xA: stop(w[0], -1, -1); break; /* STOP_BANK */
    case 0xD: { /* QUEUE: count, then 12-byte commands { type, loop, u16 handle, bank, id, volume, pan, s32 pitch } */
        const uint8_t *q = send;
        uint32_t count = le32(q);
        for (i = 0; ready && i < (int)count && i < 32; i++) {
            const uint8_t *c = q + 4 + i * 12;
            if (c[0] == 0) {
                play(c[4], c[5], c[6], c[7], (int32_t)le32(c + 8), (int)le16(c + 2),c[1]);
            } else if (c[0] == 1) {
                stop(c[4], c[5], -1);
            } else if (c[0] == 2) {
                stop(0, -1, (int)le16(c + 2));
            }
        }
        break;
    }
    default: break; /* TICK, FIGHTERS and the commands the game never sends */
    }
    if (sStream != NULL) { SDL_UnlockAudioStream(sStream); }
    return 0;
}

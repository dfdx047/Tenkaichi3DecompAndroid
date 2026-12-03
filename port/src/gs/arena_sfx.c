/* The sounds of the stage select (src/menu/port_stagesel.c), made here: no file, nothing of the disc.
   kind: 0 the screen coming in, 1 the VS landing, 2 the cursor, 3 a new arena opening, 4 the music screen,
   5 its cursor, 6 a song chosen, 7 the fight confirmed, 8 back. */
#include <math.h>
#include <stdint.h>
#include <stdlib.h>
#include <SDL3/SDL.h>

extern SDL_AudioDeviceID Port_AudioDevice(void); /* snd_adx.c */
extern int Port_Setting(const char *name, int def);

#define RATE 32000
#define KINDS 9
#define VOICES 5

static int16_t *sWave[KINDS];
static int sLen[KINDS];
static SDL_AudioStream *sVoice[VOICES];
static Uint64 sLast[KINDS];
static int sNext;
static uint32_t sSeed = 0x1234567u;

static float noise(void) {
    sSeed ^= sSeed << 13;
    sSeed ^= sSeed >> 17;
    sSeed ^= sSeed << 5;
    return (float)(int32_t)sSeed / 2147483648.0f;
}

/* a tone gliding from f0 to f1, starting at `at`, dying away */
static void tone(float *b, int n, float at, float dur, float f0, float f1, float gain, float square) {
    int i, a = (int)(at * RATE), m = (int)(dur * RATE);
    float ph = 0.0f;

    for (i = 0; i < m && a + i < n; i++) {
        float u = (float)i / (float)m, env = (i < 96 ? (float)i / 96.0f : 1.0f) * (1.0f - u) * (1.0f - u), s;

        ph += 6.2831853f * (f0 + (f1 - f0) * u) / (float)RATE;
        s = sinf(ph);
        s = s * (1.0f - square) + (s > 0.0f ? 0.6f : -0.6f) * square;
        b[a + i] += s * env * gain;
    }
}

/* filtered noise: a whoosh (the filter opening from c0 to c1), swelling and falling */
static void hiss(float *b, int n, float at, float dur, float c0, float c1, float gain, int swell) {
    int i, a = (int)(at * RATE), m = (int)(dur * RATE);
    float low = 0.0f, low2 = 0.0f;

    for (i = 0; i < m && a + i < n; i++) {
        float u = (float)i / (float)m, c = c0 + (c1 - c0) * u;
        float env = swell ? sinf(3.14159265f * u) : (i < 48 ? (float)i / 48.0f : 1.0f) * (1.0f - u) * (1.0f - u) * (1.0f - u);

        low += c * (noise() - low);
        low2 += c * 0.25f * (low - low2);
        b[a + i] += (low - low2) * env * gain;
    }
}

static void make(int kind) {
    static const float kDur[KINDS] = {1.05f, 0.95f, 0.09f, 0.5f, 0.45f, 0.08f, 0.5f, 1.3f, 0.28f};
    int n = (int)(kDur[kind] * RATE), i, k;
    float *b = (float *)SDL_calloc((size_t)n, sizeof(float));

    if (b == NULL) {
        return;
    }
    switch (kind) {
    case 0: /* a rising sweep with the two fighters rushing in */
        hiss(b, n, 0.0f, 1.0f, 0.02f, 0.55f, 0.85f, 1);
        tone(b, n, 0.1f, 0.9f, 90.0f, 520.0f, 0.16f, 0.3f);
        break;
    case 1: /* the blow and the lightning */
        tone(b, n, 0.0f, 0.8f, 150.0f, 34.0f, 0.85f, 0.0f);
        hiss(b, n, 0.0f, 0.35f, 0.9f, 0.25f, 0.8f, 0);
        for (k = 0; k < 9; k++) {
            hiss(b, n, 0.05f + 0.07f * (float)k, 0.045f, 0.95f, 0.7f, 0.5f - 0.04f * (float)k, 0);
        }
        tone(b, n, 0.02f, 0.7f, 880.0f, 878.0f, 0.09f, 0.2f);
        break;
    case 2:
        tone(b, n, 0.0f, 0.085f, 1250.0f, 1700.0f, 0.28f, 0.25f);
        break;
    case 3:
        hiss(b, n, 0.0f, 0.48f, 0.05f, 0.4f, 0.55f, 1);
        tone(b, n, 0.04f, 0.4f, 260.0f, 620.0f, 0.07f, 0.0f);
        break;
    case 4:
        tone(b, n, 0.0f, 0.22f, 523.0f, 523.0f, 0.2f, 0.15f);
        tone(b, n, 0.09f, 0.22f, 659.0f, 659.0f, 0.2f, 0.15f);
        tone(b, n, 0.18f, 0.26f, 988.0f, 988.0f, 0.22f, 0.15f);
        break;
    case 5:
        tone(b, n, 0.0f, 0.075f, 780.0f, 760.0f, 0.26f, 0.35f);
        break;
    case 6:
        tone(b, n, 0.0f, 0.45f, 784.0f, 784.0f, 0.2f, 0.1f);
        tone(b, n, 0.07f, 0.42f, 1175.0f, 1175.0f, 0.17f, 0.1f);
        tone(b, n, 0.14f, 0.35f, 1568.0f, 1568.0f, 0.13f, 0.0f);
        break;
    case 7: /* the fight: a blow, then a chord climbing */
        tone(b, n, 0.0f, 0.9f, 130.0f, 30.0f, 0.75f, 0.0f);
        hiss(b, n, 0.0f, 0.3f, 0.9f, 0.3f, 0.65f, 0);
        tone(b, n, 0.15f, 1.1f, 392.0f, 392.0f, 0.15f, 0.35f);
        tone(b, n, 0.24f, 1.0f, 523.0f, 523.0f, 0.15f, 0.35f);
        tone(b, n, 0.33f, 0.95f, 784.0f, 784.0f, 0.15f, 0.35f);
        hiss(b, n, 0.15f, 1.0f, 0.1f, 0.6f, 0.3f, 1);
        break;
    default:
        tone(b, n, 0.0f, 0.27f, 620.0f, 240.0f, 0.3f, 0.2f);
        break;
    }
    sWave[kind] = (int16_t *)SDL_malloc((size_t)n * 2 * sizeof(int16_t));
    if (sWave[kind] != NULL) {
        for (i = 0; i < n; i++) {
            float s = b[i] > 1.0f ? 1.0f : b[i] < -1.0f ? -1.0f : b[i];

            sWave[kind][i * 2] = sWave[kind][i * 2 + 1] = (int16_t)(s * 15000.0f);
        }
        sLen[kind] = n * 2 * (int)sizeof(int16_t);
    }
    SDL_free(b);
}

void Port_ArenaSfx(int kind) {
    SDL_AudioDeviceID dev;
    SDL_AudioSpec spec;
    Uint64 now;
    int v;

    if ((unsigned)kind >= KINDS || !Port_Setting("arena_sfx", 1) || (dev = Port_AudioDevice()) == 0) {
        return;
    }
    now = SDL_GetTicks();
    if (sLast[kind] != 0 && now - sLast[kind] < (kind <= 1 || kind == 7 ? 900u : 55u)) {
        return; /* (online a frame can be run again) */
    }
    sLast[kind] = now;
    if (sWave[kind] == NULL) {
        make(kind);
    }
    if (sWave[kind] == NULL) {
        return;
    }
    v = sNext;
    sNext = (sNext + 1) % VOICES;
    if (sVoice[v] == NULL) {
        spec.format = SDL_AUDIO_S16;
        spec.channels = 2;
        spec.freq = RATE;
        sVoice[v] = SDL_CreateAudioStream(&spec, NULL);
        if (sVoice[v] != NULL && !SDL_BindAudioStream(dev, sVoice[v])) {
            SDL_DestroyAudioStream(sVoice[v]);
            sVoice[v] = NULL;
        }
    }
    if (sVoice[v] != NULL) {
        SDL_ClearAudioStream(sVoice[v]);
        SDL_PutAudioStreamData(sVoice[v], sWave[kind], sLen[kind]);
        SDL_FlushAudioStream(sVoice[v]);
    }
}

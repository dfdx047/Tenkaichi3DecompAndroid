/* Voice slots: charge, then four cues each for Blast 2 (1), Blast 2 (2) and Ultimate. */
#define WARRIOR_VOICE_SLOTS 13
#define WARRIOR_VOICE_MAX_BYTES (6 * 1024 * 1024)
#define WARRIOR_RECORD_RATE 24000
#define WARRIOR_RECORD_BYTES (WARRIOR_RECORD_RATE * 2 * 15)

extern int PortMa_VoiceValid(const char *path);
extern void Voice_PlayLocal(int player, const char *path, int vol, int pan);
extern void Voice_Stop(int player);

static char sWarriorVoiceDir[16][640];
static SDL_AudioStream *sWarriorRecording;
static uint8_t sWarriorRecordBuffer[WARRIOR_RECORD_BYTES];
static int sWarriorRecordBytes;

static int warrior_voice_dir(int mod, char *path, size_t capacity) {
    if (mod < 0 || mod >= sModCount || !sMod[mod].warrior) return 0;
    snprintf(path, capacity, "%s/voices", sMod[mod].dir);
    return 1;
}

static void warrior_voice_path(const char *dir, int slot, const char *extension, char *out, size_t capacity) {
    snprintf(out, capacity, "%s/slot_%d.%s", dir, slot, extension);
}

static int warrior_voice_status(const char *dir, int slot, char *path, size_t capacity) {
    static const char *const formats[] = {"bin", "wav", "mp3", "flac", "ogg"};
    struct stat info;
    int i;

    if (!dir[0] || slot < 0 || slot >= WARRIOR_VOICE_SLOTS) return 0;
    warrior_voice_path(dir, slot, "mute", path, capacity);
    if (stat(path, &info) == 0 && S_ISREG(info.st_mode)) return 2;
    for (i = 0; i < (int)(sizeof(formats) / sizeof(formats[0])); ++i) {
        warrior_voice_path(dir, slot, formats[i], path, capacity);
        if (stat(path, &info) == 0 && S_ISREG(info.st_mode) && info.st_size > 0 &&
            info.st_size <= WARRIOR_VOICE_MAX_BYTES) return 1;
    }
    /* Fallback to Creation Studio studio_voice.txt mapping in parent mod directory */
    {
        char parent[640], sidecar[720], line[256];
        const char *slash = strrchr(dir, '/');
        const char *wantKey = (slot == 0) ? "wav_blast1" : (slot >= 1 && slot <= 8) ? "wav_blast2" : "wav_ultimate";
        FILE *fp;
        if (slash != NULL && (size_t)(slash - dir) < sizeof(parent)) {
            memcpy(parent, dir, (size_t)(slash - dir));
            parent[slash - dir] = '\0';
            snprintf(sidecar, sizeof(sidecar), "%s/studio_voice.txt", parent);
            if ((fp = fopen(sidecar, "r")) != NULL) {
                int found = 0;
                while (fgets(line, sizeof(line), fp) != NULL) {
                    char *eq = strchr(line, '=');
                    if (!eq) continue;
                    *eq = '\0';
                    if (strcmp(line, wantKey) == 0) {
                        char *val = eq + 1;
                        val[strcspn(val, "\r\n")] = '\0';
                        if (val[0] != '\0') {
                            if (val[0] == '/') snprintf(path, capacity, "%s", val);
                            else snprintf(path, capacity, "%s/%s", parent, val);
                            if (stat(path, &info) == 0 && S_ISREG(info.st_mode) && info.st_size > 0 &&
                                info.st_size <= WARRIOR_VOICE_MAX_BYTES) {
                                found = 1;
                            }
                        }
                        break;
                    }
                }
                fclose(fp);
                if (found) return 1;
            }
        }
    }
    return 0;
}

static int warrior_voice_volume(const char *dir, int slot) {
    char path[720];
    FILE *fp;
    int level = 100;

    warrior_voice_path(dir, slot, "volume", path, sizeof(path));
    if ((fp = fopen(path, "r")) != NULL) {
        if (fscanf(fp, "%d", &level) != 1 || level < 10 || level > 150) level = 100;
        fclose(fp);
    }
    return level;
}

static int warrior_voice_swap(const char *staged, const char *path) {
#ifdef _WIN32
    return MoveFileExA(staged, path, MOVEFILE_REPLACE_EXISTING) != 0;
#else
    return rename(staged, path) == 0;
#endif
}

int Port_WarriorVoiceStatus(int mod, int slot) {
    char dir[640], path[720];
    return warrior_voice_dir(mod, dir, sizeof(dir)) ? warrior_voice_status(dir, slot, path, sizeof(path)) : 0;
}

int Port_WarriorVoiceVolume(int mod, int slot, int delta) {
    char dir[640], path[720], staged[750];
    FILE *fp;
    int level;

    if (slot < 0 || slot >= WARRIOR_VOICE_SLOTS || !warrior_voice_dir(mod, dir, sizeof(dir))) return 100;
    level = warrior_voice_volume(dir, slot);
    if (delta == 0 || make_dir(dir) < 0) return level;
    level += delta;
    level = level < 10 ? 10 : level > 150 ? 150 : level;
    warrior_voice_path(dir, slot, "volume", path, sizeof(path));
    snprintf(staged, sizeof(staged), "%s.part", path);
    if ((fp = fopen(staged, "w")) != NULL) {
        int ok = fprintf(fp, "%d\n", level) > 0;
        if (fclose(fp) == 0 && ok && warrior_voice_swap(staged, path)) return level;
        remove(staged);
    }
    return warrior_voice_volume(dir, slot);
}

int Port_WarriorVoiceSetMode(int mod, int slot, int mode) {
    static const char *const clear[] = {"bin", "wav", "mp3", "flac", "volume", "mute"};
    char dir[640], path[720];
    size_t i;
    FILE *fp;

    if (slot < 0 || slot >= WARRIOR_VOICE_SLOTS || !warrior_voice_dir(mod, dir, sizeof(dir))) return 0;
    if (mode == 2) {
        if (make_dir(dir) < 0) return 0;
        warrior_voice_path(dir, slot, "mute", path, sizeof(path));
        fp = fopen(path, "wb");
        return fp && fclose(fp) == 0;
    }
    for (i = 0; i < sizeof(clear) / sizeof(clear[0]); ++i) {
        warrior_voice_path(dir, slot, clear[i], path, sizeof(path));
        if (remove(path) != 0 && errno != ENOENT) return 0;
    }
    return 1;
}

static int warrior_voice_install(const char *dir, int slot, const char *staged) {
    char path[720];
    if (!PortMa_VoiceValid(staged)) return 0;
    warrior_voice_path(dir, slot, "bin", path, sizeof(path));
    if (!warrior_voice_swap(staged, path)) return 0;
    warrior_voice_path(dir, slot, "mute", path, sizeof(path));
    return remove(path) == 0 || errno == ENOENT;
}

int Port_WarriorVoiceImport(int mod, int slot, uint32_t sourceAddr) {
    const char *source = (const char *)Port_Ptr(sourceAddr);
    char dir[640], staged[720];
    SDL_IOStream *input;
    FILE *output;
    Sint64 size;
    int ok = 0;

    if (!source || slot < 0 || slot >= WARRIOR_VOICE_SLOTS ||
        !warrior_voice_dir(mod, dir, sizeof(dir)) || make_dir(dir) < 0) return 0;
    input = SDL_IOFromFile(source, "rb");
    if (!input) return 0;
    size = SDL_GetIOSize(input);
    warrior_voice_path(dir, slot, "part", staged, sizeof(staged));
    if (size > 0 && size <= WARRIOR_VOICE_MAX_BYTES && (output = fopen(staged, "wb")) != NULL) {
        uint8_t data[8192];

        ok = 1;
        while (ok && size > 0) {
            size_t n = size < (Sint64)sizeof(data) ? (size_t)size : sizeof(data);
            ok = SDL_ReadIO(input, data, n) == n && fwrite(data, 1, n, output) == n;
            size -= n;
        }
        if (fclose(output) != 0) ok = 0;
        if (ok) ok = warrior_voice_install(dir, slot, staged);
        if (!ok) remove(staged);
    }
    SDL_CloseIO(input);
    return ok;
}

void Port_WarriorVoicePreview(int mod, int slot) {
    char dir[640], path[720];
    Voice_Stop(0);
    if (warrior_voice_dir(mod, dir, sizeof(dir)) && warrior_voice_status(dir, slot, path, sizeof(path)) == 1) {
        Voice_PlayLocal(0, path, 96 * warrior_voice_volume(dir, slot) / 100, 0);
    }
}

/* Returns zero to let the supplied fighter's original line play. */
int Port_WarriorVoiceActive(int player, int slot) {
    char path[720];
    if (player < 0 || player >= 16) return 0;
    return warrior_voice_status(sWarriorVoiceDir[player], slot, path, sizeof(path));
}

int Port_WarriorVoiceApply(int player, int slot, int volume, int pan) {
    extern int gPortResim;
    char path[720];
    const char *dir;
    int status;
    if (player < 0 || player >= 16) return 0;
    dir = sWarriorVoiceDir[player];
    status = warrior_voice_status(dir, slot, path, sizeof(path));
    if (status == 1 && !gPortResim) Voice_PlayLocal(player, path, volume * warrior_voice_volume(dir, slot) / 100, pan);
    return status;
}

int Port_WarriorVoiceRecordStart(void) {
    SDL_AudioSpec wanted = {SDL_AUDIO_S16LE, 1, WARRIOR_RECORD_RATE};
    if (sWarriorRecording) return 0;
    sWarriorRecordBytes = 0;
    sWarriorRecording = SDL_OpenAudioDeviceStream(SDL_AUDIO_DEVICE_DEFAULT_RECORDING, &wanted, NULL, NULL);
    if (!sWarriorRecording) return 0;
    if (SDL_ResumeAudioStreamDevice(sWarriorRecording)) return 1;
    SDL_DestroyAudioStream(sWarriorRecording);
    sWarriorRecording = NULL;
    return 0;
}

int Port_WarriorVoiceRecordTick(void) {
    if (!sWarriorRecording) return 0;
    while (sWarriorRecordBytes < WARRIOR_RECORD_BYTES) {
        int max = WARRIOR_RECORD_BYTES - sWarriorRecordBytes;
        int n = SDL_GetAudioStreamData(sWarriorRecording, sWarriorRecordBuffer + sWarriorRecordBytes, max);
        if (n <= 0) break;
        sWarriorRecordBytes += n;
    }
    return sWarriorRecordBytes == WARRIOR_RECORD_BYTES;
}

int Port_WarriorVoiceRecordStop(int mod, int slot) {
    uint8_t header[44] = { 'R','I','F','F', 0,0,0,0, 'W','A','V','E', 'f','m','t',' ', 16,0,0,0,
                           1,0, 1,0, 0,0,0,0, 0,0,0,0, 2,0, 16,0, 'd','a','t','a', 0,0,0,0 };
    char dir[640], staged[720];
    FILE *out;
    int ok, bytes;

    if (!sWarriorRecording) return 0;
    SDL_PauseAudioStreamDevice(sWarriorRecording);
    SDL_FlushAudioStream(sWarriorRecording);
    Port_WarriorVoiceRecordTick();
    SDL_DestroyAudioStream(sWarriorRecording);
    sWarriorRecording = NULL;
    bytes = sWarriorRecordBytes & ~1;
    sWarriorRecordBytes = 0;
    if (bytes < WARRIOR_RECORD_RATE / 5 || slot < 0 || slot >= WARRIOR_VOICE_SLOTS ||
        !warrior_voice_dir(mod, dir, sizeof(dir)) || make_dir(dir) < 0) return 0;
    wp_put32(header + 4, (uint32_t)bytes + 36);
    wp_put32(header + 24, WARRIOR_RECORD_RATE);
    wp_put32(header + 28, WARRIOR_RECORD_RATE * 2);
    wp_put32(header + 40, (uint32_t)bytes);
    warrior_voice_path(dir, slot, "part", staged, sizeof(staged));
    if (!(out = fopen(staged, "wb"))) return 0;
    ok = fwrite(header, 1, sizeof(header), out) == sizeof(header) &&
         fwrite(sWarriorRecordBuffer, 1, (size_t)bytes, out) == (size_t)bytes;
    if (fclose(out) != 0) ok = 0;
    if (ok) ok = warrior_voice_install(dir, slot, staged);
    if (!ok) remove(staged);
    return ok;
}

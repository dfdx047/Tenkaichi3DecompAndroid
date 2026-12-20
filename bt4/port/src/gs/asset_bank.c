/* Read immutable entries from the indexed bank beside the loose data folders.
 * Only the shared index and file handle are locked. Each caller owns its buffer.
 */
#include "port_asset_bank.h"
#include "update_sign.h"
#include <SDL3/SDL.h>
#include "../../third_party/miniz/miniz.h"
#include <ctype.h>
#include <limits.h>
#include <stdlib.h>
#include <string.h>

#if defined(_WIN32)
#define WIN32_LEAN_AND_MEAN
#include <windows.h>
#include <io.h>
#define bank_seek _fseeki64
#define bank_tell _ftelli64
#else
#include <sys/file.h>
#include <sys/statvfs.h>
#define bank_seek fseeko
#define bank_tell ftello
#endif

static const char *const groups[] = {"pzs4us0", "pzs4us1", "pzs4us2", "pzs4us3", "pzs3us1"};
enum { GROUP_COUNT = sizeof(groups)/sizeof(*groups), HASH_SIZE = 262144 };

typedef struct {
    uint32_t key, size;
    uint64_t offset;
    uint32_t stored, crc;
} BankEntry;

static struct {
    char path[2048];
    FILE *file;
    BankEntry *entries;
    uint32_t count;
    uint64_t next;
} cache;
/* This lock can span disk I/O. Sleep blocked readers instead of burning a
   CPU core while the bank index or an asset is being read. */
#ifdef _WIN32
static SRWLOCK bankLock = SRWLOCK_INIT;
static void bank_lock(void) { AcquireSRWLockExclusive(&bankLock); }
static void bank_unlock(void) { ReleaseSRWLockExclusive(&bankLock); }
#else
#include <pthread.h>
static pthread_mutex_t bankLock = PTHREAD_MUTEX_INITIALIZER;
static void bank_lock(void) { pthread_mutex_lock(&bankLock); }
static void bank_unlock(void) { pthread_mutex_unlock(&bankLock); }
#endif

static uint32_t u32(const uint8_t *p) {
    return (uint32_t)p[0] | (uint32_t)p[1] << 8 | (uint32_t)p[2] << 16 | (uint32_t)p[3] << 24;
}

static int locate(const char *path, char *bank, size_t capacity, uint32_t *key) {
    const char *file = path + strlen(path), *dir, *prefix;
    uint32_t index = 0;
    unsigned group;
    int digits = 0;

    while (file > path && file[-1] != '/' && file[-1] != '\\') --file;
    if (file == path) return 0;
    dir = file - 1;
    while (dir > path && dir[-1] != '/' && dir[-1] != '\\') --dir;
    if (file - 1 - dir != 7) return 0;
    for (group = 0; group < GROUP_COUNT; group++) {
        if (!memcmp(dir, groups[group], 7)) break;
    }
    if (group == GROUP_COUNT) return 0;
    prefix = file;
    while (isdigit((unsigned char)*file) && digits < 6) {
        index = index * 10 + (unsigned)(*file++ - '0');
        digits++;
    }
    if (file == prefix || strcmp(file, ".bin") || index >= (1u << 24)) return 0;
    if (snprintf(bank, capacity, "%.*sassets.b4p", (int)(dir - path), path) >= (int)capacity) return 0;
    *key = (group << 24) | index;
    return 1;
}

static int load_index(const char *path) {
    enum { BATCH = 128, ROW = 24 };
    uint8_t header[16], rows[BATCH][ROW];
    int64_t length;
    uint64_t indexOffset;
    uint32_t count, i;
    BankEntry *entries = NULL;
    FILE *file;

    if (!strcmp(path, cache.path)) return cache.file != NULL;
    file = fopen(path, "rb");
    if (!file) return 0;
    if (bank_seek(file, 0, SEEK_END) || (length = bank_tell(file)) < 16 || bank_seek(file, 0, SEEK_SET) ||
        fread(header, 1, sizeof(header), file) != sizeof(header) || memcmp(header, "BT4BANK1", 8)) goto bad;
    count = u32(header + 8);
    if (!count || count > 400000 || 16 + (uint64_t)count * ROW > (uint64_t)length) goto bad;
    indexOffset = (uint64_t)length - (uint64_t)count * ROW;
    entries = calloc(count, sizeof(*entries));
    if (!entries || bank_seek(file, indexOffset, SEEK_SET)) goto bad;
    for (i = 0; i < count; i++) {
        BankEntry *e = &entries[i];
        const uint8_t *row = rows[i % BATCH];
        if (i % BATCH == 0) {
            size_t n = count - i < BATCH ? count - i : BATCH;
            if (fread(rows, ROW, n, file) != n) goto bad;
        }
        e->key = u32(row);
        e->size = u32(row + 4);
        e->offset = (uint64_t)u32(row + 8) | (uint64_t)u32(row + 12) << 32;
        e->stored = u32(row + 16);
        e->crc = u32(row + 20);
        if ((i && e->key <= entries[i-1].key) || e->size > 64u * 1024u * 1024u ||
            e->stored > e->size || (!e->stored && e->size) || e->offset < 16 ||
            e->offset > indexOffset || e->stored > indexOffset - e->offset) goto bad;
    }
    if (cache.file) fclose(cache.file);
    free(cache.entries);
    snprintf(cache.path, sizeof(cache.path), "%s", path);
    cache.file = file;
    cache.entries = entries;
    cache.count = count;
    cache.next = UINT64_MAX;
    return 1;
bad:
    free(entries);
    fclose(file);
    return 0;
}

static const BankEntry *lookup(const char *path) {
    uint32_t key, first = 0, last;
    char bank[2048];

    if (!locate(path, bank, sizeof(bank), &key) || !load_index(bank)) return NULL;
    last = cache.count;
    while (first < last) {
        uint32_t i = first + (last - first) / 2;
        if (cache.entries[i].key < key) first = i + 1;
        else last = i;
    }
    return first < cache.count && cache.entries[first].key == key ? &cache.entries[first] : NULL;
}

long Port_BankSize(const char *path) {
    const BankEntry *entry;
    long size;
    bank_lock();
    entry = lookup(path);
    size = entry ? (long)entry->size : -1;
    bank_unlock();
    return size;
}

static uint8_t *decode_entry(const BankEntry *entry, uint8_t *stored) {
    const BankEntry data = *entry;
    uint8_t *out;
    out = stored;
    if (data.stored < data.size) {
        mz_ulong decoded = data.size;
        out = malloc((size_t)data.size + 16);
        if (!out || mz_uncompress(out, &decoded, stored, data.stored) != MZ_OK || decoded != data.size) {
            free(out);
            out = NULL;
        }
        free(stored);
    }
    if (out && mz_crc32(0, out, data.size) != data.crc) {
        free(out);
        out = NULL;
    }
    return out;
}

uint8_t *Port_BankLoad(const char *path, long *size) {
    const BankEntry *entry;
    BankEntry data;
    uint8_t *stored = NULL, *out;
    *size = -1;
    bank_lock();
    entry = lookup(path);
    if (entry) {
        data = *entry;
        stored = malloc((size_t)data.stored + 16);
        if (stored) {
            if ((cache.next != data.offset && bank_seek(cache.file, data.offset, SEEK_SET)) ||
                fread(stored, 1, data.stored, cache.file) != data.stored) {
                cache.next = UINT64_MAX;
                free(stored);
                stored = NULL;
            } else {
                cache.next = data.offset + data.stored;
            }
        }
    }
    bank_unlock();
    if (!stored) return NULL;

    out = decode_entry(&data, stored);
    if (out) *size = data.size;
    return out;
}

/* For the few legacy APIs that require a real FILE rather than a buffer. */
FILE *Port_BankFopen(const char *path, const char *mode) {
    FILE *file = fopen(path, mode);
    uint8_t *data;
    long size;

    if (file || strcmp(mode, "rb")) return file;
    data = Port_BankLoad(path, &size);
    if (!data) return NULL;
    file = tmpfile();
    if (file && (fwrite(data, 1, (size_t)size, file) != (size_t)size || fseek(file, 0, SEEK_SET))) {
        fclose(file);
        file = NULL;
    }
    free(data);
    return file;
}


typedef struct {
    BankEntry entry;
    char *path;
} BankInput;

typedef struct {
    BankInput *files;
    uint32_t count, capacity, group;
    int error;
} BankScan;

static SDL_EnumerationResult scan_entry(void *userdata, const char *dirname, const char *filename) {
    BankScan *scan = userdata;
    unsigned number;
    char ext[8], ignored;
    char path[2048], bank[2048];
    SDL_PathInfo info;
    uint32_t key;
    BankInput *file;

    if (sscanf(filename, "%6u%7s%c", &number, ext, &ignored) != 2 || strcmp(ext, ".bin"))
        return SDL_ENUM_CONTINUE;
    if (snprintf(path, sizeof(path), "%s%s", dirname, filename) >= sizeof(path) ||
        !locate(path, bank, sizeof(bank), &key) || (key >> 24) != scan->group ||
        !SDL_GetPathInfo(path, &info) || info.type != SDL_PATHTYPE_FILE ||
        info.size > 64u * 1024u * 1024u || scan->count >= 400000) {
        scan->error = 1;
        return SDL_ENUM_FAILURE;
    }
    if (scan->count == scan->capacity) {
        uint32_t capacity = scan->capacity ? scan->capacity * 2 : 4096;
        BankInput *files = realloc(scan->files, capacity * sizeof(*files));
        if (!files) {
            scan->error = 1;
            return SDL_ENUM_FAILURE;
        }
        scan->files = files;
        scan->capacity = capacity;
    }
    file = &scan->files[scan->count];
    memset(file, 0, sizeof(*file));
    file->entry.key = key;
    file->entry.size = (uint32_t)info.size;
    file->path = SDL_strdup(path);
    if (!file->path) {
        scan->error = 1;
        return SDL_ENUM_FAILURE;
    }
    scan->count++;
    return SDL_ENUM_CONTINUE;
}

static int compare_inputs(const void *a, const void *b) {
    const BankInput *left = a, *right = b;
    return left->entry.key < right->entry.key ? -1 : left->entry.key != right->entry.key;
}

static void put32(uint8_t *p, uint32_t value) {
    p[0] = (uint8_t)value;
    p[1] = (uint8_t)(value >> 8);
    p[2] = (uint8_t)(value >> 16);
    p[3] = (uint8_t)(value >> 24);
}

static uint32_t bank_hash(const char *digest) {
    uint32_t value = 2166136261u;
    unsigned i;
    for (i = 0; i < 16; i++) value = (value ^ (uint8_t)digest[i]) * 16777619u;
    return value & (HASH_SIZE - 1);
}

typedef struct {
    uint32_t index;
    char digest[65];
} BankHash;

static int write_bank(FILE *out, BankScan *scan) {
    uint8_t header[16] = "BT4BANK1";
    BankHash *hash = calloc(HASH_SIZE, sizeof(*hash));
    uint64_t offset = sizeof(header);
    uint32_t i;
    int ok = 0;

    if (!hash) return 0;
    put32(header + 8, scan->count);
    if (fwrite(header, 1, sizeof(header), out) != sizeof(header)) goto done;
    for (i = 0; i < scan->count; i++) {
        BankInput *record = scan->files + i;
        BankEntry *entry = &record->entry;
        size_t size;
        uint8_t *input = SDL_LoadFile(record->path, &size);
        char digest[65];
        uint32_t slot, probes;
        if (!input || size != entry->size) {
            SDL_free(input);
            goto done;
        }
        UpdSha256_Hex(input, size, digest);
        slot = bank_hash(digest);
        for (probes = 0; probes < HASH_SIZE && hash[slot].index && strcmp(hash[slot].digest, digest); probes++)
            slot = (slot + 1) & (HASH_SIZE - 1);
        if (probes == HASH_SIZE) {
            SDL_free(input);
            goto done;
        }
        if (hash[slot].index) {
            uint32_t key = entry->key;
            *entry = scan->files[hash[slot].index - 1].entry;
            entry->key = key;
        } else {
            mz_ulong bytes = mz_compressBound(size);
            uint8_t *compressed = size ? malloc(bytes) : NULL;
            const uint8_t *data = input;
            entry->offset = offset;
            entry->stored = (uint32_t)size;
            entry->crc = (uint32_t)mz_crc32(0, input, size);
            if (compressed && mz_compress2(compressed, &bytes, input, size, 7) == MZ_OK && bytes < size) {
                entry->stored = (uint32_t)bytes;
                data = compressed;
            }
            if (fwrite(data, 1, entry->stored, out) != entry->stored) {
                free(compressed);
                SDL_free(input);
                goto done;
            }
            free(compressed);
            offset += entry->stored;
            hash[slot].index = i + 1;
            memcpy(hash[slot].digest, digest, sizeof(digest));
        }
        SDL_free(input);
    }
    for (i = 0; i < scan->count; i++) {
        const BankEntry *e = &scan->files[i].entry;
        uint8_t row[24];
        put32(row, e->key);
        put32(row + 4, e->size);
        put32(row + 8, (uint32_t)e->offset);
        put32(row + 12, (uint32_t)(e->offset >> 32));
        put32(row + 16, e->stored);
        put32(row + 20, e->crc);
        if (fwrite(row, 1, sizeof(row), out) != sizeof(row)) goto done;
    }
    ok = !fflush(out);
done:
    free(hash);
    return ok;
}

/* Compare against the exact source bytes before removing a loose file. A
 * missing, changed, or locked file can stay loose and keeps taking precedence.
 */
static int packed_matches(const BankInput *file) {
    long size;
    size_t originalSize;
    uint8_t *packed = Port_BankLoad(file->path, &size);
    uint8_t *original;
    int same;
    if (!packed) return 0;
    original = SDL_LoadFile(file->path, &originalSize);
    same = original && originalSize == (size_t)size && !memcmp(original, packed, originalSize);
    SDL_free(original);
    free(packed);
    return same;
}

static int verify_output(const char *temporary, const BankScan *scan) {
    FILE *file = fopen(temporary, "rb");
    uint32_t i;
    if (!file) return 0;
    for (i = 0; i < scan->count; i++) {
        const BankInput *input = &scan->files[i];
        const BankEntry *entry = &input->entry;
        size_t size = 0;
        uint8_t *packed = malloc((size_t)entry->stored + 16);
        uint8_t *copy = NULL, *source = NULL;
        if (packed && !bank_seek(file, entry->offset, SEEK_SET) &&
            fread(packed, 1, entry->stored, file) == entry->stored) {
            copy = decode_entry(entry, packed);
            packed = NULL;
            source = SDL_LoadFile(input->path, &size);
        }
        int same = copy && source && size == entry->size && !memcmp(copy, source, size);
        SDL_free(source);
        free(packed);
        free(copy);
        if (!same) break;
    }
    fclose(file);
    return i == scan->count;
}

static int lock_migration(FILE *file) {
#ifdef _WIN32
    OVERLAPPED range = {0};
    return LockFileEx((HANDLE)_get_osfhandle(_fileno(file)), LOCKFILE_EXCLUSIVE_LOCK | LOCKFILE_FAIL_IMMEDIATELY,
                      0, 1, 0, &range) != 0;
#else
    return flock(fileno(file), LOCK_EX | LOCK_NB) == 0;
#endif
}

static int has_space(const char *root, uint64_t estimate) {
#ifdef _WIN32
    ULARGE_INTEGER freeBytes;
    WCHAR *wide = (WCHAR *)SDL_iconv_string("UTF-16LE", "UTF-8", root, strlen(root) + 1);
    int ok = wide && GetDiskFreeSpaceExW(wide, &freeBytes, NULL, NULL) && freeBytes.QuadPart >= estimate;
    SDL_free(wide);
    return ok;
#else
    struct statvfs volume;
    return !statvfs(root, &volume) && (uint64_t)volume.f_bavail * volume.f_frsize >= estimate;
#endif
}

int Port_BankMigrate(const char *root) {
    char bank[2048], temporary[2048], path[2048];
    BankScan scan = {0};
    SDL_PathInfo info;
    FILE *out, *lock = NULL;
    uint32_t i;
    uint64_t unpacked = 0;
    int result = 0, owned = 0;

    if (!root || !*root || snprintf(bank, sizeof(bank), "%s/assets.b4p", root) >= sizeof(bank))
        return -1;
    if (!SDL_GetPathInfo(root, &info) || info.type != SDL_PATHTYPE_DIRECTORY) return 0;
    if (snprintf(temporary, sizeof(temporary), "%s/assets.b4p.partial", root) >= sizeof(temporary))
        return -1;
    for (scan.group = 0; scan.group < GROUP_COUNT; scan.group++) {
        if (snprintf(path, sizeof(path), "%s/%s", root, groups[scan.group]) >= sizeof(path))
            goto error;
        if (!SDL_GetPathInfo(path, &info)) continue;
        if (info.type != SDL_PATHTYPE_DIRECTORY || !SDL_EnumerateDirectory(path, scan_entry, &scan) || scan.error)
            goto error;
    }
    if (!scan.count) goto done;
    if (snprintf(path, sizeof(path), "%s/.asset-migration.lock", root) >= sizeof(path)) goto error;
    lock = fopen(path, "a+b");
    if (!lock || !lock_migration(lock)) goto error;
    qsort(scan.files, scan.count, sizeof(*scan.files), compare_inputs);
    for (i = 1; i < scan.count; i++) {
        if (scan.files[i-1].entry.key == scan.files[i].entry.key) goto error;
    }
    if (!SDL_GetPathInfo(bank, &info)) {
        for (i = 0; i < scan.count; i++) unpacked += scan.files[i].entry.size;
        if (!has_space(root, unpacked + 256u * 1024u * 1024u)) goto error;
        if (SDL_GetPathInfo(temporary, &info) && (info.type != SDL_PATHTYPE_FILE || !SDL_RemovePath(temporary))) goto error;
        out = fopen(temporary, "wbx");
        if (!out) goto error;
        owned = 1;
        int good = write_bank(out, &scan);
        if (fclose(out) || !good || !verify_output(temporary, &scan)) goto error;
        if (SDL_GetPathInfo(bank, &info) || !SDL_RenamePath(temporary, bank)) goto error;
        owned = 0;
    }
    /* Verify the entire snapshot first, then compare each candidate again at
     * cleanup time. A malformed bank cannot leave a half-cleaned installation. */
    for (i = 0; i < scan.count; i++) {
        if (!packed_matches(&scan.files[i])) goto error;
    }
    for (i = 0; i < scan.count; i++) {
        if (packed_matches(&scan.files[i]) && SDL_RemovePath(scan.files[i].path)) result++;
    }
    for (i = 0; i < GROUP_COUNT; i++) {
        snprintf(path, sizeof(path), "%s/%s", root, groups[i]);
        SDL_RemovePath(path); /* only succeeds if there are no unrelated files */
    }
    goto done;
error:
    result = -1;
done:
    if (owned) SDL_RemovePath(temporary);
    if (lock) fclose(lock);
    for (i = 0; i < scan.count; i++) SDL_free(scan.files[i].path);
    free(scan.files);
    return result;
}

static int migration_thread(void *userdata) {
    char *root = userdata;
    int migrated = Port_BankMigrate(root);
    if (migrated != 0)
        fprintf(stderr, "BT4 asset migration: %s (%d files removed)\n",
                migrated > 0 ? "verified" : "loose files retained", migrated > 0 ? migrated : 0);
    SDL_free(root);
    return 0;
}

void Port_BankStartMigration(const char *root) {
    char *saved = SDL_strdup(root);
    SDL_Thread *thread;
    if (!saved) return;
    thread = SDL_CreateThread(migration_thread, "BT4 asset migration", saved);
    if (thread) SDL_DetachThread(thread);
    else SDL_free(saved);
}

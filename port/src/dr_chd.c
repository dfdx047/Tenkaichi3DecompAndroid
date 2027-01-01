// SPDX-License-Identifier: AGPL-3.0-or-later
// Copyright (c) 2026 DFD (dfdx047)
// Additional terms under AGPLv3 Section 7(b) apply to DFD (dfdx047) contributions; see NOTICE.

/*
 * Thread-safe random-access .CHD reader for DragonRage (BT2, BT3, BT4, BTBR & Android Launcher).
 * Uses libchdr over a pread()-backed core_file so Android SAF / MediaStore file descriptors
 * (/proc/self/fd/<n>) and regular paths work without extracting gigabytes to storage.
 */
#include "dr_chd.h"

#include <ctype.h>
#include <errno.h>
#include <fcntl.h>
#include <pthread.h>
#include <stdlib.h>
#include <string.h>
#include <sys/stat.h>
#include <unistd.h>

#include <libchdr/chd.h>
#include <libchdr/cdrom.h>

#define DR_CHD_CACHE_SLOTS 32
#define DR_ISO_SECTOR 2048u

typedef struct {
    int fd;
    uint64_t pos;
    uint64_t size;
} DrFdState;

typedef struct {
    uint32_t hunk;
    uint64_t stamp;
    uint8_t *data;
    int valid;
} DrHunkSlot;

struct DrChd {
    chd_file *chd;
    core_file cf;
    DrFdState fs;
    uint32_t hunk_bytes;
    uint32_t unit_bytes;
    uint32_t units_per_hunk;
    uint32_t total_hunks;
    uint64_t logical_size;
    int is_cd_mode;          /* 1 if unit_bytes >= 2352 (CD raw sector); 0 for DVD 2048-byte units */
    uint32_t sector_data_off;/* byte offset of 2048-byte user data inside each raw CD frame */
    pthread_mutex_t lock;
    uint64_t clock;
    DrHunkSlot cache[DR_CHD_CACHE_SLOTS];
};

static uint64_t fd_fsize(core_file *cf) {
    DrFdState *st = (DrFdState *)cf->argp;
    return st ? st->size : (uint64_t)-1;
}

static size_t fd_fread(void *buf, size_t sz, size_t nmemb, core_file *cf) {
    DrFdState *st = (DrFdState *)cf->argp;
    if (!st || st->fd < 0 || sz == 0 || nmemb == 0) return 0;
    uint64_t total = (uint64_t)sz * (uint64_t)nmemb;
    if (st->pos >= st->size) return 0;
    if (total > st->size - st->pos) total = st->size - st->pos;
    uint8_t *dst = (uint8_t *)buf;
    uint64_t done = 0;
    while (done < total) {
        ssize_t r = pread(st->fd, dst + done, (size_t)(total - done), (off_t)(st->pos + done));
        if (r < 0) {
            if (errno == EINTR) continue;
            break;
        }
        if (r == 0) break;
        done += (uint64_t)r;
    }
    st->pos += done;
    return (size_t)(done / sz);
}

static int fd_fclose(core_file *cf) {
    DrFdState *st = (DrFdState *)cf->argp;
    if (st && st->fd >= 0) {
        close(st->fd);
        st->fd = -1;
    }
    return 0;
}

static int fd_fseek(core_file *cf, int64_t off, int whence) {
    DrFdState *st = (DrFdState *)cf->argp;
    if (!st) return -1;
    int64_t np = (int64_t)st->pos;
    if (whence == SEEK_SET) np = off;
    else if (whence == SEEK_CUR) np = (int64_t)st->pos + off;
    else if (whence == SEEK_END) np = (int64_t)st->size + off;
    else return -1;
    if (np < 0) return -1;
    st->pos = (uint64_t)np;
    return 0;
}

int dr_chd_is_magic(const uint8_t head[8]) {
    return head != NULL && memcmp(head, "MComprHD", 8) == 0;
}

int dr_chd_probe_fd(int fd) {
    uint8_t head[8];
    if (fd < 0) return 0;
    ssize_t r = pread(fd, head, 8, 0);
    return (r == 8 && dr_chd_is_magic(head)) ? 1 : 0;
}

int dr_chd_probe_path(const char *path) {
    if (!path || !path[0]) return 0;
    int fd = open(path, O_RDONLY);
    if (fd < 0) return 0;
    int ok = dr_chd_probe_fd(fd);
    close(fd);
    return ok;
}

static DrChd *open_internal(int own_fd) {
    struct stat sb;
    if (own_fd < 0 || fstat(own_fd, &sb) != 0 || sb.st_size < 64) {
        if (own_fd >= 0) close(own_fd);
        return NULL;
    }
    if (!dr_chd_probe_fd(own_fd)) {
        close(own_fd);
        return NULL;
    }

    DrChd *c = (DrChd *)calloc(1, sizeof(DrChd));
    if (!c) {
        close(own_fd);
        return NULL;
    }
    c->fs.fd = own_fd;
    c->fs.pos = 0;
    c->fs.size = (uint64_t)sb.st_size;

    c->cf.argp = &c->fs;
    c->cf.fsize = fd_fsize;
    c->cf.fread = fd_fread;
    c->cf.fclose = fd_fclose;
    c->cf.fseek = fd_fseek;

    chd_error err = chd_open_core_file(&c->cf, CHD_OPEN_READ, NULL, &c->chd);
    if (err != CHDERR_NONE || !c->chd) {
        if (c->fs.fd >= 0) close(c->fs.fd);
        free(c);
        return NULL;
    }

    const chd_header *hdr = chd_get_header(c->chd);
    if (!hdr || hdr->hunkbytes == 0 || hdr->totalhunks == 0) {
        chd_close(c->chd);
        free(c);
        return NULL;
    }

    c->hunk_bytes = hdr->hunkbytes;
    c->unit_bytes = hdr->unitbytes ? hdr->unitbytes : DR_ISO_SECTOR;
    c->total_hunks = hdr->totalhunks;

    if (c->unit_bytes == 2448u || c->unit_bytes == 2352u) {
        /* CD-ROM CHD (raw 2352-byte frames + optional 96-byte subcode): detect Mode 1 vs Mode 2 Form 1 */
        c->is_cd_mode = 1;
        c->units_per_hunk = c->hunk_bytes / c->unit_bytes;
        if (c->units_per_hunk == 0) c->units_per_hunk = 1;
        uint64_t total_sectors = hdr->logicalbytes / c->unit_bytes;
        c->logical_size = total_sectors * (uint64_t)DR_ISO_SECTOR;
        c->sector_data_off = 16u; /* Mode 1 default; refined below by probing PVD at LBA 16 */
    } else {
        /* Standard PS2 DVD CHD (unitbytes == 2048, hunkbytes == 2048 or 16384 or 32768) */
        c->is_cd_mode = 0;
        c->units_per_hunk = c->hunk_bytes / DR_ISO_SECTOR;
        if (c->units_per_hunk == 0) c->units_per_hunk = 1;
        c->logical_size = hdr->logicalbytes ? hdr->logicalbytes : (uint64_t)hdr->totalhunks * (uint64_t)hdr->hunkbytes;
        c->sector_data_off = 0u;
    }

    pthread_mutex_init(&c->lock, NULL);

    /* For 2352/2448-byte unit CHDs (both CD-ROM MODE1_RAW/MODE2_RAW and createcd-wrapped DVD ISO MODE1),
       probe sector 16 to detect data offset: 0 (MODE1 2048-byte data at start), 16 (MODE1_RAW), or 24 (MODE2 XA). */
    if (c->is_cd_mode && c->logical_size >= 17u * DR_ISO_SECTOR) {
        static const uint32_t kOffsets[3] = { 0u, 16u, 24u };
        uint8_t pvd[8];
        int matched = 0;
        for (int oi = 0; oi < 3; oi++) {
            c->sector_data_off = kOffsets[oi];
            if (dr_chd_read(c, 16u * DR_ISO_SECTOR, pvd, 6) == 6 &&
                pvd[0] == 1 && memcmp(pvd + 1, "CD001", 5) == 0) {
                matched = 1;
                break;
            }
        }
        if (!matched) {
            c->sector_data_off = 0u;
        }
    }

    return c;
}

DrChd *dr_chd_open_fd(int fd) {
    if (fd < 0) return NULL;
    int dupfd = dup(fd);
    if (dupfd < 0) return NULL;
    return open_internal(dupfd);
}

DrChd *dr_chd_open_path(const char *path) {
    if (!path || !path[0]) return NULL;
    int fd = open(path, O_RDONLY);
    if (fd < 0) return NULL;
    return open_internal(fd);
}

uint64_t dr_chd_logical_size(const DrChd *c) {
    return c ? c->logical_size : 0;
}

uint32_t dr_chd_hunk_bytes(const DrChd *c) {
    return c ? c->hunk_bytes : 0;
}

static const uint8_t *get_hunk_locked(DrChd *c, uint32_t hunk_idx) {
    if (hunk_idx >= c->total_hunks) return NULL;
    int victim = 0;
    uint64_t oldest = UINT64_MAX;
    for (int i = 0; i < DR_CHD_CACHE_SLOTS; i++) {
        if (c->cache[i].valid && c->cache[i].hunk == hunk_idx) {
            c->cache[i].stamp = ++c->clock;
            return c->cache[i].data;
        }
        if (!c->cache[i].valid) {
            victim = i;
            oldest = 0;
        } else if (c->cache[i].stamp < oldest) {
            oldest = c->cache[i].stamp;
            victim = i;
        }
    }
    if (!c->cache[victim].data) {
        c->cache[victim].data = (uint8_t *)malloc(c->hunk_bytes);
        if (!c->cache[victim].data) return NULL;
    }
    chd_error err = chd_read(c->chd, hunk_idx, c->cache[victim].data);
    if (err != CHDERR_NONE) {
        c->cache[victim].valid = 0;
        return NULL;
    }
    c->cache[victim].hunk = hunk_idx;
    c->cache[victim].stamp = ++c->clock;
    c->cache[victim].valid = 1;
    return c->cache[victim].data;
}

int64_t dr_chd_read(DrChd *c, uint64_t offset, void *out, size_t size) {
    if (!c || !out) return -1;
    if (size == 0) return 0;
    if (offset >= c->logical_size) return 0;
    if ((uint64_t)size > c->logical_size - offset) {
        size = (size_t)(c->logical_size - offset);
    }

    uint8_t *dst = (uint8_t *)out;
    size_t done = 0;

    pthread_mutex_lock(&c->lock);
    if (!c->is_cd_mode) {
        while (done < size) {
            uint64_t cur = offset + done;
            uint32_t hidx = (uint32_t)(cur / c->hunk_bytes);
            uint32_t hoff = (uint32_t)(cur % c->hunk_bytes);
            size_t take = c->hunk_bytes - hoff;
            if (take > size - done) take = size - done;
            const uint8_t *hdata = get_hunk_locked(c, hidx);
            if (!hdata) {
                pthread_mutex_unlock(&c->lock);
                return done > 0 ? (int64_t)done : -1;
            }
            memcpy(dst + done, hdata + hoff, take);
            done += take;
        }
    } else {
        while (done < size) {
            uint64_t cur = offset + done;
            uint64_t lba = cur / DR_ISO_SECTOR;
            uint32_t soff = (uint32_t)(cur % DR_ISO_SECTOR);
            size_t take = DR_ISO_SECTOR - soff;
            if (take > size - done) take = size - done;
            uint32_t hidx = (uint32_t)(lba / c->units_per_hunk);
            uint32_t uin  = (uint32_t)(lba % c->units_per_hunk);
            const uint8_t *hdata = get_hunk_locked(c, hidx);
            if (!hdata) {
                pthread_mutex_unlock(&c->lock);
                return done > 0 ? (int64_t)done : -1;
            }
            const uint8_t *sector = hdata + (size_t)uin * c->unit_bytes + c->sector_data_off;
            memcpy(dst + done, sector + soff, take);
            done += take;
        }
    }
    pthread_mutex_unlock(&c->lock);
    return (int64_t)done;
}

static uint32_t rd32le(const uint8_t *p) {
    return (uint32_t)p[0] | ((uint32_t)p[1] << 8) | ((uint32_t)p[2] << 16) | ((uint32_t)p[3] << 24);
}

static int iso_name_eq(const char *a, size_t alen, const char *b, size_t blen) {
    while (alen > 0 && a[alen - 1] == ';') alen--;
    for (size_t i = 0; i < alen; i++) {
        if (a[i] == ';') { alen = i; break; }
    }
    if (alen > 0 && a[alen - 1] == '.') alen--;
    if (alen != blen) return 0;
    for (size_t i = 0; i < alen; i++) {
        if (toupper((unsigned char)a[i]) != toupper((unsigned char)b[i])) return 0;
    }
    return 1;
}

int dr_chd_iso_find(DrChd *c, const char *iso_path, uint64_t *off_out, uint64_t *size_out) {
    if (!c || !iso_path || !iso_path[0]) return 0;
    uint8_t pvd[DR_ISO_SECTOR];
    if (dr_chd_read(c, 16u * DR_ISO_SECTOR, pvd, DR_ISO_SECTOR) != (int64_t)DR_ISO_SECTOR) return 0;
    if (pvd[0] != 1 || memcmp(pvd + 1, "CD001", 5) != 0) return 0;

    uint32_t dir_lba = rd32le(pvd + 156 + 2);
    uint32_t dir_len = rd32le(pvd + 156 + 10);

    const char *p = iso_path;
    while (*p == '/' || *p == '\\') p++;

    for (int depth = 0; depth < 8 && *p; depth++) {
        const char *sep = p;
        while (*sep && *sep != '/' && *sep != '\\') sep++;
        size_t seg_len = (size_t)(sep - p);
        int want_dir = (*sep == '/' || *sep == '\\');
        if (dir_len == 0 || dir_len > 4u * 1024u * 1024u) return 0;

        uint8_t *buf = (uint8_t *)malloc(dir_len);
        if (!buf) return 0;
        if (dr_chd_read(c, (uint64_t)dir_lba * DR_ISO_SECTOR, buf, dir_len) != (int64_t)dir_len) {
            free(buf);
            return 0;
        }

        int found = 0;
        uint32_t next_lba = 0, next_len = 0;
        uint64_t f_off = 0, f_sz = 0;
        uint32_t pos = 0;
        while (pos + 34 <= dir_len) {
            uint8_t rlen = buf[pos];
            if (rlen == 0) {
                pos = ((pos / DR_ISO_SECTOR) + 1u) * DR_ISO_SECTOR;
                continue;
            }
            if (pos + rlen > dir_len) break;
            uint32_t ext = rd32le(buf + pos + 2);
            uint32_t len = rd32le(buf + pos + 10);
            uint8_t flags = buf[pos + 25];
            uint8_t nlen = buf[pos + 32];
            if (pos + 33u + nlen <= dir_len && !(nlen == 1 && (buf[pos + 33] == 0 || buf[pos + 33] == 1))) {
                if (iso_name_eq((const char *)(buf + pos + 33), nlen, p, seg_len)) {
                    int is_dir = (flags & 2) != 0;
                    if (want_dir == is_dir) {
                        if (!found) {
                            f_off = (uint64_t)ext * DR_ISO_SECTOR;
                            f_sz = (uint64_t)len;
                            next_lba = ext;
                            next_len = len;
                            found = 1;
                        } else if (!want_dir) {
                            f_sz += (uint64_t)len; /* multi-extent file */
                        }
                    }
                }
            }
            pos += rlen;
        }
        free(buf);
        if (!found) return 0;
        if (!want_dir) {
            if (off_out) *off_out = f_off;
            if (size_out) *size_out = f_sz;
            return 1;
        }
        dir_lba = next_lba;
        dir_len = next_len;
        p = sep;
        while (*p == '/' || *p == '\\') p++;
    }
    return 0;
}

void dr_chd_close(DrChd *c) {
    if (!c) return;
    if (c->chd) {
        chd_close(c->chd);
        c->chd = NULL;
    }
    if (c->fs.fd >= 0) {
        close(c->fs.fd);
        c->fs.fd = -1;
    }
    for (int i = 0; i < DR_CHD_CACHE_SLOTS; i++) {
        free(c->cache[i].data);
        c->cache[i].data = NULL;
    }
    pthread_mutex_destroy(&c->lock);
    free(c);
}

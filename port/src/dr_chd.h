// SPDX-License-Identifier: AGPL-3.0-or-later
// Copyright (c) 2026 DFD (dfdx047)
// Additional terms under AGPLv3 Section 7(b) apply to DFD (dfdx047) contributions; see NOTICE.

#ifndef DR_CHD_H
#define DR_CHD_H

#include <stddef.h>
#include <stdint.h>

#ifdef __cplusplus
extern "C" {
#endif

typedef struct DrChd DrChd;

/* Returns 1 if the first 8 bytes match the MAME CHD magic ("MComprHD"). */
int dr_chd_is_magic(const uint8_t head[8]);

/* Returns 1 if the file at path starts with the CHD magic. */
int dr_chd_probe_path(const char *path);

/* Returns 1 if the open file descriptor starts with the CHD magic (uses pread at offset 0). */
int dr_chd_probe_fd(int fd);

/* Open a CHD image from a file path. Returns NULL on failure. */
DrChd *dr_chd_open_path(const char *path);

/* Open a CHD image from an open file descriptor (dups fd internally; caller may close its fd). */
DrChd *dr_chd_open_fd(int fd);

/* Logical uncompressed ISO size in bytes (2048 bytes per sector). */
uint64_t dr_chd_logical_size(const DrChd *c);

/* Underlying CHD hunk size in bytes. */
uint32_t dr_chd_hunk_bytes(const DrChd *c);

/* Random-access read of logical ISO bytes at byte offset `offset`.
 * Returns number of bytes read, or -1 on error. */
int64_t dr_chd_read(DrChd *c, uint64_t offset, void *out, size_t size);

/* Lookup a file path (e.g. "SLUS_216.78", "DATA/PZS3US1.AFS") inside the ISO9660 filesystem
 * stored within the CHD image. Returns 1 if found and fills *off_out / *size_out. */
int dr_chd_iso_find(DrChd *c, const char *iso_path, uint64_t *off_out, uint64_t *size_out);

/* Close and release all resources (including hunk cache and dup'd fd). */
void dr_chd_close(DrChd *c);

#ifdef __cplusplus
}
#endif

#endif /* DR_CHD_H */

// SPDX-License-Identifier: AGPL-3.0-or-later
// Copyright (c) 2026 DFD (dfdx047)
// Additional terms under AGPLv3 Section 7(b) apply to DFD (dfdx047) contributions; see NOTICE.

/*
 * JNI bridge for libchdr random-access .CHD disc reading in Android Kotlin (IsoImage / IsoVerifier / Installers).
 */
#include <jni.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/stat.h>
#include <unistd.h>
#include <errno.h>
#include "dr_chd.h"
#include "7z.h"
#include "7zAlloc.h"
#include "7zBuf.h"
#include "7zCrc.h"
#include "7zFile.h"
#include "7zVersion.h"

JNIEXPORT jlong JNICALL
Java_com_dfdx047_dragonrage_data_ChdNative_nativeOpenFd(JNIEnv *env, jclass cls, jint fd) {
    (void)env;
    (void)cls;
    DrChd *c = dr_chd_open_fd((int)fd);
    return (jlong)(uintptr_t)c;
}

JNIEXPORT jlong JNICALL
Java_com_dfdx047_dragonrage_data_ChdNative_nativeLogicalSize(JNIEnv *env, jclass cls, jlong handle) {
    (void)env;
    (void)cls;
    DrChd *c = (DrChd *)(uintptr_t)handle;
    return (jlong)dr_chd_logical_size(c);
}

JNIEXPORT jint JNICALL
Java_com_dfdx047_dragonrage_data_ChdNative_nativeRead(JNIEnv *env, jclass cls, jlong handle,
                                                    jlong offset, jbyteArray outArr,
                                                    jint dstOff, jint len) {
    (void)cls;
    DrChd *c = (DrChd *)(uintptr_t)handle;
    if (!c || !outArr || dstOff < 0 || len < 0) return -1;
    if (len == 0) return 0;
    jsize arrLen = (*env)->GetArrayLength(env, outArr);
    if (dstOff + len > arrLen) return -1;
    jbyte *buf = (*env)->GetByteArrayElements(env, outArr, NULL);
    if (!buf) return -1;
    int64_t got = dr_chd_read(c, (uint64_t)offset, buf + dstOff, (size_t)len);
    (*env)->ReleaseByteArrayElements(env, outArr, buf, 0);
    return (jint)got;
}

JNIEXPORT void JNICALL
Java_com_dfdx047_dragonrage_data_ChdNative_nativeClose(JNIEnv *env, jclass cls, jlong handle) {
    (void)env;
    (void)cls;
    DrChd *c = (DrChd *)(uintptr_t)handle;
    if (c) dr_chd_close(c);
}

/* ---- Native .7z archive extraction (LZMA, LZMA2, BCJ, Delta, Copy via 7-Zip C SDK) ---- */
static void dr_mkdirs(const char *path) {
    char tmp[1024];
    size_t len = strlen(path);
    if (len == 0 || len >= sizeof(tmp)) return;
    memcpy(tmp, path, len + 1);
    for (char *p = tmp + 1; *p; p++) {
        if (*p == '/') {
            *p = '\0';
            mkdir(tmp, 0755);
            *p = '/';
        }
    }
    mkdir(tmp, 0755);
}

/* Exact path-component traversal check: rejects ".." as an isolated segment between '/' or '\',
   while allowing legitimate filenames containing "..." (e.g. "Goku...mod.pak"). */
static int dr_has_dotdot_component(const char *rel) {
    const char *p = rel;
    while (*p != '\0') {
        while (*p == '/' || *p == '\\') p++;
        if (*p == '\0') break;
        const char *seg = p;
        while (*p != '\0' && *p != '/' && *p != '\\') p++;
        if ((p - seg) == 2 && seg[0] == '.' && seg[1] == '.') {
            return 1;
        }
    }
    return 0;
}

static int dr_utf16_to_utf8(const UInt16 *src, size_t slen, char *dst, size_t dcap) {
    size_t j = 0;
    for (size_t i = 0; i < slen && src[i] != 0; i++) {
        uint32_t c = src[i];
        if (c == '\\') c = '/';
        if (c < 0x80) {
            if (j + 1 >= dcap) break;
            dst[j++] = (char)c;
        } else if (c < 0x800) {
            if (j + 2 >= dcap) break;
            dst[j++] = (char)(0xC0 | (c >> 6));
            dst[j++] = (char)(0x80 | (c & 0x3F));
        } else {
            if (j + 3 >= dcap) break;
            dst[j++] = (char)(0xE0 | (c >> 12));
            dst[j++] = (char)(0x80 | ((c >> 6) & 0x3F));
            dst[j++] = (char)(0x80 | (c & 0x3F));
        }
    }
    dst[j] = '\0';
    return (int)j;
}

JNIEXPORT jint JNICALL
Java_com_dfdx047_dragonrage_data_ChdNative_nativeExtract7z(JNIEnv *env, jclass cls,
                                                         jstring jSrcPath, jstring jDstDir) {
    (void)cls;
    if (!jSrcPath || !jDstDir) return -1;
    const char *srcPath = (*env)->GetStringUTFChars(env, jSrcPath, NULL);
    const char *dstDir = (*env)->GetStringUTFChars(env, jDstDir, NULL);
    if (!srcPath || !dstDir) {
        if (srcPath) (*env)->ReleaseStringUTFChars(env, jSrcPath, srcPath);
        if (dstDir) (*env)->ReleaseStringUTFChars(env, jDstDir, dstDir);
        return -1;
    }

    static int sCrcInit = 0;
    if (!sCrcInit) {
        CrcGenerateTable();
        sCrcInit = 1;
    }

    CFileInStream archiveStream;
    CLookToRead2 lookStream;
    CSzArEx db;
    ISzAlloc allocImp = { SzAlloc, SzFree };
    ISzAlloc allocTempImp = { SzAllocTemp, SzFreeTemp };
    int extracted = 0;
    int rc = 0;

    if (InFile_Open(&archiveStream.file, srcPath) != 0) {
        rc = -2;
        goto done_strings;
    }
    FileInStream_CreateVTable(&archiveStream);
    LookToRead2_CreateVTable(&lookStream, False);
    lookStream.buf = (Byte *)ISzAlloc_Alloc(&allocImp, 1 << 18);
    if (!lookStream.buf) {
        File_Close(&archiveStream.file);
        rc = -3;
        goto done_strings;
    }
    lookStream.bufSize = 1 << 18;
    lookStream.realStream = &archiveStream.vt;
    LookToRead2_INIT(&lookStream);

    SzArEx_Init(&db);
    SRes res = SzArEx_Open(&db, &lookStream.vt, &allocImp, &allocTempImp);
    if (res != SZ_OK) {
        rc = -4;
    } else {
        UInt32 blockIndex = 0xFFFFFFFF;
        Byte *outBuffer = NULL;
        size_t outBufferSize = 0;
        UInt16 *nameBuf = NULL;
        size_t nameCap = 0;

        dr_mkdirs(dstDir);
        for (UInt32 i = 0; i < db.NumFiles; i++) {
            size_t len = SzArEx_GetFileNameUtf16(&db, i, NULL);
            if (len > nameCap) {
                free(nameBuf);
                nameBuf = (UInt16 *)malloc(len * sizeof(UInt16));
                nameCap = nameBuf ? len : 0;
            }
            if (!nameBuf) { rc = -5; break; }
            SzArEx_GetFileNameUtf16(&db, i, nameBuf);

            char rel[768];
            dr_utf16_to_utf8(nameBuf, len, rel, sizeof(rel));
            /* Security: reject absolute paths and isolated ".." directory components (allows "..." in filenames) */
            if (rel[0] == '/' || rel[0] == '\\' || rel[0] == '\0' || dr_has_dotdot_component(rel)) continue;

            char full[1024];
            snprintf(full, sizeof(full), "%s/%s", dstDir, rel);
            if (SzArEx_IsDir(&db, i)) {
                dr_mkdirs(full);
                continue;
            }
            char *slash = strrchr(full, '/');
            if (slash) {
                *slash = '\0';
                dr_mkdirs(full);
                *slash = '/';
            }
            /* Release large solid-block buffer BEFORE moving to a different 7z folder so peak RAM stays bounded */
            UInt32 nextFolder = db.FileToFolder ? db.FileToFolder[i] : 0xFFFFFFFFu;
            if (outBuffer != NULL && blockIndex != 0xFFFFFFFFu && nextFolder != blockIndex) {
                ISzAlloc_Free(&allocImp, outBuffer);
                outBuffer = NULL;
                outBufferSize = 0;
                blockIndex = 0xFFFFFFFFu;
            }
            size_t offset = 0, outSizeProcessed = 0;
            res = SzArEx_Extract(&db, &lookStream.vt, i, &blockIndex, &outBuffer, &outBufferSize,
                                 &offset, &outSizeProcessed, &allocImp, &allocTempImp);
            if (res != SZ_OK) {
                rc = -6;
                break;
            }
            FILE *fp = fopen(full, "wb");
            if (!fp) {
                rc = (errno == ENOSPC) ? -7 : -8;
                break;
            }
            int writeErr = 0;
            if (outSizeProcessed > 0) {
                size_t written = fwrite(outBuffer + offset, 1, outSizeProcessed, fp);
                if (written != outSizeProcessed) writeErr = errno ? errno : EIO;
            }
            if (fclose(fp) != 0 && !writeErr) {
                writeErr = errno ? errno : EIO;
            }
            if (writeErr) {
                unlink(full);
                rc = (writeErr == ENOSPC) ? -7 : -8;
                break;
            }
            extracted++;
            /* Also eagerly release huge solid buffers (> 24 MB) when the next non-dir file lives in a different folder */
            if (outBuffer != NULL && outBufferSize > 24u * 1024u * 1024u) {
                int usedLater = 0;
                for (UInt32 j = i + 1; j < db.NumFiles; j++) {
                    if (!SzArEx_IsDir(&db, j) && db.FileToFolder && db.FileToFolder[j] == blockIndex) {
                        usedLater = 1;
                        break;
                    }
                }
                if (!usedLater) {
                    ISzAlloc_Free(&allocImp, outBuffer);
                    outBuffer = NULL;
                    outBufferSize = 0;
                    blockIndex = 0xFFFFFFFFu;
                }
            }
        }
        free(nameBuf);
        ISzAlloc_Free(&allocImp, outBuffer);
    }

    SzArEx_Free(&db, &allocImp);
    ISzAlloc_Free(&allocImp, lookStream.buf);
    File_Close(&archiveStream.file);

done_strings:
    (*env)->ReleaseStringUTFChars(env, jSrcPath, srcPath);
    (*env)->ReleaseStringUTFChars(env, jDstDir, dstDir);
    return rc < 0 ? rc : extracted;
}

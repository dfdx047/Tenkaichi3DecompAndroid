/*
 * JNI bridge for libchdr random-access .CHD disc reading in Android Kotlin (IsoImage / IsoVerifier / Installers).
 */
#include <jni.h>
#include <stdint.h>
#include <stdlib.h>
#include "dr_chd.h"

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

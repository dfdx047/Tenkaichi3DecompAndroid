#include "common.h"
#include "sys/bpe.h"
#include "sys/heap.h"

/* Expands byte-pair-encoded data (Philip Gage's "expand"); allocates the output when dst is NULL. Returns the output. */
void *Bpe_Decode(void *src, void *dst, s32 *rawSize) {
    u8 left[256];
    u8 right[256];
    u8 stack[256];
    s32 size;
    s32 packSize;
    u8 *in;
    u8 *out;
    s16 c;
    s16 count;
    s16 i;
    s16 blockSize;
    s32 hi;
    void *buf;

    if (src == NULL) {
        if (rawSize != NULL) {
            *rawSize = 0;
        }
        return dst;
    }
    size = *(s32 *)src;
    src = (s32 *)src + 1;
    packSize = *(s32 *)src;
    src = (s32 *)src + 1;
    if (rawSize != NULL) {
        *rawSize = size;
    }
    if (size <= 0 || size > 64 * 1024 * 1024 || packSize < 0 || packSize > 64 * 1024 * 1024) {
        if (rawSize != NULL) {
            *rawSize = 0;
        }
        return dst;
    }
    if (dst != NULL) {
        buf = dst;
    } else {
        buf = Heap_Alloc(size, 0x20, 0, HEAP_ANY);
#ifdef PORT
        if (buf == NULL) {
            return NULL;
        }
#endif
    }
    out = buf;
    in = src;
    if (size < 0 || packSize < 0 || buf == NULL) {
        return buf;
    }
    {
        u8 *inEnd = (u8 *)src + packSize;
        u8 *outEnd = (u8 *)buf + size;
        while (in < inEnd && out < outEnd) {
            count = *in++;
            for (i = 0; i < 256; i++) {
                left[i] = i;
            }
            c = 0;
            for (;;) {
                if (count > 127) {
                    c += count - 127;
                    count = 0;
                }
                if (c >= 256) {
                    break;
                }
                for (i = 0; i <= count && c < 256; i++, c++) {
                    if (in >= inEnd) {
                        return buf;
                    }
                    left[c] = *in++;
                    if (c != left[c]) {
                        if (in >= inEnd) {
                            return buf;
                        }
                        right[c] = *in++;
                    }
                }
                if (c >= 256) {
                    break;
                }
                if (in >= inEnd) {
                    return buf;
                }
                count = *in++;
            }
            if (in + 2 > inEnd) {
                return buf;
            }
            hi = *in++;
            blockSize = *in++ + (hi << 8);
            i = 0;
            for (;;) {
                if (i != 0) {
                    c = stack[--i];
                } else {
                    if (blockSize-- <= 0 || in >= inEnd) {
                        break;
                    }
                    c = *in++;
                }
                if (c == left[c]) {
                    if (out >= outEnd) {
                        return buf;
                    }
                    *out++ = c;
                } else if (i <= 253) {
                    stack[i++] = right[c];
                    stack[i++] = left[c];
                } else {
                    return buf;
                }
            }
        }
    }
    return buf;
}

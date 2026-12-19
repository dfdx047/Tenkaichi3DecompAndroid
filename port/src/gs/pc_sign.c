/*
 * CrossPlay's key: the requests this game sends to the PC port's matchmaking service (net_match.c, CrossPlay only)
 * are signed as that port's official release signs them (the same three headers and text as net_sign.c), with a
 * key of the PC port's own, not with this game's build key.
 *
 * Where the key comes from: the build's environment, BT3_PC_KEY (port/tools/buildkey.py hands it, scrambled, to this
 * file's compilation and to nothing else). It is in no file of the repository, and the release that must never
 * carry it (a fork, a pull request, the repository's own workflow) is simply built without it: then this file has no
 * key, CrossPlay says it needs the official build, and nothing else changes.
 *
 * This key signs requests to the PC port's service and to nothing else (net_match.c checks the address first):
 * Dragon Net, the Tag Team's and Z Warriors' services keep their own keys.
 */
#include <stdint.h>
#include <string.h>

#include "net_sign.h"

#ifdef BT3_BUILD_KEY_DATA
static const uint8_t kPcData[] = {BT3_BUILD_KEY_DATA};
static volatile uint32_t sPcSeed = BT3_BUILD_KEY_SEED; /* (volatile: the compiler does not work the key out itself) */
#define PC_LEN ((int)sizeof(kPcData))
#else
#define PC_LEN 0
#endif
#define PC_MAX 128

int PcSign_HasKey(void) {
    return PC_LEN > 0;
}

/* The key in the clear, for the length of one signature (the sequence of buildkey.py). Returns its length. */
static int pc_key(uint8_t out[PC_MAX]) {
#ifdef BT3_BUILD_KEY_DATA
    uint32_t x = sPcSeed;
    int i, n = PC_LEN > PC_MAX ? PC_MAX : PC_LEN;
    for (i = 0; i < n; i++) {
        x ^= x << 13;
        x ^= x >> 17;
        x ^= x << 5;
        out[i] = (uint8_t)(kPcData[i] ^ (x >> 11));
    }
    return n;
#else
    (void)out;
    return 0;
#endif
}

int PcSign_Request(const char *method, const char *path, int release, long long when, const char *body, char sig[65]) {
    static const char hexd[] = "0123456789abcdef";
    uint8_t key[PC_MAX], mac[32];
    char text[320];
    int n = pc_key(key), len, i;

    if (n == 0) {
        return 0;
    }
    len = Sign_Canonical(method, path, release, when, body, text, sizeof(text));
    if (len > 0) {
        Sign_Hmac256(key, (size_t)n, (const uint8_t *)text, (size_t)len, mac);
        for (i = 0; i < 32; i++) {
            sig[i * 2] = hexd[mac[i] >> 4];
            sig[i * 2 + 1] = hexd[mac[i] & 15];
        }
        sig[64] = '\0';
    }
    memset(key, 0, sizeof(key));
    memset(mac, 0, sizeof(mac));
    return len > 0;
}

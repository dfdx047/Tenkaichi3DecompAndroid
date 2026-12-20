/* Checks of the automatic update's pieces (port/src/gs/update_sign.c, update_crypto.c): release numbers, SHA-256,
   the Ed25519 check. Build and run: sh port/tests/update/run.sh */
#include <stdio.h>
#include <string.h>
#include "../../src/gs/update_sign.h"

int UpdCrypto_Check(const uint8_t sig[64], const uint8_t pub[32], const uint8_t *msg, size_t size);
static int sFailed, sCount;

static void check(int ok, const char *what) {
    sCount++;
    if (!ok) {
        sFailed++;
        printf("FAILED: %s\n", what);
    }
}

int main(void) {
    static const struct { const char *a, *b; int want; } cmp[] = {
        {"0.1.38.7", "0.1.38.9", -1}, {"0.1.38.9", "0.1.38.10", -1}, {"0.1.38.10", "0.1.39", -1}, {"0.1.38.7", "0.1.39", -1},
        {"0.1.38", "0.1.38.1", -1}, {"0.1.38.9", "v0.1.38.9", 0}, {"0.1.38", "0.1.38.0", 0}, {"0.1.39", "0.1.38.10", 1},
        {"0.2", "0.1.99.99", 1}, {"1.0.0.0", "0.9.9.9", 1}, {"0.1.38.10", "0.1.38.9", 1},
        {"dev", "0.1.38.10", -2}, {"0.1.38.9", "dev", -2}, {"dev", "dev", -2}, {"", "0.1", -2},
        {"0.1.39-rc1", "0.1.38", -2}, {"0.1.38.9.1", "0.1.38.9", -2}, {"0.1..38", "0.1.38", -2}, {"0", "0.1", -2},
        {"0.1.38.", "0.1.38", -2}, {"V0.1.38.9", "0.1.38.8", 1},
        /* 0.1.39 (lobbies replace rooms): its tags are newer than the last 0.1.38 everywhere */
        {"0.1.38.9", "v0.1.39", -1}, {"0.1.38.9", "v0.1.39.1", -1}, {"0.1.38.10", "v0.1.39", -1}, {"0.1.39", "v0.1.39.1", -1},
        {"0.1.39", "v0.1.39", 0}, {"0.1.39.0", "v0.1.39", 0}, {"0.1.39.1", "v0.1.39", 1}, {"0.1.39.1", "0.1.38.9", 1},
        {"0.1.39.10", "v0.1.39.9", 1}, {"0.1.39.1", "v0.1.40", -1},
        /* Published BT4 revisions and the earlier numeric bridge all migrate. */
        {"0.1.39.2-R3", "v0.1.39.2-R5", -1}, {"0.1.39.2-R4", "v0.1.39.2-R5", -1},
        {"0.1.39.3", "v0.1.39.2-R5", -1}, {"0.1.39.2-R5", "v0.1.39.2-R5", 0},
        {"0.1.39.2-R5", "v0.1.39.2-R4", 1}, {"0.1.39.2-R5", "v0.1.40-R1", -1},
        {"0.1.39.2-R6", "v0.1.39.2-R6.1", -1}, {"0.1.39.2-R6.1", "v0.1.39.2-R6", 1},
        {"0.1.39.2-R6.1", "v0.1.39.2-R6.1", 0}, {"0.1.39.2-R6.1", "v0.1.39.2-R6.2", -1},
        {"0.1.39.2-R6.1", "v0.1.39.2-R7", -1}, {"0.1.39.2-R6.0", "v0.1.39.2-R6", 0},
        {"0.1.39.2-R6", "v0.1.39.2-R7", -1}, {"0.1.39.2-R7", "v0.1.39.2-R7", 0},
        {"0.1.39.2-R7", "v0.1.39.2-R7.1", -1}, {"0.1.39.2-R7.1", "v0.1.39.2-R7", 1},
        {"0.1.39.2-R7.1", "v0.1.39.2-R7.1", 0}, {"0.1.39.2-R7.1", "v0.1.39.2-R8", -1},
        {"0.1.39.2-R6.1.1", "v0.1.39.2-R6.2", -2}, {"0.1.39.2-R6.", "v0.1.39.2-R6", -2},
        {"0.1.39.5-R5.4", "v0.1.39.5-R5.5", -1}, {"0.1.39.5-R5.5", "v0.1.39.5-R6", -1},
        {"0.1.39.5-R5.8", "v0.1.39.6", -1}, {"0.1.39.6", "v0.1.39.5-R5.8", 1},
        {"0.1.39.6", "v0.1.39.6", 0}, {"0.1.39.6", "v0.1.39.6-R1", -1},
        {"0.1.39.6", "v0.1.39.6-R1.1", -1}, {"0.1.39.6-R1.1", "v0.1.39.6", 1},
        {"0.1.39.6-R1.1", "v0.1.39.6-R1.3", -1}, {"0.1.39.6-R1.2", "v0.1.39.6-R1.3", -1},
        {"0.1.39.6-R1.5", "v0.1.40.0", -1}, {"0.1.39.6-R3.7", "v0.1.40.0", -1},
    };
    char display[64];
    UpdateVer_Display("v0.1.40.0-R5.1",display,sizeof display);
    check(!strcmp(display,"0.1.40.0 R5 1.0"),"R5 display");
    check(UpdateVer_Compare("0.1.40.0-R4.7","v0.1.40.0-R5.1")==-1,"upgrade R4 6.0 to R5 1.0");
    check(UpdateVer_Compare("0.1.40.0-R5.1","v0.1.40.0-R5.1")==0,"already installed");
    check(UpdateVer_Compare("0.1.40.0-R5.2","v0.1.40.0-R5.1")==1,"no downgrade");
    for (size_t i = 0; i < sizeof(cmp) / sizeof(cmp[0]); i++) {
        char what[96];
        snprintf(what, sizeof(what), "compare %s %s = %d", cmp[i].a, cmp[i].b, cmp[i].want);
        check(UpdateVer_Compare(cmp[i].a, cmp[i].b) == cmp[i].want, what);
    }
    { char shown[80];UpdateVer_Display("v0.1.39.2-R7.1",shown,sizeof(shown));
      check(!strcmp(shown,"0.1.39.2 R7 Hotfix"),"R7 Hotfix release display"); }
    { char shown[80];UpdateVer_Display("v0.1.39.6-R1.1",shown,sizeof(shown));
      check(!strcmp(shown,"0.1.39.6 R1 1.0"),"Previous R1 hotfix display");
      UpdateVer_Display("v0.1.39.6-R1.2",shown,sizeof(shown));
      check(!strcmp(shown,"0.1.39.6 R1 1.1"),"Intermediate R1 hotfix display");
      UpdateVer_Display("v0.1.39.6-R1.3",shown,sizeof(shown));
      check(!strcmp(shown,"0.1.39.6 R1 1.2"),"R1 1.2 public update display"); }
    {
        char shown[80];
        UpdateVer_Display("v0.1.39.6-R1.9", shown, sizeof(shown));
        check(!strcmp(shown, "0.1.39.6 R1 1.7"), "Public release after internal build 8");
        UpdateVer_Display("v0.1.39.6-R1.10", shown, sizeof(shown));
        check(!strcmp(shown, "0.1.39.6 R1 1.8"), "Last release before skipped internal builds");
        UpdateVer_Display("v0.1.39.6-R1.17", shown, sizeof(shown));
        check(!strcmp(shown, "0.1.39.6 R1 1.9"), "Roster balance public release");
        UpdateVer_Display("v0.1.39.6-R1.18", shown, sizeof(shown));
        check(!strcmp(shown, "0.1.39.6 R1 1.10"), "Cell hotfix public release");
        check(UpdateVer_Compare("v0.1.39.6-R1.17", "v0.1.39.6-R1.18") < 0, "Published tags remain ordered");
    }
    /* SHA-256 (FIPS 180-4 examples) */
    {
        char hex[65];
        static char million[1000000];
        UpdSha256_Hex("", 0, hex);
        check(strcmp(hex, "e3b0c44298fc1c149afbf4c8996fb92427ae41e4649b934ca495991b7852b855") == 0, "sha256 empty");
        UpdSha256_Hex("abc", 3, hex);
        check(strcmp(hex, "ba7816bf8f01cfea414140de5dae2223b00361a396177a9cb410ff61f20015ad") == 0, "sha256 abc");
        UpdSha256_Hex("abcdbcdecdefdefgefghfghighijhijkijkljklmklmnlmnomnopnopq", 56, hex);
        check(strcmp(hex, "248d6a61d20638b8e5c026930c3e6039a33ce45964ff2167f6ecedd419db06c1") == 0, "sha256 56 bytes");
        memset(million, 'a', sizeof(million));
        UpdSha256_Hex(million, sizeof(million), hex);
        check(strcmp(hex, "cdc76e5c9914fb9281a1c7e284d73e67f1809a48a497200e046d39ccc7112cd0") == 0, "sha256 a million a");
        {   /* the same in pieces of odd sizes */
            UpdSha256 s;
            uint8_t d[32];
            size_t at = 0, step = 1;
            UpdSha256_Init(&s);
            while (at < sizeof(million)) {
                size_t n = step < sizeof(million) - at ? step : sizeof(million) - at;
                UpdSha256_Add(&s, million + at, n);
                at += n;
                step = step * 3 % 1000 + 1;
            }
            UpdSha256_End(&s, d);
            check(d[0] == 0xcd && d[31] == 0xd0, "sha256 in pieces");
        }
    }
    /* Ed25519: RFC 8032, section 7.1, test 2 (one byte, 0x72) */
    {
        uint8_t pub[32], sig[64], msg = 0x72;
        check(Upd_HexBytes("3d4017c3e843895a92b70aa74d1b7ebc9c982ccf2ec4968cc0cd55f12af4660c", pub, 32), "hex public");
        check(Upd_HexBytes("92a009a9f0d4cab8720e820b5f642540a2b27b5416503f8fb3762223ebdb69da085ac1e43e15996e458f3613d0f11d8c387b2eaeb4302aeeb00d291612bb0c00\n", sig, 64), "hex signature");
        check(UpdCrypto_Check(sig, pub, &msg, 1), "ed25519 RFC 8032 test 2");
        msg = 0x73;
        check(!UpdCrypto_Check(sig, pub, &msg, 1), "ed25519 another message refused");
        msg = 0x72;
        sig[63] ^= 1;
        check(!UpdCrypto_Check(sig, pub, &msg, 1), "ed25519 a changed signature refused");
        sig[63] ^= 1;
        pub[0] ^= 1;
        check(!UpdCrypto_Check(sig, pub, &msg, 1), "ed25519 another key refused");
        check(!Upd_HexBytes("3d40", pub, 32), "hex too short");
        check(!Upd_HexBytes("3d4017c3e843895a92b70aa74d1b7ebc9c982ccf2ec4968cc0cd55f12af4660c0", pub, 32), "hex too long");
    }
    printf("%d of %d checks pass\n", sCount - sFailed, sCount);
    return sFailed != 0;
}

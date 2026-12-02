/*
 * Android no-op voice backend for BT4.
 * Voice chat (voice.cpp) is desktop-only and excluded in bt4/port/tools/android.py;
 * providing typed no-ops here avoids missing-symbol error traps and ensures output
 * structs are zero-initialized if queried.
 */
#ifdef __ANDROID__
#include <string.h>
#include "voice.h"

void PortVoice_Options(PortVoiceOptions *out) {
    if (out != NULL) {
        memset(out, 0, sizeof(*out));
    }
}

void PortVoice_OptionsSet(const PortVoiceOptions *options) {
    (void)options;
}

void PortVoice_State(PortVoiceState *out) {
    if (out != NULL) {
        memset(out, 0, sizeof(*out));
    }
}

void PortVoice_Event(const SDL_Event *event) {
    (void)event;
}

void PortVoice_Session(int mode, const char *endpoint, const char *room, const char *cap, int seat, const char *name) {
    (void)mode; (void)endpoint; (void)room; (void)cap; (void)seat; (void)name;
}

void PortVoice_P2PSession(int mode, const char *descriptor, const PortVoiceRoomMember *members, int count) {
    (void)mode; (void)descriptor; (void)members; (void)count;
}

void PortVoice_Leave(int mode) {
    (void)mode;
}

void PortVoice_Mute(unsigned id, int mute) {
    (void)id; (void)mute;
}

void PortVoice_World(int mode, int listener, int count, const float *positions) {
    (void)mode; (void)listener; (void)count; (void)positions;
}

float PortVoice_ProximityGain(float distance) {
    (void)distance;
    return 0.0f;
}

void PortVoice_DeviceName(int recording, char *out, int size) {
    (void)recording;
    if (out != NULL && size > 0) {
        out[0] = '\0';
    }
}

int PortVoice_NewKey(unsigned char out[32]) {
    if (out != NULL) {
        memset(out, 0, 32);
    }
    return 0;
}

void PortVoice_DuelKey(const unsigned char key[32], int seat, const char *name) {
    (void)key; (void)seat; (void)name;
}

int PortVoice_TestRun(void) {
    return 0;
}

void PortVoice_Shutdown(void) {
}
#endif

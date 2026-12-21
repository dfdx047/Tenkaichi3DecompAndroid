#ifndef PORT_ZW_CRASH_H
#define PORT_ZW_CRASH_H
enum ZwCrashPhase {
    ZW_CRASH_NONE, ZW_CRASH_BUILD, ZW_CRASH_PREVIEW, ZW_CRASH_REPAINT,
    ZW_CRASH_SHADE, ZW_CRASH_TPOSE, ZW_CRASH_SAVE, ZW_CRASH_PAINT_COLOUR
};
void Port_CrashWarrior(unsigned phase, int fighter, int detail);
#endif

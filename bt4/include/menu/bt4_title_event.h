#ifndef MENU_BT4_TITLE_EVENT_H
#define MENU_BT4_TITLE_EVENT_H

/* Host streams outside the disc's AFS partitions. */
enum {
    BT4_TITLE_OST = -1000,
    BT4_TITLE_GREETING = -1001,
    BT4_TITLE_CONFIRM = -1002,
    BT4_TITLE_ART = -1003,
    BT4_TITLE_BEERUS = -1004,
    BT4_TITLE_VEGETA = -1005,
    BT4_TITLE_FRIEZA = -1006,
    BT4_TITLE_GOKU = -1007,
};

#ifdef PORT
int Port_TitleEventPath(int asset, int japanese, char *path, int size);
int Port_TitleEventLogo(const void *flash);
#endif

#endif

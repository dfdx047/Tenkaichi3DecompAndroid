#ifndef PORT_ASSET_BANK_H
#define PORT_ASSET_BANK_H

#include <stdio.h>
#include <stdint.h>

/* A bank path is addressed with the same logical path as its loose file. */
long Port_BankSize(const char *path);
uint8_t *Port_BankLoad(const char *path, long *size);
FILE *Port_BankFopen(const char *path, const char *mode);

int Port_BankMigrate(const char *root);
void Port_BankStartMigration(const char *root);

#endif

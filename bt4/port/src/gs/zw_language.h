#ifndef GS_ZW_LANGUAGE_H
#define GS_ZW_LANGUAGE_H
#include <stdint.h>
void PortZw_LanguageBegin(int active);
int PortZw_Language(void);
int PortZw_LanguageActive(void);
void PortZw_LanguageChoose(int language);
const char *PortZw_Translate(const char *text);
const char *PortZw_Localize(const char *text);
void PortZw_TranslateCopy(const char *text, char *out, int size);
int PortZw_Format(char *out, uint32_t capacity, const char *format, ...);
void PortZw_CopyUi16(const char *text, uint16_t *out, int capacity);
#endif

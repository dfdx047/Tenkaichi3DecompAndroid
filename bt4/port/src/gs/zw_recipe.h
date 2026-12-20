#ifndef ZW_RECIPE_H
#define ZW_RECIPE_H
#include <stdint.h>
#include <stddef.h>
#include "../../include/zw_limits.h"

/* Recipes, never executable code or original model/PAK files. The engine's
   shared roster uses metadata slots. Bound parsing before allocating. */
enum { ZWR_VERSION=1, ZWR_MAX_BYTES=PORT_ZW_RECIPE_BYTES, ZWR_MAX_WARRIORS=PORT_ZW_ROSTER_LIMIT,
       ZWR_MAX_FILES=2048, ZWR_MAX_TEXT=64*1024, ZWR_NAME=64, ZWR_PATH=64 };
#define ZWR_MAGIC 0x3252575au /* ZWR2 */
typedef int (*ZwRecipeVisit)(void *context, unsigned warrior, const char *name,
                            int enabled, const char *path, const uint8_t *bytes, uint32_t size);
/* The complete object is validated before any callback may write a cache file. */
int ZwRecipe_Read(const uint8_t *bytes,size_t size,ZwRecipeVisit visit,void *context,char *why,size_t whySize);
int ZwRecipe_Path(const char *path);
int ZwRecipe_Asset(int kind,const uint8_t *bytes,uint32_t size);
int ZwRecipe_Text(const uint8_t *bytes,uint32_t size,char *why,size_t whySize);
uint32_t ZwRecipe_Get(const uint8_t *p);
void ZwRecipe_Put(uint8_t *p,uint32_t v);
#endif

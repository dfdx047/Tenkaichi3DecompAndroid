#ifndef ZW_WORKSHOP_CLOUD_H
#define ZW_WORKSHOP_CLOUD_H

#include <stdint.h>

#ifdef __cplusplus
extern "C" {
#endif

enum ZwCloudJob { ZW_CLOUD_LIST = 1, ZW_CLOUD_RECIPE, ZW_CLOUD_COVER, ZW_CLOUD_PUBLISH, ZW_CLOUD_REMOVE, ZW_CLOUD_REPORT,
                  ZW_CLOUD_FAVORITE, ZW_CLOUD_INSTALL };
enum { ZW_CLOUD_RECIPE_MAX = 32768, ZW_CLOUD_COVER_SIZE = 64 * 64 * 4,
       ZW_CLOUD_COVER_WIDTH = 192, ZW_CLOUD_COVER_HEIGHT = 96,
       ZW_CLOUD_COVER_V2_SIZE = ZW_CLOUD_COVER_SIZE + ZW_CLOUD_COVER_WIDTH * ZW_CLOUD_COVER_HEIGHT * 2,
       ZW_CLOUD_BUNDLE_MAX = 16 * 1024 * 1024,
       ZW_CLOUD_HTTP_MAX = 4 * ((ZW_CLOUD_BUNDLE_MAX + 2) / 3) + 262144 };

typedef struct ZwCloudEntry {
    char id[16], name[40], title[40], creator[32], bio[160], tags[64], date[16];
    int32_t body, revision, mine, cover, likes, downloads, liked;
} ZwCloudEntry;

int ZwCloud_Enabled(void);
int ZwCloud_SignedIn(void);
int ZwCloud_StartLogin(void);
void ZwCloud_CancelLogin(void);
void ZwCloud_Logout(void);
int ZwCloud_PollLogin(void);
int ZwCloud_List(int offset, int sort);
int ZwCloud_Asset(const char *id, int revision, int cover);
int ZwCloud_Publish(const ZwCloudEntry *entry, const char *recipe, const unsigned char *cover,
                    unsigned coverSize, const unsigned char *bundle, unsigned bundleSize);
int ZwCloud_Remove(const char *id, int revision);
int ZwCloud_Report(const char *id);
int ZwCloud_Favorite(const char *id, int liked);
int ZwCloud_RecordInstall(const char *id, int revision);
/* Poll returns 0 while idle or pending, 1 on success, and a negative value on failure. */
enum { ZW_PUB_AUTH=-2, ZW_PUB_LIMIT=-3, ZW_PUB_CONFLICT=-4, ZW_PUB_SIZE=-5,
       ZW_PUB_INVALID=-6, ZW_PUB_DENIED=-7, ZW_PUB_NETWORK=-8, ZW_PUB_BUSY=-9 };
int ZwCloud_Poll(int *job);
int ZwCloud_Busy(void);
int ZwCloud_NewId(char out[16]);
void ZwCloud_SetCache(const char *directory);
int ZwCloud_Count(void);
int ZwCloud_HasMore(void);
int ZwCloud_ListMatches(int sort);
int ZwCloud_Get(int index, ZwCloudEntry *out);
int ZwCloud_CopyAsset(void *out, unsigned capacity);
int ZwCloud_AssetSize(void);

#ifdef __cplusplus
}
#endif
#endif

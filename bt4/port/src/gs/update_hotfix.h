/* Only a signed manifest for this exact platform and destination may select a
 * partial archive. The legacy asset is always the cumulative distribution. */
#ifndef BT4_UPDATE_HOTFIX_H
#define BT4_UPDATE_HOTFIX_H
#include "update_sign.h"
#include <stdio.h>
#include <string.h>

#define BT4_PLAN_LIMIT (1024 * 1024)
static int hotfix_matches(const char *plan, const char *current, const char *target,
                          const char *asset, const char *root, char digest[65]) {
    char base[64], to[64], name[128], path[1600], hash[65];
    int n = 0, count = 0;
    if (sscanf(plan, "BT4-HF1 %63s %63s %127s %64[0-9a-f]%n",
               base, to, name, digest, &n) != 4 || plan[n] != '\n' ||
        strlen(digest) != 64 || strcmp(name, asset) || strcmp(to, target) ||
        UpdateVer_Compare(current, target) != -1 ||
        (UpdateVer_Compare(current, base) != 0 && UpdateVer_Compare(current, base) != 1))
        return 0;

    for (plan += n + 1; *plan; count++) {
        const char *end = strchr(plan, '\n'), *rel;
        if (!end || end - plan < 66 || end - plan > 575 || plan[64] != ' ') return 0;
        rel = plan + 65;
        n = snprintf(path, sizeof(path), "%s%.*s", root, (int)(end - rel), rel);
        if (n < 0 || (size_t)n >= sizeof(path)) return 0;
        rel = path + strlen(root);
        if ((strncmp(rel, "modern_renders/", 15) && strncmp(rel, "tbo/", 4)) ||
            strstr(rel, "/../") || strchr(rel, '\\') || strchr(rel, ':') ||
            !UpdSha256_File(path, hash) || memcmp(hash, plan, 64)) return 0;
        plan = end + 1;
    }
    return count > 0;
}
#endif

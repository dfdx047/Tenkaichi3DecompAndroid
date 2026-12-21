#define WARRIOR_SHAPE_SLOTS 3
#define WARRIOR_SHAPE_TRIANGLES 2000
#define WARRIOR_OBJ_VERTICES 65536
#define WARRIOR_OBJ_BYTES (4 * 1024 * 1024)

extern int Port_ObjReadFloat(const char *text, float *out);
extern int Port_ObjPrintVertex(FILE *file, const float *vertex);

typedef struct WarriorObj {
    float triangle[WARRIOR_SHAPE_TRIANGLES][3][3];
    int count;
} WarriorObj;

static char *warrior_obj_space(char *p) {
    while (*p == ' ' || *p == '\t' || *p == '\r' || *p == '\n') ++p;
    return p;
}

static int warrior_obj_vertex(char *p, float vertex[3]) {
    int k;

    for (k = 0; k < 3; ++k) {
        int consumed;
        p = warrior_obj_space(p);
        consumed = Port_ObjReadFloat(p, &vertex[k]);
        if (!consumed) return 0;
        p += consumed;
        if (*p && *p != '#' && warrior_obj_space(p) == p) return 0;
    }
    return 1;
}

static int warrior_obj_reference(char **cursor, int vertices) {
    char *p = *cursor, *end;
    long position = strtol(p, &end, 10);
    int suffix;

    if (p == end || position == 0 || position > vertices || position < -vertices) return -1;
    p = end;
    for (suffix = 0; suffix < 2 && *p == '/'; ++suffix) {
        ++p;
        if (suffix == 0 && *p == '/') continue;
        if ((*p < '0' || *p > '9') && *p != '-' && *p != '+') return -1;
        if (strtol(p, &end, 10) == 0 || end == p) return -1;
        p = end;
    }
    if (*p && *p != '#' && warrior_obj_space(p) == p) return -1;
    *cursor = warrior_obj_space(p);
    return position < 0 ? vertices + (int)position : (int)position - 1;
}

static float warrior_obj_turn(const float a[3], const float b[3], const float c[3], int u, int v) {
    return (b[u] - a[u]) * (c[v] - a[v]) - (b[v] - a[v]) * (c[u] - a[u]);
}

/* Ear clipping on the projections of a simple polygon. Concave faces retain their outline. */
static int warrior_obj_face(WarriorObj *obj, const float (*vertex)[3], char *p, int vertices) {
    int index[WARRIOR_SHAPE_TRIANGLES + 2], count = 0, i, axis = 0, u, v, budget = 8000000;
    float normal[3] = {0}, winding;

    for (p = warrior_obj_space(p); *p && *p != '#';) {
        int next = warrior_obj_reference(&p, vertices);
        if (next < 0 || count == WARRIOR_SHAPE_TRIANGLES + 2) return 0;
        if (count == 0 || next != index[count - 1]) index[count++] = next;
    }
    if (count && index[0] == index[count - 1]) --count;
    if (count < 3 || count - 2 > WARRIOR_SHAPE_TRIANGLES - obj->count) return 0;
    for (i = 0; i < count; ++i) {
        const float *a = vertex[index[i]], *b = vertex[index[(i + 1) % count]];
        int k;

        for (k = 0; k < 3; ++k) normal[k] += (a[(k + 1) % 3] - b[(k + 1) % 3]) * (a[(k + 2) % 3] + b[(k + 2) % 3]);
    }
    for (i = 1; i < 3; ++i) if (fabsf(normal[i]) > fabsf(normal[axis])) axis = i;
    if (normal[axis] == 0.0f) return 0;
    winding = normal[axis] > 0.0f ? 1.0f : -1.0f;
    u = (axis + 1) % 3;
    v = (axis + 2) % 3;
    while (count >= 3) {
        int found = 0;

        for (i = 0; i < count; ++i) {
            int prev = i > 0 ? i - 1 : count - 1, next = (i + 1) % count, j;
            const float *a = vertex[index[prev]], *b = vertex[index[i]], *c = vertex[index[next]];
            float turn = winding * warrior_obj_turn(a, b, c, u, v);

            if (--budget <= 0) return 0;
            if (turn < 0.0f) continue;
            for (j = 0; turn > 0.0f && j < count; ++j) {
                const float *d = vertex[index[j]];
                if (--budget <= 0) return 0;
                if (j != prev && j != i && j != next &&
                    winding * warrior_obj_turn(a, b, d, u, v) >= 0.0f &&
                    winding * warrior_obj_turn(b, c, d, u, v) >= 0.0f &&
                    winding * warrior_obj_turn(c, a, d, u, v) >= 0.0f) break;
            }
            if (turn > 0.0f && j != count) continue;
            if (turn > 0.0f) {
                memcpy(obj->triangle[obj->count][0], a, 3 * sizeof(float));
                memcpy(obj->triangle[obj->count][1], b, 3 * sizeof(float));
                memcpy(obj->triangle[obj->count][2], c, 3 * sizeof(float));
                ++obj->count;
            }
            memmove(index + i, index + i + 1, (size_t)(count - i - 1) * sizeof(index[0]));
            --count;
            found = 1;
            break;
        }
        if (!found) return 0;
    }
    return 1;
}

static int warrior_obj_read(FILE *fp, WarriorObj *obj) {
    char line[65536];
    float (*vertex)[3];
    int vertices = 0, okay = 1;
    long bytes;

    obj->count = 0;
    if (fseek(fp, 0, SEEK_END) != 0 || (bytes = ftell(fp)) <= 0 || bytes > WARRIOR_OBJ_BYTES ||
        fseek(fp, 0, SEEK_SET) != 0) return 0;
    vertex = malloc(WARRIOR_OBJ_VERTICES * sizeof(*vertex));
    if (!vertex) return 0;
    while (okay && fgets(line, sizeof(line), fp)) {
        char *p = warrior_obj_space(line);
        if (!strchr(line, '\n') && !feof(fp)) {
            okay = 0;
        } else if (*p == 'v' && p[1] && warrior_obj_space(p + 1) != p + 1) {
            okay = vertices < WARRIOR_OBJ_VERTICES && warrior_obj_vertex(p + 1, vertex[vertices]);
            if (okay) ++vertices;
        } else if (*p == 'f' && p[1] && warrior_obj_space(p + 1) != p + 1) {
            okay = warrior_obj_face(obj, vertex, p + 1, vertices);
        }
    }
    free(vertex);
    return okay && !ferror(fp) && obj->count > 0;
}

enum { ZW_SHAPE_ANCHOR, ZW_SHAPE_MATERIAL, ZW_SHAPE_SIZE, ZW_SHAPE_SX, ZW_SHAPE_SY, ZW_SHAPE_SZ,
       ZW_SHAPE_X, ZW_SHAPE_Y, ZW_SHAPE_Z, ZW_SHAPE_RX, ZW_SHAPE_RY, ZW_SHAPE_RZ, ZW_SHAPE_WORDS };

/* The recipe contains the attachment and transforms; geometry is always in a numbered sidecar. */
static int warrior_obj_recipe(const char *key, const char *value, char id[17], int32_t shape[ZW_SHAPE_WORDS]) {
    int i;
    char *end;
    if (strncmp(key, "shape", 5) != 0 || key[5] < '1' || key[5] > '3' || key[6]) return -1;
    if (strspn(value, "0123456789abcdef") != 16 || value[16] != ',') return -1;
    memcpy(id, value, 16);
    id[16] = '\0';
    value += 17;
    for (i = 0; i < ZW_SHAPE_WORDS; ++i) {
        long n = strtol(value, &end, 10);
        long min = i <= ZW_SHAPE_MATERIAL ? 0 : i <= ZW_SHAPE_SZ ? 10 : i <= ZW_SHAPE_Z ? -400 : -180;
        long max = i == ZW_SHAPE_ANCHOR ? 12 : i == ZW_SHAPE_MATERIAL ? 4 : i <= ZW_SHAPE_Z ? 400 : 180;
        if (end == value || n < min || n > max || *end != (i + 1 < ZW_SHAPE_WORDS ? ',' : '\0')) return -1;
        shape[i] = (int32_t)n;
        value = end + 1;
    }
    return key[5] - '1';
}

typedef struct WarriorObjMaterial {
    uint32_t header[20];
    float vertex[12];
    int found;
} WarriorObjMaterial;

static void warrior_obj_sample(void *ctx, uint32_t *header, float *vertex, int count) {
    WarriorObjMaterial *m = ctx;
    if (count < 3 || m->found) return;
    memcpy(m->header, header, sizeof(m->header));
    memcpy(m->vertex, vertex + (count / 2) * 12, sizeof(m->vertex));
    m->found = 1;
}

static void warrior_obj_transform(WarriorObj *obj, const int32_t *shape, const float *pivot, float units, float span) {
    float sinAngle[3], cosAngle[3], scale[3], offset[3];
    int i, j, k;

    for (k = 0; k < 3; ++k) {
        float angle = shape[ZW_SHAPE_RX + k] * 0.01745329252f;
        sinAngle[k] = sinf(angle);
        cosAngle[k] = cosf(angle);
        scale[k] = units * shape[ZW_SHAPE_SIZE] * shape[ZW_SHAPE_SX + k] / (10000.0f * span);
        offset[k] = pivot[k] + units * shape[ZW_SHAPE_X + k] / 100.0f;
    }
    for (i = 0; i < obj->count; ++i) {
        for (j = 0; j < 3; ++j) {
            float *v = obj->triangle[i][j];
            for (k = 0; k < 3; ++k) v[k] *= scale[k];
            for (k = 0; k < 3; ++k) {
                int a = (k + 1) % 3, b = (k + 2) % 3;
                float y = v[a] * cosAngle[k] - v[b] * sinAngle[k];
                v[b] = v[a] * sinAngle[k] + v[b] * cosAngle[k];
                v[a] = y;
            }
            for (k = 0; k < 3; ++k) v[k] += offset[k];
        }
    }
}

static int warrior_obj_batches(uint8_t *out, const WarriorObj *obj, const WarriorObjMaterial *material, float lo[3], float hi[3], int *added) {
    uint32_t end = 8;
    int face = 0;

    while (face < obj->count) {
        uint32_t *dst = (uint32_t *)(out + end);
        float *vp = (float *)(dst + 22);
        int count = 0;

        while (face < obj->count && count + (count ? 5 : 3) <= WP_STRIP_MAX) {
            const float (*tri)[3] = obj->triangle[face++];
            float a[3], b[3], normal[3], length;
            int v, k;
            for (k = 0; k < 3; ++k) {
                a[k] = tri[1][k] - tri[0][k];
                b[k] = tri[2][k] - tri[0][k];
            }
            for (k = 0; k < 3; ++k) normal[k] = a[(k + 1) % 3] * b[(k + 2) % 3] - a[(k + 2) % 3] * b[(k + 1) % 3];
            length = sqrtf(normal[0] * normal[0] + normal[1] * normal[1] + normal[2] * normal[2]);
            if (!isfinite(length) || length <= 0.000001f) continue;
            if (count) {
                memcpy(vp + count * 12, vp + (count - 1) * 12, 48);
                count += 2;
            }
            for (v = 0; v < 3; ++v) {
                int index = v < 2 && (count & 1) ? 1 - v : v;
                float *p = vp + (count + v) * 12;
                memcpy(p, material->vertex, 48);
                p[3] = 1.0f;
                for (k = 0; k < 3; ++k) {
                    p[k] = tri[index][k];
                    p[4 + k] = normal[k] / length;
                    lo[k] = fminf(lo[k], p[k]);
                    hi[k] = fmaxf(hi[k], p[k]);
                }
            }
            if (count > 0) memcpy(vp + (count - 1) * 12, vp + count * 12, 48);
            count += 3;
        }
        if (count == 0) break;
        dst[0] = WP_VIF_BATCH;
        memcpy(dst + 1, material->header, 80);
        dst[13] = (dst[13] & ~0x7FFFu) | (uint32_t)count;
        dst[17] = (dst[17] & ~0x7FFFu) | (uint32_t)count;
        dst[21] = 0x6C008005u | ((uint32_t)(3 * count) << 16);
        dst[22 + 12 * count] = 0x17000000u;
        end += (23 + 12 * (uint32_t)count) * 4;
        *added += count;
    }
    end = (end + 15) & ~15u;
    wp_put32(out, 0x60000000u | ((end - 16) / 16));
    return (int)end;
}

/* Add rigidly weighted strips to the attachment's own display list. Keep the skeleton and seam section intact. */
static int warrior_obj_attach(const uint8_t *model, uint32_t size, WarriorObj *obj, const int32_t *shape, uint8_t **out, uint32_t *outSize) {
    static const int nodes[] = {0, 47, 46, 18, 16, 19, 33, 21, 35, 11, 15, 8, 12};
    static const int materials[] = {WP_HAIR, WP_FACE, WP_CHEST, WP_FEET, WP_WAIST};
    static WpRec records[WP_MAX_RECS * 2];
    WarriorObjMaterial material = {{0}, {0}, 0};
    int count = wp_records(model, size, records, WP_MAX_RECS * 2), i, anchor, head, neck, add = 0;
    uint32_t end, last = 0, at, start, extra, seam;
    float lo[3], hi[3], pivot[3], units = 1.0f, *bounds;
    uint8_t *copy;

    if (count == 0 || obj->count == 0) return 0;
    anchor = shape[ZW_SHAPE_ANCHOR] == 0 ? 0 : wp_find(records, count, nodes[shape[ZW_SHAPE_ANCHOR]]);
    if (anchor < 0) return 0;
    for (i = 0; i < count && !material.found; ++i) {
        int slot = wp_chain_slot_of(records, i);
        if (slot == materials[shape[ZW_SHAPE_MATERIAL]]) wp_batches((uint8_t *)model, &records[i], warrior_obj_sample, &material);
    }
    for (i = 0; i < count && !material.found; ++i) {
        if (records[i].node == 47 || records[i].node == 48) wp_batches((uint8_t *)model, &records[i], warrior_obj_sample, &material);
    }
    for (i = 0; i < count && !material.found; ++i) wp_batches((uint8_t *)model, &records[i], warrior_obj_sample, &material);
    if (!material.found) return 0;

    start = records[anchor].off;
    end = start + records[anchor].size;
    memcpy(pivot, model + start + 0x10, sizeof(pivot));
    if (shape[ZW_SHAPE_ANCHOR] == 0) memset(pivot, 0, sizeof(pivot));
    head = wp_find(records, count, 47);
    neck = wp_find(records, count, 46);
    if (head >= 0 && neck >= 0) {
        const float *a = (const float *)(model + records[head].off + 0x10);
        const float *b = (const float *)(model + records[neck].off + 0x10);
        units = sqrtf(wp_d2(a, b));
        if (!isfinite(units) || units < 0.001f) units = 1.0f;
    }
    /* Preserve relative dimensions even when an author exports in millimeters. */
    {
        float span = 0.0f;
        int t, v, k;

        for (t = 0; t < obj->count; ++t) {
            for (v = 0; v < 3; ++v) {
                for (k = 0; k < 3; ++k) {
                    float position = fabsf(obj->triangle[t][v][k]);
                    if (position > span) span = position;
                }
            }
        }
        if (span <= 0.000001f) return 0;
        warrior_obj_transform(obj, shape, pivot, units, span);
    }
    at = start + 0x60;
    if (records[anchor].size > 0x40) {
        for (; at + 16 <= end;) {
            uint32_t tag = wp_u32(model + at);
            uint32_t next = at + 16 + (tag & 0xFFFFu) * 16;
            if (next > end) return 0;
            if ((tag >> 28) == 6) {
                last = at;
                at = next;
                break;
            }
            at = next;
        }
        if (!last || at + 16 > end) return 0;
        for (i = 0; i < 3; ++i) {
            const float *b = (const float *)(model + start + 0x40);
            lo[i] = b[i] - b[4 + i];
            hi[i] = b[i] + b[4 + i];
        }
    } else {
        for (i = 0; i < 3; ++i) {
            lo[i] = INFINITY;
            hi[i] = -INFINITY;
        }
    }
    copy = calloc(1, (size_t)size + (size_t)obj->count * (5 * 48 + 96) + 128);
    if (!copy) return 0;
    memcpy(copy, model, last ? at : end);
    extra = (uint32_t)warrior_obj_batches(copy + at, obj, &material, lo, hi, &add);
    if (!add || *(const uint16_t *)(model + start + 8) + add > UINT16_MAX) {
        free(copy);
        return 0;
    }
    if (last) {
        wp_put32(copy + last, (wp_u32(copy + last) & 0x0FFFFFFFu) | 0x10000000u);
        memcpy(copy + at + extra, model + at, size - at);
    } else {
        wp_put32(copy + at + extra, 0x70000000u);
        memcpy(copy + at + extra + 16, model + end, size - end);
        extra += 0x30;
    }
    wp_put32(copy + start, records[anchor].size + extra);
    *(uint16_t *)(copy + start + 8) = (uint16_t)(*(const uint16_t *)(model + start + 8) + add);
    bounds = (float *)(copy + start + 0x40);
    for (i = 0; i < 3; ++i) {
        bounds[i] = (lo[i] + hi[i]) * 0.5f;
        bounds[4 + i] = (hi[i] - lo[i]) * 0.5f;
    }
    bounds[3] = 1.0f;
    bounds[7] = sqrtf(bounds[4] * bounds[4] + bounds[5] * bounds[5] + bounds[6] * bounds[6]);
    seam = wp_u32(model + 0x70);
    if (seam >= end && seam <= size - 16) {
        uint8_t *moved = copy + seam + extra;
        wp_put32(moved + 8, wp_u32(moved + 8) + extra);
        wp_put32(moved + 12, wp_u32(moved + 12) + extra);
        wp_put32(copy + 0x70, seam + extra);
    }
    *out = copy;
    *outSize = size + extra;
    return 1;
}

static void warrior_obj_path(char *out, size_t capacity, const char *id) {
    snprintf(out, capacity, "%s/mods/_zw_shapes/%s.obj", root(), id);
}

static int warrior_obj_store(const WarriorObj *obj, char id[17]) {
    const uint8_t *bytes = (const uint8_t *)obj->triangle;
    size_t i, length = (size_t)obj->count * sizeof(obj->triangle[0]);
    uint64_t hash = UINT64_C(14695981039346656037);
    char dir[700], target[740], staged[760];
    FILE *fp;
    int t, v, okay = 1;

    for (i = 0; i < length; ++i) hash = (hash ^ bytes[i]) * UINT64_C(1099511628211);
    snprintf(id, 17, "%016llx", (unsigned long long)hash);
    snprintf(dir, sizeof(dir), "%s/mods/_zw_shapes", root());
    if (make_dir(dir) < 0) return 0;
    warrior_obj_path(target, sizeof(target), id);
    if ((fp = fopen(target, "rb")) != NULL) {
        fclose(fp);
        return 1;
    }
    snprintf(staged, sizeof(staged), "%s.part", target);
    if (!(fp = fopen(staged, "wb"))) return 0;
    for (t = 0; okay && t < obj->count; ++t) {
        for (v = 0; okay && v < 3; ++v) {
            const float *p = obj->triangle[t][v];
            okay = Port_ObjPrintVertex(fp, p);
        }
        if (okay) okay = fprintf(fp, "f %d %d %d\n", 3 * t + 1, 3 * t + 2, 3 * t + 3) >= 0;
    }
    if (fclose(fp) != 0) okay = 0;
    if (okay && rename(staged, target) == 0) return 1;
    remove(staged);
    return 0;
}

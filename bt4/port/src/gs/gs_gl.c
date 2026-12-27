/*
 * Graphics Synthesizer, OpenGL back end (GL 3.3 core: SDL3 window + a core context; on Android OpenGL ES 3.2, the
 * same code with the shaders translated to GLSL ES and the few things ES lacks left out, see GL_ES below).
 *
 * gs_draw.c records the frame (every primitive as a GsDraw, the vertices, the decoded textures) and installs
 * this file as the sGlBackend. It owns the GL objects (programs translated from the Vulkan GLSL at run time,
 * vertex buffers, textures, sampler objects, one framebuffer per GS frame-buffer address) and replays the list.
 *
 * Written from the ground up against the canonical OpenGL 3.3 core patterns (learnopengl.com):
 *   - one VAO per vertex layout, configured once with the VBO bound;
 *   - a framebuffer per target: colour (GL_RGBA8) + aux (GL_R8) + depth/stencil (GL_DEPTH32F_STENCIL8), complete, and
 *     used through GL_FRAMEBUFFER;
 *   - depth/colour state set explicitly before every draw, exactly like a pipeline object would be.
 * The GL floor is 3.3 core.
 */
#include <SDL3/SDL.h>
#include <math.h>
#include <stdio.h>
#include <stdlib.h>
#include <stddef.h>
#include <string.h>
#include "gs_internal.h"
#include "gs_draw.h"
#include "gs_remaster.h"
#include "shaders.h"
#include "ui.h"

extern int Port_AspectMilli(void);
static int sTW = 512, sTH = 512;
static int sShadowRef[MAX_TARGETS];
static int sCurShadowRef = 1;
static int sAngleApi; /* 11: ES 3.0 through the pinned D3D11 implementation */
static int sConservativeDepth;
static void SDLCALL gl_debug_message(unsigned source, unsigned type, unsigned id, unsigned severity,
                                     int length, const char *message, const void *unused) {
    (void)source; (void)type; (void)id; (void)unused;
    if (severity != 0x826B) { fprintf(stderr, "bt3: GL diagnostic: %.*s\n", length > 1000 ? 1000 : length, message); }
}
int GsGl_DirectXVersion(void) { return sAngleApi; }
#ifdef _WIN32
static SDL_EGLAttrib *SDLCALL angle_platform(void *unused) {
    SDL_EGLAttrib *attrs = SDL_malloc(3 * sizeof(*attrs));
    (void)unused;
    if (attrs) { attrs[0] = 0x3203; attrs[1] = 0x3208; attrs[2] = 0x3038; }
    return attrs; /* EGL_PLATFORM_ANGLE_TYPE_ANGLE = D3D11; EGL_NONE */
}
#endif
extern int Port_PageAspectMilli(void); /* plat_stub.c: 4:3 while the menus run, if asked for */

/* Android: OpenGL ES 3.2 (every function used here is in it). What it lacks against desktop GL 3.3: depth clamping
   (GL_EXT_depth_clamp where the driver has it), S3TC (DXT) textures (a texture pack's .dds files are then unpacked to
   RGBA on the CPU, gs_draw.c), a default point size (the shaders write one). */
#ifdef __ANDROID__
#define GL_ES 1
#else
#define GL_ES 0
#endif
int gGsNoBcTextures; /* gs_draw.c: the renderer cannot take BC1-BC3 (DXT) textures: a pack's .dds are unpacked to RGBA */

/* ---- GL 3.3 core entry points (loaded through SDL_GL_GetProcAddress) ------------------------------ */
typedef unsigned int GLenum; typedef unsigned int GLuint; typedef int GLint; typedef int GLsizei;
typedef unsigned char GLboolean; typedef char GLchar; typedef float GLfloat; typedef unsigned int GLbitfield;
typedef void GLvoid; typedef ptrdiff_t GLsizeiptr; typedef ptrdiff_t GLintptr; typedef unsigned char GLubyte;

#define GL_FUNCS(X) \
    X(glGetError, GLenum, (void), ()) \
    X(glEnable, void, (GLenum), (GLenum)) \
    X(glDisable, void, (GLenum), (GLenum)) \
    X(glEnablei, void, (GLenum, GLuint), (GLenum, GLuint)) \
    X(glDisablei, void, (GLenum, GLuint), (GLenum, GLuint)) \
    X(glViewport, void, (GLint, GLint, GLsizei, GLsizei), (GLint, GLint, GLsizei, GLsizei)) \
    X(glScissor, void, (GLint, GLint, GLsizei, GLsizei), (GLint, GLint, GLsizei, GLsizei)) \
    X(glClearColor, void, (GLfloat, GLfloat, GLfloat, GLfloat), (GLfloat, GLfloat, GLfloat, GLfloat)) \
    X(glClear, void, (GLbitfield), (GLbitfield)) \
    X(glClearBufferfv, void, (GLenum, GLint, const GLfloat *), (GLenum, GLint, const GLfloat *)) \
    X(glGetString, const GLubyte *, (GLenum), (GLenum)) \
    X(glGetIntegerv, void, (GLenum, GLint *), (GLenum, GLint *)) \
    X(glFinish, void, (void), ()) \
    X(glPixelStorei, void, (GLenum, GLint), (GLenum, GLint)) \
    X(glBlendFuncSeparate, void, (GLenum, GLenum, GLenum, GLenum), (GLenum, GLenum, GLenum, GLenum)) \
    X(glBlendEquationSeparate, void, (GLenum, GLenum), (GLenum, GLenum)) \
    X(glBlendColor, void, (GLfloat, GLfloat, GLfloat, GLfloat), (GLfloat, GLfloat, GLfloat, GLfloat)) \
    X(glColorMaski, void, (GLuint, GLboolean, GLboolean, GLboolean, GLboolean), (GLuint, GLboolean, GLboolean, GLboolean, GLboolean)) \
    X(glColorMask, void, (GLboolean, GLboolean, GLboolean, GLboolean), (GLboolean, GLboolean, GLboolean, GLboolean)) \
    X(glDepthFunc, void, (GLenum), (GLenum)) \
    X(glStencilFunc, void, (GLenum, GLint, GLuint), (GLenum, GLint, GLuint)) \
    X(glStencilOp, void, (GLenum, GLenum, GLenum), (GLenum, GLenum, GLenum)) \
    X(glStencilMask, void, (GLuint), (GLuint)) \
    X(glClearStencil, void, (GLint), (GLint)) \
    X(glDepthMask, void, (GLboolean), (GLboolean)) \
    X(glCreateShader, GLuint, (GLenum), (GLenum)) \
    X(glShaderSource, void, (GLuint, GLsizei, const GLchar *const *, const GLint *), (GLuint, GLsizei, const GLchar *const *, const GLint *)) \
    X(glCompileShader, void, (GLuint), (GLuint)) \
    X(glGetShaderiv, void, (GLuint, GLenum, GLint *), (GLuint, GLenum, GLint *)) \
    X(glGetShaderInfoLog, void, (GLuint, GLsizei, GLsizei *, GLchar *), (GLuint, GLsizei, GLsizei *, GLchar *)) \
    X(glDeleteShader, void, (GLuint), (GLuint)) \
    X(glCreateProgram, GLuint, (void), ()) \
    X(glAttachShader, void, (GLuint, GLuint), (GLuint, GLuint)) \
    X(glLinkProgram, void, (GLuint), (GLuint)) \
    X(glGetProgramiv, void, (GLuint, GLenum, GLint *), (GLuint, GLenum, GLint *)) \
    X(glGetProgramInfoLog, void, (GLuint, GLsizei, GLsizei *, GLchar *), (GLuint, GLsizei, GLsizei *, GLchar *)) \
    X(glUseProgram, void, (GLuint), (GLuint)) \
    X(glDeleteProgram, void, (GLuint), (GLuint)) \
    X(glGetUniformLocation, GLint, (GLuint, const GLchar *), (GLuint, const GLchar *)) \
    X(glUniform1i, void, (GLint, GLint), (GLint, GLint)) \
    X(glUniform2f, void, (GLint, GLfloat, GLfloat), (GLint, GLfloat, GLfloat)) \
    X(glGetUniformBlockIndex, GLuint, (GLuint, const GLchar *), (GLuint, const GLchar *)) \
    X(glUniformBlockBinding, void, (GLuint, GLuint, GLuint), (GLuint, GLuint, GLuint)) \
    X(glBindBufferBase, void, (GLenum, GLuint, GLuint), (GLenum, GLuint, GLuint)) \
    X(glBindBufferRange, void, (GLenum, GLuint, GLuint, GLintptr, GLsizeiptr), (GLenum, GLuint, GLuint, GLintptr, GLsizeiptr)) \
    X(glMapBufferRange, void *, (GLenum, GLintptr, GLsizeiptr, GLbitfield), (GLenum, GLintptr, GLsizeiptr, GLbitfield)) \
    X(glUnmapBuffer, GLboolean, (GLenum), (GLenum)) \
    X(glGenBuffers, void, (GLsizei, GLuint *), (GLsizei, GLuint *)) \
    X(glDeleteBuffers, void, (GLsizei, const GLuint *), (GLsizei, const GLuint *)) \
    X(glClearBufferfi, void, (GLenum, GLint, GLfloat, GLint), (GLenum, GLint, GLfloat, GLint)) \
    X(glBindBuffer, void, (GLenum, GLuint), (GLenum, GLuint)) \
    X(glBufferData, void, (GLenum, GLsizeiptr, const void *, GLenum), (GLenum, GLsizeiptr, const void *, GLenum)) \
    X(glBufferSubData, void, (GLenum, GLintptr, GLsizeiptr, const void *), (GLenum, GLintptr, GLsizeiptr, const void *)) \
    X(glGenVertexArrays, void, (GLsizei, GLuint *), (GLsizei, GLuint *)) \
    X(glBindVertexArray, void, (GLuint), (GLuint)) \
    X(glEnableVertexAttribArray, void, (GLuint), (GLuint)) \
    X(glVertexAttribPointer, void, (GLuint, GLint, GLenum, GLboolean, GLsizei, const void *), (GLuint, GLint, GLenum, GLboolean, GLsizei, const void *)) \
    X(glDrawArrays, void, (GLenum, GLint, GLsizei), (GLenum, GLint, GLsizei)) \
    X(glDrawElements, void, (GLenum, GLsizei, GLenum, const void *), (GLenum, GLsizei, GLenum, const void *)) \
    X(glGenSamplers, void, (GLsizei, GLuint *), (GLsizei, GLuint *)) \
    X(glBindSampler, void, (GLuint, GLuint), (GLuint, GLuint)) \
    X(glSamplerParameteri, void, (GLuint, GLenum, GLint), (GLuint, GLenum, GLint)) \
    X(glGenTextures, void, (GLsizei, GLuint *), (GLsizei, GLuint *)) \
    X(glBindTexture, void, (GLenum, GLuint), (GLenum, GLuint)) \
    X(glActiveTexture, void, (GLenum), (GLenum)) \
    X(glTexImage2D, void, (GLenum, GLint, GLint, GLsizei, GLsizei, GLint, GLenum, GLenum, const void *), (GLenum, GLint, GLint, GLsizei, GLsizei, GLint, GLenum, GLenum, const void *)) \
    X(glTexSubImage2D, void, (GLenum, GLint, GLint, GLint, GLsizei, GLsizei, GLenum, GLenum, const void *), (GLenum, GLint, GLint, GLint, GLsizei, GLsizei, GLenum, GLenum, const void *)) \
    X(glCompressedTexImage2D, void, (GLenum, GLint, GLenum, GLsizei, GLsizei, GLint, GLsizei, const void *), (GLenum, GLint, GLenum, GLsizei, GLsizei, GLint, GLsizei, const void *)) \
    X(glTexParameteri, void, (GLenum, GLenum, GLint), (GLenum, GLenum, GLint)) \
    X(glDeleteTextures, void, (GLsizei, const GLuint *), (GLsizei, const GLuint *)) \
    X(glGenFramebuffers, void, (GLsizei, GLuint *), (GLsizei, GLuint *)) \
    X(glBindFramebuffer, void, (GLenum, GLuint), (GLenum, GLuint)) \
    X(glFramebufferTexture2D, void, (GLenum, GLenum, GLenum, GLuint, GLint), (GLenum, GLenum, GLenum, GLuint, GLint)) \
    X(glCheckFramebufferStatus, GLenum, (GLenum), (GLenum)) \
    X(glDeleteFramebuffers, void, (GLsizei, const GLuint *), (GLsizei, const GLuint *)) \
    X(glDrawBuffers, void, (GLsizei, const GLenum *), (GLsizei, const GLenum *)) \
    X(glReadBuffer, void, (GLenum), (GLenum)) \
    X(glBlitFramebuffer, void, (GLint, GLint, GLint, GLint, GLint, GLint, GLint, GLint, GLbitfield, GLenum), (GLint, GLint, GLint, GLint, GLint, GLint, GLint, GLint, GLbitfield, GLenum)) \
    X(glReadPixels, void, (GLint, GLint, GLsizei, GLsizei, GLenum, GLenum, void *), (GLint, GLint, GLsizei, GLsizei, GLenum, GLenum, void *))

#define GL_DECL(name, ret, args, callargs) static ret (*name) args;
GL_FUNCS(GL_DECL)
#undef GL_DECL

#define GL_FALSE 0
#define GL_TRUE 1
#define GL_NO_ERROR 0
#define GL_COLOR_BUFFER_BIT 0x00004000
#define GL_DEPTH_BUFFER_BIT 0x00000100
#define GL_STENCIL_BUFFER_BIT 0x00000400
#define GL_NOTEQUAL 0x0205
#define GL_REPLACE 0x1E01
#define GL_POINTS 0x0000
#define GL_LINES 0x0001
#define GL_TRIANGLES 0x0004
#define GL_UNSIGNED_BYTE 0x1401
#define GL_FLOAT 0x1406
#define GL_RED 0x1903
#define GL_COLOR 0x1800
#define GL_DEPTH 0x1801
#define GL_DEPTH_COMPONENT 0x1902
#define GL_DEPTH_STENCIL 0x84F9
#define GL_RGBA 0x1908
#define GL_RGBA8 0x8058
#ifndef GL_RGBA16F
#define GL_RGBA16F 0x881A
#endif
#ifndef GL_HALF_FLOAT
#define GL_HALF_FLOAT 0x140B
#endif
#define GL_R8 0x8229
#define GL_DEPTH32F_STENCIL8 0x8CAD
#define GL_FLOAT_32_UNSIGNED_INT_24_8_REV 0x8DAD
#define GL_TEXTURE_2D 0x0DE1
#define GL_TEXTURE0 0x84C0
#define GL_TEXTURE_MIN_FILTER 0x2801
#define GL_TEXTURE_MAG_FILTER 0x2800
#define GL_TEXTURE_WRAP_S 0x2802
#define GL_TEXTURE_WRAP_T 0x2803
#define GL_NEAREST 0x2600
#define GL_LINEAR 0x2601
#define GL_LINEAR_MIPMAP_LINEAR 0x2703
#define GL_TEXTURE_MAX_LEVEL 0x813D
#define GL_COMPRESSED_RGBA_S3TC_DXT1_EXT 0x83F1
#define GL_COMPRESSED_RGBA_S3TC_DXT3_EXT 0x83F2
#define GL_COMPRESSED_RGBA_S3TC_DXT5_EXT 0x83F3
#define GL_CLAMP_TO_EDGE 0x812F
#define GL_REPEAT 0x2901
#define GL_ARRAY_BUFFER 0x8892
#ifndef GL_ELEMENT_ARRAY_BUFFER
#define GL_ELEMENT_ARRAY_BUFFER 0x8893
#endif
#ifndef GL_UNSIGNED_INT
#define GL_UNSIGNED_INT 0x1405
#endif
#define GL_STREAM_DRAW 0x88E0
#define GL_DYNAMIC_DRAW 0x88E8
#define GL_UNIFORM_BUFFER 0x8A11
#define GL_FRAGMENT_SHADER 0x8B30
#define GL_VERTEX_SHADER 0x8B31
#define GL_COMPILE_STATUS 0x8B81
#define GL_LINK_STATUS 0x8B82
#define GL_INFO_LOG_LENGTH 0x8B84
#define GL_VERSION 0x1F02
#define GL_RENDERER 0x1F01
#define GL_UNPACK_ALIGNMENT 0x0CF5
#define GL_PACK_ALIGNMENT 0x0D05
#define GL_BLEND 0x0BE2
#define GL_DEPTH_TEST 0x0B71
#define GL_STENCIL_TEST 0x0B90
#define GL_SCISSOR_TEST 0x0C11
#define GL_CULL_FACE 0x0B44
#define GL_DEPTH_CLAMP 0x864F
#define GL_LOWER_LEFT 0x8CA1
#define GL_ZERO_TO_ONE 0x935F
#define GL_ZERO 0
#define GL_ONE 1
#define GL_SRC_ALPHA 0x0302
#define GL_ONE_MINUS_SRC_ALPHA 0x0303
#define GL_DST_ALPHA 0x0304
#define GL_ONE_MINUS_DST_ALPHA 0x0305
#define GL_CONSTANT_COLOR 0x8001
#define GL_ONE_MINUS_CONSTANT_COLOR 0x8002
#define GL_CONSTANT_ALPHA 0x8003
#define GL_ONE_MINUS_CONSTANT_ALPHA 0x8004
#define GL_FUNC_ADD 0x8006
#define GL_FUNC_SUBTRACT 0x800A
#define GL_FUNC_REVERSE_SUBTRACT 0x800B
#define GL_NEVER 0x0200
#define GL_GREATER 0x0204
#define GL_EQUAL 0x0202
#define GL_GEQUAL 0x0206
#define GL_KEEP 0x1E00
#define GL_INCR 0x1E02
#define GL_ALWAYS 0x0207
#define GL_FRAMEBUFFER 0x8D40
#define GL_BACK 0x0405
#define GL_FRONT 0x0404
#define GL_READ_FRAMEBUFFER 0x8CA8
#define GL_DRAW_FRAMEBUFFER 0x8CA9
#define GL_COLOR_ATTACHMENT0 0x8CE0
#define GL_COLOR_ATTACHMENT1 0x8CE1
#define GL_DEPTH_STENCIL_ATTACHMENT 0x821A
#define GL_FRAMEBUFFER_COMPLETE 0x8CD5
#define GL_INVALID_INDEX 0xFFFFFFFFu

static void (*glClipControl)(GLenum, GLenum); /* optional: GL 4.5 / ARB_clip_control */
static void (*glInvalidateFramebuffer_)(GLenum, GLsizei, const GLenum *); /* ES 3.0+ / GL 4.3 */
/* Passada 2: persistent GLES 3.2 program binary disk cache (GL_OES_get_program_binary / ES 3.0 core). */
#define GL_PROGRAM_BINARY_LENGTH 0x8741
#define GL_NUM_PROGRAM_BINARY_FORMATS 0x87FE
#define GL_PROGRAM_BINARY_RETRIEVABLE_HINT 0x8257
static void (*glGetProgramBinary_)(GLuint, GLsizei, GLsizei *, GLenum *, void *);
static void (*glProgramBinary_)(GLuint, GLenum, const void *, GLsizei);
static void (*glProgramParameteri_)(GLuint, GLenum, GLint);
static int sHasProgBin, sProgCacheHits, sProgCacheMisses;
static int sHasClipControl;

static int load_gl(void) {
#define LOAD(name, ret, args, callargs) \
    name = (ret (*) args)SDL_GL_GetProcAddress(#name); \
    if (!name) { fprintf(stderr, "bt3: gl: missing GL entry point %s\n", #name); return 0; }
    GL_FUNCS(LOAD)
#undef LOAD
    return 1;
}

#include "gl_translate.h"

static int sGlFailed; /* a shader did not compile or link (Android: the renderer gives up, see gl_init) */
static GLuint compile(GLenum stage, const char *src, const char *tag) {
    GLuint sh = glCreateShader(stage);
    GLint ok = 0;
    char *es = NULL;
    if (sAngleApi && !strncmp(src, "#version 330 core", 17)) {
        static const char prefix[] = "#version 300 es\nprecision highp float;\nprecision highp int;\nprecision highp sampler2D;";
        es = malloc(sizeof(prefix) + strlen(src + 17));
        if (!es) { fprintf(stderr, "bt3: ANGLE shader allocation failed\n"); exit(1); }
        strcpy(es, prefix); strcat(es, src + 17); src = es;
    }
    glShaderSource(sh, 1, &src, NULL);
    free(es);
    glCompileShader(sh);
    glGetShaderiv(sh, GL_COMPILE_STATUS, &ok);
    if (!ok) {
        GLint n = 0;
        glGetShaderiv(sh, GL_INFO_LOG_LENGTH, &n);
        char *log = malloc((size_t)n + 1);
        glGetShaderInfoLog(sh, n, NULL, log);
        fprintf(stderr, "bt3: gl: %s compile FAILED\n%s\n", tag, log);
        free(log);
#if GL_ES
        sGlFailed = 1; /* (Android: gl_init gives up and the Vulkan renderer is started instead) */
        glDeleteShader(sh);
        return 0;
#else
        exit(1);
#endif
    }
    return sh;
}

static uint64_t gl_fnv64(uint64_t h, const void *data, size_t n) {
    const uint8_t *b = (const uint8_t *)data;
    for (size_t i = 0; i < n; i++) { h ^= b[i]; h *= 1099511628211ull; }
    return h;
}
static uint64_t gl_prog_hash(const char *vt, const char *ft, const char *tag) {
    uint64_t h = 14695981039346656037ull;
    const char *ren = (const char *)glGetString(GL_RENDERER);
    const char *ver = (const char *)glGetString(GL_VERSION);
    if (ren) h = gl_fnv64(h, ren, strlen(ren));
    if (ver) h = gl_fnv64(h, ver, strlen(ver));
    h = gl_fnv64(h, tag, strlen(tag));
    h = gl_fnv64(h, vt, strlen(vt));
    h = gl_fnv64(h, ft, strlen(ft));
    return h;
}
static int gl_prog_cache_load(GLuint p, uint64_t key) {
    FILE *fp;
    uint32_t magic;
    if (!sHasProgBin) return 0;
    fp = fopen("bt3_gl_progcache.bin", "rb");
    if (!fp) return 0;
    if (fread(&magic, 4, 1, fp) != 1 || magic != 0x32504C47u) { fclose(fp); return 0; }
    for (;;) {
        uint64_t ek; uint32_t fmt, len;
        if (fread(&ek, 8, 1, fp) != 1 || fread(&fmt, 4, 1, fp) != 1 || fread(&len, 4, 1, fp) != 1) break;
        if (len == 0 || len > (8u << 20)) break;
        if (ek == key) {
            void *buf = malloc(len);
            int ok = 0;
            if (buf && fread(buf, 1, len, fp) == len) {
                GLint linked = 0;
                glProgramBinary_(p, (GLenum)fmt, buf, (GLsizei)len);
                glGetProgramiv(p, GL_LINK_STATUS, &linked);
                ok = linked != 0;
            }
            free(buf);
            fclose(fp);
            if (!ok) {
                /* Driver or shader binary changed: purge stale cache file instead of letting broken entries
                   remain at the front and grow the file indefinitely on every boot. */
                remove("bt3_gl_progcache.bin");
            }
            return ok;
        }
        if (fseek(fp, (long)len, SEEK_CUR) != 0) break;
    }
    fclose(fp);
    return 0;
}
static void gl_prog_cache_save(GLuint p, uint64_t key) {
    GLint len = 0;
    GLsizei outLen = 0;
    GLenum fmt = 0;
    void *buf;
    FILE *fp;
    if (!sHasProgBin) return;
    glGetProgramiv(p, GL_PROGRAM_BINARY_LENGTH, &len);
    if (len <= 0 || len > (8 << 20)) return;
    buf = malloc((size_t)len);
    if (!buf) return;
    glGetProgramBinary_(p, len, &outLen, &fmt, buf);
    if (outLen > 0) {
        fp = fopen("bt3_gl_progcache.bin", "r+b");
        if (!fp) {
            fp = fopen("bt3_gl_progcache.bin", "wb");
            if (fp) { uint32_t magic = 0x32504C47u; fwrite(&magic, 4, 1, fp); }
        } else {
            fseek(fp, 0, SEEK_END);
        }
        if (fp) {
            uint32_t ufmt = (uint32_t)fmt, ulen = (uint32_t)outLen;
            fwrite(&key, 8, 1, fp);
            fwrite(&ufmt, 4, 1, fp);
            fwrite(&ulen, 4, 1, fp);
            fwrite(buf, 1, (size_t)outLen, fp);
            fclose(fp);
        }
    }
    free(buf);
}

static GLuint make_program(const unsigned char *vsrc, const unsigned char *fsrc, const char *tag, const char *const *samplers, int ns, int nodiscard) {
    char *vt = gl_translate((const char *)vsrc, 1, GL_ES || sAngleApi, 0, sHasClipControl), *ft = gl_translate((const char *)fsrc, 0, GL_ES || sAngleApi, nodiscard, sHasClipControl);
    GLuint p = glCreateProgram();
    GLint ok = 0, i;
    uint64_t pkey = sHasProgBin ? gl_prog_hash(vt, ft, tag) : 0;
    if (sHasProgBin && gl_prog_cache_load(p, pkey)) {
        sProgCacheHits++;
        free(vt); free(ft);
    } else {
        GLuint v = compile(GL_VERTEX_SHADER, vt, tag), f = compile(GL_FRAGMENT_SHADER, ft, tag);
        free(vt); free(ft);
        if (sHasProgBin && glProgramParameteri_ != NULL) {
            glProgramParameteri_(p, GL_PROGRAM_BINARY_RETRIEVABLE_HINT, GL_TRUE);
        }
        glAttachShader(p, v);
        glAttachShader(p, f);
        glLinkProgram(p);
        glGetProgramiv(p, GL_LINK_STATUS, &ok);
        if (!ok) {
            GLint n = 0;
            glGetProgramiv(p, GL_INFO_LOG_LENGTH, &n);
            char *log = malloc((size_t)n + 1);
            glGetProgramInfoLog(p, n, NULL, log);
            fprintf(stderr, "bt3: gl: %s link FAILED\n%s\n", tag, log);
            free(log);
#if GL_ES
            sGlFailed = 1;
            return 0;
#else
            exit(1);
#endif
        }
        glDeleteShader(v);
        glDeleteShader(f);
        if (sHasProgBin) {
            sProgCacheMisses++;
            gl_prog_cache_save(p, pkey);
        }
    }
    glUseProgram(p);
    for (i = 0; i < ns; i++) {
        glUniform1i(glGetUniformLocation(p, samplers[i]), i);
    }
    {   /* U (vertex programs' constants) -> binding 0; Params (draws' state) -> binding 1; never the same */
        GLuint idx = glGetUniformBlockIndex(p, "U");
        if (idx != GL_INVALID_INDEX) { glUniformBlockBinding(p, idx, 0); }
        idx = glGetUniformBlockIndex(p, "Params");
        if (idx != GL_INVALID_INDEX) { glUniformBlockBinding(p, idx, 1); }
    }
    return p;
}

static GLuint make_opt_program(const unsigned char *vsrc, const unsigned char *fsrc, const char *tag, const char *const *samplers, int ns) {
    int prevFail = sGlFailed;
    GLuint p;
    sGlFailed = 0;
    p = make_program(vsrc, fsrc, tag, samplers, ns, 0);
    if (sGlFailed) {
        if (p != 0) { glDeleteProgram(p); p = 0; }
    }
    sGlFailed = prevFail;
    return p;
}

static GLuint make_filter_program(const unsigned char *fsrc, const char *tag, const char *samplerName) {
#if GL_ES
    static const char *vs = "#version 320 es\nprecision highp float;\nout vec2 vUv;\nvoid main() {\n"
        "    vec2 p = vec2(gl_VertexID == 1 ? 3.0 : -1.0, gl_VertexID == 2 ? 3.0 : -1.0);\n"
        "    vUv = vec2((p.x + 1.0) * 0.5, (1.0 - p.y) * 0.5);\n"
        "    gl_Position = vec4(p, 0.0, 1.0);\n}\n";
#else
    static const char *vs = "#version 330 core\nout vec2 vUv;\nvoid main() {\n"
        "    vec2 p = vec2(gl_VertexID == 1 ? 3.0 : -1.0, gl_VertexID == 2 ? 3.0 : -1.0);\n"
        "    vUv = vec2((p.x + 1.0) * 0.5, (1.0 - p.y) * 0.5);\n"
        "    gl_Position = vec4(p, 0.0, 1.0);\n}\n";
#endif
    int prevFail = sGlFailed;
    char *ft = gl_translate((const char *)fsrc, 0, GL_ES, 0, sHasClipControl);
    GLuint p = glCreateProgram();
    GLint ok = 0;
    uint64_t pkey = sHasProgBin ? gl_prog_hash(vs, ft, tag) : 0;
    sGlFailed = 0;
    if (sHasProgBin && gl_prog_cache_load(p, pkey)) {
        sProgCacheHits++;
        free(ft);
    } else {
        GLuint v = compile(GL_VERTEX_SHADER, vs, tag);
        GLuint f = compile(GL_FRAGMENT_SHADER, ft, tag);
        free(ft);
        if (sGlFailed || v == 0 || f == 0) {
            if (v) glDeleteShader(v);
            if (f) glDeleteShader(f);
            glDeleteProgram(p);
            sGlFailed = prevFail;
            return 0;
        }
        if (sHasProgBin && glProgramParameteri_ != NULL) {
            glProgramParameteri_(p, GL_PROGRAM_BINARY_RETRIEVABLE_HINT, GL_TRUE);
        }
        glAttachShader(p, v);
        glAttachShader(p, f);
        glLinkProgram(p);
        glGetProgramiv(p, GL_LINK_STATUS, &ok);
        glDeleteShader(v);
        glDeleteShader(f);
        if (!ok) {
            glDeleteProgram(p);
            sGlFailed = prevFail;
            return 0;
        }
        if (sHasProgBin) {
            sProgCacheMisses++;
            gl_prog_cache_save(p, pkey);
        }
    }
    glUseProgram(p);
    glUniform1i(glGetUniformLocation(p, samplerName), 0);
    {
        GLuint idx = glGetUniformBlockIndex(p, "Params");
        if (idx != GL_INVALID_INDEX) { glUniformBlockBinding(p, idx, 1); }
    }
    sGlFailed = prevFail;
    return p;
}

/* The present: one textured full-screen triangle sampling the shown buffer's colour, drawn with the viewport
   set to the letterboxed rectangle. (A textured quad, as the OpenGL framebuffer guide does it, instead of a
   scaled/flipped blit.) */
static GLuint make_present_program(void) {
#if GL_ES
#define PRESENT_HEAD "#version 300 es\nprecision highp float;\n"
#else
#define PRESENT_HEAD "#version 330 core\n"
#endif
    static const char *vs = PRESENT_HEAD "out vec2 vUv;\nvoid main() {\n"
        "    vec2 p = vec2(gl_VertexID == 1 ? 3.0 : -1.0, gl_VertexID == 2 ? 3.0 : -1.0);\n"
        "    vUv = vec2((p.x + 1.0) * 0.5, (1.0 - p.y) * 0.5);\n"  /* y flipped: the scene's top row to the window's top */
        "    gl_Position = vec4(p, 0.0, 1.0);\n}\n";
    static const char *fs = PRESENT_HEAD "in vec2 vUv;\nout vec4 o;\nuniform sampler2D tex;\nuniform vec2 uvScale;\n"
        "void main() { o = texture(tex, vUv * uvScale); }\n";
    GLuint v = compile(GL_VERTEX_SHADER, vs, "present.vs"), f = compile(GL_FRAGMENT_SHADER, fs, "present.fs"), p;
    GLint ok = 0;
    p = glCreateProgram();
    glAttachShader(p, v);
    glAttachShader(p, f);
    glLinkProgram(p);
    glGetProgramiv(p, GL_LINK_STATUS, &ok);
    if (!ok) {
        fprintf(stderr, "bt3: gl: present link FAILED\n");
#if GL_ES
        sGlFailed = 1;
        return 0;
#else
        exit(1);
#endif
    }
    glDeleteShader(v);
    glDeleteShader(f);
    glUseProgram(p);
    glUniform1i(glGetUniformLocation(p, "tex"), 0);
    glUniform2f(glGetUniformLocation(p, "uvScale"), 512.0f / (float)sTW, 448.0f / (float)sTH);
    return p;
}

/* ---- state -------------------------------------------------------------------------------------- */
static SDL_Window *sWindow;
static SDL_GLContext sCtx;
static GLuint sMainProg[9]; /* gs.vert / vu0 / vu4 / vu6 + gs.frag; 4..7: the same with gsnz.frag (key bit 23); 8: gs.vert + gswb.frag (bit 25) */
extern int Port_Setting(const char *name, int def); /* plat_settings.c */
static GLuint sMainProgFetch[8]; /* the same for the draws that test the destination alpha, reading it from the frame buffer (sHasFetch) */
static int sHasFetch;     /* EXT_shader_framebuffer_fetch: no copy of the alpha bytes for TEST.DATE (tile-based GPUs keep their pass) */
static int sWantFetch;    /* the draw being set up tests the destination alpha */
static GLuint sMainProgNd[8]; /* the same with the fragment shader without its discards (pipeline key bit 27, as the Vulkan back end) */
static GLuint sMainProgFast[4]; /* Passada 2: specialized FP16 fast-path shader (gsfast.frag, key bit 30) */
static GLuint sOutlineProg, sKeyProg, sDclutProg, sPresentProg;
static GLuint sGradeProg, sAvgProg, sFilterPresentProg, sFilterSgsrProg;
static GLuint sGradeCopy, sGradeCopyFbo, sSmallAvg, sSmallAvgFbo, sBalance, sBalanceFbo;
static int sGradeCopyW, sGradeCopyH, sGlBalanceFresh = 1;
static int sGlHasAniso, sGlCurAniso = -1;
static const char *sGradeSamplers[3] = {"src", "depthTex", "balanceTex"};
static const char *sAvgSamplers[1] = {"src"};
#if GL_ES
#define GL_VBO_SLOTS 3
static GLuint sVaoGsRing[GL_VBO_SLOTS], sVaoVuRing[GL_VBO_SLOTS];
static GLuint sVboGsRing[GL_VBO_SLOTS], sVboVuRing[GL_VBO_SLOTS], sIboVuRing[GL_VBO_SLOTS];
static size_t sVboGsCap[GL_VBO_SLOTS], sVboVuCap[GL_VBO_SLOTS], sIboVuCap[GL_VBO_SLOTS];
static int sVboSlot;
#endif
static GLuint sVaoGs, sVaoVu, sVboGs, sVboVu, sIboVu;
static GLuint sSamplers[16];
static GLuint sWhite;
static GLuint sUboU, sUboParams;
typedef struct GlParams { int32_t mode[4]; float misc[4], rect[4], orig[4], extra[4]; } GlParams;
static unsigned char *sParamStaging, *sUStaging;
static size_t sParamCapacity, sUCapacity, sParamStride, sUStride;
static int sUniformBatch;
static uint32_t sParamDraw;
static GLuint sTgCol[MAX_TARGETS], sTgAux[MAX_TARGETS], sTgDep[MAX_TARGETS], sTgFbo[MAX_TARGETS];
/* the same target without its depth buffer: for the runs of draws that neither test nor write depth (most of a
   fight's: the effects' work buffers and the 2D), which a tiled GPU then neither loads nor stores (see gs_gpu.c) */
static GLuint sTgFboNd[MAX_TARGETS], sTgFboNoAux[MAX_TARGETS], sTgFboColOnly[MAX_TARGETS], sTgAuxFbo[MAX_TARGETS];
static GLuint sDateCopy, sAuxCopy;
static GLuint sDateCopyFbo, sAuxCopyFbo;
static GLuint sFbTex[2], sFbFbo[2];
static int sHasIndexed;
static const char *sGsSamplers[2] = {"tex", "dateTex"};
static const char *sOneSampler[1] = {"aux"};
static const char *sDclutSamplers[3] = {"depthTex", "auxTex", "clutTex"};

typedef struct Pipe { uint32_t key, bkey, wmask; int ztst, zwrite, topo, vu, fx, nd, nz, wb, shadow, fast; } Pipe;
static Pipe sPipes[1024];
static int sPipeCount;

static void target_ensure(int i);
static void target_drop(int i);
static void set_pipe(int pipe);
static void bind_target(int i, int clear, int nodepth, int noaux);

/* ---- the attachments of the shared targets ------------------------------------------------------ */
static void target_ensure(int i) {
    GLenum bufs[2] = {GL_COLOR_ATTACHMENT0, GL_COLOR_ATTACHMENT1};
    GLenum one[1] = {GL_COLOR_ATTACHMENT0};
    glGenTextures(1, &sTgCol[i]);
    glBindTexture(GL_TEXTURE_2D, sTgCol[i]);
    glTexImage2D(GL_TEXTURE_2D, 0, GL_RGBA8, sTW * SCALE, sTH * SCALE, 0, GL_RGBA, GL_UNSIGNED_BYTE, NULL);
    glGenTextures(1, &sTgAux[i]);
    glBindTexture(GL_TEXTURE_2D, sTgAux[i]);
    glTexImage2D(GL_TEXTURE_2D, 0, GL_R8, sTW * SCALE, sTH * SCALE, 0, GL_RED, GL_UNSIGNED_BYTE, NULL);
    glGenTextures(1, &sTgDep[i]);
    glBindTexture(GL_TEXTURE_2D, sTgDep[i]);
    glTexImage2D(GL_TEXTURE_2D, 0, GL_DEPTH32F_STENCIL8, sTW * SCALE, sTH * SCALE, 0,
                 GL_DEPTH_STENCIL, GL_FLOAT_32_UNSIGNED_INT_24_8_REV, NULL);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, GL_NEAREST);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MAG_FILTER, GL_NEAREST);
    glGenFramebuffers(1, &sTgFbo[i]);
    glBindFramebuffer(GL_FRAMEBUFFER, sTgFbo[i]);
    glFramebufferTexture2D(GL_FRAMEBUFFER, GL_COLOR_ATTACHMENT0, GL_TEXTURE_2D, sTgCol[i], 0);
    glFramebufferTexture2D(GL_FRAMEBUFFER, GL_COLOR_ATTACHMENT1, GL_TEXTURE_2D, sTgAux[i], 0);
    glFramebufferTexture2D(GL_FRAMEBUFFER, GL_DEPTH_STENCIL_ATTACHMENT, GL_TEXTURE_2D, sTgDep[i], 0);
    glDrawBuffers(2, bufs);
    if (glCheckFramebufferStatus(GL_FRAMEBUFFER) != GL_FRAMEBUFFER_COMPLETE) {
        fprintf(stderr, "bt3: gl: target %d framebuffer incomplete\n", i);
    }
    glGenFramebuffers(1, &sTgFboNd[i]);
    glBindFramebuffer(GL_FRAMEBUFFER, sTgFboNd[i]);
    glFramebufferTexture2D(GL_FRAMEBUFFER, GL_COLOR_ATTACHMENT0, GL_TEXTURE_2D, sTgCol[i], 0);
    glFramebufferTexture2D(GL_FRAMEBUFFER, GL_COLOR_ATTACHMENT1, GL_TEXTURE_2D, sTgAux[i], 0);
    glDrawBuffers(2, bufs);
    if (glCheckFramebufferStatus(GL_FRAMEBUFFER) != GL_FRAMEBUFFER_COMPLETE) {
        glDeleteFramebuffers(1, &sTgFboNd[i]);
        sTgFboNd[i] = 0; /* (the target is then always bound with its depth) */
    }
    glGenFramebuffers(1, &sTgFboNoAux[i]);
    glBindFramebuffer(GL_FRAMEBUFFER, sTgFboNoAux[i]);
    glFramebufferTexture2D(GL_FRAMEBUFFER, GL_COLOR_ATTACHMENT0, GL_TEXTURE_2D, sTgCol[i], 0);
    glFramebufferTexture2D(GL_FRAMEBUFFER, GL_DEPTH_STENCIL_ATTACHMENT, GL_TEXTURE_2D, sTgDep[i], 0);
    glDrawBuffers(1, one);
    if (glCheckFramebufferStatus(GL_FRAMEBUFFER) != GL_FRAMEBUFFER_COMPLETE) {
        glDeleteFramebuffers(1, &sTgFboNoAux[i]);
        sTgFboNoAux[i] = 0;
    }
    glGenFramebuffers(1, &sTgFboColOnly[i]);
    glBindFramebuffer(GL_FRAMEBUFFER, sTgFboColOnly[i]);
    glFramebufferTexture2D(GL_FRAMEBUFFER, GL_COLOR_ATTACHMENT0, GL_TEXTURE_2D, sTgCol[i], 0);
    glDrawBuffers(1, one);
    if (glCheckFramebufferStatus(GL_FRAMEBUFFER) != GL_FRAMEBUFFER_COMPLETE) {
        glDeleteFramebuffers(1, &sTgFboColOnly[i]);
        sTgFboColOnly[i] = 0;
    }
    glGenFramebuffers(1, &sTgAuxFbo[i]);
    glBindFramebuffer(GL_FRAMEBUFFER, sTgAuxFbo[i]);
    glFramebufferTexture2D(GL_FRAMEBUFFER, GL_COLOR_ATTACHMENT0, GL_TEXTURE_2D, sTgAux[i], 0);
    glReadBuffer(GL_COLOR_ATTACHMENT0);
    glDrawBuffers(1, one);
    glBindFramebuffer(GL_FRAMEBUFFER, 0);
}

static void target_drop(int i) {
    glDeleteTextures(1, &sTgCol[i]);
    glDeleteTextures(1, &sTgAux[i]);
    glDeleteTextures(1, &sTgDep[i]);
    glDeleteFramebuffers(1, &sTgFbo[i]);
    if (sTgFboNd[i] != 0) { glDeleteFramebuffers(1, &sTgFboNd[i]); }
    if (sTgFboNoAux[i] != 0) { glDeleteFramebuffers(1, &sTgFboNoAux[i]); }
    if (sTgFboColOnly[i] != 0) { glDeleteFramebuffers(1, &sTgFboColOnly[i]); }
    if (sTgAuxFbo[i] != 0) { glDeleteFramebuffers(1, &sTgAuxFbo[i]); }
    sTgCol[i] = sTgAux[i] = sTgDep[i] = sTgFbo[i] = sTgFboNd[i] = sTgFboNoAux[i] = sTgFboColOnly[i] = sTgAuxFbo[i] = 0;
}

static GsTex target_color(int i) { return (GsTex)sTgCol[i]; }
static GsTex target_aux(int i) { return (GsTex)sTgAux[i]; }
static GsTex target_depth(int i) { return (GsTex)sTgDep[i]; }

/* Makes a texture; its levels come with tex_upload. GL_TEXTURE_MAX_LEVEL bounds the chain so that a mipmapped
   replacement is complete even if the pack's chain stops short of 1x1. */
static GsTex tex_create(uint32_t w, uint32_t h, int format, int levels) {
    GLuint t;
    (void)w; (void)h; (void)format;
    glGenTextures(1, &t);
    glBindTexture(GL_TEXTURE_2D, t);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MAX_LEVEL, levels > 0 ? levels - 1 : 0);
    return (GsTex)t;
}

/* Uploads a level at once (GL has no upload queue; the pixels are copied). Takes ownership of px. */
static int tex_upload(GsTex handle, int level, uint32_t w, uint32_t h, int format, const void *px, uint32_t bytes) {
    GLuint t = (GLuint)handle;
    glBindTexture(GL_TEXTURE_2D, t);
    glPixelStorei(GL_UNPACK_ALIGNMENT, 1);
    if (format == GS_TEXFMT_RGBA8) {
        glTexImage2D(GL_TEXTURE_2D, level, GL_RGBA8, (GLsizei)w, (GLsizei)h, 0, GL_RGBA, GL_UNSIGNED_BYTE, px);
    } else {
        GLenum ifmt = format == GS_TEXFMT_BC1 ? GL_COMPRESSED_RGBA_S3TC_DXT1_EXT :
                      format == GS_TEXFMT_BC2 ? GL_COMPRESSED_RGBA_S3TC_DXT3_EXT :
                      format == GS_TEXFMT_ASTC4 ? 0x93B0 /* GL_COMPRESSED_RGBA_ASTC_4x4_KHR */ : GL_COMPRESSED_RGBA_S3TC_DXT5_EXT;
        glCompressedTexImage2D(GL_TEXTURE_2D, level, ifmt, (GLsizei)w, (GLsizei)h, 0, (GLsizei)bytes, px);
    }
    free((void *)px);
    return 1;
}

static void gl_ovl_ret_clear(void);
static void gl_ovl_drop(void);
static void tex_destroy(GsTex tex) { GLuint t = (GLuint)tex; gl_ovl_ret_clear(); glDeleteTextures(1, &t); }
static int tex_slots_left(void) { return 1 << 20; }
static GsTex white_tex(void) { return (GsTex)sWhite; }

static void copies_create(void) {
    GLenum one[1] = {GL_COLOR_ATTACHMENT0};
    glGenTextures(1, &sDateCopy);
    glBindTexture(GL_TEXTURE_2D, sDateCopy);
    glTexImage2D(GL_TEXTURE_2D, 0, GL_R8, sTW * SCALE, sTH * SCALE, 0, GL_RED, GL_UNSIGNED_BYTE, NULL);
    glGenFramebuffers(1, &sDateCopyFbo);
    glBindFramebuffer(GL_FRAMEBUFFER, sDateCopyFbo);
    glFramebufferTexture2D(GL_FRAMEBUFFER, GL_COLOR_ATTACHMENT0, GL_TEXTURE_2D, sDateCopy, 0);
    glDrawBuffers(1, one);
    glGenTextures(1, &sAuxCopy);
    glBindTexture(GL_TEXTURE_2D, sAuxCopy);
    glTexImage2D(GL_TEXTURE_2D, 0, GL_R8, sTW * SCALE, sTH * SCALE, 0, GL_RED, GL_UNSIGNED_BYTE, NULL);
    glGenFramebuffers(1, &sAuxCopyFbo);
    glBindFramebuffer(GL_FRAMEBUFFER, sAuxCopyFbo);
    glFramebufferTexture2D(GL_FRAMEBUFFER, GL_COLOR_ATTACHMENT0, GL_TEXTURE_2D, sAuxCopy, 0);
    glDrawBuffers(1, one);
    glBindFramebuffer(GL_FRAMEBUFFER, 0);
}

static void scale_changed(void) {
    int i;
    glFinish();
    for (i = 0; i < gsTargetCount; i++) {
        target_drop(i);
    }
    glDeleteTextures(1, &sDateCopy);
    glDeleteTextures(1, &sAuxCopy);
    if (sDateCopyFbo != 0) { glDeleteFramebuffers(1, &sDateCopyFbo); }
    if (sAuxCopyFbo != 0) { glDeleteFramebuffers(1, &sAuxCopyFbo); }
    sDateCopy = sAuxCopy = sDateCopyFbo = sAuxCopyFbo = 0;
    if (sGradeCopy != 0) { glDeleteTextures(1, &sGradeCopy); sGradeCopy = 0; }
    if (sGradeCopyFbo != 0) { glDeleteFramebuffers(1, &sGradeCopyFbo); sGradeCopyFbo = 0; }
    sGradeCopyW = sGradeCopyH = 0;
    gl_ovl_drop();
    copies_create();
}

/* ---- pipelines ---------------------------------------------------------------------------------- */
static void pipe_decode(Pipe *p, uint32_t key) {
    p->key = key;
    p->bkey = key & 0x3FF;
    p->ztst = (int)((key >> 10) & 3);
    p->zwrite = (int)((key >> 12) & 1);
    p->topo = (int)((key >> 13) & 3);
    p->vu = (int)((key >> 20) & 3);
    p->nz = (int)((key >> 23) & 1);
    p->wb = (int)((key >> 25) & 1);
    p->shadow = (int)((key >> 24) & 1);
    p->fx = (int)((key >> 22) & 1);
    p->wmask = (key >> 16) & 15;
    p->nd = (int)((key >> 27) & 1);
    p->fast = (int)((key >> 30) & 1);
}

static int pipe_get(uint32_t key) {
    int i;
    for (i = 0; i < sPipeCount; i++) {
        if (sPipes[i].key == key) { return i; }
    }
    if (sPipeCount == 1024) { return 0; }
    pipe_decode(&sPipes[sPipeCount], key);
    return sPipeCount++;
}

static GLuint sCurProgram;
static int sCurPipe = -1;
static GLuint sCurTex0, sCurTex1, sCurTex2;
static int sCurSamp0, sCurSamp1;
static int haveScissor = 0;
static int lastScissor[4];
static float lastBlendc = -1.0f;

static void apply_blend(uint32_t bkey) {
    int k[2] = {(int)((bkey >> 1) & 7), (int)((bkey >> 4) & 7)}, C = (int)((bkey >> 7) & 3), i;
    /* Use scalar GL_CONSTANT_ALPHA / GL_ONE_MINUS_CONSTANT_ALPHA (identical to CONSTANT_COLOR when
       glBlendColor(c,c,c,c)): fixes ARM Mali-G57 r40p0 GLES 3.2 driver bug where the pair
       (GL_CONSTANT_COLOR, GL_ONE_MINUS_CONSTANT_COLOR) fails to overwrite work buffers in GfxPost_DrawGlow! */
    GLenum fc = C == 0 ? GL_SRC_ALPHA : C == 1 ? GL_DST_ALPHA : GL_CONSTANT_ALPHA;
    GLenum fi = C == 0 ? GL_ONE_MINUS_SRC_ALPHA : C == 1 ? GL_ONE_MINUS_DST_ALPHA : GL_ONE_MINUS_CONSTANT_ALPHA;
    GLenum f[2];
    int enabled = (bkey & 1) != 0;
    if (sHasIndexed) {
        if (enabled) { glEnablei(GL_BLEND, 0); glDisablei(GL_BLEND, 1); } else { glDisablei(GL_BLEND, 0); glDisablei(GL_BLEND, 1); }
    } else if (enabled) {
        glEnable(GL_BLEND);
    } else {
        glDisable(GL_BLEND);
    }
    if (!enabled) { return; }
    for (i = 0; i < 2; i++) {
        f[i] = k[i] == 0 ? GL_ZERO : k[i] == 1 || k[i] == 5 ? GL_ONE : k[i] == 4 ? fi : fc;
    }
    if (bkey & (1u << 9)) {
        f[0] = GL_ONE; /* (the shader scaled the source by its alpha: gs_draw.c, blend_key) */
    }
    glBlendFuncSeparate(f[0], f[1], GL_ONE, GL_ZERO);
    glBlendEquationSeparate(k[0] == 3 ? GL_FUNC_REVERSE_SUBTRACT : k[1] == 3 ? GL_FUNC_SUBTRACT : GL_FUNC_ADD, GL_FUNC_ADD);
}

static void apply_masks(uint32_t wmask) {
    if (sHasIndexed) {
        glColorMaski(0, (wmask & GS_CC_R) != 0, (wmask & GS_CC_G) != 0, (wmask & GS_CC_B) != 0, (wmask & GS_CC_A) != 0);
        glColorMaski(1, (wmask & GS_CC_A) != 0, GL_FALSE, GL_FALSE, GL_FALSE);
    } else {
        glColorMask((wmask & GS_CC_R) != 0, (wmask & GS_CC_G) != 0, (wmask & GS_CC_B) != 0, (wmask & GS_CC_A) != 0);
    }
}

#if GL_ES
/* The uniform blocks: a fresh slice of a large buffer per draw, written without waiting (unsynchronized) and bound
   by range. Rewriting one small buffer for every draw (2 000 a fight frame) made a Mali GPU's driver copy or wait
   on the buffer each time: 2 to 3 pictures a second in a fight with OpenGL ES on a Mali-G52, 60 in the menus.
   The buffer is given fresh storage at each frame's start (ubo_frame), so nothing the GPU still reads is
   written over. */
#define UBO_RING (4 << 20)
#define GL_MAP_WRITE_BIT 0x0002
#define GL_MAP_INVALIDATE_RANGE_BIT 0x0004
#define GL_MAP_UNSYNCHRONIZED_BIT 0x0020
#define GL_MAP_PERSISTENT_BIT_EXT 0x0040
#define GL_MAP_COHERENT_BIT_EXT 0x0080
#define GL_SYNC_GPU_COMMANDS_COMPLETE 0x9117
#define GL_SYNC_FLUSH_COMMANDS_BIT 0x00000001
#define GL_WAIT_FAILED 0x911D
#define GL_UNIFORM_BUFFER_OFFSET_ALIGNMENT 0x8A34
static GLint sUboAlign = 256;
static GLintptr sUboOff[2];

/* The same, on drivers whose unsynchronized maps are slow or broken (ARMSX2's GPU driver table: every Mali OpenGL ES
   driver, "buffer streaming / unsynchronized mapping"): one buffer per block kind, mapped ONCE for good
   (EXT_buffer_storage, persistent and coherent) and written in order like a ring. It is cut into UBO_SEGS pieces;
   a fence goes in when the writing leaves a piece, and a piece is written again only after its fence has passed, so
   the GPU never reads a byte that is being overwritten. No map, unmap or orphan per draw. Setting "gl_persist":
   0 automatic (Mali and Adreno with EXT_buffer_storage), 1 always where the extension is, 2 never; BT3_GL_PERSIST=0/1.
   Adreno: the map per draw stalled the Adreno 650's driver (a fight at 2x: about 4 s a picture; with the ring 100 %
   speed, 14 ms of work a picture). Mali-G57 MC4: the same speed either way (92.5 % and 93.8 % at 2x). */
#define UBO_SEGS 8
#define UBO_SEG (1 << 20)
typedef struct __GLsync *GLsync_;
static void (*glBufferStorageEXT_)(GLenum, GLsizeiptr, const void *, GLbitfield);
static GLsync_ (*glFenceSync_)(GLenum, GLbitfield);
static GLenum (*glClientWaitSync_)(GLsync_, GLbitfield, uint64_t);
static void (*glDeleteSync_)(GLsync_);
static GLsync_ sVboFence[GL_VBO_SLOTS];
static struct { uint8_t *ptr; int seg; GLintptr off; GLsync_ fence[UBO_SEGS]; } sPer[2];
static int sPersist;
static unsigned sPersistWaits;

static void ubo_persist_init(GLuint bufU, GLuint bufP) {
    const char *r = (const char *)glGetString(GL_RENDERER);
    const char *e = getenv("BT3_GL_PERSIST");
    int want = Port_Setting("gl_persist", 0), tiled = r != NULL && (strstr(r, "Mali") != NULL || strstr(r, "Immortalis") != NULL ||
                                                                    strstr(r, "Adreno") != NULL);
    int on = e != NULL ? atoi(e) != 0 : want == 1 ? 1 : want == 2 ? 0 : tiled;
    GLuint bufs[2] = {bufU, bufP};
    int k;
    sPersist = 0;
    if (!on || !SDL_GL_ExtensionSupported("GL_EXT_buffer_storage")) {
        fprintf(stderr, "bt3: gl: uniform blocks: orphaned per frame%s\n", on ? " (no EXT_buffer_storage)" : "");
        return;
    }
    glBufferStorageEXT_ = (void (*)(GLenum, GLsizeiptr, const void *, GLbitfield))SDL_GL_GetProcAddress("glBufferStorageEXT");
    glFenceSync_ = (GLsync_ (*)(GLenum, GLbitfield))SDL_GL_GetProcAddress("glFenceSync");
    glClientWaitSync_ = (GLenum (*)(GLsync_, GLbitfield, uint64_t))SDL_GL_GetProcAddress("glClientWaitSync");
    glDeleteSync_ = (void (*)(GLsync_))SDL_GL_GetProcAddress("glDeleteSync");
    if (glBufferStorageEXT_ == NULL || glFenceSync_ == NULL || glClientWaitSync_ == NULL || glDeleteSync_ == NULL) {
        fprintf(stderr, "bt3: gl: uniform blocks: orphaned per frame (EXT_buffer_storage without its functions)\n");
        return;
    }
    while (glGetError() != 0) {} /* (errors left from before are not this one's) */
    for (k = 0; k < 2; k++) {
        /* (a buffer given its storage this way can never be given another: these two are made fresh for it) */
        glGenBuffers(1, &bufs[k]);
        glBindBuffer(GL_UNIFORM_BUFFER, bufs[k]);
        glBufferStorageEXT_(GL_UNIFORM_BUFFER, (GLsizeiptr)UBO_SEGS * UBO_SEG, NULL, GL_MAP_WRITE_BIT | GL_MAP_PERSISTENT_BIT_EXT | GL_MAP_COHERENT_BIT_EXT);
        sPer[k].ptr = (uint8_t *)glMapBufferRange(GL_UNIFORM_BUFFER, 0, (GLsizeiptr)UBO_SEGS * UBO_SEG,
                                                  GL_MAP_WRITE_BIT | GL_MAP_PERSISTENT_BIT_EXT | GL_MAP_COHERENT_BIT_EXT);
        sPer[k].seg = 0;
        sPer[k].off = 0;
        memset(sPer[k].fence, 0, sizeof(sPer[k].fence));
        if (sPer[k].ptr == NULL || glGetError() != 0) {
            fprintf(stderr, "bt3: gl: uniform blocks: the persistent buffer could not be made: orphaned per frame\n");
            for (int j = 0; j <= k; j++) {
                if (bufs[j] != 0) { glDeleteBuffers(1, &bufs[j]); }
            }
            sPer[0].ptr = sPer[1].ptr = NULL;
            while (glGetError() != 0) {}
            return;
        }
    }
    if (sUboU != 0) { glDeleteBuffers(1, &sUboU); }
    if (sUboParams != 0) { glDeleteBuffers(1, &sUboParams); }
    sUboU = bufs[0];
    sUboParams = bufs[1];
    glBindBufferBase(GL_UNIFORM_BUFFER, 0, sUboU);
    glBindBufferBase(GL_UNIFORM_BUFFER, 1, sUboParams);
    sPersist = 1;
    fprintf(stderr, "bt3: gl: uniform blocks: persistent ring (EXT_buffer_storage, %d x %d KB)\n", UBO_SEGS, UBO_SEG >> 10);
}

static void ubo_orphan(GLuint buf) {
    glBindBuffer(GL_UNIFORM_BUFFER, buf);
    glBufferData(GL_UNIFORM_BUFFER, UBO_RING, NULL, GL_STREAM_DRAW);
}
static void ubo_frame(void) {
    if (sPersist) {
        return; /* (the ring's fences keep what the GPU reads; nothing to do at a frame's start) */
    }
    ubo_orphan(sUboU);
    ubo_orphan(sUboParams);
    sUboOff[0] = sUboOff[1] = 0;
}
static void ubo_put_persist(int which, GLuint buf, GLuint binding, const void *p, size_t n, size_t block) {
    GLintptr off = (sPer[which].off + sUboAlign - 1) / sUboAlign * sUboAlign;
    int s = sPer[which].seg;
    if (off + (GLintptr)block > UBO_SEG) { /* this piece is full: fence it, go on to the next once the GPU is done with it */
        sPer[which].fence[s] = glFenceSync_(GL_SYNC_GPU_COMMANDS_COMPLETE, 0);
        s = (s + 1) % UBO_SEGS;
        if (sPer[which].fence[s] != NULL) {
            if (glClientWaitSync_(sPer[which].fence[s], GL_SYNC_FLUSH_COMMANDS_BIT, 2000000000ull) == GL_WAIT_FAILED) {
                fprintf(stderr, "bt3: gl: uniform ring: a fence failed\n");
            }
            glDeleteSync_(sPer[which].fence[s]);
            sPer[which].fence[s] = NULL;
            sPersistWaits++;
        }
        sPer[which].seg = s;
        off = 0;
    }
    memcpy(sPer[which].ptr + (GLintptr)s * UBO_SEG + off, p, n);
    glBindBufferRange(GL_UNIFORM_BUFFER, binding, buf, (GLintptr)s * UBO_SEG + off, (GLsizeiptr)block);
    sPer[which].off = off + (GLintptr)block;
}
static void ubo_put(int which, GLuint buf, GLuint binding, const void *p, size_t n, size_t block) {
    GLintptr off = (sUboOff[which] + sUboAlign - 1) / sUboAlign * sUboAlign;
    void *m;
    if (sPersist) {
        ubo_put_persist(which, buf, binding, p, n, block);
        return;
    }
    if (off + (GLintptr)block > UBO_RING) {
        ubo_orphan(buf);
        off = 0;
    }
    glBindBuffer(GL_UNIFORM_BUFFER, buf);
    m = glMapBufferRange(GL_UNIFORM_BUFFER, off, (GLsizeiptr)n, GL_MAP_WRITE_BIT | GL_MAP_INVALIDATE_RANGE_BIT | GL_MAP_UNSYNCHRONIZED_BIT);
    if (m != NULL) {
        memcpy(m, p, n);
        glUnmapBuffer(GL_UNIFORM_BUFFER);
    } else {
        glBufferSubData(GL_UNIFORM_BUFFER, off, (GLsizeiptr)n, p);
    }
    glBindBufferRange(GL_UNIFORM_BUFFER, binding, buf, off, (GLsizeiptr)block);
    sUboOff[which] = off + (GLintptr)block;
}
static void set_params(const void *p, size_t n) {
    size_t block = (n + 15u) & ~15u;
    if (block < 80u) { block = 80u; }
    ubo_put(1, sUboParams, 1, p, n, block);
}
static void set_uniform_u(const Vu0Uniform *u) {
    ubo_put(0, sUboU, 0, u, sizeof(Vu0Uniform), sizeof(Vu0Uniform));
}
#else
static void set_params(const void *p, size_t n) {
    if (sUniformBatch && n <= sizeof(GlParams)) {
        glBindBufferRange(GL_UNIFORM_BUFFER, 1, sUboParams, (GLintptr)(sParamDraw * sParamStride), sizeof(GlParams));
        return;
    }
    glBindBuffer(GL_UNIFORM_BUFFER, sUboParams);
    {
        size_t block = (n + 15u) & ~15u;
        if (block < sizeof(GlParams)) { block = sizeof(GlParams); }
        glBindBufferRange(GL_UNIFORM_BUFFER, 1, sUboParams, 0, (GLsizeiptr)block);
    }
    glBufferSubData(GL_UNIFORM_BUFFER, 0, (GLsizeiptr)n, p);
}

static void set_uniform_u(const Vu0Uniform *u) {
    if (sUniformBatch) {
        glBindBufferRange(GL_UNIFORM_BUFFER, 0, sUboU, (GLintptr)((u - gsVuUni) * sUStride), sizeof(Vu0Uniform));
        return;
    }
    glBindBuffer(GL_UNIFORM_BUFFER, sUboU);
    glBindBufferRange(GL_UNIFORM_BUFFER, 0, sUboU, 0, sizeof(Vu0Uniform));
    glBufferSubData(GL_UNIFORM_BUFFER, 0, sizeof(Vu0Uniform), u);
}
#endif

static void set_pipe(int pipe) {
    Pipe *p;
    if (pipe * 2 + sWantFetch == sCurPipe) { return; }
    sCurPipe = pipe * 2 + sWantFetch;
    p = &sPipes[pipe];
    {
        int pi = p->vu + (p->nz ? 4 : 0);
        GLuint prog = p->fx ? sDclutProg : p->fast && sMainProgFast[p->vu] != 0 ? sMainProgFast[p->vu] :
                      p->wb ? sMainProg[8] : sWantFetch && sMainProgFetch[pi] != 0 ? sMainProgFetch[pi] :
                      p->nd && sMainProgNd[pi] != 0 ? sMainProgNd[pi] : sMainProg[pi];
        if (sCurProgram != prog) { sCurProgram = prog; glUseProgram(prog); }
    }
    apply_blend(p->bkey);
    apply_masks(p->wmask);
    if (p->fx) {
        glDisable(GL_DEPTH_TEST);
        glDisable(GL_STENCIL_TEST);
        glDepthMask(GL_FALSE);
    } else {
        glEnable(GL_DEPTH_TEST);
        glDepthMask(p->zwrite ? GL_TRUE : GL_FALSE);
        glDepthFunc(p->ztst == 0 ? GL_NEVER : p->ztst == 1 ? GL_ALWAYS : p->ztst == 2 ? GL_GEQUAL : GL_GREATER);
        if (p->shadow) {
            glEnable(GL_STENCIL_TEST);
            glStencilFunc(GL_NOTEQUAL, sCurShadowRef, 0xff);
            glStencilOp(GL_KEEP, GL_KEEP, GL_REPLACE);
            glStencilMask(0xff);
        } else {
            glDisable(GL_STENCIL_TEST);
        }
    }
}

static void set_native(int effect) {
    sCurPipe = -1;
    glDisable(GL_DEPTH_TEST);
    glDisable(GL_STENCIL_TEST);
    glDepthMask(GL_FALSE);
    if (sHasIndexed) { glEnablei(GL_BLEND, 0); glDisablei(GL_BLEND, 1); } else { glEnable(GL_BLEND); }
    if (effect == 2) {
        glBlendFuncSeparate(GL_SRC_ALPHA, GL_ONE_MINUS_SRC_ALPHA, GL_ONE, GL_ZERO);
        glBlendEquationSeparate(GL_FUNC_ADD, GL_FUNC_ADD);
    } else {
        glBlendFuncSeparate(GL_ONE, GL_ONE, GL_ONE, GL_ZERO);
        glBlendEquationSeparate(GL_FUNC_REVERSE_SUBTRACT, GL_FUNC_ADD);
    }
    if (sHasIndexed) {
        glColorMaski(0, GL_TRUE, GL_TRUE, GL_TRUE, GL_FALSE);
        glColorMaski(1, GL_FALSE, GL_FALSE, GL_FALSE, GL_FALSE);
    } else {
        glColorMask(GL_TRUE, GL_TRUE, GL_TRUE, GL_FALSE);
    }
    if (sCurProgram != (effect == 2 ? sKeyProg : sOutlineProg)) {
        sCurProgram = effect == 2 ? sKeyProg : sOutlineProg;
        glUseProgram(sCurProgram);
    }
}

static void set_scissor(const int *sc) {
    if (!haveScissor || memcmp(sc, lastScissor, sizeof(lastScissor)) != 0) {
        glScissor(sc[0], sc[1], sc[2], sc[3]);
        memcpy(lastScissor, sc, sizeof(lastScissor));
        haveScissor = 1;
    }
}

static void set_textures(GLuint t0, int s0, GLuint t1, int s1, GLuint t2, int s2) {
    if (sCurTex0 != t0 || sCurSamp0 != s0) {
        glActiveTexture(GL_TEXTURE0);
        glBindTexture(GL_TEXTURE_2D, t0);
        glBindSampler(0, sSamplers[s0]);
        sCurTex0 = t0;
        sCurSamp0 = s0;
    }
    if (sCurTex1 != t1 || sCurSamp1 != s1) {
        glActiveTexture(GL_TEXTURE0 + 1);
        glBindTexture(GL_TEXTURE_2D, t1);
        glBindSampler(1, sSamplers[s1]);
        sCurTex1 = t1;
        sCurSamp1 = s1;
    }
    if (t2 != 0 && sCurTex2 != t2) {
        glActiveTexture(GL_TEXTURE0 + 2);
        glBindTexture(GL_TEXTURE_2D, t2);
        glBindSampler(2, sSamplers[6]);
        sCurTex2 = t2;
    }
}

static unsigned sBindN, sBlitN, sFrameN; /* the frames' target changes and copies since the last heartbeat (the log) */
static unsigned sNoDepthN, sNoAuxN; /* of those target changes, the ones bound without depth / without aux */
static int depthless = -1; /* framebuffers without depth where it is not used (the frame's replay) */
static int auxless = -1;
static uint8_t sGlAuxBegan[MAX_TARGETS];

static int gl_clear_draw(const GsDraw *d, float *depth) {
    static int on = -1;
    uint32_t key, j;
    const Vtx *v;
    float x0, y0, x1, y1, z;
    if (on < 0) { on = getenv("BT3_FAST_CLEAR") != NULL ? atoi(getenv("BT3_FAST_CLEAR")) : 1; }
    if (!on || d->native || d->vu || d->wall || d->mode[0] != 0 || d->mode[3] != 0 || d->misc[1] != 0.0f || d->misc[2] != 0.0f ||
        d->count != 6 || d->scissor[0] != 0 || d->scissor[1] != 0) {
        return 0;
    }
    key = sPipes[d->pipeline].key;
    if ((key & 0x3FFu) != 0 || ((key >> 10) & 3) != 1 || !((key >> 12) & 1) || ((key >> 16) & 0xF) != 0xF || ((key >> 20) & 3) != 0 ||
        (key & (1u << 24)) != 0) {
        return 0;
    }
    v = &gsVerts[d->first];
    z = v[0].z;
    x0 = y0 = 1e9f; x1 = y1 = -1e9f;
    for (j = 0; j < 6; j++) {
        if (v[j].r != 0 || v[j].g != 0 || v[j].b != 0 || v[j].a != 0 || v[j].z != z) { return 0; }
        if (v[j].x < x0) { x0 = v[j].x; } if (v[j].x > x1) { x1 = v[j].x; }
        if (v[j].y < y0) { y0 = v[j].y; } if (v[j].y > y1) { y1 = v[j].y; }
    }
    if (x0 != 0.0f || y0 != 0.0f || x1 < 512.0f || y1 < 448.0f ||
        x1 * (float)SCALE != (float)d->scissor[2] || y1 * (float)SCALE != (float)d->scissor[3] ||
        !(v[0].x != v[1].x || v[0].y != v[1].y) || (v[0].x == v[1].x && v[1].x == v[2].x) || (v[3].x == v[4].x && v[4].x == v[5].x)) {
        return 0;
    }
    {
        float a = 0.0f;
        int t;
        for (t = 0; t < 2; t++) {
            const Vtx *p = &v[t * 3];
            a += fabsf((p[1].x - p[0].x) * (p[2].y - p[0].y) - (p[2].x - p[0].x) * (p[1].y - p[0].y)) * 0.5f;
        }
        if (a != x1 * y1) { return 0; }
    }
    if (gsZMax > 0.0f && gsZMax < 2.0e7f) {
        float zn = floorf(z * gsZMax), zq = zn / gsZMax;
        *depth = zq > z ? (zn - 1.0f) / gsZMax : zq;
    } else {
        *depth = z;
    }
    return 1;
}

static void bind_target_clear_depth(int i, float clearDepth) {
    float col[4] = {0.0f, 0.0f, 0.0f, 0.0f}, aux[4] = {0.0f, 0.0f, 0.0f, 0.0f};
    if (getenv("BT3_GPU_MAGENTA") != NULL) { col[0] = 1.0f; col[2] = 1.0f; col[3] = 1.0f; }
    sBindN++;
    glBindFramebuffer(GL_FRAMEBUFFER, sTgFbo[i]);
    glViewport(0, 0, GS_W * SCALE, GS_H * SCALE);
    if (glInvalidateFramebuffer_ != NULL) {
        static const GLenum inv[3] = {GL_COLOR_ATTACHMENT0, GL_COLOR_ATTACHMENT1, GL_DEPTH_STENCIL_ATTACHMENT};
        glInvalidateFramebuffer_(GL_FRAMEBUFFER, 3, inv);
    }
    glDisable(GL_SCISSOR_TEST);
    if (sHasIndexed) { glColorMaski(0, GL_TRUE, GL_TRUE, GL_TRUE, GL_TRUE); glColorMaski(1, GL_TRUE, GL_TRUE, GL_TRUE, GL_TRUE); }
    else { glColorMask(GL_TRUE, GL_TRUE, GL_TRUE, GL_TRUE); }
    glDepthMask(GL_TRUE);
    glStencilMask(0xff);
    sCurPipe = -1;
    glClearBufferfv(GL_COLOR, 0, col);
    glClearBufferfv(GL_COLOR, 1, aux);
    glClearBufferfi(GL_DEPTH_STENCIL, 0, clearDepth, 0);
    sShadowRef[i] = 0;
    glEnable(GL_SCISSOR_TEST);
}

static void fx_draw(void) {
    glViewport(0, 0, sTW * SCALE, sTH * SCALE);
    glDrawArrays(GL_TRIANGLES, 0, 3);
    glViewport(0, 0, GS_W * SCALE, GS_H * SCALE);
}

static void bind_target(int i, int clear, int nodepth, int noaux) {
    GLuint fbo = sTgFbo[i];
    if (!clear) {
        if (nodepth && noaux && sTgFboColOnly[i] != 0) { fbo = sTgFboColOnly[i]; }
        else if (nodepth && sTgFboNd[i] != 0) { fbo = sTgFboNd[i]; }
        else if (noaux && sTgFboNoAux[i] != 0) { fbo = sTgFboNoAux[i]; }
    }
    sBindN++;
    glBindFramebuffer(GL_FRAMEBUFFER, fbo);
    glViewport(0, 0, GS_W * SCALE, GS_H * SCALE);
    if (clear) {
        /* as the Vulkan back end clears: colour and alpha 0 (alpha 1 only with the magenta aid), the alpha byte 0 */
        float col[4] = {0.0f, 0.0f, 0.0f, 0.0f}, aux[4] = {0.0f, 0.0f, 0.0f, 0.0f}, dep = 0.0f;
        if (getenv("BT3_GPU_MAGENTA") != NULL) { col[0] = 1.0f; col[2] = 1.0f; col[3] = 1.0f; }
        if (glInvalidateFramebuffer_ != NULL) {
            static const GLenum inv[3] = {GL_COLOR_ATTACHMENT0, GL_COLOR_ATTACHMENT1, GL_DEPTH_STENCIL_ATTACHMENT};
            glInvalidateFramebuffer_(GL_FRAMEBUFFER, 3, inv);
        }
        glDisable(GL_SCISSOR_TEST);
        /* a clear obeys the write masks of the draw before it: open them (the caller sets its pipeline again) */
        if (sHasIndexed) { glColorMaski(0, GL_TRUE, GL_TRUE, GL_TRUE, GL_TRUE); glColorMaski(1, GL_TRUE, GL_TRUE, GL_TRUE, GL_TRUE); }
        else { glColorMask(GL_TRUE, GL_TRUE, GL_TRUE, GL_TRUE); }
        glDepthMask(GL_TRUE);
        glStencilMask(0xff);
        sCurPipe = -1;
        glClearBufferfv(GL_COLOR, 0, col);
        glClearBufferfv(GL_COLOR, 1, aux);
        glClearBufferfi(GL_DEPTH_STENCIL, 0, dep, 0);
        sShadowRef[i] = 0;
        glEnable(GL_SCISSOR_TEST);
    }
}

void GsGl_Vsync(int on) { /* the settings window's "V-sync" */
    if (sCtx != NULL) {
        SDL_GL_SetSwapInterval(on != 0);
    }
}

static void draw_params(const GsDraw *d, GlParams *fu) {
    memset(fu, 0, sizeof(*fu));
    if (d->native) {
        float values[4] = {0};
        if (d->native == 3) { values[0] = (float)d->src; values[1] = d->misc[0]; }
        else {
            extern int Port_PageAspectMilli(void);
            values[0] = 1333.333f / (float)Port_PageAspectMilli() / (float)sTW;
            values[1] = 1.0f / (float)sTH;
            values[2] = 100.0f / 255.0f;
            values[3] = getenv("BT3_FX_DEBUG") != NULL ? 1.0f : 0.0f;
        }
        memcpy(fu, values, sizeof(values));
        return;
    }
    memcpy(fu->mode, d->mode, sizeof(fu->mode));
    memcpy(fu->misc, d->misc, sizeof(fu->misc));
    memcpy(fu->rect, d->rect, sizeof(fu->rect));
    memcpy(fu->orig, d->orig, sizeof(fu->orig));
    fu->extra[0] = d->vu ? (gsVuUni[d->uniform].misc[2] > 0.0f ? gsVuUni[d->uniform].misc[2] : 0.0f) : gsZMax;
    fu->extra[1] = (sPipes[d->pipeline].key & (1u << 9)) ? 1.0f : 0.0f;
    fu->extra[2] = d->portrait[0];
    fu->extra[3] = d->portrait[1];
}

/* One streamed upload per frame; binding a range does not overwrite constants
   still in use by earlier draws. Kept specific to ANGLE while it is validated. */
static void prepare_uniforms(void) {
    size_t pbytes = (size_t)gsDrawCount * sParamStride;
    size_t ubytes = (size_t)gsVuUniCount * sUStride;
    uint32_t n;
    sUniformBatch = 0;
#if GL_ES
    /* (OpenGL ES, Android: the uniform blocks go through their own ring (ubo_put), which does not use this batch. With
       EXT_buffer_storage the two buffers are immutable and persistently mapped: the glBufferData below unmapped them and
       the ring's next write crashed, ubo_put on Adreno at the first frames) */
    (void)pbytes; (void)ubytes; (void)n;
    return;
#endif
    if (getenv("BT4_GL_LEGACY_UNIFORMS") || !pbytes || !sParamStride) { return; }
    if (pbytes > sParamCapacity) {
        unsigned char *p = realloc(sParamStaging, pbytes);
        if (!p) { return; } sParamStaging = p; sParamCapacity = pbytes;
    }
    if (ubytes > sUCapacity) {
        unsigned char *p = realloc(sUStaging, ubytes);
        if (!p) { return; } sUStaging = p; sUCapacity = ubytes;
    }
    memset(sParamStaging, 0, pbytes);
    for (n = 0; n < gsDrawCount; n++) {
        if (gsDraws[n].native < 4) { draw_params(&gsDraws[n], (GlParams *)(sParamStaging + n * sParamStride)); }
    }
    glBindBuffer(GL_UNIFORM_BUFFER, sUboParams);
    glBufferData(GL_UNIFORM_BUFFER, (GLsizeiptr)pbytes, sParamStaging, GL_STREAM_DRAW);
    if (ubytes) {
        memset(sUStaging, 0, ubytes);
        for (n = 0; n < gsVuUniCount; n++) { memcpy(sUStaging + n * sUStride, &gsVuUni[n], sizeof(Vu0Uniform)); }
        glBindBuffer(GL_UNIFORM_BUFFER, sUboU);
        glBufferData(GL_UNIFORM_BUFFER, (GLsizeiptr)ubytes, sUStaging, GL_STREAM_DRAW);
    }
    sUniformBatch = 1;
}

/* ---- init --------------------------------------------------------------------------------------- */
/* The renderer cannot start: the context and the window go, so that the other renderer can make its own (gs_draw.c
   tries Vulkan next when the OpenGL one was only chosen in the settings). */
static void gl_give_up(void) {
    if (sCtx != NULL) {
        SDL_GL_MakeCurrent(sWindow, NULL);
        SDL_GL_DestroyContext(sCtx);
        sCtx = NULL;
    }
    if (sWindow != NULL) {
        GsDraw_WindowDestroy();
        sWindow = NULL;
    }
    sAngleApi = 0;
#ifndef __ANDROID__
    SDL_GL_UnloadLibrary();
#endif
}

static int gl_init_api(int api) {
    static const uint32_t white = 0xFFFFFFFFu;
    int i;
    if (getenv("BT3_GPU_BIG_TARGETS") != NULL) {
        sTW = sTH = 1024;
    }
    gsTargetW = sTW;
    gsTargetH = sTH;
    sAngleApi = api;
#if GL_ES
    (void)api;
    sAngleApi = 0;
    /* OpenGL ES 3.2. (On Android the context's kind is part of the window's EGL configuration: asked for first.) */
    SDL_GL_SetAttribute(SDL_GL_CONTEXT_PROFILE_MASK, SDL_GL_CONTEXT_PROFILE_ES);
    SDL_GL_SetAttribute(SDL_GL_CONTEXT_MAJOR_VERSION, 3);
    SDL_GL_SetAttribute(SDL_GL_CONTEXT_MINOR_VERSION, 2);
    SDL_GL_SetAttribute(SDL_GL_DEPTH_SIZE, 0);   /* (the window's own buffer is only presented to) */
    SDL_GL_SetAttribute(SDL_GL_STENCIL_SIZE, 0);
#elif defined(_WIN32)
    if (api) {
        char egl[2048], gles[2048];
        const char *base = SDL_GetBasePath();
        snprintf(egl, sizeof(egl), "%stbo/renderers/angle/bt4_egl.dll", base ? base : "");
        snprintf(gles, sizeof(gles), "%stbo/renderers/angle/av_libglesv2.dll", base ? base : "");
        SDL_SetHint(SDL_HINT_VIDEO_FORCE_EGL, "1");
        SDL_SetHint(SDL_HINT_OPENGL_LIBRARY, gles);
        SDL_SetHint(SDL_HINT_EGL_LIBRARY, egl);
        if (!SDL_Init(SDL_INIT_VIDEO)) { sAngleApi = 0; return 0; }
        SDL_EGL_SetAttributeCallbacks(angle_platform, NULL, NULL, NULL);
        SDL_GL_SetAttribute(SDL_GL_CONTEXT_MAJOR_VERSION, 3);
        SDL_GL_SetAttribute(SDL_GL_CONTEXT_MINOR_VERSION, 0);
        SDL_GL_SetAttribute(SDL_GL_CONTEXT_PROFILE_MASK, SDL_GL_CONTEXT_PROFILE_ES);
        SDL_GL_SetAttribute(SDL_GL_EGL_PLATFORM, 0x3202); /* EGL_PLATFORM_ANGLE_ANGLE */
    } else {
        if (!SDL_Init(SDL_INIT_VIDEO)) { return 0; }
        SDL_ResetHint(SDL_HINT_VIDEO_FORCE_EGL);
        SDL_ResetHint(SDL_HINT_OPENGL_LIBRARY);
        SDL_ResetHint(SDL_HINT_EGL_LIBRARY);
        SDL_EGL_SetAttributeCallbacks(NULL, NULL, NULL, NULL);
        SDL_GL_SetAttribute(SDL_GL_CONTEXT_PROFILE_MASK, SDL_GL_CONTEXT_PROFILE_CORE);
        SDL_GL_SetAttribute(SDL_GL_CONTEXT_MAJOR_VERSION, 3);
        SDL_GL_SetAttribute(SDL_GL_CONTEXT_MINOR_VERSION, 3);
        SDL_GL_SetAttribute(SDL_GL_EGL_PLATFORM, 0);
    }
#endif
    sWindow = GsDraw_WindowCreate(1);
    if (sWindow == NULL) { sAngleApi = 0; return 0; }
    if (getenv("BT3_GL_TRACE") != NULL) { fprintf(stderr, "gl: the window is there\n"); }
#if !GL_ES
    if (!api) {
        SDL_GL_SetAttribute(SDL_GL_CONTEXT_MAJOR_VERSION, 3);
        SDL_GL_SetAttribute(SDL_GL_CONTEXT_MINOR_VERSION, 3);
        SDL_GL_SetAttribute(SDL_GL_CONTEXT_PROFILE_MASK, SDL_GL_CONTEXT_PROFILE_CORE);
    }
#endif
    if (getenv("BT3_GPU_DEBUG") != NULL) { SDL_GL_SetAttribute(SDL_GL_CONTEXT_FLAGS, SDL_GL_CONTEXT_DEBUG_FLAG); }
    if (getenv("BT3_GL_TRACE") != NULL) { fprintf(stderr, "gl: window made, creating the context\n"); }
    sCtx = SDL_GL_CreateContext(sWindow);
    if (getenv("BT3_GL_TRACE") != NULL) { fprintf(stderr, "gl: context %p (%s)\n", (void *)sCtx, sCtx == NULL ? SDL_GetError() : "ok"); }
    if (sCtx == NULL || !SDL_GL_MakeCurrent(sWindow, sCtx)) {
        fprintf(stderr, "bt3: gl: no %s context: %s\n", GL_ES ? "OpenGL ES 3.2" : "GL 3.3 core", SDL_GetError());
        gl_give_up();
        return 0;
    }
#if GL_ES
    {   /* the present mode chosen for Vulkan, as near as GL has it: FIFO (VSync) waits for the screen, the others not */
        extern int Port_Setting(const char *name, int def);
        SDL_GL_SetSwapInterval(Port_Setting("present", 0) == 1 ? 1 : 0);
    }
#else
    SDL_GL_SetSwapInterval(Port_Setting("vsync", 0) != 0);
#endif
    if (getenv("BT3_GL_TRACE") != NULL) { fprintf(stderr, "gl: current, loading the functions\n"); }
    if (!load_gl()) { gl_give_up(); return 0; }
    glInvalidateFramebuffer_ = (void (*)(GLenum, GLsizei, const GLenum *))SDL_GL_GetProcAddress("glInvalidateFramebuffer");
#if GL_ES
    glFenceSync_ = (GLsync_ (*)(GLenum, GLbitfield))SDL_GL_GetProcAddress("glFenceSync");
    glClientWaitSync_ = (GLenum (*)(GLsync_, GLbitfield, uint64_t))SDL_GL_GetProcAddress("glClientWaitSync");
    glDeleteSync_ = (void (*)(GLsync_))SDL_GL_GetProcAddress("glDeleteSync");
#endif
    if (api && getenv("BT3_GL_DEBUG_MESSAGES")) {
        typedef void (SDLCALL *DebugMessage)(void (SDLCALL *)(unsigned,unsigned,unsigned,unsigned,int,const char *,const void *), const void *);
        DebugMessage callback = (DebugMessage)SDL_GL_GetProcAddress("glDebugMessageCallbackKHR");
        if (callback) { callback(gl_debug_message, NULL); glEnable(0x92E0); }
    }
    fprintf(stderr, "bt3: GL renderer: %s (%s)\n", (const char *)glGetString(GL_RENDERER), (const char *)glGetString(GL_VERSION));
    if (!api) { /* the meter's and the reports' name of the GPU (as the Vulkan back end prints it) */
        fprintf(stderr, "bt3: GPU renderer: opengl%s\n", GL_ES ? " es" : "");
    }
    if (api) {
        /* ES 3.0 exposes these through EXT_draw_buffers_indexed, not the ES
           3.2 core entry points. ANGLE exports both but validates them separately. */
        glEnablei = (void (*)(GLenum, GLuint))SDL_GL_GetProcAddress("glEnableiEXT");
        glDisablei = (void (*)(GLenum, GLuint))SDL_GL_GetProcAddress("glDisableiEXT");
        glColorMaski = (void (*)(GLuint, GLboolean, GLboolean, GLboolean, GLboolean))SDL_GL_GetProcAddress("glColorMaskiEXT");
        const char *renderer = (const char *)glGetString(GL_RENDERER);
        if (!renderer || !strstr(renderer, "Direct3D11") || !glEnablei || !glDisablei || !glColorMaski ||
            !SDL_GL_ExtensionSupported("GL_EXT_draw_buffers_indexed")) {
            fprintf(stderr, "bt3: requested D3D11 but ANGLE returned a different backend\n");
            SDL_GL_DestroyContext(sCtx); sCtx = NULL;
            GsDraw_WindowDestroy(); sWindow = NULL; sAngleApi = 0;
            SDL_GL_UnloadLibrary(); return 0;
        }
        fprintf(stderr, "bt3: GPU renderer: direct3d11 (ANGLE)\n");
    }
    {
        GLint alignment = 0;
        glGetIntegerv(0x8A34, &alignment); /* GL_UNIFORM_BUFFER_OFFSET_ALIGNMENT */
        if (alignment < 16) { alignment = 16; }
        sParamStride = (sizeof(GlParams) + alignment - 1) / alignment * alignment;
        sUStride = (sizeof(Vu0Uniform) + alignment - 1) / alignment * alignment;
    }
    sHasIndexed = glEnablei != NULL && glColorMaski != NULL;
    sConservativeDepth = api && SDL_GL_ExtensionSupported("GL_EXT_conservative_depth");
    glGetProgramBinary_ = (void (*)(GLuint, GLsizei, GLsizei *, GLenum *, void *))SDL_GL_GetProcAddress("glGetProgramBinary");
    glProgramBinary_ = (void (*)(GLuint, GLenum, const void *, GLsizei))SDL_GL_GetProcAddress("glProgramBinary");
    glProgramParameteri_ = (void (*)(GLuint, GLenum, GLint))SDL_GL_GetProcAddress("glProgramParameteri");
    {
        GLint nfmt = 0;
        if (glGetProgramBinary_ != NULL && glProgramBinary_ != NULL && getenv("BT3_GL_NOCACHE") == NULL) {
            glGetIntegerv(GL_NUM_PROGRAM_BINARY_FORMATS, &nfmt);
            sHasProgBin = nfmt > 0;
        }
    }
#if GL_ES
    glGetIntegerv(GL_UNIFORM_BUFFER_OFFSET_ALIGNMENT, &sUboAlign);
    if (sUboAlign <= 0 || sUboAlign > 4096) { sUboAlign = 256; }
#endif
    /* Depth as the Vulkan back end has it: clip-space z in 0..w stored as z / w, and (SDL GPU's default, depth
       clip off) nothing cut at the near and far planes, the depth clamped to 0..1 instead. */
#if GL_ES
    /* ES: glClipControlEXT and depth clamping only where the driver has the extensions (Mali mostly has neither:
       z is moved to GL's range in the shaders, and what comes nearer than the near plane is cut, as with the Vulkan
       renderer on GPUs without depth clamping) */
    if (getenv("BT3_GL_NOCLIPCONTROL") == NULL && SDL_GL_ExtensionSupported("GL_EXT_clip_control")) {
        glClipControl = (void (*)(GLenum, GLenum))SDL_GL_GetProcAddress("glClipControlEXT");
    }
    sHasClipControl = glClipControl != NULL;
    if (sHasClipControl) { glClipControl(GL_LOWER_LEFT, GL_ZERO_TO_ONE); }
    if (SDL_GL_ExtensionSupported("GL_EXT_depth_clamp")) { glEnable(GL_DEPTH_CLAMP); }
    gGsNoBcTextures = !SDL_GL_ExtensionSupported("GL_EXT_texture_compression_s3tc");
#if GL_ES
    {   /* ASTC LDR is part of OpenGL ES 3.2 (and KHR_texture_compression_astc_ldr before it): gs_astc.cpp's copies */
        extern int gGsAstcTextures;
        gGsAstcTextures = 1; /* (the context is OpenGL ES 3.2, which has ASTC LDR in its core) */
    }
#endif
    fprintf(stderr, "bt3: gl es: clip control %s, depth clamp %s, DXT textures %s\n", sHasClipControl ? "yes" : "no",
            SDL_GL_ExtensionSupported("GL_EXT_depth_clamp") ? "yes" : "no", gGsNoBcTextures ? "no (a pack's .dds are unpacked on the CPU)" : "yes");
#else
    if (getenv("BT3_GL_NOCLIPCONTROL") == NULL && SDL_GL_ExtensionSupported("GL_ARB_clip_control")) {
        glClipControl = (void (*)(GLenum, GLenum))SDL_GL_GetProcAddress("glClipControl");
    }
    if (api && SDL_GL_ExtensionSupported("GL_EXT_clip_control")) {
        glClipControl = (void (*)(GLenum, GLenum))SDL_GL_GetProcAddress("glClipControlEXT");
    }
    sHasClipControl = glClipControl != NULL;
    if (sHasClipControl) { glClipControl(GL_LOWER_LEFT, GL_ZERO_TO_ONE); }
    glEnable(GL_DEPTH_CLAMP);
#endif
    if (!sHasIndexed) { fprintf(stderr, "bt3: gl: no per-attachment blend/mask (GL 3.0 indexed): the aux byte may be wrong\n"); }

    sMainProg[0] = make_program(kGsVertGlsl, kGsFragGlsl, "gs", sGsSamplers, 2, 0);
    sMainProg[1] = make_program(kVu0VertGlsl, kGsFragGlsl, "vu0", sGsSamplers, 2, 0);
    sMainProg[2] = make_program(kVu4VertGlsl, kGsFragGlsl, "vu4", sGsSamplers, 2, 0);
    sMainProg[3] = make_program(kVu6VertGlsl, kGsFragGlsl, "vu6", sGsSamplers, 2, 0);
    sMainProg[4] = make_program(kGsVertGlsl, kGsnzFragGlsl, "gs nz", sGsSamplers, 2, 0);
    sMainProg[5] = make_program(kVu0VertGlsl, kGsnzFragGlsl, "vu0 nz", sGsSamplers, 2, 0);
    sMainProg[6] = make_program(kVu4VertGlsl, kGsnzFragGlsl, "vu4 nz", sGsSamplers, 2, 0);
    sMainProg[7] = make_program(kVu6VertGlsl, kGsnzFragGlsl, "vu6 nz", sGsSamplers, 2, 0);
    sMainProg[8] = make_program(kGsVertGlsl, kGswbFragGlsl, "gs wb", sGsSamplers, 2, 0);
    sOutlineProg = make_program(kFxVertGlsl, kOutlineFragGlsl, "outline", sOneSampler, 1, 0);
    sKeyProg = make_program(kFxVertGlsl, kAlphakeyFragGlsl, "alphakey", sOneSampler, 1, 0);
    sDclutProg = make_program(kFxVertGlsl, kDclutFragGlsl, "dclut", sDclutSamplers, 3, 0);
    /* the draws that never discard: a shader with `discard` in it keeps tile-based GPUs from dropping hidden pixels
       early (BT3_GPU_DISCARD=1: always the one with discard) */
    if (getenv("BT3_GPU_DISCARD") == NULL) {
        sMainProgNd[0] = make_program(kGsVertGlsl, kGsFragGlsl, "gs-nd", sGsSamplers, 2, 1);
        sMainProgNd[1] = make_program(kVu0VertGlsl, kGsFragGlsl, "vu0-nd", sGsSamplers, 2, 1);
        sMainProgNd[2] = make_program(kVu4VertGlsl, kGsFragGlsl, "vu4-nd", sGsSamplers, 2, 1);
        sMainProgNd[3] = make_program(kVu6VertGlsl, kGsFragGlsl, "vu6-nd", sGsSamplers, 2, 1);
        sMainProgNd[4] = make_program(kGsVertGlsl, kGsnzFragGlsl, "gs nz-nd", sGsSamplers, 2, 1);
        sMainProgNd[5] = make_program(kVu0VertGlsl, kGsnzFragGlsl, "vu0 nz-nd", sGsSamplers, 2, 1);
        sMainProgNd[6] = make_program(kVu4VertGlsl, kGsnzFragGlsl, "vu4 nz-nd", sGsSamplers, 2, 1);
        sMainProgNd[7] = make_program(kVu6VertGlsl, kGsnzFragGlsl, "vu6 nz-nd", sGsSamplers, 2, 1);
        sMainProgFast[0] = make_program(kGsVertGlsl, kGsfastFragGlsl, "gs-fast", sGsSamplers, 2, 1);
        sMainProgFast[1] = make_program(kVu0VertGlsl, kGsfastFragGlsl, "vu0-fast", sGsSamplers, 2, 1);
        sMainProgFast[2] = make_program(kVu4VertGlsl, kGsfastFragGlsl, "vu4-fast", sGsSamplers, 2, 1);
        sMainProgFast[3] = make_program(kVu6VertGlsl, kGsfastFragGlsl, "vu6-fast", sGsSamplers, 2, 1);
    }
    if (sHasProgBin) {
        fprintf(stderr, "bt3: gl: program binary cache: %d loaded, %d compiled\n", sProgCacheHits, sProgCacheMisses);
    }
#if GL_ES
    /* The destination alpha test (TEST.DATE: the HUD's bars, some of a stage's layers) read a copy of the alpha bytes,
       taken before each run of such draws: on a tile-based GPU (Mali) every copy ends the tiles' pass and starts
       another, and a fight with many of them ran at a fraction of its speed (50 passes a picture on a Mali-G52). With
       EXT_shader_framebuffer_fetch the shader reads the bytes where they are: no copy, no break.
       OFF unless asked for (setting "gl_fetch" = 1, or BT3_GL_FETCH=1; BT3_GL_NOFETCH=1 always off): on two Mali-G52
       (drivers r32p1 and r49p1, 0.7.0) it drew black blocks over the picture and then hung the GPU (no picture came
       back from the driver after 6 to 30 seconds). The copies are what 0.6.0 did. */
    if (getenv("BT3_GL_NOFETCH") == NULL &&
        (getenv("BT3_GL_FETCH") != NULL ? atoi(getenv("BT3_GL_FETCH")) != 0 : Port_Setting("gl_fetch", 0) != 0) &&
        SDL_GL_ExtensionSupported("GL_EXT_shader_framebuffer_fetch") && !sGlFailed) {
        static const unsigned char *const vs[4] = {kGsVertGlsl, kVu0VertGlsl, kVu4VertGlsl, kVu6VertGlsl};
        int k;
        sHasFetch = 1;
        for (k = 0; k < 8 && sHasFetch; k++) {
            sMainProgFetch[k] = make_program(vs[k & 3], k < 4 ? kGsFragGlsl : kGsnzFragGlsl, "fetch", sGsSamplers, 2, 2);
            sHasFetch = sMainProgFetch[k] != 0 && !sGlFailed;
        }
        if (!sHasFetch) {
            sGlFailed = 0; /* (only these could not be made: the copies are used) */
            memset(sMainProgFetch, 0, sizeof(sMainProgFetch));
        }
    }
    fprintf(stderr, "bt3: gl: destination alpha %s\n", sHasFetch ? "read from the frame buffer (framebuffer fetch)" : "from copies");
#endif
    sPresentProg = make_present_program();
    if (sGlFailed) {
        fprintf(stderr, "bt3: gl: the shaders could not be made: this renderer gives up\n");
        gl_give_up();
        return 0;
    }
    sGradeProg = make_opt_program(kFxVertGlsl, kGradeFragGlsl, "grade", sGradeSamplers, 3);
    sAvgProg = make_opt_program(kFxVertGlsl, kAvgFragGlsl, "avg", sAvgSamplers, 1);
    sFilterPresentProg = make_filter_program(kPresentFragGlsl, "filter-present", "src");
    sFilterSgsrProg = make_filter_program(kSgsrFragGlsl, "filter-sgsr", "ps0");
    fprintf(stderr, "bt3: gl: remaster/filters: grade=%s avg=%s present=%s sgsr=%s\n",
            sGradeProg ? "yes" : "no", sAvgProg ? "yes" : "no",
            sFilterPresentProg ? "yes" : "no", sFilterSgsrProg ? "yes" : "no");

#if GL_ES
    {
        int sl;
        for (sl = 0; sl < GL_VBO_SLOTS; sl++) {
            glGenBuffers(1, &sVboGsRing[sl]);
            glGenVertexArrays(1, &sVaoGsRing[sl]);
            glBindVertexArray(sVaoGsRing[sl]);
            glBindBuffer(GL_ARRAY_BUFFER, sVboGsRing[sl]);
            glEnableVertexAttribArray(0);
            glVertexAttribPointer(0, 3, GL_FLOAT, GL_FALSE, sizeof(Vtx), (void *)0);
            glEnableVertexAttribArray(1);
            glVertexAttribPointer(1, 4, GL_UNSIGNED_BYTE, GL_TRUE, sizeof(Vtx), (void *)12);
            glEnableVertexAttribArray(2);
            glVertexAttribPointer(2, 3, GL_FLOAT, GL_FALSE, sizeof(Vtx), (void *)16);
            glGenBuffers(1, &sVboVuRing[sl]);
            glGenVertexArrays(1, &sVaoVuRing[sl]);
            glBindVertexArray(sVaoVuRing[sl]);
            glBindBuffer(GL_ARRAY_BUFFER, sVboVuRing[sl]);
            for (i = 0; i < 3; i++) {
                glEnableVertexAttribArray((GLuint)i);
                glVertexAttribPointer((GLuint)i, 4, GL_FLOAT, GL_FALSE, 48, (void *)(uintptr_t)(i * 16));
            }
            glGenBuffers(1, &sIboVuRing[sl]);
            glBindBuffer(GL_ELEMENT_ARRAY_BUFFER, sIboVuRing[sl]);
        }
        glBindVertexArray(0);
        sVaoGs = sVaoGsRing[0]; sVaoVu = sVaoVuRing[0];
        sVboGs = sVboGsRing[0]; sVboVu = sVboVuRing[0]; sIboVu = sIboVuRing[0];
    }
#else
    glGenBuffers(1, &sVboGs);
    glBindBuffer(GL_ARRAY_BUFFER, sVboGs);
    glBufferData(GL_ARRAY_BUFFER, MAX_VERTS * sizeof(Vtx), NULL, GL_STREAM_DRAW);
    glGenVertexArrays(1, &sVaoGs);
    glBindVertexArray(sVaoGs);
    glBindBuffer(GL_ARRAY_BUFFER, sVboGs);
    glEnableVertexAttribArray(0);
    glVertexAttribPointer(0, 3, GL_FLOAT, GL_FALSE, sizeof(Vtx), (void *)0);
    glEnableVertexAttribArray(1);
    glVertexAttribPointer(1, 4, GL_UNSIGNED_BYTE, GL_TRUE, sizeof(Vtx), (void *)12);
    glEnableVertexAttribArray(2);
    glVertexAttribPointer(2, 3, GL_FLOAT, GL_FALSE, sizeof(Vtx), (void *)16);

    glGenBuffers(1, &sVboVu);
    glBindBuffer(GL_ARRAY_BUFFER, sVboVu);
    glBufferData(GL_ARRAY_BUFFER, MAX_VU_VERTS * 48, NULL, GL_STREAM_DRAW);
    glGenVertexArrays(1, &sVaoVu);
    glBindVertexArray(sVaoVu);
    glBindBuffer(GL_ARRAY_BUFFER, sVboVu);
    for (i = 0; i < 3; i++) {
        glEnableVertexAttribArray((GLuint)i);
        glVertexAttribPointer((GLuint)i, 4, GL_FLOAT, GL_FALSE, 48, (void *)(uintptr_t)(i * 16));
    }
    glGenBuffers(1, &sIboVu); /* the triangles' indices (gsVuIdx); the binding is part of the vertex array's state */
    glBindBuffer(GL_ELEMENT_ARRAY_BUFFER, sIboVu);
    glBufferData(GL_ELEMENT_ARRAY_BUFFER, MAX_VU_IDX * sizeof(uint32_t), NULL, GL_STREAM_DRAW);
    glBindVertexArray(0);
#endif

    glGenBuffers(1, &sUboU);
    glBindBuffer(GL_UNIFORM_BUFFER, sUboU);
    glBufferData(GL_UNIFORM_BUFFER, sizeof(Vu0Uniform), NULL, GL_DYNAMIC_DRAW);
    glBindBufferBase(GL_UNIFORM_BUFFER, 0, sUboU);
    glGenBuffers(1, &sUboParams);
    glBindBuffer(GL_UNIFORM_BUFFER, sUboParams);
    glBufferData(GL_UNIFORM_BUFFER, 1024, NULL, GL_DYNAMIC_DRAW);
    glBindBufferBase(GL_UNIFORM_BUFFER, 1, sUboParams);
#if GL_ES
    ubo_persist_init(sUboU, sUboParams);
    ubo_frame();
#endif

    {
        int wantAniso = Remaster_AnisoLevel();
        sGlHasAniso = SDL_GL_ExtensionSupported("GL_EXT_texture_filter_anisotropic") != 0;
        sGlCurAniso = wantAniso;
        for (i = 0; i < 16; i++) {
            int lin = (i & 1) != 0;
            glGenSamplers(1, &sSamplers[i]);
            glSamplerParameteri(sSamplers[i], GL_TEXTURE_MAG_FILTER, lin ? GL_LINEAR : GL_NEAREST);
            /* bit 3: a texture pack's replacement or Remaster mipmapped 3D texture */
            glSamplerParameteri(sSamplers[i], GL_TEXTURE_MIN_FILTER, (i & 8) ? GL_LINEAR_MIPMAP_LINEAR : (lin ? GL_LINEAR : GL_NEAREST));
            glSamplerParameteri(sSamplers[i], GL_TEXTURE_WRAP_S, (i & 2) ? GL_CLAMP_TO_EDGE : GL_REPEAT);
            glSamplerParameteri(sSamplers[i], GL_TEXTURE_WRAP_T, (i & 4) ? GL_CLAMP_TO_EDGE : GL_REPEAT);
            if ((i & 8) && sGlHasAniso && wantAniso > 1) {
                glSamplerParameteri(sSamplers[i], 0x84FE /* GL_TEXTURE_MAX_ANISOTROPY_EXT */, wantAniso);
            }
        }
    }
    glGenTextures(1, &sWhite);
    glBindTexture(GL_TEXTURE_2D, sWhite);
    glPixelStorei(GL_UNPACK_ALIGNMENT, 1);
    glTexImage2D(GL_TEXTURE_2D, 0, GL_RGBA8, 1, 1, 0, GL_RGBA, GL_UNSIGNED_BYTE, &white);
    copies_create();

    glDisable(GL_CULL_FACE);
    glEnable(GL_SCISSOR_TEST);
    glPixelStorei(GL_PACK_ALIGNMENT, 1);
    glViewport(0, 0, GS_W * SCALE, GS_H * SCALE);
    /* the overlay (F1's settings, the online window) here too: ImGui's OpenGL3 backend, with the context current */
    if (!Ui_Init(sWindow, NULL, (void *)sCtx, (const char *)glGetString(GL_RENDERER))) {
        fprintf(stderr, "bt3: gl: the settings window is not available\n");
    }
    return 1;
}

/* A strip of pre-rendered names (the added stages / songs) as a texture for the overlay (ui.cpp). */
unsigned GsGl_StripTexture(const void *rgba, int w, int h) {
    GLuint id = 0;
    glGenTextures(1, &id);
    glBindTexture(GL_TEXTURE_2D, id);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, GL_LINEAR);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MAG_FILTER, GL_LINEAR);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_S, GL_CLAMP_TO_EDGE);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_T, GL_CLAMP_TO_EDGE);
    glTexImage2D(GL_TEXTURE_2D, 0, GL_RGBA8, w, h, 0, GL_RGBA, GL_UNSIGNED_BYTE, rgba);
    return (unsigned)id;
}

void GsGl_StripTextureFree(unsigned id) {
    GLuint t = (GLuint)id;
    glDeleteTextures(1, &t);
}

/* The shown buffer's picture onto the window, letterboxed (the window's own framebuffer, not yet swapped). */
static void present_picture(int best) {
    glBindVertexArray(0);
    glBindFramebuffer(GL_FRAMEBUFFER, 0);
    {
        int sw, sh;
        SDL_GetWindowSize(sWindow, &sw, &sh);
        SDL_GetWindowSizeInPixels(sWindow, &sw, &sh); /* the drawable's real pixels (differs from the window on HiDPI / fullscreen) */
        glViewport(0, 0, sw, sh);
        glDisable(GL_SCISSOR_TEST);
        glClearColor(0.0f, 0.0f, 0.0f, 1.0f);
        glClear(GL_COLOR_BUFFER_BIT);
        glEnable(GL_SCISSOR_TEST);
        if (best >= 0 && gsTargets[best].cleared) {
            float want = (float)Port_PageAspectMilli() / 1000.0f;
            int w = sw, h = sh, dx, dy;
            if ((float)sw > (float)sh * want) { w = (int)((float)sh * want + 0.5f); } else { h = (int)((float)sw / want + 0.5f); }
            dx = (sw - w) / 2;
            dy = (sh - h) / 2;
#if GL_ES
            if (sh > sw + sw / 5) { /* portrait: the picture at the top (GL counts from the bottom) */
                dy = sh - h - sh / 16;
            }
#endif
            if (getenv("BT3_GS_VERBOSE") != NULL) {
                int ww, wh;
                SDL_GetWindowSize(sWindow, &ww, &wh);
                fprintf(stderr, "gl: present window %dx%d pixels %dx%d aspect %d -> picture %dx%d at (%d,%d)\n", ww, wh, sw, sh, Port_AspectMilli(), w, h, dx, dy);
            }
            {   /* where the picture is in the window, for the overlay's stage and song names (ui.cpp), counted from
                   the top as the overlay does */
                extern volatile int gUiPresentX, gUiPresentY, gUiPresentW, gUiPresentH;
                gUiPresentX = dx;
                gUiPresentY = sh - dy - h;
                gUiPresentW = w;
                gUiPresentH = h;
            }
            glViewport(dx, dy, w, h);
            glEnable(GL_SCISSOR_TEST);
            glScissor(dx, dy, w, h);
            glDisable(GL_DEPTH_TEST);
            glDisable(GL_BLEND);
            glColorMask(GL_TRUE, GL_TRUE, GL_TRUE, GL_TRUE);
            glBindVertexArray(sVaoGs); /* core profile needs a bound VAO to draw (the present uses no attributes) */
            glActiveTexture(GL_TEXTURE0);
            glBindTexture(GL_TEXTURE_2D, sTgCol[best]);
            glBindSampler(0, sSamplers[7]); /* linear, clamped */
            {
                float texW = (float)(sTW * SCALE), texH = (float)(sTH * SCALE);
                float inW = 512.0f * (float)SCALE, inH = 448.0f * (float)SCALE;
                if (gsFilter == 4 && sFilterSgsrProg != 0) {
                    struct { float info[4], region[4]; } g = {
                        {1.0f / texW, 1.0f / texH, texW, texH},
                        {inW / texW, inH / texH, 0.0f, 0.0f}
                    };
                    glUseProgram(sFilterSgsrProg);
                    set_params(&g, sizeof(g));
                } else if ((gsFilter == 1 || gsFilter == 2) && sFilterPresentProg != 0) {
                    struct { float tex[4], region[4]; int32_t mode[4]; } u = {
                        {1.0f / texW, 1.0f / texH, texW, texH},
                        {inW / texW, inH / texH, (float)w / inW, (float)h / inH},
                        {gsFilter, 0, 0, 0}
                    };
                    glUseProgram(sFilterPresentProg);
                    set_params(&u, sizeof(u));
                } else {
                    glUseProgram(sPresentProg);
                }
            }
            glDrawArrays(GL_TRIANGLES, 0, 3);
            glBindFramebuffer(GL_FRAMEBUFFER, 0);
        }
    }
}

static int sLastBest = -1; /* the target shown last (shown again while the game is paused) */
extern void GsGpu_PollEvents(void); /* gs_gpu.c */

#ifdef __ANDROID__
/* The log's heartbeat, as the Vulkan renderer's (gs_gpu.c): every 300 frames, what is drawn and how fast the game runs. */
static void gl_heartbeat(void) {
    extern unsigned gPortVBlanks;
    extern unsigned gPortLiveBlanks; /* plat_stub.c: the blanks the game went through in real time */
    static uint64_t lastNs, stopNs, prevNs;
    static unsigned lastBlank, lastFrame, stopBlanks, prevBlank;
    uint64_t now, ranNs;
    unsigned ranBlanks;
    extern int gPortInMenus; /* headless.c */
    extern int Port_Setting(const char *name, int def);
    static unsigned hbFrame = ~0u; /* (smooth motion shows a frame twice: one heartbeat for it) */
    now = SDL_GetTicksNS();
    /* no picture for over a second (the game paused under its menu, a loading, the app in the background): left out of
       the speed below, its time and whatever blanks went by in it */
    if (prevNs != 0 && now - prevNs > 1000000000ull) {
        stopNs += now - prevNs;
        stopBlanks += gPortLiveBlanks - prevBlank;
    }
    prevNs = now;
    prevBlank = gPortLiveBlanks;
    if (gGsFrame % 300 != 0 || gGsFrame == hbFrame || Port_Setting("perf_log", 1) == 0) {
        return;
    }
    hbFrame = gGsFrame;
    fprintf(stderr, "bt3: alive: frame %u, game blank %u, %u draws, %u vertices, %d targets, %d textures\n", gGsFrame, gPortVBlanks,
            gsDrawCount, gsVertCount + gsVuVertCount, gsTargetCount, gsTexCount);
    /* Counted in the blanks the game went through in real time (gPortLiveBlanks, as the meter): gPortVBlanks is part
       of the game's state, which an online session's end brings back from before it, and counts its untimed start-up
       and re-runs; a span over those read "speed 669%" (1.1.0) */
    ranNs = now > lastNs + stopNs ? now - lastNs - stopNs : 0;
    ranBlanks = gPortLiveBlanks - lastBlank > stopBlanks ? gPortLiveBlanks - lastBlank - stopBlanks : 0;
    if (lastNs != 0 && ranNs >= 100000000ull) {
        double secs = (double)ranNs / 1e9, bps = (double)ranBlanks / secs;
        fprintf(stderr, "bt3: speed %.0f%% (%.1f game blanks/s, %.1f pictures/s over %.1f s%s), OpenGL ES; per frame %.1f target changes, "
                        "%.1f copies, %.1f without depth\n", bps * 100.0 / 60.0, bps, (double)(gGsFrame - lastFrame) / secs, secs,
                Ui_Pauses() ? ", the menu was open" : gPortInMenus ? ", menus" : ", fight", sFrameN ? (double)sBindN / sFrameN : 0.0,
                sFrameN ? (double)sBlitN / sFrameN : 0.0, sFrameN ? (double)sNoDepthN / sFrameN : 0.0);
    }
    lastNs = now;
    lastBlank = gPortLiveBlanks;
    lastFrame = gGsFrame;
    stopNs = 0;
    stopBlanks = 0;
    sBindN = sBlitN = sFrameN = sNoDepthN = 0;
}
#endif

static uint32_t gl_pipe_key(int p) {
    return p >= 0 && p < sPipeCount ? sPipes[p].key : 0u;
}

static GLuint sGlOvlCol, sGlOvlAux, sGlOvlDateCopy;
static GLuint sGlOvlFbo, sGlOvlFboColOnly, sGlOvlAuxFbo, sGlOvlDateCopyFbo;
static int sGlOvlW, sGlOvlH;
#define MAX_GL_RET_OVL 4096
static GsDraw sGlRetOvlDraws[MAX_GL_RET_OVL];
static uint32_t sGlRetOvlCount;
static int sGlRetOvlTarget = -1, sGlRetOvlScale4 = 4, sGlRetOvlHasDate = 0;

static void gl_ovl_ret_clear(void) {
    sGlRetOvlCount = 0;
    sGlRetOvlTarget = -1;
}

static void gl_ovl_drop(void) {
    if (sGlOvlFbo != 0) { glDeleteFramebuffers(1, &sGlOvlFbo); sGlOvlFbo = 0; }
    if (sGlOvlFboColOnly != 0) { glDeleteFramebuffers(1, &sGlOvlFboColOnly); sGlOvlFboColOnly = 0; }
    if (sGlOvlAuxFbo != 0) { glDeleteFramebuffers(1, &sGlOvlAuxFbo); sGlOvlAuxFbo = 0; }
    if (sGlOvlDateCopyFbo != 0) { glDeleteFramebuffers(1, &sGlOvlDateCopyFbo); sGlOvlDateCopyFbo = 0; }
    if (sGlOvlCol != 0) { glDeleteTextures(1, &sGlOvlCol); sGlOvlCol = 0; }
    if (sGlOvlAux != 0) { glDeleteTextures(1, &sGlOvlAux); sGlOvlAux = 0; }
    if (sGlOvlDateCopy != 0) { glDeleteTextures(1, &sGlOvlDateCopy); sGlOvlDateCopy = 0; }
    sGlOvlW = sGlOvlH = 0;
    gl_ovl_ret_clear();
}

static int gl_ovl_ensure(int w, int h, int needDate) {
    GLenum one[1] = {GL_COLOR_ATTACHMENT0};
    GLenum two[2] = {GL_COLOR_ATTACHMENT0, GL_COLOR_ATTACHMENT1};
    if (w <= 0 || h <= 0) { return 0; }
    if (sGlOvlFboColOnly != 0 && sGlOvlW == w && sGlOvlH == h && (!needDate || (sGlOvlFbo != 0 && (sHasFetch || sGlOvlDateCopyFbo != 0)))) {
        return 1;
    }
    if (sGlOvlW != w || sGlOvlH != h) {
        int keepCnt = (int)sGlRetOvlCount, keepTgt = sGlRetOvlTarget;
        gl_ovl_drop();
        sGlRetOvlCount = (uint32_t)keepCnt;
        sGlRetOvlTarget = keepTgt;
    }
    if (sGlOvlCol == 0) {
        glGenTextures(1, &sGlOvlCol);
        glBindTexture(GL_TEXTURE_2D, sGlOvlCol);
        glTexImage2D(GL_TEXTURE_2D, 0, GL_RGBA8, w, h, 0, GL_RGBA, GL_UNSIGNED_BYTE, NULL);
        glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, GL_NEAREST);
        glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MAG_FILTER, GL_NEAREST);
        glGenFramebuffers(1, &sGlOvlFboColOnly);
        glBindFramebuffer(GL_FRAMEBUFFER, sGlOvlFboColOnly);
        glFramebufferTexture2D(GL_FRAMEBUFFER, GL_COLOR_ATTACHMENT0, GL_TEXTURE_2D, sGlOvlCol, 0);
        glDrawBuffers(1, one);
        if (glCheckFramebufferStatus(GL_FRAMEBUFFER) != GL_FRAMEBUFFER_COMPLETE) {
            glBindFramebuffer(GL_FRAMEBUFFER, 0);
            gl_ovl_drop();
            return 0;
        }
    }
    if (needDate && sGlOvlAux == 0) {
        glGenTextures(1, &sGlOvlAux);
        glBindTexture(GL_TEXTURE_2D, sGlOvlAux);
        glTexImage2D(GL_TEXTURE_2D, 0, GL_R8, w, h, 0, GL_RED, GL_UNSIGNED_BYTE, NULL);
        glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, GL_NEAREST);
        glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MAG_FILTER, GL_NEAREST);
        glGenFramebuffers(1, &sGlOvlFbo);
        glBindFramebuffer(GL_FRAMEBUFFER, sGlOvlFbo);
        glFramebufferTexture2D(GL_FRAMEBUFFER, GL_COLOR_ATTACHMENT0, GL_TEXTURE_2D, sGlOvlCol, 0);
        glFramebufferTexture2D(GL_FRAMEBUFFER, GL_COLOR_ATTACHMENT1, GL_TEXTURE_2D, sGlOvlAux, 0);
        glDrawBuffers(2, two);
        glGenFramebuffers(1, &sGlOvlAuxFbo);
        glBindFramebuffer(GL_FRAMEBUFFER, sGlOvlAuxFbo);
        glFramebufferTexture2D(GL_FRAMEBUFFER, GL_COLOR_ATTACHMENT0, GL_TEXTURE_2D, sGlOvlAux, 0);
        glDrawBuffers(1, one);
        if (!sHasFetch) {
            glGenTextures(1, &sGlOvlDateCopy);
            glBindTexture(GL_TEXTURE_2D, sGlOvlDateCopy);
            glTexImage2D(GL_TEXTURE_2D, 0, GL_R8, w, h, 0, GL_RED, GL_UNSIGNED_BYTE, NULL);
            glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, GL_NEAREST);
            glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MAG_FILTER, GL_NEAREST);
            glGenFramebuffers(1, &sGlOvlDateCopyFbo);
            glBindFramebuffer(GL_FRAMEBUFFER, sGlOvlDateCopyFbo);
            glFramebufferTexture2D(GL_FRAMEBUFFER, GL_COLOR_ATTACHMENT0, GL_TEXTURE_2D, sGlOvlDateCopy, 0);
            glDrawBuffers(1, one);
        }
    }
    glBindFramebuffer(GL_FRAMEBUFFER, 0);
    sGlOvlW = w;
    sGlOvlH = h;
    return 1;
}

static int gl_overlay_draw(uint32_t n, int target) {
    const GsDraw *d = &gsDraws[n];
    if (target < 0 || d->vu || d->target != target || !GsDraw_InOverlay(n)) {
        return 0;
    }
    return d->native == 0 || d->native == 5;
}

static void gl_overlay_replay_ret(int best) {
    extern volatile int gUiPresentX, gUiPresentY, gUiPresentW, gUiPresentH;
    int sw = 0, sh = 0, dx, dy, w, h, useDate;
    float recScale, kx, ky;
    uint32_t n;
    struct { int32_t mode[4]; float misc[4]; float rect[4]; float orig[4]; float extra[4]; } fu, lastFu;
    int haveFu = 0;

    if (best < 0 || sGlRetOvlCount == 0 || sGlRetOvlTarget != best || gUiPresentW <= 0 || gUiPresentH <= 0) {
        return;
    }
    SDL_GetWindowSizeInPixels(sWindow, &sw, &sh);
    dx = gUiPresentX;
    w = gUiPresentW;
    h = gUiPresentH;
    dy = sh - gUiPresentY - h;
    if (sw <= 0 || sh <= 0 || w <= 0 || h <= 0) {
        return;
    }
    useDate = sGlRetOvlHasDate;
    if (!gl_ovl_ensure(w, h, useDate)) {
        return;
    }
    recScale = (float)sGlRetOvlScale4 * 0.25f;
    if (recScale < 0.25f) { recScale = 1.0f; }
    kx = (float)w / 512.0f;
    ky = (float)h / 448.0f;

    glDisable(GL_SCISSOR_TEST);
    glBindFramebuffer(GL_READ_FRAMEBUFFER, 0);
    glReadBuffer(GL_BACK);
    glBindFramebuffer(GL_DRAW_FRAMEBUFFER, sGlOvlFboColOnly);
    glBlitFramebuffer(dx, dy, dx + w, dy + h, 0, h, w, 0, GL_COLOR_BUFFER_BIT, GL_NEAREST);

    glBindFramebuffer(GL_FRAMEBUFFER, useDate ? sGlOvlFbo : sGlOvlFboColOnly);
    if (useDate) {
        static const GLfloat zero[4] = {0.0f, 0.0f, 0.0f, 0.0f};
        glClearBufferfv(GL_COLOR, 1, zero);
    }
    glViewport(0, 0, (GLsizei)(1024.0f * kx + 0.5f), (GLsizei)(1024.0f * ky + 0.5f));
    glEnable(GL_SCISSOR_TEST);
    glDisable(GL_DEPTH_TEST);
    glDisable(GL_STENCIL_TEST);
    glDepthMask(GL_FALSE);
    glBindVertexArray(sVaoGs);
    sCurPipe = -1;
    sCurProgram = 0;
    sCurTex0 = sCurTex1 = sCurTex2 = 0;
    sCurSamp0 = sCurSamp1 = -1;
    haveScissor = 0;
    lastBlendc = -1.0f;

    for (n = 0; n < sGlRetOvlCount; n++) {
        const GsDraw *d = &sGlRetOvlDraws[n];
        int sc[4];
        float x0, y0, x1, y1;
        if (d->native == 5) {
            if (sHasFetch || !useDate || sGlOvlDateCopyFbo == 0) {
                continue;
            }
            glDisable(GL_SCISSOR_TEST);
            glBindFramebuffer(GL_READ_FRAMEBUFFER, sGlOvlAuxFbo);
            glBindFramebuffer(GL_DRAW_FRAMEBUFFER, sGlOvlDateCopyFbo);
            glBlitFramebuffer(0, 0, w, h, 0, 0, w, h, GL_COLOR_BUFFER_BIT, GL_NEAREST);
            glBindFramebuffer(GL_FRAMEBUFFER, sGlOvlFbo);
            glEnable(GL_SCISSOR_TEST);
            haveScissor = 0;
            continue;
        }
        sWantFetch = sHasFetch && useDate && d->misc[1] != 0.0f;
        set_pipe(d->pipeline);
        glDisable(GL_DEPTH_TEST);
        glDisable(GL_STENCIL_TEST);
        glDepthMask(GL_FALSE);
        memset(&fu, 0, sizeof(fu));
        memcpy(fu.mode, d->mode, sizeof(fu.mode));
        memcpy(fu.misc, d->misc, sizeof(fu.misc));
        memcpy(fu.rect, d->rect, sizeof(fu.rect));
        memcpy(fu.orig, d->orig, sizeof(fu.orig));
        if (fu.misc[3] != 0.0f) {
            fu.misc[3] = (fu.misc[3] > 0.0f ? 1.0f : -1.0f) * kx;
        }
        fu.extra[0] = gsZMax;
        fu.extra[1] = (sPipes[d->pipeline].key & (1u << 9)) ? 1.0f : 0.0f;
        if (d->portrait[1] != 0.0f) {
            fu.extra[2] = (d->portrait[0] / recScale) * kx;
            fu.extra[3] = (d->portrait[1] / recScale) * kx;
        }
        if (!haveFu || memcmp(&fu, &lastFu, sizeof(fu)) != 0) {
            set_params(&fu, sizeof(fu));
            memcpy(&lastFu, &fu, sizeof(fu));
            haveFu = 1;
        }
        set_textures((GLuint)d->tex, d->sampler, useDate && !sHasFetch ? sGlOvlDateCopy : sDateCopy, 6, 0, 6);
        if (d->blendc != lastBlendc) { glBlendColor(d->blendc, d->blendc, d->blendc, d->blendc); lastBlendc = d->blendc; }
        x0 = (float)d->scissor[0] / recScale * kx;
        y0 = (float)d->scissor[1] / recScale * ky;
        x1 = (float)(d->scissor[0] + d->scissor[2]) / recScale * kx;
        y1 = (float)(d->scissor[1] + d->scissor[3]) / recScale * ky;
        if (x0 < 0.0f) x0 = 0.0f;
        if (y0 < 0.0f) y0 = 0.0f;
        if (x1 > (float)w) x1 = (float)w;
        if (y1 > (float)h) y1 = (float)h;
        if (x1 <= x0 || y1 <= y0) { continue; }
        sc[0] = (int)x0;
        sc[1] = (int)y0;
        sc[2] = (int)(x1 + 0.999f) - sc[0];
        sc[3] = (int)(y1 + 0.999f) - sc[1];
        set_scissor(sc);
        glDrawArrays(sPipes[d->pipeline].topo == 0 ? GL_TRIANGLES : sPipes[d->pipeline].topo == 1 ? GL_LINES : GL_POINTS, (GLint)d->first, (GLsizei)d->count);
    }
    if (glInvalidateFramebuffer_ != NULL && useDate) {
        GLenum inv = GL_COLOR_ATTACHMENT1;
        glInvalidateFramebuffer_(GL_FRAMEBUFFER, 1, &inv);
    }
    glDisable(GL_SCISSOR_TEST);
    glBindFramebuffer(GL_READ_FRAMEBUFFER, sGlOvlFboColOnly);
    glReadBuffer(GL_COLOR_ATTACHMENT0);
    glBindFramebuffer(GL_DRAW_FRAMEBUFFER, 0);
    glBlitFramebuffer(0, h, w, 0, dx, dy, dx + w, dy + h, GL_COLOR_BUFFER_BIT, GL_NEAREST);
    glBindFramebuffer(GL_FRAMEBUFFER, 0);
}

/* While the game is paused (the settings window open, plat_stub.c): the last picture again with the window on it, and
   the window's events. 0: not this renderer, or nothing shown yet (the game goes on). */
int GsGl_PauseFrame(void) {
    if (sCtx == NULL || sLastBest < 0 || sLastBest >= gsTargetCount || sTgFbo[sLastBest] == 0) {
        return 0;
    }
    GsGpu_PollEvents();
    present_picture(sLastBest);
    gl_overlay_replay_ret(sLastBest);
    Ui_DrawGL();
    SDL_GL_SwapWindow(sWindow);
    SDL_Delay(8); /* (nothing moves behind the window: about 100 pictures a second are plenty, and spare the battery) */
    return 1;
}

static int gl_grade_ensure(int w, int h) {
    GLenum one[1] = {GL_COLOR_ATTACHMENT0};
    if (sGradeProg == 0) { return 0; }
    if (sGradeCopy == 0 || sGradeCopyW != w || sGradeCopyH != h) {
        if (sGradeCopy != 0) { glDeleteTextures(1, &sGradeCopy); sGradeCopy = 0; }
        if (sGradeCopyFbo != 0) { glDeleteFramebuffers(1, &sGradeCopyFbo); sGradeCopyFbo = 0; }
        glGenTextures(1, &sGradeCopy);
        glBindTexture(GL_TEXTURE_2D, sGradeCopy);
        glTexImage2D(GL_TEXTURE_2D, 0, GL_RGBA8, w, h, 0, GL_RGBA, GL_UNSIGNED_BYTE, NULL);
        glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, GL_LINEAR);
        glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MAG_FILTER, GL_LINEAR);
        glGenFramebuffers(1, &sGradeCopyFbo);
        glBindFramebuffer(GL_FRAMEBUFFER, sGradeCopyFbo);
        glFramebufferTexture2D(GL_FRAMEBUFFER, GL_COLOR_ATTACHMENT0, GL_TEXTURE_2D, sGradeCopy, 0);
        glDrawBuffers(1, one);
        if (glCheckFramebufferStatus(GL_FRAMEBUFFER) != GL_FRAMEBUFFER_COMPLETE) {
            glDeleteFramebuffers(1, &sGradeCopyFbo); sGradeCopyFbo = 0;
            glDeleteTextures(1, &sGradeCopy); sGradeCopy = 0;
            glBindFramebuffer(GL_FRAMEBUFFER, 0);
            return 0;
        }
        sGradeCopyW = w;
        sGradeCopyH = h;
    }
    if (sSmallAvg == 0) {
        glGenTextures(1, &sSmallAvg);
        glBindTexture(GL_TEXTURE_2D, sSmallAvg);
        glTexImage2D(GL_TEXTURE_2D, 0, GL_RGBA8, 64, 64, 0, GL_RGBA, GL_UNSIGNED_BYTE, NULL);
        glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, GL_LINEAR);
        glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MAG_FILTER, GL_LINEAR);
        glGenFramebuffers(1, &sSmallAvgFbo);
        glBindFramebuffer(GL_FRAMEBUFFER, sSmallAvgFbo);
        glFramebufferTexture2D(GL_FRAMEBUFFER, GL_COLOR_ATTACHMENT0, GL_TEXTURE_2D, sSmallAvg, 0);
        glDrawBuffers(1, one);
    }
    if (sBalance == 0) {
        glGenTextures(1, &sBalance);
        glBindTexture(GL_TEXTURE_2D, sBalance);
        glTexImage2D(GL_TEXTURE_2D, 0, GL_RGBA16F, 1, 1, 0, GL_RGBA, GL_HALF_FLOAT, NULL);
        glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, GL_NEAREST);
        glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MAG_FILTER, GL_NEAREST);
        glGenFramebuffers(1, &sBalanceFbo);
        glBindFramebuffer(GL_FRAMEBUFFER, sBalanceFbo);
        glFramebufferTexture2D(GL_FRAMEBUFFER, GL_COLOR_ATTACHMENT0, GL_TEXTURE_2D, sBalance, 0);
        glDrawBuffers(1, one);
        if (glCheckFramebufferStatus(GL_FRAMEBUFFER) != GL_FRAMEBUFFER_COMPLETE) {
            glBindTexture(GL_TEXTURE_2D, sBalance);
            glTexImage2D(GL_TEXTURE_2D, 0, GL_RGBA8, 1, 1, 0, GL_RGBA, GL_UNSIGNED_BYTE, NULL);
            glFramebufferTexture2D(GL_FRAMEBUFFER, GL_COLOR_ATTACHMENT0, GL_TEXTURE_2D, sBalance, 0);
        }
        sGlBalanceFresh = 1;
    }
    glBindFramebuffer(GL_FRAMEBUFFER, 0);
    return sGradeCopy != 0 && sBalance != 0;
}

/* ---- the frame ---------------------------------------------------------------------------------- */
static void frame_end(void) {
    SDL_Event ev;
    int cur = -1, best = -1, i;
    uint32_t n;
    GlParams fu, lastFu;
    int haveFu = 0, lastUniform = -1;

#ifdef __ANDROID__
    (void)ev;
    GsGpu_PollEvents(); /* gs_gpu.c: the same events as the Vulkan renderer (back key, START + SELECT, leaving) */
    gl_heartbeat();
#else
    GsGpu_TitlePoll();
    while (SDL_PollEvent(&ev)) {
        if (ev.type == SDL_EVENT_QUIT) { exit(0); }
        if (ev.type != SDL_EVENT_MOUSE_BUTTON_DOWN && GsDraw_FullscreenEvent(&ev)) continue;
        { extern void PortA11y_Event(const SDL_Event *ev); PortA11y_Event(&ev); } /* a11y.c: the repeat key and button */
        if (PortInput_Hotkey(&ev)) { Ui_Toggle(); continue; }
        if (Ui_Event(&ev)) { continue; }
        if (ev.type == SDL_EVENT_MOUSE_BUTTON_DOWN && GsDraw_FullscreenEvent(&ev)) continue;
        if (ev.type == SDL_EVENT_KEY_DOWN && ev.key.key == SDLK_ESCAPE) { if (!ev.key.repeat && !Ui_QuitAsk()) { exit(0); } /* (asks first) */ }
        if (ev.type == SDL_EVENT_KEY_DOWN && !ev.key.repeat && ev.key.key == SDLK_F9) { /* in-between pictures on / off */
            extern int gsInterp;
            extern void Port_SettingSave(const char *name, int value);
            extern void Port_SettingsWrite(void);
            static int was = 1; /* (the same setting as F1, Video, Smooth motion: off, or back to what it was) */
            if (gsInterp > 0) { was = gsInterp; gsInterp = 0; } else { gsInterp = was; }
            Port_SettingSave("interp", gsInterp);
            Port_SettingsWrite();
            fprintf(stderr, "bt3: smooth motion %s\n", gsInterp == 0 ? "off" : gsInterp == 1 ? "60" : gsInterp == 2 ? "120" : "240");
        }
    }
#endif
    if (getenv("BT3_GS_VERBOSE") != NULL && gGsFrame % 30 == 0) {
        fprintf(stderr, "gpu: frame %u: %u draws, %u vertices, %d targets, %d textures, %d pipelines, %u primitives of PS2-only passes dropped, %u native effects\n",
                gGsFrame, gsDrawCount, gsVertCount + gsVuVertCount, gsTargetCount, gsTexCount, sPipeCount, gsSkipped, gsNative);
    }
    if (getenv("BT3_GPU_CUT") != NULL && (int)gGsFrame == atoi(getenv("BT3_GPU_CUT")) && strchr(getenv("BT3_GPU_CUT"), ':') != NULL) {
        uint32_t c = (uint32_t)atoi(strchr(getenv("BT3_GPU_CUT"), ':') + 1);
        fprintf(stderr, "cut: frame %u has %u draws, keeping %u\n", gGsFrame, gsDrawCount, c < gsDrawCount ? c : gsDrawCount);
        if (c < gsDrawCount) { gsDrawCount = c; }
    }
    if (getenv("BT3_GPU_TAIL") != NULL && (int)gGsFrame == atoi(getenv("BT3_GPU_TAIL"))) {
        uint32_t k;
        for (k = gsDrawCount > 14 ? gsDrawCount - 14 : 0; k < gsDrawCount; k++) {
            const GsDraw *d = &gsDraws[k];
            fprintf(stderr, "tail: draw %u native %d target %d vu %d first %u count %u pipeline key %08x\n",
                    k, d->native, d->target, d->vu, d->first, d->count, d->native ? 0 : sPipes[d->pipeline].key);
        }
    }

#if GL_ES
    ubo_frame();
    sVboSlot = (sVboSlot + 1) % GL_VBO_SLOTS;
    if (sVboFence[sVboSlot] != NULL && glClientWaitSync_ != NULL) {
        glClientWaitSync_(sVboFence[sVboSlot], GL_SYNC_FLUSH_COMMANDS_BIT, 2000000000ull);
        glDeleteSync_(sVboFence[sVboSlot]);
        sVboFence[sVboSlot] = NULL;
    }
    sVaoGs = sVaoGsRing[sVboSlot]; sVaoVu = sVaoVuRing[sVboSlot];
    sVboGs = sVboGsRing[sVboSlot]; sVboVu = sVboVuRing[sVboSlot]; sIboVu = sIboVuRing[sVboSlot];
    if (gsVertCount != 0) {
        size_t need = (size_t)gsVertCount * sizeof(Vtx);
        glBindBuffer(GL_ARRAY_BUFFER, sVboGs);
        if (need > sVboGsCap[sVboSlot]) {
            size_t cap = sVboGsCap[sVboSlot] ? sVboGsCap[sVboSlot] : (256u << 10);
            while (cap < need) { cap *= 2; }
            glBufferData(GL_ARRAY_BUFFER, (GLsizeiptr)cap, NULL, GL_STREAM_DRAW);
            sVboGsCap[sVboSlot] = cap;
        }
        glBufferSubData(GL_ARRAY_BUFFER, 0, (GLsizeiptr)need, gsVerts);
    }
    if (gsVuVertCount != 0) {
        size_t need = (size_t)gsVuVertCount * 48;
        glBindBuffer(GL_ARRAY_BUFFER, sVboVu);
        if (need > sVboVuCap[sVboSlot]) {
            size_t cap = sVboVuCap[sVboSlot] ? sVboVuCap[sVboSlot] : (256u << 10);
            while (cap < need) { cap *= 2; }
            glBufferData(GL_ARRAY_BUFFER, (GLsizeiptr)cap, NULL, GL_STREAM_DRAW);
            sVboVuCap[sVboSlot] = cap;
        }
        glBufferSubData(GL_ARRAY_BUFFER, 0, (GLsizeiptr)need, gsVuVerts);
    }
    if (gsVuIdxCount != 0) {
        size_t need = (size_t)gsVuIdxCount * sizeof(uint32_t);
        glBindVertexArray(sVaoVu);
        if (need > sIboVuCap[sVboSlot]) {
            size_t cap = sIboVuCap[sVboSlot] ? sIboVuCap[sVboSlot] : (128u << 10);
            while (cap < need) { cap *= 2; }
            glBufferData(GL_ELEMENT_ARRAY_BUFFER, (GLsizeiptr)cap, NULL, GL_STREAM_DRAW);
            sIboVuCap[sVboSlot] = cap;
        }
        glBufferSubData(GL_ELEMENT_ARRAY_BUFFER, 0, (GLsizeiptr)need, gsVuIdx);
        glBindVertexArray(0);
    }
#else
    if (gsVertCount != 0) {
        glBindBuffer(GL_ARRAY_BUFFER, sVboGs);
        glBufferSubData(GL_ARRAY_BUFFER, 0, (GLsizeiptr)(gsVertCount * sizeof(Vtx)), gsVerts);
    }
    if (gsVuVertCount != 0) {
        glBindBuffer(GL_ARRAY_BUFFER, sVboVu);
        glBufferSubData(GL_ARRAY_BUFFER, 0, (GLsizeiptr)(gsVuVertCount * 48), gsVuVerts);
    }
    if (gsVuIdxCount != 0) {
        glBindVertexArray(sVaoVu);
        glBufferSubData(GL_ELEMENT_ARRAY_BUFFER, 0, (GLsizeiptr)(gsVuIdxCount * sizeof(uint32_t)), gsVuIdx);
        glBindVertexArray(0);
    }
#endif
    for (i = 0; i < 2; i++) {
        uint32_t *px, x, y, fbp = i ? 0x70 : 0;
        if (!(gGsFbUploads & (1u << i))) { continue; }
        if (sFbTex[i] == 0) {
            glGenTextures(1, &sFbTex[i]);
            glBindTexture(GL_TEXTURE_2D, sFbTex[i]);
            glTexImage2D(GL_TEXTURE_2D, 0, GL_RGBA8, sTW, sTH, 0, GL_RGBA, GL_UNSIGNED_BYTE, NULL);
            glGenFramebuffers(1, &sFbFbo[i]);
            glBindFramebuffer(GL_FRAMEBUFFER, sFbFbo[i]);
            glFramebufferTexture2D(GL_FRAMEBUFFER, GL_COLOR_ATTACHMENT0, GL_TEXTURE_2D, sFbTex[i], 0);
        }
        px = malloc((size_t)sTW * sTH * 4);
        if (px == NULL) {
            continue;
        }
        for (y = 0; y < (uint32_t)sTH; y++) {
            for (x = 0; x < (uint32_t)sTW; x++) {
                px[y * (uint32_t)sTW + x] = Gs_VramRead(fbp * 32, 8, 0, x, y) | 0xFF000000u;
            }
        }
        glBindTexture(GL_TEXTURE_2D, sFbTex[i]);
        glTexSubImage2D(GL_TEXTURE_2D, 0, 0, 0, sTW, sTH, GL_RGBA, GL_UNSIGNED_BYTE, px);
        free(px);
    }
    gGsFbUploads = 0;

    prepare_uniforms();
    glBindVertexArray(sVaoGs);
    GLuint drawVao = sVaoGs;
    sCurPipe = -1;
    sCurProgram = 0;
    sCurTex0 = sCurTex1 = sCurTex2 = 0;
    sCurSamp0 = sCurSamp1 = -1;
    haveScissor = 0;
    lastBlendc = -1.0f;
    /* The present draws its full-screen triangle with the scissor test off (see the end of this function); turn it
       back on for the frame's own draws, or every partial scissor (the split screen's halves, the HUD, the
       fighters' shadows) is ignored and the two views overlap across the whole screen. */
    glEnable(GL_SCISSOR_TEST);
    if (sGlHasAniso) {
        int wantAniso = Remaster_AnisoLevel();
        if (wantAniso != sGlCurAniso) {
            int val = wantAniso > 1 ? wantAniso : 1;
            for (i = 8; i < 16; i++) {
                glSamplerParameteri(sSamplers[i], 0x84FE /* GL_TEXTURE_MAX_ANISOTROPY_EXT */, val);
            }
            sGlCurAniso = wantAniso;
        }
    }
    if (depthless < 0) { /* BT3_GPU_DEPTHLESS=0/1, setting "depthless_passes" (0 automatic: on, 1 on, 2 off) */
        const char *e = getenv("BT3_GPU_DEPTHLESS");
        depthless = e != NULL ? atoi(e) != 0 : Port_Setting("depthless_passes", 0) != 2;
        fprintf(stderr, "bt3: gl: framebuffers without the depth buffer where it is not used: %s\n", depthless ? "on" : "off");
    }
    if (auxless < 0) {
        const char *e = getenv("BT3_GPU_AUXLESS");
        auxless = e != NULL ? atoi(e) != 0 : 1;
    }
    static uint8_t sGlAuxEverRead[MAX_TARGETS];
    int lastAuxRead[MAX_TARGETS], lastDepthRead[MAX_TARGETS];
    int curNoDepth = 0, curNoAux = 0;
    {
        int firstOrd[MAX_TARGETS];
        float ztmp;
        for (i = 0; i < MAX_TARGETS; i++) { lastAuxRead[i] = -1; lastDepthRead[i] = -1; firstOrd[i] = -1; }
        for (n = 0; n < gsDrawCount; n++) {
            const GsDraw *dd = &gsDraws[n];
            if (dd->target < 0 || dd->target >= MAX_TARGETS) { continue; }
            if (dd->native == 0 && firstOrd[dd->target] < 0) { firstOrd[dd->target] = (int)n; }
            if (dd->native == 4 || dd->native == 5) {
                lastAuxRead[dd->target] = (int)n;
                sGlAuxEverRead[dd->target] = 1;
            } else if (dd->native == 3 || dd->native == 6) {
                lastDepthRead[dd->target] = (int)n;
            } else if (!dd->native && dd->pipeline >= 0 && dd->pipeline < sPipeCount) {
                const Pipe *pq = &sPipes[dd->pipeline];
                if (!pq->fx && (pq->ztst != 1 || pq->zwrite || pq->shadow)) {
                    lastDepthRead[dd->target] = (int)n;
                }
            }
        }
        for (i = 0; i < MAX_TARGETS; i++) {
            if (firstOrd[i] < 0) { continue; }
            int began = gl_clear_draw(&gsDraws[firstOrd[i]], &ztmp);
            if (!(began && sGlAuxBegan[i])) {
                if (sGlAuxEverRead[i]) { lastAuxRead[i] = (int)gsDrawCount; }
                lastDepthRead[i] = (int)gsDrawCount;
            }
            sGlAuxBegan[i] = (uint8_t)began;
        }
    }
#define GL_DISCARD_TRANSIENT(tIdx, atDraw) do { \
    if (glInvalidateFramebuffer_ != NULL && (tIdx) >= 0 && (tIdx) < MAX_TARGETS) { \
        GLenum _inv[2]; GLsizei _ni = 0; \
        if (!curNoDepth && (int)(atDraw) >= lastDepthRead[(tIdx)]) { _inv[_ni++] = GL_DEPTH_STENCIL_ATTACHMENT; } \
        if (!curNoAux && (int)(atDraw) >= lastAuxRead[(tIdx)]) { _inv[_ni++] = GL_COLOR_ATTACHMENT1; } \
        if (_ni > 0) { glInvalidateFramebuffer_(GL_FRAMEBUFFER, _ni, _inv); } \
    } \
} while (0)
    int ovlTarget = -1, ovlHasDate = 0;
    if (gsDrawCount > 0) {
        ovlTarget = gGsMainFbp >= 0 ? GsDraw_TargetGet((uint32_t)gGsMainFbp, 0) : -1;
        GsDraw_PrepareNativeUi(ovlTarget, gl_pipe_key);
        if (ovlTarget >= 0 && (gsOverlayCount > 0 || gsOverlayOn) && gsVertCount > 0) {
            uint32_t cnt = 0;
            int ok = 1;
            for (n = 0; n < gsDrawCount; n++) {
                if (gl_overlay_draw(n, ovlTarget)) {
                    if (gsDraws[n].native == 5 || (!gsDraws[n].native && gsDraws[n].misc[1] != 0.0f)) {
                        ovlHasDate = 1;
                    }
                    if (cnt >= MAX_GL_RET_OVL) {
                        ok = 0;
                        break;
                    }
                    sGlRetOvlDraws[cnt++] = gsDraws[n];
                }
            }
            if (ok && cnt > 0) {
                sGlRetOvlCount = cnt;
                sGlRetOvlTarget = ovlTarget;
                sGlRetOvlScale4 = gsScale4;
                sGlRetOvlHasDate = ovlHasDate;
            } else {
                ovlTarget = -1;
                gl_ovl_ret_clear();
            }
        } else {
            ovlTarget = -1;
            gl_ovl_ret_clear();
        }
    }
    for (n = 0; n < gsDrawCount; n++) {
        const GsDraw *d = &gsDraws[n];
        if (ovlTarget >= 0 && gl_overlay_draw(n, ovlTarget)) {
            continue;
        }
        if (d->native) drawVao = 0;
        int shadowStart;
        sParamDraw = n;
        if (d->native >= 100) {
            if (sFbTex[d->native - 100] == 0) { continue; }
            glDisable(GL_SCISSOR_TEST); /* glBlitFramebuffer honours the scissor test: the copy must be whole */
            glBindFramebuffer(GL_READ_FRAMEBUFFER, sFbFbo[d->native - 100]);
            glBindFramebuffer(GL_DRAW_FRAMEBUFFER, sTgFboColOnly[d->target] != 0 ? sTgFboColOnly[d->target] : sTgFbo[d->target]);
            glBlitFramebuffer(0, 0, sTW, sTH, 0, 0, sTW * SCALE, sTH * SCALE, GL_COLOR_BUFFER_BIT, GL_LINEAR);
            glEnable(GL_SCISSOR_TEST);
            haveScissor = 0;
            gsTargets[d->target].cleared = 1;
            cur = -1;
            continue;
        }
        if (d->native == 5 || d->native == 4) {
            GLuint dstFbo = d->native == 5 ? sDateCopyFbo : sAuxCopyFbo;
            int rx = 0, ry = 0, rw = sTW * SCALE, rh = sTH * SCALE;
            if (!gsTargets[d->target].cleared) { continue; }
            /* the DATE copy: only what the draws that follow read (gs_draw.c); rows as in the Vulkan back end */
            if (d->native == 5 && (sHasFetch || !GsDraw_DateRegion(n, &rx, &ry, &rw, &rh))) { continue; } /* (fetch: no copy) */
            if (rx + rw > (int)(sTW * SCALE)) { rw = (int)(sTW * SCALE) - rx; }
            if (ry + rh > (int)(sTH * SCALE)) { rh = (int)(sTH * SCALE) - ry; }
            if (rw <= 0 || rh <= 0) { continue; }
            glDisable(GL_SCISSOR_TEST);
            glBindFramebuffer(GL_READ_FRAMEBUFFER, sTgAuxFbo[d->target]);
            glBindFramebuffer(GL_DRAW_FRAMEBUFFER, dstFbo);
            glBlitFramebuffer(rx, ry, rx + rw, ry + rh, rx, ry, rx + rw, ry + rh, GL_COLOR_BUFFER_BIT, GL_NEAREST);
            sBlitN++;
            glEnable(GL_SCISSOR_TEST);
            haveScissor = 0;
            cur = -1;
            continue;
        }
        if (d->native == 3) {
            float params[4] = {(float)d->src, d->misc[0], 0.0f, 0.0f};
            if (!gsTargets[d->target].cleared) { continue; }
            bind_target(d->target, 0, 1, 0);
            cur = -1;
            sWantFetch = 0;
            set_pipe(d->pipeline);
            set_textures(sTgDep[d->target], 6, sAuxCopy, 6, (GLuint)d->tex, 6);
            set_params(params, 16);
            haveFu = 0; /* the Params block now holds this pass's: the next primitive sends its own again */
            if (d->blendc != lastBlendc) { glBlendColor(d->blendc, d->blendc, d->blendc, d->blendc); lastBlendc = d->blendc; }
            set_scissor(d->scissor);
            fx_draw();
            continue;
        }
        if (d->native == 6) {
            int w = sTW * SCALE, h = sTH * SCALE;
            int cw = 512 * SCALE, ch = 448 * SCALE;
            if (!gsTargets[d->target].cleared) { continue; }
            if (cw > w) cw = w;
            if (ch > h) ch = h;
            if (gl_grade_ensure(w, h)) {
                float params[28 + GS_LIGHTS * 8];
                if (cur >= 0) { GL_DISCARD_TRANSIENT(cur, (int)n); }
                cur = -1;
                glDisable(GL_SCISSOR_TEST);
                glBindFramebuffer(GL_READ_FRAMEBUFFER, sTgFboColOnly[d->target] != 0 ? sTgFboColOnly[d->target] : sTgFbo[d->target]);
                glBindFramebuffer(GL_DRAW_FRAMEBUFFER, sGradeCopyFbo);
                glBlitFramebuffer(0, 0, cw, ch, 0, 0, cw, ch, GL_COLOR_BUFFER_BIT, GL_NEAREST);
                sBlitN++;
                if (sAvgProg != 0 && sSmallAvgFbo != 0 && (d->mode[0] > 0 || gDrGradeR0[1] > 0.01f) && (sGlBalanceFresh || (gGsFrame & 7u) == 0u)) {
                    float lod[4] = {0.0f, 1.0f, 1.0f, 0.0f};
                    glBindFramebuffer(GL_DRAW_FRAMEBUFFER, sSmallAvgFbo);
                    glBlitFramebuffer(0, 0, cw, ch, 0, 0, 64, 64, GL_COLOR_BUFFER_BIT, GL_LINEAR);
                    glBindFramebuffer(GL_FRAMEBUFFER, sBalanceFbo);
                    glViewport(0, 0, 1, 1);
                    glDisable(GL_DEPTH_TEST);
                    glDisable(GL_STENCIL_TEST);
                    glColorMask(GL_TRUE, GL_TRUE, GL_TRUE, GL_TRUE);
                    if (sGlBalanceFresh) {
                        glDisable(GL_BLEND);
                    } else {
                        glEnable(GL_BLEND);
                        glBlendEquationSeparate(GL_FUNC_ADD, GL_FUNC_ADD);
                        glBlendFuncSeparate(GL_CONSTANT_ALPHA, GL_ONE_MINUS_CONSTANT_ALPHA, GL_CONSTANT_ALPHA, GL_ONE_MINUS_CONSTANT_ALPHA);
                        glBlendColor(0.0f, 0.0f, 0.0f, 0.30f);
                    }
                    glUseProgram(sAvgProg);
                    sCurProgram = sAvgProg;
                    sCurPipe = -1;
                    set_textures(sSmallAvg, 7, 0, 6, 0, 6);
                    set_params(lod, sizeof(lod));
                    fx_draw();
                    sGlBalanceFresh = 0;
                    lastBlendc = -1.0f;
                }
                bind_target(d->target, 0, 1, 1);
                glViewport(0, 0, w, h);
                glEnable(GL_SCISSOR_TEST);
                glScissor(0, 0, cw, ch);
                glDisable(GL_DEPTH_TEST);
                glDisable(GL_STENCIL_TEST);
                glDisable(GL_BLEND);
                glColorMask(GL_TRUE, GL_TRUE, GL_TRUE, GL_TRUE);
                glUseProgram(sGradeProg);
                sCurProgram = sGradeProg;
                sCurPipe = -1;
                set_textures(sGradeCopy, 7, sTgDep[d->target], 6, sBalance, 6);
                memcpy(params, d->misc, sizeof(float) * 4);
                memcpy(params + 4, d->rect, sizeof(float) * 4);
                memcpy(params + 8, d->orig, sizeof(float) * 4);
                params[12] = d->blendc;
                params[13] = (float)d->mode[0] / 100.0f;
                params[14] = (float)d->mode[1] / 100.0f;
                {
                    int set = d->src >= 0 && d->src < GS_LIGHT_SETS ? d->src : 0;
                    int ln = gsGradeLightCount[set];
                    params[15] = (float)ln;
                    for (int li = 0; li < GS_LIGHTS; li++) {
                        const GsLight *l = &gsGradeLights[set][li];
                        float *o = params + 16 + li * 8;
                        if (li >= ln) { memset(o, 0, sizeof(float) * 8); continue; }
                        o[0] = l->x; o[1] = l->y; o[2] = l->rad; o[3] = l->z;
                        o[4] = l->r; o[5] = l->g; o[6] = l->b; o[7] = l->w;
                    }
                    memcpy(params + 16 + GS_LIGHTS * 8, gDrGradeR0, sizeof(float) * 4);
                    memcpy(params + 20 + GS_LIGHTS * 8, gDrGradeR1, sizeof(float) * 4);
                    params[24 + GS_LIGHTS * 8] = 512.0f / (float)sTW;
                    params[25 + GS_LIGHTS * 8] = 448.0f / (float)sTH;
                    params[26 + GS_LIGHTS * 8] = (float)sTW;
                    params[27 + GS_LIGHTS * 8] = (float)sTH;
                }
                set_params(params, sizeof(params));
                haveFu = 0;
                haveScissor = 0;
                fx_draw();
            }
            continue;
        }
        if (d->native) {
            float params[4];
            if (!gsTargets[d->target].cleared) { continue; }
            bind_target(d->target, 0, 1, 1);
            cur = -1;
            set_native(d->native);
            set_textures(sAuxCopy, 6, 0, 6, 0, 6);
            extern int Port_PageAspectMilli(void); /* plat_stub.c: the shape of the page shown now */
            params[0] = 1333.333f / (float)Port_PageAspectMilli() / (float)sTW; /* one PS2 pixel across, as wide as at 4:3 (outline.frag) */
            params[1] = 1.0f / (float)sTH;
            params[2] = 100.0f / 255.0f;
            params[3] = getenv("BT3_FX_DEBUG") != NULL ? 1.0f : 0.0f;
            set_params(params, 16);
            haveFu = 0;
            set_scissor(d->scissor);
            fx_draw();
            continue;
        }
        {
            float clearDepth;
            if (gl_clear_draw(d, &clearDepth)) {
                bind_target_clear_depth(d->target, clearDepth);
                gsTargets[d->target].cleared = 1;
                cur = d->target;
                haveFu = 0;
                sCurPipe = -1;
                haveScissor = 0;
                continue;
            }
        }
        /* an ordinary primitive */
        shadowStart = sPipes[d->pipeline].shadow &&
            (n == 0 || gsDraws[n - 1].native || gsDraws[n - 1].target != d->target ||
             !sPipes[gsDraws[n - 1].pipeline].shadow);
        if (cur != d->target) {
            int nodepth = 0, noaux = 0;
            if (gsTargets[d->target].cleared) {
                uint32_t j;
                nodepth = depthless;
                noaux = auxless;
                for (j = n; (nodepth || noaux) && j < gsDrawCount && gsDraws[j].target == d->target &&
                            !gsDraws[j].native; j++) {
                    const Pipe *q = &sPipes[gsDraws[j].pipeline];
                    if (!q->fx) {
                        if (q->ztst != 1 || q->zwrite || q->shadow) { nodepth = 0; }
                        if ((q->wmask & GS_CC_A) != 0 && (int)j <= lastAuxRead[d->target]) { noaux = 0; }
                    }
                }
            }
            if (cur >= 0) { GL_DISCARD_TRANSIENT(cur, (int)n - 1); }
            sNoDepthN += nodepth;
            sNoAuxN += noaux;
            curNoDepth = gsTargets[d->target].cleared ? nodepth : 0;
            curNoAux = gsTargets[d->target].cleared ? noaux : 0;
            bind_target(d->target, !gsTargets[d->target].cleared, nodepth, noaux);
            gsTargets[d->target].cleared = 1;
            cur = d->target;
            haveFu = 0;
            sCurPipe = -1;
            haveScissor = 0;
        } else if (!gsTargets[d->target].cleared) {
            gsTargets[d->target].cleared = 1;
        }
        if (shadowStart) {
            /* Each flat-shadow run gets a fresh stencil value (1..255), avoiding a mid-frame stencil clear. */
            if (++sShadowRef[d->target] > 255) {
                sShadowRef[d->target] = 1;
                glDisable(GL_SCISSOR_TEST);
                glStencilMask(0xff);
                glClearStencil(0);
                glClear(GL_STENCIL_BUFFER_BIT);
                glEnable(GL_SCISSOR_TEST);
                haveScissor = 0;
            }
            sCurShadowRef = sShadowRef[d->target];
            if (sCurPipe == d->pipeline) {
                glStencilFunc(GL_NOTEQUAL, sCurShadowRef, 0xff);
            }
        }
        sWantFetch = sHasFetch && d->misc[1] != 0.0f; /* (a draw that tests the destination alpha) */
        set_pipe(d->pipeline);
        GLuint wantVao = d->vu ? sVaoVu : sVaoGs;
        if (wantVao != drawVao) { glBindVertexArray(wantVao); drawVao = wantVao; }
        if (d->vu && d->uniform != lastUniform) { set_uniform_u(&gsVuUni[d->uniform]); lastUniform = d->uniform; }
        draw_params(d, &fu);
        if (!haveFu || memcmp(&fu, &lastFu, sizeof(fu)) != 0) {
            set_params(&fu, sizeof(fu));
            memcpy(&lastFu, &fu, sizeof(fu));
            haveFu = 1;
        }
        set_textures((GLuint)d->tex, d->sampler, sDateCopy, 6, 0, 6);
        if (d->blendc != lastBlendc) { glBlendColor(d->blendc, d->blendc, d->blendc, d->blendc); lastBlendc = d->blendc; }
        set_scissor(d->scissor);
        if (d->vu) {
            uint32_t totalCount = d->count;
            while (n + 1 < gsDrawCount) {
                const GsDraw *nx = &gsDraws[n + 1];
                if (nx->native || nx->target != d->target || nx->vu != d->vu || nx->pipeline != d->pipeline ||
                    nx->uniform != d->uniform || nx->tex != d->tex || nx->sampler != d->sampler ||
                    nx->blendc != d->blendc || nx->first != d->first + totalCount ||
                    nx->portrait[0] != d->portrait[0] || nx->portrait[1] != d->portrait[1] ||
                    sPipes[nx->pipeline].shadow ||
                    memcmp(nx->mode, d->mode, sizeof(d->mode)) != 0 ||
                    memcmp(nx->misc, d->misc, sizeof(d->misc)) != 0 ||
                    memcmp(nx->rect, d->rect, sizeof(d->rect)) != 0 ||
                    memcmp(nx->orig, d->orig, sizeof(d->orig)) != 0 ||
                    memcmp(nx->scissor, d->scissor, sizeof(d->scissor)) != 0) {
                    break;
                }
                totalCount += nx->count;
                gGsMergedDraws++;
                n++;
            }
            glDrawElements(GL_TRIANGLES, (GLsizei)totalCount, GL_UNSIGNED_INT, (const void *)(uintptr_t)(d->first * sizeof(uint32_t)));
        } else {
            uint32_t totalCount = d->count;
            while (n + 1 < gsDrawCount) {
                const GsDraw *nx = &gsDraws[n + 1];
                if (nx->native || nx->target != d->target || nx->vu != 0 || nx->pipeline != d->pipeline ||
                    nx->tex != d->tex || nx->sampler != d->sampler ||
                    nx->blendc != d->blendc || nx->first != d->first + totalCount ||
                    nx->portrait[0] != d->portrait[0] || nx->portrait[1] != d->portrait[1] ||
                    sPipes[nx->pipeline].shadow ||
                    memcmp(nx->mode, d->mode, sizeof(d->mode)) != 0 ||
                    memcmp(nx->misc, d->misc, sizeof(d->misc)) != 0 ||
                    memcmp(nx->rect, d->rect, sizeof(d->rect)) != 0 ||
                    memcmp(nx->orig, d->orig, sizeof(d->orig)) != 0 ||
                    memcmp(nx->scissor, d->scissor, sizeof(d->scissor)) != 0) {
                    break;
                }
                totalCount += nx->count;
                gGsMergedDraws++;
                n++;
            }
            glDrawArrays(sPipes[d->pipeline].topo == 0 ? GL_TRIANGLES : sPipes[d->pipeline].topo == 1 ? GL_LINES : GL_POINTS, (GLint)d->first, (GLsizei)totalCount);
        }
    }
    if (cur >= 0) { GL_DISCARD_TRANSIENT(cur, (int)gsDrawCount); }
#undef GL_DISCARD_TRANSIENT

    /* the shown buffer: the one sceGsSwapDBuff set up for this frame, else the first target */
    best = gGsMainFbp >= 0 ? GsDraw_TargetGet((uint32_t)gGsMainFbp, 0) : -1;
    for (i = 0; best < 0 && i < gsTargetCount; i++) { best = i; }
    glDisable(GL_STENCIL_TEST);
    if (best >= 0 && gsTargets[best].cleared) {
        sLastBest = best; /* (shown again while the game is paused: GsGl_PauseFrame) */
    }
    present_picture(best);
    gl_overlay_replay_ret(best);
    /* (the overlay and the swap: below, after the captures) */
    /* BT3_GL_WINSHOT=<n>: dump the window's own framebuffer every n frames (what the user sees) */
    if (getenv("BT3_GL_WINSHOT") != NULL && atoi(getenv("BT3_GL_WINSHOT")) > 0 && (int)gGsFrame % atoi(getenv("BT3_GL_WINSHOT")) == 0) {
        int sw, sh, x, y;
        uint8_t *wp;
        char nm[64];
        FILE *wf;
        SDL_GetWindowSize(sWindow, &sw, &sh);
        wp = (sw > 0 && sh > 0) ? malloc((size_t)sw * sh * 4) : NULL;
        if (wp != NULL) {
            glBindFramebuffer(GL_READ_FRAMEBUFFER, 0);
            glReadBuffer(GL_BACK);
            glPixelStorei(GL_PACK_ALIGNMENT, 1);
            glReadPixels(0, 0, sw, sh, GL_RGBA, GL_UNSIGNED_BYTE, wp);
            glBindFramebuffer(GL_READ_FRAMEBUFFER, 0);
            snprintf(nm, sizeof(nm), "port/build/shots/window_%05u.ppm", gGsFrame);
            wf = fopen(nm, "wb");
            if (wf != NULL) {
                fprintf(wf, "P6\n%d %d\n255\n", sw, sh);
                for (y = sh - 1; y >= 0; y--) {
                    for (x = 0; x < sw; x++) { fwrite(&wp[(y * sw + x) * 4], 1, 3, wf); }
                }
                fclose(wf);
            }
            free(wp);
        }
    }
    Ui_DrawGL(); /* the overlay, over the presented picture */
#if GL_ES
    if (glFenceSync_ != NULL) {
        sVboFence[sVboSlot] = glFenceSync_(GL_SYNC_GPU_COMMANDS_COMPLETE, 0);
    }
#endif
    /* Same isolated UI capture hook as the SDL GPU backend, after mod HUDs. */
    {
        static int captured;
        const char *request=getenv("BT3_UI_SHOT"),*path=request?strchr(request,':'):NULL;
        if(!captured&&path&&atoi(request)>0&&gGsFrame>=(unsigned)atoi(request)){
            int w,h,x,y;uint8_t *pixels;FILE *file;
            captured=1;SDL_GetWindowSizeInPixels(sWindow,&w,&h);
            pixels=malloc((size_t)w*h*4);file=fopen(path+1,"wb");
            if(pixels&&file){
                glBindFramebuffer(GL_READ_FRAMEBUFFER,0);glReadBuffer(GL_BACK);
                glPixelStorei(GL_PACK_ALIGNMENT,1);glReadPixels(0,0,w,h,GL_RGBA,GL_UNSIGNED_BYTE,pixels);
                fprintf(file,"P6\n%d %d\n255\n",w,h);
                for(y=h-1;y>=0;--y)for(x=0;x<w;++x)fwrite(pixels+((size_t)y*w+x)*4,1,3,file);
            }
            if(file)fclose(file);free(pixels);
        }
    }
    {
        extern uint64_t gDrawStartNs;
        Uint64 start = SDL_GetTicksNS();
        if (gDrawStartNs != 0 && start >= gDrawStartNs) {
            GsGpu_DrsTick((double)(start - gDrawStartNs) / 1e6);
        }
        if (sAngleApi && getenv("BT4_RENDER_TEST") && getenv("BT4_ANGLE_TEST_NO_SWAP")) {
            /* An occluded HWND may be throttled by DXGI. This test-only path
               completes the real offscreen draws without presenting to it. */
            glFinish();
        } else { SDL_GL_SwapWindow(sWindow); }
        if (sAngleApi && getenv("BT4_RENDER_TEST") && gGsFrame % 60 == 0) {
            fprintf(stderr, "bt3: ANGLE test presentation: %.2f ms (%s)\n",
                    (SDL_GetTicksNS() - start) / 1000000.0,
                    getenv("BT4_ANGLE_TEST_NO_SWAP") ? "offscreen finish" : "hidden window swap");
        }
    }
    if (getenv("BT3_GS_VERBOSE") != NULL) {
        GLenum e = glGetError();
        if (e != GL_NO_ERROR) { fprintf(stderr, "bt3: gl: frame error 0x%x\n", e); }
    }

    /* BT3_SHOT=<n>: read the shown buffer back to port/build/shots/gpu_NNNNN.ppm (rows come back in texture
       order: the first row is the scene's top, as in the Vulkan back end's download) */
    {
        static int every = -1;
        if (every < 0) { every = getenv("BT3_SHOT") != NULL ? atoi(getenv("BT3_SHOT")) : 0; }
        if (every > 0 && gGsFrame % (unsigned)every == 0 && best >= 0 && gsTargets[best].cleared &&
            (getenv("BT3_SHOT_FROM") == NULL || (int)gGsFrame >= atoi(getenv("BT3_SHOT_FROM"))) &&
            (getenv("BT3_SHOT_TO") == NULL || (int)gGsFrame <= atoi(getenv("BT3_SHOT_TO")))) {
            GLsizei w = 512 * SCALE, h = 448 * SCALE;
            int aux = getenv("BT3_SHOT_AUX") != NULL;
            uint8_t *px = malloc((size_t)w * h * 4);
            char name[64];
            FILE *fp;
            if (px != NULL) {
                glBindFramebuffer(GL_READ_FRAMEBUFFER, sTgFbo[best]);
                glReadBuffer(aux ? GL_COLOR_ATTACHMENT1 : GL_COLOR_ATTACHMENT0);
                glPixelStorei(GL_PACK_ALIGNMENT, 1);
                glReadPixels(0, 0, w, h, aux ? GL_RED : GL_RGBA, GL_UNSIGNED_BYTE, px);
                glBindFramebuffer(GL_READ_FRAMEBUFFER, 0);
                snprintf(name, sizeof(name), "port/build/shots/gpu_%05u.ppm", gGsFrame);
                fp = fopen(name, "wb");
                if (fp != NULL) {
                    fprintf(fp, "P6\n%d %d\n255\n", w, h);
                    for (i = 0; i < h; i++) {
                        uint32_t x;
                        for (x = 0; x < (uint32_t)w; x++) {
                            if (aux) {
                                uint8_t v = px[i * w + x], t[3] = {(uint8_t)(v * 16), (uint8_t)(v * 16), v};
                                fwrite(t, 1, 3, fp);
                            } else {
                                fwrite(&px[(i * w + x) * 4], 1, 3, fp);
                            }
                        }
                    }
                    fclose(fp);
                }
                free(px);
            }
        }
    }

    sFrameN++;
    for (i = 0; i < gsTargetCount; i++) { gsTargets[i].draws = 0; }
    gsVertCount = 0;
    gsVuVertCount = 0;
    gsVuIdxCount = 0;
    gsVuUniCount = 0;
    gsDrawCount = 0;
    GsDraw_OverlayReset();
    gsAnchor = 0;
    gsSkipped = 0;
    gsNative = 0;
}

/* Target i's picture, reduced to the GS's 512 x 448 (as the Vulkan back end's). */
static int gl_target_read(int i, uint8_t *rgba) {
    GLsizei w = 512 * SCALE, h = 448 * SCALE; /* (the picture's part of the target, as the screenshot's) */
    uint8_t *px;
    int x, y;

    if (sTgFbo[i] == 0 || (px = malloc((size_t)w * h * 4)) == NULL) {
        return 0;
    }
    glBindFramebuffer(GL_READ_FRAMEBUFFER, sTgFbo[i]);
    glReadBuffer(GL_COLOR_ATTACHMENT0);
    glPixelStorei(GL_PACK_ALIGNMENT, 1);
    glReadPixels(0, 0, w, h, GL_RGBA, GL_UNSIGNED_BYTE, px);
    glBindFramebuffer(GL_READ_FRAMEBUFFER, 0);
    for (y = 0; y < 448; y++) { /* (rows come back in texture order: the first is the scene's top) */
        for (x = 0; x < 512; x++) {
            memcpy(rgba + (y * 512 + x) * 4, px + ((size_t)(y * SCALE + SCALE / 2) * (size_t)w + (size_t)(x * SCALE + SCALE / 2)) * 4, 4);
        }
    }
    free(px);
    return 1;
}

static void gl_target_copy(int src, int dst) {
    GLuint rFbo = sTgFboColOnly[src] != 0 ? sTgFboColOnly[src] : sTgFbo[src];
    GLuint wFbo = sTgFboColOnly[dst] != 0 ? sTgFboColOnly[dst] : sTgFbo[dst];
    if (sTgCol[src] == 0 || sTgCol[dst] == 0 || rFbo == 0 || wFbo == 0) {
        return;
    }
    glDisable(GL_SCISSOR_TEST); /* (the copy must be whole; frame_end sets its own state when it runs) */
    glBindFramebuffer(GL_READ_FRAMEBUFFER, rFbo);
    glReadBuffer(GL_COLOR_ATTACHMENT0);
    glBindFramebuffer(GL_DRAW_FRAMEBUFFER, wFbo);
    glBlitFramebuffer(0, 0, sTW * SCALE, sTH * SCALE, 0, 0, sTW * SCALE, sTH * SCALE, GL_COLOR_BUFFER_BIT, GL_NEAREST);
    glBindFramebuffer(GL_READ_FRAMEBUFFER, 0);
    glBindFramebuffer(GL_DRAW_FRAMEBUFFER, 0);
}

static int gl_init(void) { return gl_init_api(0); }
#ifdef _WIN32
static int dx11_init(void) { return gl_init_api(11); }
#endif

GsBackend sGlBackend = {
    "opengl",
    gl_init,
    frame_end,
    scale_changed,
    white_tex,
    tex_create,
    tex_upload,
    tex_destroy,
    tex_slots_left,
    target_ensure,
    target_drop,
    target_color,
    target_aux,
    target_depth,
    pipe_get,
    gl_target_read,
    gl_target_copy,
};

#ifdef _WIN32
GsBackend sDirect3D11Backend = {
    "direct3d11",
    dx11_init,
    frame_end,
    scale_changed,
    white_tex,
    tex_create,
    tex_upload,
    tex_destroy,
    tex_slots_left,
    target_ensure,
    target_drop,
    target_color,
    target_aux,
    target_depth,
    pipe_get,
    gl_target_read,
    gl_target_copy,
};
#endif

// SPDX-License-Identifier: AGPL-3.0-or-later
// Copyright (c) 2026 DFD (dfdx047)
// Additional terms under AGPLv3 Section 7(b) apply to DFD (dfdx047) contributions; see NOTICE.

/*
 * Native ARM64 NEON + Hardware CRC32 multi-threaded texture pack extractor for DragonRage.
 * Supports:
 *  - Single .zip and multi-part split .zip.001 + .zip.002 (ZIP32 & ZIP64) via parallel pread worker pool
 *  - Native RAR4 & RAR5 via embedded SMP libunrar (direct /proc/self/fd streaming)
 *  - Crash-safe resume: skips already-extracted valid files (exact size + DDS/PNG magic header)
 *  - Atomic writes (.part -> rename) so exiting mid-extraction NEVER corrupts any file
 *  - Final integrity verification pass over every extracted texture before finalizing
 */
#include <jni.h>
#include <android/log.h>
#include <arm_neon.h>
#if defined(__ARM_FEATURE_CRC32)
#include <arm_acle.h>
#endif
#include <zlib.h>
#include <sys/stat.h>
#include <sys/types.h>
#include <fcntl.h>
#include <unistd.h>
#include <dirent.h>
#include <errno.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include <atomic>
#include <chrono>
#include <mutex>
#include <string>
#include <thread>
#include <unordered_set>
#include <vector>

#include "rar.hpp"
#include "dll.hpp"

#define LOGI(...) __android_log_print(ANDROID_LOG_INFO,  "TexFast", __VA_ARGS__)
#define LOGW(...) __android_log_print(ANDROID_LOG_WARN,  "TexFast", __VA_ARGS__)
#define LOGE(...) __android_log_print(ANDROID_LOG_ERROR, "TexFast", __VA_ARGS__)

// --------------------------------------------------------------------------- ARMv8 Hardware CRC32 + NEON helpers
static inline uint32_t fast_crc32_update(uint32_t crc, const uint8_t *data, size_t len) {
#if defined(__ARM_FEATURE_CRC32)
    uint32_t c = ~crc;
    size_t i = 0;
    while (i + 8 <= len) {
        uint64_t v;
        memcpy(&v, data + i, 8);
        c = __crc32d(c, v);
        i += 8;
    }
    while (i < len) {
        c = __crc32b(c, data[i++]);
    }
    return ~c;
#else
    return (uint32_t)crc32(crc, data, (uInt)len);
#endif
}

static inline void neon_copy(uint8_t *dst, const uint8_t *src, size_t n) {
    size_t i = 0;
    while (i + 64 <= n) {
        uint8x16_t v0 = vld1q_u8(src + i);
        uint8x16_t v1 = vld1q_u8(src + i + 16);
        uint8x16_t v2 = vld1q_u8(src + i + 32);
        uint8x16_t v3 = vld1q_u8(src + i + 48);
        vst1q_u8(dst + i, v0);
        vst1q_u8(dst + i + 16, v1);
        vst1q_u8(dst + i + 32, v2);
        vst1q_u8(dst + i + 48, v3);
        i += 64;
    }
    if (i < n) memcpy(dst + i, src + i, n - i);
}

static bool has_suffix_ci(const std::string &s, const char *suf) {
    size_t sl = strlen(suf);
    if (s.size() < sl) return false;
    size_t off = s.size() - sl;
    for (size_t i = 0; i < sl; i++) {
        char a = s[off + i], b = suf[i];
        if (a >= 'A' && a <= 'Z') a = (char)(a + 32);
        if (b >= 'A' && b <= 'Z') b = (char)(b + 32);
        if (a != b) return false;
    }
    return true;
}

static bool is_hex(char c) {
    return (c >= '0' && c <= '9') || (c >= 'a' && c <= 'f') || (c >= 'A' && c <= 'F');
}

// Matches PCSX2 texture replacement filenames: <hex>-[<hex>-]<hex>.(dds|png)
static bool is_replacement_name(const std::string &rel) {
    size_t slash = rel.find_last_of('/');
    std::string fn = (slash == std::string::npos) ? rel : rel.substr(slash + 1);
    size_t dot = fn.find_last_of('.');
    if (dot == std::string::npos) return false;
    std::string ext = fn.substr(dot);
    if (!has_suffix_ci(ext, ".dds") && !has_suffix_ci(ext, ".png")) return false;
    std::string stem = fn.substr(0, dot);
    int dashes = 0, part_len = 0;
    for (char c : stem) {
        if (c == '-') {
            if (part_len == 0) return false;
            dashes++;
            part_len = 0;
        } else if (is_hex(c)) {
            part_len++;
        } else {
            return false;
        }
    }
    return part_len > 0 && (dashes == 1 || dashes == 2);
}

// Checks magic header of an extracted .dds / .png file (fast 8-byte pread)
static bool valid_texture_header(const std::string &path) {
    bool is_dds = has_suffix_ci(path, ".dds");
    bool is_png = has_suffix_ci(path, ".png");
    if (!is_dds && !is_png) return true;
    int fd = open(path.c_str(), O_RDONLY);
    if (fd < 0) return false;
    uint8_t hdr[8];
    ssize_t r = pread(fd, hdr, sizeof(hdr), 0);
    close(fd);
    if (r < 4) return false;
    if (is_dds) return hdr[0] == 'D' && hdr[1] == 'D' && hdr[2] == 'S' && hdr[3] == ' ';
    return r >= 8 && hdr[0] == 0x89 && hdr[1] == 'P' && hdr[2] == 'N' && hdr[3] == 'G' &&
           hdr[4] == 0x0D && hdr[5] == 0x0A && hdr[6] == 0x1A && hdr[7] == 0x0A;
}

static bool file_matches_valid(const std::string &path, uint64_t expected_size) {
    struct stat st;
    if (stat(path.c_str(), &st) != 0 || !S_ISREG(st.st_mode)) return false;
    if ((uint64_t)st.st_size != expected_size) return false;
    if (expected_size >= 8 && !valid_texture_header(path)) return false;
    return true;
}

static bool ensure_parent_dirs(const std::string &path, std::unordered_set<std::string> &seen, std::mutex &mu) {
    size_t slash = path.find_last_of('/');
    if (slash == std::string::npos || slash == 0) return true;
    std::string dir = path.substr(0, slash);
    {
        std::lock_guard<std::mutex> lk(mu);
        if (seen.count(dir)) return true;
    }
    // Create iteratively from root
    std::string cur;
    cur.reserve(dir.size());
    size_t pos = 0;
    while (pos < dir.size()) {
        size_t next = dir.find('/', pos);
        if (next == std::string::npos) next = dir.size();
        if (next > pos) {
            cur.append(dir, pos, next - pos);
            mkdir(cur.c_str(), 0775);
        }
        if (next < dir.size()) cur.push_back('/');
        pos = next + 1;
    }
    std::lock_guard<std::mutex> lk(mu);
    seen.insert(dir);
    return true;
}

static bool sanitize_rel(const std::string &raw, std::string &out) {
    out.clear();
    out.reserve(raw.size());
    for (char c : raw) out.push_back(c == '\\' ? '/' : c);
    while (!out.empty() && out[0] == '/') out.erase(out.begin());
    if (out.empty()) return false;
    if (out.rfind("__MACOSX/", 0) == 0 || has_suffix_ci(out, ".ds_store")) return false;
    if (out == ".." || out.rfind("../", 0) == 0 || out.find("/../") != std::string::npos ||
        (out.size() >= 3 && out.compare(out.size() - 3, 3, "/..") == 0)) {
        return false;
    }
    return true;
}

// --------------------------------------------------------------------------- Virtual concatenated multi-FD reader
struct MultiFd {
    std::vector<int> fds;
    std::vector<uint64_t> starts;
    std::vector<uint64_t> sizes;
    uint64_t total = 0;

    bool read_at(uint64_t offset, void *buf, size_t len) const {
        if (offset + len > total) return false;
        uint8_t *dst = (uint8_t *)buf;
        size_t rem = len;
        uint64_t pos = offset;
        size_t idx = 0;
        while (idx + 1 < starts.size() && pos >= starts[idx + 1]) idx++;
        while (rem > 0 && idx < fds.size()) {
            uint64_t local_off = pos - starts[idx];
            uint64_t avail = sizes[idx] - local_off;
            size_t take = (rem < avail) ? rem : (size_t)avail;
            size_t got = 0;
            while (got < take) {
                ssize_t r = pread(fds[idx], dst + got, take - got, (off_t)(local_off + got));
                if (r <= 0) return false;
                got += (size_t)r;
            }
            dst += take;
            pos += take;
            rem -= take;
            idx++;
        }
        return rem == 0;
    }
};

struct ZipEntry {
    std::string rel;
    uint16_t method = 0;
    uint32_t crc32 = 0;
    uint64_t comp_size = 0;
    uint64_t uncomp_size = 0;
    uint64_t local_hdr_off = 0;
    bool is_replacement = false;
};

static inline uint16_t rd16(const uint8_t *p) { return (uint16_t)p[0] | ((uint16_t)p[1] << 8); }
static inline uint32_t rd32(const uint8_t *p) {
    return (uint32_t)p[0] | ((uint32_t)p[1] << 8) | ((uint32_t)p[2] << 16) | ((uint32_t)p[3] << 24);
}
static inline uint64_t rd64(const uint8_t *p) {
    return (uint64_t)rd32(p) | ((uint64_t)rd32(p + 4) << 32);
}

static bool parse_zip_central_dir(const MultiFd &mfd, std::vector<ZipEntry> &entries, bool &unsupported_method) {
    unsupported_method = false;
    if (mfd.total < 22) return false;
    size_t tail_len = (mfd.total < 65557ULL) ? (size_t)mfd.total : 65557;
    std::vector<uint8_t> tail(tail_len);
    uint64_t tail_start = mfd.total - tail_len;
    if (!mfd.read_at(tail_start, tail.data(), tail_len)) return false;

    int eocd = -1;
    for (int i = (int)tail_len - 22; i >= 0; i--) {
        if (tail[i] == 0x50 && tail[i + 1] == 0x4B && tail[i + 2] == 0x05 && tail[i + 3] == 0x06) {
            eocd = i;
            break;
        }
    }
    if (eocd < 0) return false;

    uint64_t cd_size = rd32(tail.data() + eocd + 12);
    uint64_t cd_off  = rd32(tail.data() + eocd + 16);

    // Check ZIP64 EOCD locator right before EOCD (20 bytes)
    if (eocd >= 20 && tail[eocd - 20] == 0x50 && tail[eocd - 19] == 0x4B &&
        tail[eocd - 18] == 0x06 && tail[eocd - 17] == 0x07) {
        uint64_t z64_off = rd64(tail.data() + eocd - 12);
        uint8_t z64[56];
        if (mfd.read_at(z64_off, z64, sizeof(z64)) && rd32(z64) == 0x06064B50u) {
            cd_size = rd64(z64 + 40);
            cd_off  = rd64(z64 + 48);
        }
    }

    if (cd_size == 0 || cd_size > 256ULL * 1024 * 1024 || cd_off + cd_size > mfd.total) return false;

    std::vector<uint8_t> cd((size_t)cd_size);
    if (!mfd.read_at(cd_off, cd.data(), (size_t)cd_size)) return false;

    size_t pos = 0;
    entries.reserve(32768);
    while (pos + 46 <= cd.size()) {
        const uint8_t *p = cd.data() + pos;
        if (rd32(p) != 0x02014B50u) break;
        uint16_t flags  = rd16(p + 8);
        uint16_t method = rd16(p + 10);
        uint32_t crc    = rd32(p + 16);
        uint64_t csize  = rd32(p + 20);
        uint64_t usize  = rd32(p + 24);
        uint16_t nlen   = rd16(p + 28);
        uint16_t elen   = rd16(p + 30);
        uint16_t clen   = rd16(p + 32);
        uint64_t lhoff  = rd32(p + 42);
        if (pos + 46 + nlen + elen + clen > cd.size()) break;

        // Parse ZIP64 extra field (0x0001) if needed
        if (csize == 0xFFFFFFFFu || usize == 0xFFFFFFFFu || lhoff == 0xFFFFFFFFu) {
            const uint8_t *ex = p + 46 + nlen;
            size_t epos = 0;
            while (epos + 4 <= elen) {
                uint16_t eid = rd16(ex + epos);
                uint16_t esz = rd16(ex + epos + 2);
                epos += 4;
                if (epos + esz > elen) break;
                if (eid == 0x0001) {
                    size_t xo = 0;
                    if (usize == 0xFFFFFFFFu && xo + 8 <= esz) { usize = rd64(ex + epos + xo); xo += 8; }
                    if (csize == 0xFFFFFFFFu && xo + 8 <= esz) { csize = rd64(ex + epos + xo); xo += 8; }
                    if (lhoff == 0xFFFFFFFFu && xo + 8 <= esz) { lhoff = rd64(ex + epos + xo); xo += 8; }
                    break;
                }
                epos += esz;
            }
        }

        std::string raw_name((const char *)(p + 46), nlen);
        pos += 46 + nlen + elen + clen;

        if (!raw_name.empty() && (raw_name.back() == '/' || raw_name.back() == '\\')) continue; // directory
        if (flags & 1) { unsupported_method = true; return false; } // encrypted
        if (method != 0 && method != 8) { unsupported_method = true; return false; }

        std::string rel;
        if (!sanitize_rel(raw_name, rel)) continue;

        ZipEntry ze;
        ze.rel = std::move(rel);
        ze.method = method;
        ze.crc32 = crc;
        ze.comp_size = csize;
        ze.uncomp_size = usize;
        ze.local_hdr_off = lhoff;
        ze.is_replacement = is_replacement_name(ze.rel);
        entries.push_back(std::move(ze));
    }
    return !entries.empty();
}

static bool extract_one_zip_entry(const MultiFd &mfd, const ZipEntry &ze, const std::string &dest_root,
                                  std::vector<uint8_t> &in_buf, std::vector<uint8_t> &out_buf,
                                  std::unordered_set<std::string> &dir_cache, std::mutex &dir_mu,
                                  bool &was_skipped, int &out_errno) {
    was_skipped = false;
    out_errno = 0;
    std::string final_path = dest_root + "/" + ze.rel;

    // Crash-safe resume: skip instantly if already extracted with exact size & valid DDS/PNG header!
    if (file_matches_valid(final_path, ze.uncomp_size)) {
        was_skipped = true;
        return true;
    }

    ensure_parent_dirs(final_path, dir_cache, dir_mu);

    uint8_t lhdr[30];
    if (!mfd.read_at(ze.local_hdr_off, lhdr, 30) || rd32(lhdr) != 0x04034B50u) {
        return false;
    }
    uint64_t data_off = ze.local_hdr_off + 30 + rd16(lhdr + 26) + rd16(lhdr + 28);
    if (data_off + ze.comp_size > mfd.total) return false;

    std::string part_path = final_path + ".part";
    int wfd = open(part_path.c_str(), O_WRONLY | O_CREAT | O_TRUNC, 0664);
    if (wfd < 0) {
        out_errno = errno;
        return false;
    }

    uint32_t calc_crc = 0;
    uint64_t written = 0;
    uint8_t magic_hdr[8] = {0};
    size_t magic_got = 0;
    bool ok = true;

    auto capture_magic = [&](const uint8_t *buf, size_t len) {
        if (magic_got < 8) {
            size_t take = (8 - magic_got < len) ? (8 - magic_got) : len;
            memcpy(magic_hdr + magic_got, buf, take);
            magic_got += take;
        }
    };

    if (ze.method == 0) {
        // STORED: fast chunked copy + hardware IEEE CRC32
        uint64_t rem = ze.comp_size;
        uint64_t off = data_off;
        while (rem > 0) {
            size_t chunk = (rem < in_buf.size()) ? (size_t)rem : in_buf.size();
            if (!mfd.read_at(off, in_buf.data(), chunk)) { ok = false; break; }
            capture_magic(in_buf.data(), chunk);
            calc_crc = fast_crc32_update(calc_crc, in_buf.data(), chunk);
            size_t wdone = 0;
            while (wdone < chunk) {
                ssize_t w = write(wfd, in_buf.data() + wdone, chunk - wdone);
                if (w <= 0) { out_errno = errno; ok = false; break; }
                wdone += (size_t)w;
            }
            if (!ok) break;
            off += chunk;
            rem -= chunk;
            written += chunk;
        }
    } else {
        // DEFLATE: native zlib inflate (-MAX_WBITS raw deflate) + hardware IEEE CRC32
        // Always drains all pending output even when avail_in reaches 0 on highly-compressed textures!
        z_stream zs;
        memset(&zs, 0, sizeof(zs));
        if (inflateInit2(&zs, -MAX_WBITS) != Z_OK) {
            close(wfd);
            unlink(part_path.c_str());
            return false;
        }
        uint64_t rem = ze.comp_size;
        uint64_t off = data_off;
        int zret = Z_OK;
        while (ok && zret != Z_STREAM_END) {
            if (zs.avail_in == 0 && rem > 0) {
                size_t chunk = (rem < in_buf.size()) ? (size_t)rem : in_buf.size();
                if (!mfd.read_at(off, in_buf.data(), chunk)) { ok = false; break; }
                off += chunk;
                rem -= chunk;
                zs.next_in = in_buf.data();
                zs.avail_in = (uInt)chunk;
            }
            zs.next_out = out_buf.data();
            zs.avail_out = (uInt)out_buf.size();
            zret = inflate(&zs, Z_NO_FLUSH);
            if (zret != Z_OK && zret != Z_STREAM_END) { ok = false; break; }
            size_t have = out_buf.size() - zs.avail_out;
            if (have > 0) {
                capture_magic(out_buf.data(), have);
                calc_crc = fast_crc32_update(calc_crc, out_buf.data(), have);
                size_t wdone = 0;
                while (wdone < have) {
                    ssize_t w = write(wfd, out_buf.data() + wdone, have - wdone);
                    if (w <= 0) { out_errno = errno; ok = false; break; }
                    wdone += (size_t)w;
                }
                if (!ok) break;
                written += have;
            } else if (zs.avail_in == 0 && rem == 0 && zret != Z_STREAM_END) {
                ok = false;
                break;
            }
        }
        inflateEnd(&zs);
        if (ok && zret != Z_STREAM_END && ze.uncomp_size > 0) ok = false;
    }

    if (close(wfd) != 0) { out_errno = errno; ok = false; }

    // Validate in-memory DDS/PNG magic header before atomic rename (avoids redundant FUSE re-open)
    if (ok && ze.uncomp_size >= 8) {
        if (has_suffix_ci(ze.rel, ".dds")) {
            if (!(magic_got >= 4 && magic_hdr[0] == 'D' && magic_hdr[1] == 'D' && magic_hdr[2] == 'S' && magic_hdr[3] == ' ')) ok = false;
        } else if (has_suffix_ci(ze.rel, ".png")) {
            if (!(magic_got >= 8 && magic_hdr[0] == 0x89 && magic_hdr[1] == 'P' && magic_hdr[2] == 'N' && magic_hdr[3] == 'G' &&
                  magic_hdr[4] == 0x0D && magic_hdr[5] == 0x0A && magic_hdr[6] == 0x1A && magic_hdr[7] == 0x0A)) ok = false;
        }
    }

    if (ok && written == ze.uncomp_size && (ze.crc32 == 0 || calc_crc == ze.crc32)) {
        if (rename(part_path.c_str(), final_path.c_str()) != 0) {
            out_errno = errno;
            unlink(part_path.c_str());
            return false;
        }
        return true;
    }
    unlink(part_path.c_str());
    return false;
}

// --------------------------------------------------------------------------- RAR4 / RAR5 Native Extractor
struct RarCtx {
    std::string dest_root;
    std::string cur_part;
    std::string cur_final;
    int wfd = -1;
    uint64_t total_written = 0;
    uint64_t cur_written = 0;
    int last_errno = 0;
    bool write_failed = false;
    bool cancelled = false;
    JNIEnv *env = nullptr;
    jobject cb = nullptr;
    jmethodID mid = nullptr;
    int64_t files_done = 0;
    int64_t files_skipped = 0;
    std::chrono::steady_clock::time_point last_cb;
};

static int CALLBACK rar_callback(UINT msg, LPARAM userData, LPARAM p1, LPARAM p2) {
    RarCtx *ctx = (RarCtx *)userData;
    if (msg == UCM_PROCESSDATA && ctx && ctx->wfd >= 0 && !ctx->write_failed) {
        const uint8_t *buf = (const uint8_t *)p1;
        size_t len = (size_t)p2;
        size_t done = 0;
        while (done < len) {
            ssize_t w = write(ctx->wfd, buf + done, len - done);
            if (w <= 0) {
                ctx->last_errno = errno;
                ctx->write_failed = true;
                return -1;
            }
            done += (size_t)w;
        }
        ctx->cur_written += len;
        ctx->total_written += len;
        auto now = std::chrono::steady_clock::now();
        if (ctx->cb && ctx->mid && std::chrono::duration_cast<std::chrono::milliseconds>(now - ctx->last_cb).count() >= 180) {
            ctx->last_cb = now;
            jboolean keep = ctx->env->CallBooleanMethod(ctx->cb, ctx->mid,
                (jlong)ctx->total_written, (jlong)0, (jlong)ctx->files_done, (jlong)0, (jlong)ctx->files_skipped);
            if (ctx->env->ExceptionCheck()) {
                ctx->env->ExceptionClear();
                ctx->cancelled = true;
                return -1;
            }
            if (!keep) {
                ctx->cancelled = true;
                return -1;
            }
        }
    }
    return 1;
}

// --------------------------------------------------------------------------- JNI Exports
extern "C" {

JNIEXPORT jlongArray JNICALL
Java_com_dfdx047_dragonrage_data_NativeTexExtractor_nativeExtractZipFds(
    JNIEnv *env, jclass, jintArray jfds, jlongArray jsizes, jstring jdest, jobject jcb) {
    // Returns [status, totalFiles, replacementCount, skippedResumed, verifiedOk, failedCount, totalBytes]
    // status: 0 = OK, -2 = unsupported compression (fallback to Commons Compress), -3 = ENOSPC, -4 = cancelled, -1 = error
    jlong res[7] = { -1, 0, 0, 0, 0, 0, 0 };
    auto finish = [&]() {
        jlongArray arr = env->NewLongArray(7);
        env->SetLongArrayRegion(arr, 0, 7, res);
        return arr;
    };

    const char *dest_c = env->GetStringUTFChars(jdest, nullptr);
    std::string dest_root(dest_c);
    env->ReleaseStringUTFChars(jdest, dest_c);

    jsize nparts = env->GetArrayLength(jfds);
    if (nparts <= 0) return finish();
    std::vector<jint> fds_in(nparts);
    std::vector<jlong> sizes_in(nparts);
    env->GetIntArrayRegion(jfds, 0, nparts, fds_in.data());
    env->GetLongArrayRegion(jsizes, 0, nparts, sizes_in.data());

    MultiFd mfd;
    uint64_t acc = 0;
    for (jsize i = 0; i < nparts; i++) {
        mfd.fds.push_back(fds_in[i]);
        mfd.starts.push_back(acc);
        mfd.sizes.push_back((uint64_t)sizes_in[i]);
        acc += (uint64_t)sizes_in[i];
    }
    mfd.total = acc;

    std::vector<ZipEntry> entries;
    bool unsup = false;
    if (!parse_zip_central_dir(mfd, entries, unsup)) {
        res[0] = unsup ? -2 : -1;
        return finish();
    }

    uint64_t total_bytes = 0;
    int64_t repl_total = 0;
    for (const auto &e : entries) {
        total_bytes += e.uncomp_size;
        if (e.is_replacement) repl_total++;
    }
    LOGI("ZIP central dir: %zu files (%lld textures, %llu MB) across %d part(s)",
         entries.size(), (long long)repl_total, (unsigned long long)(total_bytes >> 20), (int)nparts);

    jmethodID cb_mid = nullptr;
    if (jcb != nullptr) {
        jclass cls = env->GetObjectClass(jcb);
        cb_mid = env->GetMethodID(cls, "onProgress", "(JJJJJ)Z");
        if (env->ExceptionCheck()) {
            env->ExceptionClear();
            cb_mid = nullptr;
        }
        env->DeleteLocalRef(cls);
    }

    // Parallel ARM64 NEON worker pool (4 threads optimal on Android FUSE without dir-lock contention)
    unsigned hw = std::thread::hardware_concurrency();
    unsigned nthreads = hw >= 4 ? 4 : 2;
    if (entries.size() < 32) nthreads = 1;

    std::atomic<size_t> next_idx(0);
    std::atomic<int64_t> done_files(0);
    std::atomic<int64_t> skipped_files(0);
    std::atomic<int64_t> failed_files(0);
    std::atomic<uint64_t> done_bytes(0);
    std::atomic<bool> cancel_flag(false);
    std::atomic<bool> nospace_flag(false);
    std::vector<uint8_t> entry_ok(entries.size(), 0);
    std::unordered_set<std::string> dir_cache;
    std::mutex dir_mu;

    auto worker = [&]() {
        std::vector<uint8_t> ibuf(256 * 1024);
        std::vector<uint8_t> obuf(512 * 1024);
        while (!cancel_flag.load(std::memory_order_relaxed)) {
            size_t idx = next_idx.fetch_add(1, std::memory_order_relaxed);
            if (idx >= entries.size()) break;
            bool skipped = false;
            int err = 0;
            bool ok = extract_one_zip_entry(mfd, entries[idx], dest_root, ibuf, obuf, dir_cache, dir_mu, skipped, err);
            if (ok) {
                entry_ok[idx] = 1;
                done_files.fetch_add(1, std::memory_order_relaxed);
                done_bytes.fetch_add(entries[idx].uncomp_size, std::memory_order_relaxed);
                if (skipped) skipped_files.fetch_add(1, std::memory_order_relaxed);
            } else {
                if (err == ENOSPC) {
                    nospace_flag.store(true, std::memory_order_relaxed);
                    cancel_flag.store(true, std::memory_order_relaxed);
                }
                failed_files.fetch_add(1, std::memory_order_relaxed);
            }
        }
    };

    std::vector<std::thread> pool;
    pool.reserve(nthreads);
    for (unsigned t = 0; t < nthreads; t++) pool.emplace_back(worker);

    // Poll progress on caller JNI thread (safe JNI calls, zero AttachCurrentThread overhead!)
    while (true) {
        size_t cur_done = (size_t)done_files.load(std::memory_order_relaxed) + (size_t)failed_files.load(std::memory_order_relaxed);
        if (cb_mid != nullptr) {
            jboolean keep = env->CallBooleanMethod(jcb, cb_mid,
                (jlong)done_bytes.load(std::memory_order_relaxed), (jlong)total_bytes,
                (jlong)done_files.load(std::memory_order_relaxed), (jlong)entries.size(),
                (jlong)skipped_files.load(std::memory_order_relaxed));
            if (env->ExceptionCheck()) { env->ExceptionClear(); cancel_flag.store(true); }
            else if (!keep) { cancel_flag.store(true); }
        }
        if (cur_done >= entries.size() || cancel_flag.load(std::memory_order_relaxed)) break;
        std::this_thread::sleep_for(std::chrono::milliseconds(140));
    }

    for (auto &th : pool) th.join();

    if (nospace_flag.load()) {
        res[0] = -3;
        res[6] = (jlong)done_bytes.load();
        return finish();
    }
    if (cancel_flag.load()) {
        res[0] = -4;
        res[1] = (jlong)done_files.load();
        res[3] = (jlong)skipped_files.load();
        res[6] = (jlong)done_bytes.load();
        return finish();
    }

    // FINAL INTEGRITY VALIDATION PASS:
    // Freshly extracted files already passed hardware IEEE CRC32 + exact size + in-memory DDS/PNG header + atomic rename!
    // Re-check & auto-repair any entry that failed on the first pass (or retry once cleanly).
    std::vector<uint8_t> v_ibuf(256 * 1024), v_obuf(512 * 1024);
    int64_t verified = 0;
    int64_t still_bad = 0;
    for (size_t i = 0; i < entries.size(); i++) {
        if (entry_ok[i]) {
            verified++;
            continue;
        }
        const auto &ze = entries[i];
        std::string fpath = dest_root + "/" + ze.rel;
        if (file_matches_valid(fpath, ze.uncomp_size)) {
            verified++;
        } else {
            unlink(fpath.c_str());
            bool sk = false; int err = 0;
            if (extract_one_zip_entry(mfd, ze, dest_root, v_ibuf, v_obuf, dir_cache, dir_mu, sk, err) &&
                file_matches_valid(fpath, ze.uncomp_size)) {
                verified++;
            } else {
                still_bad++;
            }
        }
    }

    res[0] = (still_bad == 0) ? 0 : -5;
    res[1] = (jlong)entries.size();
    res[2] = (jlong)repl_total;
    res[3] = (jlong)skipped_files.load();
    res[4] = (jlong)verified;
    res[5] = (jlong)still_bad;
    res[6] = (jlong)total_bytes;
    LOGI("ZIP done: total=%lld textures=%lld resumed=%lld verified=%lld bad=%lld",
         (long long)res[1], (long long)res[2], (long long)res[3], (long long)res[4], (long long)res[5]);
    return finish();
}

JNIEXPORT jlongArray JNICALL
Java_com_dfdx047_dragonrage_data_NativeTexExtractor_nativeExtractRarPath(
    JNIEnv *env, jclass, jstring jpath, jstring jdest, jobject jcb) {
    // Returns [status, totalFiles, replacementCount, skippedResumed, verifiedOk, failedCount, totalBytes]
    jlong res[7] = { -1, 0, 0, 0, 0, 0, 0 };
    auto finish = [&]() {
        jlongArray arr = env->NewLongArray(7);
        env->SetLongArrayRegion(arr, 0, 7, res);
        return arr;
    };

    const char *path_c = env->GetStringUTFChars(jpath, nullptr);
    const char *dest_c = env->GetStringUTFChars(jdest, nullptr);
    std::string rar_path(path_c);
    std::string dest_root(dest_c);
    env->ReleaseStringUTFChars(jpath, path_c);
    env->ReleaseStringUTFChars(jdest, dest_c);

    RAROpenArchiveDataEx oad;
    memset(&oad, 0, sizeof(oad));
    oad.ArcName = (char *)rar_path.c_str();
    oad.OpenMode = RAR_OM_EXTRACT;

    HANDLE hArc = RAROpenArchiveEx(&oad);
    if (!hArc || oad.OpenResult != 0) {
        LOGE("RAROpenArchiveEx failed: result=%u path=%s", oad.OpenResult, rar_path.c_str());
        if (hArc) RARCloseArchive(hArc);
        return finish();
    }

    RarCtx ctx;
    ctx.dest_root = dest_root;
    ctx.env = env;
    ctx.cb = jcb;
    ctx.last_cb = std::chrono::steady_clock::now();
    if (jcb != nullptr) {
        jclass cls = env->GetObjectClass(jcb);
        ctx.mid = env->GetMethodID(cls, "onProgress", "(JJJJJ)Z");
        if (env->ExceptionCheck()) {
            env->ExceptionClear();
            ctx.mid = nullptr;
        }
        env->DeleteLocalRef(cls);
    }
    RARSetCallback(hArc, rar_callback, (LPARAM)&ctx);

    std::unordered_set<std::string> dir_cache;
    std::mutex dir_mu;
    std::vector<std::pair<std::string, uint64_t>> extracted_list;
    int64_t repl_count = 0;
    int64_t failed = 0;
    bool cancelled = false;
    bool archive_error = false;

    RARHeaderDataEx hdr;
    memset(&hdr, 0, sizeof(hdr));
    while (RARReadHeaderEx(hArc, &hdr) == 0) {
        bool is_dir = (hdr.Flags & RHDF_DIRECTORY) != 0;
        std::string raw_name(hdr.FileName);
        std::string rel;
        if (is_dir || !sanitize_rel(raw_name, rel)) {
            RARProcessFile(hArc, RAR_SKIP, nullptr, nullptr);
            continue;
        }
        uint64_t usize = (uint64_t)hdr.UnpSize + ((uint64_t)hdr.UnpSizeHigh << 32);
        std::string final_path = dest_root + "/" + rel;
        bool is_repl = is_replacement_name(rel);

        // Crash-safe resume: if already extracted with exact size & valid DDS/PNG header, skip!
        if (file_matches_valid(final_path, usize)) {
            RARProcessFile(hArc, RAR_SKIP, nullptr, nullptr);
            ctx.files_done++;
            ctx.files_skipped++;
            ctx.total_written += usize;
            if (is_repl) repl_count++;
            extracted_list.emplace_back(final_path, usize);
            auto now = std::chrono::steady_clock::now();
            if (ctx.cb && ctx.mid && std::chrono::duration_cast<std::chrono::milliseconds>(now - ctx.last_cb).count() >= 180) {
                ctx.last_cb = now;
                jboolean keep = ctx.env->CallBooleanMethod(ctx.cb, ctx.mid,
                    (jlong)ctx.total_written, (jlong)0, (jlong)ctx.files_done, (jlong)0, (jlong)ctx.files_skipped);
                if (ctx.env->ExceptionCheck()) { ctx.env->ExceptionClear(); cancelled = true; break; }
                if (!keep) { cancelled = true; break; }
            }
            continue;
        }

        ensure_parent_dirs(final_path, dir_cache, dir_mu);
        ctx.cur_part = final_path + ".part";
        ctx.cur_final = final_path;
        ctx.cur_written = 0;
        ctx.write_failed = false;
        ctx.last_errno = 0;
        ctx.wfd = open(ctx.cur_part.c_str(), O_WRONLY | O_CREAT | O_TRUNC, 0664);
        if (ctx.wfd < 0) {
            ctx.last_errno = errno;
            RARProcessFile(hArc, RAR_SKIP, nullptr, nullptr);
            if (ctx.last_errno == ENOSPC) { res[0] = -3; break; }
            failed++;
            continue;
        }

        // RAR_TEST decompresses with full CRC/BLAKE2 verification and feeds UCM_PROCESSDATA -> atomic .part file!
        int pr = RARProcessFile(hArc, RAR_TEST, nullptr, nullptr);
        int cl = close(ctx.wfd);
        ctx.wfd = -1;

        if (ctx.cancelled) {
            unlink(ctx.cur_part.c_str());
            cancelled = true;
            break;
        }
        if (ctx.write_failed && ctx.last_errno == ENOSPC) {
            unlink(ctx.cur_part.c_str());
            res[0] = -3;
            break;
        }
        if (pr == ERAR_EOPEN || pr == ERAR_BAD_ARCHIVE || pr == ERAR_END_ARCHIVE ||
            pr == ERAR_BAD_DATA || pr == ERAR_MISSING_PASSWORD) {
            unlink(ctx.cur_part.c_str());
            archive_error = true;
            break;
        }
        if (pr == 0 && cl == 0 && !ctx.write_failed && ctx.cur_written == usize) {
            if (rename(ctx.cur_part.c_str(), final_path.c_str()) == 0) {
                ctx.files_done++;
                if (is_repl) repl_count++;
                extracted_list.emplace_back(final_path, usize);
            } else {
                unlink(ctx.cur_part.c_str());
                failed++;
            }
        } else {
            unlink(ctx.cur_part.c_str());
            if (ctx.write_failed) {
                archive_error = true;
                break;
            }
            failed++;
        }
    }

    RARCloseArchive(hArc);

    if (res[0] == -3) {
        res[6] = (jlong)ctx.total_written;
        return finish();
    }
    if (cancelled || ctx.cancelled) {
        res[0] = -4;
        res[1] = ctx.files_done;
        res[3] = ctx.files_skipped;
        res[6] = (jlong)ctx.total_written;
        return finish();
    }
    if (archive_error) {
        res[0] = -6; /* distinct non-cancelled archive/extraction error code */
        res[1] = ctx.files_done;
        res[3] = ctx.files_skipped;
        res[5] = failed + 1;
        res[6] = (jlong)ctx.total_written;
        return finish();
    }

    // Final integrity validation pass on all extracted files
    int64_t verified = 0;
    int64_t bad = failed;
    for (const auto &it : extracted_list) {
        if (file_matches_valid(it.first, it.second)) verified++;
        else bad++;
    }

    res[0] = (bad == 0 && ctx.files_done > 0) ? 0 : (ctx.files_done == 0 ? -1 : -5);
    res[1] = ctx.files_done;
    res[2] = repl_count;
    res[3] = ctx.files_skipped;
    res[4] = verified;
    res[5] = bad;
    res[6] = (jlong)ctx.total_written;
    LOGI("RAR done: total=%lld textures=%lld resumed=%lld verified=%lld bad=%lld",
         (long long)res[1], (long long)res[2], (long long)res[3], (long long)res[4], (long long)res[5]);
    return finish();
}

} // extern "C"

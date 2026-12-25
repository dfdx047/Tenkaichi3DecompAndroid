#pragma once
#include <cstdint>
#include <cstdlib>
#include <string>
#if defined(__ANDROID__)
#include <sys/stat.h>
#include <unistd.h>
#ifndef BT2_HAVE_CHD
#define BT2_HAVE_CHD 1
#endif
#endif
#if defined(BT2_HAVE_CHD)
#include "../../../../port/src/dr_chd.h"
#include <mutex>
#endif

// The disc image the app opened for the engine comes as /proc/self/fd/<n>: it is read through that descriptor, where it
// lies, with pread (no shared position, so one reader does not hold up another). Opening the path again repeats the
// storage's permission check, which an app without storage permission fails for a document in Download/ (an "msf:"
// one). Elsewhere, and for a plain path, -1: the callers read it as a file.
// Supports both raw .ISO and compressed .CHD images seamlessly via libchdr (dr_chd.h).
inline int disc_image_fd(const std::string& path) {
#if defined(__ANDROID__)
    static const char prefix[]="/proc/self/fd/";
    if(path.compare(0,sizeof(prefix)-1,prefix)!=0)return -1;
    char* end=nullptr;
    const long fd=std::strtol(path.c_str()+sizeof(prefix)-1,&end,10);
    return end!=path.c_str()+sizeof(prefix)-1 && *end=='\0' && fd>=0?static_cast<int>(fd):-1;
#else
    (void)path;return -1;
#endif
}

#if defined(BT2_HAVE_CHD)
inline DrChd* disc_image_chd_for_fd(int fd) {
    static std::mutex mu;
    static int cached_fd = -1;
    static long long cached_mtime = 0;
    static DrChd* cached = nullptr;
    static bool cached_is_chd = false;
    if (fd < 0) return nullptr;
    struct stat st{};
    if (fstat(fd, &st) != 0) return nullptr;
    std::lock_guard<std::mutex> lk(mu);
    if (cached_fd == fd && cached_mtime == static_cast<long long>(st.st_mtime)) {
        return cached_is_chd ? cached : nullptr;
    }
    if (cached) { dr_chd_close(cached); cached = nullptr; }
    cached_fd = fd;
    cached_mtime = static_cast<long long>(st.st_mtime);
    cached_is_chd = false;
    if (dr_chd_probe_fd(fd)) {
        cached = dr_chd_open_fd(fd);
        cached_is_chd = (cached != nullptr);
    }
    return cached;
}

inline DrChd* disc_image_chd_for_path(const std::string& path) {
    static std::mutex mu;
    static std::string cached_path;
    static DrChd* cached = nullptr;
    static bool cached_is_chd = false;
    std::lock_guard<std::mutex> lk(mu);
    if (cached_path == path) {
        return cached_is_chd ? cached : nullptr;
    }
    if (cached) { dr_chd_close(cached); cached = nullptr; }
    cached_path = path;
    cached_is_chd = false;
    if (dr_chd_probe_path(path.c_str())) {
        cached = dr_chd_open_path(path.c_str());
        cached_is_chd = (cached != nullptr);
    }
    return cached;
}
#endif

inline bool disc_image_read(int fd,std::uint64_t offset,void* out,std::uint64_t size) {
#if defined(__ANDROID__)
#if defined(BT2_HAVE_CHD)
    if (DrChd* chd = disc_image_chd_for_fd(fd)) {
        return !size || dr_chd_read(chd, offset, out, static_cast<size_t>(size)) == static_cast<int64_t>(size);
    }
#endif
    auto* at=static_cast<char*>(out);
    while(size>0) {
        const ssize_t n=pread(fd,at,static_cast<std::size_t>(size),static_cast<off_t>(offset));
        if(n<=0)return false;
        at+=n;offset+=static_cast<std::uint64_t>(n);size-=static_cast<std::uint64_t>(n);
    }
    return true;
#else
    (void)fd;(void)offset;(void)out;return size==0;
#endif
}

// The image's length and time (seconds): what tells one image from another.
// For CHD images, returns the logical uncompressed ISO length so ISO9660 bounds checks succeed.
inline bool disc_image_stat(int fd,std::uint64_t& length,long long& seconds) {
#if defined(__ANDROID__)
    struct stat st{};
    if(fstat(fd,&st)!=0)return false;
    seconds=static_cast<long long>(st.st_mtime);
#if defined(BT2_HAVE_CHD)
    if (DrChd* chd = disc_image_chd_for_fd(fd)) {
        length = dr_chd_logical_size(chd);
        return true;
    }
#endif
    length=static_cast<std::uint64_t>(st.st_size);
    return true;
#else
    (void)fd;(void)length;(void)seconds;return false;
#endif
}

// LD_PRELOAD OS-Level Path Confinement Guard for Isolated C0 Learner Execution (P1-04)
// Enforces EACCES denial on any path matching colon-separated patterns in FN_SANDBOX_DENY_PATHS.
#ifndef _GNU_SOURCE
#define _GNU_SOURCE
#endif

#include <cerrno>
#include <cstdlib>
#include <cstring>
#include <dlfcn.h>
#include <fcntl.h>
#include <limits.h>
#include <stdarg.h>
#include <stdio.h>
#include <string>
#include <sys/stat.h>
#include <unistd.h>

namespace {

bool is_denied_path(const char* raw_path) noexcept {
    if (!raw_path) return false;
    const char* env_list = ::getenv("FN_SANDBOX_DENY_PATHS");
    if (!env_list || !*env_list) return false;

    std::string target(raw_path);
    char resolved_buf[PATH_MAX]{};
    if (::realpath(raw_path, resolved_buf) != nullptr) {
        target = resolved_buf;
    }

    const char* cur = env_list;
    while (*cur) {
        const char* sep = ::strchr(cur, ':');
        size_t len = sep ? static_cast<size_t>(sep - cur) : ::strlen(cur);
        if (len > 0) {
            std::string pat(cur, len);
            if (target.find(pat) != std::string::npos || std::string(raw_path).find(pat) != std::string::npos) {
                return true;
            }
        }
        if (!sep) break;
        cur = sep + 1;
    }
    return false;
}

} // namespace

extern "C" {

int open(const char* pathname, int flags, ...) {
    using OrigFn = int(*)(const char*, int, ...);
    static OrigFn real_open = reinterpret_cast<OrigFn>(dlsym(RTLD_NEXT, "open"));
    if (is_denied_path(pathname)) {
        errno = EACCES;
        return -1;
    }
    mode_t mode = 0;
    if (flags & O_CREAT) {
        va_list ap;
        va_start(ap, flags);
        mode = static_cast<mode_t>(va_arg(ap, int));
        va_end(ap);
        return real_open(pathname, flags, mode);
    }
    return real_open(pathname, flags);
}

int open64(const char* pathname, int flags, ...) {
    using OrigFn = int(*)(const char*, int, ...);
    static OrigFn real_open64 = reinterpret_cast<OrigFn>(dlsym(RTLD_NEXT, "open64"));
    if (is_denied_path(pathname)) {
        errno = EACCES;
        return -1;
    }
    mode_t mode = 0;
    if (flags & O_CREAT) {
        va_list ap;
        va_start(ap, flags);
        mode = static_cast<mode_t>(va_arg(ap, int));
        va_end(ap);
        return real_open64(pathname, flags, mode);
    }
    return real_open64(pathname, flags);
}

int openat(int dirfd, const char* pathname, int flags, ...) {
    using OrigFn = int(*)(int, const char*, int, ...);
    static OrigFn real_openat = reinterpret_cast<OrigFn>(dlsym(RTLD_NEXT, "openat"));
    if (is_denied_path(pathname)) {
        errno = EACCES;
        return -1;
    }
    mode_t mode = 0;
    if (flags & O_CREAT) {
        va_list ap;
        va_start(ap, flags);
        mode = static_cast<mode_t>(va_arg(ap, int));
        va_end(ap);
        return real_openat(dirfd, pathname, flags, mode);
    }
    return real_openat(dirfd, pathname, flags);
}

int openat64(int dirfd, const char* pathname, int flags, ...) {
    using OrigFn = int(*)(int, const char*, int, ...);
    static OrigFn real_openat64 = reinterpret_cast<OrigFn>(dlsym(RTLD_NEXT, "openat64"));
    if (is_denied_path(pathname)) {
        errno = EACCES;
        return -1;
    }
    mode_t mode = 0;
    if (flags & O_CREAT) {
        va_list ap;
        va_start(ap, flags);
        mode = static_cast<mode_t>(va_arg(ap, int));
        va_end(ap);
        return real_openat64(dirfd, pathname, flags, mode);
    }
    return real_openat64(dirfd, pathname, flags);
}

FILE* fopen(const char* pathname, const char* mode) {
    using OrigFn = FILE*(*)(const char*, const char*);
    static OrigFn real_fopen = reinterpret_cast<OrigFn>(dlsym(RTLD_NEXT, "fopen"));
    if (is_denied_path(pathname)) {
        errno = EACCES;
        return nullptr;
    }
    return real_fopen(pathname, mode);
}

FILE* fopen64(const char* pathname, const char* mode) {
    using OrigFn = FILE*(*)(const char*, const char*);
    static OrigFn real_fopen64 = reinterpret_cast<OrigFn>(dlsym(RTLD_NEXT, "fopen64"));
    if (is_denied_path(pathname)) {
        errno = EACCES;
        return nullptr;
    }
    return real_fopen64(pathname, mode);
}

int access(const char* pathname, int mode) {
    using OrigFn = int(*)(const char*, int);
    static OrigFn real_access = reinterpret_cast<OrigFn>(dlsym(RTLD_NEXT, "access"));
    if (is_denied_path(pathname)) {
        errno = EACCES;
        return -1;
    }
    return real_access(pathname, mode);
}

} // extern "C"

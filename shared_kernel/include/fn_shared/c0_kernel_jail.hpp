#pragma once

#include <cerrno>
#include <cstdint>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <fcntl.h>
#include <filesystem>
#include <functional>
#include <stdexcept>
#include <string>
#include <sys/mman.h>
#include <sys/mount.h>
#include <sys/prctl.h>
#include <sys/stat.h>
#include <sys/syscall.h>
#include <sys/wait.h>
#include <unistd.h>
#include <vector>

namespace fn_shared {

struct JailMountSpec {
    std::string host_path{};
    std::string guest_rel_path{};
    bool is_directory{false};
};

struct KernelJailConfig {
    std::filesystem::path constitution_dir{};
    std::vector<JailMountSpec> extra_ro_mounts{};
};

struct KernelJailRunResult {
    bool jail_setup_ok{false};
    int exit_code{-1};
    std::vector<uint8_t> ipc_payload{};
    std::string error_reason{};
};

inline bool ipc_write_frame(int fd, const void* data, size_t len) noexcept {
    uint64_t sz = static_cast<uint64_t>(len);
    const uint8_t* p = reinterpret_cast<const uint8_t*>(&sz);
    size_t done = 0u;
    while (done < sizeof(sz)) {
        ssize_t n = ::write(fd, p + done, sizeof(sz) - done);
        if (n < 0) { if (errno == EINTR) continue; return false; }
        done += static_cast<size_t>(n);
    }
    const uint8_t* dp = static_cast<const uint8_t*>(data);
    done = 0u;
    while (done < len) {
        ssize_t n = ::write(fd, dp + done, len - done);
        if (n < 0) { if (errno == EINTR) continue; return false; }
        done += static_cast<size_t>(n);
    }
    return true;
}

inline bool ipc_read_frame(int fd, std::vector<uint8_t>& out, size_t max_bytes = (64u << 20)) noexcept {
    out.clear();
    uint64_t sz = 0u;
    uint8_t* p = reinterpret_cast<uint8_t*>(&sz);
    size_t done = 0u;
    while (done < sizeof(sz)) {
        ssize_t n = ::read(fd, p + done, sizeof(sz) - done);
        if (n < 0) { if (errno == EINTR) continue; return false; }
        if (n == 0) return false;
        done += static_cast<size_t>(n);
    }
    if (sz > max_bytes) return false;
    out.resize(static_cast<size_t>(sz));
    done = 0u;
    while (done < static_cast<size_t>(sz)) {
        ssize_t n = ::read(fd, out.data() + done, static_cast<size_t>(sz) - done);
        if (n < 0) { if (errno == EINTR) continue; return false; }
        if (n == 0) return false;
        done += static_cast<size_t>(n);
    }
    return true;
}

namespace jail_detail {

inline bool write_proc_text(const char* path, const std::string& text) noexcept {
    int fd = ::open(path, O_WRONLY | O_CLOEXEC);
    if (fd < 0) return false;
    ssize_t w = ::write(fd, text.data(), text.size());
    int saved_err = errno;
    ::close(fd);
    errno = saved_err;
    return w == static_cast<ssize_t>(text.size());
}

inline int sys_pivot_root(const char* new_root, const char* put_old) noexcept {
    return static_cast<int>(::syscall(SYS_pivot_root, new_root, put_old));
}

inline void mkdir_p_relative(const std::filesystem::path& root, const std::filesystem::path& rel) {
    std::filesystem::path cur = root;
    for (const auto& part : rel) {
        if (part.empty() || part == ".") continue;
        cur /= part;
        ::mkdir(cur.c_str(), 0755);
    }
}

inline void bind_ro_target(const std::string& host_src, const std::string& mnt_dst, bool is_dir) {
    if (is_dir) {
        ::mkdir(mnt_dst.c_str(), 0755);
    } else {
        int fd = ::open(mnt_dst.c_str(), O_CREAT | O_WRONLY | O_CLOEXEC, 0444);
        if (fd >= 0) ::close(fd);
    }
    if (::mount(host_src.c_str(), mnt_dst.c_str(), nullptr, MS_BIND | MS_REC, nullptr) != 0) {
        throw std::runtime_error("bind mount failed: " + host_src + " -> " + mnt_dst + " (" + std::strerror(errno) + ")");
    }
    if (::mount(nullptr, mnt_dst.c_str(), nullptr,
                MS_REMOUNT | MS_BIND | MS_RDONLY | MS_NOSUID | MS_NODEV | MS_NOEXEC, nullptr) != 0) {
        throw std::runtime_error("ro remount failed: " + mnt_dst + " (" + std::strerror(errno) + ")");
    }
}

inline void setup_c0_namespace_and_pivot_root(
    const KernelJailConfig& cfg,
    const std::filesystem::path& jail_root,
    uid_t host_uid,
    gid_t host_gid) {
    if (::unshare(CLONE_NEWUSER | CLONE_NEWNS) != 0) {
        throw std::runtime_error(std::string("unshare(NEWUSER|NEWNS) failed: ") + std::strerror(errno));
    }
    if (!write_proc_text("/proc/self/setgroups", "deny") ||
        !write_proc_text("/proc/self/uid_map", "0 " + std::to_string(host_uid) + " 1\n") ||
        !write_proc_text("/proc/self/gid_map", "0 " + std::to_string(host_gid) + " 1\n")) {
        throw std::runtime_error("uid/gid map write failed");
    }
    if (::mount(nullptr, "/", nullptr, MS_REC | MS_PRIVATE, nullptr) != 0) {
        throw std::runtime_error("MS_PRIVATE failed");
    }
    std::filesystem::create_directories(jail_root / "constitution");
    std::filesystem::create_directories(jail_root / "observations");
    std::filesystem::create_directories(jail_root / "old_root");

    if (::mount(jail_root.c_str(), jail_root.c_str(), nullptr, MS_BIND, nullptr) != 0) {
        throw std::runtime_error("jail_root bind mount failed");
    }
    bind_ro_target(cfg.constitution_dir.string(), (jail_root / "constitution").string(), true);

    for (const auto& m : cfg.extra_ro_mounts) {
        std::filesystem::path rel = std::filesystem::path(m.guest_rel_path).relative_path();
        if (rel.has_parent_path()) mkdir_p_relative(jail_root, rel.parent_path());
        bind_ro_target(m.host_path, (jail_root / rel).string(), m.is_directory);
    }

    if (::chdir(jail_root.c_str()) != 0) {
        throw std::runtime_error("chdir(jail_root) failed");
    }
    if (sys_pivot_root(".", "old_root") != 0) {
        throw std::runtime_error(std::string("pivot_root failed: ") + std::strerror(errno));
    }
    if (::chdir("/") != 0) {
        throw std::runtime_error("chdir('/') after pivot_root failed");
    }
    if (::umount2("/old_root", MNT_DETACH) != 0) {
        throw std::runtime_error("umount2(/old_root) failed");
    }
    ::rmdir("/old_root");
    // Remount jailed / read-only as well so root writes fail with EROFS
    (void)::mount(nullptr, "/", nullptr, MS_REMOUNT | MS_BIND | MS_RDONLY | MS_NOSUID | MS_NODEV, nullptr);
    (void)::prctl(PR_SET_NO_NEW_PRIVS, 1, 0, 0, 0);
}

} // namespace jail_detail

inline KernelJailRunResult run_in_c0_readonly_jail(
    const KernelJailConfig& cfg,
    const std::function<int(int ipc_wfd)>& child_fn) {
    KernelJailRunResult res;
    if (!std::filesystem::exists(cfg.constitution_dir)) {
        res.error_reason = "constitution_dir missing: " + cfg.constitution_dir.string();
        return res;
    }
    for (const auto& m : cfg.extra_ro_mounts) {
        if (!std::filesystem::exists(m.host_path)) {
            res.error_reason = "mount target missing: " + m.host_path;
            return res;
        }
    }

    int ipc_pipe[2]{-1, -1};
    int err_pipe[2]{-1, -1};
    if (::pipe2(ipc_pipe, O_CLOEXEC) != 0 || ::pipe2(err_pipe, O_CLOEXEC) != 0) {
        if (ipc_pipe[0] >= 0) { ::close(ipc_pipe[0]); ::close(ipc_pipe[1]); }
        res.error_reason = "pipe2 failed";
        return res;
    }

    const uid_t host_uid = ::geteuid();
    const gid_t host_gid = ::getegid();
    std::string tmpl = "/tmp/fn_c0_jail_XXXXXX";
    std::vector<char> tmpl_buf(tmpl.begin(), tmpl.end());
    tmpl_buf.push_back('\0');
    char* tmp_cstr = ::mkdtemp(tmpl_buf.data());
    if (!tmp_cstr) {
        ::close(ipc_pipe[0]); ::close(ipc_pipe[1]);
        ::close(err_pipe[0]); ::close(err_pipe[1]);
        res.error_reason = "mkdtemp failed";
        return res;
    }
    std::filesystem::path jail_root(tmp_cstr);

    pid_t pid = ::fork();
    if (pid < 0) {
        ::close(ipc_pipe[0]); ::close(ipc_pipe[1]);
        ::close(err_pipe[0]); ::close(err_pipe[1]);
        std::filesystem::remove_all(jail_root);
        res.error_reason = "fork failed";
        return res;
    }

    if (pid == 0) {
        ::close(ipc_pipe[0]);
        ::close(err_pipe[0]);
        long max_fd = ::sysconf(_SC_OPEN_MAX);
        if (max_fd < 0 || max_fd > 4096) max_fd = 1024;
        for (int fd = 3; fd < static_cast<int>(max_fd); ++fd) {
            if (fd != ipc_pipe[1] && fd != err_pipe[1]) ::close(fd);
        }
        auto fail_child = [&](const std::string& msg) {
            ssize_t wr = ::write(err_pipe[1], msg.data(), msg.size());
            (void)wr;
            ::close(err_pipe[1]);
            ::close(ipc_pipe[1]);
            ::_exit(91);
        };
        try {
            jail_detail::setup_c0_namespace_and_pivot_root(cfg, jail_root, host_uid, host_gid);
        } catch (const std::exception& ex) {
            fail_child(ex.what());
        }
        ::close(err_pipe[1]);
        int rc = child_fn(ipc_pipe[1]);
        ::close(ipc_pipe[1]);
        ::_exit(rc);
    }

    ::close(ipc_pipe[1]);
    ::close(err_pipe[1]);

    std::string child_err;
    char ebuf[256];
    ssize_t en = 0;
    while ((en = ::read(err_pipe[0], ebuf, sizeof(ebuf))) > 0) {
        child_err.append(ebuf, static_cast<size_t>(en));
    }
    ::close(err_pipe[0]);

    if (child_err.empty()) {
        std::vector<uint8_t> frame;
        if (ipc_read_frame(ipc_pipe[0], frame)) res.ipc_payload = std::move(frame);
        res.jail_setup_ok = true;
    } else {
        res.jail_setup_ok = false;
        res.error_reason = child_err;
    }
    ::close(ipc_pipe[0]);

    int status = 0;
    ::waitpid(pid, &status, 0);
    if (WIFEXITED(status)) res.exit_code = WEXITSTATUS(status);
    else if (WIFSIGNALED(status)) res.exit_code = 128 + WTERMSIG(status);
    else res.exit_code = -1;

    std::error_code ec;
    std::filesystem::remove_all(jail_root, ec);
    return res;
}

inline KernelJailRunResult run_isolated_elf_in_c0_readonly_jail(
    const KernelJailConfig& cfg,
    const std::filesystem::path& worker_elf_path,
    const std::vector<std::string>& extra_args = {}) {
    KernelJailRunResult res;
    if (!std::filesystem::exists(cfg.constitution_dir)) {
        res.error_reason = "constitution_dir missing: " + cfg.constitution_dir.string();
        return res;
    }
    if (!std::filesystem::exists(worker_elf_path)) {
        res.error_reason = "worker_elf missing: " + worker_elf_path.string();
        return res;
    }
    for (const auto& m : cfg.extra_ro_mounts) {
        if (!std::filesystem::exists(m.host_path)) {
            res.error_reason = "mount target missing: " + m.host_path;
            return res;
        }
    }

    int ipc_pipe[2]{-1, -1};
    int err_pipe[2]{-1, -1};
    if (::pipe2(ipc_pipe, O_CLOEXEC) != 0 || ::pipe2(err_pipe, O_CLOEXEC) != 0) {
        if (ipc_pipe[0] >= 0) { ::close(ipc_pipe[0]); ::close(ipc_pipe[1]); }
        res.error_reason = "pipe2 failed";
        return res;
    }

    const uid_t host_uid = ::geteuid();
    const gid_t host_gid = ::getegid();
    std::string tmpl = "/tmp/fn_c0_elfjail_XXXXXX";
    std::vector<char> tmpl_buf(tmpl.begin(), tmpl.end());
    tmpl_buf.push_back('\0');
    char* tmp_cstr = ::mkdtemp(tmpl_buf.data());
    if (!tmp_cstr) {
        ::close(ipc_pipe[0]); ::close(ipc_pipe[1]);
        ::close(err_pipe[0]); ::close(err_pipe[1]);
        res.error_reason = "mkdtemp failed";
        return res;
    }
    std::filesystem::path jail_root(tmp_cstr);

    pid_t pid = ::fork();
    if (pid < 0) {
        ::close(ipc_pipe[0]); ::close(ipc_pipe[1]);
        ::close(err_pipe[0]); ::close(err_pipe[1]);
        std::filesystem::remove_all(jail_root);
        res.error_reason = "fork failed";
        return res;
    }

    if (pid == 0) {
        ::close(ipc_pipe[0]);
        ::close(err_pipe[0]);
        auto fail_child = [&](const std::string& msg) -> void {
            ssize_t wr = ::write(err_pipe[1], msg.data(), msg.size());
            (void)wr;
            ::close(err_pipe[1]);
            ::close(ipc_pipe[1]);
            ::_exit(91);
        };

        int src_fd = ::open(worker_elf_path.c_str(), O_RDONLY | O_CLOEXEC);
        if (src_fd < 0) fail_child("open worker_elf failed");

        int exec_fd = static_cast<int>(::syscall(SYS_memfd_create, "fn_c0_worker", MFD_CLOEXEC | MFD_ALLOW_SEALING));
        if (exec_fd < 0) { ::close(src_fd); fail_child("memfd_create failed"); }

        char xbuf[8192];
        ssize_t nr = 0;
        while ((nr = ::read(src_fd, xbuf, sizeof(xbuf))) > 0) {
            ssize_t off = 0;
            while (off < nr) {
                ssize_t nw = ::write(exec_fd, xbuf + off, static_cast<size_t>(nr - off));
                if (nw <= 0) { ::close(src_fd); ::close(exec_fd); fail_child("memfd write failed"); }
                off += nw;
            }
        }
        ::close(src_fd);
        (void)::fchmod(exec_fd, 0555);
        (void)::fcntl(exec_fd, F_ADD_SEALS, F_SEAL_SEAL | F_SEAL_SHRINK | F_SEAL_GROW | F_SEAL_WRITE);

        // Move exec_fd and err_pipe[1] out of FD <= 5 BEFORE dup2(..., 3) so nothing can clobber them!
        if (exec_fd <= 5) {
            int moved = ::fcntl(exec_fd, F_DUPFD_CLOEXEC, 6);
            if (moved < 0) fail_child("F_DUPFD_CLOEXEC failed");
            ::close(exec_fd);
            exec_fd = moved;
        }
        if (err_pipe[1] <= 5) {
            int moved_err = ::fcntl(err_pipe[1], F_DUPFD_CLOEXEC, 7);
            if (moved_err < 0) { ::close(exec_fd); fail_child("F_DUPFD_CLOEXEC err_pipe failed"); }
            ::close(err_pipe[1]);
            err_pipe[1] = moved_err;
        }
        // Remap IPC pipe stably to FD 3 (inheritable across execveat) and close all other FDs >= 4
        if (ipc_pipe[1] != 3) {
            if (::dup2(ipc_pipe[1], 3) != 3) { ::close(exec_fd); fail_child("dup2(3) failed"); }
            ::close(ipc_pipe[1]);
        } else {
            int fl = ::fcntl(3, F_GETFD);
            if (fl >= 0) (void)::fcntl(3, F_SETFD, fl & ~FD_CLOEXEC);
        }

        long max_fd = ::sysconf(_SC_OPEN_MAX);
        if (max_fd < 0 || max_fd > 4096) max_fd = 1024;
        for (int fd = 4; fd < static_cast<int>(max_fd); ++fd) {
            if (fd != exec_fd && fd != err_pipe[1]) ::close(fd);
        }

        try {
            jail_detail::setup_c0_namespace_and_pivot_root(cfg, jail_root, host_uid, host_gid);
        } catch (const std::exception& ex) {
            ::close(exec_fd);
            fail_child(ex.what());
        }

        std::string a0 = "c0_blind_learner_worker";
        std::string a1 = "3";
        std::vector<std::string> storage;
        storage.push_back(a0);
        storage.push_back(a1);
        for (const auto& ea : extra_args) storage.push_back(ea);
        std::vector<char*> cargv;
        cargv.reserve(storage.size() + 1u);
        for (auto& s : storage) cargv.push_back(s.data());
        cargv.push_back(nullptr);
        char* empty_env[] = {nullptr};

        ::close(err_pipe[1]);
        ::syscall(SYS_execveat, exec_fd, "", cargv.data(), empty_env, AT_EMPTY_PATH);
        ::_exit(127);
    }

    ::close(ipc_pipe[1]);
    ::close(err_pipe[1]);

    std::string child_err;
    char ebuf[256];
    ssize_t en = 0;
    while ((en = ::read(err_pipe[0], ebuf, sizeof(ebuf))) > 0) {
        child_err.append(ebuf, static_cast<size_t>(en));
    }
    ::close(err_pipe[0]);

    if (child_err.empty()) {
        std::vector<uint8_t> frame;
        if (ipc_read_frame(ipc_pipe[0], frame)) res.ipc_payload = std::move(frame);
        res.jail_setup_ok = true;
    } else {
        res.jail_setup_ok = false;
        res.error_reason = child_err;
    }
    ::close(ipc_pipe[0]);

    int status = 0;
    ::waitpid(pid, &status, 0);
    if (WIFEXITED(status)) res.exit_code = WEXITSTATUS(status);
    else if (WIFSIGNALED(status)) res.exit_code = 128 + WTERMSIG(status);
    else res.exit_code = -1;

    std::error_code ec;
    std::filesystem::remove_all(jail_root, ec);
    return res;
}

} // namespace fn_shared

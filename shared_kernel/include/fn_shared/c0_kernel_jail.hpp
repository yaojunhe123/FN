#pragma once

#include <cerrno>
#include <cstdint>
#include <cstring>
#include <fcntl.h>
#include <filesystem>
#include <functional>
#include <stdexcept>
#include <string>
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
    const std::filesystem::path stage_root =
        std::filesystem::temp_directory_path() / ("fn_c0_jail_" + std::to_string(::getpid()));
    std::error_code ec;
    std::filesystem::remove_all(stage_root, ec);
    std::filesystem::create_directories(stage_root, ec);

    pid_t pid = ::fork();
    if (pid < 0) {
        ::close(ipc_pipe[0]); ::close(ipc_pipe[1]);
        ::close(err_pipe[0]); ::close(err_pipe[1]);
        std::filesystem::remove_all(stage_root, ec);
        res.error_reason = "fork failed";
        return res;
    }

    if (pid == 0) {
        ::close(ipc_pipe[0]);
        ::close(err_pipe[0]);
        auto fail_child = [&](const std::string& msg) -> void {
            if (::write(err_pipe[1], msg.data(), msg.size()) < 0) {}
            ::close(err_pipe[1]);
            ::close(ipc_pipe[1]);
            ::_exit(126);
        };

        try {
            if (::unshare(CLONE_NEWUSER | CLONE_NEWNS) != 0) {
                fail_child(std::string("unshare(CLONE_NEWUSER|CLONE_NEWNS) failed: ") + std::strerror(errno));
            }
            if (!jail_detail::write_proc_text("/proc/self/setgroups", "deny\n")) {
                fail_child("setgroups deny failed");
            }
            if (!jail_detail::write_proc_text("/proc/self/uid_map", "0 " + std::to_string(host_uid) + " 1\n")) {
                fail_child("uid_map write failed");
            }
            if (!jail_detail::write_proc_text("/proc/self/gid_map", "0 " + std::to_string(host_gid) + " 1\n")) {
                fail_child("gid_map write failed");
            }
            if (::mount(nullptr, "/", nullptr, MS_REC | MS_PRIVATE, nullptr) != 0) {
                fail_child(std::string("MS_PRIVATE failed: ") + std::strerror(errno));
            }
            const std::string root_str = stage_root.string();
            if (::mount("tmpfs", root_str.c_str(), "tmpfs", MS_NOSUID | MS_NODEV, "size=16m,mode=0755") != 0) {
                fail_child(std::string("tmpfs mount failed: ") + std::strerror(errno));
            }
            const std::filesystem::path mnt_const = stage_root / "constitution";
            const std::filesystem::path mnt_obs = stage_root / "observations";
            const std::filesystem::path mnt_old = stage_root / ".old_root";
            ::mkdir(mnt_const.c_str(), 0755);
            ::mkdir(mnt_obs.c_str(), 0755);
            ::mkdir(mnt_old.c_str(), 0755);

            jail_detail::bind_ro_target(cfg.constitution_dir.string(), mnt_const.string(), true);
            for (const auto& m : cfg.extra_ro_mounts) {
                std::filesystem::path rel(m.guest_rel_path);
                if (rel.is_absolute()) rel = rel.relative_path();
                if (rel.has_parent_path()) {
                    jail_detail::mkdir_p_relative(stage_root, rel.parent_path());
                }
                std::filesystem::path full_dst = stage_root / rel;
                jail_detail::bind_ro_target(m.host_path, full_dst.string(), m.is_directory);
            }

            if (::chdir(root_str.c_str()) != 0) {
                fail_child("chdir stage_root failed");
            }
            if (jail_detail::sys_pivot_root(".", ".old_root") != 0) {
                fail_child(std::string("pivot_root failed: ") + std::strerror(errno));
            }
            if (::chdir("/") != 0) {
                fail_child("chdir / in jail failed");
            }
            if (::umount2("/.old_root", MNT_DETACH) != 0) {
                fail_child(std::string("umount2 .old_root failed: ") + std::strerror(errno));
            }
            if (::rmdir("/.old_root") != 0) {}
            (void)::prctl(PR_SET_NO_NEW_PRIVS, 1, 0, 0, 0);

            ::close(err_pipe[1]);
            int rc = child_fn(ipc_pipe[1]);
            ::close(ipc_pipe[1]);
            ::_exit(rc);
        } catch (const std::exception& ex) {
            fail_child(ex.what());
        }
        ::_exit(126);
    }

    ::close(ipc_pipe[1]);
    ::close(err_pipe[1]);

    std::vector<uint8_t> frame_buf;
    bool got_frame = ipc_read_frame(ipc_pipe[0], frame_buf);
    ::close(ipc_pipe[0]);

    std::string child_err;
    char ebuf[512];
    while (true) {
        ssize_t n = ::read(err_pipe[0], ebuf, sizeof(ebuf));
        if (n < 0) { if (errno == EINTR) continue; break; }
        if (n == 0) break;
        child_err.append(ebuf, static_cast<size_t>(n));
    }
    ::close(err_pipe[0]);

    int status = 0;
    while (::waitpid(pid, &status, 0) < 0 && errno == EINTR) {}
    std::filesystem::remove_all(stage_root, ec);

    if (WIFEXITED(status)) {
        res.exit_code = WEXITSTATUS(status);
    } else if (WIFSIGNALED(status)) {
        res.exit_code = 128 + WTERMSIG(status);
    }
    res.jail_setup_ok = child_err.empty() && got_frame && res.exit_code == 0;
    res.ipc_payload = std::move(frame_buf);
    res.error_reason = child_err;
    return res;
}

} // namespace fn_shared

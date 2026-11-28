#pragma once

#include "bare_ast_vm.hpp"
#include "c0_ipc_protocol.hpp"

#include <cerrno>
#include <cstdio>
#include <cstring>
#include <dirent.h>
#include <fcntl.h>
#include <filesystem>
#include <fstream>
#include <functional>
#include <sched.h>
#include <sstream>
#include <string>
#include <sys/mman.h>
#include <sys/mount.h>
#include <sys/prctl.h>
#include <sys/stat.h>
#include <sys/syscall.h>
#include <sys/wait.h>
#include <unistd.h>
#include <vector>

namespace fn_exp {

namespace fs = std::filesystem;

struct KernelJailConfig {
    fs::path              constitution_dir;
    std::vector<std::string> allowed_constitution_files;
    std::string           observation_filename{"sample_trace.json"};
    std::string           observation_payload{"{\"trace\":[0,1,3,6,10,15]}\n"};
};

struct KernelJailOutcome {
    bool        passed{false};
    int         child_exit_code{-1};
    std::string detail;
};

inline bool copy_exact_file_bytes(const fs::path& src, const fs::path& dst) {
    std::ifstream ifs(src, std::ios::binary);
    if (!ifs) return false;
    std::ostringstream ss;
    ss << ifs.rdbuf();
    std::ofstream ofs(dst, std::ios::binary | std::ios::trunc);
    if (!ofs) return false;
    const std::string data = ss.str();
    ofs.write(data.data(), static_cast<std::streamsize>(data.size()));
    return ofs.good();
}

inline int setup_c0_namespace_and_pivot_root(
    const KernelJailConfig& cfg,
    const fs::path& jail_stage,
    uid_t host_uid,
    gid_t host_gid) {
    if (::unshare(CLONE_NEWUSER | CLONE_NEWNS) != 0) return 101;

    int sfd = ::open("/proc/self/setgroups", O_WRONLY);
    if (sfd >= 0) {
        if (::write(sfd, "deny", 4) < 0) {}
        ::close(sfd);
    }
    char mapbuf[64];
    int ufd = ::open("/proc/self/uid_map", O_WRONLY);
    if (ufd < 0) return 102;
    int ulen = std::snprintf(mapbuf, sizeof(mapbuf), "0 %u 1\n", static_cast<unsigned>(host_uid));
    if (::write(ufd, mapbuf, static_cast<size_t>(ulen)) != ulen) return 103;
    ::close(ufd);

    int gfd = ::open("/proc/self/gid_map", O_WRONLY);
    if (gfd < 0) return 104;
    int glen = std::snprintf(mapbuf, sizeof(mapbuf), "0 %u 1\n", static_cast<unsigned>(host_gid));
    if (::write(gfd, mapbuf, static_cast<size_t>(glen)) != glen) return 105;
    ::close(gfd);

    if (::mount(nullptr, "/", nullptr, MS_REC | MS_PRIVATE, nullptr) != 0) return 106;
    if (::mount("tmpfs", jail_stage.c_str(), "tmpfs", 0, "size=16m,mode=0755") != 0) return 107;

    std::error_code ec;
    const fs::path j_const = jail_stage / "constitution";
    const fs::path j_obs = jail_stage / "observations";
    const fs::path j_old = jail_stage / ".old_root";
    fs::create_directories(j_const, ec);
    fs::create_directories(j_obs, ec);
    fs::create_directories(j_old, ec);

    for (const auto& fname : cfg.allowed_constitution_files) {
        if (!copy_exact_file_bytes(cfg.constitution_dir / fname, j_const / fname)) return 108;
    }
    {
        std::ofstream obs(j_obs / cfg.observation_filename, std::ios::binary | std::ios::trunc);
        obs.write(cfg.observation_payload.data(), static_cast<std::streamsize>(cfg.observation_payload.size()));
        if (!obs.good()) return 109;
    }

    if (::mount(j_const.c_str(), j_const.c_str(), nullptr, MS_BIND | MS_REC, nullptr) != 0) return 110;
    if (::mount(nullptr, j_const.c_str(), nullptr, MS_BIND | MS_REMOUNT | MS_RDONLY | MS_NOSUID | MS_NODEV | MS_NOEXEC, nullptr) != 0) return 111;
    if (::mount(j_obs.c_str(), j_obs.c_str(), nullptr, MS_BIND | MS_REC, nullptr) != 0) return 112;
    if (::mount(nullptr, j_obs.c_str(), nullptr, MS_BIND | MS_REMOUNT | MS_RDONLY | MS_NOSUID | MS_NODEV | MS_NOEXEC, nullptr) != 0) return 113;

    if (::chdir(jail_stage.c_str()) != 0) return 114;
    if (::syscall(SYS_pivot_root, ".", ".old_root") != 0) return 115;
    if (::chdir("/") != 0) return 116;
    if (::umount2("/.old_root", MNT_DETACH) != 0) return 117;
    ::rmdir("/.old_root");

    ::mount(nullptr, "/", nullptr, MS_REMOUNT | MS_RDONLY | MS_NOSUID | MS_NODEV | MS_NOEXEC, nullptr);
    ::prctl(PR_SET_NO_NEW_PRIVS, 1, 0, 0, 0);
    return 0;
}

// Launch a SEPARATELY COMPILED static ELF worker inside a clean Linux user+mount namespace
// using `O_CLOEXEC` + `fexecve(..., empty_env)` so parent referee memory & env are 100% wiped.
inline KernelJailOutcome run_execve_worker_in_c0_jail(
    const KernelJailConfig& cfg,
    const fs::path& worker_elf_path,
    const std::function<bool(int, int)>& parent_referee_fn) {
    KernelJailOutcome res;
    if (!fs::exists(worker_elf_path)) {
        res.detail = "Missing standalone worker ELF: " + worker_elf_path.string();
        return res;
    }

    int req_pipe[2]{-1, -1};
    int resp_pipe[2]{-1, -1};
    if (::pipe(req_pipe) != 0 || ::pipe(resp_pipe) != 0) {
        res.detail = "pipe() failed";
        return res;
    }

    const uid_t host_uid = ::getuid();
    const gid_t host_gid = ::getgid();
    const fs::path jail_stage = fs::temp_directory_path() / ("fn_c0_exec_jail_" + std::to_string(::getpid()));
    std::error_code ec;
    fs::remove_all(jail_stage, ec);
    fs::create_directories(jail_stage, ec);

    pid_t pid = ::fork();
    if (pid < 0) {
        ::close(req_pipe[0]); ::close(req_pipe[1]);
        ::close(resp_pipe[0]); ::close(resp_pipe[1]);
        fs::remove_all(jail_stage, ec);
        res.detail = "fork() failed";
        return res;
    }

    if (pid == 0) {
        ::close(req_pipe[0]);
        ::close(resp_pipe[1]);

        int src_fd = ::open(worker_elf_path.c_str(), O_RDONLY | O_CLOEXEC);
        if (src_fd < 0) _exit(94);
        int exec_fd = ::memfd_create("c0_worker", MFD_CLOEXEC | MFD_ALLOW_SEALING);
        if (exec_fd < 0) { ::close(src_fd); _exit(95); }
        {
            char copy_buf[65536];
            ssize_t nr = 0;
            while ((nr = ::read(src_fd, copy_buf, sizeof(copy_buf))) > 0) {
                ssize_t off = 0;
                while (off < nr) {
                    ssize_t nw = ::write(exec_fd, copy_buf + off, static_cast<size_t>(nr - off));
                    if (nw <= 0) { ::close(src_fd); ::close(exec_fd); _exit(95); }
                    off += nw;
                }
            }
            if (nr < 0) { ::close(src_fd); ::close(exec_fd); _exit(95); }
        }
        ::close(src_fd);
        (void)::fchmod(exec_fd, 0555);
        (void)::fcntl(exec_fd, F_ADD_SEALS, F_SEAL_SEAL | F_SEAL_SHRINK | F_SEAL_GROW | F_SEAL_WRITE);

        // Remap pipe descriptors stably to FD 3 (req write) and FD 4 (resp read)
        if (req_pipe[1] != 3) {
            if (::dup2(req_pipe[1], 3) != 3) _exit(96);
            ::close(req_pipe[1]);
        }
        if (resp_pipe[0] != 4) {
            if (::dup2(resp_pipe[0], 4) != 4) _exit(97);
            ::close(resp_pipe[0]);
        }
        if (exec_fd == 3 || exec_fd == 4) {
            int moved = ::fcntl(exec_fd, F_DUPFD_CLOEXEC, 5);
            if (moved < 0) _exit(98);
            ::close(exec_fd);
            exec_fd = moved;
        }

        long max_fd = ::sysconf(_SC_OPEN_MAX);
        if (max_fd < 0 || max_fd > 4096) max_fd = 1024;
        for (int fd = 5; fd < static_cast<int>(max_fd); ++fd) {
            if (fd != exec_fd) ::close(fd);
        }

        int jrc = setup_c0_namespace_and_pivot_root(cfg, jail_stage, host_uid, host_gid);
        if (jrc != 0) _exit(jrc);

        char arg0[] = "c0_isolated_learner_worker";
        char arg1[] = "3";
        char arg2[] = "4";
        char* child_argv[] = {arg0, arg1, arg2, nullptr};
        char* empty_env[] = {nullptr};
        ::syscall(SYS_execveat, exec_fd, "", child_argv, empty_env, AT_EMPTY_PATH);
        _exit(127);
    }

    ::close(req_pipe[1]);
    ::close(resp_pipe[0]);
    bool referee_ok = parent_referee_fn ? parent_referee_fn(req_pipe[0], resp_pipe[1]) : false;
    ::close(req_pipe[0]);
    ::close(resp_pipe[1]);

    int status = 0;
    ::waitpid(pid, &status, 0);
    fs::remove_all(jail_stage, ec);

    if (WIFEXITED(status)) {
        res.child_exit_code = WEXITSTATUS(status);
        res.passed = referee_ok && (res.child_exit_code == 0);
        res.detail = res.passed ? "fexecve_isolated_worker_and_authority_ipc=PASS"
                                : ("execve_jail_fail(ref_ok=" + std::to_string(referee_ok ? 1 : 0) +
                                   ",child_exit=" + std::to_string(res.child_exit_code) + ")");
    } else {
        res.detail = "jail worker terminated abnormally";
    }
    return res;
}

// Execute `child_fn(req_write_fd, resp_read_fd)` inside a Linux kernel user+mount namespace
// (`CLONE_NEWUSER | CLONE_NEWNS`) with `pivot_root` + `MNT_DETACH` + `MS_RDONLY` + `PR_SET_NO_NEW_PRIVS`,
// while the parent runs `parent_referee_loop(req_read_fd, resp_write_fd)` over pipes.
inline KernelJailOutcome run_in_c0_readonly_jail(
    const KernelJailConfig& cfg,
    const std::function<void(int, int)>& parent_referee_loop,
    const std::function<int(int, int)>& child_fn) {
    KernelJailOutcome res;

    int req_pipe[2]{-1, -1};
    int resp_pipe[2]{-1, -1};
    if (::pipe(req_pipe) != 0 || ::pipe(resp_pipe) != 0) {
        res.detail = "pipe() failed";
        return res;
    }

    const uid_t host_uid = ::getuid();
    const gid_t host_gid = ::getgid();
    const fs::path jail_stage = fs::temp_directory_path() / ("fn_c0_jail_" + std::to_string(::getpid()));
    std::error_code ec;
    fs::remove_all(jail_stage, ec);
    fs::create_directories(jail_stage, ec);

    pid_t pid = ::fork();
    if (pid < 0) {
        ::close(req_pipe[0]); ::close(req_pipe[1]);
        ::close(resp_pipe[0]); ::close(resp_pipe[1]);
        fs::remove_all(jail_stage, ec);
        res.detail = "fork() failed";
        return res;
    }

    if (pid == 0) {
        ::close(req_pipe[0]);
        ::close(resp_pipe[1]);
        const int keep_req_w = req_pipe[1];
        const int keep_resp_r = resp_pipe[0];

        long max_fd = ::sysconf(_SC_OPEN_MAX);
        if (max_fd < 0 || max_fd > 4096) max_fd = 1024;
        for (int fd = 3; fd < static_cast<int>(max_fd); ++fd) {
            if (fd != keep_req_w && fd != keep_resp_r) ::close(fd);
        }

        int jrc = setup_c0_namespace_and_pivot_root(cfg, jail_stage, host_uid, host_gid);
        if (jrc != 0) _exit(jrc);

        int rc = child_fn(keep_req_w, keep_resp_r);
        ::close(keep_req_w);
        ::close(keep_resp_r);
        _exit(rc);
    }

    // Parent referee process
    ::close(req_pipe[1]);
    ::close(resp_pipe[0]);
    if (parent_referee_loop) {
        parent_referee_loop(req_pipe[0], resp_pipe[1]);
    }
    ::close(req_pipe[0]);
    ::close(resp_pipe[1]);

    int status = 0;
    ::waitpid(pid, &status, 0);
    fs::remove_all(jail_stage, ec);

    if (WIFEXITED(status)) {
        res.child_exit_code = WEXITSTATUS(status);
        res.passed = (res.child_exit_code == 0);
        res.detail = res.passed ? "kernel_vfs_pivot_root_erofs_and_ipc=PASS"
                                : ("jail_child_exit=" + std::to_string(res.child_exit_code));
    } else {
        res.detail = "jail child terminated abnormally";
    }
    return res;
}

} // namespace fn_exp

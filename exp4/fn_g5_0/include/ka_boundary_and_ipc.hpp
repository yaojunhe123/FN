#pragma once

#include "dsl_meta_vm.hpp"

#include <array>
#include <cerrno>
#include <cstdio>
#include <cstring>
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

namespace fn_exp4 {

namespace fs = std::filesystem;

enum class KAStageMode : uint8_t {
    TaskSolveReadWriteOnlyK   = 0, // Single task: H forbidden (ENOENT), K RO/append
    WindowPhiMetaEvolution    = 1, // Window end: H_syn RO mounted, no task env mounted (ENOENT)
    SealedRetrospectiveEval   = 2, // Final 150 eval: H physically unmounted (ENOENT), K & A RO frozen
};

// Explicit little-endian 40-byte IPC wire summary (zero struct padding/alignment dependency):
//   [0..3]   uint32_t status_flags (bit0 = valid, bit1 = false_kill_free, bit2 = timeout)
//   [4..7]   uint32_t false_kill_count
//   [8..15]  uint64_t sum_d_b_before
//   [16..23] uint64_t sum_d_b_after
//   [24..31] uint64_t replay_ticks_charged
//   [32..39] uint64_t replay_cpu_ns_charged
struct ReplaySummaryWire40 {
    uint32_t status_flags{0};
    uint32_t false_kill_count{0};
    uint64_t sum_d_b_before{0};
    uint64_t sum_d_b_after{0};
    uint64_t replay_ticks_charged{0};
    uint64_t replay_cpu_ns_charged{0};

    static void put_u32_le(uint8_t* p, uint32_t v) noexcept {
        for (int i = 0; i < 4; ++i) p[i] = static_cast<uint8_t>((v >> (8 * i)) & 0xffu);
    }
    static uint32_t get_u32_le(const uint8_t* p) noexcept {
        uint32_t v = 0;
        for (int i = 0; i < 4; ++i) v |= static_cast<uint32_t>(p[i]) << (8 * i);
        return v;
    }
    static void put_u64_le(uint8_t* p, uint64_t v) noexcept {
        for (int i = 0; i < 8; ++i) p[i] = static_cast<uint8_t>((v >> (8 * i)) & 0xffu);
    }
    static uint64_t get_u64_le(const uint8_t* p) noexcept {
        uint64_t v = 0;
        for (int i = 0; i < 8; ++i) v |= static_cast<uint64_t>(p[i]) << (8 * i);
        return v;
    }

    std::array<uint8_t, 40> encode() const noexcept {
        std::array<uint8_t, 40> buf{};
        put_u32_le(buf.data() + 0, status_flags);
        put_u32_le(buf.data() + 4, false_kill_count);
        put_u64_le(buf.data() + 8, sum_d_b_before);
        put_u64_le(buf.data() + 16, sum_d_b_after);
        put_u64_le(buf.data() + 24, replay_ticks_charged);
        put_u64_le(buf.data() + 32, replay_cpu_ns_charged);
        return buf;
    }

    static ReplaySummaryWire40 decode(const uint8_t* buf) noexcept {
        ReplaySummaryWire40 s;
        s.status_flags = get_u32_le(buf + 0);
        s.false_kill_count = get_u32_le(buf + 4);
        s.sum_d_b_before = get_u64_le(buf + 8);
        s.sum_d_b_after = get_u64_le(buf + 16);
        s.replay_ticks_charged = get_u64_le(buf + 24);
        s.replay_cpu_ns_charged = get_u64_le(buf + 32);
        return s;
    }
};

enum class IpcMsgKind : uint8_t {
    WorkerAuditReq            = 1,
    WorkerAuditResp           = 2,
    WindowCounterfactualReq   = 3,
    WindowCounterfactualResp  = 4,
    QueryEnvReq               = 5,
    QueryEnvResp              = 6,
    Finish                    = 7,
};

inline bool ipc_write_all(int fd, const void* data, size_t len) noexcept {
    const uint8_t* p = static_cast<const uint8_t*>(data);
    size_t off = 0;
    while (off < len) {
        ssize_t n = ::write(fd, p + off, len - off);
        if (n <= 0) {
            if (n < 0 && errno == EINTR) continue;
            return false;
        }
        off += static_cast<size_t>(n);
    }
    return true;
}

inline bool ipc_read_all(int fd, void* data, size_t len) noexcept {
    uint8_t* p = static_cast<uint8_t*>(data);
    size_t off = 0;
    while (off < len) {
        ssize_t n = ::read(fd, p + off, len - off);
        if (n <= 0) {
            if (n < 0 && errno == EINTR) continue;
            return false;
        }
        off += static_cast<size_t>(n);
    }
    return true;
}

inline bool ipc_send_msg(int fd, IpcMsgKind kind, const std::vector<uint8_t>& payload) noexcept {
    uint8_t hdr[5]{};
    hdr[0] = static_cast<uint8_t>(kind);
    ReplaySummaryWire40::put_u32_le(hdr + 1, static_cast<uint32_t>(payload.size()));
    if (!ipc_write_all(fd, hdr, 5)) return false;
    if (!payload.empty() && !ipc_write_all(fd, payload.data(), payload.size())) return false;
    return true;
}

inline bool ipc_recv_msg(int fd, IpcMsgKind& kind, std::vector<uint8_t>& payload) {
    uint8_t hdr[5]{};
    if (!ipc_read_all(fd, hdr, 5)) return false;
    kind = static_cast<IpcMsgKind>(hdr[0]);
    uint32_t sz = ReplaySummaryWire40::get_u32_le(hdr + 1);
    if (sz > 16u * 1024u * 1024u) return false;
    payload.resize(sz);
    if (sz > 0 && !ipc_read_all(fd, payload.data(), sz)) return false;
    return true;
}

// Binary serialization of ProgObj for cross-address-space IPC (zero host pointers!)
inline std::vector<uint8_t> serialize_progobj_wire(const ProgObj& p) {
    std::vector<uint8_t> buf;
    auto push_u8 = [&](uint8_t v) { buf.push_back(v); };
    auto push_u32 = [&](uint32_t v) {
        uint8_t b[4]; ReplaySummaryWire40::put_u32_le(b, v); buf.insert(buf.end(), b, b + 4);
    };
    auto push_u64 = [&](uint64_t v) {
        uint8_t b[8]; ReplaySummaryWire40::put_u64_le(b, v); buf.insert(buf.end(), b, b + 8);
    };
    push_u8(static_cast<uint8_t>(p.header.prog_kind));
    push_u32(p.header.in_port_mask);
    push_u8(static_cast<uint8_t>(p.header.out_port_kind));
    push_u8(p.header.param_argc);
    push_u8(p.header.return_arity);
    push_u8(static_cast<uint8_t>(p.header.dsl_tier));
    push_u8(static_cast<uint8_t>(p.header.default_carrier));
    push_u64(p.header.default_modulus);
    push_u32(static_cast<uint32_t>(p.header.root_idx));
    push_u32(static_cast<uint32_t>(p.nodes.size()));
    for (const auto& n : p.nodes) {
        push_u8(n.op);
        push_u8(n.subop);
        push_u8(static_cast<uint8_t>(n.carrier));
        push_u8(static_cast<uint8_t>(n.bound_slot));
        push_u64(n.modulus);
        push_u64(static_cast<uint64_t>(n.imm_i64));
        for (int32_t c : n.ch) push_u32(static_cast<uint32_t>(c));
    }
    return buf;
}

inline bool deserialize_progobj_wire(const std::vector<uint8_t>& buf, ProgObj& p) {
    size_t off = 0;
    auto need = [&](size_t k) { return off + k <= buf.size(); };
    auto read_u8 = [&](uint8_t& v) { if (!need(1)) return false; v = buf[off++]; return true; };
    auto read_u32 = [&](uint32_t& v) {
        if (!need(4)) return false;
        v = ReplaySummaryWire40::get_u32_le(buf.data() + off); off += 4; return true;
    };
    auto read_u64 = [&](uint64_t& v) {
        if (!need(8)) return false;
        v = ReplaySummaryWire40::get_u64_le(buf.data() + off); off += 8; return true;
    };
    uint8_t pk = 0, opk = 0, dt = 0, dc = 0;
    uint32_t ridx_u = 0, ncnt = 0;
    if (!read_u8(pk) || !read_u32(p.header.in_port_mask) || !read_u8(opk) ||
        !read_u8(p.header.param_argc) || !read_u8(p.header.return_arity) ||
        !read_u8(dt) || !read_u8(dc) || !read_u64(p.header.default_modulus) ||
        !read_u32(ridx_u) || !read_u32(ncnt)) return false;
    p.header.prog_kind = static_cast<ProgKind>(pk);
    p.header.out_port_kind = static_cast<OutPortKind>(opk);
    p.header.dsl_tier = static_cast<fn_shared::DslTier>(dt);
    p.header.default_carrier = static_cast<fn_shared::CarrierTag>(dc);
    p.header.root_idx = static_cast<int32_t>(ridx_u);
    if (ncnt > 256u) return false;
    p.nodes.clear();
    p.nodes.reserve(ncnt);
    for (uint32_t i = 0; i < ncnt; ++i) {
        MetaNode n;
        uint8_t cu = 0, bsu = 0;
        uint64_t immu = 0;
        if (!read_u8(n.op) || !read_u8(n.subop) || !read_u8(cu) || !read_u8(bsu) ||
            !read_u64(n.modulus) || !read_u64(immu)) return false;
        n.carrier = static_cast<fn_shared::CarrierTag>(cu);
        n.bound_slot = static_cast<int8_t>(bsu);
        n.imm_i64 = static_cast<int64_t>(immu);
        for (int c = 0; c < 4; ++c) {
            uint32_t cu32 = 0;
            if (!read_u32(cu32)) return false;
            n.ch[static_cast<size_t>(c)] = static_cast<int32_t>(cu32);
        }
        p.nodes.push_back(n);
    }
    p.header.node_count = static_cast<uint32_t>(p.nodes.size());
    return off == buf.size();
}

struct Exp4JailConfig {
    KAStageMode mode{KAStageMode::WindowPhiMetaEvolution};
    std::string k_payload{"{\"organs\":[]}\n"};
    std::string a_payload{"{\"learner_organs\":[]}\n"};
    std::string h_syn_payload{};      // Mounted ONLY in WindowPhiMetaEvolution
    std::string current_obs_payload{}; // Mounted ONLY in TaskSolve / SealedEval
};

struct Exp4JailOutcome {
    bool passed{false};
    int child_exit_code{-1};
    std::string detail{};
};

inline int enter_exp4_c0_namespace_and_pivot_root(
    const Exp4JailConfig& cfg,
    const fs::path& jail_stage,
    uid_t host_uid,
    gid_t host_gid) {
    if (::unshare(CLONE_NEWUSER | CLONE_NEWNS) != 0) return 101;
    int sfd = ::open("/proc/self/setgroups", O_WRONLY);
    if (sfd >= 0) { if (::write(sfd, "deny", 4) < 0) {} ::close(sfd); }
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
    const fs::path j_k = jail_stage / "k_space";
    const fs::path j_a = jail_stage / "a_space";
    const fs::path j_old = jail_stage / ".old_root";
    fs::create_directories(j_k, ec);
    fs::create_directories(j_a, ec);
    fs::create_directories(j_old, ec);

    { std::ofstream f(j_k / "k_state.json", std::ios::binary); f << cfg.k_payload; }
    { std::ofstream f(j_a / "a_state.json", std::ios::binary); f << cfg.a_payload; }

    auto bind_ro = [&](const fs::path& dir) -> int {
        if (::mount(dir.c_str(), dir.c_str(), nullptr, MS_BIND | MS_REC, nullptr) != 0) return 110;
        if (::mount(nullptr, dir.c_str(), nullptr, MS_BIND | MS_REMOUNT | MS_RDONLY | MS_NOSUID | MS_NODEV | MS_NOEXEC, nullptr) != 0) return 111;
        return 0;
    };
    if (int rc = bind_ro(j_k)) return rc;
    if (int rc = bind_ro(j_a)) return rc;

    // Physically mount ONLY authorized directories per K-A-H stage matrix:
    // SealedEval & TaskSolve NEVER see /h_syn! WindowPhi NEVER sees /task_env!
    if (cfg.mode == KAStageMode::WindowPhiMetaEvolution) {
        const fs::path j_hsyn = jail_stage / "h_syn";
        fs::create_directories(j_hsyn, ec);
        { std::ofstream f(j_hsyn / "syn_traces.json", std::ios::binary); f << cfg.h_syn_payload; }
        if (int rc = bind_ro(j_hsyn)) return rc;
    } else {
        const fs::path j_obs = jail_stage / "task_obs";
        fs::create_directories(j_obs, ec);
        { std::ofstream f(j_obs / "obs.json", std::ios::binary); f << cfg.current_obs_payload; }
        if (int rc = bind_ro(j_obs)) return rc;
    }

    if (::chdir(jail_stage.c_str()) != 0) return 114;
    if (::syscall(SYS_pivot_root, ".", ".old_root") != 0) return 115;
    if (::chdir("/") != 0) return 116;
    if (::umount2("/.old_root", MNT_DETACH) != 0) return 117;
    ::rmdir("/.old_root");
    ::mount(nullptr, "/", nullptr, MS_REMOUNT | MS_RDONLY | MS_NOSUID | MS_NODEV | MS_NOEXEC, nullptr);
    ::prctl(PR_SET_NO_NEW_PRIVS, 1, 0, 0, 0);
    return 0;
}

// Launch SEPARATE standalone ELF worker (`c0_meta_learner_worker`) in isolated address space +
// sealed memfd + FD 3/4 IPC + all FD >= 5 closed + user/mount namespace + pivot_root RO jail.
inline Exp4JailOutcome run_exp4_isolated_worker_in_c0_jail(
    const Exp4JailConfig& cfg,
    const fs::path& worker_elf_path,
    const std::string& worker_action_arg,
    const std::function<bool(int /*req_read_fd*/, int /*resp_write_fd*/)>& referee_fn) {
    Exp4JailOutcome res;
    if (!fs::exists(worker_elf_path)) {
        res.detail = "Missing worker ELF: " + worker_elf_path.string();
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
    const fs::path jail_stage = fs::temp_directory_path() / ("fn_exp4_c0_" + std::to_string(::getpid()));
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
        int exec_fd = ::memfd_create("c0_meta_worker", MFD_CLOEXEC | MFD_ALLOW_SEALING);
        if (exec_fd < 0) { ::close(src_fd); _exit(95); }
        char buf[65536];
        ssize_t nr = 0;
        while ((nr = ::read(src_fd, buf, sizeof(buf))) > 0) {
            ssize_t off = 0;
            while (off < nr) {
                ssize_t nw = ::write(exec_fd, buf + off, static_cast<size_t>(nr - off));
                if (nw <= 0) { ::close(src_fd); ::close(exec_fd); _exit(95); }
                off += nw;
            }
        }
        ::close(src_fd);
        if (nr < 0) { ::close(exec_fd); _exit(95); }
        (void)::fchmod(exec_fd, 0555);
        (void)::fcntl(exec_fd, F_ADD_SEALS, F_SEAL_SEAL | F_SEAL_SHRINK | F_SEAL_GROW | F_SEAL_WRITE);

        if (req_pipe[1] != 3) { if (::dup2(req_pipe[1], 3) != 3) _exit(96); ::close(req_pipe[1]); }
        if (resp_pipe[0] != 4) { if (::dup2(resp_pipe[0], 4) != 4) _exit(97); ::close(resp_pipe[0]); }
        if (exec_fd == 3 || exec_fd == 4) {
            int mv = ::fcntl(exec_fd, F_DUPFD_CLOEXEC, 5);
            if (mv < 0) _exit(98);
            ::close(exec_fd);
            exec_fd = mv;
        }
        long max_fd = ::sysconf(_SC_OPEN_MAX);
        if (max_fd < 0 || max_fd > 4096) max_fd = 1024;
        for (int fd = 5; fd < static_cast<int>(max_fd); ++fd) {
            if (fd != exec_fd) ::close(fd);
        }

        int jrc = enter_exp4_c0_namespace_and_pivot_root(cfg, jail_stage, host_uid, host_gid);
        if (jrc != 0) _exit(jrc);

        std::string mode_s = std::to_string(static_cast<int>(cfg.mode));
        std::string act_s = worker_action_arg;
        char arg0[] = "c0_meta_learner_worker";
        char arg1[] = "3";
        char arg2[] = "4";
        char* argv[] = {arg0, arg1, arg2, mode_s.data(), act_s.data(), nullptr};
        char* empty_env[] = {nullptr};
        ::syscall(SYS_execveat, exec_fd, "", argv, empty_env, AT_EMPTY_PATH);
        _exit(127);
    }

    ::close(req_pipe[1]);
    ::close(resp_pipe[0]);
    bool ref_ok = referee_fn ? referee_fn(req_pipe[0], resp_pipe[1]) : false;
    ::close(req_pipe[0]);
    ::close(resp_pipe[1]);

    int st = 0;
    ::waitpid(pid, &st, 0);
    fs::remove_all(jail_stage, ec);

    if (WIFEXITED(st)) {
        res.child_exit_code = WEXITSTATUS(st);
        res.passed = ref_ok && (res.child_exit_code == 0);
        res.detail = res.passed ? "isolated_worker_c0_address_space=PASS"
                                : ("isolated_worker_fail(ref_ok=" + std::to_string(ref_ok ? 1 : 0) +
                                   ",child_exit=" + std::to_string(res.child_exit_code) + ")");
    } else {
        res.detail = "worker terminated by signal";
    }
    return res;
}

} // namespace fn_exp4

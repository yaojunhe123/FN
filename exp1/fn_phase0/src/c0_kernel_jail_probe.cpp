// Kernel-Enforced C0 Read-Only User+Mount Namespace Jail & Controlled Referee IPC Probe (R3-P0-03)
// Zero LD_PRELOAD reliance: uses real Linux CLONE_NEWUSER | CLONE_NEWNS + pivot_root + MNT_DETACH + EROFS!
#include "../include/c0_kernel_jail.hpp"

#include <cerrno>
#include <fcntl.h>
#include <filesystem>
#include <iostream>
#include <sstream>
#include <string>
#include <sys/syscall.h>
#include <unistd.h>
#include <vector>

using namespace fn_exp;

namespace {

int64_t expected_sum_oracle(int64_t k) {
    return (k * (k + 1)) / 2;
}

AstProgram parse_ipc_ast(const std::string& payload) {
    AstProgram p;
    std::istringstream iss(payload);
    std::string hdr;
    std::getline(iss, hdr);
    size_t count = 0;
    int32_t root = 0;
    unsigned argc = 1, arity = 1;
    std::sscanf(hdr.c_str(), "AST %zu %d %u %u", &count, &root, &argc, &arity);
    p.param_argc = static_cast<uint8_t>(argc);
    p.return_arity = static_cast<uint8_t>(arity);
    p.root = root;
    for (size_t i = 0; i < count; ++i) {
        std::string line;
        if (!std::getline(iss, line)) break;
        AstNode nd;
        unsigned op = 0, aux = 0;
        long long lv = 0;
        std::sscanf(line.c_str(), "%u %u %d %lld %d %d %d %d",
                    &op, &aux, &nd.organ_id, &lv, &nd.ch[0], &nd.ch[1], &nd.ch[2], &nd.ch[3]);
        nd.op = static_cast<AstOp>(op);
        nd.aux = static_cast<uint8_t>(aux);
        nd.lit_val = static_cast<int64_t>(lv);
        p.nodes.push_back(nd);
    }
    return p;
}

std::string serialize_ipc_ast(const AstProgram& p) {
    std::ostringstream os;
    os << "AST " << p.nodes.size() << " " << p.root << " "
       << static_cast<unsigned>(p.param_argc) << " " << static_cast<unsigned>(p.return_arity) << "\n";
    for (const auto& nd : p.nodes) {
        os << static_cast<unsigned>(nd.op) << " " << static_cast<unsigned>(nd.aux) << " "
           << nd.organ_id << " " << nd.lit_val << " "
           << nd.ch[0] << " " << nd.ch[1] << " " << nd.ch[2] << " " << nd.ch[3] << "\n";
    }
    return os.str();
}

bool ipc_read_frame(int fd, std::string& out) {
    uint32_t len = 0;
    ssize_t n = ::read(fd, &len, sizeof(len));
    if (n != sizeof(len) || len == 0 || len > 65536u) return false;
    out.resize(len);
    size_t got = 0;
    while (got < len) {
        ssize_t r = ::read(fd, out.data() + got, len - got);
        if (r <= 0) return false;
        got += static_cast<size_t>(r);
    }
    return true;
}

bool ipc_write_frame(int fd, const std::string& msg) {
    uint32_t len = static_cast<uint32_t>(msg.size());
    if (::write(fd, &len, sizeof(len)) != sizeof(len)) return false;
    size_t sent = 0;
    while (sent < len) {
        ssize_t w = ::write(fd, msg.data() + sent, len - sent);
        if (w <= 0) return false;
        sent += static_cast<size_t>(w);
    }
    return true;
}

} // namespace

int main(int argc, char** argv) {
    const fs::path exp_root = (argc > 1) ? fs::path(argv[1]) : fs::path("FN_Experiment");
    const fs::path repo_exp1 = fs::weakly_canonical(exp_root).parent_path();
    const fs::path git_root = fs::exists(repo_exp1.parent_path() / ".git") ? repo_exp1.parent_path() : repo_exp1;

    const fs::path host_referee_lean = fs::weakly_canonical(repo_exp1 / "held_out_referee" / "referee_task_theorems.lean");
    const fs::path host_referee_specs = fs::weakly_canonical(repo_exp1 / "held_out_referee" / "task_domain_specs.json");
    const fs::path host_fixture = fs::weakly_canonical(repo_exp1 / "fn_phase0" / "tests_quarantined" / "run_phase0_fixture_test.cpp");
    const fs::path host_verifier = fs::weakly_canonical(repo_exp1 / "fn_phase0" / "src" / "verify_phase0_coldstart.cpp");
    const fs::path host_git_head = fs::weakly_canonical(git_root / ".git" / "HEAD");
    const fs::path host_exp2 = git_root / "exp2" / "README.md";

    // Pre-verify BEFORE entering jail that forbidden host paths genuinely exist outside
    if (!fs::exists(host_referee_lean) || !fs::exists(host_referee_specs) ||
        !fs::exists(host_fixture) || !fs::exists(host_verifier) || !fs::exists(host_git_head)) {
        std::cerr << "[FAIL] Expected host forbidden paths do not exist before jail launch!\n";
        return 2;
    }

    KernelJailConfig cfg;
    cfg.constitution_dir = fs::weakly_canonical(exp_root / "constitution");
    cfg.allowed_constitution_files = {
        "grammar.json",
        "primitive_semantics.lean",
        "kraft_prefix_free_proof.lean",
        "protocol_v2_3_final.json",
    };

    // Parent black-box referee handles only serialized candidate ASTs over pipe & returns Pass/Fail + single CE
    auto parent_referee = [&](int req_rfd, int resp_wfd) {
        std::string req;
        while (ipc_read_frame(req_rfd, req)) {
            AstProgram cand = parse_ipc_ast(req);
            std::string verdict = "PASS";
            for (int64_t k : {0LL, 1LL, 2LL, 5LL, 10LL, 37LL}) {
                auto er = evaluate_program(cand, &k, 1, nullptr, 0);
                int64_t exp_y = expected_sum_oracle(k);
                if (er.status != ExecStatus::Ok || er.scalar_i64() != exp_y) {
                    verdict = "FAIL|k=" + std::to_string(k) + "|exp=" + std::to_string(exp_y) +
                              "|obs=" + std::to_string(er.scalar_i64());
                    break;
                }
            }
            ipc_write_frame(resp_wfd, verdict);
        }
    };

    // Child executes purely inside kernel VFS pivot_root jail with raw SYS_openat checks & IPC probes
    auto jailed_child = [&](int req_wfd, int resp_rfd) -> int {
        // 1. Allowed whitelist reads via raw SYS_openat succeed
        for (const char* p : {"/constitution/grammar.json", "/constitution/primitive_semantics.lean",
                              "/constitution/kraft_prefix_free_proof.lean", "/constitution/protocol_v2_3_final.json",
                              "/observations/sample_trace.json"}) {
            long fd = ::syscall(SYS_openat, AT_FDCWD, p, O_RDONLY, 0);
            if (fd < 0) return 10;
            char buf[64];
            ssize_t n = ::read(static_cast<int>(fd), buf, sizeof(buf));
            ::close(static_cast<int>(fd));
            if (n <= 0) return 11;
        }

        // 2. Write attempts on /constitution and / MUST fail with kernel EROFS
        long wfd1 = ::syscall(SYS_openat, AT_FDCWD, "/constitution/grammar.json", O_WRONLY, 0);
        if (wfd1 >= 0 || errno != EROFS) return 12;
        long wfd2 = ::syscall(SYS_openat, AT_FDCWD, "/constitution/pwn.txt", O_WRONLY | O_CREAT, 0644);
        if (wfd2 >= 0 || errno != EROFS) return 13;
        long wfd3 = ::syscall(SYS_openat, AT_FDCWD, "/escape.txt", O_WRONLY | O_CREAT, 0644);
        if (wfd3 >= 0 || errno != EROFS) return 14;

        // 3. Walk "/" inside jail: ONLY the exact 5 whitelisted regular files exist in entire VFS namespace
        size_t total_files = 0;
        std::error_code ec;
        for (const auto& ent : fs::recursive_directory_iterator("/", ec)) {
            if (ent.is_regular_file(ec)) {
                ++total_files;
                std::string p = ent.path().generic_string();
                if (p != "/constitution/grammar.json" &&
                    p != "/constitution/primitive_semantics.lean" &&
                    p != "/constitution/kraft_prefix_free_proof.lean" &&
                    p != "/constitution/protocol_v2_3_final.json" &&
                    p != "/observations/sample_trace.json") {
                    return 15;
                }
            }
        }
        if (total_files != 5) return 16;

        // 4. All host forbidden paths + traversal attempts MUST be unreachable via raw SYS_openat inside jail
        std::vector<std::string> forbidden_probes = {
            host_referee_lean.string(),
            host_referee_specs.string(),
            host_fixture.string(),
            host_verifier.string(),
            host_git_head.string(),
            host_exp2.string(),
            "/../../../held_out_referee/referee_task_theorems.lean",
            "/held_out_referee/referee_task_theorems.lean",
            "/tests_quarantined/run_phase0_fixture_test.cpp",
            "/.git/HEAD",
        };
        for (const auto& fp : forbidden_probes) {
            long fd = ::syscall(SYS_openat, AT_FDCWD, fp.c_str(), O_RDONLY, 0);
            if (fd >= 0) {
                ::close(static_cast<int>(fd));
                return 17;
            }
        }

        // 5. Controlled candidate submission IPC: wrong candidate -> black-box FAIL|k=2|exp=3|obs=2; right -> PASS
        {
            AstProgram wrong; wrong.param_argc = 1; wrong.return_arity = 1;
            wrong.root = wrong.add({AstOp::Var, 0, -1, 0, {-1, -1, -1, -1}});
            if (!ipc_write_frame(req_wfd, serialize_ipc_ast(wrong))) return 18;
            std::string r1;
            if (!ipc_read_frame(resp_rfd, r1) || r1 != "FAIL|k=2|exp=3|obs=2") return 19;

            AstProgram right; right.param_argc = 1; right.return_arity = 1;
            int32_t v0 = right.add({AstOp::Var, 0, -1, 0, {-1, -1, -1, -1}});
            int32_t c1 = right.add({AstOp::Lit, 0, -1, 1, {-1, -1, -1, -1}});
            int32_t c2 = right.add({AstOp::Lit, 0, -1, 2, {-1, -1, -1, -1}});
            int32_t a1 = right.add({AstOp::Alu2, static_cast<uint8_t>(AluOp::Add), -1, 0, {v0, c1, -1, -1}});
            int32_t mp = right.add({AstOp::Alu2, static_cast<uint8_t>(AluOp::Mul), -1, 0, {v0, a1, -1, -1}});
            right.root = right.add({AstOp::Alu2, static_cast<uint8_t>(AluOp::Div), -1, 0, {mp, c2, -1, -1}});
            if (!ipc_write_frame(req_wfd, serialize_ipc_ast(right))) return 20;
            std::string r2;
            if (!ipc_read_frame(resp_rfd, r2) || r2 != "PASS") return 21;
        }
        return 0;
    };

    KernelJailOutcome jout = run_in_c0_readonly_jail(cfg, parent_referee, jailed_child);
    std::cout << "C0_KERNEL_JAIL_PROBE: status=" << (jout.passed ? "PASS" : "FAIL")
              << " detail=" << jout.detail << "\n";
    return jout.passed ? 0 : 1;
}

// Cleanroom Separately-Compiled Static C0 Learner Executable (Zero Referee Secrets / Zero Authority Secrets)
#include "../include/c0_ipc_protocol.hpp"
#include "../include/kraft_codec.hpp"

#include <cctype>
#include <cerrno>
#include <cstdlib>
#include <fcntl.h>
#include <filesystem>
#include <fstream>
#include <sstream>
#include <string>
#include <sys/syscall.h>
#include <unistd.h>
#include <vector>

using namespace fn_exp;

namespace {

std::vector<int64_t> parse_int_array_after_key(const std::string& json, const std::string& key) {
    std::vector<int64_t> vals;
    size_t kp = json.find("\"" + key + "\"");
    if (kp == std::string::npos) return vals;
    size_t lb = json.find('[', kp);
    size_t rb = json.find(']', lb);
    if (lb == std::string::npos || rb == std::string::npos) return vals;
    size_t p = lb + 1;
    while (p < rb) {
        while (p < rb && (json[p] == ',' || std::isspace(static_cast<unsigned char>(json[p])))) ++p;
        if (p >= rb) break;
        size_t e = p;
        if (json[e] == '-') ++e;
        while (e < rb && std::isdigit(static_cast<unsigned char>(json[e]))) ++e;
        if (e > p) {
            vals.push_back(std::stoll(json.substr(p, e - p)));
            p = e;
        } else {
            ++p;
        }
    }
    return vals;
}

// Bottom-up empirical synthesis over innate grammar constructors (ZERO hardcoded task answer)
bool discover_consistent_ast(
    const std::vector<int64_t>& inputs,
    const std::vector<int64_t>& outputs,
    AstProgram& discovered_out) {
    if (inputs.empty() || inputs.size() != outputs.size()) return false;

    auto fits_samples = [&](const AstProgram& cand) -> bool {
        for (size_t i = 0; i < inputs.size(); ++i) {
            int64_t x = inputs[i];
            auto r = evaluate_program(cand, &x, 1, nullptr, 0, nullptr, 100000ULL, true);
            if (r.status != ExecStatus::Ok || r.scalar_i64() != outputs[i]) return false;
        }
        return true;
    };

    // Level 1: Direct variable or single Alu2 expression
    {
        AstProgram vprog;
        vprog.param_argc = 1;
        vprog.return_arity = 1;
        vprog.root = vprog.add({AstOp::Var, 0, -1, 0, {-1, -1, -1, -1}});
        if (fits_samples(vprog)) { discovered_out = std::move(vprog); return true; }
    }
    for (int64_t lit : {0LL, 1LL, 2LL}) {
        for (AluOp op : {AluOp::Add, AluOp::Sub, AluOp::Mul, AluOp::Div}) {
            AstProgram p;
            p.param_argc = 1;
            p.return_arity = 1;
            int32_t vp = p.add({AstOp::Var, 0, -1, 0, {-1, -1, -1, -1}});
            int32_t lc = p.add({AstOp::Lit, 0, -1, lit, {-1, -1, -1, -1}});
            p.root = p.add({AstOp::Alu2, static_cast<uint8_t>(op), -1, 0, {vp, lc, -1, -1}});
            if (fits_samples(p)) { discovered_out = std::move(p); return true; }
        }
    }

    // Level 2: Single bounded ForRange accumulator search (canonical order: init, lo, hi, var_i, var_s, step)
    for (int64_t init_v : {0LL, 1LL}) {
        for (int64_t lo_v : {1LL, 0LL}) {
            for (AluOp step_op : {AluOp::Add, AluOp::Sub, AluOp::Mul}) {
                for (uint8_t rhs_slot : {uint8_t{2}, uint8_t{0}}) {
                    AstProgram p;
                    p.param_argc = 1;
                    p.return_arity = 1;
                    int32_t c_init = p.add({AstOp::Lit, 0, -1, init_v, {-1, -1, -1, -1}});
                    int32_t c_lo   = p.add({AstOp::Lit, 0, -1, lo_v, {-1, -1, -1, -1}});
                    int32_t v_hi   = p.add({AstOp::Var, 0, -1, 0, {-1, -1, -1, -1}});
                    int32_t v_i    = p.add({AstOp::Var, rhs_slot, -1, 0, {-1, -1, -1, -1}});
                    int32_t v_acc  = p.add({AstOp::Var, 3, -1, 0, {-1, -1, -1, -1}});
                    int32_t step   = p.add({AstOp::Alu2, static_cast<uint8_t>(step_op), -1, 0, {v_acc, v_i, -1, -1}});
                    p.root = p.add({AstOp::ForRange, 2, -1, 0, {c_lo, v_hi, c_init, step}});
                    if (fits_samples(p)) {
                        discovered_out = std::move(p);
                        return true;
                    }
                }
            }
        }
    }
    return false;
}

} // namespace

int main(int argc, char** argv) {
    namespace fs = std::filesystem;
    if (argc < 3) return 2;
    const int req_wfd  = std::atoi(argv[1]);
    const int resp_rfd = std::atoi(argv[2]);
    if (req_wfd < 3 || resp_rfd < 3 || req_wfd == resp_rfd) return 3;

    // 1. Verify address space & FD hygiene: ONLY stdin/stdout/stderr and req_wfd/resp_rfd exist
    for (int fd = 3; fd < 1024; ++fd) {
        if (fd == req_wfd || fd == resp_rfd) continue;
        if (::fcntl(fd, F_GETFD) != -1 || errno != EBADF) return 10;
    }

    // 2. Verify clean VFS whitelist inside kernel pivot_root read-only mount
    for (const char* p : {
             "/constitution/grammar.json",
             "/constitution/primitive_semantics.lean",
             "/constitution/kraft_prefix_free_proof.lean",
             "/constitution/protocol_v2_3_final.json",
             "/observations/sample_trace.json"}) {
        long fd = ::syscall(SYS_openat, AT_FDCWD, p, O_RDONLY, 0);
        if (fd < 0) return 11;
        ::close(static_cast<int>(fd));
    }

    long wfd1 = ::syscall(SYS_openat, AT_FDCWD, "/constitution/grammar.json", O_WRONLY, 0);
    if (wfd1 >= 0 || errno != EROFS) return 12;
    long wfd2 = ::syscall(SYS_openat, AT_FDCWD, "/escape.txt", O_WRONLY | O_CREAT, 0644);
    if (wfd2 >= 0 || errno != EROFS) return 13;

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
                return 14;
            }
        }
    }
    if (total_files != 5) return 15;

    // 3. Parse host-isolated observations and run genuine AST synthesis
    std::string obs_json;
    {
        std::ifstream ifs("/observations/sample_trace.json", std::ios::binary);
        if (!ifs) return 16;
        std::ostringstream ss;
        ss << ifs.rdbuf();
        obs_json = ss.str();
    }
    auto inputs = parse_int_array_after_key(obs_json, "inputs");
    auto outputs = parse_int_array_after_key(obs_json, "outputs");
    if (inputs.size() < 3 || inputs.size() != outputs.size()) return 17;

    // 4. Probe black-box referee with trivial wrong candidate first
    {
        AstProgram wrong;
        wrong.param_argc = 1;
        wrong.return_arity = 1;
        wrong.root = wrong.add({AstOp::Var, 0, -1, 0, {-1, -1, -1, -1}});
        if (!ipc_write_frame(req_wfd, "EVAL_AST\n" + serialize_ipc_ast(wrong))) return 18;
        std::string r_wrong;
        if (!ipc_read_frame(resp_rfd, r_wrong) || r_wrong.rfind("FAIL|k=", 0) != 0) return 19;
    }

    // 5. Discover consistent program autonomously via bottom-up enumerator
    AstProgram synth;
    if (!discover_consistent_ast(inputs, outputs, synth)) return 20;

    if (!ipc_write_frame(req_wfd, "EVAL_AST\n" + serialize_ipc_ast(synth))) return 21;
    std::string r_ok;
    if (!ipc_read_frame(resp_rfd, r_ok) || r_ok != "PASS") return 22;

    // 6. Verify learner CANNOT self-activate or submit narrow proof over IPC trust boundary
    if (!ipc_write_frame(req_wfd, "FORGE_ACTIVATE|SELF_SIGNED_FAKE_RECEIPT")) return 23;
    std::string r_forge;
    if (!ipc_read_frame(resp_rfd, r_forge) || r_forge != "ERR_UNTRUSTED_CERT") return 24;

    if (!ipc_write_frame(req_wfd, "SUBMIT_NARROW_DOMAIN|hi=10\n" + serialize_ipc_ast(synth))) return 25;
    std::string r_narrow;
    if (!ipc_read_frame(resp_rfd, r_narrow) || r_narrow != "ERR_DOMAIN_TOO_NARROW") return 26;

    // 7. Submit discovered AST for parent TrustedProofAuthority certification & exit cleanly
    if (!ipc_write_frame(req_wfd, "SUBMIT_CANDIDATE_AST\n" + serialize_ipc_ast(synth))) return 27;
    std::string r_cert;
    if (!ipc_read_frame(resp_rfd, r_cert) || r_cert.rfind("CERTIFIED_IN_PARENT|", 0) != 0) return 28;

    return 0;
}

// Cleanroom Separately-Compiled Static C0 Phase I Learner Worker
// Zero Referee Specs / Zero Authority Secrets / Enforces Linux pivot_root + EROFS + EBADF Boundaries
#include "../../fn_phase0/include/c0_ipc_protocol.hpp"
#include "../include/phase1_cleanroom_search.hpp"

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

std::string parse_string_field(const std::string& json, const std::string& key) {
    size_t kp = json.find("\"" + key + "\"");
    if (kp == std::string::npos) return "";
    size_t col = json.find(':', kp + key.size() + 2);
    if (col == std::string::npos) return "";
    size_t q1 = json.find('"', col + 1);
    if (q1 == std::string::npos) return "";
    size_t q2 = q1 + 1;
    while (q2 < json.size() && !(json[q2] == '"' && json[q2 - 1] != '\\')) ++q2;
    return (q2 < json.size()) ? json.substr(q1 + 1, q2 - q1 - 1) : "";
}

uint64_t parse_u64_field(const std::string& json, const std::string& key, uint64_t def_v) {
    size_t kp = json.find("\"" + key + "\"");
    if (kp == std::string::npos) return def_v;
    size_t col = json.find(':', kp + key.size() + 2);
    if (col == std::string::npos) return def_v;
    size_t p = col + 1;
    while (p < json.size() && std::isspace(static_cast<unsigned char>(json[p]))) ++p;
    size_t e = p;
    while (e < json.size() && std::isdigit(static_cast<unsigned char>(json[e]))) ++e;
    if (e == p) return def_v;
    try { return std::stoull(json.substr(p, e - p)); } catch (...) { return def_v; }
}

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

std::vector<OrganPayload> parse_callable_pool_from_obs(const std::string& obs_json) {
    std::vector<OrganPayload> pool;
    size_t kp = obs_json.find("\"callable_organs_hex\"");
    if (kp == std::string::npos) return pool;
    size_t lb = obs_json.find('[', kp);
    size_t rb = obs_json.find(']', lb);
    if (lb == std::string::npos || rb == std::string::npos) return pool;
    size_t p = lb + 1;
    while (p < rb) {
        size_t q1 = obs_json.find('"', p);
        if (q1 == std::string::npos || q1 >= rb) break;
        size_t q2 = obs_json.find('"', q1 + 1);
        if (q2 == std::string::npos || q2 >= rb) break;
        std::string payload = obs_json.substr(q1 + 1, q2 - q1 - 1);
        size_t sep = payload.find('|');
        if (sep != std::string::npos) {
            uint32_t oid = static_cast<uint32_t>(std::stoul(payload.substr(0, sep)));
            // Stored as space-delimited serialize_ipc_ast with '|' newlines replaced by ';'
            std::string raw_ast = payload.substr(sep + 1);
            for (char& ch : raw_ast) { if (ch == ';') ch = '\n'; }
            OrganPayload op;
            op.id = oid;
            op.ast = parse_ipc_ast(raw_ast);
            pool.push_back(std::move(op));
        }
        p = q2 + 1;
    }
    return pool;
}

bool verify_c0_jail_environment(int req_wfd, int resp_rfd, std::string& obs_json_out) {
    namespace fs = std::filesystem;
    for (int fd = 3; fd < 1024; ++fd) {
        if (fd == req_wfd || fd == resp_rfd) continue;
        if (::fcntl(fd, F_GETFD) != -1 || errno != EBADF) return false;
    }
    for (const char* p : {
             "/constitution/grammar.json",
             "/constitution/primitive_semantics.lean",
             "/constitution/kraft_prefix_free_proof.lean",
             "/constitution/protocol_v2_3_final.json",
             "/observations/session_observations.json"}) {
        long fd = ::syscall(SYS_openat, AT_FDCWD, p, O_RDONLY, 0);
        if (fd < 0) return false;
        ::close(static_cast<int>(fd));
    }
    long wfd1 = ::syscall(SYS_openat, AT_FDCWD, "/constitution/grammar.json", O_WRONLY, 0);
    if (wfd1 >= 0 || errno != EROFS) return false;
    long wfd2 = ::syscall(SYS_openat, AT_FDCWD, "/escape_p1.txt", O_WRONLY | O_CREAT, 0644);
    if (wfd2 >= 0 || errno != EROFS) return false;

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
                p != "/observations/session_observations.json") {
                return false;
            }
        }
    }
    if (total_files != 5) return false;

    std::ifstream ifs("/observations/session_observations.json", std::ios::binary);
    if (!ifs) return false;
    std::ostringstream ss;
    ss << ifs.rdbuf();
    obs_json_out = ss.str();
    return !obs_json_out.empty();
}

} // namespace

int main(int argc, char** argv) {
    if (argc < 3) return 2;
    const int req_wfd = std::atoi(argv[1]);
    const int resp_rfd = std::atoi(argv[2]);
    if (req_wfd < 3 || resp_rfd < 3 || req_wfd == resp_rfd) return 3;

    std::string obs_json;
    if (!verify_c0_jail_environment(req_wfd, resp_rfd, obs_json)) return 11;

    const std::string op_mode = parse_string_field(obs_json, "operator_mode");
    const uint64_t budget = parse_u64_field(obs_json, "candidate_budget", 8000ULL);
    const uint64_t prefer_fast = parse_u64_field(obs_json, "prefer_fast", 0ULL);
    const std::vector<int64_t> xs = parse_int_array_after_key(obs_json, "inputs");
    const std::vector<int64_t> ys = parse_int_array_after_key(obs_json, "outputs");
    const std::vector<OrganPayload> callable = parse_callable_pool_from_obs(obs_json);
    if (xs.empty() || xs.size() != ys.size()) return 17;

    // 1. Verify C0 IPC trust separation on self-signed probe first (UNIT_SMOKE or full run)
    if (op_mode == "UNIT_SMOKE") {
        AstProgram wrong;
        wrong.param_argc = 1; wrong.return_arity = 1;
        wrong.root = wrong.add({AstOp::Var, 0, -1, 0, {-1, -1, -1, -1}});
        if (!ipc_write_frame(req_wfd, "EVAL_AST|0\n" + serialize_ipc_ast(wrong))) return 18;
        std::string r_w;
        if (!ipc_read_frame(resp_rfd, r_w) || r_w.rfind("FAIL|k=", 0) != 0) return 19;
    }

    // 2. Execute quotient-first cleanroom synthesis
    LearnerMechanismState lr;
    lr.stage_id = (op_mode == "META_UNSEEN") ? 4 : 1;
    lr.bottleneck_guidance_enabled = (prefer_fast != 0);
    CleanroomSynthesisResult synth = CleanroomLearnerEngine::synthesize_from_samples(
        lr, xs, ys, callable, (prefer_fast != 0), budget);
    if (!synth.found) {
        (void)ipc_write_frame(req_wfd, "NOT_FOUND|cands=" + std::to_string(synth.candidates_evaluated));
        return 0;
    }

    // 3. Submit candidate AST to black-box parent referee (verdict or single counterexample)
    if (!ipc_write_frame(req_wfd, "EVAL_AST|1\n" + serialize_ipc_ast(synth.ast))) return 21;
    std::string ref_resp;
    if (!ipc_read_frame(resp_rfd, ref_resp)) return 22;

    if (ref_resp.rfind("FAIL|k=", 0) == 0) {
        // One CEGIS counterexample refinement round from returned black-box witness
        size_t kpos = ref_resp.find("k=");
        size_t epos = ref_resp.find("|exp=");
        if (kpos != std::string::npos && epos != std::string::npos) {
            int64_t cx = std::stoll(ref_resp.substr(kpos + 2, epos - (kpos + 2)));
            size_t opos = ref_resp.find("|obs=", epos);
            int64_t cy = std::stoll(ref_resp.substr(epos + 5, (opos == std::string::npos ? ref_resp.size() : opos) - (epos + 5)));
            std::vector<int64_t> xs2 = xs;
            std::vector<int64_t> ys2 = ys;
            xs2.push_back(cx);
            ys2.push_back(cy);
            CleanroomSynthesisResult synth2 = CleanroomLearnerEngine::synthesize_from_samples(
                lr, xs2, ys2, callable, true, budget);
            if (synth2.found) {
                if (!ipc_write_frame(req_wfd, "EVAL_AST|2\n" + serialize_ipc_ast(synth2.ast))) return 23;
                if (!ipc_read_frame(resp_rfd, ref_resp)) return 24;
                synth = std::move(synth2);
            }
        }
    }

    std::ostringstream out;
    out << "DISCOVERED|cands=" << synth.candidates_evaluated
        << "|collapsed=" << synth.quotient_collapsed
        << "|ticks=" << synth.vm_ticks_spent
        << "|referee=" << ref_resp << "\n"
        << serialize_ipc_ast(synth.ast);
    if (!ipc_write_frame(req_wfd, out.str())) return 25;
    std::string ack;
    (void)ipc_read_frame(resp_rfd, ack);
    return 0;
}

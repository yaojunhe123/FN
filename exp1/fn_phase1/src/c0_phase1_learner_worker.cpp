// Cleanroom Separately-Compiled Static C0 Phase I Learner Worker
// Zero Referee Specs / Zero Oracle References / Enforces Linux pivot_root + EROFS + EBADF Boundaries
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

std::vector<std::string> parse_string_array_after_key(const std::string& json, const std::string& key) {
    std::vector<std::string> items;
    size_t kp = json.find("\"" + key + "\"");
    if (kp == std::string::npos) return items;
    size_t lb = json.find('[', kp);
    size_t rb = json.find(']', lb);
    if (lb == std::string::npos || rb == std::string::npos) return items;
    size_t p = lb + 1;
    while (p < rb) {
        size_t q1 = json.find('"', p);
        if (q1 == std::string::npos || q1 >= rb) break;
        size_t q2 = json.find('"', q1 + 1);
        if (q2 == std::string::npos || q2 >= rb) break;
        items.push_back(json.substr(q1 + 1, q2 - q1 - 1));
        p = q2 + 1;
    }
    return items;
}

std::vector<OrganPayload> parse_callable_pool_from_obs(const std::string& obs_json) {
    std::vector<OrganPayload> pool;
    for (const auto& payload : parse_string_array_after_key(obs_json, "callable_organs_hex")) {
        size_t sep = payload.find('|');
        if (sep != std::string::npos) {
            uint32_t oid = static_cast<uint32_t>(std::stoul(payload.substr(0, sep)));
            std::string raw_ast = payload.substr(sep + 1);
            for (char& ch : raw_ast) { if (ch == ';') ch = '\n'; }
            OrganPayload op;
            op.id = oid;
            op.ast = parse_ipc_ast(raw_ast);
            pool.push_back(std::move(op));
        }
    }
    return pool;
}

std::vector<AlgebraicBinarySpec> parse_closures_from_obs(const std::string& obs_json) {
    std::vector<AlgebraicBinarySpec> specs;
    for (const auto& line : parse_string_array_after_key(obs_json, "closures_spec")) {
        AlgebraicBinarySpec bs;
        if (AlgebraicBinarySpec::deserialize_line(line, bs)) specs.push_back(std::move(bs));
    }
    return specs;
}

std::vector<LearnedLaw> parse_laws_from_obs(const std::string& obs_json) {
    std::vector<LearnedLaw> laws;
    for (const auto& nm : parse_string_array_after_key(obs_json, "active_law_names")) {
        LearnedLaw lw;
        lw.name = nm;
        lw.active = true;
        laws.push_back(std::move(lw));
    }
    return laws;
}

std::string encode_learner_hex(const LearnerMechanismState& lr) {
    return encode_learner_state_hex(lr);
}

bool decode_learner_hex(const std::string& hex_str, LearnerMechanismState& out) {
    return decode_learner_state_hex(hex_str, out);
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
    std::vector<int64_t> cur_xs = parse_int_array_after_key(obs_json, "inputs");
    std::vector<int64_t> cur_ys = parse_int_array_after_key(obs_json, "outputs");
    const std::vector<OrganPayload> callable = parse_callable_pool_from_obs(obs_json);
    const std::vector<AlgebraicBinarySpec> closures = parse_closures_from_obs(obs_json);
    const std::vector<LearnedLaw> active_laws = parse_laws_from_obs(obs_json);
    if (cur_xs.empty() || cur_xs.size() != cur_ys.size()) return 17;

    // Deserialize FULL evolved LearnerMechanismState transmitted from parent OrganomeState (P0-05)
    LearnerMechanismState lr;
    const std::string lr_hex_in = parse_string_field(obs_json, "learner_state_hex");
    if (!decode_learner_hex(lr_hex_in, lr)) {
        if (op_mode != "UNIT_SMOKE") return 16;
        lr.stage_id = 1;
    }

    // 1. Verify C0 IPC trust separation on self-signed probe first (UNIT_SMOKE)
    if (op_mode == "UNIT_SMOKE") {
        AstProgram wrong;
        wrong.param_argc = 1; wrong.return_arity = 1;
        wrong.root = wrong.add({AstOp::Var, 0, -1, 0, {-1, -1, -1, -1}});
        if (!ipc_write_frame(req_wfd, "EVAL_AST|0\n" + serialize_ipc_ast(wrong))) return 18;
        std::string r_w;
        if (!ipc_read_frame(resp_rfd, r_w) || r_w.rfind("FAIL|k=", 0) != 0) return 19;
    }

    // 2. Execute Quotient-First Search + Multi-Round CEGIS with SINGLE CUMULATIVE BudgetMeter (P1-06 & P1-07)
    SearchBudgetMeter meter;
    meter.max_candidates = budget;
    ObsQuotientBank qbank({0, 1, 2, 3, 4, 5, 6, 7});
    CleanroomSynthesisResult best_synth;
    std::string final_ref_resp = "NOT_EVALUATED";
    bool verified_pass = false;

    for (uint32_t round = 1; round <= 3 && !meter.exhausted(); ++round) {
        meter.cegis_rounds = round;
        CleanroomSynthesisResult synth = CleanroomLearnerEngine::synthesize_from_samples(
            lr, active_laws, closures, cur_xs, cur_ys, callable, qbank, meter);
        if (!synth.found) break;

        if (!ipc_write_frame(req_wfd, "EVAL_AST|" + std::to_string(round) + "\n" + serialize_ipc_ast(synth.ast))) return 21;
        std::string ref_resp;
        if (!ipc_read_frame(resp_rfd, ref_resp)) return 22;

        best_synth = synth;
        final_ref_resp = ref_resp;
        if (ref_resp == "PASS") {
            verified_pass = true;
            break;
        }
        if (ref_resp.rfind("FAIL|k=", 0) == 0) {
            size_t kpos = ref_resp.find("k=");
            size_t epos = ref_resp.find("|exp=");
            if (kpos != std::string::npos && epos != std::string::npos) {
                int64_t cx = std::stoll(ref_resp.substr(kpos + 2, epos - (kpos + 2)));
                size_t opos = ref_resp.find("|obs=", epos);
                int64_t cy = std::stoll(ref_resp.substr(epos + 5, (opos == std::string::npos ? ref_resp.size() : opos) - (epos + 5)));
                cur_xs.push_back(cx);
                cur_ys.push_back(cy);
                qbank.add_splitting_probe(cx);
                continue;
            }
        }
        break;
    }

    if (!best_synth.found) {
        (void)ipc_write_frame(
            req_wfd,
            "NOT_FOUND|cands=" + std::to_string(meter.candidates_evaluated) +
                "|qprobes=" + std::to_string(meter.quotient_probes) +
                "|collapsed=" + std::to_string(meter.quotient_collapsed) +
                "|ticks=" + std::to_string(meter.vm_ticks_spent) +
                "|lr_hex=" + encode_learner_hex(lr));
        return 0;
    }

    std::ostringstream out;
    out << "DISCOVERED|cands=" << meter.candidates_evaluated
        << "|qprobes=" << meter.quotient_probes
        << "|collapsed=" << meter.quotient_collapsed
        << "|ticks=" << meter.vm_ticks_spent
        << "|edges=" << best_synth.wired_edges_traversed
        << "|rounds=" << meter.cegis_rounds
        << "|path=" << best_synth.synthesis_path
        << "|referee=" << final_ref_resp
        << "|verified=" << (verified_pass ? 1 : 0)
        << "|lr_hex=" << encode_learner_hex(lr) << "\n"
        << serialize_ipc_ast(best_synth.ast);
    if (!ipc_write_frame(req_wfd, out.str())) return 25;
    std::string ack;
    (void)ipc_read_frame(resp_rfd, ack);
    return 0;
}

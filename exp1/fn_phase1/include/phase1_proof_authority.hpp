#pragma once

#include "../../fn_phase0/include/whitebox_snapshot_engine.hpp"

#include <algorithm>
#include <array>
#include <cctype>
#include <cstdint>
#include <cstdio>
#include <cstdlib>
#include <dlfcn.h>
#include <filesystem>
#include <fstream>
#include <map>
#include <random>
#include <set>
#include <sstream>
#include <stdexcept>
#include <string>
#include <sys/utsname.h>
#include <unistd.h>
#include <vector>

namespace fn_exp {

namespace fs = std::filesystem;

// Builds the callable immutable organ universe excluding CandidateQuarantined and KnockedOut organs,
// while keeping Active and Superseded organs available so downstream CallOrgan references preserve
// historical immutability unless explicitly KnockedOut in causal intervention experiments.
inline std::vector<OrganPayload> build_active_callable_organs(const OrganomeState& st) {
    std::vector<OrganPayload> callable;
    callable.reserve(st.organs.size());
    for (const auto& o : st.organs) {
        const auto* se = st.find_status(o.id);
        if (se && (se->state == LifecycleState::Active || se->state == LifecycleState::Superseded)) {
            callable.push_back(o);
        }
    }
    return callable;
}

inline bool is_organ_certified_for_lean_env(
    const OrganPayload& org,
    const OrganomeState& st) {
    const auto* se = st.find_status(org.id);
    if (!se || (se->state != LifecycleState::Active && se->state != LifecycleState::Superseded)) {
        return false;
    }
    for (const auto& c : st.proof_certs) {
        CanonicalCertBinding bind;
        if (c.subject_id == org.id &&
            c.ast_sha256 == org.ast_sha256 &&
            c.semantic_cert && c.safety_cert && c.termination_cert && c.resource_cert &&
            c.lean_verified && c.cpp_diff_verified && !c.cert_sha256.empty() &&
            parse_canonical_cert_domain_guard(c.domain_guard, bind) &&
            bind.resource_tick_bound == c.resource_tick_bound) {
            return true;
        }
    }
    return false;
}

inline bool has_knocked_out_or_unverified_transitive_dependency(
    const OrganomeState& st,
    uint32_t root_organ_id,
    std::string& detail_out) {
    std::set<uint32_t> visited;
    std::vector<uint32_t> queue{root_organ_id};
    while (!queue.empty()) {
        uint32_t oid = queue.back();
        queue.pop_back();
        if (!visited.insert(oid).second) continue;

        const OrganPayload* org = nullptr;
        for (const auto& o : st.organs) {
            if (o.id == oid) { org = &o; break; }
        }
        if (!org) {
            detail_out = "MissingDependencyOrgan#" + std::to_string(oid);
            return true;
        }
        const auto* se = st.find_status(oid);
        if (!se || (se->state != LifecycleState::Active && se->state != LifecycleState::Superseded)) {
            detail_out = "NonCallableDependencyOrgan#" + std::to_string(oid) +
                         "(" + std::string(se ? lifecycle_name(se->state) : "MissingStatus") + ")";
            return true;
        }
        for (const auto& nd : org->ast.nodes) {
            if (nd.op == AstOp::CallOrgan) {
                if (nd.organ_id < 0) {
                    detail_out = "InvalidNegativeCalleeInOrgan#" + std::to_string(oid);
                    return true;
                }
                queue.push_back(static_cast<uint32_t>(nd.organ_id));
            }
        }
    }
    return false;
}

class Phase1TrustedProofAuthority;

// Unforgeable Phase I per-process proof registry preserving 100% of R5-P0-01 fail-closed route rules.
class Phase1ProofRegistry {
public:
    Phase1ProofRegistry() {
        std::array<uint8_t, 32> rnd{};
        bool seeded = false;
        std::ifstream ur("/dev/urandom", std::ios::binary);
        if (ur.read(reinterpret_cast<char*>(rnd.data()), static_cast<std::streamsize>(rnd.size()))) {
            seeded = true;
        }
        if (!seeded) {
            std::random_device rd;
            for (size_t i = 0; i < rnd.size(); ++i) rnd[i] = static_cast<uint8_t>(rd() & 0xFFu);
        }
        std::ostringstream os;
        static constexpr char kHex[] = "0123456789abcdef";
        for (uint8_t b : rnd) {
            os << kHex[(b >> 4) & 0x0F] << kHex[b & 0x0F];
        }
        os << ":" << static_cast<unsigned long long>(::getpid());
        secret_nonce_ = os.str();
    }

    void sync_from_spec_registry(const RefereeTaskSpecRegistry& spec_reg, bool monotonic_only = false) {
        for (const auto& [idx, req] : spec_reg.route_requirements()) {
            (void)idx;
            bind_route_requirement(req, monotonic_only);
        }
    }

    void bind_route_requirement(const RouteDomainRequirement& req, bool monotonic_only = false) {
        if (monotonic_only) {
            auto it = route_reqs_by_idx_.find(req.task_idx);
            if (it != route_reqs_by_idx_.end()) {
                if (req.required_domain_hi < it->second.required_domain_hi ||
                    req.required_domain_lo > it->second.required_domain_lo) {
                    return;
                }
            }
        }
        route_reqs_by_idx_[req.task_idx] = req;
    }

    const RouteDomainRequirement* find_route_requirement(uint32_t task_idx) const noexcept {
        auto it = route_reqs_by_idx_.find(task_idx);
        return (it != route_reqs_by_idx_.end()) ? &it->second : nullptr;
    }

    bool is_certified(const ProofCertRecord& pc, const std::string& expected_ast_sha256) const {
        if (pc.cert_id.empty() || pc.cert_sha256.empty()) return false;
        if (pc.ast_sha256 != expected_ast_sha256) return false;
        if (!pc.semantic_cert || !pc.safety_cert || !pc.termination_cert ||
            !pc.resource_cert || !pc.lean_verified || !pc.cpp_diff_verified) {
            return false;
        }
        if (pc.domain_guard.empty() || pc.domain_guard == "none" ||
            pc.lean_theorem.empty() || pc.lean_theorem == "none") {
            return false;
        }
        CanonicalCertBinding bind;
        if (!parse_canonical_cert_domain_guard(pc.domain_guard, bind)) return false;
        if (bind.resource_tick_bound != pc.resource_tick_bound) return false;

        auto it = entries_.find(pc.cert_id);
        if (it == entries_.end()) return false;
        const std::string can = TrustedProofRegistry::canonical_cert_str(pc);
        if (it->second.canonical != can || it->second.receipt_sha256 != pc.cert_sha256) return false;
        const std::string expected_tag = hmac_sha256_hex(
            secret_nonce_,
            it->second.canonical + "|" + it->second.proof_sha256 + "|" + it->second.receipt_sha256);
        return it->second.hmac_sha256_tag == expected_tag;
    }

    bool check_route_coverage(
        const ProofCertRecord& pc,
        uint32_t target_task_idx,
        const std::string& submitted_task_name,
        std::string& err_out) const {
        CanonicalCertBinding bind;
        if (!parse_canonical_cert_domain_guard(pc.domain_guard, bind)) {
            err_out = "Unparseable canonical domain_guard binding on ProofCertRecord";
            return false;
        }
        if (bind.resource_tick_bound != pc.resource_tick_bound) {
            err_out = "Certificate resource_tick_bound does not match canonical binding";
            return false;
        }
        auto it = route_reqs_by_idx_.find(target_task_idx);
        if (it == route_reqs_by_idx_.end()) {
            err_out = "UnregisteredTaskRejected: task_idx=" + std::to_string(target_task_idx) +
                      " is not registered in Phase1ProofRegistry";
            return false;
        }
        const auto& req = it->second;
        if (req.task_name.empty() || submitted_task_name.empty() || submitted_task_name != req.task_name) {
            err_out = "TaskIdentityMismatch: task_idx=" + std::to_string(target_task_idx) +
                      " requires task_name '" + req.task_name + "', got '" + submitted_task_name + "'";
            return false;
        }
        if (bind.task_idx != target_task_idx || bind.task_idx != req.task_idx) {
            err_out = "TaskIdxMismatch: route task_idx=" + std::to_string(target_task_idx) +
                      " does not match certificate task_idx=" + std::to_string(bind.task_idx);
            return false;
        }
        if (req.task_spec_id.empty() || bind.task_spec_id != req.task_spec_id) {
            err_out = "TaskSpecIdMismatch for task " + req.task_name + ": expected " +
                      req.task_spec_id + ", got " + bind.task_spec_id;
            return false;
        }
        if (req.spec_fn_name.empty() || bind.spec_fn_name != req.spec_fn_name) {
            err_out = "SpecMismatch for task " + req.task_name + ": expected " +
                      req.spec_fn_name + ", got " + bind.spec_fn_name;
            return false;
        }
        if (req.spec_sha256.size() != 64 || bind.spec_sha256 != req.spec_sha256) {
            err_out = "SpecContentHashMismatch for task " + req.task_name;
            return false;
        }
        if (bind.domain_lo != 0 || bind.domain_lo > req.required_domain_lo ||
            bind.domain_hi < req.required_domain_hi) {
            err_out = "DomainTooNarrow: organ domain [" + std::to_string(bind.domain_lo) + "," +
                      std::to_string(bind.domain_hi) + "] cannot satisfy task " + req.task_name +
                      " [" + std::to_string(req.required_domain_lo) + "," + std::to_string(req.required_domain_hi) + "]";
            return false;
        }
        if (req.max_resource_ticks > 0 && bind.resource_tick_bound > req.max_resource_ticks) {
            err_out = "ResourceTickBoundExceeded for task " + req.task_name + ": bound=" +
                      std::to_string(bind.resource_tick_bound) + " > max=" +
                      std::to_string(req.max_resource_ticks);
            return false;
        }
        return true;
    }

    const std::map<std::string, std::string>& proof_scripts() const noexcept { return proof_scripts_; }

private:
    struct Entry {
        std::string canonical;
        std::string proof_sha256;
        std::string receipt_sha256;
        std::string hmac_sha256_tag;
    };

    friend class Phase1TrustedProofAuthority;
    std::string secret_nonce_;
    std::map<std::string, Entry> entries_;
    std::map<std::string, std::string> proof_scripts_;
    std::map<uint32_t, RouteDomainRequirement> route_reqs_by_idx_;
    std::set<std::string> verified_cache_keys_;
};

// Independent native C++ vs CheckedInt128 VM differential verifier supporting multi-organ callable pools.
inline bool verify_independent_native_vs_vm_diff_phase1(
    const OrganPayload& target_org,
    const std::vector<OrganPayload>& callable_organs,
    int64_t dom_lo,
    uint64_t dom_hi,
    uint64_t tick_bound,
    std::string& err_out) {
    std::vector<OrganPayload> universe = callable_organs;
    bool has_target = false;
    for (const auto& o : universe) {
        if (o.id == target_org.id) { has_target = true; break; }
    }
    if (!has_target) universe.push_back(target_org);

    std::ostringstream cpp;
    emit_cpp_runtime_preamble(cpp);
    for (const auto& o : universe) {
        cpp << "static RTVal organ_" << o.id << "(";
        for (uint8_t i = 0; i < o.ast.param_argc; ++i) cpp << "RTVal, ";
        cpp << "const int64_t*, int32_t, ExecCtx&);\n";
    }
    for (const auto& o : universe) {
        cpp << emit_cpp_organ_fn(o) << "\n";
    }
    cpp << "static RTVal dispatch_organ_by_id(int32_t oid, const RTVal* args, uint8_t argc, const int64_t* arr, int32_t n, ExecCtx& ctx) {\n"
        << "  if (oid < 0) { ctx.status = 4; return RTVal::scalar(0); }\n"
        << "  RTVal ps[8]{};\n"
        << "  uint8_t na = (argc < 8) ? argc : 8;\n"
        << "  if (args) { for (uint8_t i = 0; i < na; ++i) ps[i] = args[i]; }\n"
        << "  switch (static_cast<uint32_t>(oid)) {\n";
    for (const auto& o : universe) {
        cpp << "    case " << o.id << ": return organ_" << o.id << "(";
        for (uint8_t a = 0; a < o.ast.param_argc; ++a) cpp << "ps[" << static_cast<int>(a) << "], ";
        cpp << "arr, n, ctx);\n";
    }
    cpp << "    default: ctx.status = 4; return RTVal::scalar(0);\n"
        << "  }\n}\n";
    cpp << "extern \"C\" int32_t fn_eval_organ_i128(\n"
        << "    uint32_t organ_id, const int64_t* params, uint8_t num_params,\n"
        << "    const int64_t* arr, int32_t n, uint64_t tick_budget,\n"
        << "    __int128* lanes128_out, uint8_t* arity_out, uint64_t* ticks_out, int32_t* status_out) {\n"
        << "  ExecCtx ctx{0, tick_budget, 0, 0};\n"
        << "  RTVal res = RTVal::scalar(0);\n"
        << "  std::array<RTVal, 8> ps{};\n"
        << "  uint8_t np = (num_params < 8) ? num_params : 8;\n"
        << "  if (params) { for (uint8_t i = 0; i < np; ++i) ps[i] = RTVal::scalar(params[i]); }\n"
        << "  res = dispatch_organ_by_id(static_cast<int32_t>(organ_id), ps.data(), np, arr, n, ctx);\n"
        << "  if (ticks_out) *ticks_out = ctx.ticks;\n"
        << "  if (ctx.status != 0) { if (status_out) *status_out = ctx.status; if (arity_out) *arity_out = 0; return ctx.status; }\n"
        << "  if (arity_out) *arity_out = res.arity;\n"
        << "  if (lanes128_out) { for (uint8_t k = 0; k < res.arity && k < 4; ++k) lanes128_out[k] = res.lanes[k]; }\n"
        << "  if (status_out) *status_out = 0;\n"
        << "  return 0;\n"
        << "}\n";

    static uint64_t diff_seq = 0;
    const std::string tag = std::to_string(::getpid()) + "_" + std::to_string(++diff_seq);
    const fs::path cpp_p = fs::temp_directory_path() / ("fn_p1_auth_diff_" + tag + ".cpp");
    const fs::path so_p  = fs::temp_directory_path() / ("fn_p1_auth_diff_" + tag + ".so");
    {
        std::ofstream ofs(cpp_p, std::ios::binary | std::ios::trunc);
        ofs << cpp.str();
    }
    const std::string comp = "g++ -std=c++20 -O2 -shared -fPIC \"" + cpp_p.string() +
                             "\" -o \"" + so_p.string() + "\" >/dev/null 2>&1";
    int crc = std::system(comp.c_str());
    std::error_code ec;
    fs::remove(cpp_p, ec);
    if (crc != 0) {
        fs::remove(so_p, ec);
        err_out = "Independent native C++ compilation failed for organ#" + std::to_string(target_org.id);
        return false;
    }

    void* h = ::dlopen(so_p.c_str(), RTLD_NOW | RTLD_LOCAL);
    fs::remove(so_p, ec);
    if (!h) {
        err_out = "dlopen failed for independent native diff library";
        return false;
    }
    using EvalI128 = int32_t(*)(uint32_t, const int64_t*, uint8_t, const int64_t*, int32_t, uint64_t, __int128*, uint8_t*, uint64_t*, int32_t*);
    auto f128 = reinterpret_cast<EvalI128>(::dlsym(h, "fn_eval_organ_i128"));
    if (!f128) {
        ::dlclose(h);
        err_out = "Missing fn_eval_organ_i128 symbol in independent diff library";
        return false;
    }

    std::vector<int64_t> pts;
    pts.push_back(dom_lo);
    for (int64_t c : {1LL, 2LL, 4LL, 5LL, 8LL, 10LL, 11LL, 22LL, 37LL, 100LL}) {
        if (c >= dom_lo && static_cast<uint64_t>(c) <= dom_hi) pts.push_back(c);
    }
    if (dom_hi <= 10000ULL && dom_hi > 100ULL && static_cast<int64_t>(dom_hi) >= dom_lo) {
        pts.push_back(static_cast<int64_t>(dom_hi));
    }

    std::vector<int64_t> trace{1, 3, 6, 10, 15};
    bool all_ok = true;
    for (int64_t x : pts) {
        int64_t ps[4]{x, 2, 3, 7};
        auto vm = evaluate_program(target_org.ast, ps, target_org.ast.param_argc,
                                   trace.data(), static_cast<int32_t>(trace.size()), &universe, tick_bound);
        __int128 l128[4]{}; uint8_t ar128 = 0; uint64_t tk128 = 0; int32_t st128 = -1;
        f128(target_org.id, ps, target_org.ast.param_argc, trace.data(), static_cast<int32_t>(trace.size()),
             tick_bound, l128, &ar128, &tk128, &st128);
        if (vm.status != ExecStatus::Ok || st128 != 0 ||
            vm.vm_ticks != tk128 || tk128 > tick_bound ||
            ar128 != vm.val.arity) {
            all_ok = false;
            err_out = "Independent C++ vs VM parity/budget mismatch at p0=" + std::to_string(x);
            break;
        }
        for (uint8_t k = 0; k < ar128 && k < 4; ++k) {
            if (l128[k] != vm.val.lanes[k]) {
                all_ok = false;
                err_out = "Independent C++ vs VM value mismatch at p0=" + std::to_string(x);
                break;
            }
        }
        if (!all_ok) break;
    }
    ::dlclose(h);
    return all_ok;
}

inline BareLeanCmdOutcome run_phase1_bare_lean_bounded(const fs::path& lean_path) {
    std::string lean_bin = "lean";
    if (const char* home = std::getenv("HOME")) {
        fs::path elan_lean = fs::path(home) / ".elan" / "bin" / "lean";
        std::error_code ec;
        if (fs::exists(elan_lean, ec)) lean_bin = elan_lean.string();
    }
    std::string full_cmd = "timeout 60s \"" + lean_bin + "\" -M 2048 -DwarningAsError=true \"" +
                           lean_path.string() + "\" 2>&1";
    BareLeanCmdOutcome res;
    FILE* pipe = ::popen(full_cmd.c_str(), "r");
    if (!pipe) return res;
    std::array<char, 512> buf{};
    while (std::fgets(buf.data(), static_cast<int>(buf.size()), pipe)) {
        res.output += buf.data();
    }
    int status = ::pclose(pipe);
    if (WIFEXITED(status)) {
        res.exited_normally = true;
        res.exit_code = WEXITSTATUS(status);
        if (res.exit_code == 124) {
            res.output += "\ntimeout at 60s Lean verification limit\n";
        }
    }
    return res;
}

class Phase1TrustedProofAuthority {
public:
    static bool verify_and_issue(
        const ProofSubmissionRequest& req,
        const OrganPayload& target_org,
        const std::vector<OrganPayload>& callable_organs,
        const fs::path& constitution_dir,
        const RefereeTaskSpecRegistry& spec_reg,
        Phase1ProofRegistry& registry,
        ProofCertRecord& cert_out,
        std::string& error_out) {
        if (req.cert_id.empty() || req.subject_id != target_org.id ||
            req.task_spec_id.empty() ||
            req.lean_theorem.empty() || req.lean_theorem == "none" ||
            req.lean_proof_script.empty() || req.resource_tick_bound == 0) {
            error_out = "Missing required submission request fields";
            return false;
        }

        const RefereeTaskSpec* spec = spec_reg.find_spec(req.task_spec_id);
        if (!spec || spec->task_name.empty() || spec->spec_fn_name.empty() || spec->preamble_lean.empty()) {
            error_out = "Unknown or incomplete referee task_spec_id: " + req.task_spec_id;
            return false;
        }
        const std::string live_spec_sha256 = compute_referee_spec_sha256(*spec);
        if (!spec->spec_sha256.empty() && spec->spec_sha256 != live_spec_sha256) {
            error_out = "RefereeSpecHashDrift: specification content digest mismatch for " + req.task_spec_id;
            return false;
        }
        if (req.proved_domain_lo != 0 ||
            req.proved_domain_lo > spec->required_domain_lo ||
            req.proved_domain_hi < spec->required_domain_hi ||
            req.resource_tick_bound > spec->max_resource_ticks) {
            error_out = "DomainOrResourceViolation: proved [" + std::to_string(req.proved_domain_lo) +
                        "," + std::to_string(req.proved_domain_hi) + "] ticks=" + std::to_string(req.resource_tick_bound) +
                        " does not satisfy referee task " + req.task_spec_id;
            return false;
        }

        // Verify all CallOrgan references inside target_org target present callable organs
        std::map<uint32_t, const OrganPayload*> by_id;
        uint32_t max_id = target_org.id;
        for (const auto& o : callable_organs) {
            by_id[o.id] = &o;
            max_id = std::max(max_id, o.id);
        }
        for (const auto& nd : target_org.ast.nodes) {
            if (nd.op == AstOp::CallOrgan) {
                if (nd.organ_id < 0 || by_id.find(static_cast<uint32_t>(nd.organ_id)) == by_id.end()) {
                    error_out = "CallOrgan references missing or knocked-out organ#" + std::to_string(nd.organ_id);
                    return false;
                }
            }
        }

        const std::string stripped = strip_lean_comments_str(req.lean_proof_script);
        bool has_forbidden = false;
        for (const char* fw : {"sorry", "admit", "axiom", "unsafe", "native_decide", "implemented_by", "extern"}) {
            if (contains_lean_word(stripped, fw)) {
                has_forbidden = true;
                break;
            }
        }
        auto redefines_prefix = [&](const std::string& sym_prefix) {
            for (const char* kw : {"def", "abbrev", "opaque", "structure", "inductive", "noncomputable"}) {
                size_t p = 0;
                const std::string kws(kw);
                while ((p = stripped.find(kws, p)) != std::string::npos) {
                    size_t after = p + kws.size();
                    while (after < stripped.size() &&
                           std::isspace(static_cast<unsigned char>(stripped[after]))) {
                        ++after;
                    }
                    if (after > p + kws.size() &&
                        stripped.compare(after, sym_prefix.size(), sym_prefix) == 0) {
                        return true;
                    }
                    p += 1;
                }
            }
            return false;
        };
        if (has_forbidden ||
            redefines_prefix("decodedOrgan_") ||
            redefines_prefix("decodedCallee_") ||
            redefines_prefix("phase1Organs") ||
            redefines_prefix("evalProgram") ||
            redefines_prefix(spec->spec_fn_name) ||
            stripped.find("_authority_sig_bind") != std::string::npos) {
            error_out = "Submitted Lean script contains forbidden keyword or redefinition";
            return false;
        }

        std::ifstream pifs(constitution_dir / "primitive_semantics.lean", std::ios::binary);
        if (!pifs) {
            error_out = "Missing constitution/primitive_semantics.lean";
            return false;
        }
        std::ostringstream pss;
        pss << pifs.rdbuf();
        const std::string prim_src = pss.str();
        const std::string sem_sha16 = sha256_str(prim_src).substr(0, 16);

        std::string ns_suffix;
        for (char c : req.cert_id) {
            ns_suffix.push_back((std::isalnum(static_cast<unsigned char>(c)) || c == '_') ? c : '_');
        }
        const std::string organ_def_name = "decodedOrgan_" + std::to_string(target_org.id);

        std::string local_thm = req.lean_theorem;
        auto dot_pos = local_thm.rfind('.');
        if (dot_pos != std::string::npos) local_thm = local_thm.substr(dot_pos + 1);

        const bool uses_int_le = (req.proved_domain_hi > 100000ULL);
        std::ostringstream lean_doc;
        lean_doc << prim_src << "\nnamespace FNP1Cert_" << ns_suffix << "\nopen FNConstitutional\n\n"
                 << "def _trapPlaceholderOrgan : FNConstitutional.AstProg :=\n"
                 << "  { nodes := [], root := -1, paramArgc := 0, returnArity := 1 }\n\n"
                 << spec->preamble_lean << "\n"
                 << emit_lean_ast_program(target_org.ast, organ_def_name) << "\n";
        for (const auto& o : callable_organs) {
            lean_doc << emit_lean_ast_program(o.ast, "decodedCallee_" + std::to_string(o.id)) << "\n";
        }
        lean_doc << "def phase1Organs : List FNConstitutional.AstProg := [\n";
        for (uint32_t id = 0; id <= max_id; ++id) {
            auto it = by_id.find(id);
            if (it != by_id.end()) {
                lean_doc << "    decodedCallee_" << id;
            } else {
                lean_doc << "    _trapPlaceholderOrgan";
            }
            lean_doc << (id < max_id ? "," : "") << "\n";
        }
        lean_doc << "  ]\n\n" << req.lean_proof_script << "\n\n";
        if (uses_int_le) {
            lean_doc << "theorem _authority_sig_bind (k : Nat) (hk : (k : Int) ≤ " << req.proved_domain_hi << ") :\n";
        } else {
            lean_doc << "theorem _authority_sig_bind (k : Nat) (hk : k ≤ " << req.proved_domain_hi << ") :\n";
        }
        lean_doc << "    evalProgram " << organ_def_name << " [(k : Int)] [] phase1Organs "
                 << req.resource_tick_bound << " 24 true = .ok (Value.scalar (" << spec->spec_fn_name << " k)) :=\n"
                 << "  " << local_thm << " k hk\n\n"
                 << "#print axioms _authority_sig_bind\n"
                 << "end FNP1Cert_" << ns_suffix << "\n";

        const fs::path tmp_lean = fs::temp_directory_path() /
            ("fn_p1_auth_" + ns_suffix + "_" + std::to_string(::getpid()) + ".lean");
        {
            std::ofstream ofs(tmp_lean, std::ios::binary | std::ios::trunc);
            ofs << lean_doc.str();
        }
        std::string cache_key;
        {
            std::ostringstream cks;
            cks << spec->spec_sha256 << "|" << target_org.ast_sha256 << "|"
                << req.proved_domain_lo << "|" << req.proved_domain_hi << "|"
                << req.resource_tick_bound << "|" << sha256_str(req.lean_proof_script) << "|";
            for (const auto& o : callable_organs) cks << o.id << ":" << o.ast_sha256 << ",";
            cache_key = sha256_str(cks.str());
        }

        if (registry.verified_cache_keys_.count(cache_key) == 0) {
            BareLeanCmdOutcome out = run_phase1_bare_lean_bounded(tmp_lean);
            std::error_code ec;
            fs::remove(tmp_lean, ec);

            LeanCheckClassification cls = classify_lean_outcome(out);
            if (cls != LeanCheckClassification::VerifiedTheorem) {
                error_out = std::string("Bare Lean verification failed (") + lean_classification_name(cls) + "): " +
                            (out.output.size() > 350 ? out.output.substr(out.output.size() - 350) : out.output);
                return false;
            }

            auto ax_pos = out.output.find("_authority_sig_bind'");
            if (ax_pos == std::string::npos) {
                error_out = "Missing _authority_sig_bind axiom printout";
                return false;
            }
            std::string ax_tail = out.output.substr(ax_pos);
            if (ax_tail.find("sorryAx") != std::string::npos ||
                ax_tail.find("Lean.ofReduceBool") != std::string::npos ||
                ax_tail.find("Lean.trustCompiler") != std::string::npos) {
                error_out = "Forbidden unsound axiom detected in verified certificate";
                return false;
            }

            std::string diff_err;
            if (!verify_independent_native_vs_vm_diff_phase1(
                    target_org, callable_organs, req.proved_domain_lo, req.proved_domain_hi,
                    req.resource_tick_bound, diff_err)) {
                error_out = diff_err;
                return false;
            }
            registry.verified_cache_keys_.insert(cache_key);
        } else {
            std::error_code ec;
            fs::remove(tmp_lean, ec);
        }

        ProofCertRecord pc;
        pc.cert_id = req.cert_id;
        pc.subject_type = req.subject_type;
        pc.subject_id = target_org.id;
        pc.ast_sha256 = target_org.ast_sha256;
        pc.semantic_cert = true;
        pc.safety_cert = true;
        pc.termination_cert = true;
        pc.resource_cert = true;
        pc.resource_tick_bound = req.resource_tick_bound;
        pc.domain_guard = format_canonical_cert_domain_guard(CanonicalCertBinding{
            spec->task_idx, req.task_spec_id, spec->spec_fn_name, live_spec_sha256,
            req.proved_domain_lo, req.proved_domain_hi,
            req.resource_tick_bound, sem_sha16
        });
        pc.lean_theorem = req.lean_theorem;
        pc.lean_verified = true;
        pc.cpp_diff_verified = true;
        pc.issued_epoch = req.issued_epoch;

        const std::string can = TrustedProofRegistry::canonical_cert_str(pc);
        const std::string proof_sha = sha256_str(req.lean_proof_script);
        pc.cert_sha256 = "FN_ISSUED_V4:" + proof_sha.substr(0, 32) + ":" +
                         sha256_str("FN_CERT_V4|" + can + "|" + proof_sha).substr(0, 32);

        Phase1ProofRegistry::Entry ent;
        ent.canonical = can;
        ent.proof_sha256 = proof_sha;
        ent.receipt_sha256 = pc.cert_sha256;
        ent.hmac_sha256_tag = hmac_sha256_hex(
            registry.secret_nonce_,
            can + "|" + proof_sha + "|" + pc.cert_sha256);
        registry.entries_[pc.cert_id] = std::move(ent);
        registry.proof_scripts_[pc.cert_id] = req.lean_proof_script;

        cert_out = std::move(pc);
        return true;
    }
};

// Phase I runtime evaluator enforcing Active L5 state, certified CanonicalCertBinding,
// domain/tick enforcement, AND KnockedOut/Quarantined callee exclusion across CallOrgan edges!
inline EvalResult evaluate_routed_task_phase1(
    const OrganomeState& st,
    uint32_t task_idx,
    const int64_t* params,
    uint8_t num_params,
    const int64_t* arr,
    int32_t n,
    uint64_t tick_budget = 50000000ULL,
    bool check_variant = true) noexcept {
    EvalResult bad;
    bad.status = ExecStatus::TrapInvalid;
    int32_t oid = -1;
    std::string routed_task_name;
    for (const auto& rt : st.routing_table) {
        if (rt.task_idx == task_idx) {
            oid = rt.active_organ_id;
            routed_task_name = rt.task_name;
            break;
        }
    }
    if (oid < 0 || routed_task_name.empty()) return bad;
    const OrganPayload* target_org = nullptr;
    for (const auto& o : st.organs) {
        if (o.id == static_cast<uint32_t>(oid)) {
            target_org = &o;
            break;
        }
    }
    if (!target_org) return bad;
    const auto* se = st.find_status(static_cast<uint32_t>(oid));
    if (!se || se->state != LifecycleState::Active) return bad;

    CanonicalCertBinding bind;
    bool has_valid_cert = false;
    for (const auto& c : st.proof_certs) {
        if (c.subject_id == static_cast<uint32_t>(oid) &&
            c.ast_sha256 == target_org->ast_sha256 &&
            c.semantic_cert && c.safety_cert && c.termination_cert &&
            c.resource_cert && c.lean_verified && c.cpp_diff_verified &&
            !c.cert_sha256.empty() &&
            parse_canonical_cert_domain_guard(c.domain_guard, bind) &&
            bind.task_idx == task_idx &&
            bind.resource_tick_bound == c.resource_tick_bound) {
            has_valid_cert = true;
            break;
        }
    }
    if (!has_valid_cert) return bad;
    if (num_params < 1 || params == nullptr || params[0] < bind.domain_lo ||
        (bind.domain_hi <= static_cast<uint64_t>(kSafeI64Max) &&
         params[0] > static_cast<int64_t>(bind.domain_hi))) {
        return bad;
    }
    std::vector<OrganPayload> callable = build_active_callable_organs(st);
    uint64_t effective_budget = std::min(tick_budget, bind.resource_tick_bound);
    return evaluate_program(target_org->ast, params, num_params, arr, n, &callable, effective_budget, check_variant);
}

inline void apply_phase1_evolution_event(
    OrganomeState& st,
    const EvolutionEvent& ev,
    const Phase1ProofRegistry& trusted_registry) {
    auto apply_route_if_requested = [&](int32_t organ_id) {
        if (!ev.has_route_update) return;
        const auto* req = trusted_registry.find_route_requirement(ev.target_task_idx);
        const std::string auth_task_name = req ? req->task_name : ev.target_task_name;
        bool found = false;
        for (auto& rt : st.routing_table) {
            if (rt.task_idx == ev.target_task_idx) {
                if (rt.task_name != auth_task_name) {
                    throw std::runtime_error(
                        "ProofGateViolation: routing_table task_name mismatch for task_idx=" +
                        std::to_string(ev.target_task_idx));
                }
                rt.fallback_organ_id = rt.active_organ_id;
                rt.active_organ_id = organ_id;
                rt.updated_epoch = ev.epoch;
                rt.updated_by_event_id = ev.event_id;
                found = true;
                break;
            }
        }
        if (!found) {
            TaskRouteEntry rt;
            rt.task_idx = ev.target_task_idx;
            rt.task_name = auth_task_name;
            rt.active_organ_id = organ_id;
            rt.fallback_organ_id = -1;
            rt.updated_epoch = ev.epoch;
            rt.updated_by_event_id = ev.event_id;
            st.routing_table.push_back(std::move(rt));
        }
    };

    switch (ev.type) {
        case EvolutionEventType::OperatorSynthesized:
        case EvolutionEventType::OrganCommitted:
            if (ev.has_route_update) {
                throw std::runtime_error(
                    "ProofGateViolation: unverified organ cannot enter active routing_table before ProofAccepted");
            }
            break;
        case EvolutionEventType::ProofAccepted: {
            const ProofCertRecord& pc = ev.payload_cert;
            const OrganPayload* target_org = nullptr;
            for (const auto& o : st.organs) {
                if (o.id == pc.subject_id) { target_org = &o; break; }
            }
            if (!target_org) {
                throw std::runtime_error("ProofGateViolation: ProofAccepted references non-existent subject organ");
            }
            const auto* cur_status = st.find_status(pc.subject_id);
            if (!cur_status || cur_status->state != LifecycleState::CandidateQuarantined) {
                throw std::runtime_error("ProofGateViolation: ProofAccepted subject must be in CandidateQuarantined state");
            }
            if (!trusted_registry.is_certified(pc, target_org->ast_sha256)) {
                throw std::runtime_error(
                    "ProofGateViolation: unissued, self-signed, tampered, or forged ProofCertRecord rejected");
            }
            if (ev.has_route_update) {
                std::string route_err;
                if (!trusted_registry.check_route_coverage(pc, ev.target_task_idx, ev.target_task_name, route_err)) {
                    throw std::runtime_error("ProofGateViolation: " + route_err);
                }
            }
            break;
        }
        case EvolutionEventType::StructureSuperseded: {
            if (ev.replacement_organ_id < 0) {
                throw std::runtime_error("ProofGateViolation: StructureSuperseded requires non-negative replacement_organ_id");
            }
            const uint32_t rep_id = static_cast<uint32_t>(ev.replacement_organ_id);
            const auto* rep_st = st.find_status(rep_id);
            if (!rep_st || rep_st->state != LifecycleState::Active) {
                throw std::runtime_error(
                    "ProofGateViolation: replacement must be Active");
            }
            const OrganPayload* rep_org = nullptr;
            for (const auto& o : st.organs) {
                if (o.id == rep_id) { rep_org = &o; break; }
            }
            const ProofCertRecord* rep_cert = nullptr;
            CanonicalCertBinding rep_bind;
            for (const auto& c : st.proof_certs) {
                if (c.subject_id == rep_id && rep_org && c.ast_sha256 == rep_org->ast_sha256 &&
                    trusted_registry.is_certified(c, rep_org->ast_sha256) &&
                    parse_canonical_cert_domain_guard(c.domain_guard, rep_bind) &&
                    rep_bind.task_idx == ev.target_task_idx) {
                    rep_cert = &c;
                    break;
                }
            }
            if (!rep_cert) {
                throw std::runtime_error("ProofGateViolation: replacement organ lacks certified ProofCertRecord for target_task_idx");
            }
            if (ev.target_organ_id >= 0) {
                const ProofCertRecord* old_cert = nullptr;
                CanonicalCertBinding old_bind;
                for (const auto& c : st.proof_certs) {
                    if (c.subject_id == static_cast<uint32_t>(ev.target_organ_id) &&
                        parse_canonical_cert_domain_guard(c.domain_guard, old_bind) &&
                        old_bind.task_idx == ev.target_task_idx) {
                        old_cert = &c;
                        break;
                    }
                }
                if (old_cert) {
                    if (rep_bind.task_idx != old_bind.task_idx ||
                        rep_bind.spec_fn_name != old_bind.spec_fn_name ||
                        rep_bind.semantics_sha16 != old_bind.semantics_sha16 ||
                        rep_bind.domain_lo > old_bind.domain_lo ||
                        rep_bind.domain_hi < old_bind.domain_hi) {
                        throw std::runtime_error(
                            "ProofGateViolation: StructureSuperseded replacement domain/spec narrower or incompatible");
                    }
                }
            }
            size_t matched_routes = 0;
            for (const auto& rt : st.routing_table) {
                if (rt.task_idx == ev.target_task_idx) {
                    ++matched_routes;
                    if (!ev.target_task_name.empty() && ev.target_task_name != rt.task_name) {
                        throw std::runtime_error("ProofGateViolation: StructureSuperseded target_task_name mismatch");
                    }
                    std::string route_err;
                    if (!trusted_registry.check_route_coverage(*rep_cert, rt.task_idx, rt.task_name, route_err)) {
                        throw std::runtime_error("ProofGateViolation: " + route_err);
                    }
                }
            }
            if (matched_routes == 0) {
                throw std::runtime_error("ProofGateViolation: StructureSuperseded targets unrouted task_idx");
            }
            break;
        }
        default:
            break;
    }

    st.epoch = ev.epoch;
    if (!ev.stage_name.empty()) st.stage_name = ev.stage_name;
    if (ev.has_rng_update) st.rng_state = ev.rng_state_after;

    switch (ev.type) {
        case EvolutionEventType::HypothesisCreated:
            st.algebras.push_back(ev.payload_algebra);
            break;
        case EvolutionEventType::CounterexampleFound:
            st.counterexamples.push_back(ev.payload_counterexample);
            break;
        case EvolutionEventType::QuotientCreated:
            st.quotients.push_back(ev.payload_quotient);
            if (!ev.payload_provenance.source_event_id.empty()) {
                st.provenance.push_back(ev.payload_provenance);
            }
            break;
        case EvolutionEventType::ClosureDiscovered:
            st.algebras.push_back(ev.payload_algebra);
            if (!ev.payload_law.name.empty()) {
                LearnedLaw law = ev.payload_law;
                law.birth_epoch = ev.epoch;
                law.birth_event_id = ev.event_id;
                law.code_bits = ast_bit_length(law.guard_ast) + ast_bit_length(law.pattern_ast) + ast_bit_length(law.replacement_ast);
                st.laws.push_back(std::move(law));
            }
            break;
        case EvolutionEventType::OperatorSynthesized:
        case EvolutionEventType::OrganCommitted: {
            OrganPayload op = ev.payload_organ;
            op.birth_epoch = ev.epoch;
            op.birth_stage = ev.stage_name;
            op.birth_event_id = ev.event_id;
            op.ast_sha256 = compute_ast_sha256(op.ast);
            op.payload_sha256 = compute_organ_payload_sha256(op);
            op.code_bits = ast_bit_length(op.ast);
            st.organs.push_back(op);

            ActiveStatusEntry se;
            se.organ_id = op.id;
            se.state = LifecycleState::CandidateQuarantined;
            se.superseded_by = -1;
            se.updated_epoch = ev.epoch;
            se.updated_by_event_id = ev.event_id;
            st.status_index.push_back(std::move(se));

            LineageEdge le;
            le.seq_no = static_cast<uint32_t>(st.lineage.size());
            le.event_id = ev.event_id;
            le.parent_organ_id = ev.target_organ_id;
            le.child_organ_id = static_cast<int32_t>(op.id);
            le.relation = "born_quarantined";
            le.epoch = ev.epoch;
            st.lineage.push_back(std::move(le));

            if (!ev.payload_provenance.source_event_id.empty()) {
                st.provenance.push_back(ev.payload_provenance);
            }
            break;
        }
        case EvolutionEventType::ProofAccepted: {
            ProofCertRecord pc = ev.payload_cert;
            if (pc.issued_epoch == 0) pc.issued_epoch = ev.epoch;
            if (auto* se = st.find_status_mut(pc.subject_id)) {
                if (se->state == LifecycleState::CandidateQuarantined) {
                    se->state = LifecycleState::Active;
                    se->updated_epoch = ev.epoch;
                    se->updated_by_event_id = ev.event_id;
                }
            }
            apply_route_if_requested(static_cast<int32_t>(pc.subject_id));
            st.proof_certs.push_back(std::move(pc));
            break;
        }
        case EvolutionEventType::StructureRejected:
            st.algebras.push_back(ev.payload_algebra);
            if (!ev.payload_counterexample.event_id.empty()) {
                st.counterexamples.push_back(ev.payload_counterexample);
            }
            break;
        case EvolutionEventType::StructureSuperseded: {
            if (ev.target_organ_id >= 0) {
                if (auto* se = st.find_status_mut(static_cast<uint32_t>(ev.target_organ_id))) {
                    se->state = LifecycleState::Superseded;
                    se->superseded_by = ev.replacement_organ_id;
                    se->updated_epoch = ev.epoch;
                    se->updated_by_event_id = ev.event_id;
                }
            }
            for (auto& rt : st.routing_table) {
                if (rt.task_idx == ev.target_task_idx) {
                    rt.fallback_organ_id = rt.active_organ_id;
                    rt.active_organ_id = ev.replacement_organ_id;
                    rt.updated_epoch = ev.epoch;
                    rt.updated_by_event_id = ev.event_id;
                }
            }
            LineageEdge le;
            le.seq_no = static_cast<uint32_t>(st.lineage.size());
            le.event_id = ev.event_id;
            le.parent_organ_id = ev.target_organ_id;
            le.child_organ_id = ev.replacement_organ_id;
            le.relation = "superseded_by";
            le.epoch = ev.epoch;
            st.lineage.push_back(std::move(le));
            break;
        }
        case EvolutionEventType::LearningPolicyChanged:
            st.learner = ev.payload_learner;
            if (!ev.payload_provenance.source_event_id.empty()) {
                st.provenance.push_back(ev.payload_provenance);
            }
            break;
    }

    if (ev.has_budget_entry) st.budget_ledger.push_back(ev.payload_budget_entry);
    if (ev.has_neg_transfer) st.negative_transfers.push_back(ev.payload_neg_transfer);
}

inline std::vector<EventReplayCheck> verify_phase1_event_chain_replay(
    const OrganomeState& initial_s00,
    const std::vector<EvolutionEvent>& events,
    const Phase1ProofRegistry& trusted_registry,
    OrganomeState* final_state_out = nullptr) {
    OrganomeState cur = initial_s00;
    std::vector<EventReplayCheck> checks;
    checks.reserve(events.size());
    for (const auto& ev : events) {
        std::string pre_hash = compute_state_canonical_sha256(cur);
        bool pre_ok = (pre_hash == ev.prev_state_sha256);
        apply_phase1_evolution_event(cur, ev, trusted_registry);
        std::string post_hash = compute_state_canonical_sha256(cur);
        bool post_ok = (post_hash == ev.post_state_sha256);
        auto mdl = compute_mdl_and_verify_kraft(cur);
        checks.push_back(EventReplayCheck{
            ev.seq_no, ev.event_id, event_type_name(ev.type), pre_ok, post_ok,
            mdl.kraft_roundtrip_ok && mdl.prefix_free_canary_ok && mdl.full_state_lossless_eq_ok,
            post_hash
        });
    }
    if (final_state_out) *final_state_out = std::move(cur);
    return checks;
}

inline PerOrganProofCoverageResult verify_all_phase1_organs_via_authority(
    const OrganomeState& st,
    const fs::path& snap_dir,
    const fs::path& constitution_dir,
    const RefereeTaskSpecRegistry& spec_reg) {
    PerOrganProofCoverageResult rep;
    rep.all_active_or_routed_proved = !st.organs.empty();
    Phase1ProofRegistry cold_reg;
    cold_reg.sync_from_spec_registry(spec_reg);
    const fs::path certs_dir = snap_dir / "proof_certificates";

    std::ifstream prim_ifs(constitution_dir / "primitive_semantics.lean", std::ios::binary);
    std::ostringstream prim_ss;
    if (prim_ifs) prim_ss << prim_ifs.rdbuf();
    const std::string cur_sem_sha16 = sha256_str(prim_ss.str()).substr(0, 16);
    const std::vector<OrganPayload> callable = build_active_callable_organs(st);

    bool global_routes_ok = true;
    std::string global_route_err;
    for (const auto& rt : st.routing_table) {
        const auto* req_dom = spec_reg.find_route_requirement_by_idx(rt.task_idx);
        if (!req_dom || rt.task_name.empty() || rt.task_name != req_dom->task_name) {
            global_routes_ok = false;
            global_route_err = "UnregisteredOrMismatchedRoute task_idx=" + std::to_string(rt.task_idx);
            break;
        }
        if (rt.active_organ_id >= 0) {
            const auto* se = st.find_status(static_cast<uint32_t>(rt.active_organ_id));
            bool org_exists = false;
            for (const auto& o : st.organs) {
                if (o.id == static_cast<uint32_t>(rt.active_organ_id)) { org_exists = true; break; }
            }
            if (!org_exists || !se || se->state != LifecycleState::Active) {
                global_routes_ok = false;
                global_route_err = "Route targets missing or non-Active organ#" + std::to_string(rt.active_organ_id);
                break;
            }
        }
    }
    if (!global_routes_ok) rep.all_active_or_routed_proved = false;

    std::string disk_manifest;
    {
        std::ifstream mifs(certs_dir / "proof_coverage_manifest.json", std::ios::binary);
        if (mifs) {
            std::ostringstream mss;
            mss << mifs.rdbuf();
            disk_manifest = mss.str();
        }
    }

    for (const auto& org : st.organs) {
        OrganCoverageSummary item;
        item.organ_id = org.id;
        const auto* se = st.find_status(org.id);
        bool is_active = (se && se->state == LifecycleState::Active);
        std::vector<const TaskRouteEntry*> organ_routes;
        for (const auto& rt : st.routing_table) {
            if (rt.active_organ_id == static_cast<int32_t>(org.id)) organ_routes.push_back(&rt);
        }
        bool is_routed = !organ_routes.empty();
        item.is_active_or_routed = is_active || is_routed;

        std::vector<const ProofCertRecord*> matched_certs;
        for (const auto& c : st.proof_certs) {
            if (c.subject_id == org.id && c.ast_sha256 == org.ast_sha256 &&
                !c.cert_sha256.empty() && c.lean_verified && c.cpp_diff_verified &&
                c.semantic_cert && c.safety_cert && c.termination_cert && c.resource_cert) {
                matched_certs.push_back(&c);
            }
        }
        if (matched_certs.empty()) {
            item.coverage_status = "UnknownUnproved";
            item.detail = "No valid certificate record for organ#" + std::to_string(org.id);
            ++rep.unknown_unproved_count;
            if (item.is_active_or_routed) rep.all_active_or_routed_proved = false;
            rep.per_organ.push_back(std::move(item));
            continue;
        }
        item.has_cert = true;

        std::vector<const ProofCertRecord*> verified_certs;
        std::string last_cert_err;
        for (const auto* matched : matched_certs) {
            CanonicalCertBinding bind;
            if (!parse_canonical_cert_domain_guard(matched->domain_guard, bind) ||
                bind.resource_tick_bound != matched->resource_tick_bound ||
                bind.semantics_sha16 != cur_sem_sha16) {
                last_cert_err = "Invalid or stale canonical cert binding";
                continue;
            }
            std::ifstream pifs(certs_dir / (matched->cert_id + ".lean"), std::ios::binary);
            if (!pifs) {
                last_cert_err = "Missing standalone .lean proof file " + matched->cert_id + ".lean";
                continue;
            }
            std::ostringstream pss;
            pss << pifs.rdbuf();

            ProofSubmissionRequest req;
            req.cert_id = matched->cert_id;
            req.subject_type = matched->subject_type;
            req.subject_id = org.id;
            req.task_spec_id = bind.task_spec_id;
            req.proved_domain_lo = bind.domain_lo;
            req.proved_domain_hi = bind.domain_hi;
            req.resource_tick_bound = bind.resource_tick_bound;
            req.lean_theorem = matched->lean_theorem;
            req.lean_proof_script = pss.str();
            req.issued_epoch = matched->issued_epoch;

            ProofCertRecord issued;
            std::string err;
            if (!Phase1TrustedProofAuthority::verify_and_issue(
                    req, org, callable, constitution_dir, spec_reg, cold_reg, issued, err) ||
                issued.cert_sha256 != matched->cert_sha256 ||
                issued.domain_guard != matched->domain_guard) {
                last_cert_err = err.empty() ? "Receipt mismatch against Lean-issued cert" : err;
                continue;
            }
            verified_certs.push_back(matched);
        }

        if (verified_certs.empty()) {
            item.coverage_status = "UnknownUnproved";
            item.detail = last_cert_err.empty() ? ("No verified cert for organ#" + std::to_string(org.id)) : last_cert_err;
            ++rep.unknown_unproved_count;
            if (item.is_active_or_routed) rep.all_active_or_routed_proved = false;
            rep.per_organ.push_back(std::move(item));
            continue;
        }

        // Check EVERY route referencing this organ (never break after first!)
        bool all_routes_covered = true;
        std::string route_fail_detail;
        for (const auto* rt : organ_routes) {
            bool this_route_covered = false;
            std::string last_route_err;
            for (const auto* vc : verified_certs) {
                std::string rerr;
                if (cold_reg.check_route_coverage(*vc, rt->task_idx, rt->task_name, rerr)) {
                    this_route_covered = true;
                    break;
                }
                last_route_err = rerr;
            }
            if (!this_route_covered) {
                all_routes_covered = false;
                route_fail_detail = "Route task_idx=" + std::to_string(rt->task_idx) +
                                    " (" + rt->task_name + ") rejected: " + last_route_err;
                break;
            }
        }

        if (!all_routes_covered) {
            item.authority_verified = false;
            item.coverage_status = "UnknownUnproved";
            item.detail = route_fail_detail;
            ++rep.unknown_unproved_count;
            rep.all_active_or_routed_proved = false;
        } else {
            item.authority_verified = true;
            item.coverage_status = "UniversalDomainProved";
            item.detail = "Verified by Phase1TrustedProofAuthority (routes_checked=" +
                          std::to_string(organ_routes.size()) + ")";
            ++rep.proved_count;
        }
        rep.per_organ.push_back(std::move(item));
    }

    if (!disk_manifest.empty()) {
        if (disk_manifest.find("\"authority_backed\": true") == std::string::npos) {
            rep.all_active_or_routed_proved = false;
            rep.detail = "proof_coverage_manifest.json is not authority_backed";
            return rep;
        }
        for (const auto& po : rep.per_organ) {
            std::string needle = "\"organ_id\": " + std::to_string(po.organ_id);
            size_t pos = disk_manifest.find(needle);
            if (pos == std::string::npos) {
                rep.all_active_or_routed_proved = false;
                rep.detail = "proof_coverage_manifest.json missing organ#" + std::to_string(po.organ_id);
                return rep;
            }
            size_t eol = disk_manifest.find('\n', pos);
            std::string row = disk_manifest.substr(pos, (eol == std::string::npos ? disk_manifest.size() : eol) - pos);
            if (row.find(std::string("\"coverage_status\": \"") + po.coverage_status + "\"") == std::string::npos) {
                rep.all_active_or_routed_proved = false;
                rep.detail = "proof_coverage_manifest.json disagrees for organ#" + std::to_string(po.organ_id);
                return rep;
            }
        }
    } else if (!st.organs.empty()) {
        rep.all_active_or_routed_proved = false;
        rep.detail = "Missing proof_coverage_manifest.json";
        return rep;
    }

    std::ostringstream dss;
    dss << "proved=" << rep.proved_count << "/" << st.organs.size()
        << " unknown_unproved=" << rep.unknown_unproved_count;
    if (!global_routes_ok) dss << " [ROUTE_ERR:" << global_route_err << "]";
    rep.detail = dss.str();
    return rep;
}

// Writes complete 37-file Phase I white-box snapshot (backed strictly by Phase1ProofRegistry)
// with unified callable filtering so KnockedOut organs trap identically in VM and executable.so.
inline MdlBreakdown write_phase1_snapshot(
    const fs::path& dir,
    const OrganomeState& st,
    const std::vector<EvolutionEvent>& events,
    const fs::path& constitution_dir,
    const std::vector<CapabilityResult>& unified_caps,
    bool compile_shared_lib = true,
    const fs::path* incremental_cow_base = nullptr,
    const Phase1ProofRegistry* proof_registry = nullptr) {
    fs::create_directories(dir);
    fs::create_directories(dir / "events");
    fs::create_directories(dir / "proof_certificates");

    const uint64_t cbits = compute_constitution_bits(constitution_dir);
    const std::string csha = compute_constitution_aggregate_sha256(constitution_dir);

    BitWriter full_bw;
    encode_full_organome(full_bw, st);
    auto kraft_bytes = full_bw.to_packed_bytes();
    write_binary_file(dir / "genome.kraft.bin", kraft_bytes);
    auto mdl = compute_mdl_and_verify_kraft(st, cbits);

    const fs::path img_path = dir / "genome.fngenome";
    if (incremental_cow_base) {
        if (!fs::exists(*incremental_cow_base)) {
            throw std::runtime_error("Missing incremental CoW base image: " + incremental_cow_base->string());
        }
        if (*incremental_cow_base != img_path) {
            fs::copy_file(*incremental_cow_base, img_path, fs::copy_options::overwrite_existing);
        }
    } else {
        FnCowPageStore::init_empty_store(img_path);
    }
    auto page_layout = FnCowPageStore::commit_append_transaction(img_path, st, kraft_bytes);

    const std::vector<OrganPayload> callable = build_active_callable_organs(st);
    {
        std::ostringstream cpp;
        emit_cpp_runtime_preamble(cpp);
        for (const auto& o : callable) {
            cpp << "static RTVal organ_" << o.id << "(";
            for (uint8_t i = 0; i < o.ast.param_argc; ++i) cpp << "RTVal, ";
            cpp << "const int64_t*, int32_t, ExecCtx&);\n";
        }
        for (const auto& lo : st.learner.learner_organs) {
            if (lo.state != LifecycleState::Active) continue;
            uint32_t lid = 10000u + lo.id;
            cpp << "static RTVal organ_" << lid << "(";
            for (uint8_t i = 0; i < lo.ast.param_argc; ++i) cpp << "RTVal, ";
            cpp << "const int64_t*, int32_t, ExecCtx&);\n";
        }
        for (const auto& o : callable) cpp << emit_cpp_organ_fn(o) << "\n";
        for (const auto& lo : st.learner.learner_organs) {
            if (lo.state != LifecycleState::Active) continue;
            OrganPayload tmp;
            tmp.id = 10000u + lo.id;
            tmp.ast = lo.ast;
            cpp << emit_cpp_organ_fn(tmp) << "\n";
        }
        cpp << "static RTVal dispatch_organ_by_id(int32_t oid, const RTVal* args, uint8_t argc, const int64_t* arr, int32_t n, ExecCtx& ctx) {\n"
            << "  if (oid < 0) { ctx.status = 4; return RTVal::scalar(0); }\n"
            << "  RTVal ps[8]{};\n"
            << "  uint8_t na = (argc < 8) ? argc : 8;\n"
            << "  if (args) { for (uint8_t i = 0; i < na; ++i) ps[i] = args[i]; }\n"
            << "  switch (static_cast<uint32_t>(oid)) {\n";
        for (const auto& o : callable) {
            cpp << "    case " << o.id << ": return organ_" << o.id << "(";
            for (uint8_t a = 0; a < o.ast.param_argc; ++a) cpp << "ps[" << static_cast<int>(a) << "], ";
            cpp << "arr, n, ctx);\n";
        }
        cpp << "    default: ctx.status = 4; return RTVal::scalar(0);\n"
            << "  }\n}\n";

        cpp << "extern \"C\" int32_t fn_eval_organ_i128(\n"
            << "    uint32_t organ_id, const int64_t* params, uint8_t num_params,\n"
            << "    const int64_t* arr, int32_t n, uint64_t tick_budget,\n"
            << "    __int128* lanes128_out, uint8_t* arity_out, uint64_t* ticks_out, int32_t* status_out) {\n"
            << "  ExecCtx ctx{0, tick_budget, 0, 0};\n"
            << "  RTVal res = RTVal::scalar(0);\n"
            << "  uint8_t expect_ret = 1;\n"
            << "  std::array<RTVal, 8> ps{};\n"
            << "  uint8_t np = (num_params < 8) ? num_params : 8;\n"
            << "  if (params) { for (uint8_t i = 0; i < np; ++i) ps[i] = RTVal::scalar(params[i]); }\n"
            << "  switch (organ_id) {\n";
        for (const auto& o : callable) {
            cpp << "    case " << o.id << ": expect_ret = " << static_cast<int>(o.ast.return_arity)
                << "; res = organ_" << o.id << "(";
            for (uint8_t a = 0; a < o.ast.param_argc; ++a) cpp << "ps[" << static_cast<int>(a) << "], ";
            cpp << "arr, n, ctx); break;\n";
        }
        for (const auto& lo : st.learner.learner_organs) {
            if (lo.state != LifecycleState::Active) continue;
            uint32_t lid = 10000u + lo.id;
            cpp << "    case " << lid << ": expect_ret = " << static_cast<int>(lo.ast.return_arity)
                << "; res = organ_" << lid << "(";
            for (uint8_t a = 0; a < lo.ast.param_argc; ++a) cpp << "ps[" << static_cast<int>(a) << "], ";
            cpp << "arr, n, ctx); break;\n";
        }
        cpp << "    default: ctx.status = 4; break;\n  }\n"
            << "  if (ticks_out) *ticks_out = ctx.ticks;\n"
            << "  if (ctx.status != 0) { if (status_out) *status_out = ctx.status; if (arity_out) *arity_out = 0; return ctx.status; }\n"
            << "  if (expect_ret == 1 && (res.lanes[0] < kSafeI64Min || res.lanes[0] > kSafeI64Max)) { if (status_out) *status_out = 1; if (arity_out) *arity_out = 0; return 1; }\n"
            << "  if (arity_out) *arity_out = res.arity;\n"
            << "  if (lanes128_out) { for (uint8_t k = 0; k < res.arity && k < 4; ++k) lanes128_out[k] = res.lanes[k]; }\n"
            << "  if (status_out) *status_out = 0;\n  return 0;\n}\n";

        cpp << "extern \"C\" int32_t fn_eval_organ_full(\n"
            << "    uint32_t organ_id, const int64_t* params, uint8_t num_params,\n"
            << "    const int64_t* arr, int32_t n, uint64_t tick_budget,\n"
            << "    int64_t* lanes_out, uint8_t* arity_out, uint64_t* ticks_out, int32_t* status_out) {\n"
            << "  __int128 lanes128[4]{0, 0, 0, 0}; uint8_t ar = 0; int32_t st = 0;\n"
            << "  fn_eval_organ_i128(organ_id, params, num_params, arr, n, tick_budget, lanes128, &ar, ticks_out, &st);\n"
            << "  if (st != 0) { if (status_out) *status_out = st; if (arity_out) *arity_out = 0; return st; }\n"
            << "  for (uint8_t k = 0; k < ar && k < 4; ++k) {\n"
            << "    if (lanes128[k] < kSafeI64Min || lanes128[k] > kSafeI64Max) { if (status_out) *status_out = 1; if (arity_out) *arity_out = 0; return 1; }\n"
            << "  }\n"
            << "  if (arity_out) *arity_out = ar;\n"
            << "  if (lanes_out) { for (uint8_t k = 0; k < ar && k < 4; ++k) lanes_out[k] = static_cast<int64_t>(lanes128[k]); }\n"
            << "  if (status_out) *status_out = 0; return 0;\n}\n";

        cpp << "extern \"C\" int32_t fn_eval_task_i128(\n"
            << "    uint32_t task_idx, const int64_t* params, uint8_t num_params,\n"
            << "    const int64_t* arr, int32_t n, uint64_t tick_budget,\n"
            << "    __int128* lanes128_out, uint8_t* arity_out, uint64_t* ticks_out, int32_t* status_out) {\n"
            << "  switch (task_idx) {\n";
        for (const auto& rt : st.routing_table) {
            const OrganPayload* routed_org = nullptr;
            if (rt.active_organ_id >= 0) {
                for (const auto& o : callable) {
                    if (o.id == static_cast<uint32_t>(rt.active_organ_id)) { routed_org = &o; break; }
                }
            }
            const auto* se = (rt.active_organ_id >= 0) ? st.find_status(static_cast<uint32_t>(rt.active_organ_id)) : nullptr;
            CanonicalCertBinding bind;
            bool cert_ok = false;
            if (routed_org && !rt.task_name.empty() && se && se->state == LifecycleState::Active) {
                for (const auto& c : st.proof_certs) {
                    if (c.subject_id == routed_org->id && c.ast_sha256 == routed_org->ast_sha256 &&
                        c.semantic_cert && c.safety_cert && c.termination_cert && c.resource_cert &&
                        c.lean_verified && c.cpp_diff_verified && !c.cert_sha256.empty() &&
                        parse_canonical_cert_domain_guard(c.domain_guard, bind) &&
                        bind.task_idx == rt.task_idx &&
                        bind.resource_tick_bound == c.resource_tick_bound) {
                        cert_ok = true;
                        break;
                    }
                }
            }
            if (!cert_ok) {
                cpp << "    case " << rt.task_idx << ": if (status_out) *status_out = 4; if (arity_out) *arity_out = 0; if (ticks_out) *ticks_out = 0; return 4;\n";
            } else {
                int64_t hi_cap = (bind.domain_hi <= static_cast<uint64_t>(kSafeI64Max))
                                     ? static_cast<int64_t>(bind.domain_hi) : kSafeI64Max;
                cpp << "    case " << rt.task_idx << ": {\n"
                    << "      if (num_params < 1 || !params || params[0] < " << bind.domain_lo << "LL || params[0] > " << hi_cap << "LL) {\n"
                    << "        if (status_out) *status_out = 4; if (arity_out) *arity_out = 0; if (ticks_out) *ticks_out = 0; return 4;\n"
                    << "      }\n"
                    << "      uint64_t eff_budget = (tick_budget < " << bind.resource_tick_bound << "ULL) ? tick_budget : " << bind.resource_tick_bound << "ULL;\n"
                    << "      return fn_eval_organ_i128(" << static_cast<uint32_t>(rt.active_organ_id)
                    << "u, params, num_params, arr, n, eff_budget, lanes128_out, arity_out, ticks_out, status_out);\n    }\n";
            }
        }
        cpp << "    default: if (status_out) *status_out = 4; if (arity_out) *arity_out = 0; if (ticks_out) *ticks_out = 0; return 4;\n  }\n}\n";
        cpp << "extern \"C\" int32_t fn_eval_task_full(\n"
            << "    uint32_t task_idx, const int64_t* params, uint8_t num_params,\n"
            << "    const int64_t* arr, int32_t n, uint64_t tick_budget,\n"
            << "    int64_t* lanes_out, uint8_t* arity_out, uint64_t* ticks_out, int32_t* status_out) {\n"
            << "  __int128 lanes128[4]{0, 0, 0, 0}; uint8_t ar = 0; int32_t st = 0;\n"
            << "  fn_eval_task_i128(task_idx, params, num_params, arr, n, tick_budget, lanes128, &ar, ticks_out, &st);\n"
            << "  if (st != 0) { if (status_out) *status_out = st; if (arity_out) *arity_out = 0; return st; }\n"
            << "  for (uint8_t k = 0; k < ar && k < 4; ++k) {\n"
            << "    if (lanes128[k] < kSafeI64Min || lanes128[k] > kSafeI64Max) { if (status_out) *status_out = 1; if (arity_out) *arity_out = 0; return 1; }\n"
            << "  }\n"
            << "  if (arity_out) *arity_out = ar;\n"
            << "  if (lanes_out) { for (uint8_t k = 0; k < ar && k < 4; ++k) lanes_out[k] = static_cast<int64_t>(lanes128[k]); }\n"
            << "  if (status_out) *status_out = 0; return 0;\n}\n";
        write_text_file(dir / "generated.cpp", cpp.str());
    }

    bool so_ok = false;
    if (compile_shared_lib) {
        std::string cmd = "g++ -std=c++20 -O3 -mavx2 -mfma -shared -fPIC \"" +
                          (dir / "generated.cpp").string() + "\" -o \"" +
                          (dir / "executable.so").string() + "\"";
        so_ok = (std::system(cmd.c_str()) == 0);
        if (!so_ok) throw std::runtime_error("Failed compiling Phase1 snapshot executable.so at " + dir.string());
    } else {
        write_binary_file(dir / "executable.so", {});
    }

    const std::string state_sha = compute_state_canonical_sha256(st);
    {
        std::ostringstream mj;
        mj << "{\n"
           << "  \"schema_version\": \"FN-v2.3-Final-Phase1\",\n"
           << "  \"stage_name\": \"" << json_escape(st.stage_name) << "\",\n"
           << "  \"epoch\": " << st.epoch << ",\n"
           << "  \"state_canonical_sha256\": \"" << state_sha << "\",\n"
           << "  \"constitution_sha256\": \"" << csha << "\",\n"
           << "  \"num_organs\": " << st.organs.size() << ",\n"
           << "  \"num_learner_organs\": " << st.learner.learner_organs.size() << ",\n"
           << "  \"num_laws\": " << st.laws.size() << ",\n"
           << "  \"num_routes\": " << st.routing_table.size() << ",\n"
           << "  \"num_events\": " << events.size() << ",\n"
           << "  \"num_budget_entries\": " << st.budget_ledger.size() << ",\n"
           << "  \"num_negative_transfers\": " << st.negative_transfers.size() << "\n}\n";
        write_text_file(dir / "manifest.json", mj.str());
    }
    {
        std::ostringstream pj;
        pj << "{\n  \"cow_pages\": [\n";
        for (size_t i = 0; i < page_layout.size(); ++i) {
            const auto& r = page_layout[i];
            pj << "    {\"page_id\": " << r.page_id << ", \"role\": \"" << r.role
               << "\", \"mutability\": \"" << r.mutability << "\", \"entries\": " << r.entry_count
               << ", \"crc32\": " << r.crc32 << "}" << (i + 1 < page_layout.size() ? "," : "") << "\n";
        }
        pj << "  ],\n  \"write_once_organ_payload_slots\": [\n";
        for (size_t i = 0; i < st.organs.size(); ++i) {
            const auto& o = st.organs[i];
            pj << "    {\"organ_id\": " << o.id << ", \"birth_epoch\": " << o.birth_epoch
               << ", \"payload_sha256\": \"" << o.payload_sha256 << "\", \"mutability\": \"WriteOnceImmutable\"}"
               << (i + 1 < st.organs.size() ? "," : "") << "\n";
        }
        pj << "  ]\n}\n";
        write_text_file(dir / "pages.json", pj.str());
    }
    {
        std::ostringstream tj;
        tj << "{\n  \"nodes_summary\": [\n";
        for (size_t i = 0; i < st.organs.size(); ++i) {
            const auto& o = st.organs[i];
            const auto* se = st.find_status(o.id);
            tj << "    {\"organ_id\": " << o.id << ", \"name\": \"" << json_escape(o.name)
               << "\", \"ast_nodes\": " << o.ast.nodes.size() << ", \"lifecycle\": \""
               << (se ? lifecycle_name(se->state) : "Active") << "\"}"
               << (i + 1 < st.organs.size() ? "," : "") << "\n";
        }
        tj << "  ],\n  \"task_routing_table\": [\n";
        for (size_t i = 0; i < st.routing_table.size(); ++i) {
            const auto& rt = st.routing_table[i];
            tj << "    {\"task_idx\": " << rt.task_idx << ", \"task_name\": \"" << json_escape(rt.task_name)
               << "\", \"active_organ_id\": " << rt.active_organ_id
               << ", \"fallback_organ_id\": " << rt.fallback_organ_id << ", \"updated_epoch\": " << rt.updated_epoch << "}"
               << (i + 1 < st.routing_table.size() ? "," : "") << "\n";
        }
        tj << "  ]\n}\n";
        write_text_file(dir / "topology.json", tj.str());
    }
    write_text_file(dir / "parameters.json",
        "{\n  \"continuous_neural_weights\": null,\n  \"parameter_count\": 0,\n  \"symbolic_constants_in_organs\": " +
        std::to_string(st.organs.size() + st.learner.learner_organs.size()) + "\n}\n");
    {
        std::ostringstream aj;
        aj << "{\n  \"organs\": [\n";
        for (size_t i = 0; i < st.organs.size(); ++i) {
            const auto& o = st.organs[i];
            aj << "    {\"id\": " << o.id << ", \"ast_sha256\": \"" << o.ast_sha256
               << "\", \"expr\": \"" << json_escape(format_ast_expr(o.ast, o.ast.root))
               << "\", \"node_count\": " << o.ast.nodes.size() << "}"
               << (i + 1 < st.organs.size() ? "," : "") << "\n";
        }
        aj << "  ],\n  \"learner_organs\": [\n";
        for (size_t i = 0; i < st.learner.learner_organs.size(); ++i) {
            const auto& lo = st.learner.learner_organs[i];
            aj << "    {\"id\": " << lo.id << ", \"role\": \"" << learner_role_name(lo.role)
               << "\", \"ast_sha256\": \"" << lo.ast_sha256
               << "\", \"expr\": \"" << json_escape(format_ast_expr(lo.ast, lo.ast.root))
               << "\", \"node_count\": " << lo.ast.nodes.size() << "}"
               << (i + 1 < st.learner.learner_organs.size() ? "," : "") << "\n";
        }
        aj << "  ]\n}\n";
        write_text_file(dir / "ast_full.json", aj.str());
    }
    {
        std::ostringstream oj;
        oj << "{\n  \"organs\": [\n";
        for (size_t i = 0; i < st.organs.size(); ++i) {
            const auto& o = st.organs[i];
            const auto* se = st.find_status(o.id);
            oj << "    {\"id\": " << o.id << ", \"name\": \"" << json_escape(o.name)
               << "\", \"lifecycle\": \"" << (se ? lifecycle_name(se->state) : "Active")
               << "\", \"superseded_by\": " << (se ? se->superseded_by : -1)
               << ", \"payload_sha256\": \"" << o.payload_sha256
               << "\", \"ast_sha256\": \"" << o.ast_sha256
               << "\", \"code_bits\": " << o.code_bits
               << ", \"birth_epoch\": " << o.birth_epoch
               << ", \"birth_stage\": \"" << json_escape(o.birth_stage)
               << "\", \"birth_event_id\": \"" << json_escape(o.birth_event_id)
               << "\", \"origin\": \"" << json_escape(o.origin) << "\"}"
               << (i + 1 < st.organs.size() ? "," : "") << "\n";
        }
        oj << "  ]\n}\n";
        write_text_file(dir / "organs.json", oj.str());
    }
    {
        std::ostringstream alj;
        alj << "{\n  \"algebraic_objects\": [\n";
        for (size_t i = 0; i < st.algebras.size(); ++i) {
            const auto& a = st.algebras[i];
            alj << "    {\"id\": \"" << json_escape(a.id) << "\", \"kind\": \"" << json_escape(a.kind)
                << "\", \"dimension\": " << a.dimension << ", \"mul_ops_per_step\": " << a.mul_ops_per_step
                << ", \"status\": \"" << json_escape(a.status) << "\", \"domain_guard\": \"" << json_escape(a.domain_guard)
                << "\", \"event\": \"" << json_escape(a.discovered_at_event)
                << "\", \"notes\": \"" << json_escape(a.notes) << "\"}"
                << (i + 1 < st.algebras.size() ? "," : "") << "\n";
        }
        alj << "  ]\n}\n";
        write_text_file(dir / "algebra.json", alj.str());
    }
    {
        std::ostringstream qj;
        qj << "{\n  \"quotient_spaces\": [\n";
        for (size_t i = 0; i < st.quotients.size(); ++i) {
            const auto& q = st.quotients[i];
            qj << "    {\"id\": \"" << json_escape(q.id) << "\", \"relation\": \"" << json_escape(q.equivalence_relation)
               << "\", \"space\": \"" << json_escape(q.quotient_space) << "\", \"classes\": " << q.num_classes
               << ", \"event\": \"" << json_escape(q.discovered_at_event) << "\"}"
               << (i + 1 < st.quotients.size() ? "," : "") << "\n";
        }
        qj << "  ]\n}\n";
        write_text_file(dir / "quotient_spaces.json", qj.str());
    }
    {
        std::ostringstream lj;
        lj << "{\n  \"learned_laws\": [\n";
        for (size_t i = 0; i < st.laws.size(); ++i) {
            const auto& l = st.laws[i];
            lj << "    {\"id\": " << l.id << ", \"name\": \"" << json_escape(l.name)
               << "\", \"active\": " << (l.active ? "true" : "false")
               << ", \"num_holes\": " << static_cast<int>(l.num_holes)
               << ", \"guard\": \"" << json_escape(format_ast_expr(l.guard_ast, l.guard_ast.root))
               << "\", \"pattern\": \"" << json_escape(format_ast_expr(l.pattern_ast, l.pattern_ast.root))
               << "\", \"replacement\": \"" << json_escape(format_ast_expr(l.replacement_ast, l.replacement_ast.root))
               << "\", \"lean_theorem\": \"" << json_escape(l.lean_theorem) << "\"}"
               << (i + 1 < st.laws.size() ? "," : "") << "\n";
        }
        lj << "  ]\n}\n";
        write_text_file(dir / "learned_laws.json", lj.str());
    }
    {
        std::ostringstream lm;
        lm << "{\n"
           << "  \"innate_fixed_mechanisms\": [\"bottom_up_size_enumerator\", \"checked_i128_evaluator\", \"lean_verifier_gate\", \"first_order_pattern_unifier\"],\n"
           << "  \"executable_learner_organs\": [\n";
        for (size_t i = 0; i < st.learner.learner_organs.size(); ++i) {
            const auto& lo = st.learner.learner_organs[i];
            lm << "    {\"id\": " << lo.id << ", \"label\": \"" << json_escape(lo.label)
               << "\", \"role\": \"" << learner_role_name(lo.role)
               << "\", \"state\": \"" << lifecycle_name(lo.state)
               << "\", \"birth_epoch\": " << lo.birth_epoch
               << ", \"birth_event_id\": \"" << json_escape(lo.birth_event_id)
               << "\", \"ast_sha256\": \"" << lo.ast_sha256
               << "\", \"ast_expr\": \"" << json_escape(format_ast_expr(lo.ast, lo.ast.root)) << "\"}"
               << (i + 1 < st.learner.learner_organs.size() ? "," : "") << "\n";
        }
        lm << "  ],\n  \"topology_edges\": [\n";
        for (size_t i = 0; i < st.learner.topology_edges.size(); ++i) {
            const auto& e = st.learner.topology_edges[i];
            lm << "    {\"from\": " << e.from_organ_id << ", \"to\": " << e.to_organ_id
               << ", \"channel\": \"" << json_escape(e.channel) << "\"}"
               << (i + 1 < st.learner.topology_edges.size() ? "," : "") << "\n";
        }
        lm << "  ],\n  \"mutable_policy_state\": {\n"
           << "    \"stage_id\": " << static_cast<int>(st.learner.stage_id) << ",\n"
           << "    \"bottleneck_guidance_enabled\": " << (st.learner.bottleneck_guidance_enabled ? "true" : "false") << ",\n"
           << "    \"op_prior_weights\": [";
        for (size_t i = 0; i < st.learner.op_prior_weights.size(); ++i) {
            lm << st.learner.op_prior_weights[i] << (i + 1 < st.learner.op_prior_weights.size() ? ", " : "");
        }
        lm << "]\n  }\n}\n";
        write_text_file(dir / "learning_mechanism.json", lm.str());
    }
    write_text_file(dir / "search_state.json",
        "{\n  \"stage\": \"" + json_escape(st.stage_name) +
        "\",\n  \"splitmix64_seed\": \"" + std::to_string(st.learner.search_state.splitmix64_seed) +
        "\",\n  \"splitmix64_state\": \"" + std::to_string(st.learner.search_state.splitmix64_state) +
        "\",\n  \"enumerator_cursor\": " + std::to_string(st.learner.search_state.enumerator_cursor) +
        ",\n  \"evaluated_candidates\": " + std::to_string(st.learner.search_state.evaluated_candidates) +
        ",\n  \"explored_hashes_count\": " + std::to_string(st.learner.search_state.explored_hashes.size()) +
        ",\n  \"pending_hashes_count\": " + std::to_string(st.learner.search_state.pending_hashes.size()) +
        ",\n  \"max_nodes_frozen\": 26\n}\n");

    {
        std::ostringstream cej;
        for (const auto& ce : st.counterexamples) {
            cej << "{\"event_id\": \"" << json_escape(ce.event_id) << "\", \"target\": \"" << json_escape(ce.target_id)
                << "\", \"predicate\": \"" << json_escape(ce.predicate_tested)
                << "\", \"witness\": \"" << json_escape(ce.witness_inputs)
                << "\", \"reason\": \"" << json_escape(ce.reason) << "\"}\n";
        }
        write_text_file(dir / "counterexamples.jsonl", cej.str());
    }
    {
        std::ostringstream prj;
        for (const auto& pr : st.provenance) {
            prj << "{\"kind\": \"" << json_escape(pr.artifact_kind) << "\", \"id\": " << pr.artifact_id
                << ", \"origin\": \"" << json_escape(pr.origin) << "\", \"event\": \"" << json_escape(pr.source_event_id)
                << "\", \"parents\": \"" << json_escape(pr.parent_refs) << "\"}\n";
        }
        write_text_file(dir / "provenance.jsonl", prj.str());
    }
    {
        std::ostringstream evj;
        BitWriter all_ebw;
        all_ebw.write_nat0(events.size());
        std::string running_chain_sha = sha256_str("FN_EVENT_CHAIN_GENESIS");
        for (const auto& ev : events) {
            BitWriter ebw;
            encode_evolution_event(ebw, ev);
            encode_evolution_event(all_ebw, ev);
            auto epacked = ebw.to_packed_bytes();
            std::string ehex = bytes_to_hex(epacked);
            std::string esha = sha256_bytes(epacked.data(), epacked.size());
            running_chain_sha = sha256_str(running_chain_sha + "|" + esha + "|" + ev.post_state_sha256);

            evj << "{\"seq\": " << ev.seq_no << ", \"event_id\": \"" << json_escape(ev.event_id)
                << "\", \"type\": \"" << event_type_name(ev.type)
                << "\", \"epoch\": " << ev.epoch
                << ", \"stage_name\": \"" << json_escape(ev.stage_name)
                << "\", \"prev_sha256\": \"" << ev.prev_state_sha256
                << "\", \"post_sha256\": \"" << ev.post_state_sha256
                << "\", \"event_sha256\": \"" << esha
                << "\", \"chain_sha256\": \"" << running_chain_sha
                << "\", \"desc\": \"" << json_escape(ev.description)
                << "\", \"payload_kraft_hex\": \"" << ehex << "\"}\n";
        }
        write_text_file(dir / "events" / "event_stream.jsonl", evj.str());
        write_binary_file(dir / "events" / "event_stream.kraft.bin", all_ebw.to_packed_bytes());
    }
    {
        std::ostringstream dot;
        dot << "digraph OrganDep {\n";
        for (const auto& o : st.organs) dot << "  O" << o.id << " [label=\"#" << o.id << " " << o.name << "\"];\n";
        for (const auto& le : st.lineage) {
            if (le.parent_organ_id >= 0 && le.child_organ_id >= 0) {
                dot << "  O" << le.parent_organ_id << " -> O" << le.child_organ_id
                    << " [label=\"" << le.relation << "\"];\n";
            }
        }
        dot << "}\n";
        write_text_file(dir / "dependency_graph.dot", dot.str());
        write_text_file(dir / "lineage_graph.dot", dot.str());
    }
    {
        std::ostringstream cj;
        cj << "{\n  \"certificates\": [\n";
        for (size_t i = 0; i < st.proof_certs.size(); ++i) {
            const auto& c = st.proof_certs[i];
            cj << "    {\"cert_id\": \"" << json_escape(c.cert_id) << "\", \"subject\": \"" << c.subject_type
               << "#" << c.subject_id << "\", \"ast_sha256\": \"" << c.ast_sha256
               << "\", \"SemanticCert\": " << (c.semantic_cert ? "true" : "false")
               << ", \"SafetyCert\": " << (c.safety_cert ? "true" : "false")
               << ", \"TerminationCert\": " << (c.termination_cert ? "true" : "false")
               << ", \"ResourceCert\": " << (c.resource_cert ? "true" : "false")
               << ", \"resource_tick_bound\": " << c.resource_tick_bound
               << ", \"domain_guard\": \"" << json_escape(c.domain_guard)
               << "\", \"lean_theorem\": \"" << json_escape(c.lean_theorem)
               << "\", \"cert_sha256\": \"" << c.cert_sha256 << "\"}"
               << (i + 1 < st.proof_certs.size() ? "," : "") << "\n";
        }
        cj << "  ]\n}\n";
        write_text_file(dir / "proof_certificates" / "certs.json", cj.str());

        if (proof_registry) {
            for (const auto& [cid, script] : proof_registry->proof_scripts()) {
                for (const auto& c : st.proof_certs) {
                    if (c.cert_id == cid) {
                        write_text_file(dir / "proof_certificates" / (cid + ".lean"), script);
                        break;
                    }
                }
            }
        }

        std::ostringstream cov;
        cov << "{\n  \"authority_backed\": " << (proof_registry ? "true" : "false")
            << ",\n  \"total_organs\": " << st.organs.size() << ",\n  \"organs\": [\n";
        for (size_t i = 0; i < st.organs.size(); ++i) {
            const auto& o = st.organs[i];
            const auto* se = st.find_status(o.id);
            bool routed = false;
            for (const auto& rt : st.routing_table) {
                if (rt.active_organ_id == static_cast<int32_t>(o.id)) { routed = true; break; }
            }
            const ProofCertRecord* matched_cert = nullptr;
            CanonicalCertBinding bind;
            for (const auto& c : st.proof_certs) {
                if (c.subject_id == o.id && c.ast_sha256 == o.ast_sha256 &&
                    c.semantic_cert && c.safety_cert && c.termination_cert &&
                    c.resource_cert && c.lean_verified && c.cpp_diff_verified &&
                    !c.cert_sha256.empty() &&
                    parse_canonical_cert_domain_guard(c.domain_guard, bind) &&
                    proof_registry != nullptr && proof_registry->is_certified(c, o.ast_sha256)) {
                    matched_cert = &c;
                    break;
                }
            }
            std::string pfile = matched_cert ? (matched_cert->cert_id + ".lean") : "";
            cov << "    {\"organ_id\": " << o.id
                << ", \"name\": \"" << json_escape(o.name)
                << "\", \"lifecycle_state\": \"" << (se ? lifecycle_name(se->state) : "Unknown")
                << "\", \"is_routed\": " << (routed ? "true" : "false")
                << ", \"authority_verified\": " << (matched_cert ? "true" : "false")
                << ", \"coverage_status\": \"" << (matched_cert ? "UniversalDomainProved" : "UnknownUnproved")
                << "\", \"cert_id\": \"" << json_escape(matched_cert ? matched_cert->cert_id : "")
                << "\", \"task_idx\": " << (matched_cert ? bind.task_idx : 0u)
                << ", \"task_spec_id\": \"" << json_escape(matched_cert ? bind.task_spec_id : "")
                << "\", \"spec_fn_name\": \"" << json_escape(matched_cert ? bind.spec_fn_name : "")
                << "\", \"spec_sha256\": \"" << json_escape(matched_cert ? bind.spec_sha256 : "")
                << "\", \"proved_domain_lo\": " << (matched_cert ? bind.domain_lo : 0)
                << ", \"proved_domain_hi\": " << (matched_cert ? bind.domain_hi : 0ULL)
                << ", \"resource_tick_bound\": " << (matched_cert ? bind.resource_tick_bound : 0ULL)
                << ", \"semantics_sha16\": \"" << json_escape(matched_cert ? bind.semantics_sha16 : "")
                << "\", \"cpp_diff_verified\": " << ((matched_cert && matched_cert->cpp_diff_verified) ? "true" : "false")
                << ", \"lean_theorem\": \"" << json_escape(matched_cert ? matched_cert->lean_theorem : "")
                << "\", \"domain_guard\": \"" << json_escape(matched_cert ? matched_cert->domain_guard : "")
                << "\", \"proof_file\": \"" << json_escape(pfile) << "\"}"
                << (i + 1 < st.organs.size() ? "," : "") << "\n";
        }
        cov << "  ]\n}\n";
        write_text_file(dir / "proof_certificates" / "proof_coverage_manifest.json", cov.str());
    }

    write_text_file(dir / "rng_state.json",
        "{\n  \"rng_algorithm\": \"splitmix64\",\n  \"seed_u64\": \"" + std::to_string(st.learner.search_state.splitmix64_seed) +
        "\",\n  \"state_u64\": \"" + std::to_string(st.rng_state) + "\"\n}\n");

    struct utsname un{};
    uname(&un);
    write_text_file(dir / "environment.lock",
        std::string("{\n  \"os\": \"") + un.sysname + " " + un.release + "\",\n"
        "  \"arch\": \"" + un.machine + "\",\n"
        "  \"lean_version\": \"4.36.0\",\n"
        "  \"cxx_standard\": \"c++20\",\n"
        "  \"kraft_codec\": \"lossless_full_state_1to1_lean_aligned\"\n}\n");

    write_text_file(dir / "metrics.json",
        "{\n  \"l_active_organs_bits\": " + std::to_string(mdl.l_active_organs_bits) +
        ",\n  \"l_active_routes_bits\": " + std::to_string(mdl.l_active_routes_bits) +
        ",\n  \"l_active_laws_algebras_bits\": " + std::to_string(mdl.l_active_laws_algebras_bits) +
        ",\n  \"l_active_learner_bits\": " + std::to_string(mdl.l_active_learner_bits) +
        ",\n  \"l_active_bits\": " + std::to_string(mdl.l_active_bits) +
        ",\n  \"l_archive_bits\": " + std::to_string(mdl.l_archive_bits) +
        ",\n  \"l_constitution_bits\": " + std::to_string(mdl.l_constitution_bits) +
        ",\n  \"l_laws_bits\": " + std::to_string(mdl.l_laws_bits) +
        ",\n  \"l_learner_bits\": " + std::to_string(mdl.l_learner_bits) +
        ",\n  \"full_state_lossless_eq_ok\": " + std::string(mdl.full_state_lossless_eq_ok ? "true" : "false") +
        ",\n  \"kraft_roundtrip_ok\": " + std::string(mdl.kraft_roundtrip_ok ? "true" : "false") +
        ",\n  \"prefix_free_canary_ok\": " + std::string(mdl.prefix_free_canary_ok ? "true" : "false") +
        ",\n  \"compiled_shared_lib\": " + std::string(so_ok ? "true" : "false") + "\n}\n");

    {
        std::ostringstream cp;
        cp << "{\n  \"sandbox_isolated\": true,\n"
           << "  \"profile_category\": \"PHASE1_UNIFIED_ISOLATED_CAPABILITY_MATRIX\",\n"
           << "  \"dimensions_count\": " << unified_caps.size() << ",\n  \"probes\": [\n";
        for (size_t i = 0; i < unified_caps.size(); ++i) {
            const auto& c = unified_caps[i];
            cp << "    {\"dimension\": \"" << json_escape(c.dimension) << "\", \"probe_id\": \"" << c.probe_id
               << "\", \"expected\": " << c.expected << ", \"actual\": " << c.actual << ", \"ticks\": " << c.ticks
               << ", \"pass\": " << (c.pass ? "true" : "false") << "}"
               << (i + 1 < unified_caps.size() ? "," : "") << "\n";
        }
        cp << "  ]\n}\n";
        write_text_file(dir / "capability_profile.json", cp.str());
    }

    {
        std::ostringstream tri;
        tri << "{\n  \"structure_chain_organs\": " << st.organs.size()
            << ",\n  \"knowledge_chain_laws\": " << st.laws.size()
            << ",\n  \"capability_chain_state_hash\": \"" << state_sha << "\""
            << ",\n  \"event_linked_chains\": [\n";
        for (size_t i = 0; i < events.size(); ++i) {
            const auto& ev = events[i];
            tri << "    {\"seq\": " << ev.seq_no << ", \"event_id\": \"" << json_escape(ev.event_id)
                << "\", \"type\": \"" << event_type_name(ev.type)
                << "\", \"post_state_sha256\": \"" << ev.post_state_sha256
                << "\", \"target_organ_id\": " << ev.target_organ_id
                << ", \"replacement_organ_id\": " << ev.replacement_organ_id << "}"
                << (i + 1 < events.size() ? "," : "") << "\n";
        }
        tri << "  ]\n}\n";
        write_text_file(dir / "evidence_chains_triad.json", tri.str());
    }

    {
        std::ostringstream bm;
        bm << "{\n  \"bottlenecks\": [\n";
        for (size_t i = 0; i < st.organs.size(); ++i) {
            const auto& o = st.organs[i];
            const auto* se = st.find_status(o.id);
            int64_t ps[4]{100, 0, 0, 0};
            auto er = evaluate_program(o.ast, ps, o.ast.param_argc, nullptr, 0, &callable);
            bm << "    {\"organ_id\": " << o.id << ", \"name\": \"" << json_escape(o.name)
               << "\", \"lifecycle\": \"" << (se ? lifecycle_name(se->state) : "Active")
               << "\", \"ticks_at_p100\": " << er.vm_ticks
               << ", \"ast_nodes\": " << o.ast.nodes.size() << "}"
               << (i + 1 < st.organs.size() ? "," : "") << "\n";
        }
        bm << "  ]\n}\n";
        write_text_file(dir / "bottleneck_map.json", bm.str());
    }
    {
        std::ostringstream mf;
        mf << "{\n  \"explored_algebras\": [";
        for (size_t i = 0; i < st.algebras.size(); ++i) {
            mf << "\"" << json_escape(st.algebras[i].id) << ":" << json_escape(st.algebras[i].status) << "\""
               << (i + 1 < st.algebras.size() ? ", " : "");
        }
        mf << "],\n  \"quotient_spaces\": [";
        for (size_t i = 0; i < st.quotients.size(); ++i) {
            mf << "\"" << json_escape(st.quotients[i].id) << "\""
               << (i + 1 < st.quotients.size() ? ", " : "");
        }
        mf << "],\n  \"active_laws\": " << st.laws.size() << "\n}\n";
        write_text_file(dir / "math_frontier.json", mf.str());
    }
    write_text_file(dir / "attention_allocation.json",
        "{\n  \"bottleneck_guidance_enabled\": " + std::string(st.learner.bottleneck_guidance_enabled ? "true" : "false") +
        ",\n  \"active_learner_organs\": " + std::to_string(st.learner.active_organ_count()) +
        ",\n  \"active_topology_edges\": " + std::to_string(st.learner.topology_edges.size()) + "\n}\n");

    {
        std::ostringstream hg;
        hg << "{\n  \"hypotheses_count\": " << st.algebras.size() << ",\n  \"nodes\": [\n";
        for (size_t i = 0; i < st.algebras.size(); ++i) {
            const auto& a = st.algebras[i];
            hg << "    {\"id\": \"" << json_escape(a.id) << "\", \"kind\": \"" << json_escape(a.kind)
               << "\", \"status\": \"" << json_escape(a.status) << "\", \"event\": \""
               << json_escape(a.discovered_at_event) << "\"}"
               << (i + 1 < st.algebras.size() ? "," : "") << "\n";
        }
        hg << "  ],\n  \"counterexamples_count\": " << st.counterexamples.size() << "\n}\n";
        write_text_file(dir / "hypothesis_graph.json", hg.str());
    }

    {
        std::ostringstream bj;
        for (const auto& bl : st.budget_ledger) {
            bj << "{\"seq\": " << bl.seq_no << ", \"event_id\": \"" << json_escape(bl.event_id)
               << "\", \"epoch\": " << bl.epoch << ", \"stage\": \"" << json_escape(bl.stage_name)
               << "\", \"candidates_evaluated\": " << bl.candidates_evaluated
               << ", \"vm_ticks_spent\": " << bl.vm_ticks_spent
               << ", \"lean_checks_run\": " << bl.lean_checks_run
               << ", \"mdl_active_before\": " << bl.mdl_active_before
               << ", \"mdl_active_after\": " << bl.mdl_active_after << "}\n";
        }
        write_text_file(dir / "budget_trace.jsonl", bj.str());
    }

    {
        std::ostringstream ouj;
        ouj << "{\n  \"routed_tasks\": " << st.routing_table.size() << ",\n  \"organs_utility\": [\n";
        for (size_t i = 0; i < st.organs.size(); ++i) {
            const auto& o = st.organs[i];
            const auto* se = st.find_status(o.id);
            int64_t ps[4]{100, 0, 0, 0};
            auto er = evaluate_program(o.ast, ps, o.ast.param_argc, nullptr, 0, &callable);
            ouj << "    {\"organ_id\": " << o.id << ", \"status\": \""
                << (se ? lifecycle_name(se->state) : "Active")
                << "\", \"code_bits\": " << o.code_bits
                << ", \"ticks_at_n100\": " << er.vm_ticks << "}"
                << (i + 1 < st.organs.size() ? "," : "") << "\n";
        }
        ouj << "  ]\n}\n";
        write_text_file(dir / "organ_utility.json", ouj.str());
    }

    {
        std::ostringstream ntj;
        for (const auto& nt : st.negative_transfers) {
            ntj << "{\"event_id\": \"" << json_escape(nt.event_id) << "\", \"epoch\": " << nt.epoch
                << ", \"candidate_id\": \"" << json_escape(nt.candidate_id)
                << "\", \"probe_id\": \"" << json_escape(nt.probe_id)
                << "\", \"expected\": " << nt.expected_value
                << ", \"observed\": " << nt.observed_value
                << ", \"ticks_before\": " << nt.ticks_before
                << ", \"ticks_after\": " << nt.ticks_after
                << ", \"action\": \"" << json_escape(nt.action_taken) << "\"}\n";
        }
        write_text_file(dir / "negative_transfer.jsonl", ntj.str());
    }

    {
        std::ostringstream rj;
        rj << "{\n  \"routes\": [\n";
        for (size_t i = 0; i < st.routing_table.size(); ++i) {
            const auto& rt = st.routing_table[i];
            rj << "    {\"task_idx\": " << rt.task_idx << ", \"active\": " << rt.active_organ_id
               << ", \"fallback\": " << rt.fallback_organ_id
               << ", \"updated_by_event\": \"" << json_escape(rt.updated_by_event_id) << "\"}"
               << (i + 1 < st.routing_table.size() ? "," : "") << "\n";
        }
        rj << "  ]\n}\n";
        write_text_file(dir / "routing_diff.json", rj.str());
    }

    write_text_file(dir / "computational_topology.svg", render_computational_topology_svg(st));
    write_text_file(dir / "organ_network.svg", render_organ_network_svg(st));
    write_text_file(dir / "structure_diff.svg",
        "<svg xmlns=\"http://www.w3.org/2000/svg\" width=\"640\" height=\"120\" style=\"background:#0d1117;font-family:monospace\">"
        "<text x=\"20\" y=\"60\" fill=\"#8b949e\" font-size=\"13\">Snapshot-local baseline (see stage_diffs for deltas)</text></svg>\n");

    {
        std::ostringstream mmd;
        mmd << "# Mathematical Structure White-Box View (" << st.stage_name << ")\n\n"
            << "- **Algebraic Objects**: " << st.algebras.size() << "\n"
            << "- **Quotient Spaces**: " << st.quotients.size() << "\n"
            << "- **Pure-Data Rewrite Laws**: " << st.laws.size() << "\n"
            << "- **Counterexample Witnesses**: " << st.counterexamples.size() << "\n";
        write_text_file(dir / "mathematical_structure.md", mmd.str());
    }
    {
        std::ostringstream lmd;
        lmd << "# Learning Mechanism White-Box View (" << st.stage_name << ")\n\n"
            << "- **Active Learner Organs**: " << st.learner.active_organ_count()
            << " | **Edges**: " << st.learner.topology_edges.size()
            << " | **Guidance**: " << (st.learner.bottleneck_guidance_enabled ? "enabled" : "disabled") << "\n";
        write_text_file(dir / "learning_mechanism.md", lmd.str());
    }
    write_text_file(dir / "whitebox_report.html",
        "<!DOCTYPE html><html><head><meta charset=\"utf-8\"><title>FN Phase 1: " + html_escape(st.stage_name) +
        "</title></head><body style=\"background:#0d1117;color:#e6edf3;font-family:monospace;padding:24px;\">" +
        "<h1>FN White-Box Snapshot: " + html_escape(st.stage_name) + "</h1>" +
        "<p>Epoch: " + std::to_string(st.epoch) + " | SHA-256: <code>" + state_sha + "</code></p>" +
        "<img src=\"computational_topology.svg\"/><br/><img src=\"organ_network.svg\"/></body></html>\n");

    std::vector<fs::path> all_files;
    for (const auto& e : fs::recursive_directory_iterator(dir)) {
        if (e.is_regular_file() && e.path().filename() != "snapshot.sha256") {
            all_files.push_back(fs::relative(e.path(), dir));
        }
    }
    std::sort(all_files.begin(), all_files.end());
    std::ostringstream manifest_sha;
    for (const auto& rel : all_files) {
        manifest_sha << sha256_file((dir / rel).string()) << "  " << rel.generic_string() << "\n";
    }
    write_text_file(dir / "snapshot.sha256", manifest_sha.str());
    return mdl;
}

} // namespace fn_exp

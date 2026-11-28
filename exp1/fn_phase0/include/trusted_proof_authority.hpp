#pragma once

#include "kraft_codec.hpp"

#include <array>
#include <cctype>
#include <cstdio>
#include <cstdlib>
#include <dlfcn.h>
#include <filesystem>
#include <fstream>
#include <map>
#include <random>
#include <sstream>
#include <string>
#include <sys/wait.h>
#include <unistd.h>

namespace fn_exp {

namespace fs = std::filesystem;

inline std::string lean_ast_op_ctor(AstOp op) {
    switch (op) {
        case AstOp::Lit: return ".lit";
        case AstOp::Var: return ".var";
        case AstOp::ArrLoad: return ".arrLoad";
        case AstOp::Alu2: return ".alu2";
        case AstOp::Tuple: return ".tuple";
        case AstOp::Proj: return ".proj";
        case AstOp::Let: return ".letBind";
        case AstOp::Select: return ".select";
        case AstOp::ForRange: return ".forRange";
        case AstOp::WhileLoop: return ".whileLoop";
        case AstOp::CallOrgan: return ".callOrgan";
    }
    return ".lit";
}

inline std::string emit_lean_ast_program(const AstProgram& p, const std::string& def_name) {
    std::ostringstream os;
    os << "def " << def_name << " : FNConstitutional.AstProg :=\n"
       << "  { nodes := [\n";
    for (size_t i = 0; i < p.nodes.size(); ++i) {
        const auto& nd = p.nodes[i];
        os << "      { op := " << lean_ast_op_ctor(nd.op)
           << ", aux := " << static_cast<unsigned>(nd.aux)
           << ", organId := " << nd.organ_id
           << ", litVal := " << nd.lit_val
           << ", c0 := " << nd.ch[0]
           << ", c1 := " << nd.ch[1]
           << ", c2 := " << nd.ch[2]
           << ", c3 := " << nd.ch[3] << " }"
           << (i + 1 < p.nodes.size() ? "," : "") << "\n";
    }
    os << "    ], root := " << p.root
       << ", paramArgc := " << static_cast<unsigned>(p.param_argc)
       << ", returnArity := " << static_cast<unsigned>(p.return_arity) << " }\n";
    return os.str();
}

enum class LeanCheckClassification : uint8_t {
    VerifiedTheorem            = 0,
    LogicalCounterexampleRefuted = 1,
    ProofIncomplete            = 2,
    ResourceExhausted          = 3,
    ToolOrSyntaxFailure        = 4,
};

inline const char* lean_classification_name(LeanCheckClassification c) noexcept {
    switch (c) {
        case LeanCheckClassification::VerifiedTheorem: return "VerifiedTheorem";
        case LeanCheckClassification::LogicalCounterexampleRefuted: return "LogicalCounterexampleRefuted";
        case LeanCheckClassification::ProofIncomplete: return "ProofIncomplete";
        case LeanCheckClassification::ResourceExhausted: return "ResourceExhausted";
        case LeanCheckClassification::ToolOrSyntaxFailure: return "ToolOrSyntaxFailure";
    }
    return "ToolOrSyntaxFailure";
}

struct BareLeanCmdOutcome {
    bool        exited_normally{false};
    int         exit_code{-1};
    std::string output;
};

inline BareLeanCmdOutcome run_bare_lean_cmd(const fs::path& lean_path) {
    std::string lean_bin = "/home/yaojunhe/.elan/bin/lean";
    if (!fs::exists(lean_bin)) lean_bin = "lean";
    std::string full_cmd = lean_bin + " -DwarningAsError=true \"" + lean_path.string() + "\" 2>&1";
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
    }
    return res;
}

// Strict 4-way distinction: NEVER conflate ProofIncomplete, ResourceExhausted, or ToolOrSyntaxFailure
// with LogicalCounterexampleRefuted or VerifiedTheorem!
inline LeanCheckClassification classify_lean_outcome(const BareLeanCmdOutcome& out) {
    if (!out.exited_normally) return LeanCheckClassification::ToolOrSyntaxFailure;
    const std::string& o = out.output;

    // 1. Check syntax / environment / type-checking / linter errors first
    if (o.find("unexpected token") != std::string::npos ||
        o.find("unknown identifier") != std::string::npos ||
        o.find("unknown constant") != std::string::npos ||
        o.find("failed to open") != std::string::npos ||
        o.find("type mismatch") != std::string::npos ||
        o.find("application type mismatch") != std::string::npos ||
        o.find("invalid dotted identifier") != std::string::npos ||
        o.find("unusedSimpArgs") != std::string::npos) {
        return LeanCheckClassification::ToolOrSyntaxFailure;
    }

    // 2. Check resource exhaustion (kernel recursion / heartbeats / timeout)
    if (o.find("maximum recursion depth") != std::string::npos ||
        o.find("maximum number of heartbeats") != std::string::npos ||
        o.find("deep recursion detected") != std::string::npos ||
        o.find("timeout at") != std::string::npos) {
        return LeanCheckClassification::ResourceExhausted;
    }

    // 3. Check proof incompleteness / sorry / non-reducing non-refutation
    if (o.find("unsolved goals") != std::string::npos ||
        o.find("failed to reduce") != std::string::npos ||
        o.find("omega could not prove") != std::string::npos ||
        o.find("simp made no progress") != std::string::npos ||
        o.find("declaration uses 'sorry'") != std::string::npos ||
        o.find("declaration uses `sorry`") != std::string::npos ||
        o.find("sorryAx") != std::string::npos) {
        return LeanCheckClassification::ProofIncomplete;
    }

    // 4. Clean exit 0 with zero errors/warnings/sorry
    if (out.exit_code == 0) {
        return LeanCheckClassification::VerifiedTheorem;
    }

    // 5. Explicit decidable counterexample refutation (`Tactic decide proved ... is false`)
    if (o.find("Tactic `decide` proved that the proposition") != std::string::npos &&
        o.find("is false") != std::string::npos) {
        return LeanCheckClassification::LogicalCounterexampleRefuted;
    }

    return LeanCheckClassification::ToolOrSyntaxFailure;
}

inline std::string strip_lean_comments_str(const std::string& src) {
    std::string no_block;
    no_block.reserve(src.size());
    int depth = 0;
    for (size_t i = 0; i < src.size(); ++i) {
        if (i + 1 < src.size() && src[i] == '/' && src[i + 1] == '-') {
            ++depth;
            ++i;
            continue;
        }
        if (depth > 0 && i + 1 < src.size() && src[i] == '-' && src[i + 1] == '/') {
            --depth;
            ++i;
            continue;
        }
        if (depth == 0) no_block.push_back(src[i]);
    }
    std::string out;
    out.reserve(no_block.size());
    for (size_t i = 0; i < no_block.size();) {
        if (i + 1 < no_block.size() && no_block[i] == '-' && no_block[i + 1] == '-') {
            while (i < no_block.size() && no_block[i] != '\n') ++i;
            continue;
        }
        out.push_back(no_block[i++]);
    }
    return out;
}

inline bool contains_lean_word(const std::string& s, const std::string& word) {
    auto is_id = [](unsigned char c) {
        return std::isalnum(c) != 0 || c == '_' || c == '\'';
    };
    size_t pos = 0;
    while ((pos = s.find(word, pos)) != std::string::npos) {
        bool left_ok = (pos == 0) || !is_id(static_cast<unsigned char>(s[pos - 1]));
        size_t end = pos + word.size();
        bool right_ok = (end >= s.size()) || !is_id(static_cast<unsigned char>(s[end]));
        if (left_ok && right_ok) return true;
        pos = pos + 1;
    }
    return false;
}

struct RefereeTaskSpec {
    std::string task_spec_id;
    uint32_t    task_idx{0};
    std::string stage_scope{"default"};
    std::string task_name;
    std::string spec_fn_name;
    int64_t     required_domain_lo{0};
    uint64_t    required_domain_hi{0};
    uint64_t    max_resource_ticks{0};
    std::string preamble_relpath;
    std::string preamble_lean;
    std::string spec_sha256;
};

inline std::string compute_referee_spec_sha256(const RefereeTaskSpec& s) {
    std::ostringstream os;
    os << "FN_REFEREE_SPEC_V5|" << s.task_idx << "|"
       << s.task_spec_id << "|" << s.task_name << "|" << s.spec_fn_name << "|"
       << s.required_domain_lo << "|" << s.required_domain_hi << "|"
       << s.max_resource_ticks << "\n" << s.preamble_lean;
    return sha256_str(os.str());
}

struct RouteDomainRequirement {
    uint32_t    task_idx{0};
    std::string task_name;
    std::string task_spec_id;
    std::string spec_fn_name;
    std::string spec_sha256;
    int64_t     required_domain_lo{0};
    uint64_t    required_domain_hi{0};
    uint64_t    max_resource_ticks{0};
};

class TrustedProofRegistry;

class RefereeTaskSpecRegistry {
public:
    void register_spec(RefereeTaskSpec spec) {
        if (spec.stage_scope.empty()) spec.stage_scope = "default";
        spec.spec_sha256 = compute_referee_spec_sha256(spec);
        if (!spec.task_name.empty() &&
            (spec.stage_scope == "default" || route_reqs_by_idx_.find(spec.task_idx) == route_reqs_by_idx_.end())) {
            route_reqs_by_idx_[spec.task_idx] = RouteDomainRequirement{
                spec.task_idx, spec.task_name, spec.task_spec_id, spec.spec_fn_name,
                spec.spec_sha256, spec.required_domain_lo, spec.required_domain_hi,
                spec.max_resource_ticks
            };
        }
        specs_[spec.task_spec_id] = std::move(spec);
    }

    bool load_from_json_file(const fs::path& specs_json_path, const fs::path& repo_base_dir, std::string& err_out) {
        std::ifstream ifs(specs_json_path, std::ios::binary);
        if (!ifs) {
            err_out = "Unable to open task specs JSON: " + specs_json_path.string();
            return false;
        }
        std::ostringstream ss;
        ss << ifs.rdbuf();
        const std::string js = ss.str();

        auto arr_key = js.find("\"preregistered_task_contracts\"");
        if (arr_key == std::string::npos) {
            err_out = "Missing preregistered_task_contracts in task specs JSON";
            return false;
        }
        auto lbr = js.find('[', arr_key);
        if (lbr == std::string::npos) {
            err_out = "Malformed preregistered_task_contracts array";
            return false;
        }
        int bracket_depth = 0;
        size_t rbr = lbr;
        bool in_str = false;
        for (; rbr < js.size(); ++rbr) {
            char c = js[rbr];
            if (c == '"' && (rbr == 0 || js[rbr - 1] != '\\')) in_str = !in_str;
            if (in_str) continue;
            if (c == '[') ++bracket_depth;
            else if (c == ']') {
                --bracket_depth;
                if (bracket_depth == 0) break;
            }
        }
        if (bracket_depth != 0) {
            err_out = "Unterminated preregistered_task_contracts array";
            return false;
        }
        const std::string arr = js.substr(lbr + 1, rbr - lbr - 1);

        auto extract_str = [](const std::string& obj, const std::string& key, std::string& val_out) -> bool {
            size_t k = obj.find("\"" + key + "\"");
            if (k == std::string::npos) return false;
            size_t col = obj.find(':', k + key.size() + 2);
            if (col == std::string::npos) return false;
            size_t q1 = obj.find('"', col + 1);
            if (q1 == std::string::npos) return false;
            size_t q2 = q1 + 1;
            while (q2 < obj.size() && !(obj[q2] == '"' && obj[q2 - 1] != '\\')) ++q2;
            if (q2 >= obj.size()) return false;
            val_out = obj.substr(q1 + 1, q2 - q1 - 1);
            return true;
        };
        auto extract_u64 = [](const std::string& obj, const std::string& key, uint64_t& val_out) -> bool {
            size_t k = obj.find("\"" + key + "\"");
            if (k == std::string::npos) return false;
            size_t col = obj.find(':', k + key.size() + 2);
            if (col == std::string::npos) return false;
            size_t p = col + 1;
            while (p < obj.size() && std::isspace(static_cast<unsigned char>(obj[p]))) ++p;
            size_t e = p;
            while (e < obj.size() && std::isdigit(static_cast<unsigned char>(obj[e]))) ++e;
            if (e == p) return false;
            try {
                val_out = std::stoull(obj.substr(p, e - p));
                return true;
            } catch (...) {
                return false;
            }
        };

        size_t pos = 0;
        size_t count = 0;
        while (pos < arr.size()) {
            size_t ob = arr.find('{', pos);
            if (ob == std::string::npos) break;
            size_t oe = arr.find('}', ob);
            if (oe == std::string::npos) break;
            const std::string obj = arr.substr(ob, oe - ob + 1);
            RefereeTaskSpec s;
            uint64_t tidx_u = 0;
            uint64_t lo_u = 0;
            if (!extract_str(obj, "task_spec_id", s.task_spec_id) ||
                !extract_u64(obj, "task_idx", tidx_u) ||
                tidx_u > static_cast<uint64_t>(std::numeric_limits<uint32_t>::max()) ||
                !extract_str(obj, "task_name", s.task_name) ||
                !extract_str(obj, "spec_fn_name", s.spec_fn_name) ||
                !extract_u64(obj, "required_domain_lo", lo_u) ||
                !extract_u64(obj, "required_domain_hi", s.required_domain_hi) ||
                !extract_u64(obj, "max_resource_ticks", s.max_resource_ticks) ||
                !extract_str(obj, "preamble_relpath", s.preamble_relpath)) {
                err_out = "Incomplete contract object in task specs JSON";
                return false;
            }
            s.task_idx = static_cast<uint32_t>(tidx_u);
            if (!extract_str(obj, "stage_scope", s.stage_scope) || s.stage_scope.empty()) {
                s.stage_scope = "default";
            }
            s.required_domain_lo = static_cast<int64_t>(lo_u);
            const fs::path ppath = repo_base_dir / s.preamble_relpath;
            std::ifstream pifs(ppath, std::ios::binary);
            if (!pifs) {
                err_out = "Missing spec preamble file: " + ppath.string();
                return false;
            }
            std::ostringstream pss;
            pss << pifs.rdbuf();
            s.preamble_lean = pss.str();
            register_spec(std::move(s));
            ++count;
            pos = oe + 1;
        }
        if (count == 0) {
            err_out = "No preregistered task contracts loaded";
            return false;
        }
        return true;
    }

    RefereeTaskSpecRegistry for_stage(const std::string& stage_scope) const {
        RefereeTaskSpecRegistry out;
        for (const auto& [id, sp] : specs_) {
            out.specs_[id] = sp;
            if ((sp.stage_scope == "default" || sp.stage_scope.empty()) && !sp.task_name.empty()) {
                out.route_reqs_by_idx_[sp.task_idx] = RouteDomainRequirement{
                    sp.task_idx, sp.task_name, sp.task_spec_id, sp.spec_fn_name,
                    sp.spec_sha256, sp.required_domain_lo, sp.required_domain_hi,
                    sp.max_resource_ticks
                };
            }
        }
        if (!stage_scope.empty()) {
            for (const auto& [id, sp] : specs_) {
                if (sp.stage_scope == stage_scope && !sp.task_name.empty()) {
                    out.route_reqs_by_idx_[sp.task_idx] = RouteDomainRequirement{
                        sp.task_idx, sp.task_name, sp.task_spec_id, sp.spec_fn_name,
                        sp.spec_sha256, sp.required_domain_lo, sp.required_domain_hi,
                        sp.max_resource_ticks
                    };
                }
            }
        }
        return out;
    }

    void sync_to_proof_registry(TrustedProofRegistry& reg, bool monotonic_only = false) const;

    const RefereeTaskSpec* find_spec(const std::string& task_spec_id) const noexcept {
        auto it = specs_.find(task_spec_id);
        return (it != specs_.end()) ? &it->second : nullptr;
    }

    const RouteDomainRequirement* find_route_requirement_by_idx(uint32_t task_idx) const noexcept {
        auto it = route_reqs_by_idx_.find(task_idx);
        return (it != route_reqs_by_idx_.end()) ? &it->second : nullptr;
    }

    const std::map<uint32_t, RouteDomainRequirement>& route_requirements() const noexcept {
        return route_reqs_by_idx_;
    }

private:
    std::map<std::string, RefereeTaskSpec> specs_;
    std::map<uint32_t, RouteDomainRequirement> route_reqs_by_idx_;
};

// Event submitters submit ONLY candidate fields & proof script (NEVER `domain_guard`, `spec_fn_name`,
// `cpp_diff_verified`, `lean_verified`, or `cert_sha256`!).
struct ProofSubmissionRequest {
    std::string cert_id;
    std::string subject_type{"organ"};
    uint32_t    subject_id{0};
    std::string task_spec_id;
    int64_t     proved_domain_lo{0};
    uint64_t    proved_domain_hi{0};
    uint64_t    resource_tick_bound{0};
    std::string lean_theorem;
    std::string lean_proof_script;
    uint32_t    issued_epoch{0};
};

class TrustedProofAuthority;

// Unforgeable per-process proof capability registry using standard RFC 2104 HMAC-SHA256!
class TrustedProofRegistry {
public:
    TrustedProofRegistry() {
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

    static std::string canonical_cert_str(const ProofCertRecord& pc) {
        std::ostringstream os;
        os << pc.cert_id << "|" << pc.subject_type << "#" << pc.subject_id << "|"
           << pc.ast_sha256 << "|"
           << (pc.semantic_cert ? 1 : 0) << (pc.safety_cert ? 1 : 0)
           << (pc.termination_cert ? 1 : 0) << (pc.resource_cert ? 1 : 0) << "|"
           << pc.resource_tick_bound << "|" << pc.domain_guard << "|" << pc.lean_theorem << "|"
           << (pc.lean_verified ? 1 : 0) << (pc.cpp_diff_verified ? 1 : 0);
        return os.str();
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
        const std::string can = canonical_cert_str(pc);
        if (it->second.canonical != can || it->second.receipt_sha256 != pc.cert_sha256) return false;
        const std::string expected_tag = hmac_sha256_hex(
            secret_nonce_,
            it->second.canonical + "|" + it->second.proof_sha256 + "|" + it->second.receipt_sha256);
        return it->second.hmac_sha256_tag == expected_tag;
    }

    // Strictly FAIL-CLOSED route coverage check keyed on authoritative referee task_idx:
    // unregistered tasks, empty names, task_idx/name/task_spec_id/spec_fn/spec_sha256 mismatches,
    // narrow domains, and resource budget excesses are ALL rejected.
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
                      " is not registered in TrustedProofRegistry";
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
            err_out = "SpecContentHashMismatch for task " + req.task_name +
                      ": certificate spec_sha256 does not match registered referee specification content";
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

    friend class TrustedProofAuthority;
    std::string secret_nonce_;
    std::map<std::string, Entry> entries_;
    std::map<std::string, std::string> proof_scripts_;
    std::map<uint32_t, RouteDomainRequirement> route_reqs_by_idx_;
};

inline void RefereeTaskSpecRegistry::sync_to_proof_registry(
    TrustedProofRegistry& reg, bool monotonic_only) const {
    for (const auto& [idx, req] : route_reqs_by_idx_) {
        (void)idx;
        reg.bind_route_requirement(req, monotonic_only);
    }
}

inline bool verify_independent_native_vs_vm_diff(
    const OrganPayload& target_org,
    const std::vector<OrganPayload>& all_organs,
    int64_t dom_lo,
    uint64_t dom_hi,
    uint64_t tick_bound,
    std::string& err_out) {
    std::vector<OrganPayload> universe = all_organs;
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
    const fs::path cpp_p = fs::temp_directory_path() / ("fn_auth_diff_" + tag + ".cpp");
    const fs::path so_p  = fs::temp_directory_path() / ("fn_auth_diff_" + tag + ".so");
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
    for (int64_t c : {1LL, 2LL, 5LL, 10LL, 37LL, 100LL}) {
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

class TrustedProofAuthority {
public:
    static bool verify_and_issue(
        const ProofSubmissionRequest& req,
        const OrganPayload& target_org,
        const std::vector<OrganPayload>& all_organs,
        const fs::path& constitution_dir,
        const RefereeTaskSpecRegistry& spec_reg,
        TrustedProofRegistry& registry,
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
                        " does not satisfy referee task " + req.task_spec_id +
                        " [" + std::to_string(spec->required_domain_lo) + "," +
                        std::to_string(spec->required_domain_hi) + "] max_ticks=" +
                        std::to_string(spec->max_resource_ticks);
            return false;
        }

        // Reject forbidden axioms / cheats / shadow definitions inside submitted Lean proof script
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

        // Sanitize cert_id for Lean namespace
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
        lean_doc << prim_src << "\nnamespace FNTrustedCert_" << ns_suffix << "\nopen FNConstitutional\n\n"
                 << spec->preamble_lean << "\n"
                 << emit_lean_ast_program(target_org.ast, organ_def_name) << "\n"
                 << req.lean_proof_script << "\n\n";
        if (uses_int_le) {
            lean_doc << "theorem _authority_sig_bind (k : Nat) (hk : (k : Int) ≤ " << req.proved_domain_hi << ") :\n";
        } else {
            lean_doc << "theorem _authority_sig_bind (k : Nat) (hk : k ≤ " << req.proved_domain_hi << ") :\n";
        }
        lean_doc << "    evalProgram " << organ_def_name << " [(k : Int)] [] [] "
                 << req.resource_tick_bound << " 8 true = .ok (Value.scalar (" << spec->spec_fn_name << " k)) :=\n"
                 << "  " << local_thm << " k hk\n\n"
                 << "#print axioms _authority_sig_bind\n"
                 << "end FNTrustedCert_" << ns_suffix << "\n";

        const fs::path tmp_lean = fs::temp_directory_path() /
            ("fn_auth_" + ns_suffix + "_" + std::to_string(::getpid()) + ".lean");
        {
            std::ofstream ofs(tmp_lean, std::ios::binary | std::ios::trunc);
            ofs << lean_doc.str();
        }
        BareLeanCmdOutcome out = run_bare_lean_cmd(tmp_lean);
        std::error_code ec;
        fs::remove(tmp_lean, ec);

        LeanCheckClassification cls = classify_lean_outcome(out);
        if (cls != LeanCheckClassification::VerifiedTheorem) {
            error_out = std::string("Bare Lean verification failed (") + lean_classification_name(cls) + "): " +
                        (out.output.size() > 300 ? out.output.substr(out.output.size() - 300) : out.output);
            return false;
        }

        // Verify `#print axioms _authority_sig_bind` contains ZERO unsound axioms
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

        // Independent native C++ vs CheckedInt128 VM differential check (P1-04)
        std::string diff_err;
        if (!verify_independent_native_vs_vm_diff(
                target_org, all_organs, req.proved_domain_lo, req.proved_domain_hi,
                req.resource_tick_bound, diff_err)) {
            error_out = diff_err;
            return false;
        }

        // Authority mints the verified ProofCertRecord binding (AST, Spec, Domain, Resources, Semantics)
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

        TrustedProofRegistry::Entry ent;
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

struct OrganCoverageSummary {
    uint32_t    organ_id{0};
    bool        is_active_or_routed{false};
    bool        has_cert{false};
    bool        authority_verified{false};
    std::string coverage_status{"UnknownUnproved"};
    std::string detail;
};

struct PerOrganProofCoverageResult {
    bool        all_active_or_routed_proved{false};
    size_t      proved_count{0};
    size_t      unknown_unproved_count{0};
    std::vector<OrganCoverageSummary> per_organ;
    std::string detail;
};

inline PerOrganProofCoverageResult verify_all_organs_via_proof_authority(
    const OrganomeState& st,
    const fs::path& snap_dir,
    const fs::path& constitution_dir,
    const RefereeTaskSpecRegistry& spec_reg) {
    PerOrganProofCoverageResult rep;
    rep.all_active_or_routed_proved = !st.organs.empty();
    TrustedProofRegistry cold_reg;
    spec_reg.sync_to_proof_registry(cold_reg);
    const fs::path certs_dir = snap_dir / "proof_certificates";

    std::ifstream prim_ifs(constitution_dir / "primitive_semantics.lean", std::ios::binary);
    std::ostringstream prim_ss;
    if (prim_ifs) prim_ss << prim_ifs.rdbuf();
    const std::string cur_sem_sha16 = sha256_str(prim_ss.str()).substr(0, 16);

    bool global_routes_ok = true;
    std::string global_route_err;
    for (const auto& rt : st.routing_table) {
        const auto* req_dom = spec_reg.find_route_requirement_by_idx(rt.task_idx);
        if (!req_dom || rt.task_name.empty() || rt.task_name != req_dom->task_name) {
            global_routes_ok = false;
            global_route_err = "UnregisteredOrMismatchedRoute task_idx=" + std::to_string(rt.task_idx) +
                               " task_name='" + rt.task_name + "'";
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
                global_route_err = "Route task_idx=" + std::to_string(rt.task_idx) +
                                   " targets missing or non-Active organ#" + std::to_string(rt.active_organ_id);
                break;
            }
        }
    }
    if (!global_routes_ok) {
        rep.all_active_or_routed_proved = false;
    }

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
            if (rt.active_organ_id == static_cast<int32_t>(org.id)) {
                organ_routes.push_back(&rt);
            }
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
                last_cert_err = "Invalid or stale canonical cert binding for organ#" + std::to_string(org.id);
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
            if (!TrustedProofAuthority::verify_and_issue(
                    req, org, st.organs, constitution_dir, spec_reg, cold_reg, issued, err) ||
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
            rep.all_active_or_routed_proved = false;
            rep.per_organ.push_back(std::move(item));
            continue;
        }

        // Check EVERY route referencing this organ (never break after the first route!)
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
            item.detail = "Verified by Bare Lean TrustedProofAuthority (routes_checked=" +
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
                rep.detail = "proof_coverage_manifest.json disagrees with verified status for organ#" + std::to_string(po.organ_id);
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
    if (!global_routes_ok) {
        dss << " [ROUTE_ERR:" << global_route_err << "]";
    }
    for (const auto& po : rep.per_organ) {
        if (!po.authority_verified && (po.is_active_or_routed || po.has_cert)) {
            dss << " [UNPROVED#" << po.organ_id << ":" << po.detail << "]";
            break;
        }
    }
    rep.detail = dss.str();
    return rep;
}

} // namespace fn_exp

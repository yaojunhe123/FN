#pragma once

#include "kraft_codec.hpp"

#include <array>
#include <cctype>
#include <cstdio>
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

inline bool parse_domain_upper_bound(const std::string& guard, uint64_t& bound_out, bool& uses_int_le_out) {
    auto pos = guard.rfind("<=");
    if (pos == std::string::npos) return false;
    std::string rhs = guard.substr(pos + 2);
    while (!rhs.empty() && std::isspace(static_cast<unsigned char>(rhs.front()))) rhs.erase(rhs.begin());
    while (!rhs.empty() && std::isspace(static_cast<unsigned char>(rhs.back()))) rhs.pop_back();
    if (rhs == "1e9") {
        bound_out = 1000000000ULL;
    } else if (rhs == "1e4") {
        bound_out = 10000ULL;
    } else {
        if (rhs.empty()) return false;
        for (char c : rhs) if (!std::isdigit(static_cast<unsigned char>(c))) return false;
        try {
            bound_out = std::stoull(rhs);
        } catch (...) {
            return false;
        }
    }
    uses_int_le_out = (bound_out > 100000ULL);
    return true;
}

// Event submitters can ONLY construct a ProofSubmissionRequest (no `lean_verified` bool, no `cert_sha256`!).
struct ProofSubmissionRequest {
    std::string cert_id;
    std::string subject_type{"organ"};
    uint32_t    subject_id{0};
    std::string domain_guard;
    uint64_t    domain_upper_bound{0};
    bool        bound_uses_int_le{false};
    uint64_t    resource_tick_bound{0};
    std::string lean_theorem;
    std::string spec_fn_name;
    std::string lean_proof_script;
    bool        cpp_diff_verified{true};
    uint32_t    issued_epoch{0};
};

class TrustedProofAuthority;

// Unforgeable per-process proof capability registry: ONLY `TrustedProofAuthority` can register tokens!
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
        if (!pc.semantic_cert || !pc.safety_cert || !pc.termination_cert || !pc.lean_verified) return false;
        if (pc.domain_guard.empty() || pc.domain_guard == "none" ||
            pc.lean_theorem.empty() || pc.lean_theorem == "none") {
            return false;
        }
        auto it = entries_.find(pc.cert_id);
        if (it == entries_.end()) return false;
        const std::string can = canonical_cert_str(pc);
        if (it->second.canonical != can || it->second.receipt_sha256 != pc.cert_sha256) return false;
        const std::string expected_hmac = sha256_str(
            secret_nonce_ + "|" + it->second.canonical + "|" + it->second.proof_sha256 + "|" + it->second.receipt_sha256);
        return it->second.runtime_hmac == expected_hmac;
    }

    const std::map<std::string, std::string>& proof_scripts() const noexcept { return proof_scripts_; }

private:
    struct Entry {
        std::string canonical;
        std::string proof_sha256;
        std::string receipt_sha256;
        std::string runtime_hmac;
    };

    friend class TrustedProofAuthority;
    std::string secret_nonce_;
    std::map<std::string, Entry> entries_;
    std::map<std::string, std::string> proof_scripts_;
};

class TrustedProofAuthority {
public:
    static bool verify_and_issue(
        const ProofSubmissionRequest& req,
        const OrganPayload& target_org,
        const fs::path& constitution_dir,
        const std::string& spec_preamble_lean,
        TrustedProofRegistry& registry,
        ProofCertRecord& cert_out,
        std::string& error_out) {
        if (req.cert_id.empty() || req.subject_id != target_org.id ||
            req.domain_guard.empty() || req.domain_guard == "none" ||
            req.lean_theorem.empty() || req.lean_theorem == "none" ||
            req.spec_fn_name.empty() || req.lean_proof_script.empty() ||
            req.resource_tick_bound == 0) {
            error_out = "Missing required submission request fields";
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
            redefines_prefix(req.spec_fn_name) ||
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

        // Sanitize cert_id for Lean namespace
        std::string ns_suffix;
        for (char c : req.cert_id) {
            ns_suffix.push_back((std::isalnum(static_cast<unsigned char>(c)) || c == '_') ? c : '_');
        }
        const std::string organ_def_name = "decodedOrgan_" + std::to_string(target_org.id);

        // Extract local theorem name (suffix after last '.') if qualified
        std::string local_thm = req.lean_theorem;
        auto dot_pos = local_thm.rfind('.');
        if (dot_pos != std::string::npos) local_thm = local_thm.substr(dot_pos + 1);

        std::ostringstream lean_doc;
        lean_doc << prim_src << "\nnamespace FNTrustedCert_" << ns_suffix << "\nopen FNConstitutional\n\n"
                 << spec_preamble_lean << "\n"
                 << emit_lean_ast_program(target_org.ast, organ_def_name) << "\n"
                 << req.lean_proof_script << "\n\n";
        if (req.bound_uses_int_le) {
            lean_doc << "theorem _authority_sig_bind (k : Nat) (hk : (k : Int) ≤ " << req.domain_upper_bound << ") :\n";
        } else {
            lean_doc << "theorem _authority_sig_bind (k : Nat) (hk : k ≤ " << req.domain_upper_bound << ") :\n";
        }
        lean_doc << "    evalProgram " << organ_def_name << " [(k : Int)] [] [] "
                 << req.resource_tick_bound << " 8 true = .ok (Value.scalar (" << req.spec_fn_name << " k)) :=\n"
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

        // Authority mints the verified ProofCertRecord (deterministic receipt + private runtime HMAC)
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
        pc.domain_guard = req.domain_guard;
        pc.lean_theorem = req.lean_theorem;
        pc.lean_verified = true;
        pc.cpp_diff_verified = req.cpp_diff_verified;
        pc.issued_epoch = req.issued_epoch;

        const std::string can = TrustedProofRegistry::canonical_cert_str(pc);
        const std::string proof_sha = sha256_str(req.lean_proof_script);
        pc.cert_sha256 = "FN_ISSUED_V3:" + proof_sha.substr(0, 32) + ":" +
                         sha256_str("FN_CERT_V3|" + can + "|" + proof_sha).substr(0, 32);

        TrustedProofRegistry::Entry ent;
        ent.canonical = can;
        ent.proof_sha256 = proof_sha;
        ent.receipt_sha256 = pc.cert_sha256;
        ent.runtime_hmac = sha256_str(
            registry.secret_nonce_ + "|" + can + "|" + proof_sha + "|" + pc.cert_sha256);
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
    const fs::path& certs_dir,
    const fs::path& constitution_dir,
    const std::string& spec_preamble_lean,
    const std::string& spec_fn_name) {
    PerOrganProofCoverageResult rep;
    rep.all_active_or_routed_proved = !st.organs.empty();
    TrustedProofRegistry cold_reg;

    for (const auto& org : st.organs) {
        OrganCoverageSummary item;
        item.organ_id = org.id;
        const auto* se = st.find_status(org.id);
        bool is_active = (se && se->state == LifecycleState::Active);
        bool is_routed = false;
        for (const auto& rt : st.routing_table) {
            if (rt.active_organ_id == static_cast<int32_t>(org.id)) { is_routed = true; break; }
        }
        item.is_active_or_routed = is_active || is_routed;

        const ProofCertRecord* matched = nullptr;
        for (const auto& c : st.proof_certs) {
            if (c.subject_id == org.id && c.ast_sha256 == org.ast_sha256) {
                matched = &c;
                break;
            }
        }
        if (!matched || matched->cert_sha256.empty() || !matched->lean_verified ||
            !matched->semantic_cert || !matched->safety_cert || !matched->termination_cert) {
            item.coverage_status = "UnknownUnproved";
            item.detail = "No valid certificate record for organ#" + std::to_string(org.id);
            ++rep.unknown_unproved_count;
            if (item.is_active_or_routed) rep.all_active_or_routed_proved = false;
            rep.per_organ.push_back(std::move(item));
            continue;
        }
        item.has_cert = true;

        std::ifstream pifs(certs_dir / (matched->cert_id + ".lean"), std::ios::binary);
        if (!pifs) {
            item.coverage_status = "UnknownUnproved";
            item.detail = "Missing standalone .lean proof file " + matched->cert_id + ".lean";
            ++rep.unknown_unproved_count;
            rep.all_active_or_routed_proved = false;
            rep.per_organ.push_back(std::move(item));
            continue;
        }
        std::ostringstream pss;
        pss << pifs.rdbuf();

        ProofSubmissionRequest req;
        req.cert_id = matched->cert_id;
        req.subject_type = matched->subject_type;
        req.subject_id = org.id;
        req.domain_guard = matched->domain_guard;
        if (!parse_domain_upper_bound(req.domain_guard, req.domain_upper_bound, req.bound_uses_int_le)) {
            item.coverage_status = "UnknownUnproved";
            item.detail = "Unparseable domain_guard: " + req.domain_guard;
            ++rep.unknown_unproved_count;
            rep.all_active_or_routed_proved = false;
            rep.per_organ.push_back(std::move(item));
            continue;
        }
        req.resource_tick_bound = matched->resource_tick_bound;
        req.lean_theorem = matched->lean_theorem;
        req.spec_fn_name = spec_fn_name;
        req.lean_proof_script = pss.str();
        req.cpp_diff_verified = matched->cpp_diff_verified;
        req.issued_epoch = matched->issued_epoch;

        ProofCertRecord issued;
        std::string err;
        if (!TrustedProofAuthority::verify_and_issue(
                req, org, constitution_dir, spec_preamble_lean, cold_reg, issued, err) ||
            issued.cert_sha256 != matched->cert_sha256) {
            item.coverage_status = "UnknownUnproved";
            item.detail = err.empty() ? "Receipt mismatch against Lean-issued cert" : err;
            ++rep.unknown_unproved_count;
            rep.all_active_or_routed_proved = false;
        } else {
            item.authority_verified = true;
            item.coverage_status = "UniversalDomainProved";
            item.detail = "Verified by Bare Lean TrustedProofAuthority";
            ++rep.proved_count;
        }
        rep.per_organ.push_back(std::move(item));
    }

    std::ostringstream dss;
    dss << "proved=" << rep.proved_count << "/" << st.organs.size()
        << " unknown_unproved=" << rep.unknown_unproved_count;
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
